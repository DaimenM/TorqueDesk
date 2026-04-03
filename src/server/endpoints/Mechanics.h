/**
 * @file Mechanics.h
 * @brief Handler for /mechanics — search, profile, jobs, appointments, reviews.
 * @author Shane Edelstein, Kalan Roye
 */
#pragma once

#include "EndpointHandler.h"

/**
 * @brief HTTP endpoint handler for the /mechanics resource group.
 *
 * Manages two tiers of access under the /mechanics prefix:
 *   - Public routes (no auth required): search and profile lookup. Any client
 *     may discover mechanics and read their public profiles.
 *   - Mechanic-owned routes (auth required, caller must be the mechanic):
 *     open jobs, completed jobs, incoming appointment requests, reviews,
 *     and monthly earnings.
 *     These routes are gated by canAccessMechanicRoute, which verifies that
 *     the JWT belongs to a MECHANIC whose userId matches the path ID.
 *
 * Blocking database calls are offloaded to a Boost.Asio thread pool so the
 * coroutine I/O thread is never stalled.
 */
class MechanicsHandler : public EndpointHandler
{
public:
       /**
        * @brief Routes an incoming HTTP request to the appropriate mechanic operation.
        *
        * Dispatches on URL path depth and HTTP method:
        *   - 1 part  + GET             → search
        *   - 2 parts + GET             → getProfile
        *   - 2 parts + PUT             → updateProfile
        *   - 3 parts + GET + "jobs"              → listOpenJobs
        *   - 3 parts + GET + "completed-jobs"    → listCompletedJobs
        *   - 3 parts + GET + "appointments"      → listMechanicAppts
        *   - 3 parts + GET + "reviews"           → listMechanicReviews
        *   - 3 parts + GET + "monthly-earnings"  → getMonthlyEarnings
        *
        * Returns 405 Method Not Allowed when the path is valid but the verb is
        * not recognised, and 404 Not Found for unknown path combinations.
        *
        * @param req        The full incoming HTTP request.
        * @param path_parts URL path segments after the handler prefix
        *                   (e.g. {"mechanics", "4", "jobs"}).
        * @param ctx        Service context holding references to all engine services.
        * @param pool       Thread pool used to dispatch blocking database calls.
        * @param auth       Decoded JWT auth info; may be empty for unauthenticated requests.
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
        * @brief Searches for mechanics matching optional filter criteria.
        *
        * Parses the query string for two optional parameters:
        *   - "specialty": a string filter applied against the mechanic's specialty field
        *   - "maxDistanceKm": a floating-point radius limit
        * Both filters are passed to MechanicService::searchMechanics on the thread
        * pool. If neither is provided, all mechanics are returned.
        *
        * This is a public endpoint — no authentication is required.
        *
        * @param ver  HTTP version of the request.
        * @param ka   Keep-alive flag from the request.
        * @param req  The full HTTP request, used to extract the query string.
        * @param ctx  Service context providing access to MechanicService.
        * @param pool Thread pool for dispatching the blocking database read.
        * @return     200 OK with a JSON array of MechanicDTO objects,
        *             400 Bad Request if maxDistanceKm cannot be parsed as a double,
        *             500 Internal Server Error on unexpected engine failure.
        */
       net::awaitable<http::response<http::string_body>>
       search(unsigned ver, bool ka, const http::request<http::string_body> &req,
              ServiceContext &ctx, net::thread_pool &pool);

       /**
        * @brief Retrieves the public profile of a mechanic by their unique ID.
        *
        * Calls MechanicService::getMechanicProfile on the thread pool and serializes
        * the resulting MechanicDTO to JSON. Returns 404 if no mechanic with the given
        * ID exists.
        *
        * This is a public endpoint — no authentication is required.
        *
        * @param id   The mechanic ID parsed from the URL path.
        * @param ver  HTTP version of the request.
        * @param ka   Keep-alive flag from the request.
        * @param ctx  Service context providing access to MechanicService.
        * @param pool Thread pool for dispatching the blocking database read.
        * @return     200 OK with the serialized MechanicDTO on success,
        *             404 Not Found if the mechanic does not exist,
        *             500 Internal Server Error on unexpected engine failure.
        */
       net::awaitable<http::response<http::string_body>>
       getProfile(MechanicId id, unsigned ver, bool ka,
                  ServiceContext &ctx, net::thread_pool &pool);

       /**
        * @brief Updates mutable fields on a mechanic's profile.
        *
        * Parses the request body as a MechanicUpdateDTO and calls
        * MechanicService::updateMechanicProfile on the thread pool.
        *
        * @param id   The mechanic ID parsed from the URL path.
        * @param req  The HTTP request whose body contains the MechanicUpdateDTO JSON payload.
        * @param ver  HTTP version of the request.
        * @param ka   Keep-alive flag from the request.
        * @param ctx  Service context providing access to MechanicService.
        * @param pool Thread pool for dispatching the blocking database write.
        * @return     200 OK with {"message": "Mechanic profile updated"} on success,
        *             400 Bad Request on malformed JSON body,
        *             500 Internal Server Error on unexpected engine failure.
        */
       net::awaitable<http::response<http::string_body>>
       updateProfile(MechanicId id, const http::request<http::string_body> &req,
                     unsigned ver, bool ka,
                     ServiceContext &ctx, net::thread_pool &pool);

       /**
        * @brief Returns all open (in-progress) jobs assigned to a mechanic.
        *
        * Calls MechanicService::listOpenJobs on the thread pool and serializes the
        * result as a JSON array. An empty array is valid if the mechanic has no
        * active jobs. Requires the caller to be authenticated as the mechanic
        * identified by the path ID.
        *
        * @param id   The mechanic ID parsed from the URL path.
        * @param ver  HTTP version of the request.
        * @param ka   Keep-alive flag from the request.
        * @param ctx  Service context providing access to MechanicService.
        * @param pool Thread pool for dispatching the blocking database read.
        * @param auth Decoded JWT auth info; must be present and match the mechanic's ID.
        * @return     200 OK with a JSON array of JobDTO objects,
        *             403 Forbidden if the caller is not the authenticated owner,
        *             500 Internal Server Error on unexpected engine failure.
        */
       net::awaitable<http::response<http::string_body>>
       listOpenJobs(MechanicId id, unsigned ver, bool ka,
                    ServiceContext &ctx, net::thread_pool &pool,
                    const std::optional<AuthInfo> &auth);

       /**
        * @brief Returns all completed jobs for a mechanic, used for history and invoicing.
        *
        * Calls MechanicService::listCompletedJobs on the thread pool and serializes
        * the result as a JSON array. Requires the caller to be authenticated as the
        * mechanic identified by the path ID.
        *
        * @param id   The mechanic ID parsed from the URL path.
        * @param ver  HTTP version of the request.
        * @param ka   Keep-alive flag from the request.
        * @param ctx  Service context providing access to MechanicService.
        * @param pool Thread pool for dispatching the blocking database read.
        * @param auth Decoded JWT auth info; must be present and match the mechanic's ID.
        * @return     200 OK with a JSON array of JobDTO objects,
        *             403 Forbidden if the caller is not the authenticated owner,
        *             500 Internal Server Error on unexpected engine failure.
        */
       net::awaitable<http::response<http::string_body>>
       listCompletedJobs(MechanicId id, unsigned ver, bool ka,
                         ServiceContext &ctx, net::thread_pool &pool,
                         const std::optional<AuthInfo> &auth);

       /**
        * @brief Returns all pending appointment requests directed at a mechanic.
        *
        * Calls MechanicService::listIncomingRequests on the thread pool and serializes
        * the result as a JSON array. Requires the caller to be authenticated as the
        * mechanic identified by the path ID.
        *
        * @param id   The mechanic ID parsed from the URL path.
        * @param ver  HTTP version of the request.
        * @param ka   Keep-alive flag from the request.
        * @param ctx  Service context providing access to MechanicService.
        * @param pool Thread pool for dispatching the blocking database read.
        * @param auth Decoded JWT auth info; must be present and match the mechanic's ID.
        * @return     200 OK with a JSON array of AppointmentDTO objects,
        *             403 Forbidden if the caller is not the authenticated owner,
        *             500 Internal Server Error on unexpected engine failure.
        */
       net::awaitable<http::response<http::string_body>>
       listMechanicAppts(MechanicId id, unsigned ver, bool ka,
                         ServiceContext &ctx, net::thread_pool &pool,
                         const std::optional<AuthInfo> &auth);

       /**
        * @brief Returns all reviews written about a mechanic.
        *
        * Calls MechanicService::listMyReviews on the thread pool and serializes the
        * result as a JSON array. An empty array is valid if the mechanic has received
        * no reviews yet. Requires the caller to be authenticated as the mechanic
        * identified by the path ID.
        *
        * @param id   The mechanic ID parsed from the URL path.
        * @param ver  HTTP version of the request.
        * @param ka   Keep-alive flag from the request.
        * @param ctx  Service context providing access to MechanicService.
        * @param pool Thread pool for dispatching the blocking database read.
        * @param auth Decoded JWT auth info; must be present and match the mechanic's ID.
        * @return     200 OK with a JSON array of ReviewDTO objects,
        *             403 Forbidden if the caller is not the authenticated owner,
        *             500 Internal Server Error on unexpected engine failure.
        */
       net::awaitable<http::response<http::string_body>>
       listMechanicReviews(MechanicId id, unsigned ver, bool ka,
                           ServiceContext &ctx, net::thread_pool &pool,
                           const std::optional<AuthInfo> &auth);

       /**
        * @brief Returns the mechanic's labour earnings for the current month.
        *
        * Requires the caller to be authenticated as the mechanic identified by
        * the path ID.
        *
        * @param id   The mechanic ID parsed from the URL path.
        * @param ver  HTTP version of the request.
        * @param ka   Keep-alive flag from the request.
        * @param ctx  Service context providing access to MechanicService.
        * @param pool Thread pool for dispatching the blocking database read.
        * @param auth Decoded JWT auth info; must be present and match the mechanic's ID.
        * @return     200 OK with {"totalEarnings": number},
        *             403 Forbidden if the caller is not the authenticated owner,
        *             500 Internal Server Error on unexpected engine failure.
        */
       net::awaitable<http::response<http::string_body>>
       getMonthlyEarnings(MechanicId id, unsigned ver, bool ka,
                          ServiceContext &ctx, net::thread_pool &pool,
                          const std::optional<AuthInfo> &auth);
};
