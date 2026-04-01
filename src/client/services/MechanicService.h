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
    void acceptAppointment(const QString &appointmentId);
    void declineAppointment(const QString &appointmentId);

    // ---- Jobs ----

    void loadJobs(UserId mechanicId);
    void loadJobDetail(int jobId);
    void updateJobStage(int jobId, const QJsonObject &body);
    void completeJob(int jobId, const QJsonObject &body);
    void addNote(int jobId, const QJsonObject &body);

signals:
    // Appointments
    void appointmentsLoaded(const QJsonArray &appointments);
    void appointmentAccepted();
    void appointmentDeclined();

    // Jobs
    void jobsLoaded(const QJsonArray &jobs);
    void jobLoaded(const QJsonObject &job);
    void stageUpdated();
    void jobCompleted();
    void noteAdded();

    // Error
    void errorOccurred(const QString &message);

private slots:
    void onLoadAppointmentsReply();
    void onAcceptAppointmentReply();
    void onDeclineAppointmentReply();

    void onLoadJobsReply();
    void onLoadJobDetailReply();
    void onUpdateJobStageReply();
    void onCompleteJobReply();
    void onAddNoteReply();

private:
    TorqueNetworkManager *m_network;
};
