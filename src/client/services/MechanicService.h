/**
 * @file MechanicService.h
 * @brief Declaration of MechanicService — mechanic's view of appointments, jobs, notes, etc.
 * @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
 */

#pragma once

#include <QObject>
#include <QString>
#include <QJsonArray>
#include <QJsonObject>

#include "../api/TorqueNetworkManager.h"
#include "torquedesk/Types.h"

/**
 * @brief Client-side service for mechanic operations.
 *
 * @details MechanicService provides methods to manage mechanic profiles, view and manage appointments, update job stages, add notes and labour items by communicating with the backend API through TorqueNetworkManager. It emits signals when operations complete successfully or when errors occur, allowing UI components to react accordingly.
 */
class MechanicService : public QObject
{
    Q_OBJECT

public:
    /**
     * @brief Constructs the MechanicService with a reference to the network manager.
     *
     * @details The network manager is used to perform API calls for all mechanic-related operations. The service connects to the finished signals of the network replies to handle responses and emit appropriate signals for the UI layer.
     *
     * @param network Pointer to the TorqueNetworkManager instance used for API communication.
     * @param parent Optional QObject parent for memory management; defaults to nullptr.
     * @return None.
     */
    explicit MechanicService(TorqueNetworkManager *network, QObject *parent = nullptr);

    // ---- Appointments (mechanic side) ----

    /**
     * @brief Load the list of appointments for the mechanic.
     *
     * @details Initiates an API call to fetch the mechanic's appointments. On success, emits appointmentsLoaded with the retrieved data; on failure, emits errorOccurred with an error message.
     *
     * @param mechanicId The identifier of the mechanic whose appointments are being loaded.
     * @return None.
     */
    void loadAppointments(UserId mechanicId);

    /**
     * @brief Accept an appointment request from a customer.
     *
     * @details Initiates an API call to update the status of the specified appointment to accepted. On success, emits appointmentAccepted; on failure, emits errorOccurred with an error message.
     *
     * @param appointmentId The identifier of the appointment to accept.
     * @param customerId The identifier of the customer who made the appointment request.
     * @param mechanicId The identifier of the mechanic accepting the appointment.
     * @return None.
     */
    void acceptAppointment(const QString &appointmentId, UserId customerId, UserId mechanicId);

    /**
     * @brief Decline an appointment request from a customer.
     *
     * @details Initiates an API call to update the status of the specified appointment to declined. On success, emits appointmentDeclined; on failure, emits errorOccurred with an error message.
     *
     * @param appointmentId The identifier of the appointment to decline.
     * @param customerId The identifier of the customer who made the appointment request.
     * @param mechanicId The identifier of the mechanic declining the appointment.
     * @return None.
     */
    void declineAppointment(const QString &appointmentId, UserId customerId, UserId mechanicId);

    /**
     * @brief Propose a new time for an existing appointment.
     *
     * @details Initiates an API call to update the status of the specified appointment to propose a new time. On success, emits appointmentRescheduleProposed; on failure, emits errorOccurred with an error message.
     *
     * @param appointmentId The identifier of the appointment for which to propose a new time.
     * @param customerId The identifier of the customer who made the appointment request.
     * @param mechanicId The identifier of the mechanic proposing the new time.
     * @param scheduledAt The proposed new scheduled time for the appointment in ISO 8601 format.
     * @param note An optional note to include with the reschedule proposal.
     * @return None.
     */
    void proposeAppointmentTime(const QString &appointmentId,
                                UserId customerId,
                                UserId mechanicId,
                                const QString &scheduledAt,
                                const QString &note);

    // ---- Jobs ----

    /**
     * @brief Load the list of active jobs for the mechanic.
     *
     * @details Initiates an API call to fetch the mechanic's active jobs. On success, emits jobsLoaded with the retrieved data; on failure, emits errorOccurred with an error message.
     *
     * @param mechanicId The identifier of the mechanic whose jobs are being loaded.
     * @return None.
     */
    void loadJobs(UserId mechanicId);

    /**
     * @brief Load the list of completed jobs for the mechanic.
     *
     * @details Initiates an API call to fetch the mechanic's completed jobs. On success, emits completedJobsLoaded with the retrieved data; on failure, emits errorOccurred with an error message.
     *
     * @param mechanicId The identifier of the mechanic whose completed jobs are being loaded.
     * @return None.
     */
    void loadCompletedJobs(UserId mechanicId);

    /**
     * @brief Load the details of a specific job.
     *
     * @details Initiates an API call to fetch the details of the specified job. On success, emits jobLoaded with the retrieved data; on failure, emits errorOccurred with an error message.
     *
     * @param jobId The identifier of the job to load.
     * @return None.
     */
    void loadJobDetail(JobId jobId);

    /**
     * @brief Update the stage of a job with progress and an optional note.
     *
     * @details Initiates an API call to update the stage of the specified job. On success, emits stageUpdated; on failure, emits errorOccurred with an error message.
     *
     * @param jobId The identifier of the job to update.
     * @param mechanicId The identifier of the mechanic updating the job stage.
     * @param stage The new stage to set for the job.
     * @param percentComplete An integer representing the percentage of completion for the current stage.
     * @param note An optional note to include with the stage update.
     * @return None.
     */
    void updateJobStage(JobId jobId, UserId mechanicId, JobStage stage, int percentComplete, const QString &note);

    /**
     * @brief Mark a job as complete with an optional completion summary note.
     *
     * @details Initiates an API call to mark the specified job as complete. On success, emits jobCompleted; on failure, emits errorOccurred with an error message.
     *
     * @param jobId The identifier of the job to mark as complete.
     * @param mechanicId The identifier of the mechanic marking the job as complete.
     * @param note An optional summary note to include with the job completion.
     * @return None.
     */
    void completeJob(JobId jobId, UserId mechanicId, const QString &note);

    /**
     * @brief Add a note to a job's timeline.
     *
     * @details Initiates an API call to add a note to the specified job. On success, emits noteAdded; on failure, emits errorOccurred with an error message.
     *
     * @param jobId The identifier of the job to which the note will be added.
     * @param mechanicId The identifier of the mechanic adding the note.
     * @param text The content of the note to add.
     * @return None.
     */
    void addNote(JobId jobId, UserId mechanicId, const QString &text);

    /**
     * @brief Add a labour item to a job.
     *
     * @details Initiates an API call to add a labour item to the specified job. On success, emits labourItemAdded; on failure, emits errorOccurred with an error message.
     *
     * @param jobId The identifier of the job to which the labour item will be added.
     * @param mechanicId The identifier of the mechanic adding the labour item.
     * @param description A description of the labour performed.
     * @param hours The number of hours spent on the labour.
     * @param ratePerHour The hourly rate for the labour.
     * @return None.
     */
    void addLabourItem(JobId jobId, UserId mechanicId, const QString &description, double hours, double ratePerHour);

signals:
    // Appointments
    void appointmentsLoaded(const QJsonArray &appointments);
    void appointmentAccepted();
    void appointmentDeclined();
    void appointmentRescheduleProposed();

    // Jobs
    void jobsLoaded(const QJsonArray &jobs);
    void completedJobsLoaded(const QJsonArray &jobs);
    void jobLoaded(const QJsonObject &job);
    void stageUpdated();
    void jobCompleted();
    void noteAdded();
    void labourItemAdded();

    // Error
    void errorOccurred(const QString &message);

private slots:
    void onLoadAppointmentsReply();
    void onAcceptAppointmentReply();
    void onDeclineAppointmentReply();
    void onProposeAppointmentReply();

    void onLoadJobsReply();
    void onLoadCompletedJobsReply();
    void onLoadJobDetailReply();
    void onUpdateJobStageReply();
    void onCompleteJobReply();
    void onAddNoteReply();
    void onAddLabourItemReply();

private:
    TorqueNetworkManager *m_network;
};
