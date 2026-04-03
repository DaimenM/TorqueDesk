/**
 * @file DatabaseManager.h
 * @brief SQLite database layer — CRUD for all entities (users, vehicles,
 *        symptom forms, mechanics, appointments, jobs, reviews).
 * @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
 */
#ifndef DATABASEMANAGER_H
#define DATABASEMANAGER_H

#include <string>
#include <vector>
#include <optional>

#include <SQLiteCpp/SQLiteCpp.h>

#include "Records.h"

/// @brief Central data-access object wrapping a single SQLite connection.
///
/// All DB operations go through this class. The server owns one instance
/// shared across sessions; blocking calls are dispatched to a thread pool.
/// @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
class DatabaseManager
{
private:
    mutable SQLite::Database db; ///< underlying SQLiteCpp connection
    std::string lastError_;      ///< last error message for diagnostics
    bool inTx_{false};           ///< true while inside a transaction

public:
    /// @brief Open/create the default DB file.
    DatabaseManager();
    /// @brief Default destructor (closes the DB connection).
    ~DatabaseManager();

    // core connection and lifecycle

    /// @brief Get the last recorded error string.
    /// @return Last error message captured by the manager.
    std::string getLastError() const;
    /// @brief Seed default mechanic accounts if the DB has none.
    void seedIfEmpty();

    // transactions

    /// @brief Begin an explicit transaction.
    void beginTransaction();
    /// @brief Commit the current transaction.
    void commit();
    /// @brief Roll back the current transaction.
    void rollback();
    /// @brief Check if currently inside a transaction.
    /// @return True if a transaction is currently active.
    bool inTransaction() const;

    // convenience wrappers

    /// @brief Count total users in the DB.
    /// @return Number of users in the customers table.
    int getUserCount();
    /// @brief Verify login credentials (plaintext comparison — legacy).
    /// @param email User email.
    /// @param password Plaintext password.
    /// @return True when credentials match.
    bool verifyLogin(const std::string &email, const std::string &password);
    /// @brief Check if an email is already registered.
    /// @param email User email.
    /// @return True when a user record exists for the email.
    bool emailExists(const std::string &email);
    /// @brief Drop and recreate all tables.
    void resetDatabase();

    // record-oriented api

    // -- Users --

    /// @brief Insert a new user from a UserRecord.
    /// @param user User record payload.
    /// @return Created user id, or negative on failure.
    UserId createUser(const UserRecord &user);
    /// @brief Partial-update a user row.
    /// @param userId User id.
    /// @param updates User update payload.
    /// @return True if a row was updated.
    bool updateUser(UserId userId, const UserUpdate &updates);
    /// @brief Overwrite password hash for a user.
    /// @param userId User id.
    /// @param newHash New password hash.
    /// @return True if update succeeds.
    bool updatePasswordHash(UserId userId, const std::string &newHash);
    /// @brief Delete a user by ID.
    /// @param userId User id.
    /// @return True if deletion succeeds.
    bool deleteUser(UserId userId);

    /// @brief Get a user record by primary key.
    /// @param id User id.
    /// @return User record when found.
    std::optional<UserRecord> getUserRecordById(UserId id);
    /// @brief Get a user record by email address.
    /// @param email User email.
    /// @return User record when found.
    std::optional<UserRecord> getUserRecordByEmail(const std::string &email);

    // -- Vehicles --

    /// @brief Insert a new vehicle record.
    /// @param ownerUserId Owner user id.
    /// @param vehicle Vehicle record payload.
    /// @return Created vehicle id.
    VehicleId createVehicle(UserId ownerUserId, const VehicleRecord &vehicle);
    /// @brief Get a vehicle by ID.
    /// @param vehicleId Vehicle id.
    /// @return Vehicle record when found.
    std::optional<VehicleRecord> getVehicleById(VehicleId vehicleId);
    /// @brief List all vehicles for a given owner.
    /// @param ownerUserId Owner user id.
    /// @return Vehicle record list.
    std::vector<VehicleRecord> listVehiclesForUser(UserId ownerUserId);
    /// @brief Partial-update a vehicle row.
    /// @param vehicleId Vehicle id.
    /// @param updates Vehicle update payload.
    /// @return True if a row was updated.
    bool updateVehicle(VehicleId vehicleId, const VehicleUpdate &updates);
    /// @brief Delete a vehicle by ID.
    /// @param vehicleId Vehicle id.
    /// @return True if deletion succeeds.
    bool deleteVehicle(VehicleId vehicleId);
    /// @brief Verify a customer owns a vehicle.
    /// @param ownerUserId Owner user id.
    /// @param vehicleId Vehicle id.
    /// @return True when owner matches.
    bool validateVehicleOwnership(UserId ownerUserId, VehicleId vehicleId);

    // -- Symptom Forms --

    /// @brief Insert a new symptom form.
    /// @param form Symptom form payload.
    /// @return Created form id.
    SymptomFormId createSymptomForm(const SymptomFormRecord &form);
    /// @brief Fetch a symptom form by ID.
    /// @param formId Symptom form id.
    /// @return Symptom form record when found.
    std::optional<SymptomFormRecord> getSymptomFormById(SymptomFormId formId);
    /// @brief List symptom forms for a customer.
    /// @param customerId Customer user id.
    /// @return Symptom form record list.
    std::vector<SymptomFormRecord> listSymptomFormsForCustomer(UserId customerId);
    /// @brief Partial-update a symptom form.
    /// @param formId Symptom form id.
    /// @param updates Symptom form updates.
    /// @return True if a row was updated.
    bool updateSymptomForm(SymptomFormId formId, const SymptomFormUpdate &updates);
    /// @brief Delete a symptom form.
    /// @param formId Symptom form id.
    /// @return True if deletion succeeds.
    bool deleteSymptomForm(SymptomFormId formId);
    /// @brief Verify a customer owns a symptom form.
    /// @param formId Symptom form id.
    /// @param customerId Customer user id.
    /// @return True when owner matches.
    bool validateFormOwnership(SymptomFormId formId, UserId customerId);

    // -- Mechanics --

    /// @brief Get mechanic profile by user ID.
    /// @param userId Mechanic user id.
    /// @return Mechanic record when found.
    std::optional<MechanicRecord> getMechanicByUserId(UserId userId);
    /// @brief Get mechanic profile by email.
    /// @param email Mechanic email.
    /// @return Mechanic record when found.
    std::optional<MechanicRecord> getMechanicByEmail(const std::string &email);
    /// @brief Search mechanics with optional filters.
    /// @param filters Mechanic search filters.
    /// @return Matching mechanic records.
    std::vector<MechanicRecord> searchMechanics(const MechanicSearchFilter &filters);
    /// @brief Partial-update a mechanic profile.
    /// @param mechanicId Mechanic user id.
    /// @param updates Mechanic profile updates.
    /// @return True if update or insert succeeds.
    bool updateMechanicProfile(MechanicId mechanicId, const MechanicUpdate &updates);

    // -- Favorite Mechanics --

    /// @brief Mark a mechanic as a favorite for a customer.
    /// @param customerId Customer user id.
    /// @param mechanicId Mechanic user id.
    /// @return True if insert succeeds or already exists.
    bool addFavoriteMechanic(UserId customerId, MechanicId mechanicId);
    /// @brief Remove a mechanic from a customer's favorites.
    /// @param customerId Customer user id.
    /// @param mechanicId Mechanic user id.
    /// @return True if delete succeeds.
    bool removeFavoriteMechanic(UserId customerId, MechanicId mechanicId);
    /// @brief List all favorited mechanic IDs for a customer.
    /// @param customerId Customer user id.
    /// @return Mechanic id list.
    std::vector<MechanicId> listFavoriteMechanics(UserId customerId);
    /// @brief Check whether a mechanic is favorited by a customer.
    /// @param customerId Customer user id.
    /// @param mechanicId Mechanic user id.
    /// @return True if the favorite exists.
    bool isFavoriteMechanic(UserId customerId, MechanicId mechanicId);

    // -- Appointments --

    /// @brief Create a new appointment record.
    /// @param req Appointment payload.
    /// @return Created appointment id.
    AppointmentId createAppointment(const AppointmentRecord &req);
    /// @brief Fetch an appointment by ID.
    /// @param appointmentId Appointment id.
    /// @return Appointment record when found.
    std::optional<AppointmentRecord> getAppointmentById(AppointmentId appointmentId);
    /// @brief List all appointments for a customer.
    /// @param customerId Customer user id.
    /// @return Appointment record list.
    std::vector<AppointmentRecord> listAppointmentsForCustomer(UserId customerId);
    /// @brief List all appointments for a mechanic.
    /// @param mechanicId Mechanic user id.
    /// @return Appointment record list.
    std::vector<AppointmentRecord> listAppointmentsForMechanic(MechanicId mechanicId);
    /// @brief Update appointment status.
    /// @param appointmentId Appointment id.
    /// @param status Target status.
    /// @return True if a row was updated.
    bool updateAppointmentStatus(AppointmentId appointmentId, AppointmentStatus status);
    /// @brief Update the scheduled time for an appointment.
    /// @param appointmentId Appointment id.
    /// @param newScheduledAt New scheduled timestamp.
    /// @return True if a row was updated.
    bool updateAppointmentScheduledAt(AppointmentId appointmentId, const std::string &newScheduledAt);
    /// @brief Reschedule an appointment with a new time and note.
    /// @param appointmentId Appointment id.
    /// @param newScheduledAt New scheduled timestamp.
    /// @param note Note for the change.
    /// @return True if a row was updated.
    bool rescheduleAppointment(AppointmentId appointmentId, const std::string &newScheduledAt, const std::string &note);
    /// @brief Cancel an appointment with a reason.
    /// @param appointmentId Appointment id.
    /// @param reason Cancellation reason.
    /// @return True if a row was updated.
    bool cancelAppointment(AppointmentId appointmentId, const std::string &reason);

    // -- Jobs --

    /// @brief Create a job record from a confirmed appointment.
    /// @param appointmentId Appointment id.
    /// @return Created job id, or negative on failure.
    JobId createJobFromAppointment(AppointmentId appointmentId);
    /// @brief Fetch a job by ID.
    /// @param jobId Job id.
    /// @return Job record when found.
    std::optional<JobRecord> getJobById(JobId jobId);
    /// @brief List open (non-complete) jobs for a mechanic.
    /// @param mechanicId Mechanic user id.
    /// @return Job record list.
    std::vector<JobRecord> listOpenJobsForMechanic(MechanicId mechanicId);
    /// @brief List completed jobs for a mechanic.
    /// @param mechanicId Mechanic user id.
    /// @return Job record list.
    std::vector<JobRecord> listCompletedJobsForMechanic(MechanicId mechanicId);
    /// @brief Sum labour earnings for completed jobs in the current UTC month.
    /// @param mechanicId Mechanic user id.
    /// @return Total labour earnings for this month.
    double getMonthlyEarningsForMechanic(MechanicId mechanicId);
    /// @brief List all jobs (including complete) for a customer.
    /// @param customerId Customer user id.
    /// @return Job record list.
    std::vector<JobRecord> listJobsForCustomer(UserId customerId);
    /// @brief Update a job's stage and percent-complete.
    /// @param jobId Job id.
    /// @param stage New job stage.
    /// @param percentComplete Percent complete value.
    /// @return True if a row was updated.
    bool updateJobStage(JobId jobId, JobStage stage, int percentComplete);
    /// @brief Mark a job as complete (stage=DONE, 100%).
    /// @param jobId Job id.
    /// @return True if a row was updated.
    bool markJobComplete(JobId jobId);

    // -- Job Notes --

    /// @brief Append a note to a job's activity log.
    /// @param jobId Job id.
    /// @param type Note type.
    /// @param text Note text.
    /// @return Created note id, or negative on failure.
    JobNoteId addJobNote(JobId jobId, const std::string &type, const std::string &text);
    /// @brief List all notes for a job in chronological order.
    /// @param jobId Job id.
    /// @return Job note record list.
    std::vector<JobNoteRecord> listJobNotes(JobId jobId);

    // -- Job Labour Items --

    /// @brief Add a labour line-item to a job.
    /// @param jobId Job id.
    /// @param description Labour description.
    /// @param hours Hours worked.
    /// @param ratePerHour Hourly rate.
    /// @return Created labour item id, or negative on failure.
    LabourItemId addLabourItem(JobId jobId, const std::string &description, double hours, double ratePerHour);
    /// @brief List all labour items for a job in chronological order.
    /// @param jobId Job id.
    /// @return Labour item record list.
    std::vector<LabourItemRecord> listLabourItems(JobId jobId);
    /// @brief Delete a labour item by ID.
    /// @param itemId Labour item id.
    /// @return True if deletion succeeds.
    bool deleteLabourItem(LabourItemId itemId);

    // -- Reviews --

    /// @brief Insert a new review record.
    /// @param review Review payload.
    /// @return Created review id.
    ReviewId createReview(const ReviewRecord &review);
    /// @brief List all reviews for a mechanic.
    /// @param mechanicId Mechanic user id.
    /// @return Review record list.
    std::vector<ReviewRecord> listReviewsForMechanic(MechanicId mechanicId);
    /// @brief List all reviews by a customer.
    /// @param customerId Customer user id.
    /// @return Review record list.
    std::vector<ReviewRecord> listReviewsForCustomer(UserId customerId);
    /// @brief Check whether a review already exists for a job.
    /// @param jobId Job id.
    /// @return True when a matching review exists.
    bool hasReviewForJob(JobId jobId);
    /// @brief Delete a review by ID.
    /// @param reviewId Review id.
    /// @return True if deletion succeeds.
    bool deleteReview(ReviewId reviewId);

    // -- Conversations & Messages --

    /// @brief Create a new conversation between two users.
    /// @param participantA First participant user id.
    /// @param participantB Second participant user id.
    /// @return Created conversation id.
    ConversationId createConversation(UserId participantA, UserId participantB);
    /// @brief Find existing conversation between two users, if any.
    /// @param userA First user id.
    /// @param userB Second user id.
    /// @return Conversation record when found.
    std::optional<ConversationRecord> findConversation(UserId userA, UserId userB);
    /// @brief Get a conversation by ID.
    /// @param id Conversation id.
    /// @return Conversation record when found.
    std::optional<ConversationRecord> getConversationById(ConversationId id);
    /// @brief List all conversations a user participates in, newest first.
    /// @param userId User id.
    /// @return Conversation record list.
    std::vector<ConversationRecord> listConversationsForUser(UserId userId);
    /// @brief Insert a new message into a conversation.
    /// @param conversationId Conversation id.
    /// @param senderId Sender user id.
    /// @param content Message content.
    /// @return Created message id.
    MessageId createMessage(ConversationId conversationId, UserId senderId, const std::string &content);
    /// @brief List all messages in a conversation, ordered chronologically.
    /// @param conversationId Conversation id.
    /// @return Message record list.
    std::vector<MessageRecord> listMessagesForConversation(ConversationId conversationId);
    /// @brief Get the most recent message in a conversation.
    /// @param conversationId Conversation id.
    /// @return Message record when found.
    std::optional<MessageRecord> getLastMessage(ConversationId conversationId);
};

#endif // DATABASEMANAGER_H
