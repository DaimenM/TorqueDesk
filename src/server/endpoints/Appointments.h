/**
 * @file Appointments.h
 * @brief Handler for /appointments — create, get, and status update.
 * @author Shane Edelstein, Kalan Roye
 */
#pragma once

#include "EndpointHandler.h"

/**
 * @brief HTTP endpoint handler for the /appointments resource group.
 *
 * Handles all REST operations related to appointment scheduling between
 * customers and mechanics. Incoming requests are dispatched to private
 * helper methods based on the URL path depth and HTTP method. All blocking
 * database calls are offloaded to a Boost.Asio thread pool so the coroutine
 * I/O thread is never stalled waiting on SQLite.
 */
class AppointmentsHandler : public EndpointHandler
{
public:
       /**
        * @brief Routes an incoming HTTP request to the appropriate appointment operation.
        *
        * Inspects the URL path depth (path_parts.size()) and HTTP method to
        * determine which sub-operation to invoke:
        *   - 1 part  + POST              → createAppointment
        *   - 2 parts + GET               → getAppointmentById
        *   - 3 parts + PATCH + "status"  → updateAppointmentStatus
        * Returns 405 Method Not Allowed for valid paths with unsupported verbs,
        * and 404 Not Found for unrecognised path structures.
        *
        * @param req        The full incoming HTTP request.
        * @param path_parts URL path segments after the handler prefix
        *                   (e.g. {"appointments", "3", "status"}).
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
        * @brief Creates a new appointment request between a customer and a mechanic.
        *
        * Parses the request body as an AppointmentCreate payload, calls
        * CustomerService::requestAppointment on the thread pool to persist the
        * record, then fires a chat notification to the mechanic as a side-effect.
        *
        * @param req  The HTTP request whose body contains the AppointmentCreate JSON payload.
        * @param ver  HTTP version of the request (used to build the response).
        * @param ka   Keep-alive flag from the request (propagated to the response).
        * @param ctx  Service context providing access to CustomerService and ChatService.
        * @param pool Thread pool for dispatching the blocking database write.
        * @return     201 Created with {"appointmentId": <id>} on success,
        *             400 Bad Request on invalid payload or business rule violation,
        *             500 Internal Server Error on unexpected engine failure.
        */
       net::awaitable<http::response<http::string_body>>
       createAppointment(const http::request<http::string_body> &req,
                         unsigned ver, bool ka,
                         ServiceContext &ctx, net::thread_pool &pool);

       /**
        * @brief Retrieves a single appointment by its unique ID.
        *
        * Dispatches a read to CustomerService::getAppointment on the thread pool
        * and serializes the resulting AppointmentDTO to JSON. Returns 404 if no
        * appointment with the given ID exists in the database.
        *
        * @param id   The appointment ID parsed from the URL path.
        * @param ver  HTTP version of the request.
        * @param ka   Keep-alive flag from the request.
        * @param ctx  Service context providing access to CustomerService.
        * @param pool Thread pool for dispatching the blocking database read.
        * @return     200 OK with the serialized AppointmentDTO on success,
        *             404 Not Found if the appointment does not exist,
        *             500 Internal Server Error on unexpected engine failure.
        */
       net::awaitable<http::response<http::string_body>>
       getAppointmentById(AppointmentId id, unsigned ver, bool ka,
                          ServiceContext &ctx, net::thread_pool &pool);

       /**
        * @brief Updates the lifecycle status of an existing appointment.
        *
        * Requires a valid JWT (auth must be present). Parses the request body for
        * a required "status" field (AppointmentStatus) and optional "scheduledAt"
        * and "note" fields. Delegates permission checking and state-machine
        * validation to CustomerService::applyAppointmentTransition.
        *
        * @param id    The appointment ID parsed from the URL path.
        * @param req   The HTTP request containing the status update JSON body.
        * @param ver   HTTP version of the request.
        * @param ka    Keep-alive flag from the request.
        * @param ctx   Service context providing access to CustomerService,
        *              MechanicService, and ChatService.
        * @param pool  Thread pool for dispatching blocking database calls.
        * @param auth  Decoded JWT carrying the actor's userId and role; must be present.
        * @return      200 OK with a success message on success,
        *              400 Bad Request on invalid payload or illegal state transition,
        *              401 Unauthorized if no auth token is provided,
        *              403 Forbidden if the actor is not permitted to make this transition,
        *              404 Not Found if the appointment does not exist,
        *              500 Internal Server Error on unexpected engine failure.
        */
       net::awaitable<http::response<http::string_body>>
       updateAppointmentStatus(AppointmentId id, const http::request<http::string_body> &req,
                               unsigned ver, bool ka,
                               ServiceContext &ctx, net::thread_pool &pool,
                               const std::optional<AuthInfo> &auth);
};
