/**
 * @file Appointments.cpp
 * @brief Appointment endpoint implementation — create, get, status, start-job.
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
  // Use a switch to determine which specific appointment-related operation to perform based on the URL path and HTTP method
  switch (path_parts.size())
  {
  case 1:
    if (req.method() == http::verb::post)
    {
      // POST /appointments
      co_return co_await createAppointment(req, ver, ka, ctx, pool);
    }
    co_return http_utils::make_error(http::status::method_not_allowed,
                                     "Method not allowed", ver, ka);
  case 2:
    if (req.method() == http::verb::get)
    {
      // GET /appointments/{id}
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
    AppointmentId id = http_utils::parse_int(path_parts[1]);
    if (id < 0)
      co_return http_utils::make_error(http::status::bad_request,
                                       "Invalid Appointment ID", ver, ka);
    if (path_parts[2] == "status" && req.method() == http::verb::patch)
    {
      // PATCH /appointments/{id}/status
      co_return co_await updateAppointmentStatus(id, req, ver, ka, ctx, pool, auth);
    }
    if (path_parts[2] == "job" && req.method() == http::verb::post)
    {
      // POST /appointments/{id}/job
      co_return co_await startJob(id, req, ver, ka, ctx, pool);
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
  struct Result
  {
    AppointmentId id{-1};
    std::string error;
    bool badRequest{false};
  };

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

  struct Result
  {
    bool success{false};
    std::string error;
    bool badRequest{false};
    bool forbidden{false};
    bool notFound{false};
    std::optional<AppointmentDTO> appointment;
  };

  const AuthInfo actor = *auth;

  auto res = co_await net::co_spawn(
      pool,
      [&ctx, id, actor, statusUpdate, scheduledAt, note]() -> net::awaitable<Result>
      {
        Result r;
        try
        {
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

// POST /appointments/{id}/job
// TODO: FOR THIS ENDPOINT, WE PROBABLY ALSO NEED TO PASS THE MECHANIC ID IN THE BODY, OR SOMEHOW AUTHENTICATE THE MECHANIC, TO ENSURE THEY HAVE THE RIGHT TO START A JOB FOR THIS APPOINTMENT
// FOR NOW WE PASS THE ENTIRE APPOINTMENT DTO
net::awaitable<http::response<http::string_body>>
AppointmentsHandler::startJob(AppointmentId id, const http::request<http::string_body> &req,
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
  AppointmentDTO appointment;
  try
  {
    appointment = body.get<AppointmentDTO>();
  }
  catch (const std::exception &e)
  {
    co_return http_utils::make_error(http::status::bad_request,
                                     std::string("Bad appointment payload: ") + e.what(),
                                     ver, ka);
  }

  struct Result
  {
    bool success{false};
    std::string error;
  };

  auto res = co_await net::co_spawn(
      pool,
      [&ctx, id, appointment]() mutable -> net::awaitable<Result>
      {
        Result r;
        try
        {
          ctx.mechanicService.startJobFromAppointment(appointment.mechanicId, id);
          r.success = true;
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
  if (!res.success)
    co_return http_utils::make_error(http::status::bad_request,
                                     "Could not start job from appointment", ver, ka);

  co_return http_utils::make_json_response(http::status::ok,
                                           json{{"message", "Work order opened and awaiting vehicle drop-off"}}, ver, ka);
}
