/**
 * @file Customers.cpp
 * @brief Auth (register/login/logout) and user-profile CRUD implementation.
 * @author Shane Edelstein, Kalan Roye
 */
#include "Customers.h"
#include "../JwtManager.h"
#include <stdexcept>

using json = nlohmann::json;

namespace
{
    // Ownership check used by every /users/{id} route. A user may only access
    // their own record — there is no admin role that can bypass this. Placing
    // it in an anonymous namespace keeps it file-local without polluting the
    // class interface.
    bool canAccessUserRoute(const std::optional<AuthInfo> &auth, UserId userId)
    {
        return auth.has_value() && auth->userId == userId;
    }
} // namespace

//  Main router — dispatches to private sub-handler coroutines
// =====================================================================

// =====================================================================

net::awaitable<http::response<http::string_body>>
CustomersHandler::handle(const http::request<http::string_body> &req,
                         const std::vector<std::string> &path_parts,
                         ServiceContext &ctx,
                         net::thread_pool &pool,
                         const std::optional<AuthInfo> &auth)
{
    const unsigned ver = req.version();
    const bool ka = req.keep_alive();

    // ── POST /auth/register, /auth/login or /auth/logout ────────────────────────
    // The /auth sub-tree is checked first because it does not require authentication
    // and its path structure differs from /users. All three auth routes share the
    // same method (POST), so we gate on that before branching by action name.
    if (path_parts.size() == 2 && path_parts[0] == "auth")
    {
        if (req.method() != http::verb::post)
            co_return http_utils::make_error(http::status::method_not_allowed,
                                             "Method not allowed", ver, ka);

        if (path_parts[1] == "register")
            co_return co_await registerUser(req, ver, ka, ctx, pool);
        else if (path_parts[1] == "login")
            co_return co_await loginUser(req, ver, ka, ctx, pool);
        else if (path_parts[1] == "logout")
            co_return co_await logoutUser(ver, ka);
        else
            co_return http_utils::make_error(http::status::not_found,
                                             "Not found", ver, ka);
    }

    // All remaining routes must start with "users" and include a numeric ID.
    // Rejecting early here prevents us from parsing and checking auth on paths
    // that will never match any handler below.
    if (path_parts.size() < 2 || path_parts[0] != "users")
        co_return http_utils::make_error(http::status::not_found,
                                         "Not found", ver, ka);

    // All remaining routes require a numeric userId in path_parts[1]
    UserId userId = http_utils::parse_int(path_parts[1]);
    if (userId < 0)
        co_return http_utils::make_error(http::status::bad_request,
                                         "Invalid user ID", ver, ka);

    // Enforce ownership before doing any database work. This single check covers
    // all /users/{id} sub-routes so individual handlers don't each need to repeat it.
    if (!canAccessUserRoute(auth, userId))
        co_return http_utils::make_error(http::status::forbidden,
                                         "Forbidden", ver, ka);

    // ── GET | PATCH | DELETE  /users/{id} ────────────────────────────
    if (path_parts.size() == 2 && path_parts[0] == "users")
    {
        switch (req.method())
        {
        case http::verb::get:
            co_return co_await getUser(userId, ver, ka, ctx, pool);
        case http::verb::patch:
            co_return co_await updateUser(userId, req, ver, ka, ctx, pool);
        case http::verb::delete_:
            co_return co_await deleteUser(userId, ver, ka, ctx, pool);
        default:
            co_return http_utils::make_error(http::status::method_not_allowed,
                                             "Method not allowed", ver, ka);
        }
    }

    // ── PATCH /users/{id}/password ───────────────────────────────────
    if (path_parts.size() == 3 && path_parts[2] == "password")
    {
        if (req.method() != http::verb::patch)
            co_return http_utils::make_error(http::status::method_not_allowed,
                                             "Method not allowed", ver, ka);
        co_return co_await updatePassword(userId, req, ver, ka, ctx, pool);
    }

    // ── GET | POST  /users/{id}/vehicles ─────────────────────────────
    if (path_parts.size() == 3 && path_parts[2] == "vehicles")
    {
        switch (req.method())
        {
        case http::verb::get:
            co_return co_await getVehiclesForUser(userId, ver, ka, ctx, pool);
        case http::verb::post:
            co_return co_await addVehicleForUser(userId, req, ver, ka, ctx, pool);
        default:
            co_return http_utils::make_error(http::status::method_not_allowed,
                                             "Method not allowed", ver, ka);
        }
    }

    // ── GET /users/{id}/symptoms ─────────────────────────────────────
    if (path_parts.size() == 3 && path_parts[2] == "symptoms")
    {
        if (req.method() != http::verb::get)
            co_return http_utils::make_error(http::status::method_not_allowed,
                                             "Method not allowed", ver, ka);
        co_return co_await getSymptomFormsForUser(userId, ver, ka, ctx, pool);
    }

    // ── GET /users/{id}/appointments ─────────────────────────────────
    if (path_parts.size() == 3 && path_parts[2] == "appointments")
    {
        if (req.method() != http::verb::get)
            co_return http_utils::make_error(http::status::method_not_allowed,
                                             "Method not allowed", ver, ka);
        co_return co_await getAppointmentsForUser(userId, ver, ka, ctx, pool);
    }

    // ── GET /users/{id}/jobs ─────────────────────────────────────────
    if (path_parts.size() == 3 && path_parts[2] == "jobs")
    {
        if (req.method() != http::verb::get)
            co_return http_utils::make_error(http::status::method_not_allowed,
                                             "Method not allowed", ver, ka);
        co_return co_await getJobsForUser(userId, ver, ka, ctx, pool);
    }

    // ── GET /users/{id}/reviews ──────────────────────────────────────
    if (path_parts.size() == 3 && path_parts[2] == "reviews")
    {
        if (req.method() != http::verb::get)
            co_return http_utils::make_error(http::status::method_not_allowed,
                                             "Method not allowed", ver, ka);
        co_return co_await getReviewsByUser(userId, ver, ka, ctx, pool);
    }

    // ── GET /users/{id}/favorites ────────────────────────────────────
    if (path_parts.size() == 3 && path_parts[2] == "favorites")
    {
        if (req.method() != http::verb::get)
            co_return http_utils::make_error(http::status::method_not_allowed,
                                             "Method not allowed", ver, ka);
        co_return co_await getFavoriteMechanics(userId, ver, ka, ctx, pool);
    }

    // ── POST | DELETE /users/{id}/favorites/{mechanicId} ─────────────
    if (path_parts.size() == 4 && path_parts[2] == "favorites")
    {
        const MechanicId mechanicId = http_utils::parse_int(path_parts[3]);
        if (mechanicId <= 0)
            co_return http_utils::make_error(http::status::bad_request,
                                             "Invalid mechanic ID", ver, ka);

        switch (req.method())
        {
        case http::verb::post:
            co_return co_await addFavoriteMechanic(userId, mechanicId, ver, ka, ctx, pool);
        case http::verb::delete_:
            co_return co_await removeFavoriteMechanic(userId, mechanicId, ver, ka, ctx, pool);
        default:
            co_return http_utils::make_error(http::status::method_not_allowed,
                                             "Method not allowed", ver, ka);
        }
    }

    // ── Fallback — no route matched ──────────────────────────────────
    co_return http_utils::make_error(http::status::not_found,
                                     "Not found", ver, ka);
}

// =====================================================================
//  AUTH
// =====================================================================

// POST /auth/register
net::awaitable<http::response<http::string_body>>
CustomersHandler::registerUser(const http::request<http::string_body> &req,
                               unsigned ver, bool ka,
                               ServiceContext &ctx, net::thread_pool &pool)
{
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

    // Validate required fields before building the DTO to give the client
    // a clear error message rather than a cryptic deserialization exception.
    if (!body.contains("email") || !body.contains("password"))
        co_return http_utils::make_error(http::status::bad_request,
                                         "Missing 'email' and/or 'password'", ver, ka);

    std::string fullName = body.value("fullName", "");
    std::string email = body["email"].get<std::string>();
    std::string phone = body.value("phone", "");
    std::string password = body["password"].get<std::string>();

    // Default to CUSTOMER role; opt into MECHANIC only when explicitly requested.
    // This prevents accidental privilege escalation if the field is omitted.
    UserRole role = UserRole::CUSTOMER;
    if (body.contains("role"))
    {
        std::string roleStr = body["role"].get<std::string>();
        if (roleStr == "mechanic")
            role = UserRole::MECHANIC;
    }

    // The engine's createCustomerProfile expects a CustomerCreate with a
    // plain-text password in the passwordHash field; the engine is responsible
    // for hashing it before writing to the database.
    CustomerCreate cc;
    cc.fullName = fullName;
    cc.email = email;
    cc.phone = phone;
    cc.passwordHash = password;

    auto now = std::chrono::system_clock::now();
    auto time_t_now = std::chrono::system_clock::to_time_t(now);

    cc.createdAt = std::ctime(&time_t_now);
    cc.role = role;

    struct Result
    {
        std::optional<AuthenticatedUserDTO> user;
        std::string error;
        bool badRequest{false};
    };

    auto res = co_await net::co_spawn(
        pool,
        [&ctx, cc]() -> net::awaitable<Result>
        {
            Result r;
            try
            {
                r.user = ctx.customerService.createCustomerProfile(cc);
            }
            catch (const std::invalid_argument &e)
            {
                // invalid_argument signals a business-rule violation such as a
                // duplicate email address, which maps to 400 for the client.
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
        co_return http_utils::make_error(http::status::bad_request, res.error, ver, ka);
    if (!res.error.empty())
        co_return http_utils::make_error(http::status::internal_server_error, res.error, ver, ka);

    // If mechanic, create mechanic profile with the values in the body.
    // This second write is intentionally non-fatal: if it fails, the user account
    // already exists and is valid. Swallowing the error here avoids a partially
    // created state being reported as a registration failure.
    if (role == UserRole::MECHANIC)
    {
        std::string displayName = fullName;
        std::string shopName = body.value("shopName", std::string{});
        std::vector<std::string> specialties = body.value("specialties", std::vector<std::string>());

        // hourlyRate can arrive as a JSON number or as a quoted string from some
        // clients; handle both to avoid silently defaulting to 0.0.
        std::double_t hourlyRate = 0.0;
        if (body.contains("hourlyRate"))
        {
            const auto &hourly = body.at("hourlyRate");
            if (hourly.is_number())
            {
                hourlyRate = hourly.get<std::double_t>();
            }
            else if (hourly.is_string())
            {
                try
                {
                    hourlyRate = std::stod(hourly.get<std::string>());
                }
                catch (...)
                {
                    hourlyRate = 0.0;
                }
            }
        }
        co_await net::co_spawn(
            pool,
            [&ctx, userId = res.user->userId, displayName, shopName, specialties, hourlyRate]() -> net::awaitable<void>
            {
                try
                {
                    MechanicCreate mc;
                    mc.displayName = displayName;
                    mc.shopName = shopName;
                    mc.specialties = specialties;
                    mc.hourlyRate = hourlyRate;
                    ctx.mechanicService.createMechanicProfile(userId, mc);
                }
                catch (...)
                { /* logged but doesn't fail registration */
                }
                co_return;
            },
            net::use_awaitable);
    }

    // Generate a JWT so the client is immediately authenticated after registration,
    // removing the need for a separate login call.
    std::string token = JwtManager::generateToken(res.user->userId, res.user->role);

    // Build the nested Session DTO
    Session sessionDto;
    sessionDto.userId = res.user->userId;
    sessionDto.role = res.user->role;

    // Build the main AuthResult DTO
    AuthResult resultDto;
    resultDto.success = true;
    resultDto.message = "Registration successful";
    resultDto.session = sessionDto;
    resultDto.token = token;

    // Serialize and return
    co_return http_utils::make_json_response(http::status::created, json(resultDto), ver, ka);
}

// POST /auth/login
net::awaitable<http::response<http::string_body>>
CustomersHandler::loginUser(const http::request<http::string_body> &req,
                            unsigned ver, bool ka,
                            ServiceContext &ctx, net::thread_pool &pool)
{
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

    if (!body.contains("email") || !body.contains("password"))
        co_return http_utils::make_error(http::status::bad_request,
                                         "Missing 'email' and/or 'password'", ver, ka);

    std::string email = body["email"].get<std::string>();
    std::string password = body["password"].get<std::string>();

    struct Result
    {
        std::optional<AuthenticatedUserDTO> user;
        std::string error;
    };

    // AuthService::loginUser performs the hash comparison, which is
    // intentionally slow and must run on the thread pool to avoid blocking I/O.
    auto res = co_await net::co_spawn(
        pool,
        [&ctx, email, password]() -> net::awaitable<Result>
        {
            Result r;
            try
            {
                r.user = ctx.authService.loginUser(email, password);
            }
            catch (const std::exception &e)
            {
                r.error = e.what();
            }
            co_return r;
        },
        net::use_awaitable);

    if (!res.error.empty())
        co_return http_utils::make_error(http::status::internal_server_error, res.error, ver, ka);

    // The engine returns nullopt for bad credentials rather than throwing, to
    // keep the distinction between "wrong password" and unexpected errors clear.
    // We respond with 401 rather than 404 to avoid revealing whether the email exists.
    if (!res.user.has_value())
        co_return http_utils::make_error(http::status::unauthorized,
                                         "Invalid email or password", ver, ka);

    std::string token = JwtManager::generateToken(res.user->userId, res.user->role);

    // Build the nested Session DTO
    Session sessionDto;
    sessionDto.userId = res.user->userId;
    sessionDto.role = res.user->role;

    // Build the main AuthResult DTO
    AuthResult resultDto;
    resultDto.success = true;
    resultDto.message = "Login successful";
    resultDto.session = sessionDto;
    resultDto.token = token;

    // Serialize the DTO instantly using the json() cast
    co_return http_utils::make_json_response(http::status::ok, json(resultDto), ver, ka);
}

// POST /auth/logout
net::awaitable<http::response<http::string_body>>
CustomersHandler::logoutUser(unsigned ver, bool ka)
{
    // JWTs are stateless — there is no server-side session to invalidate.
    // This endpoint simply acknowledges the client's intent to log out.
    // The client is responsible for discarding its token locally.
    json responseBody = {
        {"success", true},
        {"message", "Logged out"}};

    co_return http_utils::make_json_response(http::status::ok, responseBody, ver, ka);
}

// =====================================================================
//  USER PROFILE  CRUD
// =====================================================================

// GET /users/{id}
net::awaitable<http::response<http::string_body>>
CustomersHandler::getUser(UserId userId, unsigned ver, bool ka,
                          ServiceContext &ctx, net::thread_pool &pool)
{
    // The engine returns optional<CustomerDTO> rather than throwing for missing
    // users, so we use nullopt to distinguish 404 from an engine error (500).
    struct Result
    {
        std::optional<CustomerDTO> user;
        std::string error;
    };

    auto res = co_await net::co_spawn(
        pool,
        [&ctx, userId]() -> net::awaitable<Result>
        {
            Result r;
            try
            {
                r.user = ctx.customerService.getCustomerProfile(userId);
            }
            catch (const std::exception &e)
            {
                r.error = e.what();
            }
            co_return r;
        },
        net::use_awaitable);

    if (!res.error.empty())
        co_return http_utils::make_error(http::status::internal_server_error,
                                         res.error, ver, ka);
    if (!res.user.has_value())
        co_return http_utils::make_error(http::status::not_found,
                                         "User not found", ver, ka);

    co_return http_utils::make_json_response(http::status::ok,
                                             json(*res.user), ver, ka);
}

// PATCH /users/{id}
net::awaitable<http::response<http::string_body>>
CustomersHandler::updateUser(UserId userId,
                             const http::request<http::string_body> &req,
                             unsigned ver, bool ka,
                             ServiceContext &ctx, net::thread_pool &pool)
{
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

    // CustomerProfileUpdate is a partial-update DTO: only fields present in
    // the JSON are updated by the engine; absent fields retain their current values.
    CustomerProfileUpdate updates = body.get<CustomerProfileUpdate>();

    struct Result
    {
        bool ok{false};
        std::string error;
    };

    auto res = co_await net::co_spawn(
        pool,
        [&ctx, userId, updates]() mutable -> net::awaitable<Result>
        {
            Result r;
            try
            {
                r.ok = ctx.customerService.updateCustomerProfile(userId, updates);
            }
            catch (const std::exception &e)
            {
                r.error = e.what();
            }
            co_return r;
        },
        net::use_awaitable);

    if (!res.error.empty())
        co_return http_utils::make_error(http::status::internal_server_error,
                                         res.error, ver, ka);

    // ok == false means either the user does not exist or the update produced
    // zero affected rows (e.g. all submitted values were identical to stored ones).
    if (!res.ok)
        co_return http_utils::make_error(http::status::not_found,
                                         "User not found or no changes applied", ver, ka);

    co_return http_utils::make_json_response(http::status::ok,
                                             json{{"message", "User updated"}}, ver, ka);
}

// DELETE /users/{id}
net::awaitable<http::response<http::string_body>>
CustomersHandler::deleteUser(UserId userId, unsigned ver, bool ka,
                             ServiceContext &ctx, net::thread_pool &pool)
{
    struct Result
    {
        bool ok{false};
        std::string error;
    };

    auto res = co_await net::co_spawn(
        pool,
        [&ctx, userId]() -> net::awaitable<Result>
        {
            Result r;
            try
            {
                r.ok = ctx.customerService.deleteCustomerProfile(userId);
            }
            catch (const std::exception &e)
            {
                r.error = e.what();
            }
            co_return r;
        },
        net::use_awaitable);

    if (!res.error.empty())
        co_return http_utils::make_error(http::status::internal_server_error,
                                         res.error, ver, ka);
    if (!res.ok)
        co_return http_utils::make_error(http::status::not_found,
                                         "User not found", ver, ka);

    co_return http_utils::make_json_response(http::status::ok,
                                             json{{"message", "User deleted"}}, ver, ka);
}

// PATCH /users/{id}/password
net::awaitable<http::response<http::string_body>>
CustomersHandler::updatePassword(UserId userId,
                                 const http::request<http::string_body> &req,
                                 unsigned ver, bool ka,
                                 ServiceContext &ctx, net::thread_pool &pool)
{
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

    if (!body.contains("password") || !body["password"].is_string())
        co_return http_utils::make_error(http::status::bad_request,
                                         "Missing 'password' field", ver, ka);

    std::string newPassword = body["password"].get<std::string>();

    struct Result
    {
        bool ok{false};
        std::string error;
    };

    auto res = co_await net::co_spawn(
        pool,
        [&ctx, userId, newPassword]() -> net::awaitable<Result>
        {
            Result r;
            try
            {
                // Hash the plain-text password via AuthService (Argon2id) before
                // storing it. The hashing call is CPU-intensive and must remain on
                // the thread pool, not the I/O thread.
                r.ok = ctx.customerService.updateCustomerPasswordHash(
                    userId, ctx.authService.hashPassword(newPassword));
            }
            catch (const std::exception &e)
            {
                r.error = e.what();
            }
            co_return r;
        },
        net::use_awaitable);

    if (!res.error.empty())
        co_return http_utils::make_error(http::status::internal_server_error,
                                         res.error, ver, ka);
    if (!res.ok)
        co_return http_utils::make_error(http::status::not_found,
                                         "User not found", ver, ka);

    co_return http_utils::make_json_response(http::status::ok,
                                             json{{"message", "Password updated"}}, ver, ka);
}

// =====================================================================
//  VEHICLES  (per-user)
// =====================================================================

// GET /users/{id}/vehicles
net::awaitable<http::response<http::string_body>>
CustomersHandler::getVehiclesForUser(UserId userId, unsigned ver, bool ka,
                                     ServiceContext &ctx, net::thread_pool &pool)
{
    struct Result
    {
        std::vector<VehicleDTO> vehicles;
        std::string error;
    };

    auto res = co_await net::co_spawn(
        pool,
        [&ctx, userId]() -> net::awaitable<Result>
        {
            Result r;
            try
            {
                r.vehicles = ctx.customerService.listVehicles(userId);
            }
            catch (const std::exception &e)
            {
                r.error = e.what();
            }
            co_return r;
        },
        net::use_awaitable);

    if (!res.error.empty())
        co_return http_utils::make_error(http::status::internal_server_error,
                                         res.error, ver, ka);

    // An empty vehicles array is a valid response — new users have no vehicles yet.
    co_return http_utils::make_json_response(http::status::ok,
                                             json(res.vehicles), ver, ka);
}

// POST /users/{id}/vehicles
net::awaitable<http::response<http::string_body>>
CustomersHandler::addVehicleForUser(UserId userId,
                                    const http::request<http::string_body> &req,
                                    unsigned ver, bool ka,
                                    ServiceContext &ctx, net::thread_pool &pool)
{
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

    VehicleCreate vehicle;
    try
    {
        vehicle = body.get<VehicleCreate>();
    }
    catch (const std::exception &e)
    {
        co_return http_utils::make_error(http::status::bad_request,
                                         std::string("Bad vehicle payload: ") + e.what(),
                                         ver, ka);
    }

    struct Result
    {
        VehicleId id{-1};
        std::string error;
        bool badRequest{false};
    };

    auto res = co_await net::co_spawn(
        pool,
        [&ctx, userId, vehicle]() -> net::awaitable<Result>
        {
            Result r;
            try
            {
                r.id = ctx.customerService.addVehicle(userId, vehicle);
            }
            catch (const std::invalid_argument &e)
            {
                // invalid_argument indicates a business-rule violation (e.g. the
                // user does not exist), which maps to 400 rather than 500.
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

    co_return http_utils::make_json_response(http::status::created,
                                             json{{"vehicleId", res.id}}, ver, ka);
}

// =====================================================================
//  SYMPTOM FORMS  (per-user)
// =====================================================================

// GET /users/{id}/symptoms
net::awaitable<http::response<http::string_body>>
CustomersHandler::getSymptomFormsForUser(UserId userId, unsigned ver, bool ka,
                                         ServiceContext &ctx, net::thread_pool &pool)
{
    struct Result
    {
        std::vector<SymptomFormDTO> forms;
        std::string error;
    };

    auto res = co_await net::co_spawn(
        pool,
        [&ctx, userId]() -> net::awaitable<Result>
        {
            Result r;
            try
            {
                r.forms = ctx.customerService.listSymptomForms(userId);
            }
            catch (const std::exception &e)
            {
                r.error = e.what();
            }
            co_return r;
        },
        net::use_awaitable);

    if (!res.error.empty())
        co_return http_utils::make_error(http::status::internal_server_error,
                                         res.error, ver, ka);

    co_return http_utils::make_json_response(http::status::ok,
                                             json(res.forms), ver, ka);
}

// =====================================================================
//  APPOINTMENTS  (per-user)
// =====================================================================

// GET /users/{id}/appointments
net::awaitable<http::response<http::string_body>>
CustomersHandler::getAppointmentsForUser(UserId userId, unsigned ver, bool ka,
                                         ServiceContext &ctx, net::thread_pool &pool)
{
    // TODO: Switch to ctx.customerService.listAppointments() when available
    struct Result
    {
        std::vector<AppointmentDTO> appointments;
        std::string error;
    };

    auto res = co_await net::co_spawn(
        pool,
        [&ctx, userId]() -> net::awaitable<Result>
        {
            Result r;
            try
            {
                r.appointments = ctx.customerService.listAppointments(userId);
            }
            catch (const std::exception &e)
            {
                r.error = e.what();
            }
            co_return r;
        },
        net::use_awaitable);

    if (!res.error.empty())
        co_return http_utils::make_error(http::status::internal_server_error,
                                         res.error, ver, ka);

    co_return http_utils::make_json_response(http::status::ok,
                                             json(res.appointments), ver, ka);
}

// GET /users/{id}/jobs
net::awaitable<http::response<http::string_body>>
CustomersHandler::getJobsForUser(UserId userId, unsigned ver, bool ka,
                                 ServiceContext &ctx, net::thread_pool &pool)
{
    struct Result
    {
        std::vector<JobDTO> jobs;
        std::string error;
    };

    auto res = co_await net::co_spawn(
        pool,
        [&ctx, userId]() -> net::awaitable<Result>
        {
            Result r;
            try
            {
                r.jobs = ctx.customerService.listJobs(userId);
            }
            catch (const std::exception &e)
            {
                r.error = e.what();
            }
            co_return r;
        },
        net::use_awaitable);

    if (!res.error.empty())
        co_return http_utils::make_error(http::status::internal_server_error,
                                         res.error, ver, ka);

    co_return http_utils::make_json_response(http::status::ok,
                                             json(res.jobs), ver, ka);
}

// =====================================================================
//  REVIEWS  (per-user)
// =====================================================================

// GET /users/{id}/reviews
net::awaitable<http::response<http::string_body>>
CustomersHandler::getReviewsByUser(UserId userId, unsigned ver, bool ka,
                                   ServiceContext &ctx, net::thread_pool &pool)
{
    struct Result
    {
        std::vector<ReviewDTO> reviews;
        std::string error;
    };

    auto res = co_await net::co_spawn(
        pool,
        [&ctx, userId]() -> net::awaitable<Result>
        {
            Result r;
            try
            {
                r.reviews = ctx.customerService.listMyReviews(userId);
            }
            catch (const std::exception &e)
            {
                r.error = e.what();
            }
            co_return r;
        },
        net::use_awaitable);

    if (!res.error.empty())
        co_return http_utils::make_error(http::status::internal_server_error,
                                         res.error, ver, ka);

    co_return http_utils::make_json_response(http::status::ok,
                                             json(res.reviews), ver, ka);
}

// =====================================================================
//  FAV  (per-user)
// =====================================================================

net::awaitable<http::response<http::string_body>>
CustomersHandler::getFavoriteMechanics(UserId userId, unsigned ver, bool ka,
                                       ServiceContext &ctx, net::thread_pool &pool)
{
    struct Result
    {
        std::vector<MechanicId> favorites;
        std::string error;
        bool badRequest{false};
    };

    auto res = co_await net::co_spawn(
        pool,
        [&ctx, userId]() -> net::awaitable<Result>
        {
            Result r;
            try
            {
                r.favorites = ctx.customerService.listFavoriteMechanics(userId);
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

    co_return http_utils::make_json_response(http::status::ok,
                                             json(res.favorites), ver, ka);
}

net::awaitable<http::response<http::string_body>>
CustomersHandler::addFavoriteMechanic(UserId userId, MechanicId mechanicId,
                                      unsigned ver, bool ka,
                                      ServiceContext &ctx, net::thread_pool &pool)
{
    struct Result
    {
        std::string error;
        bool badRequest{false};
    };

    auto res = co_await net::co_spawn(
        pool,
        [&ctx, userId, mechanicId]() -> net::awaitable<Result>
        {
            Result r;
            try
            {
                ctx.customerService.addFavoriteMechanic(userId, mechanicId);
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

    co_return http_utils::make_json_response(http::status::created,
                                             json{{"ok", true}}, ver, ka);
}

net::awaitable<http::response<http::string_body>>
CustomersHandler::removeFavoriteMechanic(UserId userId, MechanicId mechanicId,
                                         unsigned ver, bool ka,
                                         ServiceContext &ctx, net::thread_pool &pool)
{
    struct Result
    {
        std::string error;
        bool badRequest{false};
    };

    auto res = co_await net::co_spawn(
        pool,
        [&ctx, userId, mechanicId]() -> net::awaitable<Result>
        {
            Result r;
            try
            {
                ctx.customerService.removeFavoriteMechanic(userId, mechanicId);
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

    co_return http_utils::make_json_response(http::status::ok,
                                             json{{"ok", true}}, ver, ka);
}
