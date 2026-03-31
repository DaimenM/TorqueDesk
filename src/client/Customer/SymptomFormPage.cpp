#include "SymptomFormPage.h"
#include "../api/TorqueNetworkManager.h"
#include "torquedesk/Json.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QComboBox>
#include <QTextEdit>
#include <QSpinBox>
#include <QPushButton>
#include <QLabel>
#include <QMessageBox>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QGuiApplication>
#include <QScreen>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>

SymptomFormPage::SymptomFormPage(TorqueNetworkManager *nm, QWidget *parent)
    : QWidget(parent), networkManager_(nm)
{
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(40, 40, 40, 40);
    mainLayout->setSpacing(15);

    auto *title = new QLabel(tr("Symptom Form"), this);
    QFont f = title->font();
    f.setPointSize(f.pointSize() + 6);
    f.setBold(true);
    title->setFont(f);
    title->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(title);

    // Vehicle selector
    mainLayout->addWidget(new QLabel(tr("Vehicle:"), this));
    vehicleCombo_ = new QComboBox(this);
    mainLayout->addWidget(vehicleCombo_);

    // Description
    mainLayout->addWidget(new QLabel(tr("Describe the symptoms:"), this));
    descriptionEdit_ = new QTextEdit(this);
    descriptionEdit_->setMaximumHeight(120);
    mainLayout->addWidget(descriptionEdit_);

    // Severity
    auto *sevLayout = new QHBoxLayout();
    sevLayout->addWidget(new QLabel(tr("Severity (1-5):"), this));
    severitySpinner_ = new QSpinBox(this);
    severitySpinner_->setRange(1, 5);
    severitySpinner_->setValue(3);
    sevLayout->addWidget(severitySpinner_);
    sevLayout->addStretch();
    mainLayout->addLayout(sevLayout);

    errorLabel_ = new QLabel(this);
    errorLabel_->setStyleSheet("color: red;");
    errorLabel_->hide();
    mainLayout->addWidget(errorLabel_);

    mainLayout->addStretch();

    // Buttons
    submitBtn_ = new QPushButton(tr("Find Mechanics"), this);
    submitBtn_->setMinimumHeight(40);
    mainLayout->addWidget(submitBtn_);

    backBtn_ = new QPushButton(tr("Back"), this);
    mainLayout->addWidget(backBtn_);

    connect(submitBtn_, &QPushButton::clicked, this, &SymptomFormPage::onSubmit);
    connect(backBtn_, &QPushButton::clicked, this, &SymptomFormPage::backRequested);
}

SymptomFormPage::~SymptomFormPage() = default;

void SymptomFormPage::setUserId(UserId userId) { userId_ = userId; }

void SymptomFormPage::loadPage()
{
    existingFormId_ = -1;
    vehicleCombo_->clear();
    descriptionEdit_->clear();
    severitySpinner_->setValue(3);
    errorLabel_->hide();
    vehicles_.clear();

    loadVehicles();
}

void SymptomFormPage::loadVehicles()
{
    auto *reply = networkManager_->get(
        QString("/users/%1/vehicles").arg(userId_));
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
            return;
        }

        auto doc = QJsonDocument::fromJson(reply->readAll());
        auto arr = doc.array();
        vehicles_.clear();
        vehicleCombo_->clear();
        for (const auto &v : arr) {
            auto obj = v.toObject();
            VehicleDTO dto;
            dto.vehicleId = obj["vehicleId"].toVariant().toLongLong();
            dto.make  = obj["make"].toString().toStdString();
            dto.model = obj["model"].toString().toStdString();
            dto.year  = obj["year"].toInt();
            vehicles_.push_back(dto);
            vehicleCombo_->addItem(
                QString("%1 %2 (%3)")
                    .arg(QString::fromStdString(dto.make))
                    .arg(QString::fromStdString(dto.model))
                    .arg(dto.year),
                QVariant::fromValue(static_cast<qint64>(dto.vehicleId)));
        }

        if (vehicles_.empty()) {
            QMessageBox msg(this);
            msg.setWindowTitle(tr("No Vehicles"));
            msg.setIcon(QMessageBox::Information);
            msg.setText(tr("You don't have any vehicles saved! Add one to your profile to create a symptom form."));

            auto *homeButton = msg.addButton(tr("Home"), QMessageBox::RejectRole);
            auto *addVehicleButton = msg.addButton(tr("Add Vehicle"), QMessageBox::AcceptRole);
            Q_UNUSED(homeButton);

            msg.adjustSize();
            QScreen *screen = QGuiApplication::screenAt(mapToGlobal(rect().center()));
            if (!screen) {
                screen = QGuiApplication::primaryScreen();
            }
            if (screen) {
                const QRect available = screen->availableGeometry();
                const QSize size = msg.sizeHint();
                msg.move(available.center().x() - size.width() / 2,
                         available.center().y() - size.height() / 2);
            }

            msg.exec();

            if (msg.clickedButton() == addVehicleButton) {
                emit addVehicleRequested();
            } else {
                emit backRequested();
            }
            return;
        }

        checkExistingForms();
    });
}

void SymptomFormPage::checkExistingForms()
{
    auto *sympReply = networkManager_->get(
        QString("/users/%1/symptoms").arg(userId_));
    auto *apptReply = networkManager_->get(
        QString("/users/%1/appointments").arg(userId_));

    // Wait for both replies; use a shared counter
    auto *remaining = new int(2);

    auto *symptomForms = new QJsonArray();
    auto *appointments = new QJsonArray();

    auto tryProcess = [this, remaining, symptomForms, appointments]() {
        if (*remaining > 0) return;

        // Collect formIds that are linked to appointments
        QSet<qint64> linkedFormIds;
        for (const auto &a : *appointments) {
            auto formId = a.toObject()["formId"].toVariant().toLongLong();
            if (formId > 0) linkedFormIds.insert(formId);
        }

        // Find first unlinked symptom form
        QJsonObject unlinked;
        for (const auto &s : *symptomForms) {
            auto obj = s.toObject();
            qint64 fid = obj["formId"].toVariant().toLongLong();
            if (!linkedFormIds.contains(fid)) {
                unlinked = obj;
                break;
            }
        }

        delete symptomForms;
        delete appointments;
        delete remaining;

        if (unlinked.isEmpty()) return; // no unlinked form — fresh start

        auto answer = QMessageBox::question(
            this, tr("Existing Form"),
            tr("You have an unfinished symptom form. Continue with it?"),
            QMessageBox::Yes | QMessageBox::No);

        if (answer == QMessageBox::Yes) {
            existingFormId_ = unlinked["formId"].toVariant().toLongLong();
            // Pre-fill fields
            descriptionEdit_->setPlainText(
                unlinked["description"].toString());
            severitySpinner_->setValue(
                unlinked["severity"].toInt(3));
            // Select matching vehicle
            qint64 vid = unlinked["vehicleId"].toVariant().toLongLong();
            for (int i = 0; i < vehicleCombo_->count(); ++i) {
                if (vehicleCombo_->itemData(i).toLongLong() == vid) {
                    vehicleCombo_->setCurrentIndex(i);
                    break;
                }
            }
        } else {
            // Delete the old form
            auto formId = unlinked["formId"].toVariant().toLongLong();
            auto *delReply = networkManager_->deleteResource(
                QString("/symptoms/%1").arg(formId));
            connect(delReply, &QNetworkReply::finished, delReply, &QNetworkReply::deleteLater);
        }
    };

    connect(sympReply, &QNetworkReply::finished, this,
        [sympReply, symptomForms, remaining, tryProcess]() {
            sympReply->deleteLater();
            if (sympReply->error() == QNetworkReply::NoError)
                *symptomForms = QJsonDocument::fromJson(sympReply->readAll()).array();
            --(*remaining);
            tryProcess();
        });

    connect(apptReply, &QNetworkReply::finished, this,
        [apptReply, appointments, remaining, tryProcess]() {
            apptReply->deleteLater();
            if (apptReply->error() == QNetworkReply::NoError)
                *appointments = QJsonDocument::fromJson(apptReply->readAll()).array();
            --(*remaining);
            tryProcess();
        });
}

void SymptomFormPage::onSubmit()
{
    errorLabel_->hide();

    if (vehicleCombo_->count() == 0) {
        errorLabel_->setText(tr("You need to register a vehicle first."));
        errorLabel_->show();
        return;
    }
    QString desc = descriptionEdit_->toPlainText().trimmed();
    if (desc.isEmpty()) {
        errorLabel_->setText(tr("Please describe the symptoms."));
        errorLabel_->show();
        return;
    }

    int severity = severitySpinner_->value();
    qint64 vehicleId = vehicleCombo_->currentData().toLongLong();

    if (existingFormId_ > 0) {
        // PATCH existing form
        QJsonObject body;
        body["description"] = desc;
        body["severity"] = severity;
        auto *reply = networkManager_->patch(
            QString("/symptoms/%1").arg(existingFormId_),
            QJsonDocument(body).toJson());
        connect(reply, &QNetworkReply::finished, this, [this, reply, vehicleId]() {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError) {
                errorLabel_->setText(tr("Failed to update symptom form."));
                errorLabel_->show();
                return;
            }
            emit formReady(existingFormId_, vehicleId);
        });
    } else {
        // POST new form
        QJsonObject body;
        body["customerId"] = static_cast<qint64>(userId_);
        body["vehicleId"] = vehicleId;
        body["description"] = desc;
        body["severity"] = severity;
        auto *reply = networkManager_->post(
            QString("/vehicles/%1/symptoms").arg(vehicleId),
            QJsonDocument(body).toJson());
        connect(reply, &QNetworkReply::finished, this, [this, reply, vehicleId]() {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError) {
                errorLabel_->setText(tr("Failed to create symptom form."));
                errorLabel_->show();
                return;
            }
            auto doc = QJsonDocument::fromJson(reply->readAll());
            qint64 formId = doc.object()["symptomFormId"].toVariant().toLongLong();
            emit formReady(formId, vehicleId);
        });
    }
}
