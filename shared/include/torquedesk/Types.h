/**
 * @file Types.h
 * @brief Shared API-facing primitive types, IDs, enums, and time helpers.
 */
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

using UserId = int64_t;        ///< unique user identifier
using VehicleId = int64_t;     ///< unique vehicle identifier
using SymptomFormId = int64_t; ///< unique symptom form identifier
using MechanicId = int64_t;    ///< unique mechanic identifier
using AppointmentId = int64_t; ///< unique appointment identifier
using JobId = int64_t;         ///< unique job identifier
using JobNoteId = int64_t;     ///< unique job note identifier
using ReviewId = int64_t;      ///< unique review identifier
using ConversationId = int64_t; ///< unique conversation identifier
using MessageId = int64_t;      ///< unique chat message identifier
using LabourItemId = int64_t;   ///< unique labour line-item identifier
using SubscriptionId = int64_t; ///< real-time subscription handle
using SessionId = int64_t;      ///< login session handle

/// @brief User account role exposed in the API contract.
enum class UserRole
{
    CUSTOMER,
    MECHANIC
};

/// @brief Lifecycle states for an appointment.
enum class AppointmentStatus
{
    REQUESTED,
    CONFIRMED,
    SCHEDULED,
    IN_PROGRESS,
    CANCELLED,
    COMPLETED,
    RESCHEDULE_PROPOSED
};

/// @brief Stages a job progresses through.
enum class JobStage
{
    RECEIVED,
    DIAGNOSTICS,
    PARTS,
    REPAIR,
    QA,
    DONE
};

/// @brief A time window with ISO datetime boundaries.
struct TimeSlot
{
    std::string start;
    std::string end;
};

/// @brief A date range filter with ISO datetime boundaries.
struct DateRange
{
    std::string start;
    std::string end;
};
