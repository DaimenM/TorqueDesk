/**
 * @file CustomerService.h
 * @brief Business logic layer for customer operations — profiles, vehicles,
 *        symptom forms, mechanic discovery, appointments, jobs, and reviews.
 * @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
 */
#ifndef CUSTOMERSERVICE_H
#define CUSTOMERSERVICE_H

#include <string>
#include <optional>
#include <vector>

#include "DatabaseManager.h"
#include "RatingEngine.h"
#include "Records.h"
#include "torquedesk/DTO.h"

/// @brief Abstract validator interface for customer-facing input validation.
/// @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
class CustomerValidator
{
public:
    virtual ~CustomerValidator() = default;
    /// @brief Validate a customer profile creation payload.
    /// @param profile Customer profile payload.
    /// @return True when payload is valid.
    virtual bool validateCustomerProfile(const CustomerCreate &profile) = 0;
    /// @brief Validate a vehicle creation payload.
    /// @param vehicle Vehicle payload.
    /// @return True when payload is valid.
    virtual bool validateVehicle(const VehicleCreate &vehicle) = 0;
    /// @brief Validate a symptom form creation payload.
    /// @param form Symptom form payload.
    /// @return True when payload is valid.
    virtual bool validateSymptomForm(const SymptomFormCreate &form) = 0;
    /// @brief Validate a review creation payload.
    /// @param review Review payload.
    /// @return True when payload is valid.
    virtual bool validateReview(const ReviewCreate &review) = 0;
    /// @brief Validate an appointment creation payload.
    /// @param appointment Appointment payload.
    /// @return True when payload is valid.
    virtual bool validateAppointment(const AppointmentCreate &appointment) = 0;
};

/// @brief Service handling all customer-facing business logic.
///
/// Delegates DB access to DatabaseManager, scoring to RatingEngine,
/// and input validation to a CustomerValidator implementation.
/// @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
class CustomerService
{
private:
    DatabaseManager *db;                      ///< shared DB instance
    RatingEngine &ratingEngine;               ///< mechanic scoring engine
    CustomerValidator &validator;             ///< input validator

    /// @brief Check whether a user record exists.
    /// @param userId User id to check.
    /// @return True when the user exists.
    bool userExists(UserId userId);
    /// @brief Check whether a vehicle record exists.
    /// @param vehicleId Vehicle id to check.
    /// @return True when the vehicle exists.
    bool vehicleExists(VehicleId vehicleId);
    /// @brief Verify customer owns the given vehicle, throw if not.
    bool validateVehicleOwnership(UserId customerId, VehicleId vehicleId);
    /// @brief Verify customer owns the given symptom form, throw if not.
    bool validateFormOwnership(UserId customerId, SymptomFormId formId);
    /// @brief Check if customer is eligible to review a completed job.
    bool canReviewJob(UserId customerId, JobId jobId);
    /// @brief Load mechanics matching a symptom form and optional filters.
    std::vector<MechanicRecord> loadCandidateMechanics(const SymptomFormDTO &form, const MechanicSearchFilter &filters);
    /// @brief Score and sort candidate mechanics by match quality.
    std::vector<MechanicMatch> scoreAndRank(const std::vector<MechanicRecord> &candidates, const SymptomFormDTO &form);
    /// @brief Check whether a symptom form exists.
    /// @param formId Symptom form id to check.
    /// @return True when the form exists.
    bool formExists(SymptomFormId formId);
    /// @brief Hash a plaintext password for storage.
    /// @param plaintext Raw password string.
    /// @return Password hash string.
    std::string hashPassword(const std::string &plaintext);

public:
    /// @brief Construct the customer service with required dependencies.
    /// @param db Pointer to shared DatabaseManager.
    /// @param ratingEngine Shared rating engine.
    /// @param validator Shared input validator.
    /// @throws std::invalid_argument If db is null.
    CustomerService(DatabaseManager *db, RatingEngine &ratingEngine,
                    CustomerValidator &validator);

    // ---- Customer Profile ----

    /// @brief Create a new customer account.
    /// @param profile Customer profile payload.
    /// @return Authenticated user DTO for the created account.
    /// @throws std::invalid_argument If the payload is invalid.
    AuthenticatedUserDTO createCustomerProfile(const CustomerCreate &profile);
    /// @brief Fetch a customer's profile by ID.
    /// @param customerId Customer user id.
    /// @return Customer profile DTO.
    /// @throws std::invalid_argument If id is invalid.
    /// @throws std::runtime_error If customer is not found.
    CustomerDTO getCustomerProfile(UserId customerId);
    /// @brief Update editable profile fields.
    /// @param userId Customer user id.
    /// @param update Editable profile fields.
    /// @return True if the update succeeds.
    /// @throws std::invalid_argument If customer is invalid.
    bool updateCustomerProfile(UserId userId, CustomerProfileUpdate &update);
    /// @brief Permanently delete a customer account.
    /// @param customerId Customer user id.
    /// @return True if deletion succeeds.
    /// @throws std::invalid_argument If customer is invalid.
    bool deleteCustomerProfile(UserId customerId);
    /// @brief Overwrite the stored password hash.
    /// @param customerId Customer user id.
    /// @param newHash New password hash.
    /// @return True if update succeeds.
    /// @throws std::invalid_argument If customer is invalid.
    bool updateCustomerPasswordHash(UserId customerId, const std::string &newHash);

    // ---- Vehicles ----

    /// @brief Register a new vehicle for a customer.
    /// @param customerId Customer user id.
    /// @param vehicle Vehicle payload.
    /// @return Created vehicle id.
    /// @throws std::invalid_argument If inputs are invalid.
    /// @throws std::runtime_error If user lookup fails.
    VehicleId addVehicle(UserId customerId, const VehicleCreate &vehicle);
    /// @brief Get a single vehicle by ID.
    /// @param vehicleId Vehicle id.
    /// @return Vehicle DTO.
    /// @throws std::invalid_argument If id is invalid.
    /// @throws std::runtime_error If vehicle is not found.
    VehicleDTO getVehicle(VehicleId vehicleId);
    /// @brief List all vehicles for a customer.
    /// @param customerId Customer user id.
    /// @return Vehicle DTO list.
    /// @throws std::invalid_argument If id is invalid.
    /// @throws std::runtime_error If user is missing or not a customer.
    std::vector<VehicleDTO> listVehicles(UserId customerId);
    /// @brief Update vehicle fields.
    /// @param vehicleId Vehicle id.
    /// @param updates Vehicle update payload.
    /// @return True if update succeeds.
    /// @throws std::runtime_error If vehicle is missing or ownership fails.
    bool updateVehicle(VehicleId vehicleId, const VehicleUpdate &updates);
    /// @brief Delete a vehicle record.
    /// @param vehicleId Vehicle id.
    /// @return True when deleted, false when missing.
    bool removeVehicle(VehicleId vehicleId);
    /// @brief Validate customer ownership of a vehicle.
    /// @param customerId Customer user id.
    /// @param vehicleId Vehicle id.
    /// @return True when the customer owns the vehicle.
    bool validateVehicle(UserId customerId, VehicleId vehicleId);

    // ---- Symptom Forms ----

    /// @brief Submit a new symptom form for a vehicle.
    /// @param form Symptom form payload.
    /// @return Created symptom form id.
    /// @throws std::invalid_argument If inputs are invalid.
    SymptomFormId createSymptomForm(const SymptomFormCreate &form);
    /// @brief Fetch a single symptom form.
    /// @param formId Symptom form id.
    /// @return Symptom form DTO.
    /// @throws std::invalid_argument If id is invalid.
    SymptomFormDTO getSymptomForm(SymptomFormId formId);
    /// @brief List all symptom forms for a customer.
    /// @param customerId Customer user id.
    /// @return Symptom form DTO list.
    /// @throws std::invalid_argument If customer is invalid.
    std::vector<SymptomFormDTO> listSymptomForms(UserId customerId);
    /// @brief Update symptom form description/severity.
    /// @param formId Symptom form id.
    /// @param updates Symptom form update payload.
    /// @return True if update succeeds.
    /// @throws std::invalid_argument If form is invalid.
    bool updateSymptomForm(SymptomFormId formId, const SymptomFormUpdate &updates);
    /// @brief Delete a symptom form.
    /// @param formId Symptom form id.
    /// @return True if deletion succeeds.
    /// @throws std::invalid_argument If form is invalid.
    bool deleteSymptomForm(SymptomFormId formId);

    // ---- Mechanic Discovery ----

    /// @brief Find and rank mechanics suitable for a symptom form.
    /// @param customerId Customer user id.
    /// @param formId Symptom form id.
    /// @return Ranked mechanic matches.
    /// @throws std::invalid_argument If form id is invalid.
    /// @throws std::runtime_error If user lookup fails.
    std::vector<MechanicMatch> findMatchingMechanics(UserId customerId, SymptomFormId formId);
    /// @brief Get a mechanic's public profile.
    /// @param mechanicId Mechanic user id.
    /// @return Mechanic profile DTO.
    /// @throws std::invalid_argument If id is invalid.
    /// @throws std::runtime_error If mechanic is missing.
    MechanicDTO viewMechanicProfile(MechanicId mechanicId);

    // ---- Favorite Mechanics ----

    /// @brief Mark a mechanic as a favorite for a customer.
    /// @param customerId Customer user id.
    /// @param mechanicId Mechanic user id.
    /// @return True if operation succeeds.
    /// @throws std::invalid_argument If ids are invalid or records are missing.
    bool addFavoriteMechanic(UserId customerId, MechanicId mechanicId);
    /// @brief Remove a mechanic from a customer's favorites.
    /// @param customerId Customer user id.
    /// @param mechanicId Mechanic user id.
    /// @return True if operation succeeds.
    /// @throws std::invalid_argument If ids are invalid or records are missing.
    bool removeFavoriteMechanic(UserId customerId, MechanicId mechanicId);
    /// @brief List all favorited mechanic ids for a customer.
    /// @param customerId Customer user id.
    /// @return Favorited mechanic ids.
    /// @throws std::invalid_argument If id is invalid or customer is missing.
    std::vector<MechanicId> listFavoriteMechanics(UserId customerId);

    // ---- Appointments ----

    /// @brief Create a new appointment request.
    /// @param appointment Appointment payload.
    /// @return Created appointment id.
    /// @throws std::invalid_argument If payload is invalid.
    AppointmentId requestAppointment(AppointmentCreate appointment);
    /// @brief Confirm a pending appointment.
    /// @param appointmentId Appointment id.
    /// @return True if status update succeeds.
    /// @throws std::invalid_argument If id is invalid.
    bool confirmAppointment(AppointmentId appointmentId);
    /// @brief Cancel an appointment with a reason.
    /// @param appointmentId Appointment id.
    /// @param reason Cancellation reason.
    /// @return True if cancel succeeds.
    /// @throws std::invalid_argument If id is invalid.
    bool cancelAppointment(AppointmentId appointmentId, const std::string &reason);
    /// @brief List all appointments for a customer.
    /// @param customerId Customer user id.
    /// @return Appointment DTO list.
    std::vector<AppointmentDTO> listAppointments(UserId customerId);
    /// @brief Get a single appointment with enriched details.
    /// @param appointmentId Appointment id.
    /// @return Appointment DTO.
    /// @throws std::invalid_argument If id is invalid.
    /// @throws std::runtime_error If appointment is missing.
    AppointmentDTO getAppointment(AppointmentId appointmentId);
    /// @brief Apply a status transition with centralized actor + state validation.
    /// @param appointmentId Appointment id.
    /// @param actorUserId Acting user id.
    /// @param actorRole Acting user role.
    /// @param targetStatus Requested target status.
    /// @param scheduledAt Optional proposed schedule time.
    /// @param cancellationReason Optional cancellation reason.
    /// @return True if transition succeeds.
    /// @throws std::invalid_argument On invalid arguments or illegal transition.
    /// @throws std::runtime_error On missing actor/appointment or forbidden access.
    bool applyAppointmentTransition(AppointmentId appointmentId,
                                   UserId actorUserId,
                                   UserRole actorRole,
                                   AppointmentStatus targetStatus,
                                   const std::optional<std::string> &scheduledAt = std::nullopt,
                                   const std::optional<std::string> &cancellationReason = std::nullopt);
    /// @brief Directly set an appointment's status.
    /// @param appointmentId Appointment id.
    /// @param status New status.
    /// @return True if update succeeds.
    /// @throws std::invalid_argument If id is invalid.
    bool updateAppointmentStatus(AppointmentId appointmentId, AppointmentStatus status);

    // ---- Job Tracking ----

    /// @brief List all jobs for a customer.
    /// @param customerId Customer user id.
    /// @return Job DTO list.
    /// @throws std::invalid_argument If id is invalid.
    std::vector<JobDTO> listJobs(UserId customerId);
    /// @brief Get current job status and notes.
    /// @param jobId Job id.
    /// @return Job DTO with notes.
    /// @throws std::invalid_argument If id is invalid.
    /// @throws std::runtime_error If job is missing.
    JobDTO getJobStatus(JobId jobId);

    // ---- Reviews ----

    /// @brief Submit a rating-only review for a completed job.
    /// @param customerId Authenticated customer user id.
    /// @param review Review payload.
    /// @return Created review id.
    /// @throws std::invalid_argument If payload is invalid.
    ReviewId submitReview(UserId customerId, const ReviewCreate &review);
    /// @brief List all reviews written by a customer.
    /// @param customerId Customer user id.
    /// @return Review DTO list.
    /// @throws std::invalid_argument If id is invalid.
    std::vector<ReviewDTO> listMyReviews(UserId customerId);
};

#endif // CUSTOMERSERVICE_H
