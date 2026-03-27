/**
 * @file EditProfilePage.cpp
 *
 * Loads  GET   /users/{id}          → common fields (fullName, email, phone)
 *        GET   /mechanics/{userId}  → mechanic fields (mechanicId == userId)
 *        GET   /users/{id}/vehicles → customer vehicle fields
 *
 * Saves  PATCH /users/{id}          → common fields
 *        PATCH /mechanics/{userId}  → mechanic fields (mechanicId == userId)
 *        PATCH /vehicles/{vehicleId} or POST /users/{id}/vehicles
 */

#include "EditProfilePage.h"
#include "../api/TorqueNetworkManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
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

    // ── Customer vehicle section ──────────────────────────────────────────
    m_vehicleSection = new QWidget(this);
    auto *vehLayout  = new QVBoxLayout(m_vehicleSection);
    vehLayout->setContentsMargins(0, 0, 0, 0);
    vehLayout->setSpacing(10);

    auto *vehSep = new QFrame(m_vehicleSection);
    vehSep->setFrameShape(QFrame::HLine);
    vehSep->setFrameShadow(QFrame::Sunken);
    vehLayout->addWidget(vehSep);

    auto *vehTitle = new QLabel(tr("Your Vehicle"), m_vehicleSection);
    QFont vf = vehTitle->font();
    vf.setBold(true);
    vehTitle->setFont(vf);
    vehLayout->addWidget(vehTitle);

    auto *vehForm = new QFormLayout();
    vehForm->setSpacing(10);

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
    vehLayout->addLayout(vehForm);
    m_vehicleSection->setVisible(false);
    rootLayout->addWidget(m_vehicleSection);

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
    m_vehicleId.clear();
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
    } else {
        QNetworkReply *vReply = m_network->get(QString("/users/%1/vehicles").arg(m_userId));
        connect(vReply, &QNetworkReply::finished, this, &EditProfilePage::onVehicleLoadReply);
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
    m_vinEdit->clear();
    m_makeEdit->clear();
    m_modelEdit->clear();
    m_yearSpin->setValue(2020);
    m_mileageSpin->setValue(0);
    m_vehicleId.clear();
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
    m_vehicleSection->setVisible(!isMechanic);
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

void EditProfilePage::onVehicleLoadReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        showError(extractErrorMessage(body, tr("Failed to load vehicle details.")));
        return;
    }

    const QJsonArray vehicles = QJsonDocument::fromJson(body).array();
    qDebug() << "Vehicle load reply:" << vehicles;
    if (vehicles.isEmpty()) return;

    const QJsonObject v = vehicles.first().toObject();
    // vehicleId field name from VehicleDTO
    m_vehicleId = QString::number(v["vehicleId"].toInt());

    m_vinEdit->setText(v["vin"].toString());
    m_makeEdit->setText(v["make"].toString());
    m_modelEdit->setText(v["model"].toString());
    m_yearSpin->setValue(v["year"].toInt(2020));
    m_mileageSpin->setValue(v["mileage"].toInt(0));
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
    } else if (m_role == "customer") {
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

    // ── Save vehicle fields ───────────────────────────────────────────────
    if (m_role == "customer") {
        QJsonObject vBody;
        vBody["vin"]     = m_vinEdit->text().trimmed();
        vBody["make"]    = m_makeEdit->text().trimmed();
        vBody["model"]   = m_modelEdit->text().trimmed();
        vBody["year"]    = m_yearSpin->value();
        vBody["mileage"] = m_mileageSpin->value();

        const QString endpoint = m_vehicleId.isEmpty()
            ? QString("/users/%1/vehicles").arg(m_userId)
            : QString("/vehicles/%1").arg(m_vehicleId);

        qDebug() << "Saving vehicle body to" << endpoint << ":" << vBody;

        QNetworkReply *vReply = m_vehicleId.isEmpty()
            ? m_network->post(endpoint, QJsonDocument(vBody).toJson(QJsonDocument::Compact))
            : m_network->patch(endpoint, QJsonDocument(vBody).toJson(QJsonDocument::Compact));
        connect(vReply, &QNetworkReply::finished, this, &EditProfilePage::onVehicleSaveReply);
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

void EditProfilePage::onVehicleSaveReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    qDebug() << "Vehicle save response — status:" << status << "body:" << body;

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        m_saveHadError = true;
        showError(extractErrorMessage(body, tr("Profile saved, but vehicle update failed.")));
        finalizeSaveReply();
        return;
    }

    // Store new vehicleId if we just POSTed a new vehicle
    const QJsonObject v = QJsonDocument::fromJson(body).object();
    const int newId = v["vehicleId"].toInt();
    if (newId > 0)
        m_vehicleId = QString::number(newId);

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
    m_vinEdit->setEnabled(enabled);
    m_makeEdit->setEnabled(enabled);
    m_modelEdit->setEnabled(enabled);
    m_yearSpin->setEnabled(enabled);
    m_mileageSpin->setEnabled(enabled);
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