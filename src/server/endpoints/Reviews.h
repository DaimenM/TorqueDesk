/**
 * @file Reviews.h
 * @brief Handler for /reviews — create only (reviews are immutable).
 * @author Shane Edelstein, Kalan Roye
 */
#pragma once

#include "EndpointHandler.h"

/**
 * @brief HTTP endpoint handler for the /reviews resource group.
 *
 * Reviews are intentionally write-once: once submitted, they cannot be edited
 * or deleted. This immutability is a deliberate design choice to preserve trust
 * in the review system — mechanics cannot pressure customers to retract negative
 * feedback, and customers cannot retroactively alter ratings.
 *
 * As a result, this handler exposes only a single operation: POST /reviews to
 * create a new review. Attempts to DELETE a review are explicitly rejected with
 * a 405 and a descriptive message rather than a generic 404, so callers
 * understand the constraint is intentional.
 *
 * Only authenticated users with the CUSTOMER role may submit reviews. This
 * prevents mechanics from reviewing other mechanics or themselves.
 *
 * Blocking database calls are offloaded to a Boost.Asio thread pool so the
 * coroutine I/O thread is never stalled.
 */
class ReviewsHandler : public EndpointHandler
{
public:
  /**
   * @brief Routes an incoming HTTP request to the appropriate review operation.
   *
   * Dispatches based on path depth and HTTP method:
   *   - 1 part + POST   → createReview
   *   - 1 part + non-POST → 405 Method Not Allowed
   *   - 2 parts + DELETE  → 405 with "Reviews are immutable" (explicit rejection)
   *
   * Returns 404 Not Found for any other path combination.
   *
   * @param req        The full incoming HTTP request.
   * @param path_parts URL path segments after the handler prefix
   *                   (e.g. {"reviews"} or {"reviews", "7"}).
   * @param ctx        Service context holding references to all engine services.
   * @param pool       Thread pool used to dispatch blocking database calls.
   * @param auth       Decoded JWT auth info; must be present with CUSTOMER role to create a review.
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
   * @brief Creates a new review submitted by an authenticated customer.
   *
   * Enforces role-based access control before any parsing: the caller must be
   * authenticated with the CUSTOMER role. Mechanics are explicitly excluded to
   * prevent conflicts of interest (e.g., a mechanic reviewing themselves or
   * a competitor). The reviewer's identity is always taken from the JWT —
   * the request body cannot supply a different customerId.
   *
   * Parses the request body as a ReviewCreate DTO and delegates to
   * CustomerService::submitReview on the thread pool. If the engine reports a
   * UNIQUE constraint violation, the handler returns 409 Conflict rather than
   * swallowing the duplicate as a success — each customer may review a given
   * mechanic or job only once, and a conflict indicates a genuine duplicate
   * submission rather than a benign retry.
   *
   * @param req  The HTTP request whose body contains the ReviewCreate JSON payload.
   * @param ver  HTTP version of the request.
   * @param ka   Keep-alive flag from the request.
   * @param ctx  Service context providing access to CustomerService.
   * @param pool Thread pool for dispatching the blocking database write.
   * @param auth Decoded JWT auth info; must be present and have role CUSTOMER.
   * @return     201 Created with {"reviewId": <id>} on success,
   *             400 Bad Request on malformed JSON or invalid review fields,
   *             403 Forbidden if the caller is not an authenticated customer,
   *             409 Conflict if a review from this customer already exists for the target,
   *             500 Internal Server Error on unexpected engine failure.
   */
  net::awaitable<http::response<http::string_body>>
  createReview(const http::request<http::string_body> &req,
               unsigned ver,
               bool ka,
               ServiceContext &ctx,
               net::thread_pool &pool,
               const std::optional<AuthInfo> &auth);
};
