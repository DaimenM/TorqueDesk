/**
 * @file Jobs.h
 * @brief Handler for /jobs/{id} — get, stage update, complete, notes.
 */
#pragma once

#include "EndpointHandler.h"

/// @brief Handles requests to /jobs and /jobs/{id}.
class JobsHandler : public EndpointHandler
{
public:
  net::awaitable<http::response<http::string_body>>
  handle(const http::request<http::string_body> &req,
         const std::vector<std::string> &path_parts,
         ServiceContext &ctx,
         net::thread_pool &pool,
         const std::optional<AuthInfo> &auth) override;

private:
  // GET /jobs/{id}
  net::awaitable<http::response<http::string_body>>
  getJob(JobId id, unsigned ver, bool ka, ServiceContext &ctx, net::thread_pool &pool);
  // PATCH /jobs/{id}/stage
  net::awaitable<http::response<http::string_body>>
  updateStage(JobId id, const http::request<http::string_body> &req,
              unsigned ver, bool ka, ServiceContext &ctx, net::thread_pool &pool);
  // POST /jobs/{id}/complete
  net::awaitable<http::response<http::string_body>>
  completeJob(JobId id, const http::request<http::string_body> &req,
              unsigned ver, bool ka, ServiceContext &ctx, net::thread_pool &pool);
  // GET /jobs/{id}/notes
  net::awaitable<http::response<http::string_body>>
  getJobNotes(JobId id, unsigned ver, bool ka, ServiceContext &ctx, net::thread_pool &pool);
  // POST /jobs/{id}/notes
  net::awaitable<http::response<http::string_body>>
  addJobNote(JobId id, const http::request<http::string_body> &req,
             unsigned ver, bool ka, ServiceContext &ctx, net::thread_pool &pool);
  // GET /jobs/{id}/labour-items
  net::awaitable<http::response<http::string_body>>
  getLabourItems(JobId id, unsigned ver, bool ka, ServiceContext &ctx, net::thread_pool &pool);
  // POST /jobs/{id}/labour-items
  net::awaitable<http::response<http::string_body>>
  addLabourItem(JobId id, const http::request<http::string_body> &req,
                unsigned ver, bool ka, ServiceContext &ctx, net::thread_pool &pool);
  // DELETE /jobs/{id}/labour-items/{itemId}
  net::awaitable<http::response<http::string_body>>
  deleteLabourItem(JobId id, LabourItemId itemId, const http::request<http::string_body> &req,
                   unsigned ver, bool ka, ServiceContext &ctx, net::thread_pool &pool);
};
