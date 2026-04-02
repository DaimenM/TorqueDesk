#pragma once

#include <QObject>
#include <QString>
#include <QJsonArray>
#include <QJsonObject>

#include "../api/TorqueNetworkManager.h"
#include "torquedesk/Types.h"

class MechanicService : public QObject
{
    Q_OBJECT

public:
    explicit MechanicService(TorqueNetworkManager *network, QObject *parent = nullptr);

    // ---- Appointments (mechanic side) ----

    void loadAppointments(UserId mechanicId);
    void acceptAppointment(const QString &appointmentId, UserId customerId, UserId mechanicId);
    void declineAppointment(const QString &appointmentId, UserId customerId, UserId mechanicId);
    void proposeAppointmentTime(const QString &appointmentId,
                                UserId customerId,
                                UserId mechanicId,
                                const QString &scheduledAt,
                                const QString &note);

    // ---- Jobs ----

    void loadJobs(UserId mechanicId);
    void loadCompletedJobs(UserId mechanicId);
    void loadJobDetail(JobId jobId);
    void updateJobStage(JobId jobId, UserId mechanicId, JobStage stage, int percentComplete, const QString &note);
    void completeJob(JobId jobId, UserId mechanicId, const QString &note);
    void addNote(JobId jobId, UserId mechanicId, const QString &text);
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
