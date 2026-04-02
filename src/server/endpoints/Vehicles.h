/**
 * @file Vehicles.h
 * @brief Handler for /vehicles/{id} and /vehicles/{id}/symptoms.
 * @author Shane Edelstein, Kalan Roye
 */
#pragma once

#include "EndpointHandler.h"

/**
 * @brief HTTP endpoint handler for the /vehicles resource group.
 *
 * Manages operations on individual vehicles and the symptom forms attached to
 * them. Vehicle creation is handled through the /users/{id}/vehicles route in
 * CustomersHandler; this handler owns operations on existing vehicles only.
 *
 * Two path shapes are supported:
 *   - /vehicles/{id}           — read, update, delete a specific vehicle
 *   - /vehicles/{id}/symptoms  — attach a new symptom form to a vehicle
 *
 * Authentication requirements are asymmetric across these two shapes:
 *   - /vehicles/{id} operations all require a valid JWT.
 *   - /vehicles/{id}/symptoms (POST) does not enforce auth.
 *
 * Ownership for write operations on /vehicles/{id} is enforced at the engine
 * layer: the authenticated user's ID is injected into the request DTO, and
 * CustomerService validates that the caller owns the vehicle before applying
 * any change. This means ownership errors surface as engine exceptions rather
 * than HTTP-layer checks.
 *
 * Blocking database calls are offloaded to a Boost.Asio thread pool so the
 * coroutine I/O thread is never stalled.
 */
class VehiclesHandler : public EndpointHandler
{
public:
  /**
   * @brief Routes an incoming HTTP request to the appropriate vehicle operation.
   *
   * Dispatches on path depth first, then HTTP method:
   *   - 2 parts (auth required):
   *       - GET    → getVehicle
   *       - PATCH  → updateVehicle
   *       - DELETE → deleteVehicle
   *   - 3 parts + "symptoms" sub-resource (no auth required):
   *       - POST   → createSymptomForm
   *
   * Returns 401 Unauthorized for depth-2 requests without a JWT, 400 Bad
   * Request for a non-integer vehicle ID, 405 Method Not Allowed for
   * unrecognised verbs, and 404 Not Found for unknown path depths.
   *
   * @param req        The full incoming HTTP request.
   * @param path_parts URL path segments after the handler prefix
   *                   (e.g. {"vehicles", "5"} or {"vehicles", "5", "symptoms"}).
   * @param ctx        Service context holding references to all engine services.
   * @param pool       Thread pool used to dispatch blocking database calls.
   * @param auth       Decoded JWT auth info; required for /vehicles/{id} routes.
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
   * @brief Retrieves a single vehicle by its unique ID.
   *
   * Calls CustomerService::getVehicle on the thread pool. Distinguishes between
   * two failure modes via exception type: std::invalid_argument from the engine
   * maps to 400 Bad Request (invalid input), while std::runtime_error maps to
   * 404 Not Found (vehicle does not exist). This is more granular than the
   * single-exception pattern used in other handlers.
   *
   * @param id   The vehicle ID parsed from the URL path.
   * @param ver  HTTP version of the request.
   * @param ka   Keep-alive flag from the request.
   * @param ctx  Service context providing access to CustomerService.
   * @param pool Thread pool for dispatching the blocking database read.
   * @return     200 OK with the serialized VehicleDTO on success,
   *             400 Bad Request if the engine rejects the input as invalid,
   *             404 Not Found if the vehicle does not exist,
   *             500 Internal Server Error on unexpected engine failure.
   */
  net::awaitable<http::response<http::string_body>>
  getVehicle(VehicleId id, unsigned ver, bool ka,
             ServiceContext &ctx, net::thread_pool &pool);

  /**
   * @brief Updates mutable fields on an existing vehicle.
   *
   * Parses the request body as a VehicleUpdate DTO and injects the caller's
   * user ID (from the JWT) into the DTO's customerId field before passing it
   * to the engine. This injection ensures ownership is validated by
   * CustomerService against the authenticated caller, not a caller-supplied ID.
   *
   * Error classification is done inside the lambda by examining both exception
   * type and error message content, producing separate flags for bad-request,
   * forbidden, not-found, and generic-error conditions.
   *
   * @note The VehicleUpdate DTO deserialization is not wrapped in a try-catch.
   *       A wrong-typed JSON field will propagate as a 500 rather than a 400.
   *
   * @param id              The vehicle ID parsed from the URL path.
   * @param req             The HTTP request whose body contains the VehicleUpdate JSON payload.
   * @param ver             HTTP version of the request.
   * @param ka              Keep-alive flag from the request.
   * @param ctx             Service context providing access to CustomerService.
   * @param pool            Thread pool for dispatching the blocking database write.
   * @param requesterUserId The caller's user ID from the JWT; injected into the DTO for ownership validation.
   * @return                200 OK with {"message": "Vehicle updated"} on success,
   *                        400 Bad Request on malformed JSON or engine input validation failure,
   *                        403 Forbidden if the caller does not own the vehicle,
   *                        404 Not Found if the vehicle does not exist,
   *                        500 Internal Server Error on unexpected engine failure.
   */
  net::awaitable<http::response<http::string_body>>
  updateVehicle(VehicleId id, const http::request<http::string_body> &req,
                unsigned ver, bool ka,
                ServiceContext &ctx, net::thread_pool &pool,
                UserId requesterUserId);

  /**
   * @brief Permanently deletes a vehicle after verifying ownership.
   *
   * Performs a read-then-delete within the lambda: first fetches the vehicle to
   * check that its ownerId matches the requester, then calls removeVehicle if the
   * check passes. Both calls occur on the thread pool in the same lambda invocation.
   *
   * @note The ownership check and the delete are two separate database operations
   *       with no transaction between them. In principle a race condition exists
   *       (another request could transfer ownership between the check and the
   *       delete), though SQLite's single-writer model makes this unlikely in
   *       practice.
   *
   * @param id              The vehicle ID parsed from the URL path.
   * @param ver             HTTP version of the request.
   * @param ka              Keep-alive flag from the request.
   * @param ctx             Service context providing access to CustomerService.
   * @param pool            Thread pool for dispatching the blocking database operations.
   * @param requesterUserId The caller's user ID from the JWT; checked against the vehicle's ownerId.
   * @return                200 OK with {"message": "Vehicle deleted"} on success,
   *                        403 Forbidden if the caller does not own the vehicle,
   *                        404 Not Found if the vehicle does not exist,
   *                        500 Internal Server Error on unexpected engine failure.
   */
  net::awaitable<http::response<http::string_body>>
  deleteVehicle(VehicleId id, unsigned ver, bool ka,
                ServiceContext &ctx, net::thread_pool &pool,
                UserId requesterUserId);

  /**
   * @brief Creates a new symptom form and associates it with an existing vehicle.
   *
   * Parses the request body as a SymptomFormCreate DTO and calls
   * CustomerService::createSymptomForm on the thread pool. Returns the new form's
   * ID on success.
   *
   * @note No authentication is required for this route. Any caller who knows a
   *       vehicle ID can attach a symptom form to it. This is a known limitation.
   *
   * @param vehicleId The vehicle ID parsed from the URL path; the form is linked to this vehicle.
   * @param req       The HTTP request whose body contains the SymptomFormCreate JSON payload.
   * @param ver       HTTP version of the request.
   * @param ka        Keep-alive flag from the request.
   * @param ctx       Service context providing access to CustomerService.
   * @param pool      Thread pool for dispatching the blocking database write.
   * @return          200 OK with {"symptomFormId": <id>} on success,
   *                  400 Bad Request on malformed JSON, missing fields, or engine input validation failure,
   *                  500 Internal Server Error on unexpected engine failure.
   */
  net::awaitable<http::response<http::string_body>>
  createSymptomForm(VehicleId vehicleId, const http::request<http::string_body> &req,
                    unsigned ver, bool ka,
                    ServiceContext &ctx, net::thread_pool &pool);
};
