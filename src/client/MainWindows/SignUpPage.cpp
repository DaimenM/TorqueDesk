/**
 * @file SignUpPage.cpp
 * @brief SignUpPage layout, form wiring, and error display.
 *
 * Common        → CustomerCreate { fullName, email, phone, password }
 * Mechanic-only → MechanicCreate { shopName, hourlyRate, specialties }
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
    m_phoneEdit->setMaxLength(12);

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
    mainLayout->addStretch();
    mainLayout->addLayout(buttonsLayout);

    // ── Connections ────────────────────────────────────────────────────────
    connect(m_userType, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &SignUpPage::onUserTypeChanged);

    connect(m_phoneEdit, &QLineEdit::textEdited, this, [this](const QString &editedText) {
        QString digits;
        digits.reserve(10);
        for (const QChar ch : editedText) {
            if (ch.isDigit()) {
                digits.append(ch);
                if (digits.size() == 10) {
                    break;
                }
            }
        }

        QString formatted;
        formatted.reserve(12);
        for (int i = 0; i < digits.size(); ++i) {
            if (i == 3 || i == 6) {
                formatted.append('-');
            }
            formatted.append(digits.at(i));
        }

        if (formatted != m_phoneEdit->text()) {
            m_phoneEdit->setText(formatted);
            m_phoneEdit->setCursorPosition(formatted.size());
        }
    });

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
    m_privacyAgreement->setCheckState(Qt::Unchecked);
    m_userType->setCurrentIndex(0);
    m_mechanicSection->setVisible(false);
    setErrorMessage(QString());
}