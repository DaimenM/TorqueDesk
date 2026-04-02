/**
 * @file Reviews.h
 * @brief Handler for /reviews — create only (reviews are immutable).
 * @author Shane Edelstein, Kalan Roye
 */
#pragma once

#include "EndpointHandler.h"

/// @brief Handles requests to /reviews.
class ReviewsHandler : public EndpointHandler
{
public:
  net::awaitable<http::response<http::string_body>>
  handle(const http::request<http::string_body> &req,
         const std::vector<std::string> &path_parts,
         ServiceContext &ctx,
         net::thread_pool &pool,
         const std::optional<AuthInfo> &auth) override;

private:
  // POST /reviews
  net::awaitable<http::response<http::string_body>>
  createReview(const http::request<http::string_body> &req,
               unsigned ver,
               bool ka,
               ServiceContext &ctx,
               net::thread_pool &pool,
               const std::optional<AuthInfo> &auth);
};
