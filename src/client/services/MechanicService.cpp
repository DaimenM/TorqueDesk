#include "MechanicService.h"
#include "NetworkUtils.h"

#include <QNetworkReply>
#include <QJsonDocument>

namespace {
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
    if (!note.trimmed().isEmpty()) {
        body["note"] = note;
    }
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
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to load appointments.")));
        return;
    }

    emit appointmentsLoaded(QJsonDocument::fromJson(body).array());
}

void MechanicService::onAcceptAppointmentReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to accept appointment.")));
        return;
    }

    emit appointmentAccepted();
}

void MechanicService::onDeclineAppointmentReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to decline appointment.")));
        return;
    }

    emit appointmentDeclined();
}

void MechanicService::onProposeAppointmentReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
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

void MechanicService::loadJobDetail(int jobId)
{
    QNetworkReply *reply = m_network->get(QString("/jobs/%1").arg(jobId));
    connect(reply, &QNetworkReply::finished, this, &MechanicService::onLoadJobDetailReply);
}

void MechanicService::updateJobStage(int jobId, const QJsonObject &body)
{
    QNetworkReply *reply = m_network->patch(
        QString("/jobs/%1/stage").arg(jobId),
        QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, &MechanicService::onUpdateJobStageReply);
}

void MechanicService::completeJob(int jobId, const QJsonObject &body)
{
    QNetworkReply *reply = m_network->post(
        QString("/jobs/%1/complete").arg(jobId),
        QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, &MechanicService::onCompleteJobReply);
}

void MechanicService::addNote(int jobId, const QJsonObject &body)
{
    QNetworkReply *reply = m_network->post(
        QString("/jobs/%1/notes").arg(jobId),
        QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, &MechanicService::onAddNoteReply);
}

void MechanicService::onLoadJobsReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to load jobs.")));
        return;
    }

    emit jobsLoaded(QJsonDocument::fromJson(body).array());
}

void MechanicService::onLoadJobDetailReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to load job details.")));
        return;
    }

    emit jobLoaded(QJsonDocument::fromJson(body).object());
}

void MechanicService::onUpdateJobStageReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to update stage.")));
        return;
    }

    emit stageUpdated();
}

void MechanicService::onCompleteJobReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to mark job complete.")));
        return;
    }

    emit jobCompleted();
}

void MechanicService::onAddNoteReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to add note.")));
        return;
    }

    emit noteAdded();
}
