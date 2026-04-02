/**
 * @file Messages.h
 * @brief Handler for /messages — chat conversations and messages.
 * @author Shane Edelstein, Kalan Roye
 */
#pragma once

#include "EndpointHandler.h"

/// @brief Handles requests to /messages and /messages/{id}.
class MessagesHandler : public EndpointHandler
{
public:
  net::awaitable<http::response<http::string_body>>
  handle(const http::request<http::string_body> &req,
         const std::vector<std::string> &path_parts,
         ServiceContext &ctx,
         net::thread_pool &pool,
         const std::optional<AuthInfo> &auth) override;

private:
  // GET /messages — list conversations for the authenticated user
  net::awaitable<http::response<http::string_body>>
  listConversations(UserId userId, unsigned ver, bool ka,
                    ServiceContext &ctx, net::thread_pool &pool);

  // POST /messages — start a new conversation
  net::awaitable<http::response<http::string_body>>
  startConversation(UserId userId, const http::request<http::string_body> &req,
                    unsigned ver, bool ka,
                    ServiceContext &ctx, net::thread_pool &pool);

  // GET /messages/{id} — get full thread
  net::awaitable<http::response<http::string_body>>
  getThread(ConversationId id, UserId userId, unsigned ver, bool ka,
            ServiceContext &ctx, net::thread_pool &pool);

  // POST /messages/{id} — send a message to existing conversation
  net::awaitable<http::response<http::string_body>>
  sendMessage(ConversationId id, UserId userId,
              const http::request<http::string_body> &req,
              unsigned ver, bool ka,
              ServiceContext &ctx, net::thread_pool &pool);
};
