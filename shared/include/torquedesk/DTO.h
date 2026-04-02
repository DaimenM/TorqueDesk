/**
 * @file DTO.h
 * @brief Shared API request/response DTOs used by client and server.
 */
#pragma once

#include "Types.h"

#include <optional>
#include <string>
#include <vector>

/// @brief Active session returned on login.
struct Session
{
    SessionId sessionId{};
    UserId userId{};
    UserRole role{UserRole::CUSTOMER};
    std::string createdAt;
    std::string expiresAt;
};

/// @brief Wrapper returned by auth endpoints.
struct AuthResult
{
    bool success{false};
    std::string message;
    std::optional<Session> session;
    std::string token;
};

/// @brief Payload for creating a new customer account.
struct CustomerCreate
{
    std::string fullName;
    std::string email;
    std::string phone;
    std::string passwordHash;
    std::string createdAt;
    UserRole role{};
};

/// @brief Customer profile sent to frontend.
struct CustomerDTO
{
    UserId userId{};
    std::string fullName;
    std::string email;
    std::string phone;
    std::string createdAt;
};

/// @brief Partial update payload for a customer profile.
struct CustomerProfileUpdate
{
    UserId userId{};
    std::optional<std::string> fullName;
    std::optional<std::string> email;
    std::optional<std::string> phone;
};

/// @brief Authenticated user payload returned after login/register.
struct AuthenticatedUserDTO
{
    UserId userId{};
    UserRole role{};
    std::string fullName;
    std::string email;
};

/// @brief Payload for registering a new vehicle.
struct VehicleCreate
{
    std::string vin;
    std::string make;
    std::string model;
    int year{0};
    int mileage{0};
};

/// @brief Vehicle data sent to frontend.
struct VehicleDTO
{
    VehicleId vehicleId{};
    UserId ownerId{};
    std::string vin;
    std::string make;
    std::string model;
    int year{0};
    int mileage{0};
};

/// @brief Payload for creating a new symptom form.
struct SymptomFormCreate
{
    UserId customerId{};
    VehicleId vehicleId{};
    std::string description;
    int severity{0};
};

/// @brief Symptom form data sent to frontend.
struct SymptomFormDTO
{
    SymptomFormId formId{};
    UserId customerId{};
    VehicleId vehicleId{};
    std::string description;
    int severity{0};
    std::string createdAt;
};

/// @brief Partial update payload for a symptom form.
struct SymptomFormUpdateDTO
{
    SymptomFormId formId{};
    std::optional<std::string> description;
    std::optional<int> severity;
};

/// @brief Payload for creating a mechanic profile.
struct MechanicCreate
{
    std::string displayName;
    std::string shopName;
    double hourlyRate{0.0};
    std::vector<std::string> specialties;
};

/// @brief Mechanic profile sent to frontend.
struct MechanicDTO
{
    MechanicId mechanicId{};
    UserId userId{};
    std::string displayName;
    std::string shopName;
    double hourlyRate{0.0};
    std::vector<std::string> specialties;
    double averageRating{0.0};
    int reviewCount{0};
};

/// @brief Partial update payload for a mechanic profile.
struct MechanicUpdateDTO
{
    MechanicId mechanicId{};
    std::optional<std::string> displayName;
    std::optional<std::string> shopName;
    std::optional<double> hourlyRate;
    std::optional<std::vector<std::string>> specialties;
};

/// @brief Ranked mechanic match from the discovery engine.
struct MechanicMatch
{
    MechanicId mechanicId{};
    double matchScore{0.0};
    std::vector<std::string> reasons;
};

/// @brief Price estimate returned for a mechanic and symptom form pair.
struct PriceEstimate
{
    int laborCost{};
    int partsCost{};
    int tax{};
    int total{};
    std::string note;
};

/// @brief Payload for creating an appointment request.
struct AppointmentCreate
{
    UserId customerId{};
    MechanicId mechanicId{};
    SymptomFormId formId{};
    VehicleId vehicleId{};
    std::string scheduledAt;
    std::string note;
};

/// @brief Appointment data sent to frontend.
struct AppointmentDTO
{
    AppointmentId appointmentId{};
    UserId customerId{};
    MechanicId mechanicId{};
    SymptomFormId formId{};
    std::string customerName;
    std::string customerEmail;
    std::string customerPhone;
    std::string mechanicName;
    std::string scheduledAt;
    AppointmentStatus status{AppointmentStatus::REQUESTED};
    std::string note;
    std::string createdAt;
    VehicleId vehicleId{};
    std::string vehicleDescription;
    std::string symptoms;
    int severity{0};
};

/// @brief Single note entry in a job's activity log.
struct JobNoteDTO
{
    JobNoteId noteId{};
    std::string type;
    std::string text;
    std::string createdAt;
};

/// @brief Single labour line-item on a job.
struct LabourItemDTO
{
    LabourItemId itemId{};
    std::string description;
    double hours{0.0};
    double ratePerHour{0.0};
    double subtotal{0.0};
    std::string createdAt;
};

/// @brief Full job status/detail sent to frontend.
struct JobDTO
{
    JobId jobId{};
    AppointmentId appointmentId{};
    UserId customerId{};
    MechanicId mechanicId{};
    JobStage currentStage{JobStage::RECEIVED};
    int percentComplete{0};
    std::vector<JobNoteDTO> notes;
    std::string updatedAt;
    std::string startedAt;
    std::string completedAt;
    std::string customerName;
    std::string customerEmail;
    std::string vehicleDescription;
    bool isBlocked{false};
    std::vector<LabourItemDTO> labourItems;
    double totalHours{0.0};
    double totalLabourCost{0.0};
};

/// @brief Payload for submitting a new review.
struct ReviewCreate
{
    UserId customerId{};
    MechanicId mechanicId{};
    JobId jobId{};
    int rating{0};
    std::string comment;
};

/// @brief Review data sent to frontend.
struct ReviewDTO
{
    ReviewId reviewId{};
    MechanicId mechanicId{};
    UserId customerId{};
    JobId jobId{};
    int rating{0};
    std::string comment;
    std::string createdAt;
    std::string customerName;
};

/// @brief Conversation summary for the conversation list view.
struct ConversationDTO
{
    ConversationId id{};
    UserId participantId{};
    std::string participantName;
    std::string lastMessage;
    std::string lastMessageAt;
};

/// @brief Single chat message in a conversation thread.
struct MessageDTO
{
    MessageId messageId{};
    UserId senderId{};
    std::string senderName;
    std::string content;
    bool isOwn{false};
    std::string createdAt;
};

/// @brief Full conversation thread returned by GET /messages/{id}.
struct ConversationThreadDTO
{
    ConversationId conversationId{};
    std::string participantsName;
    std::vector<MessageDTO> messages;
};

/// @brief Payload for sending a new message.
struct MessageCreate
{
    std::string content;
};

/// @brief Payload for starting a new conversation.
struct ConversationCreate
{
    UserId recipientId{};
    std::string content;
};
