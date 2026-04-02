/**
 * @file Appointments.cpp
 * @brief Appointment endpoint implementation — create, get, and status updates.
 * @author Shane Edelstein, Kalan Roye
 */
#include "Appointments.h"

using json = nlohmann::json;

net::awaitable<http::response<http::string_body>>
AppointmentsHandler::handle(const http::request<http::string_body> &req,
                            const std::vector<std::string> &path_parts,
                            ServiceContext &ctx,
                            net::thread_pool &pool,
                            const std::optional<AuthInfo> &auth)
{

  const unsigned ver = req.version();
  const bool ka = req.keep_alive();

  // The HttpSession strips the handler prefix before calling handle(), so
  // path_parts contains only the segments that follow "/appointments".
  // Switching on path depth is the cleanest way to separate collection-level
  // operations (depth 1) from resource-level (depth 2) and sub-resource (depth 3).
  switch (path_parts.size())
  {
  case 1:
    if (req.method() == http::verb::post)
    {
      // POST /appointments — create a new appointment request
      co_return co_await createAppointment(req, ver, ka, ctx, pool);
    }
    // The path "/appointments" is valid but no other verb is supported here.
    // Return 405 (not 404) so the client knows the URL exists but the method is wrong.
    co_return http_utils::make_error(http::status::method_not_allowed,
                                     "Method not allowed", ver, ka);
  case 2:
    if (req.method() == http::verb::get)
    {
      // GET /appointments/{id} — fetch a single appointment by ID
      AppointmentId id = http_utils::parse_int(path_parts[1]);
      if (id < 0)
        co_return http_utils::make_error(http::status::bad_request,
                                         "Invalid Appointment ID", ver, ka);
      co_return co_await getAppointmentById(id, ver, ka, ctx, pool);
    }
    co_return http_utils::make_error(http::status::method_not_allowed,
                                     "Method not allowed", ver, ka);
  case 3:
  {
    // Both sub-resource routes share the same appointment ID at path_parts[1],
    // so parse it once and reuse it in whichever branch matches.
    AppointmentId id = http_utils::parse_int(path_parts[1]);
    if (id < 0)
      co_return http_utils::make_error(http::status::bad_request,
                                       "Invalid Appointment ID", ver, ka);
    if (path_parts[2] == "status" && req.method() == http::verb::patch)
    {
      // PATCH /appointments/{id}/status — advance the appointment lifecycle state
      co_return co_await updateAppointmentStatus(id, req, ver, ka, ctx, pool, auth);
    }
    co_return http_utils::make_error(http::status::not_found,
                                     "Not found", ver, ka);
  }
  default:
    co_return http_utils::make_error(http::status::not_found,
                                     "Not found", ver, ka);
  }
}

// POST /appointments
net::awaitable<http::response<http::string_body>>
AppointmentsHandler::createAppointment(const http::request<http::string_body> &req,
                                       unsigned ver, bool ka,
                                       ServiceContext &ctx, net::thread_pool &pool)
{
  // Phase 1: parse raw JSON. A catch-all here catches completely malformed bodies
  // (syntax errors, binary data, etc.) separately from field-level problems below.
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

  // Phase 2: deserialise into a typed struct. This is a separate try-catch from
  // Phase 1 because the error messages are different: parse failures mean the
  // body isn't JSON at all, while deserialization failures mean the JSON is
  // structurally valid but missing required fields or has wrong types.
  AppointmentCreate appointment;
  try
  {
    appointment = body.get<AppointmentCreate>();
  }
  catch (const std::exception &e)
  {
    co_return http_utils::make_error(http::status::bad_request,
                                     std::string("Bad appointment payload: ") + e.what(),
                                     ver, ka);
  }

  // The Result struct is a value type returned from the co_spawn lambda.
  // We cannot write directly into outer-scope variables from inside the lambda
  // because the coroutine may have moved past the original stack frame by the
  // time the lambda body executes on the thread pool. Returning a struct by
  // value is the safe alternative.
  struct Result
  {
    AppointmentId id{-1};
    std::string error;
    bool badRequest{false};
  };

  // Dispatch the blocking DB write to the thread pool. CustomerService::requestAppointment
  // acquires a SQLite write lock; running it here keeps the I/O coroutine thread free
  // to handle other connections while we wait.
  auto res = co_await net::co_spawn(
      pool,
      [&ctx, appointment]() -> net::awaitable<Result>
      {
        Result r;
        try
        {
          r.id = ctx.customerService.requestAppointment(appointment);
        }
        catch (const std::invalid_argument &e)
        {
          // invalid_argument signals a business-rule violation (e.g. mechanic
          // not available), which maps to a 400 for the client.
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

  // After the appointment is persisted, open a chat conversation between the
  // customer and mechanic as a notification. This is intentionally "best effort":
  // the appointment already exists in the DB at this point, so a messaging failure
  // should not undo a successful booking. Errors are only logged as warnings.
  struct ConversationResult
  {
    bool success{false};
    std::string error;
  };

  auto res2 = co_await net::co_spawn(
      pool,
      [&ctx, appointment]() -> net::awaitable<ConversationResult>

      {
        ConversationResult cr;
        try
        {
          ctx.chatService.startConversation(appointment.customerId, appointment.mechanicId,
                                            "New appointment request: " + appointment.note);
        }
        catch (const std::invalid_argument &e)
        {
          cr.error = e.what();
        }
        co_return cr;
      },
      net::use_awaitable);

  if (!res2.error.empty())
    std::cerr << "Warning: failed to start appointment notification conversation: " << res2.error << std::endl;

  co_return http_utils::make_json_response(http::status::created,
                                           json{{"appointmentId", res.id}}, ver, ka);
}

// GET /appointments/{id}
net::awaitable<http::response<http::string_body>>
AppointmentsHandler::getAppointmentById(AppointmentId id, unsigned ver, bool ka,
                                        ServiceContext &ctx, net::thread_pool &pool)
{
  // The engine returns std::optional<AppointmentDTO> rather than throwing when
  // a record is missing. This lets us distinguish a genuine "not found" (nullopt)
  // from an unexpected engine error (exception caught below), mapping them to
  // 404 and 500 respectively.
  struct Result
  {
    std::optional<AppointmentDTO> appointment;
    std::string error;
  };

  auto res = co_await net::co_spawn(
      pool,
      [&ctx, id]() -> net::awaitable<Result>
      {
        Result r;
        try
        {
          r.appointment = ctx.customerService.getAppointment(id);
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
  if (!res.appointment.has_value())
    co_return http_utils::make_error(http::status::not_found,
                                     "Appointment not found", ver, ka);

  co_return http_utils::make_json_response(http::status::ok,
                                           json(*res.appointment), ver, ka);
}

// PATCH /appointments/{id}/status
net::awaitable<http::response<http::string_body>>
AppointmentsHandler::updateAppointmentStatus(AppointmentId id, const http::request<http::string_body> &req,
                                             unsigned ver, bool ka,
                                             ServiceContext &ctx, net::thread_pool &pool,
                                             const std::optional<AuthInfo> &auth)
{
  // Status changes are actor-scoped: we need to know who is making the request
  // to enforce which transitions are permitted. Reads (getAppointmentById) are
  // public, but writes must be authenticated.
  if (!auth.has_value())
  {
    co_return http_utils::make_error(http::status::unauthorized,
                                     "Authentication required", ver, ka);
  }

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

  // Extract the required "status" field and optional "scheduledAt" / "note" fields.
  // "scheduledAt" carries the agreed appointment time when confirming or proposing a
  // reschedule. "note" lets either party attach a message to the transition.
  AppointmentStatus statusUpdate;
  std::optional<std::string> scheduledAt;
  std::optional<std::string> note;
  try
  {
    if (!body.contains("status"))
      throw std::invalid_argument("Missing status field");

    statusUpdate = body.at("status").get<AppointmentStatus>();

    if (body.contains("scheduledAt"))
    {
      if (!body.at("scheduledAt").is_string())
        throw std::invalid_argument("scheduledAt must be a string");
      scheduledAt = body.at("scheduledAt").get<std::string>();
    }

    if (body.contains("note"))
    {
      if (!body.at("note").is_string())
        throw std::invalid_argument("note must be a string");
      note = body.at("note").get<std::string>();
    }
  }
  catch (const std::exception &e)
  {
    co_return http_utils::make_error(http::status::bad_request,
                                     std::string("Bad status update payload: ") + e.what(), ver, ka);
  }

  // The Result struct carries multiple error-classification flags because the
  // engine throws plain std::runtime_error with a descriptive message rather
  // than typed exceptions. We inspect the message text to decide the HTTP status.
  struct Result
  {
    bool success{false};
    std::string error;
    bool badRequest{false};
    bool forbidden{false};
    bool notFound{false};
    std::optional<AppointmentDTO> appointment;
  };

  // Copy auth by value so the lambda captures a stable copy, not a reference
  // to a stack variable that may no longer be alive when the pool thread runs.
  const AuthInfo actor = *auth;

  auto res = co_await net::co_spawn(
      pool,
      [&ctx, id, actor, statusUpdate, scheduledAt, note]() -> net::awaitable<Result>
      {
        Result r;
        try
        {
          // applyAppointmentTransition is the state-machine enforcement layer.
          // It validates that the requested transition is legal for this actor's
          // role (e.g. only the mechanic can move from REQUESTED → CONFIRMED)
          // and persists the change atomically.
          r.success = ctx.customerService.applyAppointmentTransition(
              id,
              actor.userId,
              actor.role,
              statusUpdate,
              scheduledAt,
              note);
          if (r.success)
            r.appointment = ctx.customerService.getAppointment(id);
        }
        catch (const std::invalid_argument &e)
        {
          r.error = e.what();
          r.badRequest = true;
        }
        catch (const std::runtime_error &e)
        {
          // The engine has no HTTP dependency, so it signals forbidden/not-found
          // conditions via runtime_error messages with predictable keywords.
          // We scan the message here to map them to the correct HTTP status codes.
          r.error = e.what();
          const std::string msg = r.error;
          if (msg.find("forbidden") != std::string::npos)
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

  if (res.notFound)
    co_return http_utils::make_error(http::status::not_found,
                                     res.error, ver, ka);
  if (res.forbidden)
    co_return http_utils::make_error(http::status::forbidden,
                                     res.error, ver, ka);
  if (res.badRequest)
    co_return http_utils::make_error(http::status::bad_request,
                                     res.error, ver, ka);
  if (!res.error.empty())
    co_return http_utils::make_error(http::status::internal_server_error,
                                     res.error, ver, ka);
  if (!res.success)
    co_return http_utils::make_error(http::status::bad_request,
                                     "Could not update appointment status", ver, ka);

  // When the appointment moves to SCHEDULED, both parties have agreed on the time.
  // This is the right moment to open a work-order job so that the appointment
  // appears on the mechanic's dashboard immediately — before the vehicle is dropped off.
  if (statusUpdate == AppointmentStatus::SCHEDULED &&
      (actor.role == UserRole::CUSTOMER || actor.role == UserRole::MECHANIC) &&
      res.appointment.has_value())
  {
    struct StartJobResult
    {
      bool ok{false};
      bool alreadyExists{false};
      std::string error;
    };

    const UserId customerId = res.appointment->customerId;
    const UserId mechanicId = res.appointment->mechanicId;
    auto startJobRes = co_await net::co_spawn(
        pool,
        [&ctx, id, mechanicId]() -> net::awaitable<StartJobResult>
        {
          StartJobResult r;
          try
          {
            ctx.mechanicService.startJobFromAppointment(mechanicId, id);
            r.ok = true;
          }
          catch (const std::exception &e)
          {
            r.error = e.what();
            // A UNIQUE constraint on jobs.appointmentId means a job already exists
            // for this appointment. This can happen if the status transition is
            // retried after a partial failure. Treating it as success makes the
            // operation idempotent rather than surfacing a spurious error.
            if (r.error.find("UNIQUE constraint failed") != std::string::npos &&
                r.error.find("jobs.appointmentId") != std::string::npos)
            {
              r.alreadyExists = true;
              r.ok = true;
            }
          }
          co_return r;
        },
        net::use_awaitable);

    if (!startJobRes.ok)
    {
      std::cerr << "Warning: appointment accepted but job could not be started: "
                << startJobRes.error << std::endl;
    }

    struct MessageResult
    {
      std::string error;
    };

    // Notify the other party that the appointment time was accepted. The recipient
    // is whoever is not the current actor: a mechanic notifies the customer and
    // vice versa.
    const std::string acceptedAt = res.appointment->scheduledAt;
    const UserId recipientId = (actor.role == UserRole::MECHANIC) ? customerId : mechanicId;
    auto acceptedMessageRes = co_await net::co_spawn(
        pool,
        [&ctx, actor, recipientId, acceptedAt, startJobRes]() -> net::awaitable<MessageResult>
        {
          MessageResult r;
          try
          {
            std::string message = "Appointment time accepted";
            if (!acceptedAt.empty())
              message += " at " + acceptedAt;
            if (startJobRes.ok && !startJobRes.alreadyExists)
              message += ". Work order opened and awaiting vehicle drop-off";
            else if (startJobRes.alreadyExists)
              message += ". Job already existed";
            message += ".";
            ctx.chatService.startConversation(actor.userId, recipientId, message);
          }
          catch (const std::exception &e)
          {
            r.error = e.what();
          }
          co_return r;
        },
        net::use_awaitable);

    if (!acceptedMessageRes.error.empty())
      std::cerr << "Warning: failed to send acceptance notification: " << acceptedMessageRes.error << std::endl;
  }

  // When a reschedule is proposed, send the proposed time and note as a chat
  // message to the other party. We only send if a note was provided — a blank
  // message would reach the recipient with no useful context.
  if (statusUpdate == AppointmentStatus::RESCHEDULE_PROPOSED &&
      note.has_value() &&
      !note->empty() &&
      res.appointment.has_value())
  {
    const UserId customerId = res.appointment->customerId;
    const UserId mechanicId = res.appointment->mechanicId;
    const UserId recipientId = (actor.role == UserRole::MECHANIC) ? customerId : mechanicId;
    std::string message = "Proposed new appointment time";
    if (scheduledAt.has_value() && !scheduledAt->empty())
      message += " at " + *scheduledAt;
    message += ": " + *note;

    struct MessageResult
    {
      std::string error;
    };

    auto messageRes = co_await net::co_spawn(
        pool,
        [&ctx, actor, recipientId, message]() -> net::awaitable<MessageResult>
        {
          MessageResult r;
          try
          {
            ctx.chatService.startConversation(actor.userId, recipientId, message);
          }
          catch (const std::exception &e)
          {
            r.error = e.what();
          }
          co_return r;
        },
        net::use_awaitable);

    if (!messageRes.error.empty())
      std::cerr << "Warning: failed to send reschedule proposal note: " << messageRes.error << std::endl;
  }

  co_return http_utils::make_json_response(http::status::ok,
                                           json{{"message", "Appointment status updated successfully"},
                                                {"status", statusUpdate}},
                                           ver, ka);
}
