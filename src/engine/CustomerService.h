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

/**
 * @brief Interface for validating customer-domain input payloads.
 *
 * @details CustomerService depends on this abstraction so validation policy can
 * be swapped by environment (for example, strict production rules versus
 * permissive test validators).
 *
 * @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
 */
class CustomerValidator
{
public:
    /**
     * @brief Virtual destructor for interface-safe polymorphic cleanup.
     *
     * @details Allows derived validator implementations to release resources
     * correctly when deleted through a base pointer/reference.
     *
     * @return None.
     */
    virtual ~CustomerValidator() = default;

    /**
     * @brief Validates a customer profile creation payload.
     *
     * @details Implementations decide field-level policy such as email
     * formatting, password constraints, and required profile values.
     *
     * @param profile Proposed customer profile payload.
     * @return True when the payload passes validation policy; false otherwise.
     */
    virtual bool validateCustomerProfile(const CustomerCreate &profile) = 0;

    /**
     * @brief Validates a vehicle creation payload.
     *
     * @details Used before vehicle persistence so malformed or incomplete
     * vehicle metadata can be rejected consistently.
     *
     * @param vehicle Proposed vehicle payload.
     * @return True when the payload is acceptable; false otherwise.
     */
    virtual bool validateVehicle(const VehicleCreate &vehicle) = 0;

    /**
     * @brief Validates a symptom form creation payload.
     *
     * @details Implementations can enforce constraints such as severity ranges
     * and minimum symptom-description content.
     *
     * @param form Proposed symptom form payload.
     * @return True when the payload is acceptable; false otherwise.
     */
    virtual bool validateSymptomForm(const SymptomFormCreate &form) = 0;

    /**
     * @brief Validates a review submission payload.
     *
     * @details Validation typically enforces rating range/format requirements
     * prior to review creation.
     *
     * @param review Proposed review payload.
     * @return True when the payload is acceptable; false otherwise.
     */
    virtual bool validateReview(const ReviewCreate &review) = 0;

    /**
     * @brief Validates an appointment request payload.
     *
     * @details Complements ownership and existence checks performed by
     * CustomerService before writing appointment records.
     *
     * @param appointment Proposed appointment payload.
     * @return True when the payload is acceptable; false otherwise.
     */
    virtual bool validateAppointment(const AppointmentCreate &appointment) = 0;
};

/**
 * @brief Orchestrates customer-facing domain workflows.
 *
 * @details CustomerService coordinates profile, vehicle, symptom, appointment,
 * job, and review operations by combining DatabaseManager persistence,
 * RatingEngine scoring, and CustomerValidator policy checks. It maps records to
 * DTOs and enforces ownership/eligibility checks for customer actions.
 *
 * @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
 */
class CustomerService
{
private:
    DatabaseManager *db;          /**< Shared database dependency (non-owning). */
    RatingEngine &ratingEngine;   /**< Scoring engine used for mechanic ranking/profile data. */
    CustomerValidator &validator; /**< Validation policy for customer-domain payloads. */

    /**
     * @brief Checks whether a user record exists.
     *
     * @details Performs a lightweight existence lookup used by multiple guard
     * paths before mutating data.
     *
     * @param userId User identifier to verify.
     * @return True when a user row exists; false otherwise.
     */
    bool userExists(UserId userId);

    /**
     * @brief Checks whether a vehicle record exists.
     *
     * @details Used to short-circuit ownership and update flows when the target
     * vehicle identifier is invalid or missing.
     *
     * @param vehicleId Vehicle identifier to verify.
     * @return True when a vehicle row exists; false otherwise.
     */
    bool vehicleExists(VehicleId vehicleId);

    /**
     * @brief Validates that a vehicle belongs to a customer.
     *
     * @details Returns false on missing user/vehicle and also converts database
     * validation errors into a safe false result.
     *
     * @param customerId Customer identifier expected to own the vehicle.
     * @param vehicleId Vehicle identifier to verify.
     * @return True when the customer owns the vehicle; false otherwise.
     */
    bool validateVehicleOwnership(UserId customerId, VehicleId vehicleId);

    /**
     * @brief Validates that a symptom form belongs to a customer.
     *
     * @details Delegates ownership verification directly to the database layer.
     *
     * @param customerId Customer identifier expected to own the form.
     * @param formId Symptom form identifier to verify.
     * @return True when the customer owns the form; false otherwise.
     */
    bool validateFormOwnership(UserId customerId, SymptomFormId formId);

    /**
     * @brief Checks whether a job is review-eligible for a customer.
     *
     * @details Requires a valid job, matching customer ownership, DONE stage,
     * non-empty completion timestamp, and no existing review for the same job.
     *
     * @param customerId Customer requesting review submission.
     * @param jobId Target job identifier.
     * @return True when the job can be reviewed; false otherwise.
     */
    bool canReviewJob(UserId customerId, JobId jobId);

    /**
     * @brief Loads candidate mechanics for matching workflows.
     *
     * @details This helper is currently a placeholder and returns an empty set;
     * planned for richer symptom/filter-aware mechanic retrieval.
     *
     * @param form Symptom form context used for candidate selection.
     * @param filters Search filters to constrain candidate retrieval.
     * @return Candidate mechanic records (currently empty).
     */
    std::vector<MechanicRecord> loadCandidateMechanics(const SymptomFormDTO &form, const MechanicSearchFilter &filters);

    /**
     * @brief Scores and orders candidate mechanics.
     *
     * @details Declared helper for separating ranking logic from data loading in
     * matching flows.
     *
     * @param candidates Candidate mechanic records to score.
     * @param form Symptom form context used during ranking.
     * @return Ranked mechanic match DTOs.
     */
    std::vector<MechanicMatch> scoreAndRank(const std::vector<MechanicRecord> &candidates, const SymptomFormDTO &form);

    /**
     * @brief Checks whether a symptom form exists.
     *
     * @details Uses a direct form lookup and converts presence to a boolean.
     *
     * @param formId Symptom form identifier to verify.
     * @return True when a form row exists; false otherwise.
     */
    bool formExists(SymptomFormId formId);

    /**
     * @brief Hashes a plaintext password for persistence.
     *
     * @details Uses libsodium Argon2id interactive parameters and returns the
     * encoded hash string suitable for database storage.
     *
     * @param plaintext Raw password string.
     * @return Encoded password hash string.
     * @throws std::runtime_error If hashing fails.
     */
    std::string hashPassword(const std::string &plaintext);

public:
    /**
     * @brief Constructs CustomerService with required collaborators.
     *
     * @details Stores non-owning references/pointers to the database, rating
     * engine, and validation policy used by all customer-domain operations.
     *
     * @param db Shared DatabaseManager dependency.
     * @param ratingEngine Shared RatingEngine dependency.
     * @param validator Shared validator implementation.
     * @return None.
     * @throws std::invalid_argument If db is null.
     */
    CustomerService(DatabaseManager *db, RatingEngine &ratingEngine,
                    CustomerValidator &validator);

    // ---- Customer Profile ----

    /**
     * @brief Creates a customer user profile.
     *
     * @details Validates the incoming payload, hashes the provided password
     * field, persists the user, and returns authentication-ready identity data.
     *
     * @param profile Customer profile creation payload.
     * @return Authenticated user DTO for the newly created account.
     * @throws std::invalid_argument If validation fails or creation does not return a valid user id.
     * @throws std::runtime_error If password hashing fails.
     */
    AuthenticatedUserDTO createCustomerProfile(const CustomerCreate &profile);

    /**
     * @brief Retrieves a customer profile by user id.
     *
     * @details Loads a user record and maps supported profile fields into the
     * customer-facing DTO contract.
     *
     * @param customerId Customer user identifier.
     * @return Customer profile DTO.
     * @throws std::invalid_argument If customerId is not positive.
     * @throws std::runtime_error If no user exists for the supplied id.
     */
    CustomerDTO getCustomerProfile(UserId customerId);

    /**
     * @brief Applies partial updates to a customer profile.
     *
     * @details Only provided optional fields are forwarded to the database
     * update payload; absent fields are left unchanged.
     *
     * @param userId Customer user identifier.
     * @param update Partial profile update payload.
     * @return True when the database update succeeds.
     * @throws std::invalid_argument If the user does not exist.
     */
    bool updateCustomerProfile(UserId userId, CustomerProfileUpdate &update);

    /**
     * @brief Deletes a customer profile.
     *
     * @details Ensures the user exists first, then delegates account deletion
     * to the database layer.
     *
     * @param customerId Customer user identifier.
     * @return True when deletion succeeds.
     * @throws std::invalid_argument If the user does not exist.
     */
    bool deleteCustomerProfile(UserId customerId);

    /**
     * @brief Replaces the stored password hash for a customer.
     *
     * @details Expects a pre-hashed value from the caller and writes it to the
     * user record after existence validation.
     *
     * @param customerId Customer user identifier.
     * @param newHash Password hash to persist.
     * @return True when the update succeeds.
     * @throws std::invalid_argument If the user does not exist.
     */
    bool updateCustomerPasswordHash(UserId customerId, const std::string &newHash);

    // ---- Vehicles ----

    /**
     * @brief Adds a vehicle under a customer account.
     *
     * @details Verifies customer identity/role, validates the vehicle payload,
     * maps DTO fields to a vehicle record, and persists the new row.
     *
     * @param customerId Owning customer user identifier.
     * @param vehicle Vehicle creation payload.
     * @return Newly created vehicle identifier.
     * @throws std::invalid_argument If identifiers/payload are invalid.
     * @throws std::runtime_error If the customer is missing or not a customer role.
     */
    VehicleId addVehicle(UserId customerId, const VehicleCreate &vehicle);

    /**
     * @brief Retrieves a vehicle by id.
     *
     * @details Loads a vehicle record and maps it to the API-facing vehicle
     * DTO format.
     *
     * @param vehicleId Vehicle identifier.
     * @return Vehicle DTO.
     * @throws std::invalid_argument If vehicleId is not positive.
     * @throws std::runtime_error If the vehicle is not found.
     */
    VehicleDTO getVehicle(VehicleId vehicleId);

    /**
     * @brief Lists all vehicles owned by a customer.
     *
     * @details Validates the customer id and role before mapping each vehicle
     * record into a vehicle DTO.
     *
     * @param customerId Customer user identifier.
     * @return Vehicle DTO list (possibly empty).
     * @throws std::invalid_argument If customerId is not positive.
     * @throws std::runtime_error If the user is missing or not a customer role.
     */
    std::vector<VehicleDTO> listVehicles(UserId customerId);

    /**
     * @brief Updates mutable fields on a vehicle.
     *
     * @details Requires ownership validation via updates.customerId before
     * applying partial vehicle updates in the database.
     *
     * @param vehicleId Vehicle identifier.
     * @param updates Partial vehicle update payload.
     * @return True when update succeeds; false when ownership validation fails.
     * @throws std::runtime_error If vehicle lookup fails after ownership check.
     */
    bool updateVehicle(VehicleId vehicleId, const VehicleUpdate &updates);

    /**
     * @brief Removes a vehicle by id.
     *
     * @details Returns false for non-existent vehicles instead of throwing,
     * allowing idempotent delete behavior at callers.
     *
     * @param vehicleId Vehicle identifier.
     * @return True when deleted; false when the vehicle does not exist.
     */
    bool removeVehicle(VehicleId vehicleId);

    /**
     * @brief Validates customer ownership of a vehicle.
     *
     * @details Public ownership-check API exposed for callers that need a
     * direct boolean guard before invoking additional operations.
     *
     * @param customerId Customer user identifier.
     * @param vehicleId Vehicle identifier.
     * @return True when the customer owns the vehicle; false otherwise.
     */
    bool validateVehicle(UserId customerId, VehicleId vehicleId);

    // ---- Symptom Forms ----

    /**
     * @brief Creates a symptom form for a customer's vehicle.
     *
     * @details Ensures customer and vehicle exist, validates the payload, maps
     * to a symptom-form record, and persists it.
     *
     * @param form Symptom form creation payload.
     * @return Newly created symptom form identifier.
     * @throws std::invalid_argument If existence checks or validation fail.
     */
    SymptomFormId createSymptomForm(const SymptomFormCreate &form);

    /**
     * @brief Retrieves a symptom form by id.
     *
     * @details Validates the form id and maps an existing record to DTO fields.
     *
     * @param formId Symptom form identifier.
     * @return Symptom form DTO.
     * @throws std::invalid_argument If formId is invalid.
     */
    SymptomFormDTO getSymptomForm(SymptomFormId formId);

    /**
     * @brief Lists all symptom forms for a customer.
     *
     * @details Validates customer existence, then maps each form record to DTO.
     *
     * @param customerId Customer user identifier.
     * @return Symptom form DTO list (possibly empty).
     * @throws std::invalid_argument If the customer does not exist.
     */
    std::vector<SymptomFormDTO> listSymptomForms(UserId customerId);

    /**
     * @brief Updates mutable fields on a symptom form.
     *
     * @details Verifies form existence, then applies the partial update payload
     * through the database layer.
     *
     * @param formId Symptom form identifier.
     * @param updates Partial symptom form update payload.
     * @return True when update succeeds.
     * @throws std::invalid_argument If formId is invalid.
     */
    bool updateSymptomForm(SymptomFormId formId, const SymptomFormUpdate &updates);

    /**
     * @brief Deletes a symptom form.
     *
     * @details Requires an existing form id before deleting the record.
     *
     * @param formId Symptom form identifier.
     * @return True when deletion succeeds.
     * @throws std::invalid_argument If formId is invalid.
     */
    bool deleteSymptomForm(SymptomFormId formId);

    // ---- Mechanic Discovery ----

    /**
     * @brief Finds mechanics and ranks them for a symptom form.
     *
     * @details Confirms form existence and customer role, retrieves mechanics
     * with the current default filter, scores each mechanic using RatingEngine,
     * and returns matches sorted by descending score.
     *
     * @param customerId Requesting customer user identifier.
     * @param formId Symptom form identifier used as matching context.
     * @return Ranked mechanic matches.
     * @throws std::invalid_argument If formId is invalid.
     * @throws std::runtime_error If customer lookup/role validation fails.
     */
    std::vector<MechanicMatch> findMatchingMechanics(UserId customerId, SymptomFormId formId);

    /**
     * @brief Retrieves a mechanic profile enriched with score data.
     *
     * @details Loads mechanic profile fields from persistence and populates the
     * averageRating field using RatingEngine.
     *
     * @param mechanicId Mechanic user identifier.
     * @return Mechanic DTO.
     * @throws std::invalid_argument If mechanicId is invalid.
     * @throws std::runtime_error If the mechanic profile is missing.
     */
    MechanicDTO viewMechanicProfile(MechanicId mechanicId);

    // ---- Favorite Mechanics ----

    /**
     * @brief Adds a mechanic to a customer's favorites.
     *
     * @details Validates customer/mechanic ids and ensures the caller is a
     * customer account before writing the favorite relationship.
     *
     * @param customerId Customer user identifier.
     * @param mechanicId Mechanic user identifier.
     * @return True when the favorite relationship is persisted.
     * @throws std::invalid_argument If ids are invalid or referenced records are missing.
     */
    bool addFavoriteMechanic(UserId customerId, MechanicId mechanicId);

    /**
     * @brief Removes a mechanic from a customer's favorites.
     *
     * @details Uses the same identity/role existence checks as favorite-creation
     * before deleting the favorite relationship.
     *
     * @param customerId Customer user identifier.
     * @param mechanicId Mechanic user identifier.
     * @return True when the relationship is removed.
     * @throws std::invalid_argument If ids are invalid or referenced records are missing.
     */
    bool removeFavoriteMechanic(UserId customerId, MechanicId mechanicId);

    /**
     * @brief Lists favorite mechanics for a customer.
     *
     * @details Validates the customer identity and role before returning raw
     * mechanic-id favorites from persistence.
     *
     * @param customerId Customer user identifier.
     * @return Favorite mechanic id list (possibly empty).
     * @throws std::invalid_argument If customerId is invalid, missing, or not a customer.
     */
    std::vector<MechanicId> listFavoriteMechanics(UserId customerId);

    // ---- Appointments ----

    /**
     * @brief Creates an appointment request.
     *
     * @details Validates appointment payload, vehicle ownership, and symptom
     * form existence before mapping into an appointment record and persisting it.
     *
     * @param appointment Appointment creation payload.
     * @return Newly created appointment identifier.
     * @throws std::invalid_argument If validation/ownership/form checks fail.
     */
    AppointmentId requestAppointment(AppointmentCreate appointment);

    /**
     * @brief Confirms an appointment by id.
     *
     * @details Performs id validation then delegates status update to the
     * database layer.
     *
     * @param appointmentId Appointment identifier.
     * @return True when the status update succeeds.
     * @throws std::invalid_argument If appointmentId is invalid.
     */
    bool confirmAppointment(AppointmentId appointmentId);

    /**
     * @brief Cancels an appointment with an optional reason note.
     *
     * @details Validates the appointment id and uses the dedicated cancellation
     * database path so cancellation reason can be persisted.
     *
     * @param appointmentId Appointment identifier.
     * @param reason Cancellation reason text.
     * @return True when cancellation succeeds.
     * @throws std::invalid_argument If appointmentId is invalid.
     */
    bool cancelAppointment(AppointmentId appointmentId, const std::string &reason);

    /**
     * @brief Lists appointments for a customer id.
     *
     * @details Retrieves appointment rows and enriches each DTO with customer,
     * mechanic, vehicle, and symptom display fields when available.
     *
     * @param customerId Customer user identifier.
     * @return Appointment DTO list (possibly empty).
     */
    std::vector<AppointmentDTO> listAppointments(UserId customerId);

    /**
     * @brief Retrieves one appointment with enriched display data.
     *
     * @details Loads the appointment and augments DTO fields with linked user,
     * vehicle, mechanic, and symptom information where available.
     *
     * @param appointmentId Appointment identifier.
     * @return Appointment DTO.
     * @throws std::invalid_argument If appointmentId is invalid.
     * @throws std::runtime_error If no appointment exists for the id.
     */
    AppointmentDTO getAppointment(AppointmentId appointmentId);

    /**
     * @brief Applies role-aware appointment state transitions.
     *
     * @details Enforces actor ownership and allowed status transitions for
     * customer and mechanic roles, including transaction-wrapped updates for
     * coupled scheduledAt/status changes.
     *
     * @param appointmentId Appointment identifier.
     * @param actorUserId Acting user identifier.
     * @param actorRole Acting user role.
     * @param targetStatus Desired target status.
     * @param scheduledAt Optional proposed/accepted schedule timestamp.
     * @param cancellationReason Optional cancellation reason text.
     * @return True when the transition succeeds; false for some failed database update paths.
     * @throws std::invalid_argument On invalid ids, missing required fields, or illegal transitions.
     * @throws std::runtime_error If actor/appointment is missing or actor is forbidden.
     */
    bool applyAppointmentTransition(AppointmentId appointmentId,
                                    UserId actorUserId,
                                    UserRole actorRole,
                                    AppointmentStatus targetStatus,
                                    const std::optional<std::string> &scheduledAt = std::nullopt,
                                    const std::optional<std::string> &cancellationReason = std::nullopt);

    /**
     * @brief Updates appointment status directly.
     *
     * @details Provides a simple status-setter path without role-aware state
     * transition checks.
     *
     * @param appointmentId Appointment identifier.
     * @param status Status value to persist.
     * @return True when update succeeds.
     * @throws std::invalid_argument If appointmentId is invalid.
     */
    bool updateAppointmentStatus(AppointmentId appointmentId, AppointmentStatus status);

    // ---- Job Tracking ----

    /**
     * @brief Lists jobs for a customer.
     *
     * @details Retrieves customer job records, reuses getJobStatus for each job
     * to include notes, and enriches vehicle-description display fields.
     *
     * @param customerId Customer user identifier.
     * @return Job DTO list (possibly empty).
     * @throws std::invalid_argument If customerId is invalid.
     * @throws std::runtime_error If underlying job/vehicle lookups fail.
     */
    std::vector<JobDTO> listJobs(UserId customerId);

    /**
     * @brief Retrieves detailed status for one job.
     *
     * @details Loads job state and associated notes, then maps them into a
     * customer-facing job DTO.
     *
     * @param jobId Job identifier.
     * @return Job DTO including notes and timeline fields.
     * @throws std::invalid_argument If jobId is invalid.
     * @throws std::runtime_error If the job does not exist.
     */
    JobDTO getJobStatus(JobId jobId);

    // ---- Reviews ----

    /**
     * @brief Submits a review for a completed, eligible job.
     *
     * @details Validates input payload and eligibility rules, derives mechanicId
     * from the referenced job, and persists the review record.
     *
     * @param customerId Authenticated customer user identifier.
     * @param review Review payload.
     * @return Newly created review identifier.
     * @throws std::invalid_argument If payload/eligibility validation fails.
     * @throws std::runtime_error If the target job cannot be loaded.
     */
    ReviewId submitReview(UserId customerId, const ReviewCreate &review);

    /**
     * @brief Lists reviews written by a customer.
     *
     * @details Maps review records from persistence into review DTOs for client
     * consumption.
     *
     * @param customerId Customer user identifier.
     * @return Review DTO list (possibly empty).
     * @throws std::invalid_argument If customerId is invalid.
     */
    std::vector<ReviewDTO> listMyReviews(UserId customerId);
};

#endif // CUSTOMERSERVICE_H
