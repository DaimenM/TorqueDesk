/**
 * @file CustomerService.h
 * @brief Interface for CustomerService — defines customer-facing operations for profiles, vehicles, symptom forms, mechanic discovery, appointments, and reviews.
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
 * @brief Client-side service for customer operations.
 *
 * @details CustomerService provides methods to manage customer profiles, vehicles, symptom forms, discover mechanics, handle appointments, and submit reviews by communicating with the backend API through TorqueNetworkManager. It emits signals when operations complete successfully or when errors occur, allowing UI components to react accordingly.
 *
 */
class CustomerService : public QObject
{
    Q_OBJECT

public:
    explicit CustomerService(TorqueNetworkManager *network, QObject *parent = nullptr);

    // ---- Vehicles ----

    /**
     * @brief Load the list of vehicles owned by a customer.
     *
     * @details Initiates an API call to fetch the customer's vehicles. On success, emits vehiclesLoaded with the retrieved data; on failure, emits errorOccurred with an error message.
     *
     * @param userId The identifier of the customer whose vehicles are being loaded.
     * @return None.
     */
    void loadVehicles(UserId userId);

    /**
     * @brief Add a new vehicle to the customer's profile.
     *
     * @details Initiates an API call to create a new vehicle record for the customer. The body should contain the necessary vehicle information as expected by the backend. On success, emits vehicleAdded; on failure, emits errorOccurred with an error message.
     *
     * @param userId The identifier of the customer adding the vehicle.
     * @param body A QJsonObject containing the vehicle details to be added.
     * @return None.
     */
    void addVehicle(UserId userId, const QJsonObject &body);

    /**
     * @brief Update an existing vehicle's information.
     *
     * @details Initiates an API call to update the specified vehicle record. The body should contain the fields to be updated as expected by the backend. On success, emits vehicleUpdated; on failure, emits errorOccurred with an error message.
     *
     * @param vehicleId The identifier of the vehicle to be updated.
     * @param body A QJsonObject containing the updated vehicle details.
     * @return None.
     */
    void updateVehicle(VehicleId vehicleId, const QJsonObject &body);

    /**
     * @brief Delete a vehicle from the customer's profile.
     *
     * @details Initiates an API call to delete the specified vehicle record. On success, emits vehicleDeleted; on failure, emits errorOccurred with an error message.
     *
     * @param vehicleId The identifier of the vehicle to be deleted.
     * @return None.
     */
    void deleteVehicle(VehicleId vehicleId);

    // ---- Symptom Forms ----

    /**
     * @brief Load all symptom forms submitted by a customer.
     *
     * @details Initiates an API call to fetch the customer's symptom forms. On success, emits symptomFormsLoaded with the retrieved data; on failure, emits errorOccurred with an error message.
     *
     * @param userId The identifier of the customer whose symptom forms are being loaded.
     * @return None.
     */
    void loadSymptomForms(UserId userId);

    /**
     * @brief Create a new symptom form for a customer's vehicle.
     *
     * @details Initiates an API call to create a new symptom form associated with the specified vehicle. The body should contain the necessary symptom form information as expected by the backend. On success, emits symptomFormCreated with the created form data; on failure, emits errorOccurred with an error message.
     *
     * @param vehicleId The identifier of the vehicle for which the symptom form is being created.
     * @param body A QJsonObject containing the symptom form details to be created.
     * @return None.
     */
    void createSymptomForm(VehicleId vehicleId, const QJsonObject &body);

    /**
     * @brief Update an existing symptom form's information.
     *
     * @details Initiates an API call to update the specified symptom form record. The body should contain the fields to be updated as expected by the backend. On success, emits symptomFormUpdated; on failure, emits errorOccurred with an error message.
     *
     * @param formId The identifier of the symptom form to be updated.
     * @param body A QJsonObject containing the updated symptom form details.
     * @return None.
     */
    void updateSymptomForm(SymptomFormId formId, const QJsonObject &body);

    /**
     * @brief Delete a symptom form from the customer's profile.
     *
     * @details Initiates an API call to delete the specified symptom form record. On success, emits symptomFormDeleted; on failure, emits errorOccurred with an error message.
     *
     * @param formId The identifier of the symptom form to be deleted.
     * @return None.
     */
    void deleteSymptomForm(SymptomFormId formId);

    // ---- Mechanic Discovery ----

    /**
     * @brief Search for mechanics based on an optional specialty filter.
     *
     * @details Initiates an API call to fetch mechanics that match the specified specialty. If the specialty parameter is empty, all mechanics will be returned. On success, emits mechanicsLoaded with the retrieved data; on failure, emits errorOccurred with an error message.
     *
     * @param specialty An optional string to filter mechanics by their specialty.
     * @return None.
     */
    void searchMechanics(const QString &specialty = {});

    /**
     * @brief Load the customer's favorite mechanics.
     *
     * @details Initiates an API call to fetch the list of mechanics that the customer has marked as favorites. On success, emits favoritesLoaded with the retrieved data; on failure, emits errorOccurred with an error message.
     *
     * @param userId The identifier of the customer whose favorite mechanics are being loaded.
     * @return None.
     */
    void loadFavorites(UserId userId);

    /**
     * @brief Add a mechanic to the customer's favorites.
     *
     * @details Initiates an API call to add the specified mechanic to the customer's list of favorites. On success, emits favoriteAdded with the mechanic's identifier; on failure, emits errorOccurred with an error message.
     *
     * @param userId The identifier of the customer adding the favorite.
     * @param mechanicId The identifier of the mechanic to be added to favorites.
     * @return None.
     */
    void addFavorite(UserId userId, MechanicId mechanicId);

    /**
     * @brief Remove a mechanic from the customer's favorites.
     *
     * @details Initiates an API call to remove the specified mechanic from the customer's list of favorites. On success, emits favoriteRemoved with the mechanic's identifier; on failure, emits errorOccurred with an error message.
     *
     * @param userId The identifier of the customer removing the favorite.
     * @param mechanicId The identifier of the mechanic to be removed from favorites.
     * @return None.
     */
    void removeFavorite(UserId userId, MechanicId mechanicId);

    // ---- Appointments (customer side) ----

    /**
     * @brief Load all appointments associated with a customer.
     *
     * @details Initiates an API call to fetch the customer's appointments. On success, emits appointmentsLoaded with the retrieved data; on failure, emits errorOccurred with an error message.
     *
     * @param userId The identifier of the customer whose appointments are being loaded.
     * @return None.
     */
    void loadAppointments(UserId userId);

    /**
     * @brief Book a new appointment based on the provided details.
     *
     * @details Initiates an API call to create a new appointment using the information provided in the body. The body should contain the necessary appointment details as expected by the backend. On success, emits appointmentBooked with the created appointment data; on failure, emits errorOccurred with an error message.
     *
     * @param body A QJsonObject containing the appointment details to be booked.
     * @return None.
     */
    void bookAppointment(const QJsonObject &body);

    /**
     * @brief Update the status of an existing appointment.
     *
     * @details Initiates an API call to update the status of the specified appointment. The body should contain the necessary information to identify the appointment and the next status. On success, emits appointmentStatusUpdated with the new status; on failure, emits appointmentStatusUpdateFailed with an error message.
     *
     * @param appointment A QJsonObject containing the appointment identifier and details needed for the status update.
     * @param nextStatus A QString representing the next status to which the appointment should be updated.
     * @return None.
     */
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
    void favoritesLoaded(const QJsonArray &favorites);
    void favoriteAdded(MechanicId mechanicId);
    void favoriteRemoved(MechanicId mechanicId);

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
    void onLoadFavoritesReply();
    void onAddFavoriteReply();
    void onRemoveFavoriteReply();

    void onLoadAppointmentsReply();
    void onBookAppointmentReply();
    void onUpdateAppointmentStatusReply();

private:
    TorqueNetworkManager *m_network;
    QString m_pendingAppointmentStatus;
    MechanicId m_pendingFavoriteMechanicId{-1};
};
