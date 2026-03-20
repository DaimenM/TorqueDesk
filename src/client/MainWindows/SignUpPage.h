#ifndef SIGNUPPAGE_H
#define SIGNUPPAGE_H

#pragma once
#include <QWidget>
#include <QCheckBox>
/**
 * @file SignUpPage.h
 * @brief Registration form — name, email, role selector, password fields,
 *        mechanic details, and customer vehicle details.
 */

#pragma once

#include <QWidget>
#include <QCheckBox>
#include <QPushButton>
#include <QComboBox>

class QLineEdit;
class QLabel;
class QFrame;
class QSpinBox;

// ── Data transferred from the form to MainWindow ──────────────────────────

struct SignUpData {
    // Common
    QString fname, lname, email, phone;
    QString userType;
    QString password, confirmPassword;

    // Mechanic-only (MechanicCreate)
    QString shopName, hourlyRate, specialties;

    // Customer-only vehicle (VehicleCreate)
    QString vin, make, model;
    int     year    = 0;
    int     mileage = 0;
};

// ─────────────────────────────────────────────────────────────────────────

class SignUpPage : public QWidget {

    Q_OBJECT

public:
    explicit SignUpPage(QWidget *parent = nullptr);
    ~SignUpPage();

    void setErrorMessage(const QString &message);
    void clearForm();

signals:
    void signUpSubmitted(const SignUpData &data);
    void backRequested();

private slots:
    void onUserTypeChanged(int idx);

private:
    // ── Common fields ─────────────────────────────────────────────────────
    QLabel    *m_titleLabel          = nullptr;
    QLabel    *m_errorLabel          = nullptr;
    QLineEdit *m_fnameEdit           = nullptr;
    QLineEdit *m_lnameEdit           = nullptr;
    QLineEdit *m_emailEdit           = nullptr;
    QLineEdit *m_phoneEdit           = nullptr;
    QComboBox *m_userType            = nullptr;
    QLineEdit *m_passwordEdit        = nullptr;
    QLineEdit *m_confirmPasswordEdit = nullptr;
    QCheckBox *m_privacyAgreement    = nullptr;

    // ── Mechanic-only section (MechanicCreate) ────────────────────────────
    QWidget   *m_mechanicSection = nullptr;
    QLineEdit *m_shopNameEdit    = nullptr;
    QLineEdit *m_hourlyRateEdit  = nullptr;
    QLineEdit *m_specialtiesEdit = nullptr;

    // ── Customer-only section (VehicleCreate) ─────────────────────────────
    QWidget   *m_vehicleSection  = nullptr;
    QLineEdit *m_vinEdit         = nullptr;
    QLineEdit *m_makeEdit        = nullptr;
    QLineEdit *m_modelEdit       = nullptr;
    QSpinBox  *m_yearSpin        = nullptr;
    QSpinBox  *m_mileageSpin     = nullptr;

    QPushButton *signUpButton = nullptr;
    QPushButton *backButton   = nullptr;
};

#endif