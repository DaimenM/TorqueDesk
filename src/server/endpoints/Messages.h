/**
 * @file Messages.h
 * @brief Handler for /messages — chat conversations and messages.
 * @author Shane Edelstein, Kalan Roye
 */
#pragma once

#include "EndpointHandler.h"

/**
 * @brief HTTP endpoint handler for the /messages resource group.
 *
 * Manages two levels of the chat resource hierarchy:
 *   - /messages          — the conversation collection (list all, start new)
 *   - /messages/{id}     — a specific conversation thread (read, reply)
 *
 * Unlike other handlers where public routes are mixed with protected ones,
 * every route in this handler requires a valid JWT. Chat data is inherently
 * private — there is no concept of a public conversation. The auth check is
 * therefore performed once at the top of handle() rather than per sub-route.
 * The authenticated user's ID is extracted from the JWT and passed to every
 * private method so the service layer can enforce participant-level access.
 *
 * Blocking database calls are offloaded to a Boost.Asio thread pool so the
 * coroutine I/O thread is never stalled.
 */
class MessagesHandler : public EndpointHandler
{
public:
  /**
   * @brief Routes an incoming HTTP request to the appropriate chat operation.
   *
   * Rejects the request immediately with 401 if no valid JWT is present, then
   * extracts the caller's userId from the token and dispatches based on path
   * depth and HTTP method:
   *   - 1 part  + GET  → listConversations
   *   - 1 part  + POST → startConversation
   *   - 2 parts + GET  → getThread
   *   - 2 parts + POST → sendMessage
   *
   * Returns 405 Method Not Allowed when the path is valid but the verb is not
   * recognised, and 404 Not Found for unknown path depths.
   *
   * @param req        The full incoming HTTP request.
   * @param path_parts URL path segments after the handler prefix
   *                   (e.g. {"messages", "12"}).
   * @param ctx        Service context holding references to all engine services.
   * @param pool       Thread pool used to dispatch blocking database calls.
   * @param auth       Decoded JWT auth info; must be present — all routes require auth.
   * @return           An HTTP response with the appropriate status code and JSON body.
   */
  net::awaitable<http::response<http::string_body>>
  handle(const http::request<http::string_body> &req,
         const std::vector<std::string> &path_parts,
         ServiceContext &ctx,
         net::thread_pool &pool,
         const std::optional<AuthInfo> &auth) override;

private:
  /**
   * @brief Returns all conversations that the authenticated user participates in.
   *
   * Calls ChatService::listConversations on the thread pool and serializes the
   * result to JSON inside the lambda (early serialization). An empty array is
   * valid if the user has not started or received any conversations yet.
   *
   * @param userId The caller's user ID, derived from the JWT in handle().
   * @param ver    HTTP version of the request.
   * @param ka     Keep-alive flag from the request.
   * @param ctx    Service context providing access to ChatService.
   * @param pool   Thread pool for dispatching the blocking database read.
   * @return       200 OK with a JSON array of conversation objects,
   *               500 Internal Server Error on unexpected engine failure.
   */
  net::awaitable<http::response<http::string_body>>
  listConversations(UserId userId, unsigned ver, bool ka,
                    ServiceContext &ctx, net::thread_pool &pool);

  /**
   * @brief Creates a new conversation and sends its first message atomically.
   *
   * Parses the request body as a ConversationCreate DTO, which requires a
   * "recipientId" (the other participant) and "content" (the opening message
   * text). Both the conversation record and the first message are created in
   * a single ChatService::startConversation call, ensuring no conversation
   * can exist without at least one message. Returns the new conversation's ID.
   *
   * @param userId The caller's user ID, derived from the JWT in handle().
   * @param req    The HTTP request whose body contains {"recipientId": ..., "content": ...}.
   * @param ver    HTTP version of the request.
   * @param ka     Keep-alive flag from the request.
   * @param ctx    Service context providing access to ChatService.
   * @param pool   Thread pool for dispatching the blocking database write.
   * @return       201 Created with {"conversationId": <id>} on success,
   *               400 Bad Request on malformed JSON or missing required fields,
   *               500 Internal Server Error on unexpected engine failure.
   */
  net::awaitable<http::response<http::string_body>>
  startConversation(UserId userId, const http::request<http::string_body> &req,
                    unsigned ver, bool ka,
                    ServiceContext &ctx, net::thread_pool &pool);

  /**
   * @brief Retrieves the full message thread for an existing conversation.
   *
   * Passes both the conversation ID and the caller's userId to
   * ChatService::getThread. The service uses the userId to verify that the
   * caller is a participant in the conversation before returning the thread
   * contents, enforcing access control at the service layer rather than the
   * HTTP layer.
   *
   * @param id     The conversation ID parsed from the URL path.
   * @param userId The caller's user ID, derived from the JWT in handle().
   * @param ver    HTTP version of the request.
   * @param ka     Keep-alive flag from the request.
   * @param ctx    Service context providing access to ChatService.
   * @param pool   Thread pool for dispatching the blocking database read.
   * @return       200 OK with a JSON object representing the conversation thread,
   *               500 Internal Server Error on unexpected engine failure or access denial.
   */
  net::awaitable<http::response<http::string_body>>
  getThread(ConversationId id, UserId userId, unsigned ver, bool ka,
            ServiceContext &ctx, net::thread_pool &pool);

  /**
   * @brief Appends a new message to an existing conversation.
   *
   * Parses the request body as a MessageCreate DTO (requires a "content" field).
   * The sender is always the authenticated user — the service does not accept a
   * caller-supplied senderId. Delegates to ChatService::sendMessage on the thread
   * pool and returns the new message's ID.
   *
   * @param id     The conversation ID parsed from the URL path.
   * @param userId The caller's user ID, derived from the JWT in handle(); used as the sender.
   * @param req    The HTTP request whose body contains {"content": ...}.
   * @param ver    HTTP version of the request.
   * @param ka     Keep-alive flag from the request.
   * @param ctx    Service context providing access to ChatService.
   * @param pool   Thread pool for dispatching the blocking database write.
   * @return       201 Created with {"messageId": <id>} on success,
   *               400 Bad Request on malformed JSON or missing "content" field,
   *               500 Internal Server Error on unexpected engine failure.
   */
  net::awaitable<http::response<http::string_body>>
  sendMessage(ConversationId id, UserId userId,
              const http::request<http::string_body> &req,
              unsigned ver, bool ka,
              ServiceContext &ctx, net::thread_pool &pool);
};
