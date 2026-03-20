/**
 * @file SignUpPage.cpp
 * @brief SignUpPage layout, form wiring, and error display.
 *
 * Common        → CustomerCreate { fullName, email, phone, password }
 * Mechanic-only → MechanicCreate { shopName, hourlyRate, specialties }
 * Customer-only → VehicleCreate  { vin, make, model, year, mileage }
 */

#include "SignUpPage.h"

#include <QVBoxLayout>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QComboBox>
#include <QFrame>
#include <QSpinBox>

SignUpPage::SignUpPage(QWidget *parent) : QWidget(parent)
{
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setAlignment(Qt::AlignTop);
    mainLayout->setContentsMargins(40, 40, 40, 40);
    mainLayout->setSpacing(16);

    // ── Title ─────────────────────────────────────────────────────────────
    m_titleLabel = new QLabel(tr("Create a TorqueDesk Account"), this);
    QFont titleFont = m_titleLabel->font();
    titleFont.setPointSize(20);
    titleFont.setBold(true);
    m_titleLabel->setFont(titleFont);

    // ── Error label ────────────────────────────────────────────────────────
    m_errorLabel = new QLabel(this);
    m_errorLabel->setStyleSheet("color: red;");
    m_errorLabel->setVisible(false);
    m_errorLabel->setWordWrap(true);

    // ── Common inputs ──────────────────────────────────────────────────────
    m_fnameEdit = new QLineEdit(this);
    m_fnameEdit->setPlaceholderText(tr("Please enter your first name"));

    m_lnameEdit = new QLineEdit(this);
    m_lnameEdit->setPlaceholderText(tr("Please enter your last name"));

    m_emailEdit = new QLineEdit(this);
    m_emailEdit->setPlaceholderText(tr("Please enter your email"));

    m_phoneEdit = new QLineEdit(this);
    m_phoneEdit->setPlaceholderText(tr("Please enter your phone number"));

    m_userType = new QComboBox(this);
    m_userType->addItem(tr("Customer"), QVariant("customer"));
    m_userType->addItem(tr("Mechanic"), QVariant("mechanic"));

    m_passwordEdit = new QLineEdit(this);
    m_passwordEdit->setEchoMode(QLineEdit::Password);
    m_passwordEdit->setPlaceholderText(tr("Please create your password"));

    m_confirmPasswordEdit = new QLineEdit(this);
    m_confirmPasswordEdit->setEchoMode(QLineEdit::Password);
    m_confirmPasswordEdit->setPlaceholderText(tr("Please confirm your password"));

    m_privacyAgreement = new QCheckBox(this);
    m_privacyAgreement->setTristate(false);
    m_privacyAgreement->setCheckState(Qt::Unchecked);

    auto *formLayout = new QFormLayout();
    formLayout->addRow(tr("First Name"),             m_fnameEdit);
    formLayout->addRow(tr("Last Name"),              m_lnameEdit);
    formLayout->addRow(tr("Email"),                  m_emailEdit);
    formLayout->addRow(tr("Phone number"),           m_phoneEdit);
    formLayout->addRow(tr("Select type of account"), m_userType);
    formLayout->addRow(tr("Password"),               m_passwordEdit);
    formLayout->addRow(tr("Confirm Password"),       m_confirmPasswordEdit);
    formLayout->addRow(tr("Accept user agreement"),  m_privacyAgreement);

    // ── Mechanic-only section ──────────────────────────────────────────────
    m_mechanicSection = new QWidget(this);
    auto *mechanicLayout = new QVBoxLayout(m_mechanicSection);
    mechanicLayout->setContentsMargins(0, 0, 0, 0);
    mechanicLayout->setSpacing(10);

    auto *mechSep = new QFrame(m_mechanicSection);
    mechSep->setFrameShape(QFrame::HLine);
    mechSep->setFrameShadow(QFrame::Sunken);
    mechanicLayout->addWidget(mechSep);

    auto *mechTitle = new QLabel(tr("Mechanic Details"), m_mechanicSection);
    QFont mf = mechTitle->font();
    mf.setBold(true);
    mechTitle->setFont(mf);
    mechanicLayout->addWidget(mechTitle);

    auto *mechForm = new QFormLayout();

    m_shopNameEdit = new QLineEdit(m_mechanicSection);
    m_shopNameEdit->setPlaceholderText(tr("Enter the name of your shop"));

    m_hourlyRateEdit = new QLineEdit(m_mechanicSection);
    m_hourlyRateEdit->setPlaceholderText(tr("e.g. 75.00"));

    m_specialtiesEdit = new QLineEdit(m_mechanicSection);
    m_specialtiesEdit->setPlaceholderText(tr("e.g. Brakes, Engine, Electrical"));

    mechForm->addRow(tr("Shop name"),                     m_shopNameEdit);
    mechForm->addRow(tr("Hourly rate ($)"),               m_hourlyRateEdit);
    mechForm->addRow(tr("Specialties (comma-separated)"), m_specialtiesEdit);
    mechanicLayout->addLayout(mechForm);
    m_mechanicSection->setVisible(false);

    // ── Customer vehicle section ───────────────────────────────────────────
    m_vehicleSection = new QWidget(this);
    auto *vehicleLayout = new QVBoxLayout(m_vehicleSection);
    vehicleLayout->setContentsMargins(0, 0, 0, 0);
    vehicleLayout->setSpacing(10);

    auto *vehSep = new QFrame(m_vehicleSection);
    vehSep->setFrameShape(QFrame::HLine);
    vehSep->setFrameShadow(QFrame::Sunken);
    vehicleLayout->addWidget(vehSep);

    auto *vehTitle = new QLabel(tr("Your Vehicle"), m_vehicleSection);
    QFont vf = vehTitle->font();
    vf.setBold(true);
    vehTitle->setFont(vf);
    vehicleLayout->addWidget(vehTitle);

    auto *vehForm = new QFormLayout();

    m_vinEdit = new QLineEdit(m_vehicleSection);
    m_vinEdit->setPlaceholderText(tr("17-character VIN"));
    m_vinEdit->setMaxLength(17);

    m_makeEdit = new QLineEdit(m_vehicleSection);
    m_makeEdit->setPlaceholderText(tr("e.g. Toyota"));

    m_modelEdit = new QLineEdit(m_vehicleSection);
    m_modelEdit->setPlaceholderText(tr("e.g. Camry"));

    m_yearSpin = new QSpinBox(m_vehicleSection);
    m_yearSpin->setRange(1900, 2100);
    m_yearSpin->setValue(2020);

    m_mileageSpin = new QSpinBox(m_vehicleSection);
    m_mileageSpin->setRange(0, 9999999);
    m_mileageSpin->setSuffix(tr(" km"));

    vehForm->addRow(tr("VIN"),     m_vinEdit);
    vehForm->addRow(tr("Make"),    m_makeEdit);
    vehForm->addRow(tr("Model"),   m_modelEdit);
    vehForm->addRow(tr("Year"),    m_yearSpin);
    vehForm->addRow(tr("Mileage"), m_mileageSpin);
    vehicleLayout->addLayout(vehForm);
    m_vehicleSection->setVisible(true); // customers are selected by default

    // ── Buttons ────────────────────────────────────────────────────────────
    signUpButton = new QPushButton(tr("Sign Up"), this);
    backButton   = new QPushButton(tr("Back"),    this);

    auto *buttonsLayout = new QHBoxLayout();
    buttonsLayout->addWidget(backButton);
    buttonsLayout->addStretch();
    buttonsLayout->addWidget(signUpButton);

    // ── Assemble ───────────────────────────────────────────────────────────
    mainLayout->addWidget(m_titleLabel);
    mainLayout->addSpacing(8);
    mainLayout->addWidget(m_errorLabel);
    mainLayout->addLayout(formLayout);
    mainLayout->addWidget(m_mechanicSection);
    mainLayout->addWidget(m_vehicleSection);
    mainLayout->addStretch();
    mainLayout->addLayout(buttonsLayout);

    // ── Connections ────────────────────────────────────────────────────────
    connect(m_userType, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &SignUpPage::onUserTypeChanged);

    connect(signUpButton, &QPushButton::clicked, this, [this]() {
        if (!m_privacyAgreement->isChecked()) {
            setErrorMessage(tr("You must accept the user agreement to sign up."));
            return;
        }
        SignUpData data;
        data.fname           = m_fnameEdit->text();
        data.lname           = m_lnameEdit->text();
        data.email           = m_emailEdit->text();
        data.phone           = m_phoneEdit->text();
        data.userType        = m_userType->currentData().toString();
        data.password        = m_passwordEdit->text();
        data.confirmPassword = m_confirmPasswordEdit->text();
        // Mechanic fields
        data.shopName        = m_shopNameEdit->text();
        data.hourlyRate      = m_hourlyRateEdit->text();
        data.specialties     = m_specialtiesEdit->text();
        // Vehicle fields
        data.vin     = m_vinEdit->text();
        data.make    = m_makeEdit->text();
        data.model   = m_modelEdit->text();
        data.year    = m_yearSpin->value();
        data.mileage = m_mileageSpin->value();
        emit signUpSubmitted(data);
    });

    connect(backButton, &QPushButton::clicked, this, [this]() {
        clearForm();
        emit backRequested();
    });
}

SignUpPage::~SignUpPage() = default;

void SignUpPage::onUserTypeChanged(int /*idx*/)
{
    const bool isMechanic = (m_userType->currentData().toString() == "mechanic");
    m_mechanicSection->setVisible(isMechanic);
    m_vehicleSection->setVisible(!isMechanic);
}

void SignUpPage::setErrorMessage(const QString &message)
{
    if (message.isEmpty()) {
        m_errorLabel->clear();
        m_errorLabel->setVisible(false);
    } else {
        m_errorLabel->setText(message);
        m_errorLabel->setVisible(true);
    }
}

void SignUpPage::clearForm()
{
    m_fnameEdit->clear();
    m_lnameEdit->clear();
    m_emailEdit->clear();
    m_phoneEdit->clear();
    m_passwordEdit->clear();
    m_confirmPasswordEdit->clear();
    m_shopNameEdit->clear();
    m_hourlyRateEdit->clear();
    m_specialtiesEdit->clear();
    m_vinEdit->clear();
    m_makeEdit->clear();
    m_modelEdit->clear();
    m_yearSpin->setValue(2020);
    m_mileageSpin->setValue(0);
    m_privacyAgreement->setCheckState(Qt::Unchecked);
    m_userType->setCurrentIndex(0);
    m_mechanicSection->setVisible(false);
    m_vehicleSection->setVisible(true);
    setErrorMessage(QString());
}