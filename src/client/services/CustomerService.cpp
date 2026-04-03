/**
 * @file CustomerService.cpp
 * @brief Implementation of CustomerService — customer profiles, vehicles,
 *        symptom forms, mechanic discovery, appointments, jobs, reviews.
 * @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
 */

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
    // Keep vehicle reads scoped to the active user route so server-side ownership
    // checks and client context are aligned.
    QNetworkReply *reply = m_network->get(QString("/users/%1/vehicles").arg(userId));
    // Dedicated slot keeps response parsing specific to this endpoint contract.
    connect(reply, &QNetworkReply::finished, this, &CustomerService::onLoadVehiclesReply);
}

void CustomerService::addVehicle(UserId userId, const QJsonObject &body)
{
    // Serialize as compact JSON to reduce payload size for frequent CRUD calls.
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
    // sender() identifies which in-flight request completed when multiple
    // operations can finish in any order.
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    // Defer deletion to the event loop so it remains valid for the rest of
    // this slot while still preventing reply leaks.
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    // Qt transport errors do not reliably cover all HTTP failures, so we combine
    // both checks and then normalize the message from JSON/plain text response bodies.
    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
    {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to load vehicles.")));
        return;
    }

    emit vehiclesLoaded(QJsonDocument::fromJson(body).array());
}

void CustomerService::onAddVehicleReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
    {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to add vehicle.")));
        return;
    }

    // The UI only needs completion here; list refresh is handled by callers.
    emit vehicleAdded();
}

void CustomerService::onUpdateVehicleReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
    {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to update vehicle.")));
        return;
    }

    emit vehicleUpdated();
}

void CustomerService::onDeleteVehicleReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
    {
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
    if (!reply)
        return;
    reply->deleteLater();

    // This handler currently relies on Qt's error flag and expects a JSON array
    // on successful transport.
    if (reply->error() != QNetworkReply::NoError)
    {
        emit errorOccurred(reply->errorString());
        return;
    }

    emit symptomFormsLoaded(QJsonDocument::fromJson(reply->readAll()).array());
}

void CustomerService::onCreateSymptomFormReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
    {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to create symptom form.")));
        return;
    }

    // The create endpoint returns the created form object so callers can render
    // server-assigned fields immediately.
    emit symptomFormCreated(QJsonDocument::fromJson(body).object());
}

void CustomerService::onUpdateSymptomFormReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
    {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to update symptom form.")));
        return;
    }

    emit symptomFormUpdated();
}

void CustomerService::onDeleteSymptomFormReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError)
    {
        emit errorOccurred(reply->errorString());
        return;
    }

    emit symptomFormDeleted();
}

// ── Mechanic Discovery ───────────────────────────────────────────────────────

void CustomerService::searchMechanics(const QString &specialty)
{
    // Build a single endpoint that supports both unfiltered and specialty-filtered
    // queries to keep call sites simple.
    QString url = "/mechanics";
    if (!specialty.isEmpty())
        url += "?specialty=" + specialty;

    QNetworkReply *reply = m_network->get(url);
    connect(reply, &QNetworkReply::finished, this, &CustomerService::onSearchMechanicsReply);
}

void CustomerService::loadFavorites(UserId userId)
{
    QNetworkReply *reply = m_network->get(QString("/users/%1/favorites").arg(userId));
    connect(reply, &QNetworkReply::finished, this, &CustomerService::onLoadFavoritesReply);
}

void CustomerService::addFavorite(UserId userId, MechanicId mechanicId)
{
    // Stash the requested mechanic ID because the endpoint returns only an "ok"
    // payload and the success signal needs to identify which row to update.
    m_pendingFavoriteMechanicId = mechanicId;
    QNetworkReply *reply = m_network->post(
        QString("/users/%1/favorites/%2").arg(userId).arg(mechanicId),
        QByteArray{});
    connect(reply, &QNetworkReply::finished, this, &CustomerService::onAddFavoriteReply);
}

void CustomerService::removeFavorite(UserId userId, MechanicId mechanicId)
{
    // Mirror addFavorite: keep context locally so the async completion can emit
    // a mechanic-specific signal.
    m_pendingFavoriteMechanicId = mechanicId;
    QNetworkReply *reply = m_network->deleteResource(
        QString("/users/%1/favorites/%2").arg(userId).arg(mechanicId));
    connect(reply, &QNetworkReply::finished, this, &CustomerService::onRemoveFavoriteReply);
}

void CustomerService::onSearchMechanicsReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError)
    {
        emit errorOccurred(reply->errorString());
        return;
    }

    emit mechanicsLoaded(QJsonDocument::fromJson(reply->readAll()).array());
}

void CustomerService::onLoadFavoritesReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
    {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to load favorite mechanics.")));
        return;
    }

    emit favoritesLoaded(QJsonDocument::fromJson(body).array());
}

void CustomerService::onAddFavoriteReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
    {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to add favorite mechanic.")));
        return;
    }

    emit favoriteAdded(m_pendingFavoriteMechanicId);
    // Reset after emission so stale IDs cannot leak into later unrelated replies.
    m_pendingFavoriteMechanicId = -1;
}

void CustomerService::onRemoveFavoriteReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
    {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to remove favorite mechanic.")));
        return;
    }

    emit favoriteRemoved(m_pendingFavoriteMechanicId);
    m_pendingFavoriteMechanicId = -1;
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
    // Validate ID client-side to avoid making a guaranteed-failing request.
    const qint64 appointmentId = appointment.value("appointmentId").toVariant().toLongLong();
    if (appointmentId <= 0)
    {
        const QString msg = tr("Invalid appointment id.");
        emit appointmentStatusUpdateFailed(msg);
        emit errorOccurred(msg);
        return;
    }

    // Reuse the current appointment payload and override status so optional
    // fields already present (such as note/scheduledAt) can still flow through.
    QJsonObject payload = appointment;
    payload["status"] = nextStatus;

    // Cache the requested status so success handling does not depend on response
    // body shape.
    m_pendingAppointmentStatus = nextStatus;
    QNetworkReply *reply = m_network->patch(
        QString("/appointments/%1/status").arg(appointmentId),
        QJsonDocument(payload).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, &CustomerService::onUpdateAppointmentStatusReply);
}

void CustomerService::onLoadAppointmentsReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    // This path currently treats transport success as success and parses the
    // endpoint response directly as an array.
    if (reply->error() != QNetworkReply::NoError)
    {
        emit errorOccurred(reply->errorString());
        return;
    }

    emit appointmentsLoaded(QJsonDocument::fromJson(reply->readAll()).array());
}

void CustomerService::onBookAppointmentReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
    {
        emit errorOccurred(NetworkUtils::extractErrorMessage(body, tr("Failed to book appointment.")));
        return;
    }

    // The booking endpoint returns the created appointment payload so callers can
    // update UI state without an immediate follow-up fetch.
    emit appointmentBooked(QJsonDocument::fromJson(body).object());
}

void CustomerService::onUpdateAppointmentStatusReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
    {
        // Emit both scoped and global service errors so pages listening to either
        // signal can react consistently.
        const QString msg = NetworkUtils::extractErrorMessage(body, tr("Failed to update appointment status."));
        emit appointmentStatusUpdateFailed(msg);
        emit errorOccurred(msg);
        return;
    }

    emit appointmentStatusUpdated(m_pendingAppointmentStatus);
}
