/**
 * @file MechanicService.h
 * @brief Service-layer mechanic workflows for profiles, appointments, jobs,
 *        labour items, and reviews.
 * @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
 */

#ifndef MECHANICSERVICE_H
#define MECHANICSERVICE_H

#include <string>
#include <vector>
#include "torquedesk/DTO.h"
#include "Records.h"
#include "DatabaseManager.h"

/**
 * @brief Coordinates mechanic-facing domain operations.
 *
 * @details MechanicService composes DatabaseManager operations into higher
 * level workflows used by endpoints and tests: profile management, appointment
 * triage, job lifecycle updates, labour tracking, and review views. It also
 * enforces mechanic ownership checks before mutating appointment or job data.
 *
 * @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
 */
class MechanicService
{

private:
    DatabaseManager &db; /**< Shared DatabaseManager dependency (non-owning). */

public:
    /**
     * @brief Constructs the mechanic service with a shared database manager.
     *
     * @details Stores a reference to the shared persistence layer used by all
     * mechanic workflows.
     *
     * @param db Shared DatabaseManager instance.
     * @return None.
     */
    explicit MechanicService(DatabaseManager &db);

    /**
     * @brief Destroys the mechanic service instance.
     *
     * @details Default destructor; no additional cleanup beyond referenced
     * dependency lifetime managed externally.
     *
     * @return None.
     */
    ~MechanicService();

    // profile

    /**
     * @brief Creates a mechanic profile for an existing mechanic user.
     *
     * @details Verifies the user exists, confirms role == MECHANIC, rejects
     * duplicate profile creation, then persists profile fields through the
     * database update path and returns the linked mechanic/user identifier.
     *
     * @param userId Mechanic user identifier.
     * @param profile Mechanic profile creation payload.
     * @return Created mechanic identifier.
     * @throws std::runtime_error If user/role checks fail, profile already
     *         exists, or persistence/readback fails.
     */
    MechanicId createMechanicProfile(UserId userId, const MechanicCreate &profile);

    /**
     * @brief Retrieves a mechanic profile by mechanic/user id.
     *
     * @details Loads profile fields and computes review aggregates
     * (averageRating, reviewCount) from persisted review rows.
     *
     * @param mechanicId Mechanic user identifier.
     * @return Mechanic profile DTO.
     * @throws std::runtime_error If the profile cannot be found or persistence
     *         access fails.
     */
    MechanicDTO getMechanicProfile(MechanicId mechanicId);

    /**
     * @brief Applies partial updates to an existing mechanic profile.
     *
     * @details Requires an existing mechanic row first, then maps the DTO
     * update payload into database update fields.
     *
     * @param mechanicId Mechanic user identifier.
     * @param updates Partial profile updates.
     * @return True when the update succeeds.
     * @throws std::runtime_error If the profile is missing or persistence fails.
     */
    bool updateMechanicProfile(MechanicId mechanicId, MechanicUpdateDTO updates);

    // appointments

    /**
     * @brief Lists incoming appointment requests for a mechanic.
     *
     * @details Fetches all mechanic appointments and keeps only REQUESTED and
     * RESCHEDULE_PROPOSED statuses. Each result is enriched with customer,
     * vehicle, and best-effort symptom context fields.
     *
     * @param mechanicId Mechanic user identifier.
     * @return Incoming appointment request DTO list.
     * @throws std::runtime_error If database access fails.
     */
    std::vector<AppointmentDTO> listIncomingRequests(MechanicId mechanicId);

    /**
     * @brief Accepts a pending appointment request.
     *
     * @details Only REQUESTED appointments are accepted. The method wraps the
     * status change to SCHEDULED in a transaction to keep future follow-up
     * side-effects safe to add atomically.
     *
     * @param appointmentId Appointment identifier.
     * @return True when acceptance succeeds; false when the status update did
     *         not affect any row.
     * @throws std::runtime_error If appointment is missing, in an invalid
     *         source state, or persistence fails.
     */
    bool AcceptAppointment(AppointmentId appointmentId);

    /**
     * @brief Declines a pending appointment request.
     *
     * @details Only REQUESTED appointments can be declined. Uses the dedicated
     * cancellation path to persist status and decline reason together.
     *
     * @param appointmentId Appointment identifier.
     * @param note Decline reason to persist in appointment note text.
     * @return True when decline succeeds.
     * @throws std::runtime_error If appointment is missing, in an invalid
     *         source state, or persistence fails.
     */
    bool declineAppointment(AppointmentId appointmentId, std::string note);

    /**
     * @brief Proposes a new time slot for an appointment.
     *
     * @details Allows transitions from REQUESTED or SCHEDULED to
     * RESCHEDULE_PROPOSED while persisting proposedSlot.start and note text.
     *
     * @param appointmentId Appointment identifier.
     * @param proposedSlot Proposed replacement slot (start timestamp used).
     * @param note Reschedule note to persist.
     * @return True when reschedule succeeds.
     * @throws std::runtime_error If appointment is missing, in an invalid
     *         source state, or persistence fails.
     */
    bool RescheduleAppointment(AppointmentId appointmentId, TimeSlot proposedSlot, std::string note);

    /**
     * @brief Lists appointments for a mechanic.
     *
     * @details Returns summary cards enriched with customer/vehicle labels.
     * dateRange is currently accepted but not yet applied to filter rows.
     *
     * @param mechanicId Mechanic user identifier.
     * @param dateRange Requested date range filter (currently unused).
     * @return Appointment summary DTO list.
     * @throws std::runtime_error If database access fails.
     */
    std::vector<AppointmentDTO> listAppointments(MechanicId mechanicId, DateRange dateRange);

    /**
     * @brief Retrieves full appointment detail for one appointment.
     *
     * @details Loads the base appointment row and enriches customer, vehicle,
     * and best-effort symptom information for detail rendering.
     *
     * @param appointmentId Appointment identifier.
     * @return Enriched appointment DTO.
     * @throws std::runtime_error If appointment is missing or persistence fails.
     */
    AppointmentDTO getAppointmentDetails(AppointmentId appointmentId);

    // jobs

    /**
     * @brief Starts a job from an appointment.
     *
     * @details Enforces mechanic ownership and appointment-state eligibility
     * (CONFIRMED or SCHEDULED), then atomically creates a job row, transitions
     * the appointment to IN_PROGRESS, and appends an initial work-order note.
     *
     * @param mechanicId Mechanic user identifier.
     * @param appointmentId Appointment identifier.
     * @return Created job identifier.
     * @throws std::runtime_error If ownership/state checks fail or persistence
     *         operations fail.
     */
    JobId startJobFromAppointment(MechanicId mechanicId, AppointmentId appointmentId);

    /**
     * @brief Lists open (non-completed) jobs for a mechanic.
     *
     * @details Maps open job rows to card-style DTOs and enriches with customer
     * and vehicle labels. isBlocked is currently a placeholder flag.
     *
     * @param mechanicId Mechanic user identifier.
     * @return Open job DTO list.
     * @throws std::runtime_error If database access fails.
     */
    std::vector<JobDTO> listOpenJobs(MechanicId mechanicId);

    /**
     * @brief Lists completed jobs for a mechanic.
     *
     * @details Maps completed jobs to DTO cards and enriches each card with
     * customer/vehicle labels plus per-job customer rating when available.
     *
     * @param mechanicId Mechanic user identifier.
     * @return Completed job DTO list.
     * @throws std::runtime_error If database access fails.
     */
    std::vector<JobDTO> listCompletedJobs(MechanicId mechanicId);

    /**
     * @brief Returns current-month labour earnings for a mechanic.
     *
     * @details Requires an existing mechanic profile, then delegates monthly
     * labour subtotal aggregation to the database layer.
     *
     * @param mechanicId Mechanic user identifier.
     * @return Total labour earnings for the current month.
     * @throws std::runtime_error If the mechanic profile is missing or database
     *         access fails.
     */
    double getMonthlyEarnings(MechanicId mechanicId);

    /**
     * @brief Retrieves full job details.
     *
     * @details Returns core job fields, notes, customer/vehicle labels, labour
     * items with aggregated totals, and customer rating metadata when present.
     *
     * @param jobId Job identifier.
     * @return Enriched job DTO.
     * @throws std::runtime_error If job is missing or persistence access fails.
     */
    JobDTO getJob(JobId jobId);

    /**
     * @brief Updates job stage/progress with an optional timeline note.
     *
     * @details Validates mechanic ownership, persists stage/progress, then
     * appends an "update" note when note text is provided.
     *
     * @param mechanicId Mechanic user identifier.
     * @param jobId Job identifier.
     * @param stage Target job stage.
     * @param percentCompleted Target percent-complete value.
     * @param note Optional progress note.
     * @return True when update succeeds.
     * @throws std::runtime_error If ownership checks or persistence fail.
     */
    bool updateJobStage(MechanicId mechanicId, JobId jobId, JobStage stage, int percentCompleted, std::string note);

    /**
     * @brief Marks a job as blocked.
     *
     * @details Validates ownership, writes a blocked sentinel state
     * (REPAIR stage with -1 progress), and appends a "blocked" note.
     *
     * @param mechanicId Mechanic user identifier.
     * @param jobId Job identifier.
     * @param reasoning Block reason text.
     * @return True when update succeeds.
     * @throws std::runtime_error If ownership checks or persistence fail.
     */
    bool markJobBlocked(MechanicId mechanicId, JobId jobId, const std::string &reasoning);

    /**
     * @brief Marks a job as complete and records completion summary.
     *
     * @details Validates ownership, marks job DONE, appends a completion note,
     * and synchronizes the linked appointment status to COMPLETED.
     *
     * @param mechanicId Mechanic user identifier.
     * @param jobId Job identifier.
     * @param completionSum Completion summary text.
     * @return True when completion succeeds.
     * @throws std::runtime_error If ownership checks or persistence fail.
     */
    bool markJobComplete(MechanicId mechanicId, JobId jobId, const std::string &completionSum);

    // job notes

    /**
     * @brief Appends a note to a job timeline.
     *
     * @details Enforces mechanic ownership and stores note text as an "update"
     * typed job note.
     *
     * @param mechanicId Mechanic user identifier.
     * @param jobId Job identifier.
     * @param text Note text.
     * @return Created job note identifier.
     * @throws std::runtime_error If ownership checks or persistence fail.
     */
    JobNoteId addJobNote(MechanicId mechanicId, JobId jobId, const std::string &text);

    /**
     * @brief Lists notes for a job.
     *
     * @details Maps stored job-note rows into note DTOs in database order.
     *
     * @param jobId Job identifier.
     * @return Job note DTO list.
     * @throws std::runtime_error If persistence access fails.
     */
    std::vector<JobNoteDTO> listJobNotes(JobId jobId);

    // job labour items

    /**
     * @brief Adds a labour line-item to a job.
     *
     * @details Validates mechanic ownership, inserts the labour item, then
     * appends an auto-generated update note describing the labour addition.
     *
     * @param mechanicId Mechanic user identifier.
     * @param jobId Job identifier.
     * @param description Labour description.
     * @param hours Labour hours.
     * @param ratePerHour Hourly rate.
     * @return Created labour item identifier.
     * @throws std::runtime_error If ownership checks or persistence fail.
     */
    LabourItemId addLabourItem(MechanicId mechanicId, JobId jobId,
                               const std::string &description, double hours, double ratePerHour);

    /**
     * @brief Lists labour items recorded for a job.
     *
     * @details Maps persisted labour rows into DTOs, preserving stored subtotal
     * and created timestamp fields.
     *
     * @param jobId Job identifier.
     * @return Labour item DTO list.
     * @throws std::runtime_error If persistence access fails.
     */
    std::vector<LabourItemDTO> listLabourItems(JobId jobId);

    /**
     * @brief Deletes a labour item from a job.
     *
     * @details Validates mechanic ownership of the job, then deletes by itemId
     * through the database layer.
     *
     * @param mechanicId Mechanic user identifier.
     * @param jobId Job identifier.
     * @param itemId Labour item identifier.
     * @return True when deletion succeeds.
     * @throws std::runtime_error If ownership checks or persistence fail.
     */
    bool deleteLabourItem(MechanicId mechanicId, JobId jobId, LabourItemId itemId);

    // reviews

    /**
     * @brief Lists reviews received by a mechanic.
     *
     * @details Maps mechanic review rows to DTOs and enriches each item with
     * customer display name when available.
     *
     * @param mechanicId Mechanic user identifier.
     * @return Review DTO list.
     * @throws std::runtime_error If persistence access fails.
     */
    std::vector<ReviewDTO> listMyReviews(MechanicId mechanicId);

    // internal helpers

    /**
     * @brief Validates mechanic ownership of an appointment.
     *
     * @details Loads the appointment row and throws when missing or owned by a
     * different mechanic.
     *
     * @param mechanicId Mechanic user identifier.
     * @param appointmentId Appointment identifier.
     * @return None.
     * @throws std::runtime_error If appointment is missing or not owned by the mechanic.
     */
    void validateMechanicOwnAppointment(MechanicId mechanicId, AppointmentId appointmentId);

    /**
     * @brief Validates mechanic ownership of a job.
     *
     * @details Loads the job row and throws when missing or owned by a
     * different mechanic.
     *
     * @param mechanicId Mechanic user identifier.
     * @param jobId Job identifier.
     * @return None.
     * @throws std::runtime_error If job is missing or not owned by the mechanic.
     */
    void validateMechanicOwnsJob(MechanicId mechanicId, JobId jobId);

    /**
     * @brief Returns the default stage progression used by mechanic workflows.
     *
     * @details Provides the canonical stage order used by progression-related
     * UI or service logic. Currently returned as a static sequence.
     *
     * @return Ordered job stage list.
     */
    std::vector<JobStage> buildDefaultStages();

    /**
     * @brief Searches mechanics by filter criteria.
     *
     * @details Delegates filtering to persistence and enriches each resulting
     * mechanic profile summary with review aggregates.
     *
     * @param filters Mechanic search filters.
     * @return Mechanic profile summary DTOs.
     * @throws std::runtime_error If persistence access fails.
     */
    std::vector<MechanicDTO> searchMechanics(const MechanicSearchFilter &filters);
};

#endif // MECHANICSERVICE_H
