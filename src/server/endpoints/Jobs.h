/**
 * @file Jobs.h
 * @brief Handler for /jobs/{id} — get, stage update, complete, notes, labour items.
 * @author Shane Edelstein, Kalan Roye
 */
#pragma once

#include "EndpointHandler.h"

/**
 * @brief HTTP endpoint handler for work-order job operations.
 *
 * Handles all REST operations on a job record after it has been created via
 * the appointments flow. Covers reading job state, advancing the mechanic's
 * workflow stage, marking a job complete, managing internal notes, and
 * tracking labour line-items (hours + rate) for invoicing purposes. Blocking
 * database calls are offloaded to a Boost.Asio thread pool so the coroutine
 * I/O thread is never stalled.
 */
class JobsHandler : public EndpointHandler
{
public:
       /**
        * @brief Routes an incoming HTTP request to the appropriate job operation.
        *
        * Dispatches on URL path depth and HTTP method:
        *   - 2 parts + GET                          → getJob
        *   - 3 parts + PUT    + "stage"             → updateStage
        *   - 3 parts + POST   + "complete"          → completeJob
        *   - 3 parts + GET    + "notes"             → getJobNotes
        *   - 3 parts + POST   + "notes"             → addJobNote
        *   - 3 parts + GET    + "labour-items"      → getLabourItems
        *   - 3 parts + POST   + "labour-items"      → addLabourItem
        *   - 4 parts + DELETE + "labour-items"/{id} → deleteLabourItem
        *
        * @param req        The full incoming HTTP request.
        * @param path_parts URL path segments after the handler prefix
        *                   (e.g. {"jobs", "7", "notes"}).
        * @param ctx        Service context holding references to all engine services.
        * @param pool       Thread pool used to dispatch blocking database calls.
        * @param auth       Decoded JWT auth info; may be empty for unauthenticated requests.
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
        * @brief Retrieves the full state of a job by its unique ID.
        *
        * Calls MechanicService::getJob on the thread pool and serializes the
        * resulting JobDTO to JSON. Returns 404 if no job with the given ID exists.
        *
        * @param id   The job ID parsed from the URL path.
        * @param ver  HTTP version of the request.
        * @param ka   Keep-alive flag from the request.
        * @param ctx  Service context providing access to MechanicService.
        * @param pool Thread pool for dispatching the blocking database read.
        * @return     200 OK with the serialized JobDTO on success,
        *             404 Not Found if the job does not exist,
        *             500 Internal Server Error on unexpected engine failure.
        */
       net::awaitable<http::response<http::string_body>>
       getJob(JobId id, unsigned ver, bool ka,
              ServiceContext &ctx, net::thread_pool &pool);

       /**
        * @brief Updates the workflow stage and optional progress of a job.
        *
        * Parses the request body for a required "mechanicId", a required "stage"
        * (accepted as either a JobStage enum string or an integer 0–5), and an
        * optional "percentComplete" (−1 to 100, where −1 means unset).
        * Delegates to MechanicService::updateJobStage on the thread pool.
        *
        * @param id    The job ID parsed from the URL path.
        * @param req   The HTTP request whose body contains mechanicId, stage, percentComplete, note.
        * @param ver   HTTP version of the request.
        * @param ka    Keep-alive flag from the request.
        * @param ctx   Service context providing access to MechanicService.
        * @param pool  Thread pool for dispatching the blocking database write.
        * @return      200 OK with {"ok": true} on success,
        *              400 Bad Request on missing or invalid fields,
        *              404 Not Found if the job does not exist or was not updated,
        *              500 Internal Server Error on unexpected engine failure.
        */
       net::awaitable<http::response<http::string_body>>
       updateStage(JobId id, const http::request<http::string_body> &req,
                   unsigned ver, bool ka,
                   ServiceContext &ctx, net::thread_pool &pool);

       /**
        * @brief Marks a job as complete with a required completion note.
        *
        * Parses the request body for a required "mechanicId" and a required
        * non-empty "note". The note is mandatory to ensure every completed job
        * has a written summary for the customer record. Delegates to
        * MechanicService::markJobComplete on the thread pool.
        *
        * @param id    The job ID parsed from the URL path.
        * @param req   The HTTP request whose body contains {"mechanicId": ..., "note": ...}.
        * @param ver   HTTP version of the request.
        * @param ka    Keep-alive flag from the request.
        * @param ctx   Service context providing access to MechanicService.
        * @param pool  Thread pool for dispatching the blocking database write.
        * @return      200 OK with {"ok": true} on success,
        *              400 Bad Request if mechanicId is missing or note is empty,
        *              404 Not Found if the job does not exist or was not updated,
        *              500 Internal Server Error on unexpected engine failure.
        */
       net::awaitable<http::response<http::string_body>>
       completeJob(JobId id, const http::request<http::string_body> &req,
                   unsigned ver, bool ka,
                   ServiceContext &ctx, net::thread_pool &pool);

       /**
        * @brief Returns all notes attached to a job, in insertion order.
        *
        * Calls MechanicService::listJobNotes on the thread pool and serializes
        * the result as a JSON array. An empty array is valid if no notes have
        * been added yet.
        *
        * @param id   The job ID parsed from the URL path.
        * @param ver  HTTP version of the request.
        * @param ka   Keep-alive flag from the request.
        * @param ctx  Service context providing access to MechanicService.
        * @param pool Thread pool for dispatching the blocking database read.
        * @return     200 OK with a JSON array of job note objects,
        *             500 Internal Server Error on unexpected engine failure.
        */
       net::awaitable<http::response<http::string_body>>
       getJobNotes(JobId id, unsigned ver, bool ka,
                   ServiceContext &ctx, net::thread_pool &pool);

       /**
        * @brief Appends a new note to an existing job.
        *
        * Parses the request body for a required non-empty "text" and a required
        * "mechanicId". Delegates to MechanicService::addJobNote on the thread pool
        * and returns the new note's ID.
        *
        * @param id    The job ID parsed from the URL path.
        * @param req   The HTTP request whose body contains {"mechanicId": ..., "text": ...}.
        * @param ver   HTTP version of the request.
        * @param ka    Keep-alive flag from the request.
        * @param ctx   Service context providing access to MechanicService.
        * @param pool  Thread pool for dispatching the blocking database write.
        * @return      201 Created with {"noteId": <id>} on success,
        *              400 Bad Request if text or mechanicId are missing,
        *              500 Internal Server Error on unexpected engine failure.
        */
       net::awaitable<http::response<http::string_body>>
       addJobNote(JobId id, const http::request<http::string_body> &req,
                  unsigned ver, bool ka,
                  ServiceContext &ctx, net::thread_pool &pool);

       /**
        * @brief Returns all labour line-items billed against a job.
        *
        * Calls MechanicService::listLabourItems on the thread pool and serializes
        * the result as a JSON array. An empty array is valid if no items have been
        * recorded yet.
        *
        * @param id   The job ID parsed from the URL path.
        * @param ver  HTTP version of the request.
        * @param ka   Keep-alive flag from the request.
        * @param ctx  Service context providing access to MechanicService.
        * @param pool Thread pool for dispatching the blocking database read.
        * @return     200 OK with a JSON array of labour item objects,
        *             500 Internal Server Error on unexpected engine failure.
        */
       net::awaitable<http::response<http::string_body>>
       getLabourItems(JobId id, unsigned ver, bool ka,
                      ServiceContext &ctx, net::thread_pool &pool);

       /**
        * @brief Adds a new labour line-item to a job for invoicing purposes.
        *
        * Parses the request body for "mechanicId" (required), "description"
        * (required, non-empty), "hours" (required, > 0), and "ratePerHour"
        * (required, >= 0). Delegates to MechanicService::addLabourItem on the
        * thread pool and returns the new item's ID.
        *
        * @param id    The job ID parsed from the URL path.
        * @param req   The HTTP request whose body contains the labour item fields.
        * @param ver   HTTP version of the request.
        * @param ka    Keep-alive flag from the request.
        * @param ctx   Service context providing access to MechanicService.
        * @param pool  Thread pool for dispatching the blocking database write.
        * @return      201 Created with {"itemId": <id>} on success,
        *              400 Bad Request on missing or invalid fields,
        *              500 Internal Server Error on unexpected engine failure.
        */
       net::awaitable<http::response<http::string_body>>
       addLabourItem(JobId id, const http::request<http::string_body> &req,
                     unsigned ver, bool ka,
                     ServiceContext &ctx, net::thread_pool &pool);

       /**
        * @brief Removes a labour line-item from a job.
        *
        * Parses the request body for a required "mechanicId" and delegates to
        * MechanicService::deleteLabourItem on the thread pool. Returns 404 if
        * the item does not exist or does not belong to the specified job.
        *
        * @param id      The job ID parsed from the URL path.
        * @param itemId  The labour item ID parsed from the URL path.
        * @param req     The HTTP request whose body contains {"mechanicId": ...}.
        * @param ver     HTTP version of the request.
        * @param ka      Keep-alive flag from the request.
        * @param ctx     Service context providing access to MechanicService.
        * @param pool    Thread pool for dispatching the blocking database delete.
        * @return        200 OK with {"ok": true} on success,
        *                400 Bad Request if mechanicId is missing,
        *                404 Not Found if the labour item does not exist,
        *                500 Internal Server Error on unexpected engine failure.
        */
       net::awaitable<http::response<http::string_body>>
       deleteLabourItem(JobId id, LabourItemId itemId, const http::request<http::string_body> &req,
                        unsigned ver, bool ka,
                        ServiceContext &ctx, net::thread_pool &pool);
};
