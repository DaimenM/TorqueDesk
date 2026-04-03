/**
 * @file Mechanics.cpp
 * @brief Mechanic endpoint implementation — search, profile, jobs, appointments, reviews, and monthly earnings.
 * @author Shane Edelstein, Kalan Roye
 */
#include "Mechanics.h"

namespace
{
  // File-local helper to enforce mechanic ownership on protected sub-routes.
  // Both role AND userId must match — checking only the role would allow one
  // mechanic to read another mechanic's private data, and checking only the
  // userId would allow a customer whose ID happens to collide with a mechanic's
  // ID to bypass the gate. The two checks together are the minimal correct guard.
  bool canAccessMechanicRoute(const std::optional<AuthInfo> &auth, MechanicId mechanicId)
  {
    return auth.has_value() && auth->role == UserRole::MECHANIC && auth->userId == mechanicId;
  }
}

net::awaitable<http::response<http::string_body>>
MechanicsHandler::handle(const http::request<http::string_body> &req,
                         const std::vector<std::string> &path_parts,
                         ServiceContext &ctx,
                         net::thread_pool &pool,
                         const std::optional<AuthInfo> &auth)
{
  const unsigned ver = req.version();
  const bool ka = req.keep_alive();

  // path_parts.size() is the primary routing key because the HTTP session strips
  // the "mechanics" prefix segment before dispatching here, so depth 1 means the
  // collection root (/mechanics), depth 2 means a specific mechanic (/mechanics/{id}),
  // and depth 3 means a sub-resource (/mechanics/{id}/jobs etc.).
  switch (path_parts.size())
  {
  case 1:
    if (req.method() == http::verb::get)
    {
      // GET /mechanics — public search, no ID involved
      co_return co_await search(ver, ka, req, ctx, pool);
    }
    // The path is valid but the verb isn't — 405, not 404
    co_return http_utils::make_error(http::status::method_not_allowed,
                                     "Method not allowed", ver, ka);
  case 2:
  {
    MechanicId id = http_utils::parse_int(path_parts[1]);
    if (id < 0)
      co_return http_utils::make_error(http::status::bad_request,
                                       "Invalid Mechanic ID", ver, ka);
    if (req.method() == http::verb::get)
    {
      // GET /mechanics/{id} — public profile, no auth required
      co_return co_await getProfile(id, ver, ka, ctx, pool);
    }
    if (req.method() == http::verb::put)
    {
      // PUT /mechanics/{id} — profile update (note: no ownership check here)
      co_return co_await updateProfile(id, req, ver, ka, ctx, pool);
    }
    co_return http_utils::make_error(http::status::method_not_allowed,
                                     "Method not allowed", ver, ka);
  }
  case 3:
  {
    MechanicId id = http_utils::parse_int(path_parts[1]);
    if (id < 0)
      co_return http_utils::make_error(http::status::bad_request,
                                       "Invalid Mechanic ID", ver, ka);

    // All depth-3 routes are GET-only and differentiated by the sub-resource
    // name in path_parts[2]. Each one is gated behind canAccessMechanicRoute
    // inside the called method, so auth is checked exactly once per route.
    if (path_parts[2] == "jobs" && req.method() == http::verb::get)
    {
      co_return co_await listOpenJobs(id, ver, ka, ctx, pool, auth);
    }
    if (path_parts[2] == "completed-jobs" && req.method() == http::verb::get)
    {
      co_return co_await listCompletedJobs(id, ver, ka, ctx, pool, auth);
    }
    if (path_parts[2] == "appointments" && req.method() == http::verb::get)
    {
      co_return co_await listMechanicAppts(id, ver, ka, ctx, pool, auth);
    }
    if (path_parts[2] == "reviews" && req.method() == http::verb::get)
    {
      co_return co_await listMechanicReviews(id, ver, ka, ctx, pool, auth);
    }
    if (path_parts[2] == "monthly-earnings" && req.method() == http::verb::get)
    {
      co_return co_await getMonthlyEarnings(id, ver, ka, ctx, pool, auth);
    }
    // No matching sub-resource name — unknown path, not a method mismatch
    co_return http_utils::make_error(http::status::not_found,
                                     "Not found", ver, ka);
  }
  default:
    co_return http_utils::make_error(http::status::not_found,
                                     "Not found", ver, ka);
  }
}

// GET /mechanics?specialty=<s>&maxDistanceKm=<d>
net::awaitable<http::response<http::string_body>>
MechanicsHandler::search(unsigned ver, bool ka, const http::request<http::string_body> &req,
                         ServiceContext &ctx, net::thread_pool &pool)
{
  // Both filter fields are optional — a request with no query string returns all
  // mechanics, allowing the client to implement its own further filtering.
  auto params = http_utils::parse_query_params(req.target());

  MechanicSearchFilter filter;
  if (auto it = params.find("specialty"); it != params.end())
    filter.specialty = it->second;

  // maxDistanceKm must survive std::stod; a non-numeric value is a client error.
  // parseOk is used as a flag rather than nesting inside the catch block so the
  // early-return co_return is outside the try-catch scope (mixing co_return with
  // structured exception handling in the same block can confuse some compilers).
  bool parseOk = true;
  if (auto it = params.find("maxDistanceKm"); it != params.end())
  {
    try
    {
      filter.maxDistanceKm = std::stod(it->second);
    }
    catch (...)
    {
      parseOk = false;
    }

    if (!parseOk)
      co_return http_utils::make_error(http::status::bad_request,
                                       "Invalid maxDistanceKm value", ver, ka);
  }

  // The Result struct is returned by value from the co_spawn lambda because
  // lambdas captured by reference into co_spawn cannot safely write to
  // outer-scope variables after the coroutine resumes — the stack frame may
  // have moved. Returning a struct by value through co_return is the safe pattern.
  struct Result
  {
    std::vector<MechanicDTO> mechanics;
    std::string error;
  };

  // searchMechanics hits the database and must run on the thread pool to avoid
  // blocking the I/O coroutine thread.
  auto res = co_await net::co_spawn(
      pool,
      [&ctx, filter]() -> net::awaitable<Result>
      {
        Result r;
        try
        {
          r.mechanics = ctx.mechanicService.searchMechanics(filter);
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
                                           json(res.mechanics), ver, ka);
}

// GET /mechanics/{id}
net::awaitable<http::response<http::string_body>>
MechanicsHandler::getProfile(MechanicId mechanicId, unsigned ver, bool ka,
                             ServiceContext &ctx, net::thread_pool &pool)
{
  // optional<MechanicDTO> is the engine's convention for "not found" — returning
  // nullopt rather than throwing avoids using exceptions for normal control flow.
  // An exception here means something went genuinely wrong (DB error etc.), so
  // we map nullopt → 404 and exception → 500.
  struct Result
  {
    std::optional<MechanicDTO> mechanic;
    std::string error;
  };

  auto res = co_await net::co_spawn(
      pool,
      [&ctx, mechanicId]() -> net::awaitable<Result>
      {
        Result r;
        try
        {
          r.mechanic = ctx.mechanicService.getMechanicProfile(mechanicId);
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

  if (!res.mechanic.has_value())
    co_return http_utils::make_error(http::status::not_found,
                                     "Mechanic not found", ver, ka);

  co_return http_utils::make_json_response(http::status::ok,
                                           json(res.mechanic.value()), ver, ka);
}

// PUT /mechanics/{id}
// Note: the comment in the original .h said PATCH, but this handler actually
// checks http::verb::put. The verb is PUT.
net::awaitable<http::response<http::string_body>>
MechanicsHandler::updateProfile(MechanicId id, const http::request<http::string_body> &req,
                                unsigned ver, bool ka,
                                ServiceContext &ctx, net::thread_pool &pool)
{
  // No ownership check is performed here — unlike the sub-resource routes,
  // updateProfile does not call canAccessMechanicRoute. This means any caller
  // with knowledge of a mechanic ID can overwrite that mechanic's profile
  // without being authenticated as that mechanic. This is a known limitation.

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

  MechanicUpdateDTO updateMechanic = body.get<MechanicUpdateDTO>();

  struct Result
  {
    bool ok{false};
    std::string error;
  };

  auto res = co_await net::co_spawn(
      pool,
      [&ctx, id, updateMechanic]() -> net::awaitable<Result>
      {
        Result r;
        try
        {
          r.ok = ctx.mechanicService.updateMechanicProfile(id, updateMechanic);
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

  // res.ok (false when no rows were affected) is not checked here, so a PUT
  // to a non-existent mechanic ID silently returns 200 rather than 404.
  // This is consistent with how the endpoint is currently used but differs
  // from the stricter behaviour in Customers and Jobs.
  co_return http_utils::make_json_response(http::status::ok,
                                           json{{"message", "Mechanic profile updated"}}, ver, ka);
}

// GET /mechanics/{id}/jobs
net::awaitable<http::response<http::string_body>>
MechanicsHandler::listOpenJobs(MechanicId mechId, unsigned ver, bool ka,
                               ServiceContext &ctx, net::thread_pool &pool,
                               const std::optional<AuthInfo> &auth)
{
  // Auth is checked before any DB work. A mechanic must be logged in as
  // themselves to see their own job queue — this prevents mechanics from
  // querying each other's workloads.
  if (!canAccessMechanicRoute(auth, mechId))
    co_return http_utils::make_error(http::status::forbidden,
                                     "Forbidden", ver, ka);

  struct Result
  {
    std::vector<JobDTO> jobs;
    std::string error;
  };

  auto res = co_await net::co_spawn(
      pool,
      [&ctx, mechId]() -> net::awaitable<Result>
      {
        Result r;
        try
        {
          r.jobs = ctx.mechanicService.listOpenJobs(mechId);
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

// GET /mechanics/{id}/completed-jobs
net::awaitable<http::response<http::string_body>>
MechanicsHandler::listCompletedJobs(MechanicId mechId, unsigned ver, bool ka,
                                    ServiceContext &ctx, net::thread_pool &pool,
                                    const std::optional<AuthInfo> &auth)
{
  // Same ownership guard as listOpenJobs — completed job history is private
  // to the mechanic and should not be readable by other parties.
  if (!canAccessMechanicRoute(auth, mechId))
    co_return http_utils::make_error(http::status::forbidden,
                                     "Forbidden", ver, ka);

  struct Result
  {
    std::vector<JobDTO> jobs;
    std::string error;
  };

  auto res = co_await net::co_spawn(
      pool,
      [&ctx, mechId]() -> net::awaitable<Result>
      {
        Result r;
        try
        {
          r.jobs = ctx.mechanicService.listCompletedJobs(mechId);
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

// GET /mechanics/{id}/appointments
net::awaitable<http::response<http::string_body>>
MechanicsHandler::listMechanicAppts(MechanicId id, unsigned ver, bool ka,
                                    ServiceContext &ctx, net::thread_pool &pool,
                                    const std::optional<AuthInfo> &auth)
{
  // Appointment requests are sensitive (customer contact details are embedded
  // in the DTO), so this route is mechanic-only.
  if (!canAccessMechanicRoute(auth, id))
    co_return http_utils::make_error(http::status::forbidden,
                                     "Forbidden", ver, ka);

  struct Result
  {
    std::vector<AppointmentDTO> appointments;
    std::string error;
  };

  auto res = co_await net::co_spawn(
      pool,
      [&ctx, id]() -> net::awaitable<Result>
      {
        Result r;
        try
        {
          // Note: the engine method is named listIncomingRequests rather than
          // listAppointments. The name reflects that, from the mechanic's
          // perspective, these are pending requests awaiting acceptance, not a
          // general appointment history. The endpoint name "appointments" is
          // used on the HTTP side for consistency with the rest of the API.
          r.appointments = ctx.mechanicService.listIncomingRequests(id);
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

// GET /mechanics/{id}/reviews
net::awaitable<http::response<http::string_body>>
MechanicsHandler::listMechanicReviews(MechanicId mechId, unsigned ver, bool ka,
                                      ServiceContext &ctx, net::thread_pool &pool,
                                      const std::optional<AuthInfo> &auth)
{
  // Reviews written about a mechanic are restricted to the mechanic themselves.
  // While reviews could arguably be public (they reflect service quality),
  // the current design gates them behind ownership to keep the data model
  // consistent with the other protected sub-routes.
  if (!canAccessMechanicRoute(auth, mechId))
    co_return http_utils::make_error(http::status::forbidden,
                                     "Forbidden", ver, ka);

  struct Result
  {
    std::vector<ReviewDTO> reviews;
    std::string error;
  };

  auto res = co_await net::co_spawn(
      pool,
      [&ctx, mechId]() -> net::awaitable<Result>
      {
        Result r;
        try
        {
          r.reviews = ctx.mechanicService.listMyReviews(mechId);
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

// GET /mechanics/{id}/monthly-earnings
net::awaitable<http::response<http::string_body>>
MechanicsHandler::getMonthlyEarnings(MechanicId mechId, unsigned ver, bool ka,
                                     ServiceContext &ctx, net::thread_pool &pool,
                                     const std::optional<AuthInfo> &auth)
{
  if (!canAccessMechanicRoute(auth, mechId))
    co_return http_utils::make_error(http::status::forbidden,
                                     "Forbidden", ver, ka);

  struct Result
  {
    double totalEarnings{0.0};
    std::string error;
  };

  auto res = co_await net::co_spawn(
      pool,
      [&ctx, mechId]() -> net::awaitable<Result>
      {
        Result r;
        try
        {
          r.totalEarnings = ctx.mechanicService.getMonthlyEarnings(mechId);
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
                                           json{{"totalEarnings", res.totalEarnings}}, ver, ka);
}
