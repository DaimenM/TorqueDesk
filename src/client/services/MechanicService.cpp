/**
 * @file MechanicService.cpp
 * @brief Implementation of MechanicService — mechanic's view of appointments, jobs, notes, etc.
 * @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
 */

#include "MechanicService.h"
#include "NetworkUtils.h"

#include <QNetworkReply>
#include <QJsonDocument>

namespace
{
    QString jobStageToApiToken(JobStage stage)
    {
        // Keep enum-to-string translation in one place so HTTP payload formatting
        // stays decoupled from UI/business enums.
        switch (stage)
        {
        case JobStage::RECEIVED:
            return QStringLiteral("RECEIVED");
        case JobStage::DIAGNOSTICS:
            return QStringLiteral("DIAGNOSTICS");
        case JobStage::PARTS:
            return QStringLiteral("PARTS");
        case JobStage::REPAIR:
            return QStringLiteral("REPAIR");
        case JobStage::QA:
            return QStringLiteral("QA");
        case JobStage::DONE:
            return QStringLiteral("DONE");
        }
        // Defensive fallback avoids sending an empty/invalid stage token if a
        // new enum value appears before this mapper is updated.
        return QStringLiteral("RECEIVED");
    }

    QByteArray makeAppointmentStatusBody(const QString &appointmentId,
                                         UserId customerId,
                                         UserId mechanicId,
                                         const QString &status)
    {
        QJsonObject body;
        // Route/auth identify the appointment actor server-side; these IDs make
        // the payload self-describing and are tolerated by the status endpoint.
        body["appointmentId"] = appointmentId.toLongLong();
        body["customerId"] = static_cast<qint64>(customerId);
        body["mechanicId"] = static_cast<qint64>(mechanicId);
        body["status"] = status;
        return QJsonDocument(body).toJson(QJsonDocument::Compact);
    }

    QByteArray makeRescheduleProposalBody(const QString &appointmentId,
                                          UserId customerId,
                                          UserId mechanicId,
                                          const QString &scheduledAt,
                                          const QString &note)
    {
        QJsonObject body;
        body["appointmentId"] = appointmentId.toLongLong();
        body["customerId"] = static_cast<qint64>(customerId);
        body["mechanicId"] = static_cast<qint64>(mechanicId);
        body["status"] = QStringLiteral("RESCHEDULE_PROPOSED");
        body["scheduledAt"] = scheduledAt;
        // Omit blank notes so the server can distinguish "no note provided"
        // from an intentionally meaningful note string.
        if (!note.trimmed().isEmpty())
        {
            body["note"] = note;
        }
        return QJsonDocument(body).toJson(QJsonDocument::Compact);
    }

    QByteArray makeJobStageUpdateBody(UserId mechanicId,
                                      JobStage stage,
                                      int percentComplete,
                                      const QString &note)
    {
        QJsonObject body;
        body["mechanicId"] = static_cast<qint64>(mechanicId);
        body["stage"] = jobStageToApiToken(stage);
        body["percentComplete"] = percentComplete;
        // Keep note optional so stage-only transitions don't create noise entries.
        if (!note.trimmed().isEmpty())
        {
            body["note"] = note;
        }
        return QJsonDocument(body).toJson(QJsonDocument::Compact);
    }

    QByteArray makeCompleteJobBody(UserId mechanicId, const QString &note)
    {
        QJsonObject body;
        body["mechanicId"] = static_cast<qint64>(mechanicId);
        // Server validates completion notes, so callers should pass meaningful text.
        body["note"] = note;
        return QJsonDocument(body).toJson(QJsonDocument::Compact);
    }

    QByteArray makeAddNoteBody(UserId mechanicId, const QString &text)
    {
        QJsonObject body;
        body["mechanicId"] = static_cast<qint64>(mechanicId);
        body["text"] = text;
        return QJsonDocument(body).toJson(QJsonDocument::Compact);
    }
    QByteArray makeAddLabourItemBody(UserId mechanicId, const QString &description, double hours, double ratePerHour)
    {
        QJsonObject body;
        body["mechanicId"] = static_cast<qint64>(mechanicId);
        body["description"] = description;
        body["hours"] = hours;
        body["ratePerHour"] = ratePerHour;
        return QJsonDocument(body).toJson(QJsonDocument::Compact);
    }
} // namespace

MechanicService::MechanicService(TorqueNetworkManager *network, QObject *parent)
    : QObject(parent), m_network(network)
{
}

// ── Appointments (mechanic side) ─────────────────────────────────────────────

void MechanicService::loadAppointments(UserId mechanicId)
{
    // Mechanic ID is part of the route because this endpoint is owner-scoped
    // on the backend (mechanics only see their own incoming requests).
    QNetworkReply *reply = m_network->get(
        QString("/mechanics/%1/appointments").arg(mechanicId));
    connect(reply, &QNetworkReply::finished, this, &MechanicService::onLoadAppointmentsReply);
}

void MechanicService::acceptAppointment(const QString &appointmentId, UserId customerId, UserId mechanicId)
{
    // Appointment state changes are centralized under PATCH /appointments/{id}/status;
    // helper keeps payload shape consistent across accept/decline/reschedule flows.
    QNetworkReply *reply = m_network->patch(
        QString("/appointments/%1/status").arg(appointmentId),
        makeAppointmentStatusBody(appointmentId, customerId, mechanicId, QStringLiteral("SCHEDULED")));
    connect(reply, &QNetworkReply::finished, this, &MechanicService::onAcceptAppointmentReply);
}

void MechanicService::declineAppointment(const QString &appointmentId, UserId customerId, UserId mechanicId)
{
    QNetworkReply *reply = m_network->patch(
        QString("/appointments/%1/status").arg(appointmentId),
        makeAppointmentStatusBody(appointmentId, customerId, mechanicId, QStringLiteral("CANCELLED")));
    connect(reply, &QNetworkReply::finished, this, &MechanicService::onDeclineAppointmentReply);
}

void MechanicService::proposeAppointmentTime(const QString &appointmentId,
                                             UserId customerId,
                                             UserId mechanicId,
                                             const QString &scheduledAt,
                                             const QString &note)
{
    // This transition uses RESCHEDULE_PROPOSED plus optional note/scheduledAt,
    // which the server translates into customer-visible workflow messaging.
    QNetworkReply *reply = m_network->patch(
        QString("/appointments/%1/status").arg(appointmentId),
        makeRescheduleProposalBody(appointmentId, customerId, mechanicId, scheduledAt, note));
    connect(reply, &QNetworkReply::finished, this, &MechanicService::onProposeAppointmentReply);
}

void MechanicService::onLoadAppointmentsReply()
{
    // Resolve the concrete async reply that triggered this slot.
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    // Defer destruction to the event loop to avoid lifetime issues while this
    // slot still reads status/body.
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    // Combine transport-level and HTTP-level checks, then normalize any backend
    // error payload into a user-facing message.
    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
    {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to load appointments.")));
        return;
    }

    emit appointmentsLoaded(QJsonDocument::fromJson(body).array());
}

void MechanicService::onAcceptAppointmentReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
    {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to accept appointment.")));
        return;
    }

    // Callers usually refresh lists on this signal; no response payload is needed.
    emit appointmentAccepted();
}

void MechanicService::onDeclineAppointmentReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
    {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to decline appointment.")));
        return;
    }

    emit appointmentDeclined();
}

void MechanicService::onProposeAppointmentReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
    {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to propose a new appointment time.")));
        return;
    }

    emit appointmentRescheduleProposed();
}

// ── Jobs ─────────────────────────────────────────────────────────────────────

void MechanicService::loadJobs(UserId mechanicId)
{
    // Active jobs and completed jobs are separate endpoints so the UI can keep
    // dashboard and history views independently paged/refreshed.
    QNetworkReply *reply = m_network->get(
        QString("/mechanics/%1/jobs").arg(mechanicId));
    connect(reply, &QNetworkReply::finished, this, &MechanicService::onLoadJobsReply);
}

void MechanicService::loadCompletedJobs(UserId mechanicId)
{
    QNetworkReply *reply = m_network->get(
        QString("/mechanics/%1/completed-jobs").arg(mechanicId));
    connect(reply, &QNetworkReply::finished, this, &MechanicService::onLoadCompletedJobsReply);
}

void MechanicService::loadJobDetail(JobId jobId)
{
    // Job detail is fetched from the canonical job resource, not mechanic route,
    // so details remain consistent across mechanic/customer pages.
    QNetworkReply *reply = m_network->get(QString("/jobs/%1").arg(static_cast<qint64>(jobId)));
    connect(reply, &QNetworkReply::finished, this, &MechanicService::onLoadJobDetailReply);
}

void MechanicService::updateJobStage(JobId jobId,
                                     UserId mechanicId,
                                     JobStage stage,
                                     int percentComplete,
                                     const QString &note)
{
    // Server models stage updates as PUT on the stage sub-resource.
    QNetworkReply *reply = m_network->put(
        QString("/jobs/%1/stage").arg(static_cast<qint64>(jobId)),
        makeJobStageUpdateBody(mechanicId, stage, percentComplete, note));
    connect(reply, &QNetworkReply::finished, this, &MechanicService::onUpdateJobStageReply);
}

void MechanicService::completeJob(JobId jobId, UserId mechanicId, const QString &note)
{
    // Completion is a dedicated action endpoint because it applies business
    // rules beyond a simple stage field change.
    QNetworkReply *reply = m_network->post(
        QString("/jobs/%1/complete").arg(static_cast<qint64>(jobId)),
        makeCompleteJobBody(mechanicId, note));
    connect(reply, &QNetworkReply::finished, this, &MechanicService::onCompleteJobReply);
}

void MechanicService::addNote(JobId jobId, UserId mechanicId, const QString &text)
{
    // Notes are append-only entries on the job timeline, modeled as POST.
    QNetworkReply *reply = m_network->post(
        QString("/jobs/%1/notes").arg(static_cast<qint64>(jobId)),
        makeAddNoteBody(mechanicId, text));
    connect(reply, &QNetworkReply::finished, this, &MechanicService::onAddNoteReply);
}

void MechanicService::onLoadJobsReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
    {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to load jobs.")));
        return;
    }

    emit jobsLoaded(QJsonDocument::fromJson(body).array());
}

void MechanicService::onLoadCompletedJobsReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
    {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to load completed jobs.")));
        return;
    }

    emit completedJobsLoaded(QJsonDocument::fromJson(body).array());
}

void MechanicService::onLoadJobDetailReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
    {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to load job details.")));
        return;
    }

    // Job detail endpoint returns an object (not array) with aggregate fields.
    emit jobLoaded(QJsonDocument::fromJson(body).object());
}

void MechanicService::onUpdateJobStageReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
    {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to update stage.")));
        return;
    }

    emit stageUpdated();
}

void MechanicService::onCompleteJobReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
    {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to mark job complete.")));
        return;
    }

    emit jobCompleted();
}

void MechanicService::addLabourItem(JobId jobId, UserId mechanicId, const QString &description, double hours, double ratePerHour)
{
    // Labour entries are first-class job sub-resources so pricing data can be
    // validated and reported separately from notes/stage updates.
    QNetworkReply *reply = m_network->post(
        QString("/jobs/%1/labour-items").arg(static_cast<qint64>(jobId)),
        makeAddLabourItemBody(mechanicId, description, hours, ratePerHour));
    connect(reply, &QNetworkReply::finished, this, &MechanicService::onAddLabourItemReply);
}

void MechanicService::onAddLabourItemReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
    {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to add labour item.")));
        return;
    }

    emit labourItemAdded();
}

void MechanicService::onAddNoteReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
    {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to add note.")));
        return;
    }

    emit noteAdded();
}
