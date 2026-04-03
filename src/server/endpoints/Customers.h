/**
 * @file Customers.h
 * @brief Handler for /auth/* (register, login, logout) and /users/{id}/*
 *        (profile, vehicles, symptoms, appointments, reviews, password).
 * @author Shane Edelstein, Kalan Roye
 */
#pragma once

#include "EndpointHandler.h"

/**
 * @brief HTTP endpoint handler for authentication and user-profile operations.
 *
 * Covers two distinct URL prefixes that share the same handler because they
 * are tightly coupled to the customer/user domain:
 *   - /auth/register, /auth/login, /auth/logout — unauthenticated auth flows
 *   - /users/{id}/...                           — authenticated per-user CRUD
 *
 * All /users/{id} routes enforce ownership: the authenticated user's ID must
 * match the ID in the URL path. Blocking database calls are offloaded to a
 * Boost.Asio thread pool so the coroutine I/O thread is never stalled.
 */
class CustomersHandler : public EndpointHandler
{
public:
  /**
   * @brief Routes an incoming HTTP request to the appropriate auth or user operation.
   *
   * Checks path_parts[0] to decide between the /auth and /users sub-trees,
   * then further dispatches on path depth and HTTP method:
   *   - /auth/register  POST  → registerUser
   *   - /auth/login     POST  → loginUser
   *   - /auth/logout    POST  → logoutUser
   *   - /users/{id}     GET   → getUser
   *   - /users/{id}     PATCH → updateUser
   *   - /users/{id}     DELETE→ deleteUser
   *   - /users/{id}/password    PATCH → updatePassword
   *   - /users/{id}/vehicles    GET   → getVehiclesForUser
   *   - /users/{id}/vehicles    POST  → addVehicleForUser
   *   - /users/{id}/symptoms    GET   → getSymptomFormsForUser
   *   - /users/{id}/appointments GET  → getAppointmentsForUser
   *   - /users/{id}/jobs        GET   → getJobsForUser
   *   - /users/{id}/reviews     GET   → getReviewsByUser
   *   - /users/{id}/favorites   GET   → getFavoriteMechanics
   *   - /users/{id}/favorites/{mechanicId} POST   → addFavoriteMechanic
   *   - /users/{id}/favorites/{mechanicId} DELETE → removeFavoriteMechanic
   * All /users/{id} routes require a valid JWT whose userId matches the path ID.
   *
   * @param req        The full incoming HTTP request.
   * @param path_parts URL path segments after the handler prefix.
   * @param ctx        Service context holding references to all engine services.
   * @param pool       Thread pool used to dispatch blocking database calls.
   * @param auth       Decoded JWT auth info; empty for unauthenticated requests.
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
   * @brief Registers a new user account (customer or mechanic).
   *
   * Parses the request body for required fields (email, password) and optional
   * fields (fullName, phone, role). Creates a customer profile unconditionally,
   * then additionally creates a mechanic profile if role == "mechanic". The
   * mechanic profile creation is non-fatal — a failure there is swallowed so
   * that the base account registration is not rolled back. On success, a JWT is
   * generated and returned alongside the session DTO.
   *
   * @param req  The HTTP request whose body contains the registration JSON payload.
   * @param ver  HTTP version of the request.
   * @param ka   Keep-alive flag from the request.
   * @param ctx  Service context providing access to CustomerService and MechanicService.
   * @param pool Thread pool for dispatching blocking database writes.
   * @return     201 Created with an AuthResult DTO (token + session) on success,
   *             400 Bad Request on missing/invalid fields or business rule violation,
   *             500 Internal Server Error on unexpected engine failure.
   */
  net::awaitable<http::response<http::string_body>>
  registerUser(const http::request<http::string_body> &req,
               unsigned ver, bool ka,
               ServiceContext &ctx, net::thread_pool &pool);

  /**
   * @brief Authenticates a user with email and password, returning a JWT.
   *
   * Delegates credential verification (including Argon2id hash comparison) to
   * AuthService::loginUser on the thread pool. On success, generates a JWT and
   * returns it alongside a session DTO. Returns 401 if the credentials are
   * invalid rather than 404, to avoid leaking whether the email exists.
   *
   * @param req  The HTTP request whose body contains {"email": ..., "password": ...}.
   * @param ver  HTTP version of the request.
   * @param ka   Keep-alive flag from the request.
   * @param ctx  Service context providing access to AuthService.
   * @param pool Thread pool for dispatching the blocking credential check.
   * @return     200 OK with an AuthResult DTO (token + session) on success,
   *             400 Bad Request if email or password fields are missing,
   *             401 Unauthorized if credentials do not match,
   *             500 Internal Server Error on unexpected engine failure.
   */
  net::awaitable<http::response<http::string_body>>
  loginUser(const http::request<http::string_body> &req,
            unsigned ver, bool ka,
            ServiceContext &ctx, net::thread_pool &pool);

  /**
   * @brief Performs a stateless logout, acknowledging the client's intent to discard its token.
   *
   * Because the server uses stateless JWT authentication, there is no server-side
   * session to invalidate. This endpoint exists so the client has a consistent
   * call to make on logout; the server simply responds with a success message.
   * The client is responsible for discarding the token locally.
   *
   * @param ver HTTP version of the request.
   * @param ka  Keep-alive flag from the request.
   * @return    200 OK with {"success": true, "message": "Logged out"}.
   */
  net::awaitable<http::response<http::string_body>>
  logoutUser(unsigned ver, bool ka);

  /**
   * @brief Retrieves the profile of an authenticated user.
   *
   * Calls CustomerService::getCustomerProfile on the thread pool and serializes
   * the result. Returns 404 if the user ID does not exist (which should not occur
   * for a valid JWT, but is handled defensively).
   *
   * @param userId The user ID parsed from the URL path and verified against the JWT.
   * @param ver    HTTP version of the request.
   * @param ka     Keep-alive flag from the request.
   * @param ctx    Service context providing access to CustomerService.
   * @param pool   Thread pool for dispatching the blocking database read.
   * @return       200 OK with a serialized CustomerDTO on success,
   *               404 Not Found if the user does not exist,
   *               500 Internal Server Error on unexpected engine failure.
   */
  net::awaitable<http::response<http::string_body>>
  getUser(UserId userId, unsigned ver, bool ka,
          ServiceContext &ctx, net::thread_pool &pool);

  /**
   * @brief Updates mutable fields on an authenticated user's profile.
   *
   * Parses the request body as a CustomerProfileUpdate DTO (only provided
   * fields are updated; absent fields are left unchanged by the engine).
   * Returns 404 if no matching user was found or if the update produced
   * no affected rows.
   *
   * @param userId The user ID parsed from the URL path and verified against the JWT.
   * @param req    The HTTP request whose body contains the CustomerProfileUpdate JSON payload.
   * @param ver    HTTP version of the request.
   * @param ka     Keep-alive flag from the request.
   * @param ctx    Service context providing access to CustomerService.
   * @param pool   Thread pool for dispatching the blocking database write.
   * @return       200 OK with {"message": "User updated"} on success,
   *               400 Bad Request on invalid JSON body,
   *               404 Not Found if the user does not exist or no changes were applied,
   *               500 Internal Server Error on unexpected engine failure.
   */
  net::awaitable<http::response<http::string_body>>
  updateUser(UserId userId, const http::request<http::string_body> &req,
             unsigned ver, bool ka,
             ServiceContext &ctx, net::thread_pool &pool);

  /**
   * @brief Permanently deletes an authenticated user's account.
   *
   * Calls CustomerService::deleteCustomerProfile on the thread pool. If the
   * engine reports that no row was affected, returns 404.
   *
   * @param userId The user ID parsed from the URL path and verified against the JWT.
   * @param ver    HTTP version of the request.
   * @param ka     Keep-alive flag from the request.
   * @param ctx    Service context providing access to CustomerService.
   * @param pool   Thread pool for dispatching the blocking database delete.
   * @return       200 OK with {"message": "User deleted"} on success,
   *               404 Not Found if the user does not exist,
   *               500 Internal Server Error on unexpected engine failure.
   */
  net::awaitable<http::response<http::string_body>>
  deleteUser(UserId userId, unsigned ver, bool ka,
             ServiceContext &ctx, net::thread_pool &pool);

  /**
   * @brief Changes the password for an authenticated user.
   *
   * Accepts a plain-text password in the request body, delegates hashing to
   * AuthService::hashPassword, then stores the resulting hash via
   * CustomerService::updateCustomerPasswordHash. The plain-text password is
   * never persisted.
   *
   * @param userId      The user ID parsed from the URL path and verified against the JWT.
   * @param req         The HTTP request whose body contains {"password": "<new plain-text>"}.
   * @param ver         HTTP version of the request.
   * @param ka          Keep-alive flag from the request.
   * @param ctx         Service context providing access to CustomerService and AuthService.
   * @param pool        Thread pool for dispatching the blocking hash + write operations.
   * @return            200 OK with {"message": "Password updated"} on success,
   *                    400 Bad Request if the "password" field is missing or not a string,
   *                    404 Not Found if the user does not exist,
   *                    500 Internal Server Error on unexpected engine failure.
   */
  net::awaitable<http::response<http::string_body>>
  updatePassword(UserId userId, const http::request<http::string_body> &req,
                 unsigned ver, bool ka,
                 ServiceContext &ctx, net::thread_pool &pool);

  /**
   * @brief Returns all vehicles registered to an authenticated user.
   *
   * Calls CustomerService::listVehicles on the thread pool and serializes the
   * result as a JSON array. An empty array is a valid response if the user
   * has no registered vehicles.
   *
   * @param userId The user ID parsed from the URL path and verified against the JWT.
   * @param ver    HTTP version of the request.
   * @param ka     Keep-alive flag from the request.
   * @param ctx    Service context providing access to CustomerService.
   * @param pool   Thread pool for dispatching the blocking database read.
   * @return       200 OK with a JSON array of VehicleDTO objects,
   *               500 Internal Server Error on unexpected engine failure.
   */
  net::awaitable<http::response<http::string_body>>
  getVehiclesForUser(UserId userId, unsigned ver, bool ka,
                     ServiceContext &ctx, net::thread_pool &pool);

  /**
   * @brief Registers a new vehicle under an authenticated user's account.
   *
   * Parses the request body as a VehicleCreate DTO and calls
   * CustomerService::addVehicle on the thread pool. Returns the new vehicle's
   * ID on success.
   *
   * @param userId The user ID parsed from the URL path and verified against the JWT.
   * @param req    The HTTP request whose body contains the VehicleCreate JSON payload.
   * @param ver    HTTP version of the request.
   * @param ka     Keep-alive flag from the request.
   * @param ctx    Service context providing access to CustomerService.
   * @param pool   Thread pool for dispatching the blocking database write.
   * @return       201 Created with {"vehicleId": <id>} on success,
   *               400 Bad Request on invalid payload or business rule violation,
   *               500 Internal Server Error on unexpected engine failure.
   */
  net::awaitable<http::response<http::string_body>>
  addVehicleForUser(UserId userId, const http::request<http::string_body> &req,
                    unsigned ver, bool ka,
                    ServiceContext &ctx, net::thread_pool &pool);

  /**
   * @brief Returns all symptom forms submitted by an authenticated user.
   *
   * Calls CustomerService::listSymptomForms on the thread pool and serializes
   * the result as a JSON array. An empty array is valid if no forms exist yet.
   *
   * @param userId The user ID parsed from the URL path and verified against the JWT.
   * @param ver    HTTP version of the request.
   * @param ka     Keep-alive flag from the request.
   * @param ctx    Service context providing access to CustomerService.
   * @param pool   Thread pool for dispatching the blocking database read.
   * @return       200 OK with a JSON array of SymptomFormDTO objects,
   *               500 Internal Server Error on unexpected engine failure.
   */
  net::awaitable<http::response<http::string_body>>
  getSymptomFormsForUser(UserId userId, unsigned ver, bool ka,
                         ServiceContext &ctx, net::thread_pool &pool);

  /**
   * @brief Returns all appointments associated with an authenticated user.
   *
   * Calls CustomerService::listAppointments on the thread pool and serializes
   * the result as a JSON array. Works for both customers (appointments they
   * booked) and mechanics (appointments assigned to them), as the engine
   * filters by userId regardless of role.
   *
   * @param userId The user ID parsed from the URL path and verified against the JWT.
   * @param ver    HTTP version of the request.
   * @param ka     Keep-alive flag from the request.
   * @param ctx    Service context providing access to CustomerService.
   * @param pool   Thread pool for dispatching the blocking database read.
   * @return       200 OK with a JSON array of AppointmentDTO objects,
   *               500 Internal Server Error on unexpected engine failure.
   */
  net::awaitable<http::response<http::string_body>>
  getAppointmentsForUser(UserId userId, unsigned ver, bool ka,
                         ServiceContext &ctx, net::thread_pool &pool);

  /**
   * @brief Returns all jobs associated with an authenticated user.
   *
   * Calls CustomerService::listJobs on the thread pool and serializes the
   * result as a JSON array. An empty array is valid if no jobs have been
   * opened for this user.
   *
   * @param userId The user ID parsed from the URL path and verified against the JWT.
   * @param ver    HTTP version of the request.
   * @param ka     Keep-alive flag from the request.
   * @param ctx    Service context providing access to CustomerService.
   * @param pool   Thread pool for dispatching the blocking database read.
   * @return       200 OK with a JSON array of JobDTO objects,
   *               500 Internal Server Error on unexpected engine failure.
   */
  net::awaitable<http::response<http::string_body>>
  getJobsForUser(UserId userId, unsigned ver, bool ka,
                 ServiceContext &ctx, net::thread_pool &pool);

  /**
   * @brief Returns all reviews written by an authenticated user.
   *
   * Calls CustomerService::listMyReviews on the thread pool and serializes
   * the result as a JSON array. An empty array is valid if the user has not
   * written any reviews yet.
   *
   * @param userId The user ID parsed from the URL path and verified against the JWT.
   * @param ver    HTTP version of the request.
   * @param ka     Keep-alive flag from the request.
   * @param ctx    Service context providing access to CustomerService.
   * @param pool   Thread pool for dispatching the blocking database read.
   * @return       200 OK with a JSON array of ReviewDTO objects,
   *               500 Internal Server Error on unexpected engine failure.
   */
  net::awaitable<http::response<http::string_body>>
  getReviewsByUser(UserId userId, unsigned ver, bool ka,
                   ServiceContext &ctx, net::thread_pool &pool);

  /**
   * @brief Returns the list of mechanic IDs favorited by an authenticated user.
   *
   * Calls CustomerService::listFavoriteMechanics on the thread pool and serializes
   * the result as a JSON array of mechanic IDs. An empty array is valid if the user has not favorited any mechanics yet.
   *
   * @param userId The user ID parsed from the URL path and verified against the JWT.
   * @param ver    HTTP version of the request.
   * @param ka     Keep-alive flag from the request.
   * @param ctx    Service context providing access to CustomerService.
   * @param pool   Thread pool for dispatching the blocking database read.
   * @return       200 OK with a JSON array of mechanic IDs,
   *               400 Bad Request if the user ID is invalid,
   *               500 Internal Server Error on unexpected engine failure.
   */
  net::awaitable<http::response<http::string_body>>
  getFavoriteMechanics(UserId userId, unsigned ver, bool ka,
                       ServiceContext &ctx, net::thread_pool &pool);

  /**
   * @brief Adds a mechanic to the authenticated user's list of favorites.
   *
   * Calls CustomerService::addFavoriteMechanic on the thread pool. Returns 400 if the user ID or mechanic ID is invalid, or if the mechanic is already favorited.
   *
   * @param userId The user ID parsed from the URL path and verified against the JWT.
   * @param mechanicId The mechanic ID parsed from the URL path.
   * @param ver    HTTP version of the request.
   * @param ka     Keep-alive flag from the request.
   * @param ctx    Service context providing access to CustomerService.
   * @param pool   Thread pool for dispatching the blocking database write.
   * @return       201 Created with {"ok": true} on success,
   *               400 Bad Request if the user ID or mechanic ID is invalid, or if the mechanic is already favorited,
   *               500 Internal Server Error on unexpected engine failure.
   */
  net::awaitable<http::response<http::string_body>>
  addFavoriteMechanic(UserId userId, MechanicId mechanicId,
                      unsigned ver, bool ka,
                      ServiceContext &ctx, net::thread_pool &pool);

  /**
   * @brief Removes a mechanic from the authenticated user's list of favorites.
   *
   * Calls CustomerService::removeFavoriteMechanic on the thread pool. Returns 400 if the user ID or mechanic ID is invalid, or if the mechanic is not currently favorited.
   *
   * @param userId The user ID parsed from the URL path and verified against the JWT.
   * @param mechanicId The mechanic ID parsed from the URL path.
   * @param ver    HTTP version of the request.
   * @param ka     Keep-alive flag from the request.
   * @param ctx    Service context providing access to CustomerService.
   * @param pool   Thread pool for dispatching the blocking database write.
   * @return       200 OK with {"ok": true} on success,
   *               400 Bad Request if the user ID or mechanic ID is invalid, or if the mechanic is not currently favorited,
   *               500 Internal Server Error on unexpected engine failure
   */
  net::awaitable<http::response<http::string_body>>
  removeFavoriteMechanic(UserId userId, MechanicId mechanicId,
                         unsigned ver, bool ka,
                         ServiceContext &ctx, net::thread_pool &pool);
};
