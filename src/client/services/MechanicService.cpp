#include "MechanicService.h"
#include "NetworkUtils.h"

#include <QNetworkReply>
#include <QJsonDocument>

namespace
{
    QString jobStageToApiToken(JobStage stage)
    {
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
        return QStringLiteral("RECEIVED");
    }

    QByteArray makeAppointmentStatusBody(const QString &appointmentId,
                                         UserId customerId,
                                         UserId mechanicId,
                                         const QString &status)
    {
        QJsonObject body;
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
    QNetworkReply *reply = m_network->get(
        QString("/mechanics/%1/appointments").arg(mechanicId));
    connect(reply, &QNetworkReply::finished, this, &MechanicService::onLoadAppointmentsReply);
}

void MechanicService::acceptAppointment(const QString &appointmentId, UserId customerId, UserId mechanicId)
{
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
    QNetworkReply *reply = m_network->patch(
        QString("/appointments/%1/status").arg(appointmentId),
        makeRescheduleProposalBody(appointmentId, customerId, mechanicId, scheduledAt, note));
    connect(reply, &QNetworkReply::finished, this, &MechanicService::onProposeAppointmentReply);
}

void MechanicService::onLoadAppointmentsReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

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
    QNetworkReply *reply = m_network->get(QString("/jobs/%1").arg(static_cast<qint64>(jobId)));
    connect(reply, &QNetworkReply::finished, this, &MechanicService::onLoadJobDetailReply);
}

void MechanicService::updateJobStage(JobId jobId,
                                     UserId mechanicId,
                                     JobStage stage,
                                     int percentComplete,
                                     const QString &note)
{
    QNetworkReply *reply = m_network->put(
        QString("/jobs/%1/stage").arg(static_cast<qint64>(jobId)),
        makeJobStageUpdateBody(mechanicId, stage, percentComplete, note));
    connect(reply, &QNetworkReply::finished, this, &MechanicService::onUpdateJobStageReply);
}

void MechanicService::completeJob(JobId jobId, UserId mechanicId, const QString &note)
{
    QNetworkReply *reply = m_network->post(
        QString("/jobs/%1/complete").arg(static_cast<qint64>(jobId)),
        makeCompleteJobBody(mechanicId, note));
    connect(reply, &QNetworkReply::finished, this, &MechanicService::onCompleteJobReply);
}

void MechanicService::addNote(JobId jobId, UserId mechanicId, const QString &text)
{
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
