//
// Created by Sviatoslav Kolodii on 2026-03-18.
//
#pragma once

#include <QWidget>
#include <QString>
#include "torquedesk/Types.h"

class QLineEdit;
class QLabel;
class QPushButton;
class QSpinBox;
class TorqueNetworkManager;

class EditProfilePage : public QWidget {

    Q_OBJECT

public:
    explicit EditProfilePage(TorqueNetworkManager *network, QWidget *parent = nullptr);
    ~EditProfilePage() override;

    void setCurrentUser(UserId userId, UserRole role);
    void loadProfile();
    void clearForm();

signals:
    void saveSucceeded();
    void backRequested();

private slots:
    void onLoadReply();
    void onSaveReply();
    void onMechanicLoadReply();
    void onMechanicSaveReply();
    void onVehicleLoadReply();
    void onVehicleSaveReply();
    void onSaveClicked();

private:
    void buildUI();
    void setFormEnabled(bool enabled);
    void showError(const QString &message);
    void finalizeSaveReply();
    QString extractErrorMessage(const QByteArray &body, const QString &fallback) const;

    TorqueNetworkManager *m_network = nullptr;
    UserId  m_userId     = -1;
    QString m_role;
    QString m_mechanicId; // real mechanic table ID — needed for PATCH /mechanics/{id}
    QString m_vehicleId;  // real vehicle table ID  — needed for PATCH /vehicles/{id}

    // ── Common fields (CustomerProfileUpdate) ─────────────────────────────
    QLineEdit *m_firstNameEdit = nullptr;
    QLineEdit *m_lastNameEdit  = nullptr;
    QLineEdit *m_emailEdit     = nullptr;
    QLineEdit *m_phoneEdit     = nullptr;

    // ── Mechanic-only section (MechanicUpdateDTO) ─────────────────────────
    QWidget   *m_mechanicSection = nullptr;
    QLineEdit *m_shopNameEdit    = nullptr;
    QLineEdit *m_hourlyRateEdit  = nullptr;
    QLineEdit *m_specialtiesEdit = nullptr;

    // ── Customer-only vehicle section (VehicleDTO) ────────────────────────
    QWidget   *m_vehicleSection = nullptr;
    QLineEdit *m_vinEdit        = nullptr;
    QLineEdit *m_makeEdit       = nullptr;
    QLineEdit *m_modelEdit      = nullptr;
    QSpinBox  *m_yearSpin       = nullptr;
    QSpinBox  *m_mileageSpin    = nullptr;

    // ── Status / action widgets ───────────────────────────────────────────
    QLabel      *m_errorLabel  = nullptr;
    QLabel      *m_statusLabel = nullptr;
    QPushButton *m_saveButton  = nullptr;
    QPushButton *m_backButton  = nullptr;

    int  m_pendingSaveReplies = 0;
    bool m_saveHadError       = false;
    bool m_saveInProgress     = false;
};