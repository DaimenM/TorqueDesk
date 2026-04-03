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
    // load user and verify this account is mechanic typed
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

    // block duplicate profile creation
    auto existing = db.getMechanicByUserId(userId);
    if (existing.has_value())
    {
        throw std::runtime_error("Mechanic profile has already been created");
    }

    // map create dto into update shape used by db layer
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

    // mechanic id is the linked user id in this model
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

    // compute average rating from review rows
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
    // pass filters directly to db then map records to dto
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
        throw std::runtime_error(std::string("searchMechanics failed: ") + e.what());
    }
}

std::vector<AppointmentDTO> MechanicService::listIncomingRequests(MechanicId mechanicId)
{
    // load all mechanic appointments then keep request-like states
    auto appointments = db.listAppointmentsForMechanic(mechanicId);

    // include new requests and pending counter proposals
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

            // enrich with customer contact fields
            auto customer = db.getUserRecordById(appt.customerId);
            if (customer.has_value())
            {
                view.customerName = customer->name;
                view.customerEmail = customer->email;
            }

            // enrich with vehicle summary text
            auto vehicle = db.getVehicleById(appt.vehicleId);
            if (vehicle.has_value())
            {
                view.vehicleId = vehicle->id;
                view.vehicleDescription = std::to_string(vehicle->year) + " " + vehicle->make + " " + vehicle->model;
            }

            // symptom form fetch is best effort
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

    // appointment must exist and still be requested
    auto appt = db.getAppointmentById(appointmentId);

    if (!appt.has_value())
    {
        throw std::runtime_error("Appointment not found");
    }

    if (appt->status != AppointmentStatus::REQUESTED)
    {
        throw std::runtime_error("Appointment was not requested");
    }

    // keep status change atomic in case more steps are added later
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
    // decline is only valid from requested state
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
    // only requested or scheduled appointments can be moved
    auto appt = db.getAppointmentById(appointmentId);
    if (!appt.has_value())
    {
        throw std::runtime_error("Appointment was not found");
    }

    if (appt->status != AppointmentStatus::REQUESTED && appt->status != AppointmentStatus::SCHEDULED)
    {
        throw std::runtime_error("Appointment cannot be rescheduled in its current state");
    }

    // stores proposed slot start and note while status moves to proposed
    db.rescheduleAppointment(appointmentId, proposedSlot.start, note);

    return true;
}

std::vector<AppointmentDTO> MechanicService::listAppointments(MechanicId mechanicId, DateRange dateRange)
{

    // dateRange is currently unused until filtering is implemented
    auto appts = db.listAppointmentsForMechanic(mechanicId);

    std::vector<AppointmentDTO> sums;
    for (const auto &appt : appts)
    {
        // todo apply date range filtering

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
    // load base appointment row then enrich related data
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
        // symptom form may be missing for older appointments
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
    // enforce ownership before opening a job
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

    // job row and appointment status must move together
    db.beginTransaction();

    try
    {
        // create job row from appointment data
        JobId jobid = db.createJobFromAppointment(appointmentId);

        // transition appointment to in progress once job starts
        db.updateAppointmentStatus(appointmentId, AppointmentStatus::IN_PROGRESS);

        // keep initial received stage until mechanic advances it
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
    // open jobs exclude completed stage in db query
    auto jobs = db.listOpenJobsForMechanic(mechanicId);

    std::vector<JobDTO> cards;
    for (const auto &job : jobs)
    {
        JobDTO card;
        card.jobId = job.id;
        card.customerId = job.customerId;
        card.mechanicId = job.mechanicId;
        card.appointmentId = job.appointmentId;

        // enrich with customer label
        auto customer = db.getUserRecordById(job.customerId);
        if (customer.has_value())
        {
            card.customerName = customer->name;
        }

        // enrich with vehicle label
        auto vehicle = db.getVehicleById(job.vehicleId);
        if (vehicle.has_value())
        {
            card.vehicleDescription = std::to_string(vehicle->year) + " " + vehicle->make + " " + vehicle->model;
        }

        card.currentStage = job.stage;
        card.percentComplete = job.percentComplete;
        card.startedAt = job.startedAt;
        card.isBlocked = false; // TODO: determine from stage

        cards.push_back(card);
    }

    return cards;
}

std::vector<JobDTO> MechanicService::listCompletedJobs(MechanicId mechanicId)
{
    // completed jobs are fetched directly from db
    auto jobs = db.listCompletedJobsForMechanic(mechanicId);
    auto reviews = db.listReviewsForMechanic(mechanicId);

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
    auto mechanic = db.getMechanicByUserId(mechanicId);
    if (!mechanic.has_value())
    {
        throw std::runtime_error("Mechanic profile was not found");
    }

    return db.getMonthlyEarningsForMechanic(mechanicId);
}

JobDTO MechanicService::getJob(JobId jobId)
{
    // build full job view with notes and labour totals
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

    // load job notes in stored order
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

    // enrich with customer summary
    auto customer = db.getUserRecordById(job->customerId);
    if (customer.has_value())
    {
        details.customerName = customer->name;
        details.customerEmail = customer->email;
    }

    // enrich with vehicle summary
    auto vehicle = db.getVehicleById(job->vehicleId);
    if (vehicle.has_value())
    {
        details.vehicleDescription = std::to_string(vehicle->year) + " " + vehicle->make + " " + vehicle->model;
    }

    // load labour items and accumulate totals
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
    // only owner mechanic can move job stages
    validateMechanicOwnsJob(mechanicId, jobId);

    bool success = db.updateJobStage(jobId, stage, percentCompleted);
    if (success)
    {
        if (!note.empty())
        {
            // optional note is appended to job history
            db.addJobNote(jobId, "update", note);
        }
    }

    return success;
}

bool MechanicService::markJobBlocked(MechanicId mechanicId, JobId jobId, const std::string &reason)
{
    validateMechanicOwnsJob(mechanicId, jobId);

    // blocked state is encoded as repair stage with -1 percent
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

    bool success = db.markJobComplete(jobId);
    if (success)
    {
        db.addJobNote(jobId, "completion", completionSummary);

        // keep appointment lifecycle in sync with job completion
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
    validateMechanicOwnsJob(mechanicId, jobId);

    auto itemId = db.addLabourItem(jobId, description, hours, ratePerHour);

    // append labour entry to notes so timeline stays complete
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
    validateMechanicOwnsJob(mechanicId, jobId);
    return db.deleteLabourItem(itemId);
}

// reviews

std::vector<ReviewDTO> MechanicService::listMyReviews(MechanicId mechanicId)
{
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

        // add customer name for review display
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
    // default stage order used by mechanic workflow
    return {
        JobStage::DIAGNOSTICS,
        JobStage::PARTS,
        JobStage::REPAIR,
        JobStage::QA,
        JobStage::DONE};
}
