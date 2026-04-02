/**
 * @file Symptoms.h
 * @brief Handler for /symptoms/{id} — get, update, delete.
 * @author Shane Edelstein, Kalan Roye
 */
#pragma once

#include "EndpointHandler.h"

/**
 * @brief HTTP endpoint handler for the /symptoms resource group.
 *
 * Manages read, update, and delete operations on individual symptom forms.
 * Symptom forms are pre-appointment diagnostic records submitted by customers
 * to describe vehicle issues before booking a mechanic. This handler operates
 * only on existing forms identified by ID — creation of new forms is handled
 * through the /users/{id}/symptoms route in CustomersHandler.
 *
 * @note No authentication or ownership check is currently performed on any
 *       route in this handler. Any caller with knowledge of a symptom form ID
 *       can read, modify, or delete it. This is a known limitation.
 *
 * Blocking database calls are offloaded to a Boost.Asio thread pool so the
 * coroutine I/O thread is never stalled.
 */
class SymptomsHandler : public EndpointHandler
{
public:
  /**
   * @brief Routes an incoming HTTP request to the appropriate symptom form operation.
   *
   * Expects a symptom form ID in path_parts[1] for all operations. Dispatches
   * on HTTP method:
   *   - GET    → getForm
   *   - PATCH  → updateForm
   *   - DELETE → deleteForm
   *
   * Returns 400 Bad Request if the form ID cannot be parsed as a non-negative
   * integer, and 405 Method Not Allowed for unrecognised verbs.
   *
   * @note This handler assumes path_parts has at least two elements and accesses
   *       path_parts[1] without a bounds check. It relies on the registration in
   *       HttpSession ensuring all dispatched paths include an ID segment.
   *
   * @param req        The full incoming HTTP request.
   * @param path_parts URL path segments after the handler prefix
   *                   (e.g. {"symptoms", "3"}).
   * @param ctx        Service context holding references to all engine services.
   * @param pool       Thread pool used to dispatch blocking database calls.
   * @param auth       Decoded JWT auth info; currently unused — no auth is enforced.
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
   * @brief Retrieves a single symptom form by its unique ID.
   *
   * Calls CustomerService::getSymptomForm on the thread pool and serializes
   * the resulting SymptomFormDTO to JSON. Returns 404 if no form with the
   * given ID exists.
   *
   * @param formId The symptom form ID parsed from the URL path.
   * @param ver    HTTP version of the request.
   * @param ka     Keep-alive flag from the request.
   * @param ctx    Service context providing access to CustomerService.
   * @param pool   Thread pool for dispatching the blocking database read.
   * @return       200 OK with the serialized SymptomFormDTO on success,
   *               404 Not Found if the form does not exist,
   *               500 Internal Server Error on unexpected engine failure.
   */
  net::awaitable<http::response<http::string_body>>
  getForm(SymptomFormId formId, unsigned ver, bool ka,
          ServiceContext &ctx, net::thread_pool &pool);

  /**
   * @brief Updates mutable fields on an existing symptom form.
   *
   * Parses the request body as a SymptomFormUpdate and calls
   * CustomerService::updateSymptomForm on the thread pool. Returns 404 if
   * the engine reports that no rows were affected (form does not exist).
   *
   * @note The request body is deserialized directly without a try-catch on the
   *       SymptomFormUpdate conversion. A field type mismatch in the JSON will
   *       propagate as a 500 rather than a 400 — this deviates from the
   *       two-phase parse pattern used in other handlers.
   *
   * @note The current DTO type is SymptomFormUpdate. A TODO exists in the
   *       implementation to migrate to SymptomFormUpdateDTO once the engine's
   *       CustomerService is updated to support it.
   *
   * @param formId The symptom form ID parsed from the URL path.
   * @param req    The HTTP request whose body contains the SymptomFormUpdate JSON payload.
   * @param ver    HTTP version of the request.
   * @param ka     Keep-alive flag from the request.
   * @param ctx    Service context providing access to CustomerService.
   * @param pool   Thread pool for dispatching the blocking database write.
   * @return       200 OK with a success confirmation on success,
   *               400 Bad Request on malformed JSON body,
   *               404 Not Found if the form does not exist,
   *               500 Internal Server Error on unexpected engine failure or DTO type mismatch.
   */
  net::awaitable<http::response<http::string_body>>
  updateForm(SymptomFormId formId, const http::request<http::string_body> &req,
             unsigned ver, bool ka,
             ServiceContext &ctx, net::thread_pool &pool);

  /**
   * @brief Permanently deletes a symptom form by its unique ID.
   *
   * Calls CustomerService::deleteSymptomForm on the thread pool. Returns 404
   * if the engine reports that no rows were affected (form does not exist or
   * was already deleted).
   *
   * @param formId The symptom form ID parsed from the URL path.
   * @param ver    HTTP version of the request.
   * @param ka     Keep-alive flag from the request.
   * @param ctx    Service context providing access to CustomerService.
   * @param pool   Thread pool for dispatching the blocking database delete.
   * @return       200 OK with a success confirmation on success,
   *               404 Not Found if the form does not exist,
   *               500 Internal Server Error on unexpected engine failure.
   */
  net::awaitable<http::response<http::string_body>>
  deleteForm(SymptomFormId formId, unsigned ver, bool ka,
             ServiceContext &ctx, net::thread_pool &pool);
};
