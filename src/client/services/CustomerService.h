#pragma once

#include <QObject>
#include <QString>
#include <QJsonArray>
#include <QJsonObject>

#include "../api/TorqueNetworkManager.h"
#include "torquedesk/Types.h"

class CustomerService : public QObject
{
    Q_OBJECT

public:
    explicit CustomerService(TorqueNetworkManager *network, QObject *parent = nullptr);

    // ---- Vehicles ----

    void loadVehicles(UserId userId);
    void addVehicle(UserId userId, const QJsonObject &body);
    void updateVehicle(VehicleId vehicleId, const QJsonObject &body);
    void deleteVehicle(VehicleId vehicleId);

    // ---- Symptom Forms ----

    void loadSymptomForms(UserId userId);
    void createSymptomForm(VehicleId vehicleId, const QJsonObject &body);
    void updateSymptomForm(SymptomFormId formId, const QJsonObject &body);
    void deleteSymptomForm(SymptomFormId formId);

    // ---- Mechanic Discovery ----

    void searchMechanics(const QString &specialty = {});

    // ---- Appointments (customer side) ----

    void loadAppointments(UserId userId);
    void bookAppointment(const QJsonObject &body);
    void updateAppointmentStatus(const QJsonObject &appointment, const QString &nextStatus);

signals:
    // Vehicles
    void vehiclesLoaded(const QJsonArray &vehicles);
    void vehicleAdded();
    void vehicleUpdated();
    void vehicleDeleted();

    // Symptom Forms
    void symptomFormsLoaded(const QJsonArray &forms);
    void symptomFormCreated(const QJsonObject &form);
    void symptomFormUpdated();
    void symptomFormDeleted();

    // Mechanic Discovery
    void mechanicsLoaded(const QJsonArray &mechanics);

    // Appointments
    void appointmentsLoaded(const QJsonArray &appointments);
    void appointmentBooked(const QJsonObject &appointment);
    void appointmentStatusUpdated(const QString &nextStatus);
    void appointmentStatusUpdateFailed(const QString &message);

    // Error
    void errorOccurred(const QString &message);

private slots:
    void onLoadVehiclesReply();
    void onAddVehicleReply();
    void onUpdateVehicleReply();
    void onDeleteVehicleReply();

    void onLoadSymptomFormsReply();
    void onCreateSymptomFormReply();
    void onUpdateSymptomFormReply();
    void onDeleteSymptomFormReply();

    void onSearchMechanicsReply();

    void onLoadAppointmentsReply();
    void onBookAppointmentReply();
    void onUpdateAppointmentStatusReply();

private:
    TorqueNetworkManager *m_network;
    QString m_pendingAppointmentStatus;
};
