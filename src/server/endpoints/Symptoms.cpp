/**
 * @file Symptoms.cpp
 * @brief Symptom-form endpoint implementation — get, update, delete.
 * @author Shane Edelstein, Kalan Roye
 */
#include "Symptoms.h"

net::awaitable<http::response<http::string_body>>
SymptomsHandler::handle(const http::request<http::string_body> &req,
                        const std::vector<std::string> &path_parts,
                        ServiceContext &ctx,
                        net::thread_pool &pool,
                        const std::optional<AuthInfo> &auth)
{
  const unsigned ver = req.version();
  const bool ka = req.keep_alive();

  // path_parts[1] is accessed directly without checking path_parts.size().
  // This is safe only because HttpSession registers this handler under a prefix
  // that always includes an ID segment (e.g. "symptoms/{id}"), so a bare
  // /symptoms request is never dispatched here. If the registration changes,
  // this line would throw std::out_of_range.
  SymptomFormId formId = http_utils::parse_int(path_parts[1]);
  if (formId < 0)
    co_return http_utils::make_error(http::status::bad_request,
                                     "Invalid symptom form ID", ver, ka);

  // Unlike other handlers that switch on path depth first, this handler switches
  // directly on the HTTP method. There is only one valid path shape (/symptoms/{id}),
  // so the method is the sole distinguishing factor between operations.
  switch (req.method())
  {
  case http::verb::get:
    co_return co_await getForm(formId, ver, ka, ctx, pool);
  case http::verb::patch:
    co_return co_await updateForm(formId, req, ver, ka, ctx, pool);
  case http::verb::delete_:
    co_return co_await deleteForm(formId, ver, ka, ctx, pool);
  default:
    co_return http_utils::make_error(http::status::method_not_allowed,
                                     "Method not allowed", ver, ka);
  }
}

// GET /symptoms/{id}
net::awaitable<http::response<http::string_body>>
SymptomsHandler::getForm(SymptomFormId formId, unsigned ver, bool ka,
                         ServiceContext &ctx, net::thread_pool &pool)
{
  // optional<SymptomFormDTO> is the engine's convention for "not found" —
  // nullopt maps to 404, an exception maps to 500.
  struct Result
  {
    std::optional<SymptomFormDTO> form;
    std::string error;
  };

  auto res = co_await net::co_spawn(
      pool,
      [&ctx, formId]() -> net::awaitable<Result>
      {
        Result r;
        try
        {
          r.form = ctx.customerService.getSymptomForm(formId);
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
  if (!res.form.has_value())
    co_return http_utils::make_error(http::status::not_found,
                                     "Symptom form not found", ver, ka);

  co_return http_utils::make_json_response(http::status::ok,
                                           json(*res.form), ver, ka);
}

// PATCH /symptoms/{id}
net::awaitable<http::response<http::string_body>>
SymptomsHandler::updateForm(SymptomFormId formId, const http::request<http::string_body> &req,
                            unsigned ver, bool ka,
                            ServiceContext &ctx, net::thread_pool &pool)
{
  // Phase 1: raw JSON parse. Failure here means the body is not valid JSON.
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

  // Phase 2: DTO deserialization. Unlike other handlers, this conversion is NOT
  // wrapped in a try-catch. If the JSON has wrong-typed fields or missing required
  // keys, the nlohmann::json exception will propagate up through co_await as an
  // unhandled exception and surface as a 500 Internal Server Error rather than a
  // 400 Bad Request. This is a known deviation from the pattern used elsewhere.
  SymptomFormUpdate formUpdate = body.get<SymptomFormUpdate>();

  // bool success is the engine's convention for write operations: false means
  // no rows were affected (form ID not found), true means the update was applied.
  struct Result
  {
    bool success{false};
    std::string error;
  };

  auto res = co_await net::co_spawn(
      pool,
      [&ctx, formId, formUpdate]() -> net::awaitable<Result>
      {
        Result r;
        try
        {
          r.success = ctx.customerService.updateSymptomForm(formId, formUpdate);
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
    co_return http_utils::make_error(http::status::not_found,
                                     "Symptom form not found", ver, ka);

  // Note: the response key "Symtom form updated" contains a typo (missing 'p').
  // The client does not currently parse this key, so the typo has no functional
  // impact, but it should be corrected if the response contract is ever formalised.
  co_return http_utils::make_json_response(http::status::ok,
                                           json{{"Symtom form updated", true}}, ver, ka);
}

// DELETE /symptoms/{id}
net::awaitable<http::response<http::string_body>>
SymptomsHandler::deleteForm(SymptomFormId formId, unsigned ver, bool ka,
                            ServiceContext &ctx, net::thread_pool &pool)
{
  // Same bool success convention as updateForm — false means no rows were
  // affected, which is treated as a 404 (form not found or already deleted).
  struct Result
  {
    bool success{false};
    std::string error;
  };

  auto res = co_await net::co_spawn(
      pool,
      [&ctx, formId]() -> net::awaitable<Result>
      {
        Result r;
        try
        {
          r.success = ctx.customerService.deleteSymptomForm(formId);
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
    co_return http_utils::make_error(http::status::not_found,
                                     "Symptom form not found", ver, ka);

  // Note: the response key "Symtom form deleted" contains the same typo as
  // updateForm above (missing 'p' in "Symptom").
  co_return http_utils::make_json_response(http::status::ok,
                                           json{{"Symtom form deleted", true}}, ver, ka);
}
