#include "CustomerService.h"
#include "NetworkUtils.h"

#include <QNetworkReply>
#include <QJsonDocument>

CustomerService::CustomerService(TorqueNetworkManager *network, QObject *parent)
    : QObject(parent), m_network(network)
{
}

// ── Vehicles ─────────────────────────────────────────────────────────────────

void CustomerService::loadVehicles(UserId userId)
{
    QNetworkReply *reply = m_network->get(QString("/users/%1/vehicles").arg(userId));
    connect(reply, &QNetworkReply::finished, this, &CustomerService::onLoadVehiclesReply);
}

void CustomerService::addVehicle(UserId userId, const QJsonObject &body)
{
    QNetworkReply *reply = m_network->post(
        QString("/users/%1/vehicles").arg(userId),
        QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, &CustomerService::onAddVehicleReply);
}

void CustomerService::updateVehicle(VehicleId vehicleId, const QJsonObject &body)
{
    QNetworkReply *reply = m_network->patch(
        QString("/vehicles/%1").arg(vehicleId),
        QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, &CustomerService::onUpdateVehicleReply);
}

void CustomerService::deleteVehicle(VehicleId vehicleId)
{
    QNetworkReply *reply = m_network->deleteResource(QString("/vehicles/%1").arg(vehicleId));
    connect(reply, &QNetworkReply::finished, this, &CustomerService::onDeleteVehicleReply);
}

void CustomerService::onLoadVehiclesReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to load vehicles.")));
        return;
    }

    emit vehiclesLoaded(QJsonDocument::fromJson(body).array());
}

void CustomerService::onAddVehicleReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to add vehicle.")));
        return;
    }

    emit vehicleAdded();
}

void CustomerService::onUpdateVehicleReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to update vehicle.")));
        return;
    }

    emit vehicleUpdated();
}

void CustomerService::onDeleteVehicleReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to delete vehicle.")));
        return;
    }

    emit vehicleDeleted();
}

// ── Symptom Forms ────────────────────────────────────────────────────────────

void CustomerService::loadSymptomForms(UserId userId)
{
    QNetworkReply *reply = m_network->get(QString("/users/%1/symptoms").arg(userId));
    connect(reply, &QNetworkReply::finished, this, &CustomerService::onLoadSymptomFormsReply);
}

void CustomerService::createSymptomForm(VehicleId vehicleId, const QJsonObject &body)
{
    QNetworkReply *reply = m_network->post(
        QString("/vehicles/%1/symptoms").arg(vehicleId),
        QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, &CustomerService::onCreateSymptomFormReply);
}

void CustomerService::updateSymptomForm(SymptomFormId formId, const QJsonObject &body)
{
    QNetworkReply *reply = m_network->patch(
        QString("/symptoms/%1").arg(formId),
        QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, &CustomerService::onUpdateSymptomFormReply);
}

void CustomerService::deleteSymptomForm(SymptomFormId formId)
{
    QNetworkReply *reply = m_network->deleteResource(QString("/symptoms/%1").arg(formId));
    connect(reply, &QNetworkReply::finished, this, &CustomerService::onDeleteSymptomFormReply);
}

void CustomerService::onLoadSymptomFormsReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        emit errorOccurred(reply->errorString());
        return;
    }

    emit symptomFormsLoaded(QJsonDocument::fromJson(reply->readAll()).array());
}

void CustomerService::onCreateSymptomFormReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to create symptom form.")));
        return;
    }

    emit symptomFormCreated(QJsonDocument::fromJson(body).object());
}

void CustomerService::onUpdateSymptomFormReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to update symptom form.")));
        return;
    }

    emit symptomFormUpdated();
}

void CustomerService::onDeleteSymptomFormReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        emit errorOccurred(reply->errorString());
        return;
    }

    emit symptomFormDeleted();
}

// ── Mechanic Discovery ───────────────────────────────────────────────────────

void CustomerService::searchMechanics(const QString &specialty)
{
    QString url = "/mechanics";
    if (!specialty.isEmpty())
        url += "?specialty=" + specialty;

    QNetworkReply *reply = m_network->get(url);
    connect(reply, &QNetworkReply::finished, this, &CustomerService::onSearchMechanicsReply);
}

void CustomerService::onSearchMechanicsReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        emit errorOccurred(reply->errorString());
        return;
    }

    emit mechanicsLoaded(QJsonDocument::fromJson(reply->readAll()).array());
}

// ── Appointments (customer side) ─────────────────────────────────────────────

void CustomerService::loadAppointments(UserId userId)
{
    QNetworkReply *reply = m_network->get(QString("/users/%1/appointments").arg(userId));
    connect(reply, &QNetworkReply::finished, this, &CustomerService::onLoadAppointmentsReply);
}

void CustomerService::bookAppointment(const QJsonObject &body)
{
    QNetworkReply *reply = m_network->post(
        "/appointments",
        QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, &CustomerService::onBookAppointmentReply);
}

void CustomerService::updateAppointmentStatus(const QJsonObject &appointment, const QString &nextStatus)
{
    const qint64 appointmentId = appointment.value("appointmentId").toVariant().toLongLong();
    if (appointmentId <= 0) {
        const QString msg = tr("Invalid appointment id.");
        emit appointmentStatusUpdateFailed(msg);
        emit errorOccurred(msg);
        return;
    }

    QJsonObject payload = appointment;
    payload["status"] = nextStatus;

    m_pendingAppointmentStatus = nextStatus;
    QNetworkReply *reply = m_network->patch(
        QString("/appointments/%1/status").arg(appointmentId),
        QJsonDocument(payload).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, &CustomerService::onUpdateAppointmentStatusReply);
}

void CustomerService::onLoadAppointmentsReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        emit errorOccurred(reply->errorString());
        return;
    }

    emit appointmentsLoaded(QJsonDocument::fromJson(reply->readAll()).array());
}

void CustomerService::onBookAppointmentReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to book appointment.")));
        return;
    }

    emit appointmentBooked(QJsonDocument::fromJson(body).object());
}

void CustomerService::onUpdateAppointmentStatusReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        const QString msg = NetworkUtils::extractErrorMessage(body, tr("Failed to update appointment status."));
        emit appointmentStatusUpdateFailed(msg);
        emit errorOccurred(msg);
        return;
    }

    emit appointmentStatusUpdated(m_pendingAppointmentStatus);
}
