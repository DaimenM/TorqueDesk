#include "EditProfilePage.h"
#include "../api/TorqueNetworkManager.h"
 
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QLineEdit>
#include <QTextEdit>
#include <QLabel>
#include <QPushButton>
#include <QFont>
#include <QFrame>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
 
EditProfilePage::EditProfilePage(TorqueNetworkManager *network, QWidget *parent)
    : QWidget(parent), m_network(network)
{
    buildUI();
}
 
EditProfilePage::~EditProfilePage() = default;
 
void EditProfilePage::setCurrentUser(UserId userId, UserRole role)
{
    m_userId = userId;
    m_role   = (role == UserRole::MECHANIC) ? "mechanic" : "customer";
}
 
void EditProfilePage::buildUI()
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(40, 30, 40, 30);
    rootLayout->setSpacing(16);
 
    // ── title row ────────────────────────────────────────────────────────────
    auto *titleRow = new QHBoxLayout();
 
    m_backButton = new QPushButton(tr("← Back"), this);
    m_backButton->setFlat(true);
 
    auto *titleLabel = new QLabel(tr("Edit Profile"), this);
    QFont f = titleLabel->font();
    f.setPointSize(f.pointSize() + 6);
    f.setBold(true);
    titleLabel->setFont(f);
 
    titleRow->addWidget(m_backButton);
    titleRow->addStretch();
    titleRow->addWidget(titleLabel);
    titleRow->addStretch();
    rootLayout->addLayout(titleRow);
 
    // ── error / status labels ────────────────────────────────────────────────
    m_errorLabel = new QLabel(this);
    m_errorLabel->setStyleSheet("color: red;");
    m_errorLabel->setVisible(false);
    rootLayout->addWidget(m_errorLabel);
 
    m_statusLabel = new QLabel(this);
    m_statusLabel->setStyleSheet("color: green;");
    m_statusLabel->setVisible(false);
    rootLayout->addWidget(m_statusLabel);
 
    // ── form ─────────────────────────────────────────────────────────────────
    auto *form = new QFormLayout();
    form->setSpacing(10);
 
    m_firstNameEdit = new QLineEdit(this);
    m_firstNameEdit->setPlaceholderText(tr("First name"));
 
    m_lastNameEdit = new QLineEdit(this);
    m_lastNameEdit->setPlaceholderText(tr("Last name"));
 
    m_emailEdit = new QLineEdit(this);
    m_emailEdit->setPlaceholderText(tr("Email address"));
 
    m_phoneEdit = new QLineEdit(this);
    m_phoneEdit->setPlaceholderText(tr("Phone number"));
 
    m_bioEdit = new QTextEdit(this);
    m_bioEdit->setPlaceholderText(tr("Short bio…"));
    m_bioEdit->setFixedHeight(80);
 
    form->addRow(tr("First name"), m_firstNameEdit);
    form->addRow(tr("Last name"),  m_lastNameEdit);
    form->addRow(tr("Email"),      m_emailEdit);
    form->addRow(tr("Phone"),      m_phoneEdit);
    form->addRow(tr("Bio"),        m_bioEdit);
 
    rootLayout->addLayout(form);
 
    // ── mechanic-only section ────────────────────────────────────────────────
    m_mechanicSection = new QWidget(this);
    auto *mechLayout  = new QVBoxLayout(m_mechanicSection);
    mechLayout->setContentsMargins(0, 0, 0, 0);
    mechLayout->setSpacing(10);
 
    auto *mechSep = new QFrame(m_mechanicSection);
    mechSep->setFrameShape(QFrame::HLine);
    mechSep->setFrameShadow(QFrame::Sunken);
    mechLayout->addWidget(mechSep);
 
    auto *mechTitle = new QLabel(tr("Mechanic Details"), m_mechanicSection);
    QFont mf = mechTitle->font();
    mf.setBold(true);
    mechTitle->setFont(mf);
    mechLayout->addWidget(mechTitle);
 
    auto *mechForm = new QFormLayout();
    mechForm->setSpacing(10);
 
    m_tradeEdit = new QLineEdit(m_mechanicSection);
    m_tradeEdit->setPlaceholderText(tr("e.g. Plumber, Electrician"));
 
    m_hourlyRateEdit = new QLineEdit(m_mechanicSection);
    m_hourlyRateEdit->setPlaceholderText(tr("e.g. 75.00"));
 
    mechForm->addRow(tr("Trade / Speciality"), m_tradeEdit);
    mechForm->addRow(tr("Hourly rate ($)"),     m_hourlyRateEdit);
    mechLayout->addLayout(mechForm);
 
    m_mechanicSection->setVisible(false);
    rootLayout->addWidget(m_mechanicSection);
 
    // ── save button ──────────────────────────────────────────────────────────
    rootLayout->addStretch();
 
    m_saveButton = new QPushButton(tr("Save Changes"), this);
    m_saveButton->setMinimumHeight(40);
    rootLayout->addWidget(m_saveButton);
 
    // ── connections ───────────────────────────────────────────────────────────
    connect(m_saveButton, &QPushButton::clicked,
            this, &EditProfilePage::onSaveClicked);
    connect(m_backButton, &QPushButton::clicked, this, [this](){
        clearForm();
        emit backRequested();
    });
}
 
void EditProfilePage::loadProfile()
{
    showError(QString());
    m_statusLabel->setVisible(false);
    setFormEnabled(false);
 
    if (m_userId <= 0) {
        showError(tr("No authenticated user available."));
        setFormEnabled(true);
        return;
    }
 
    QNetworkReply *reply = m_network->get(QString("/users/%1").arg(m_userId));
    connect(reply, &QNetworkReply::finished, this, &EditProfilePage::onLoadReply);
}

void EditProfilePage::clearForm(){
    m_firstNameEdit->clear();
    m_lastNameEdit->clear();
    m_emailEdit->clear();
    m_phoneEdit->clear();
    m_bioEdit->clear();
    m_tradeEdit->clear();
    m_hourlyRateEdit->clear();
    m_errorLabel->setVisible(false);
    m_statusLabel->setVisible(false);
}

void EditProfilePage::onLoadReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();
 
    setFormEnabled(true);
 
    if (reply->error() != QNetworkReply::NoError) {
        showError(tr("Failed to load profile. Please try again."));
        return;
    }
 
    const QJsonObject profile = QJsonDocument::fromJson(reply->readAll()).object();
 
    // Split fullName → first / last
    const QString fullName = profile["fullName"].toString().trimmed();
    const QStringList nameParts = fullName.split(' ', Qt::SkipEmptyParts);
    if (nameParts.isEmpty()) {
        m_firstNameEdit->clear();
        m_lastNameEdit->clear();
    } else if (nameParts.size() == 1) {
        m_firstNameEdit->setText(nameParts.first());
        m_lastNameEdit->clear();
    } else {
        m_firstNameEdit->setText(nameParts.first());
        m_lastNameEdit->setText(nameParts.mid(1).join(' '));
    }
 
    m_emailEdit->setText(profile["email"].toString());
    m_phoneEdit->setText(profile["phone"].toString());
    m_bioEdit->setPlainText(profile["bio"].toString()); // was clear() — never showed bio
 
    const bool isMechanic = (m_role == "mechanic");
    m_mechanicSection->setVisible(isMechanic);
    if (isMechanic) {
        m_tradeEdit->setText(profile["trade"].toString());           // was clear()
        m_hourlyRateEdit->setText(profile["hourlyRate"].toString()); // was clear()
    }
}
 
void EditProfilePage::onSaveClicked()
{
    showError(QString());
    m_statusLabel->setVisible(false);
 
    const QString firstName = m_firstNameEdit->text().trimmed();
    const QString lastName  = m_lastNameEdit->text().trimmed();
    const QString email     = m_emailEdit->text().trimmed();
 
    if (firstName.isEmpty() || lastName.isEmpty() || email.isEmpty()) {
        showError(tr("First name, last name, and email are required."));
        return;
    }
 
    if (m_userId <= 0) {
        showError(tr("No authenticated user available."));
        return;
    }
 
    QJsonObject body;
    body["fullName"] = QString("%1 %2").arg(firstName, lastName).trimmed();
    body["email"]    = email;
    body["phone"]    = m_phoneEdit->text().trimmed();
    body["bio"]      = m_bioEdit->toPlainText().trimmed(); // was missing
 
    const bool isMechanic = (m_role == "mechanic");
    if (isMechanic) {
        body["trade"]      = m_tradeEdit->text().trimmed();
        body["hourlyRate"] = m_hourlyRateEdit->text().trimmed();
    }
 
    const QByteArray payload = QJsonDocument(body).toJson(QJsonDocument::Compact);
 
    setFormEnabled(false);
    QNetworkReply *reply = m_network->patch(QString("/users/%1").arg(m_userId), payload);
    connect(reply, &QNetworkReply::finished, this, &EditProfilePage::onSaveReply);
}
 
void EditProfilePage::onSaveReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();
 
    setFormEnabled(true);
 
    if (reply->error() != QNetworkReply::NoError) {
        const QJsonObject err = QJsonDocument::fromJson(reply->readAll()).object();
        showError(err["message"].toString(tr("Failed to save. Please try again.")));
        return;
    }
 
    m_statusLabel->setText(tr("Profile saved successfully."));
    m_statusLabel->setVisible(true);
    emit saveSucceeded();
}
 
void EditProfilePage::setFormEnabled(bool enabled)
{
    m_firstNameEdit->setEnabled(enabled);
    m_lastNameEdit->setEnabled(enabled);
    m_emailEdit->setEnabled(enabled);
    m_phoneEdit->setEnabled(enabled);
    m_bioEdit->setEnabled(enabled);
    m_tradeEdit->setEnabled(enabled);
    m_hourlyRateEdit->setEnabled(enabled);
    m_saveButton->setEnabled(enabled);
}
 
void EditProfilePage::showError(const QString &message)
{
    if (message.isEmpty()) {
        m_errorLabel->clear();
        m_errorLabel->setVisible(false);
    } else {
        m_errorLabel->setText(message);
        m_errorLabel->setVisible(true);
    }
}
 