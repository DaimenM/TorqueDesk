/**
 * @file Messages.cpp
 * @brief Chat endpoint implementation — conversations and messages.
 * @author Shane Edelstein, Kalan Roye
 */
#include "Messages.h"

net::awaitable<http::response<http::string_body>>
MessagesHandler::handle(const http::request<http::string_body> &req,
                        const std::vector<std::string> &path_parts,
                        ServiceContext &ctx,
                        net::thread_pool &pool,
                        const std::optional<AuthInfo> &auth)
{
  const unsigned ver = req.version();
  const bool ka = req.keep_alive();

  // Chat data is private by definition — every operation requires knowing who
  // the caller is. Checking auth once here, before any dispatching, is cleaner
  // than duplicating the guard in each sub-method and ensures no route can
  // accidentally be reached without a valid token.
  if (!auth.has_value())
    co_return http_utils::make_error(http::status::unauthorized,
                                     "Authentication required", ver, ka);

  // Pull userId out of the token once; pass it to every sub-method so they
  // can act on behalf of the authenticated user without re-reading the token.
  const UserId userId = auth->userId;

  // Unlike the other handlers that switch on path_parts.size() alone, this
  // handler also checks path_parts[0] == "messages" explicitly. This is
  // defensive: it guards against a mis-registration in HttpSession where a
  // different prefix could accidentally dispatch to this handler.
  if (path_parts.size() == 1 && path_parts[0] == "messages")
  {
    if (req.method() == http::verb::get)
      co_return co_await listConversations(userId, ver, ka, ctx, pool);
    if (req.method() == http::verb::post)
      co_return co_await startConversation(userId, req, ver, ka, ctx, pool);
    // Path is valid, verb is not — 405, not 404
    co_return http_utils::make_error(http::status::method_not_allowed,
                                     "Method not allowed", ver, ka);
  }

  if (path_parts.size() == 2 && path_parts[0] == "messages")
  {
    ConversationId convId = http_utils::parse_int(path_parts[1]);
    if (convId < 0)
      co_return http_utils::make_error(http::status::bad_request,
                                       "Invalid conversation ID", ver, ka);
    if (req.method() == http::verb::get)
      co_return co_await getThread(convId, userId, ver, ka, ctx, pool);
    if (req.method() == http::verb::post)
      co_return co_await sendMessage(convId, userId, req, ver, ka, ctx, pool);
    co_return http_utils::make_error(http::status::method_not_allowed,
                                     "Method not allowed", ver, ka);
  }

  co_return http_utils::make_error(http::status::not_found,
                                   "Not found", ver, ka);
}

// GET /messages
net::awaitable<http::response<http::string_body>>
MessagesHandler::listConversations(UserId userId, unsigned ver, bool ka,
                                   ServiceContext &ctx, net::thread_pool &pool)
{
  struct Result
  {
    // The Result holds a pre-serialized json value rather than the raw vector.
    // Serializing inside the lambda (on the thread pool) avoids copying a
    // potentially large vector of conversation DTOs across the coroutine resume
    // boundary, where the stack frame has moved and references would be invalid.
    json data;
    std::string error;
  };

  auto res = co_await net::co_spawn(
      pool,
      [&ctx, userId]() -> net::awaitable<Result>
      {
        Result r;
        try
        {
          auto convos = ctx.chatService.listConversations(userId);
          r.data = json(convos);
        }
        catch (const std::exception &e)
        {
          r.error = e.what();
        }
        co_return r;
      },
      net::use_awaitable);

  if (!res.error.empty())
    co_return http_utils::make_error(http::status::internal_server_error,
                                     res.error, ver, ka);

  co_return http_utils::make_json_response(http::status::ok, res.data, ver, ka);
}

// POST /messages
net::awaitable<http::response<http::string_body>>
MessagesHandler::startConversation(UserId userId,
                                   const http::request<http::string_body> &req,
                                   unsigned ver, bool ka,
                                   ServiceContext &ctx, net::thread_pool &pool)
{
  // Phase 1: raw JSON parse. A failure here means the body is not valid JSON
  // at all — typically a client serialization bug. We use parseOk rather than
  // nesting the co_return inside the catch block to avoid mixing coroutine
  // control flow with structured exception handling in the same scope.
  json body;
  bool parseOk = true;
  try
  {
    body = json::parse(req.body());
  }
  catch (...)
  {
    parseOk = false;
  }

  if (!parseOk)
    co_return http_utils::make_error(http::status::bad_request,
                                     "Invalid JSON body", ver, ka);

  // Phase 2: DTO deserialization. The JSON parsed successfully but may be
  // missing required fields (recipientId, content) or have wrong types.
  // A separate catch here gives a more informative error message than a
  // generic "invalid JSON".
  ConversationCreate create;
  try
  {
    create = body.get<ConversationCreate>();
  }
  catch (const std::exception &e)
  {
    co_return http_utils::make_error(http::status::bad_request,
                                     std::string("Invalid data: ") + e.what(), ver, ka);
  }

  // Result carries the new conversation ID by value. The initial convId of -1
  // is a sentinel — if co_spawn returns without setting convId and without
  // setting error, something unexpected happened in the engine; the -1 would
  // then surface as an unusual but detectable ID in the response.
  struct Result
  {
    ConversationId convId{-1};
    std::string error;
  };

  // startConversation creates both the conversation record and the first message
  // in a single engine call. This atomicity ensures there is no window where a
  // conversation exists with zero messages, which would violate the chat model's
  // invariant and confuse client-side rendering.
  auto res = co_await net::co_spawn(
      pool,
      [&ctx, userId, create]() -> net::awaitable<Result>
      {
        Result r;
        try
        {
          r.convId = ctx.chatService.startConversation(userId, create.recipientId, create.content);
        }
        catch (const std::exception &e)
        {
          r.error = e.what();
        }
        co_return r;
      },
      net::use_awaitable);

  if (!res.error.empty())
    co_return http_utils::make_error(http::status::internal_server_error,
                                     res.error, ver, ka);

  co_return http_utils::make_json_response(http::status::created,
                                           json{{"conversationId", res.convId}}, ver, ka);
}

// GET /messages/{id}
net::awaitable<http::response<http::string_body>>
MessagesHandler::getThread(ConversationId convId, UserId userId,
                           unsigned ver, bool ka,
                           ServiceContext &ctx, net::thread_pool &pool)
{
  struct Result
  {
    // Pre-serialized inside the lambda for the same reason as listConversations:
    // the thread data (all messages) can be large, and copying it across the
    // coroutine boundary as a raw struct would require a deep copy. Serializing
    // in the lambda produces a single json value that is cheap to move out.
    json data;
    std::string error;
  };

  auto res = co_await net::co_spawn(
      pool,
      [&ctx, convId, userId]() -> net::awaitable<Result>
      {
        Result r;
        try
        {
          // userId is forwarded to the engine so it can verify the caller is a
          // participant in this conversation. Access control lives at the service
          // layer rather than the HTTP layer here because the engine has direct
          // access to the participants table and can make the check in the same
          // query as the data fetch.
          auto thread = ctx.chatService.getThread(convId, userId);
          r.data = json(thread);
        }
        catch (const std::exception &e)
        {
          r.error = e.what();
        }
        co_return r;
      },
      net::use_awaitable);

  if (!res.error.empty())
    co_return http_utils::make_error(http::status::internal_server_error,
                                     res.error, ver, ka);

  co_return http_utils::make_json_response(http::status::ok, res.data, ver, ka);
}

// POST /messages/{id}
net::awaitable<http::response<http::string_body>>
MessagesHandler::sendMessage(ConversationId convId, UserId userId,
                             const http::request<http::string_body> &req,
                             unsigned ver, bool ka,
                             ServiceContext &ctx, net::thread_pool &pool)
{
  // Two-phase parse for the same reason as startConversation: raw parse failure
  // (malformed JSON) and deserialization failure (missing fields) produce
  // different error messages that help the client diagnose the problem.
  json body;
  bool parseOk = true;
  try
  {
    body = json::parse(req.body());
  }
  catch (...)
  {
    parseOk = false;
  }

  if (!parseOk)
    co_return http_utils::make_error(http::status::bad_request,
                                     "Invalid JSON body", ver, ka);

  MessageCreate msg;
  try
  {
    msg = body.get<MessageCreate>();
  }
  catch (const std::exception &e)
  {
    co_return http_utils::make_error(http::status::bad_request,
                                     std::string("Invalid data: ") + e.what(), ver, ka);
  }

  struct Result
  {
    MessageId messageId{-1};
    std::string error;
  };

  auto res = co_await net::co_spawn(
      pool,
      [&ctx, convId, userId, msg]() -> net::awaitable<Result>
      {
        Result r;
        try
        {
          // userId is the sender — it comes from the JWT, not from the request
          // body, so a caller cannot impersonate another user by supplying a
          // different senderId. msg.content is the only field taken from the body.
          r.messageId = ctx.chatService.sendMessage(convId, userId, msg.content);
        }
        catch (const std::exception &e)
        {
          r.error = e.what();
        }
        co_return r;
      },
      net::use_awaitable);

  if (!res.error.empty())
    co_return http_utils::make_error(http::status::internal_server_error,
                                     res.error, ver, ka);

  co_return http_utils::make_json_response(http::status::created,
                                           json{{"messageId", res.messageId}}, ver, ka);
}
