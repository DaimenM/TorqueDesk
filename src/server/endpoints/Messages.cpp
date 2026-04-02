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

  if (!auth.has_value())
    co_return http_utils::make_error(http::status::unauthorized,
                                     "Authentication required", ver, ka);

  const UserId userId = auth->userId;

  // GET or POST /messages
  if (path_parts.size() == 1 && path_parts[0] == "messages")
  {
    if (req.method() == http::verb::get)
      co_return co_await listConversations(userId, ver, ka, ctx, pool);
    if (req.method() == http::verb::post)
      co_return co_await startConversation(userId, req, ver, ka, ctx, pool);
    co_return http_utils::make_error(http::status::method_not_allowed,
                                     "Method not allowed", ver, ka);
  }

  // GET or POST /messages/{id}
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

  struct Result
  {
    ConversationId convId{-1};
    std::string error;
  };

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
