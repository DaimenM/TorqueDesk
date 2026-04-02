/**
 * @file Reviews.cpp
 * @brief Review endpoint implementation — create only (immutable reviews).
 * @author Shane Edelstein, Kalan Roye
 */
#include "Reviews.h"

net::awaitable<http::response<http::string_body>>
ReviewsHandler::handle(const http::request<http::string_body> &req,
                       const std::vector<std::string> &path_parts,
                       ServiceContext &ctx,
                       net::thread_pool &pool,
                       const std::optional<AuthInfo> &auth)
{
  const unsigned ver = req.version();
  const bool ka = req.keep_alive();

  // POST /reviews — the only supported operation on the collection
  if (path_parts.size() == 1 && path_parts[0] == "reviews")
  {
    if (req.method() != http::verb::post)
      co_return http_utils::make_error(http::status::method_not_allowed,
                                       "Method not allowed", ver, ka);
    co_return co_await createReview(req, ver, ka, ctx, pool, auth);
  }

  // DELETE /reviews/{id} is intercepted explicitly with a descriptive message
  // rather than falling through to a generic 404. This makes the immutability
  // constraint visible to API consumers: a 405 with "Reviews are immutable"
  // signals an intentional policy, not a missing feature or routing gap.
  if (path_parts.size() == 2 && path_parts[0] == "reviews" && req.method() == http::verb::delete_)
  {
    co_return http_utils::make_error(http::status::method_not_allowed,
                                     "Reviews are immutable", ver, ka);
  }

  co_return http_utils::make_error(http::status::not_found,
                                   "Not found", ver, ka);
}

// POST /reviews
net::awaitable<http::response<http::string_body>>
ReviewsHandler::createReview(const http::request<http::string_body> &req,
                             unsigned ver, bool ka,
                             ServiceContext &ctx,
                             net::thread_pool &pool,
                             const std::optional<AuthInfo> &auth)
{
  // Role check, not just an auth check. Verifying that the caller is a CUSTOMER
  // (rather than just any authenticated user) prevents mechanics from submitting
  // reviews — a mechanic reviewing a job they worked on, or reviewing another
  // mechanic, would undermine the integrity of the rating system.
  if (!auth.has_value() || auth->role != UserRole::CUSTOMER)
  {
    co_return http_utils::make_error(http::status::forbidden,
                                     "Only customers can submit reviews", ver, ka);
  }

  // Phase 1: raw JSON parse. Failure here means the body is not valid JSON.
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

  // Phase 2: DTO deserialization. The JSON is valid but may have missing or
  // wrong-typed fields. A separate catch gives a more specific error message
  // than the generic parse failure above.
  ReviewCreate review;
  try
  {
    review = body.get<ReviewCreate>();
  }
  catch (const std::exception &e)
  {
    co_return http_utils::make_error(http::status::bad_request,
                                     std::string("Invalid review data: ") + e.what(), ver, ka);
  }

  struct Result
  {
    ReviewId reviewId{-1};
    std::string error;
  };

  // The reviewer's identity is always taken from the JWT, not from the request
  // body. This ensures a customer cannot submit a review attributed to a
  // different user by supplying a foreign customerId in the payload.
  const UserId customerId = auth->userId;

  auto res = co_await net::co_spawn(
      pool,
      [&ctx, customerId, review]() -> net::awaitable<Result>
      {
        Result r;
        try
        {
          r.reviewId = ctx.customerService.submitReview(customerId, review);
        }
        catch (const std::exception &e)
        {
          r.error = e.what();
        }
        co_return r;
      },
      net::use_awaitable);

  if (!res.error.empty())
  {
    // A UNIQUE constraint violation means this customer already reviewed the
    // same target (mechanic or job). Unlike the Jobs handler, which swallows
    // UNIQUE errors as idempotent success, duplicate reviews are surfaced as
    // 409 Conflict. The distinction is intentional: a duplicate job creation
    // on retry is a safe no-op, but a duplicate review indicates the client
    // is attempting to submit a second rating, which the system explicitly
    // disallows to preserve rating integrity.
    const auto status = res.error.find("UNIQUE") != std::string::npos
                            ? http::status::conflict
                            : http::status::bad_request;
    co_return http_utils::make_error(status, res.error, ver, ka);
  }

  co_return http_utils::make_json_response(http::status::created,
                                           json{{"reviewId", res.reviewId}}, ver, ka);
}
