#include "BookAppointmentPage.h"
#include "../api/TorqueNetworkManager.h"

#include <QVBoxLayout>
#include <QDateTimeEdit>
#include <QTextEdit>
#include <QPushButton>
#include <QLabel>
#include <QMessageBox>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDateTime>

BookAppointmentPage::BookAppointmentPage(TorqueNetworkManager *nm, QWidget *parent)
    : QWidget(parent), networkManager_(nm)
{
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(40, 40, 40, 40);
    mainLayout->setSpacing(15);

    auto *title = new QLabel(tr("Book Appointment"), this);
    QFont f = title->font();
    f.setPointSize(f.pointSize() + 6);
    f.setBold(true);
    title->setFont(f);
    title->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(title);

    // Mechanic info (populated in setContext)
    mechanicInfoLabel_ = new QLabel(this);
    mechanicInfoLabel_->setWordWrap(true);
    mechanicInfoLabel_->setStyleSheet("background: #f0f0f0; padding: 10px; border-radius: 5px;");
    mainLayout->addWidget(mechanicInfoLabel_);

    // Scheduled time
    mainLayout->addWidget(new QLabel(tr("Appointment Date & Time:"), this));
    scheduledAtEdit_ = new QDateTimeEdit(this);
    scheduledAtEdit_->setCalendarPopup(true);
    scheduledAtEdit_->setMinimumDateTime(QDateTime::currentDateTime());
    scheduledAtEdit_->setDateTime(QDateTime::currentDateTime().addDays(1));
    scheduledAtEdit_->setDisplayFormat("yyyy-MM-dd hh:mm AP");
    mainLayout->addWidget(scheduledAtEdit_);

    // Note
    mainLayout->addWidget(new QLabel(tr("Note for mechanic (optional):"), this));
    noteEdit_ = new QTextEdit(this);
    noteEdit_->setMaximumHeight(80);
    mainLayout->addWidget(noteEdit_);

    errorLabel_ = new QLabel(this);
    errorLabel_->setStyleSheet("color: red;");
    errorLabel_->hide();
    mainLayout->addWidget(errorLabel_);

    mainLayout->addStretch();

    // Buttons
    bookBtn_ = new QPushButton(tr("Book Appointment"), this);
    bookBtn_->setMinimumHeight(40);
    mainLayout->addWidget(bookBtn_);

    backBtn_ = new QPushButton(tr("Back"), this);
    mainLayout->addWidget(backBtn_);

    connect(bookBtn_, &QPushButton::clicked, this, &BookAppointmentPage::onBook);
    connect(backBtn_, &QPushButton::clicked, this, &BookAppointmentPage::backRequested);
}

BookAppointmentPage::~BookAppointmentPage() = default;

void BookAppointmentPage::setContext(UserId customerId, VehicleId vehicleId,
                                     SymptomFormId formId, const MechanicDTO &mechanic)
{
    customerId_ = customerId;
    vehicleId_  = vehicleId;
    formId_     = formId;
    mechanic_   = mechanic;
    errorLabel_->hide();
    noteEdit_->clear();
    scheduledAtEdit_->setMinimumDateTime(QDateTime::currentDateTime());
    scheduledAtEdit_->setDateTime(QDateTime::currentDateTime().addDays(1));

    // Build mechanic info display
    QString specialtiesStr;
    for (size_t i = 0; i < mechanic_.specialties.size(); ++i) {
        if (i > 0) specialtiesStr += ", ";
        specialtiesStr += QString::fromStdString(mechanic_.specialties[i]);
    }

    mechanicInfoLabel_->setText(
        QString("<b>%1</b><br>%2<br>$%3/hr<br>Specialties: %4")
            .arg(QString::fromStdString(mechanic_.displayName))
            .arg(QString::fromStdString(mechanic_.shopName))
            .arg(mechanic_.hourlyRate, 0, 'f', 2)
            .arg(specialtiesStr));
}

void BookAppointmentPage::onBook()
{
    errorLabel_->hide();

    QDateTime scheduledAt = scheduledAtEdit_->dateTime();
    if (scheduledAt <= QDateTime::currentDateTime()) {
        errorLabel_->setText(tr("Please select a future date and time."));
        errorLabel_->show();
        return;
    }

    QJsonObject body;
    body["customerId"]  = static_cast<qint64>(customerId_);
    body["mechanicId"]  = static_cast<qint64>(mechanic_.mechanicId);
    body["formId"]      = static_cast<qint64>(formId_);
    body["vehicleId"]   = static_cast<qint64>(vehicleId_);
    body["scheduledAt"] = scheduledAt.toUTC().toString(Qt::ISODate);
    body["note"]        = noteEdit_->toPlainText().trimmed();

    auto *reply = networkManager_->post(
        "/appointments", QJsonDocument(body).toJson());
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            auto respBody = reply->readAll();
            auto doc = QJsonDocument::fromJson(respBody);
            QString msg = doc.object()["error"].toString();
            if (msg.isEmpty()) msg = tr("Failed to book appointment.");
            errorLabel_->setText(msg);
            errorLabel_->show();
            return;
        }
        QMessageBox::information(this, tr("Success"),
            tr("Appointment requested! The mechanic will review your request."));
        emit appointmentBooked();
    });
}
