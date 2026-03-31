/**
 * @file EditProfilePage.cpp
 *
 * Loads  GET   /users/{id}          → common fields (fullName, email, phone)
 *        GET   /mechanics/{userId}  → mechanic fields (mechanicId == userId)
 *
 * Saves  PATCH /users/{id}          → common fields
 *        PATCH /mechanics/{userId}  → mechanic fields (mechanicId == userId)
 */

#include "EditProfilePage.h"
#include "../api/TorqueNetworkManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QFont>
#include <QFrame>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDebug>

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

// ── UI construction ───────────────────────────────────────────────────────

void EditProfilePage::buildUI()
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(40, 30, 40, 30);
    rootLayout->setSpacing(16);

    // Title row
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

    // Status labels
    m_errorLabel = new QLabel(this);
    m_errorLabel->setStyleSheet("color: red;");
    m_errorLabel->setVisible(false);
    rootLayout->addWidget(m_errorLabel);

    m_statusLabel = new QLabel(this);
    m_statusLabel->setStyleSheet("color: green;");
    m_statusLabel->setVisible(false);
    rootLayout->addWidget(m_statusLabel);

    // ── Common form ───────────────────────────────────────────────────────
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

    form->addRow(tr("First name"), m_firstNameEdit);
    form->addRow(tr("Last name"),  m_lastNameEdit);
    form->addRow(tr("Email"),      m_emailEdit);
    form->addRow(tr("Phone"),      m_phoneEdit);
    rootLayout->addLayout(form);

    // ── Mechanic-only section ─────────────────────────────────────────────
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

    m_shopNameEdit = new QLineEdit(m_mechanicSection);
    m_shopNameEdit->setPlaceholderText(tr("Shop or business name"));

    m_hourlyRateEdit = new QLineEdit(m_mechanicSection);
    m_hourlyRateEdit->setPlaceholderText(tr("e.g. 75.00"));

    m_specialtiesEdit = new QLineEdit(m_mechanicSection);
    m_specialtiesEdit->setPlaceholderText(tr("e.g. Brakes, Engine, Electrical"));

    mechForm->addRow(tr("Shop name"),                     m_shopNameEdit);
    mechForm->addRow(tr("Hourly rate ($)"),               m_hourlyRateEdit);
    mechForm->addRow(tr("Specialties (comma-separated)"), m_specialtiesEdit);
    mechLayout->addLayout(mechForm);
    m_mechanicSection->setVisible(false);
    rootLayout->addWidget(m_mechanicSection);

    // Save button
    rootLayout->addStretch();
    m_saveButton = new QPushButton(tr("Save Changes"), this);
    m_saveButton->setMinimumHeight(40);
    rootLayout->addWidget(m_saveButton);

    connect(m_saveButton, &QPushButton::clicked, this, &EditProfilePage::onSaveClicked);
    connect(m_backButton, &QPushButton::clicked, this, [this]() {
        clearForm();
        emit backRequested();
    });
}

// ── public ────────────────────────────────────────────────────────────────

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

    // Common user fields
    QNetworkReply *reply = m_network->get(QString("/users/%1").arg(m_userId));
    connect(reply, &QNetworkReply::finished, this, &EditProfilePage::onLoadReply);

    if (m_role == "mechanic") {
        // mechanicId == userId in this backend
        QNetworkReply *mReply = m_network->get(QString("/mechanics/%1").arg(m_userId));
        connect(mReply, &QNetworkReply::finished, this, &EditProfilePage::onMechanicLoadReply);
    }
}

void EditProfilePage::clearForm()
{
    m_firstNameEdit->clear();
    m_lastNameEdit->clear();
    m_emailEdit->clear();
    m_phoneEdit->clear();
    m_shopNameEdit->clear();
    m_hourlyRateEdit->clear();
    m_specialtiesEdit->clear();
    m_errorLabel->setVisible(false);
    m_statusLabel->setVisible(false);
}

// ── private slots ─────────────────────────────────────────────────────────

void EditProfilePage::onLoadReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    setFormEnabled(true);

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        showError(extractErrorMessage(body, tr("Failed to load profile. Please try again.")));
        return;
    }

    const QJsonObject p = QJsonDocument::fromJson(body).object();
    qDebug() << "User load reply:" << p;

    const QString fullName = p["fullName"].toString().trimmed();
    const QStringList parts = fullName.split(' ', Qt::SkipEmptyParts);
    if (parts.isEmpty()) {
        m_firstNameEdit->clear();
        m_lastNameEdit->clear();
    } else if (parts.size() == 1) {
        m_firstNameEdit->setText(parts.first());
        m_lastNameEdit->clear();
    } else {
        m_firstNameEdit->setText(parts.first());
        m_lastNameEdit->setText(parts.mid(1).join(' '));
    }

    m_emailEdit->setText(p["email"].toString());
    m_phoneEdit->setText(p["phone"].toString());

    const bool isMechanic = (m_role == "mechanic");
    m_mechanicSection->setVisible(isMechanic);
}

void EditProfilePage::onMechanicLoadReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    qDebug() << "Mechanic load reply — status:" << status << "body:" << body;

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        showError(extractErrorMessage(body, tr("Failed to load mechanic details.")));
        return;
    }

    const QJsonObject m = QJsonDocument::fromJson(body).object();

    m_shopNameEdit->setText(m["shopName"].toString());

    // hourlyRate comes as a number from MechanicDTO
    const double rate = m["hourlyRate"].toDouble();
    m_hourlyRateEdit->setText(rate > 0 ? QString::number(rate, 'f', 2) : QString());

    // specialties is a JSON array
    const QJsonArray specs = m["specialties"].toArray();
    QStringList specList;
    for (const QJsonValue &v : specs)
        specList << v.toString();
    m_specialtiesEdit->setText(specList.join(", "));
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

    m_pendingSaveReplies = 1;
    if (m_role == "mechanic") {
        ++m_pendingSaveReplies;
    }
    m_saveHadError = false;
    m_saveInProgress = true;

    setFormEnabled(false);

    // ── Save common user fields ───────────────────────────────────────────
    QJsonObject userBody;
    userBody["fullName"] = QString("%1 %2").arg(firstName, lastName).trimmed();
    userBody["email"]    = email;
    userBody["phone"]    = m_phoneEdit->text().trimmed();

    qDebug() << "Saving user body:" << userBody;

    QNetworkReply *reply = m_network->patch(
        QString("/users/%1").arg(m_userId),
        QJsonDocument(userBody).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, &EditProfilePage::onSaveReply);

    // ── Save mechanic fields → PATCH /mechanics/{userId} ─────────────────
    if (m_role == "mechanic") {
        QJsonObject mechBody;
        mechBody["shopName"]   = m_shopNameEdit->text().trimmed();
        mechBody["hourlyRate"] = m_hourlyRateEdit->text().trimmed().toDouble();

        QJsonArray specArray;
        for (const QString &s : m_specialtiesEdit->text().split(',', Qt::SkipEmptyParts))
            specArray.append(s.trimmed());
        mechBody["specialties"] = specArray;

        qDebug() << "Saving mechanic body to /mechanics/" << m_userId << ":" << mechBody;

        QNetworkReply *mReply = m_network->put(
            QString("/mechanics/%1").arg(m_userId),
            QJsonDocument(mechBody).toJson(QJsonDocument::Compact));
        connect(mReply, &QNetworkReply::finished, this, &EditProfilePage::onMechanicSaveReply);
    }

}

void EditProfilePage::onSaveReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    qDebug() << "User save response — status:" << status << "body:" << body;

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        m_saveHadError = true;
        showError(extractErrorMessage(body, tr("Failed to save. Please try again.")));
    }

    finalizeSaveReply();
}

void EditProfilePage::onMechanicSaveReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    qDebug() << "Mechanic save response — status:" << status << "body:" << body;

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        m_saveHadError = true;
        showError(extractErrorMessage(body, tr("Failed to save mechanic details.")));
    }

    finalizeSaveReply();
}

// ── private helpers ───────────────────────────────────────────────────────

void EditProfilePage::setFormEnabled(bool enabled)
{
    m_firstNameEdit->setEnabled(enabled);
    m_lastNameEdit->setEnabled(enabled);
    m_emailEdit->setEnabled(enabled);
    m_phoneEdit->setEnabled(enabled);
    m_shopNameEdit->setEnabled(enabled);
    m_hourlyRateEdit->setEnabled(enabled);
    m_specialtiesEdit->setEnabled(enabled);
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

void EditProfilePage::finalizeSaveReply()
{
    if (!m_saveInProgress) {
        return;
    }

    if (m_pendingSaveReplies > 0) {
        --m_pendingSaveReplies;
    }
    if (m_pendingSaveReplies > 0) {
        return;
    }

    m_saveInProgress = false;
    setFormEnabled(true);

    if (m_saveHadError) {
        m_statusLabel->setVisible(false);
        return;
    }

    m_statusLabel->setText(tr("Profile saved successfully."));
    m_statusLabel->setVisible(true);
    emit saveSucceeded();
}

QString EditProfilePage::extractErrorMessage(const QByteArray &body, const QString &fallback) const
{
    if (body.isEmpty()) {
        return fallback;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(body);
    if (doc.isObject()) {
        const QJsonObject obj = doc.object();
        const QString message = obj.value("error").toString(
            obj.value("message").toString(
                obj.value("detail").toString()));
        if (!message.trimmed().isEmpty()) {
            return message;
        }
    }

    const QString plain = QString::fromUtf8(body).trimmed();
    if (!plain.isEmpty() && !plain.startsWith('<')) {
        return plain;
    }

    return fallback;
}