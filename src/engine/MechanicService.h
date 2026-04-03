/**
 * @file MechanicService.h
 * @brief Business logic for mechanic operations — profile, appointments,
 *        job lifecycle, notes, and reviews.
 * @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
 */

#ifndef MECHANICSERVICE_H
#define MECHANICSERVICE_H

#include <string>
#include <vector>
#include "torquedesk/DTO.h"
#include "Records.h"
#include "DatabaseManager.h"



/// @brief Service handling all mechanic-facing business logic.
/// @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
class MechanicService {

private:
    DatabaseManager& db; ///< shared DB instance

public:
    /// @brief Construct the mechanic service with a shared database manager.
    /// @param db Shared DatabaseManager instance.
    explicit MechanicService(DatabaseManager& db);
    /// @brief Destroy the mechanic service.
    ~MechanicService();

    // profile

    /// @brief Create a new mechanic profile linked to an existing user.
    /// @param userId Mechanic user id.
    /// @param profile Mechanic profile payload.
    /// @return Mechanic id of the created profile.
    /// @throws std::runtime_error If user is missing, role is invalid, or profile exists.
    MechanicId createMechanicProfile(UserId userId, const MechanicCreate& profile);
    /// @brief Fetch mechanic profile by user ID.
    /// @param mechanicId Mechanic user id.
    /// @return Mechanic profile DTO.
    /// @throws std::runtime_error If profile is missing.
    MechanicDTO getMechanicProfile(MechanicId mechanicId);
    /// @brief Update editable mechanic profile fields.
    /// @param mechanicId Mechanic user id.
    /// @param updates Profile updates.
    /// @return True if update succeeds.
    /// @throws std::runtime_error If profile is missing.
    bool updateMechanicProfile(MechanicId mechanicId, MechanicUpdateDTO updates);

    // appointments

    /// @brief List pending appointment requests for a mechanic.
    /// @param mechanicId Mechanic user id.
    /// @return Appointment request list.
    std::vector<AppointmentDTO> listIncomingRequests(MechanicId mechanicId);
    /// @brief Accept a pending appointment request.
    /// @param appointmentId Appointment id.
    /// @return True if accepted.
    /// @throws std::runtime_error If appointment is missing or in wrong state.
    bool AcceptAppointment(AppointmentId appointmentId);
    /// @brief Decline an appointment with a note.
    /// @param appointmentId Appointment id.
    /// @param note Decline reason.
    /// @return True if decline succeeds.
    /// @throws std::runtime_error If appointment is missing or in wrong state.
    bool declineAppointment(AppointmentId appointmentId, std::string note);
    /// @brief Propose a new time slot for an appointment.
    /// @param appointmentId Appointment id.
    /// @param proposedSlot Proposed replacement time slot.
    /// @param note Reschedule note.
    /// @return True if reschedule succeeds.
    /// @throws std::runtime_error If appointment is missing or in wrong state.
    bool RescheduleAppointment(AppointmentId appointmentId, TimeSlot proposedSlot, std::string note);
    /// @brief List appointments within a date range.
    /// @param mechanicId Mechanic user id.
    /// @param dateRange Requested date range filter.
    /// @return Appointment summary list.
    std::vector<AppointmentDTO> listAppointments(MechanicId mechanicId, DateRange dateRange);
    /// @brief Get full details for a single appointment.
    /// @param appointmentId Appointment id.
    /// @return Enriched appointment details.
    /// @throws std::runtime_error If appointment is missing.
    AppointmentDTO getAppointmentDetails(AppointmentId appointmentId);

    // jobs

    /// @brief Create a new job from a confirmed appointment.
    /// @param mechanicId Mechanic user id.
    /// @param appointmentId Appointment id.
    /// @return Created job id.
    /// @throws std::runtime_error If ownership or appointment state checks fail.
    JobId startJobFromAppointment(MechanicId mechanicId, AppointmentId appointmentId);
    /// @brief List all open (non-complete) jobs for a mechanic.
    /// @param mechanicId Mechanic user id.
    /// @return Open job list.
    std::vector<JobDTO> listOpenJobs(MechanicId mechanicId);
    /// @brief List all completed jobs for a mechanic.
    /// @param mechanicId Mechanic user id.
    /// @return Completed job list.
    std::vector<JobDTO> listCompletedJobs(MechanicId mechanicId);
    /// @brief Get mechanic earnings for the current UTC month.
    /// @param mechanicId Mechanic user id.
    /// @return Total labour earnings this month.
    double getMonthlyEarnings(MechanicId mechanicId);
    /// @brief Get full job details including notes.
    /// @param jobId Job id.
    /// @return Enriched job details.
    /// @throws std::runtime_error If job is missing.
    JobDTO getJob(JobId jobId);
    /// @brief Advance a job to a new stage with progress and optional note.
    /// @param mechanicId Mechanic user id.
    /// @param jobId Job id.
    /// @param stage New job stage.
    /// @param percentCompleted New percent complete value.
    /// @param note Optional update note.
    /// @return True if update succeeds.
    bool updateJobStage(MechanicId mechanicId, JobId jobId, JobStage stage, int percentCompleted, std::string note);
    /// @brief Flag a job as blocked with reasoning.
    /// @param mechanicId Mechanic user id.
    /// @param jobId Job id.
    /// @param reasoning Block reason.
    /// @return True if update succeeds.
    bool markJobBlocked(MechanicId mechanicId, JobId jobId, const std::string& reasoning);
    /// @brief Mark a job as complete with a summary note.
    /// @param mechanicId Mechanic user id.
    /// @param jobId Job id.
    /// @param completionSum Completion summary text.
    /// @return True if completion succeeds.
    bool markJobComplete(MechanicId mechanicId, JobId jobId, const std::string& completionSum);

    // job notes

    /// @brief Add a note to a job's activity log.
    /// @param mechanicId Mechanic user id.
    /// @param jobId Job id.
    /// @param text Note text.
    /// @return Created job note id.
    JobNoteId addJobNote(MechanicId mechanicId, JobId jobId, const std::string& text);
    /// @brief List all notes for a job.
    /// @param jobId Job id.
    /// @return Job note list.
    std::vector<JobNoteDTO> listJobNotes(JobId jobId);

    // job labour items

    /// @brief Add a labour line-item to a job.
    /// @param mechanicId Mechanic user id.
    /// @param jobId Job id.
    /// @param description Labour description.
    /// @param hours Labour hours.
    /// @param ratePerHour Hourly rate.
    /// @return Created labour item id.
    LabourItemId addLabourItem(MechanicId mechanicId, JobId jobId,
                               const std::string &description, double hours, double ratePerHour);
    /// @brief List all labour items for a job.
    /// @param jobId Job id.
    /// @return Labour item list.
    std::vector<LabourItemDTO> listLabourItems(JobId jobId);
    /// @brief Delete a labour item from a job.
    /// @param mechanicId Mechanic user id.
    /// @param jobId Job id.
    /// @param itemId Labour item id.
    /// @return True if deletion succeeds.
    bool deleteLabourItem(MechanicId mechanicId, JobId jobId, LabourItemId itemId);

    // reviews

    /// @brief List all reviews received by this mechanic.
    /// @param mechanicId Mechanic user id.
    /// @return Review list.
    std::vector<ReviewDTO> listMyReviews(MechanicId mechanicId);

    // internal helpers

    /// @brief Throw if mechanic doesn't own the appointment.
    /// @param mechanicId Mechanic user id.
    /// @param appointmentId Appointment id.
    /// @throws std::runtime_error If appointment is missing or belongs to another mechanic.
    void validateMechanicOwnAppointment(MechanicId mechanicId, AppointmentId appointmentId);
    /// @brief Throw if mechanic doesn't own the job.
    /// @param mechanicId Mechanic user id.
    /// @param jobId Job id.
    /// @throws std::runtime_error If job is missing or belongs to another mechanic.
    void validateMechanicOwnsJob(MechanicId mechanicId, JobId jobId);
    /// @brief Return the default job stage progression.
    /// @return Default ordered stage list.
    std::vector<JobStage> buildDefaultStages();
    /// @brief Search mechanics by filter criteria.
    /// @param filters Search filters.
    /// @return Mechanic profile summaries.
    std::vector<MechanicDTO> searchMechanics(const MechanicSearchFilter &filters); 

};



#endif //MECHANICSERVICE_H
