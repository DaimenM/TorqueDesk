//
// Created by Sviatoslav Kolodii on 2026-03-18.
//

#include "MyAppointmentsPage.h"
#include "../api/TorqueNetworkManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QListWidget>
#include <QListWidgetItem>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QFrame>
#include <QFont>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDebug>

namespace {
QString extractErrorMessage(const QByteArray &body, const QString &fallback)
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
} // namespace

MyAppointmentsPage::MyAppointmentsPage(TorqueNetworkManager *network, QWidget *parent)
    : QWidget(parent), m_network(network)
{
    buildUI();
}

MyAppointmentsPage::~MyAppointmentsPage() = default;

void MyAppointmentsPage::setMechanicId(UserId mechanicId)
{
    m_mechanicId = mechanicId;
}

void MyAppointmentsPage::buildUI()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ── Top bar ───────────────────────────────────────────────────────────
    auto *topBar = new QWidget(this);
    topBar->setFixedHeight(52);
    auto *topBarLayout = new QHBoxLayout(topBar);
    topBarLayout->setContentsMargins(16, 8, 16, 8);

    m_backButton = new QPushButton(tr("Back"), topBar);
    m_backButton->setFlat(true);

    auto *pageTitle = new QLabel(tr("Appointment Requests"), topBar);
    QFont f = pageTitle->font();
    f.setPointSize(f.pointSize() + 4);
    f.setBold(true);
    pageTitle->setFont(f);

    topBarLayout->addWidget(m_backButton);
    topBarLayout->addStretch();
    topBarLayout->addWidget(pageTitle);
    topBarLayout->addStretch();
    root->addWidget(topBar);

    auto *sep = new QFrame(this);
    sep->setFrameShape(QFrame::HLine);
    sep->setFrameShadow(QFrame::Sunken);
    root->addWidget(sep);

    // Error label
    m_errorLabel = new QLabel(this);
    m_errorLabel->setStyleSheet("color: red;");
    m_errorLabel->setVisible(false);
    m_errorLabel->setContentsMargins(16, 4, 16, 4);
    root->addWidget(m_errorLabel);

    // ── Stacked: list view / detail view ─────────────────────────────────
    m_stack = new QStackedWidget(this);
    root->addWidget(m_stack, 1);

    // -- List panel --
    m_listPanel = new QWidget(m_stack);
    auto *listLayout = new QVBoxLayout(m_listPanel);
    listLayout->setContentsMargins(16, 16, 16, 16);
    listLayout->setSpacing(8);

    m_emptyLabel = new QLabel(tr("No pending appointment requests."), m_listPanel);
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->setStyleSheet("color: grey;");
    m_emptyLabel->setVisible(false);
    listLayout->addWidget(m_emptyLabel);

    m_list = new QListWidget(m_listPanel);
    m_list->setAlternatingRowColors(true);
    listLayout->addWidget(m_list, 1);

    m_stack->addWidget(m_listPanel);   // index 0

    // -- Detail panel --
    m_detailPanel = new QWidget(m_stack);
    auto *detailLayout = new QVBoxLayout(m_detailPanel);
    detailLayout->setContentsMargins(40, 30, 40, 30);
    detailLayout->setSpacing(12);

    m_detailBackButton = new QPushButton(tr("← Back to list"), m_detailPanel);
    m_detailBackButton->setFlat(true);
    detailLayout->addWidget(m_detailBackButton, 0, Qt::AlignLeft);

    auto *detailTitle = new QLabel(tr("Appointment Details"), m_detailPanel);
    QFont df = detailTitle->font();
    df.setPointSize(df.pointSize() + 4);
    df.setBold(true);
    detailTitle->setFont(df);
    detailLayout->addWidget(detailTitle);

    auto *detailForm = new QVBoxLayout();
    auto makeRow = [&](const QString &label, QLabel *&valueLabel) {
        auto *row = new QHBoxLayout();
        auto *lbl = new QLabel(label + ":", m_detailPanel);
        lbl->setFixedWidth(100);
        QFont bf = lbl->font();
        bf.setBold(true);
        lbl->setFont(bf);
        valueLabel = new QLabel(m_detailPanel);
        valueLabel->setWordWrap(true);
        row->addWidget(lbl);
        row->addWidget(valueLabel, 1);
        detailForm->addLayout(row);
    };

    makeRow(tr("Customer"),  m_detailCustomer);
    makeRow(tr("Vehicle"),   m_detailVehicle);
    makeRow(tr("Symptoms"),  m_detailSymptoms);
    makeRow(tr("Scheduled"), m_detailScheduled);
    makeRow(tr("Status"),    m_detailStatus);
    detailLayout->addLayout(detailForm);
    detailLayout->addStretch();

    auto *actionRow = new QHBoxLayout();
    m_acceptButton  = new QPushButton(tr("Accept"),  m_detailPanel);
    m_declineButton = new QPushButton(tr("Decline"), m_detailPanel);
    m_acceptButton->setMinimumHeight(40);
    m_declineButton->setMinimumHeight(40);
    m_acceptButton->setStyleSheet("background-color: #28a745; color: white;");
    m_declineButton->setStyleSheet("background-color: #dc3545; color: white;");
    actionRow->addWidget(m_acceptButton);
    actionRow->addWidget(m_declineButton);
    detailLayout->addLayout(actionRow);

    m_stack->addWidget(m_detailPanel);  // index 1

    // ── Connections ───────────────────────────────────────────────────────
    connect(m_backButton,       &QPushButton::clicked, this, &MyAppointmentsPage::backRequested);
    connect(m_detailBackButton, &QPushButton::clicked, this, &MyAppointmentsPage::showList);
    connect(m_list, &QListWidget::itemClicked, this, &MyAppointmentsPage::onAppointmentSelected);
    connect(m_acceptButton,  &QPushButton::clicked, this, &MyAppointmentsPage::onAcceptClicked);
    connect(m_declineButton, &QPushButton::clicked, this, &MyAppointmentsPage::onDeclineClicked);

    showList();
}

void MyAppointmentsPage::loadAppointments()
{
    if (m_mechanicId <= 0) return;
    m_list->clear();
    m_emptyLabel->setVisible(false);
    m_errorLabel->setVisible(false);

    QNetworkReply *reply = m_network->get(
        QString("/mechanics/%1/appointments").arg(m_mechanicId));
    connect(reply, &QNetworkReply::finished, this, &MyAppointmentsPage::onAppointmentsReply);
}

void MyAppointmentsPage::onAppointmentsReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    qDebug() << "Appointments reply — status:" << status << "body:" << body;

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        m_errorLabel->setText(extractErrorMessage(body, tr("Failed to load appointments.")));
        m_errorLabel->setVisible(true);
        return;
    }

    const QJsonArray appts = QJsonDocument::fromJson(body).array();
    m_list->clear();

    if (appts.isEmpty()) {
        m_emptyLabel->setVisible(true);
        return;
    }

    for (const QJsonValue &val : appts) {
        const QJsonObject a = val.toObject();
        const QString id          = QString::number(a["appointmentId"].toInt());
        const QString customer    = a["customerName"].toString(tr("Unknown"));
        const QString vehicle     = a["vehicleDescription"].toString(tr("Unknown vehicle"));
        const QString symptoms    = a["symptoms"].toString();
        const QString scheduledAt = a["scheduledAt"].toString();
        const QString statusStr   = a["status"].toString();

        auto *item = new QListWidgetItem(m_list);
        item->setText(QString("%1  |  %2  |  %3").arg(customer, vehicle, scheduledAt));
        item->setData(Qt::UserRole + 0, id);
        item->setData(Qt::UserRole + 1, customer);
        item->setData(Qt::UserRole + 2, vehicle);
        item->setData(Qt::UserRole + 3, symptoms);
        item->setData(Qt::UserRole + 4, scheduledAt);
        item->setData(Qt::UserRole + 5, statusStr);
        m_list->addItem(item);
    }
}

void MyAppointmentsPage::onAppointmentSelected(QListWidgetItem *item)
{
    if (!item) return;
    showDetail(
        item->data(Qt::UserRole + 0).toString(),
        item->data(Qt::UserRole + 1).toString(),
        item->data(Qt::UserRole + 2).toString(),
        item->data(Qt::UserRole + 3).toString(),
        item->data(Qt::UserRole + 4).toString(),
        item->data(Qt::UserRole + 5).toString());
}

void MyAppointmentsPage::showList()
{
    m_stack->setCurrentIndex(0);
}

void MyAppointmentsPage::showDetail(const QString &appointmentId,
                                    const QString &customerName,
                                    const QString &vehicle,
                                    const QString &symptoms,
                                    const QString &scheduledAt,
                                    const QString &status)
{
    m_selectedAppointmentId = appointmentId;
    m_detailCustomer->setText(customerName);
    m_detailVehicle->setText(vehicle);
    m_detailSymptoms->setText(symptoms.isEmpty() ? tr("N/A") : symptoms);
    m_detailScheduled->setText(scheduledAt);
    m_detailStatus->setText(status);

    // Only show accept/decline for REQUESTED appointments
    const bool canAct = (status.toUpper() == "REQUESTED");
    m_acceptButton->setVisible(canAct);
    m_declineButton->setVisible(canAct);

    m_stack->setCurrentIndex(1);
}

void MyAppointmentsPage::onAcceptClicked()
{
    if (m_selectedAppointmentId.isEmpty()) return;
    m_acceptButton->setEnabled(false);
    m_declineButton->setEnabled(false);

    QNetworkReply *reply = m_network->post(
        QString("/appointments/%1/accept").arg(m_selectedAppointmentId), {});
    connect(reply, &QNetworkReply::finished, this, &MyAppointmentsPage::onAcceptReply);
}

void MyAppointmentsPage::onDeclineClicked()
{
    if (m_selectedAppointmentId.isEmpty()) return;
    m_acceptButton->setEnabled(false);
    m_declineButton->setEnabled(false);

    QNetworkReply *reply = m_network->post(
        QString("/appointments/%1/decline").arg(m_selectedAppointmentId), {});
    connect(reply, &QNetworkReply::finished, this, &MyAppointmentsPage::onDeclineReply);
}

void MyAppointmentsPage::onAcceptReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    qDebug() << "Accept reply — status:" << status << "body:" << body;

    m_acceptButton->setEnabled(true);
    m_declineButton->setEnabled(true);

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        m_errorLabel->setText(extractErrorMessage(body, tr("Failed to accept appointment.")));
        m_errorLabel->setVisible(true);
        return;
    }

    showList();
    loadAppointments();
}

void MyAppointmentsPage::onDeclineReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    qDebug() << "Decline reply — status:" << status << "body:" << body;

    m_acceptButton->setEnabled(true);
    m_declineButton->setEnabled(true);

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        m_errorLabel->setText(extractErrorMessage(body, tr("Failed to decline appointment.")));
        m_errorLabel->setVisible(true);
        return;
    }

    showList();
    loadAppointments();
}