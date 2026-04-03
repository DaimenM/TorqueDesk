/**
 * @file MechanicService.cpp
 * @brief Implementation of MechanicService — mechanic profiles, appointment
 *        handling, job lifecycle, notes, and reviews.
 */

#include "MechanicService.h"
#include <stdexcept>
#include <nlohmann/json.hpp>
#include <iostream>
#include <unordered_map>

using json = nlohmann::json;

MechanicService::MechanicService(DatabaseManager &db) : db(db) {}

MechanicService::~MechanicService() = default;

MechanicId MechanicService::createMechanicProfile(UserId userId, const MechanicCreate &profile)
{
    // Profile creation is tied to an existing user row and role; this prevents
    // creating mechanic records for unrelated account types.
    std::cout << "Creating mechanic profile for userId: " << userId << std::endl;
    auto user = db.getUserRecordById(userId);
    if (!user.has_value())
    {
        throw std::runtime_error("user not found");
    }

    if (user->role != UserRole::MECHANIC)
    {
        throw std::runtime_error("User is not a mechanic");
    }

    // Reject second profile creation attempts explicitly instead of silently
    // updating existing records, so onboarding remains a one-time flow.
    auto existing = db.getMechanicByUserId(userId);
    if (existing.has_value())
    {
        throw std::runtime_error("Mechanic profile has already been created");
    }

    // DatabaseManager exposes profile writes through MechanicUpdate, so map
    // the create payload into that shape before persisting.
    MechanicUpdate update;
    update.specialties = profile.specialties;
    update.displayName = profile.displayName;
    update.shopName = profile.shopName;
    update.hourlyRate = profile.hourlyRate;

    if (!db.updateMechanicProfile(userId, update))
    {
        throw std::runtime_error("Failed to create a mechanic profile");
    }

    auto mechanic = db.getMechanicByUserId(userId);
    if (!mechanic.has_value())
    {
        throw std::runtime_error("Failed to retreat mechanic's profile");
    }

    // In this schema mechanic identity is keyed by the user id.
    return mechanic->userId;
}

MechanicDTO MechanicService::getMechanicProfile(MechanicId mechanicId)
{
    auto mechanic = db.getMechanicByUserId(mechanicId);

    if (!mechanic.has_value())
    {
        throw std::runtime_error("Failed to retrieve the mechanic");
    }

    auto reviews = db.listReviewsForMechanic(mechanicId);

    // Average rating is derived from persisted review rows at read time.
    double avgRating = 0.0;
    if (!reviews.empty())
    {
        double totalRating = 0.0;
        for (const auto &review : reviews)
        {
            totalRating += review.rating;
        }
        avgRating = totalRating / static_cast<double>(reviews.size());
    }

    MechanicDTO profile;
    profile.mechanicId = mechanic->userId;
    profile.displayName = mechanic->displayName;
    profile.userId = mechanic->userId;
    profile.shopName = mechanic->shopName;
    profile.specialties = mechanic->specialties;
    profile.hourlyRate = mechanic->hourlyRate;
    profile.averageRating = avgRating;
    profile.reviewCount = static_cast<int>(reviews.size());

    return profile;
}

bool MechanicService::updateMechanicProfile(MechanicId mechanicId, MechanicUpdateDTO updates)
{
    // Keep "update" semantics strict: profile must already exist.
    auto mechanic = db.getMechanicByUserId(mechanicId);
    if (!mechanic.has_value())
    {
        throw std::runtime_error("Mechanic profile was not found");
    }

    MechanicUpdate update;
    update.specialties = updates.specialties;
    update.displayName = updates.displayName;
    update.shopName = updates.shopName;
    update.hourlyRate = updates.hourlyRate;

    return db.updateMechanicProfile(mechanicId, update);
}

std::vector<MechanicDTO> MechanicService::searchMechanics(const MechanicSearchFilter &filters)
{
    // Filtering is delegated to DB; this layer is responsible for DTO mapping
    // and review aggregate enrichment.
    try
    {
        auto records = db.searchMechanics(filters);
        std::vector<MechanicDTO> results;
        results.reserve(records.size());

        for (const auto &rec : records)
        {
            MechanicDTO dto;
            dto.mechanicId = rec.userId;
            dto.userId = rec.userId;
            dto.displayName = rec.displayName;
            dto.shopName = rec.shopName;
            dto.hourlyRate = rec.hourlyRate;
            dto.specialties = rec.specialties;

            // Aggregate rating metadata per mechanic for search result cards.
            auto reviews = db.listReviewsForMechanic(rec.userId);
            if (!reviews.empty())
            {
                double totalRating = 0.0;
                for (const auto &review : reviews)
                {
                    totalRating += review.rating;
                }
                dto.averageRating = totalRating / static_cast<double>(reviews.size());
            }
            dto.reviewCount = static_cast<int>(reviews.size());

            results.push_back(std::move(dto));
        }

        return results;
    }
    catch (const SQLite::Exception &e)
    {
        // Defensive catch for DB-layer exceptions surfaced during query/mapping.
        throw std::runtime_error(std::string("searchMechanics failed: ") + e.what());
    }
}

std::vector<AppointmentDTO> MechanicService::listIncomingRequests(MechanicId mechanicId)
{
    // Start from all mechanic appointments, then keep only request-review states.
    auto appointments = db.listAppointmentsForMechanic(mechanicId);

    // Incoming queue includes brand-new requests and pending reschedule proposals.
    std::vector<AppointmentDTO> requests;
    for (const auto &appt : appointments)
    {
        if (appt.status == AppointmentStatus::REQUESTED ||
            appt.status == AppointmentStatus::RESCHEDULE_PROPOSED)
        {
            AppointmentDTO view;
            view.appointmentId = appt.appointmentId;
            view.customerId = appt.customerId;
            view.mechanicId = appt.mechanicId;
            view.status = appt.status;
            view.createdAt = appt.createdAt;
            view.scheduledAt = appt.scheduledAt;
            view.note = appt.note;

            // Enrich cards with customer identity fields for triage UI.
            auto customer = db.getUserRecordById(appt.customerId);
            if (customer.has_value())
            {
                view.customerName = customer->name;
                view.customerEmail = customer->email;
            }

            // Build short vehicle descriptor for appointment list display.
            auto vehicle = db.getVehicleById(appt.vehicleId);
            if (vehicle.has_value())
            {
                view.vehicleId = vehicle->id;
                view.vehicleDescription = std::to_string(vehicle->year) + " " + vehicle->make + " " + vehicle->model;
            }

            // Symptom form lookup is best effort; missing/legacy rows should not
            // block incoming-request rendering.
            if (appt.symptomFormId > 0)
            {
                try
                {
                    auto form = db.getSymptomFormById(appt.symptomFormId);
                    if (form.has_value())
                    {
                        view.symptoms = form->description;
                        view.severity = form->severity;
                    }
                }
                catch (...)
                {
                }
            }

            requests.push_back(view);
        }
    }

    return requests;
}

bool MechanicService::AcceptAppointment(AppointmentId appointmentId)
{

    // Only REQUESTED appointments can be accepted by this flow.
    auto appt = db.getAppointmentById(appointmentId);

    if (!appt.has_value())
    {
        throw std::runtime_error("Appointment not found");
    }

    if (appt->status != AppointmentStatus::REQUESTED)
    {
        throw std::runtime_error("Appointment was not requested");
    }

    // Keep acceptance transactional so future side effects can be added without
    // risking partial writes.
    db.beginTransaction();
    try
    {
        bool success = db.updateAppointmentStatus(appointmentId, AppointmentStatus::SCHEDULED);
        if (!success)
        {
            db.rollback();
            return false;
        }

        // reserved for follow-up side effects on accept

        db.commit();
    }
    catch (...)
    {
        db.rollback();
        throw;
    }
    return true;
}

bool MechanicService::declineAppointment(AppointmentId appointmentId, std::string reason)
{
    // Decline is valid only from REQUESTED to prevent cancelling already
    // scheduled/in-progress appointments through this narrow path.
    auto appt = db.getAppointmentById(appointmentId);

    if (!appt.has_value())
    {
        throw std::runtime_error("Appointment was not found");
    }

    if (appt->status != AppointmentStatus::REQUESTED)
    {
        throw std::runtime_error("Appointment was not requested");
    }

    return db.cancelAppointment(appointmentId, reason);
}

bool MechanicService::RescheduleAppointment(AppointmentId appointmentId, TimeSlot proposedSlot, std::string note)
{
    // Reschedule proposals are allowed from REQUESTED or SCHEDULED states.
    auto appt = db.getAppointmentById(appointmentId);
    if (!appt.has_value())
    {
        throw std::runtime_error("Appointment was not found");
    }

    if (appt->status != AppointmentStatus::REQUESTED && appt->status != AppointmentStatus::SCHEDULED)
    {
        throw std::runtime_error("Appointment cannot be rescheduled in its current state");
    }

    // DB helper stores proposed start time + note and transitions status to
    // RESCHEDULE_PROPOSED in one update.
    db.rescheduleAppointment(appointmentId, proposedSlot.start, note);

    return true;
}

std::vector<AppointmentDTO> MechanicService::listAppointments(MechanicId mechanicId, DateRange dateRange)
{
    // dateRange is accepted for API compatibility; filtering is not yet applied
    // in this service method.
    (void)dateRange;
    auto appts = db.listAppointmentsForMechanic(mechanicId);

    std::vector<AppointmentDTO> sums;
    for (const auto &appt : appts)
    {
        // Build lightweight appointment summaries for list views.
        AppointmentDTO summary;
        summary.appointmentId = appt.appointmentId;
        summary.mechanicId = appt.mechanicId;
        summary.status = appt.status;
        summary.scheduledAt = appt.scheduledAt;

        auto customer = db.getUserRecordById(appt.customerId);
        if (customer.has_value())
        {
            summary.customerName = customer->name;
        }

        auto vehicle = db.getVehicleById(appt.vehicleId);
        if (vehicle.has_value())
        {
            summary.vehicleDescription = std::to_string(vehicle->year) + " " + vehicle->make + " " + vehicle->model;
        }

        sums.push_back(summary);
    }
    return sums;
}

AppointmentDTO MechanicService::getAppointmentDetails(AppointmentId appointmentId)
{
    // Fetch base appointment first, then enrich with linked customer/vehicle/form.
    auto appt = db.getAppointmentById(appointmentId);
    if (!appt.has_value())
    {
        throw std::runtime_error("Appointment was not found");
    }

    AppointmentDTO details;
    details.appointmentId = appt->appointmentId;
    details.mechanicId = appt->mechanicId;
    details.status = appt->status;
    details.scheduledAt = appt->scheduledAt;
    details.note = appt->note;
    details.createdAt = appt->createdAt;

    auto customer = db.getUserRecordById(appt->customerId);
    if (customer.has_value())
    {
        details.customerName = customer->name;
        details.customerId = customer->id;
        details.customerPhone = customer->phone;
        details.customerEmail = customer->email;
    }

    auto vehicle = db.getVehicleById(appt->vehicleId);
    if (vehicle.has_value())
    {
        details.vehicleId = vehicle->id;
        details.vehicleDescription = std::to_string(vehicle->year) + " " + vehicle->make + " " + vehicle->model;
    }

    if (appt->symptomFormId > 0)
    {
        // Symptom details are optional enrichment and should not fail the full
        // appointment detail response.
        try
        {
            auto form = db.getSymptomFormById(appt->symptomFormId);
            if (form.has_value())
            {
                details.symptoms = form->description;
                details.severity = form->severity;
            }
        }
        catch (...)
        {
        }
    }

    return details;
}

JobId MechanicService::startJobFromAppointment(MechanicId mechanicId, AppointmentId appointmentId)
{
    // Ownership guard prevents mechanics from opening jobs for appointments that
    // are not assigned to them.
    validateMechanicOwnAppointment(mechanicId, appointmentId);

    auto appt = db.getAppointmentById(appointmentId);
    if (!appt.has_value())
    {
        throw std::runtime_error("Appointment not found");
    }

    if (appt->status != AppointmentStatus::CONFIRMED && appt->status != AppointmentStatus::SCHEDULED)
    {
        throw std::runtime_error("Can only start job from confirmed or scheduled appointment");
    }

    // Job creation and appointment transition must remain atomic.
    db.beginTransaction();

    try
    {
        // Create initial job row seeded from appointment identifiers.
        JobId jobid = db.createJobFromAppointment(appointmentId);

        // Keep appointment lifecycle aligned with active work state.
        db.updateAppointmentStatus(appointmentId, AppointmentStatus::IN_PROGRESS);

        // Add explicit work-order note so the timeline records service start.
        db.addJobNote(jobid, "update", "Work order opened; awaiting vehicle drop-off");

        db.commit();
        return jobid;
    }
    catch (...)
    {
        db.rollback();
        throw;
    }
}

std::vector<JobDTO> MechanicService::listOpenJobs(MechanicId mechanicId)
{
    // Open jobs exclude DONE stage in the DB query.
    auto jobs = db.listOpenJobsForMechanic(mechanicId);

    std::vector<JobDTO> cards;
    for (const auto &job : jobs)
    {
        JobDTO card;
        card.jobId = job.id;
        card.customerId = job.customerId;
        card.mechanicId = job.mechanicId;
        card.appointmentId = job.appointmentId;

        // Enrich list cards with customer label.
        auto customer = db.getUserRecordById(job.customerId);
        if (customer.has_value())
        {
            card.customerName = customer->name;
        }

        // Enrich list cards with compact vehicle label.
        auto vehicle = db.getVehicleById(job.vehicleId);
        if (vehicle.has_value())
        {
            card.vehicleDescription = std::to_string(vehicle->year) + " " + vehicle->make + " " + vehicle->model;
        }

        card.currentStage = job.stage;
        card.percentComplete = job.percentComplete;
        card.startedAt = job.startedAt;
        // Blocking state is not derived yet; keep default false for now.
        card.isBlocked = false;

        cards.push_back(card);
    }

    return cards;
}

std::vector<JobDTO> MechanicService::listCompletedJobs(MechanicId mechanicId)
{
    // Completed jobs come from stage == DONE query, then are enriched locally.
    auto jobs = db.listCompletedJobsForMechanic(mechanicId);
    auto reviews = db.listReviewsForMechanic(mechanicId);

    // Pre-index ratings by job for O(1) lookup during DTO mapping.
    std::unordered_map<JobId, double> ratingByJobId;
    ratingByJobId.reserve(reviews.size());
    for (const auto &review : reviews)
    {
        ratingByJobId[review.jobId] = review.rating;
    }

    std::vector<JobDTO> cards;
    for (const auto &job : jobs)
    {
        JobDTO card;
        card.jobId = job.id;
        card.customerId = job.customerId;
        card.mechanicId = job.mechanicId;
        card.appointmentId = job.appointmentId;

        auto customer = db.getUserRecordById(job.customerId);
        if (customer.has_value())
        {
            card.customerName = customer->name;
        }

        auto vehicle = db.getVehicleById(job.vehicleId);
        if (vehicle.has_value())
        {
            card.vehicleDescription = std::to_string(vehicle->year) + " " + vehicle->make + " " + vehicle->model;
        }

        card.currentStage = job.stage;
        card.percentComplete = job.percentComplete;
        card.startedAt = job.startedAt;
        card.completedAt = job.completedAt;
        const auto ratingIt = ratingByJobId.find(job.id);
        if (ratingIt != ratingByJobId.end())
        {
            card.customerRating = ratingIt->second;
            card.hasCustomerRating = true;
        }
        card.isBlocked = false;

        cards.push_back(card);
    }

    return cards;
}

double MechanicService::getMonthlyEarnings(MechanicId mechanicId)
{
    // Validate mechanic profile existence before aggregate lookup.
    auto mechanic = db.getMechanicByUserId(mechanicId);
    if (!mechanic.has_value())
    {
        throw std::runtime_error("Mechanic profile was not found");
    }

    return db.getMonthlyEarningsForMechanic(mechanicId);
}

JobDTO MechanicService::getJob(JobId jobId)
{
    // Build a full detail view by combining job core data, notes, labour,
    // customer/vehicle labels, and optional review rating.
    auto job = db.getJobById(jobId);
    if (!job.has_value())
    {
        throw std::runtime_error("Job not found");
    }

    JobDTO details;
    details.jobId = job->id;
    details.appointmentId = job->appointmentId;
    details.mechanicId = job->mechanicId;
    details.customerId = job->customerId;
    details.currentStage = job->stage;
    details.percentComplete = job->percentComplete;
    details.startedAt = job->startedAt;
    details.completedAt = job->completedAt;

    // Job notes are returned in persisted chronological order.
    auto noteRecords = db.listJobNotes(job->id);
    for (const auto &nr : noteRecords)
    {
        JobNoteDTO noteDto;
        noteDto.noteId = nr.id;
        noteDto.type = nr.type;
        noteDto.text = nr.text;
        noteDto.createdAt = nr.createdAt;
        details.notes.push_back(noteDto);
    }

    // Enrich with customer identity fields used in mechanic UI.
    auto customer = db.getUserRecordById(job->customerId);
    if (customer.has_value())
    {
        details.customerName = customer->name;
        details.customerEmail = customer->email;
    }

    // Add compact vehicle description for context.
    auto vehicle = db.getVehicleById(job->vehicleId);
    if (vehicle.has_value())
    {
        details.vehicleDescription = std::to_string(vehicle->year) + " " + vehicle->make + " " + vehicle->model;
    }

    // Map labour entries and accumulate total hours/cost for invoice preview.
    auto labourRecords = db.listLabourItems(job->id);
    for (const auto &lr : labourRecords)
    {
        LabourItemDTO li;
        li.itemId = lr.id;
        li.description = lr.description;
        li.hours = lr.hours;
        li.ratePerHour = lr.ratePerHour;
        li.subtotal = lr.subtotal;
        li.createdAt = lr.createdAt;
        details.labourItems.push_back(li);
        details.totalHours += lr.hours;
        details.totalLabourCost += lr.subtotal;
    }

    auto reviews = db.listReviewsForMechanic(job->mechanicId);
    for (const auto &review : reviews)
    {
        if (review.jobId == job->id)
        {
            details.customerRating = review.rating;
            details.hasCustomerRating = true;
            break;
        }
    }

    return details;
}

bool MechanicService::updateJobStage(MechanicId mechanicId, JobId jobId, JobStage stage, int percentCompleted, std::string note)
{
    // Only the owning mechanic may advance stage/progress.
    validateMechanicOwnsJob(mechanicId, jobId);

    bool success = db.updateJobStage(jobId, stage, percentCompleted);
    if (success)
    {
        if (!note.empty())
        {
            // Optional note keeps human-readable context in the job timeline.
            db.addJobNote(jobId, "update", note);
        }
    }

    return success;
}

bool MechanicService::markJobBlocked(MechanicId mechanicId, JobId jobId, const std::string &reason)
{
    validateMechanicOwnsJob(mechanicId, jobId);

    // Current data model encodes blocked via stage/progress sentinel plus note.
    bool success = db.updateJobStage(jobId, JobStage::REPAIR, -1);
    if (success)
    {
        db.addJobNote(jobId, "blocked", reason);
    }
    return success;
}

bool MechanicService::markJobComplete(MechanicId mechanicId, JobId jobId, const std::string &completionSummary)
{
    validateMechanicOwnsJob(mechanicId, jobId);

    // Completion updates job terminal fields in DB and then appends timeline
    // context + appointment lifecycle synchronization.
    bool success = db.markJobComplete(jobId);
    if (success)
    {
        db.addJobNote(jobId, "completion", completionSummary);

        // Keep appointment lifecycle aligned when linked appointment exists.
        auto job = db.getJobById(jobId);
        if (job.has_value())
        {
            db.updateAppointmentStatus(job->appointmentId, AppointmentStatus::COMPLETED);
        }
    }

    return success;
}

JobNoteId MechanicService::addJobNote(MechanicId mechanicId, JobId jobId, const std::string &text)
{
    validateMechanicOwnsJob(mechanicId, jobId);
    return db.addJobNote(jobId, "update", text);
}

std::vector<JobNoteDTO> MechanicService::listJobNotes(JobId jobId)
{
    // Straight record-to-DTO projection for timeline rendering.
    auto noteRecords = db.listJobNotes(jobId);
    std::vector<JobNoteDTO> notes;
    for (const auto &nr : noteRecords)
    {
        JobNoteDTO noteDto;
        noteDto.noteId = nr.id;
        noteDto.type = nr.type;
        noteDto.text = nr.text;
        noteDto.createdAt = nr.createdAt;
        notes.push_back(noteDto);
    }
    return notes;
}

// job labour items

LabourItemId MechanicService::addLabourItem(MechanicId mechanicId, JobId jobId,
                                            const std::string &description, double hours, double ratePerHour)
{
    // Labour writes are mechanic-owned operations tied to the job lifecycle.
    validateMechanicOwnsJob(mechanicId, jobId);

    auto itemId = db.addLabourItem(jobId, description, hours, ratePerHour);

    // Mirror labour additions into job notes so timeline/history stays complete.
    double subtotal = hours * ratePerHour;
    std::string noteText = "Labour added: " + description +
                           " (" + std::to_string(hours) + "h @ $" +
                           std::to_string(ratePerHour) + "/h = $" +
                           std::to_string(subtotal) + ")";
    db.addJobNote(jobId, "update", noteText);

    return itemId;
}

std::vector<LabourItemDTO> MechanicService::listLabourItems(JobId jobId)
{
    // Map persisted labour rows directly to DTOs.
    auto records = db.listLabourItems(jobId);
    std::vector<LabourItemDTO> items;
    for (const auto &rec : records)
    {
        LabourItemDTO li;
        li.itemId = rec.id;
        li.description = rec.description;
        li.hours = rec.hours;
        li.ratePerHour = rec.ratePerHour;
        li.subtotal = rec.subtotal;
        li.createdAt = rec.createdAt;
        items.push_back(li);
    }
    return items;
}

bool MechanicService::deleteLabourItem(MechanicId mechanicId, JobId jobId, LabourItemId itemId)
{
    // Ownership check is performed against job; deletion itself is by item id.
    validateMechanicOwnsJob(mechanicId, jobId);
    return db.deleteLabourItem(itemId);
}

// reviews

std::vector<ReviewDTO> MechanicService::listMyReviews(MechanicId mechanicId)
{
    // Review list is enriched with customer names for mechanic-facing UI.
    auto reviews = db.listReviewsForMechanic(mechanicId);

    std::vector<ReviewDTO> summaries;
    for (const auto &review : reviews)
    {
        ReviewDTO summary;
        summary.reviewId = review.id;
        summary.mechanicId = review.mechanicId;
        summary.customerId = review.customerId;
        summary.jobId = review.jobId;
        summary.rating = review.rating;
        summary.createdAt = review.createdAt;

        // Customer lookup is best effort; missing rows keep name empty.
        auto customer = db.getUserRecordById(review.customerId);
        if (customer.has_value())
        {
            summary.customerName = customer->name;
        }

        summaries.push_back(summary);
    }

    return summaries;
}

// private helpers

void MechanicService::validateMechanicOwnAppointment(MechanicId mechanicId, AppointmentId appointmentId)
{
    // Centralized guard used by appointment-to-job and appointment action flows.
    auto appt = db.getAppointmentById(appointmentId);
    if (!appt.has_value())
    {
        throw std::runtime_error("Appointment not found");
    }

    if (appt->mechanicId != mechanicId)
    {
        throw std::runtime_error("Mechanic does not own this appointment");
    }
}

void MechanicService::validateMechanicOwnsJob(MechanicId mechanicId, JobId jobId)
{
    // Centralized guard to prevent cross-mechanic job mutations.
    auto job = db.getJobById(jobId);
    if (!job.has_value())
    {
        throw std::runtime_error("Job not found");
    }

    if (job->mechanicId != mechanicId)
    {
        throw std::runtime_error("Mechanic does not own this job");
    }
}

std::vector<JobStage> MechanicService::buildDefaultStages()
{
    // Canonical mechanic progression order; currently unused in this file.
    return {
        JobStage::DIAGNOSTICS,
        JobStage::PARTS,
        JobStage::REPAIR,
        JobStage::QA,
        JobStage::DONE};
}
