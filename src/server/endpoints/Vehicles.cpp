/**
 * @file Vehicles.cpp
 * @brief Vehicle endpoint implementation — get, update, delete, create
 *        symptom form.
 * @author Shane Edelstein, Kalan Roye
 */
#include "Vehicles.h"
#include "torquedesk/Json.h"

// All business logic goes through CustomerService — no direct db calls.
net::awaitable<http::response<http::string_body>>
VehiclesHandler::handle(const http::request<http::string_body> &req,
                        const std::vector<std::string> &path_parts,
                        ServiceContext &ctx,
                        net::thread_pool &pool,
                        const std::optional<AuthInfo> &auth)
{
    const unsigned ver = req.version();
    const bool ka = req.keep_alive();

    // Depth 2 = /vehicles/{id}: all three operations (GET, PATCH, DELETE) require
    // the caller to be authenticated. Auth is checked here rather than in each
    // sub-method so the guard is centralised and cannot be accidentally omitted
    // when adding a new verb to this branch.
    if (path_parts.size() == 2)
    {
        if (!auth.has_value())
            co_return http_utils::make_error(http::status::unauthorized,
                                             "Authentication required", ver, ka);

        VehicleId id = http_utils::parse_int(path_parts[1]);
        if (id < 0)
            co_return http_utils::make_error(http::status::bad_request,
                                             "Invalid Vehicle ID", ver, ka);

        switch (req.method())
        {
        case http::verb::get:
            co_return co_await getVehicle(id, ver, ka, ctx, pool);
        case http::verb::patch:
            // Pass the authenticated user's ID so the engine can verify ownership.
            co_return co_await updateVehicle(id, req, ver, ka, ctx, pool, auth->userId);
        case http::verb::delete_:
            co_return co_await deleteVehicle(id, ver, ka, ctx, pool, auth->userId);
        default:
            co_return http_utils::make_error(http::status::method_not_allowed,
                                             "Method not allowed", ver, ka);
        }
    }

    // Depth 3 = /vehicles/{vehicleId}/symptoms: only POST is supported.
    // Note: no auth check here — createSymptomForm is intentionally unauthenticated.
    if (path_parts.size() == 3 && path_parts[2] == "symptoms")
    {
        VehicleId vehicleId = http_utils::parse_int(path_parts[1]);
        if (vehicleId < 0)
            co_return http_utils::make_error(http::status::bad_request,
                                             "Invalid Vehicle ID", ver, ka);
        if (req.method() == http::verb::post)
            co_return co_await createSymptomForm(vehicleId, req, ver, ka, ctx, pool);

        co_return http_utils::make_error(http::status::method_not_allowed,
                                         "Method not allowed", ver, ka);
    }

    co_return http_utils::make_error(http::status::not_found,
                                     "Not found", ver, ka);
}

// GET /vehicles/{id}
net::awaitable<http::response<http::string_body>>
VehiclesHandler::getVehicle(VehicleId id, unsigned ver, bool ka,
                            ServiceContext &ctx, net::thread_pool &pool)
{
    // This Result struct is more granular than other handlers. The engine can
    // throw two distinct exception types for this call:
    //   - std::invalid_argument: the input itself is invalid (maps to 400)
    //   - std::runtime_error:    the operation failed at runtime, typically
    //                            because the vehicle was not found (maps to 404)
    // Catching them separately allows the handler to return the correct status
    // code rather than collapsing both into a 500 or a 404.
    struct Result
    {
        std::optional<VehicleDTO> dto;
        std::string error;
        bool badRequest{false};
    };

    auto res = co_await net::co_spawn(
        pool,
        [&ctx, id]() -> net::awaitable<Result>
        {
            Result r;
            try
            {
                r.dto = ctx.customerService.getVehicle(id);
            }
            catch (const std::invalid_argument &e)
            {
                r.error = e.what();
                r.badRequest = true;
            }
            catch (const std::runtime_error &e)
            {
                r.error = e.what();
            }
            co_return r;
        },
        net::use_awaitable);

    // Check happy path first. If dto has a value, the other fields are
    // irrelevant — no need to inspect the error string at all.
    if (res.dto.has_value())
        co_return http_utils::make_json_response(http::status::ok,
                                                 json(*res.dto), ver, ka);
    if (res.badRequest)
        co_return http_utils::make_error(http::status::bad_request,
                                         res.error, ver, ka);
    // If we reach here, dto is empty and badRequest is false — the engine
    // returned nullopt or threw a runtime_error; both signal "not found".
    co_return http_utils::make_error(http::status::not_found,
                                     res.error, ver, ka);
}

// PATCH /vehicles/{id}
net::awaitable<http::response<http::string_body>>
VehiclesHandler::updateVehicle(VehicleId id,
                               const http::request<http::string_body> &req,
                               unsigned ver, bool ka,
                               ServiceContext &ctx, net::thread_pool &pool,
                               UserId requesterUserId)
{
    // Phase 1: raw JSON parse.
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

    // Phase 2: DTO deserialization. Note: this conversion is NOT wrapped in a
    // try-catch. A wrong-typed field will propagate as an unhandled exception
    // through co_await, surfacing as a 500 rather than a 400. This is the same
    // known gap as in SymptomsHandler::updateForm.
    VehicleUpdate updates = body.get<VehicleUpdate>();

    // Overwrite any customerId the client may have supplied in the body with
    // the authenticated user's ID from the JWT. The engine's updateVehicle
    // checks this field against the vehicle's owner record — allowing the
    // client to supply an arbitrary customerId would let any user impersonate
    // the vehicle's owner.
    updates.customerId = requesterUserId;

    // The Result struct carries separate flags for each error category rather
    // than a single error string. The lambda classifies failures by both
    // exception type (invalid_argument → bad request, runtime_error → check
    // message) and message content ("does not own" → forbidden, "not found"
    // → 404). This mirrors the engine's error signalling conventions without
    // adding an HTTP dependency to the service layer.
    struct Result
    {
        bool ok{false};
        std::string error;
        bool badRequest{false};
        bool forbidden{false};
        bool notFound{false};
    };

    auto res = co_await net::co_spawn(
        pool,
        [&ctx, id, updates]() -> net::awaitable<Result>
        {
            Result r;
            try
            {
                r.ok = ctx.customerService.updateVehicle(id, updates);
            }
            catch (const std::invalid_argument &e)
            {
                r.error = e.what();
                r.badRequest = true;
            }
            catch (const std::runtime_error &e)
            {
                r.error = e.what();
                const std::string msg = r.error;
                // Map engine error message substrings to HTTP semantics.
                // The engine does not have an HTTP dependency, so it signals
                // these conditions via exception message content rather than
                // typed error codes.
                if (msg.find("does not own vehicle") != std::string::npos)
                    r.forbidden = true;
                else if (msg.find("not found") != std::string::npos)
                    r.notFound = true;
            }
            catch (const std::exception &e)
            {
                r.error = e.what();
            }
            co_return r;
        },
        net::use_awaitable);

    if (res.badRequest)
        co_return http_utils::make_error(http::status::bad_request, res.error, ver, ka);
    if (res.forbidden)
        co_return http_utils::make_error(http::status::forbidden, res.error, ver, ka);
    if (res.notFound)
        co_return http_utils::make_error(http::status::not_found, res.error, ver, ka);
    // An error string with ok=false that didn't match any flag means an
    // unexpected engine failure — treat as 500.
    if (!res.error.empty() && !res.ok)
        co_return http_utils::make_error(http::status::internal_server_error, res.error, ver, ka);
    if (!res.ok)
        co_return http_utils::make_error(http::status::internal_server_error,
                                         "Failed to update vehicle", ver, ka);

    co_return http_utils::make_json_response(http::status::ok,
                                             json{{"message", "Vehicle updated"}}, ver, ka);
}

// DELETE /vehicles/{id}
net::awaitable<http::response<http::string_body>>
VehiclesHandler::deleteVehicle(VehicleId id, unsigned ver, bool ka,
                               ServiceContext &ctx, net::thread_pool &pool,
                               UserId requesterUserId)
{
    struct Result
    {
        bool ok{false};
        std::string error;
        bool forbidden{false};
        bool notFound{false};
    };

    auto res = co_await net::co_spawn(
        pool,
        [&ctx, id, requesterUserId]() -> net::awaitable<Result>
        {
            Result r;
            try
            {
                // Read-then-delete pattern: fetch the vehicle first to verify the
                // caller owns it before issuing the delete. Both calls are in the
                // same lambda so they run back-to-back on the thread pool, but
                // there is no transaction wrapping them — a concurrent ownership
                // transfer between the two calls would not be detected. SQLite's
                // single-writer serialisation makes this race extremely unlikely
                // in practice, but it is not atomically safe.
                const VehicleDTO vehicle = ctx.customerService.getVehicle(id);
                if (vehicle.ownerId != requesterUserId)
                {
                    r.error = "Forbidden";
                    r.forbidden = true;
                    co_return r;
                }
                r.ok = ctx.customerService.removeVehicle(id);
            }
            catch (const std::runtime_error &e)
            {
                r.error = e.what();
                // A "not found" runtime_error from getVehicle means the vehicle
                // ID does not exist — return 404 rather than 500.
                if (r.error.find("not found") != std::string::npos)
                    r.notFound = true;
            }
            catch (const std::exception &e)
            {
                r.error = e.what();
            }
            co_return r;
        },
        net::use_awaitable);

    if (res.forbidden)
        co_return http_utils::make_error(http::status::forbidden,
                                         "Forbidden", ver, ka);
    if (res.notFound)
        co_return http_utils::make_error(http::status::not_found,
                                         res.error, ver, ka);
    if (!res.error.empty() && !res.ok)
        co_return http_utils::make_error(http::status::internal_server_error,
                                         res.error, ver, ka);
    if (!res.ok)
        co_return http_utils::make_error(http::status::internal_server_error,
                                         "Failed to delete vehicle", ver, ka);

    co_return http_utils::make_json_response(http::status::ok,
                                             json{{"message", "Vehicle deleted"}}, ver, ka);
}

// POST /vehicles/{vehicleId}/symptoms
net::awaitable<http::response<http::string_body>>
VehiclesHandler::createSymptomForm(VehicleId vehicleId,
                                   const http::request<http::string_body> &req,
                                   unsigned ver, bool ka,
                                   ServiceContext &ctx, net::thread_pool &pool)
{
    // Phase 1: raw JSON parse.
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

    // Phase 2: DTO deserialization. Unlike updateVehicle, this conversion IS
    // wrapped in a try-catch, so a wrong-typed or missing field returns 400.
    SymptomFormCreate formCreate;
    try
    {
        formCreate = body.get<SymptomFormCreate>();
    }
    catch (const std::exception &e)
    {
        co_return http_utils::make_error(http::status::bad_request,
                                         std::string("Bad symptom form payload: ") + e.what(),
                                         ver, ka);
    }

    // std::invalid_argument from the engine signals a validation failure on the
    // submitted data (e.g. unrecognised vehicleId) and maps to 400; any other
    // exception maps to 500.
    struct Result
    {
        SymptomFormId id{-1};
        std::string error;
        bool badRequest{false};
    };

    auto res = co_await net::co_spawn(
        pool,
        [&ctx, formCreate]() -> net::awaitable<Result>
        {
            Result r;
            try
            {
                r.id = ctx.customerService.createSymptomForm(formCreate);
            }
            catch (const std::invalid_argument &e)
            {
                r.error = e.what();
                r.badRequest = true;
            }
            catch (const std::exception &e)
            {
                r.error = e.what();
            }
            co_return r;
        },
        net::use_awaitable);

    if (res.badRequest)
        co_return http_utils::make_error(http::status::bad_request,
                                         res.error, ver, ka);
    if (!res.error.empty())
        co_return http_utils::make_error(http::status::internal_server_error,
                                         res.error, ver, ka);

    // Note: this returns 200 OK rather than 201 Created. The symptom form was
    // successfully created, so 201 would be more semantically precise, but the
    // current contract is 200 and changing it would require a client update.
    co_return http_utils::make_json_response(http::status::ok,
                                             json{{"symptomFormId", res.id}}, ver, ka);
}
