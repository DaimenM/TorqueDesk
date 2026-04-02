//
// Created by Sviatoslav Kolodii on 2026-03-18.
//

#include "MyAppointmentsPage.h"
#include "../services/DateTimeUtils.h"
#include "../services/MechanicService.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QListWidget>
#include <QListWidgetItem>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QFrame>
#include <QFont>
#include <QLineEdit>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QTimer>
#include <QShowEvent>
#include <QHideEvent>

MyAppointmentsPage::MyAppointmentsPage(MechanicService *service, QWidget *parent)
    : QWidget(parent), m_service(service)
{
    buildUI();

    m_pollTimer = new QTimer(this);
    m_pollTimer->setInterval(7000);
    connect(m_pollTimer, &QTimer::timeout, this, &MyAppointmentsPage::onPollTimeout);

    if (!m_service)
    {
        return;
    }

    connect(m_service, &MechanicService::appointmentsLoaded,
            this, &MyAppointmentsPage::onAppointmentsLoaded);
    connect(m_service, &MechanicService::appointmentAccepted,
            this, &MyAppointmentsPage::onAppointmentAccepted);
    connect(m_service, &MechanicService::appointmentDeclined,
            this, &MyAppointmentsPage::onAppointmentDeclined);
    connect(m_service, &MechanicService::appointmentRescheduleProposed,
            this, &MyAppointmentsPage::onAppointmentRescheduleProposed);
    connect(m_service, &MechanicService::errorOccurred, this, [this](const QString &msg)
            {
        m_requestInFlight = false;
        m_actionInFlight = false;
        m_acceptButton->setEnabled(true);
        m_declineButton->setEnabled(true);
        m_proposeButton->setEnabled(true);
        m_errorLabel->setText(msg);
        m_errorLabel->setVisible(true); });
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

    m_stack->addWidget(m_listPanel); // index 0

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
    auto makeRow = [&](const QString &label, QLabel *&valueLabel)
    {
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

    makeRow(tr("Customer"), m_detailCustomer);
    makeRow(tr("Vehicle"), m_detailVehicle);
    makeRow(tr("Symptoms"), m_detailSymptoms);
    makeRow(tr("Scheduled"), m_detailScheduled);
    makeRow(tr("Status"), m_detailStatus);
    detailLayout->addLayout(detailForm);

    m_proposalTitle = new QLabel(tr("Propose new time"), m_detailPanel);
    QFont pf = m_proposalTitle->font();
    pf.setBold(true);
    m_proposalTitle->setFont(pf);
    detailLayout->addWidget(m_proposalTitle);

    m_proposedTimeInput = new QLineEdit(m_detailPanel);
    m_proposedTimeInput->setPlaceholderText(tr("New time (ISO), e.g. 2026-07-02T14:30:00Z"));
    detailLayout->addWidget(m_proposedTimeInput);

    m_proposalNoteInput = new QLineEdit(m_detailPanel);
    m_proposalNoteInput->setPlaceholderText(tr("Optional note for customer (sent via Messages)"));
    detailLayout->addWidget(m_proposalNoteInput);

    detailLayout->addStretch();

    auto *actionRow = new QHBoxLayout();
    m_acceptButton = new QPushButton(tr("Accept"), m_detailPanel);
    m_declineButton = new QPushButton(tr("Decline"), m_detailPanel);
    m_proposeButton = new QPushButton(tr("Propose New Time"), m_detailPanel);
    m_acceptButton->setMinimumHeight(40);
    m_declineButton->setMinimumHeight(40);
    m_proposeButton->setMinimumHeight(40);
    m_acceptButton->setStyleSheet("background-color: #28a745; color: white;");
    m_declineButton->setStyleSheet("background-color: #dc3545; color: white;");
    m_proposeButton->setStyleSheet("background-color: #0d6efd; color: white;");
    actionRow->addWidget(m_acceptButton);
    actionRow->addWidget(m_declineButton);
    actionRow->addWidget(m_proposeButton);
    detailLayout->addLayout(actionRow);

    m_stack->addWidget(m_detailPanel); // index 1

    // ── Connections ───────────────────────────────────────────────────────
    connect(m_backButton, &QPushButton::clicked, this, &MyAppointmentsPage::backRequested);
    connect(m_detailBackButton, &QPushButton::clicked, this, &MyAppointmentsPage::showList);
    connect(m_list, &QListWidget::itemClicked, this, &MyAppointmentsPage::onAppointmentSelected);
    connect(m_acceptButton, &QPushButton::clicked, this, &MyAppointmentsPage::onAcceptClicked);
    connect(m_declineButton, &QPushButton::clicked, this, &MyAppointmentsPage::onDeclineClicked);
    connect(m_proposeButton, &QPushButton::clicked, this, &MyAppointmentsPage::onProposeClicked);

    showList();
}

void MyAppointmentsPage::loadAppointments()
{
    if (!m_service || m_mechanicId <= 0 || m_requestInFlight)
        return;
    m_requestInFlight = true;
    m_emptyLabel->setVisible(false);
    if (!m_actionInFlight)
    {
        m_errorLabel->setVisible(false);
    }

    m_service->loadAppointments(m_mechanicId);
}

void MyAppointmentsPage::onAppointmentsLoaded(const QJsonArray &appts)
{
    m_requestInFlight = false;
    if (m_actionInFlight)
    {
        return;
    }

    m_list->clear();

    if (appts.isEmpty())
    {
        m_emptyLabel->setVisible(true);
        return;
    }

    for (const QJsonValue &val : appts)
    {
        const QJsonObject a = val.toObject();
        const QString id = QString::number(a["appointmentId"].toInt());
        const UserId customerId = static_cast<UserId>(a["customerId"].toInt(-1));
        const UserId mechanicId = static_cast<UserId>(a["mechanicId"].toInt(-1));
        const QString customer = a["customerName"].toString(tr("Unknown"));
        const QString vehicle = a["vehicleDescription"].toString(tr("Unknown vehicle"));
        const QString symptoms = a["symptoms"].toString();
        const QString scheduledAt = a["scheduledAt"].toString();
        const QString scheduledAtDisplay = DateTimeUtils::formatIsoDateTime(scheduledAt, tr("N/A"));
        const QString statusStr = a["status"].toString();
        const QString normalizedStatus = statusStr.trimmed().toUpper();

        auto *item = new QListWidgetItem(m_list);
        item->setText(QString("%1  |  %2  |  %3  |  %4").arg(customer, vehicle, scheduledAtDisplay, statusStr));
        item->setData(Qt::UserRole + 0, id);
        item->setData(Qt::UserRole + 1, customer);
        item->setData(Qt::UserRole + 2, vehicle);
        item->setData(Qt::UserRole + 3, symptoms);
        item->setData(Qt::UserRole + 4, scheduledAt);
        item->setData(Qt::UserRole + 5, statusStr);
        item->setData(Qt::UserRole + 6, static_cast<qint64>(customerId));
        item->setData(Qt::UserRole + 7, static_cast<qint64>(mechanicId));
        if (normalizedStatus == QStringLiteral("RESCHEDULE_PROPOSED"))
        {
            item->setForeground(QColor("#0d47a1"));
        }
        m_list->addItem(item);
    }
}

void MyAppointmentsPage::onAppointmentSelected(QListWidgetItem *item)
{
    if (!item)
        return;
    m_selectedCustomerId = static_cast<UserId>(item->data(Qt::UserRole + 6).toLongLong());
    m_selectedMechanicId = static_cast<UserId>(item->data(Qt::UserRole + 7).toLongLong());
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
    m_selectedStatus = status.toUpper();
    m_detailCustomer->setText(customerName);
    m_detailVehicle->setText(vehicle);
    m_detailSymptoms->setText(symptoms.isEmpty() ? tr("N/A") : symptoms);
    m_detailScheduled->setText(DateTimeUtils::formatIsoDateTime(scheduledAt, tr("N/A")));
    m_detailStatus->setText(status);
    m_proposedTimeInput->setText(scheduledAt);
    m_proposalNoteInput->clear();

    const bool canAccept = (m_selectedStatus == "REQUESTED" || m_selectedStatus == "RESCHEDULE_PROPOSED");
    const bool canDecline = (m_selectedStatus == "REQUESTED" || m_selectedStatus == "SCHEDULED" || m_selectedStatus == "RESCHEDULE_PROPOSED");
    const bool canPropose = (m_selectedStatus == "REQUESTED" || m_selectedStatus == "SCHEDULED" || m_selectedStatus == "RESCHEDULE_PROPOSED");
    m_acceptButton->setVisible(canAccept);
    m_declineButton->setVisible(canDecline);
    m_acceptButton->setEnabled(canAccept);
    m_declineButton->setEnabled(canDecline);
    m_proposalTitle->setVisible(canPropose);
    m_proposeButton->setVisible(canPropose);
    m_proposedTimeInput->setVisible(canPropose);
    m_proposalNoteInput->setVisible(canPropose);

    m_stack->setCurrentIndex(1);
}

void MyAppointmentsPage::onAcceptClicked()
{
    if (!m_service || m_selectedAppointmentId.isEmpty() || m_selectedCustomerId <= 0 || m_selectedMechanicId <= 0)
        return;
    m_actionInFlight = true;
    m_acceptButton->setEnabled(false);
    m_declineButton->setEnabled(false);
    m_proposeButton->setEnabled(false);
    m_errorLabel->setVisible(false);

    m_service->acceptAppointment(m_selectedAppointmentId, m_selectedCustomerId, m_selectedMechanicId);
}

void MyAppointmentsPage::onDeclineClicked()
{
    if (!m_service || m_selectedAppointmentId.isEmpty() || m_selectedCustomerId <= 0 || m_selectedMechanicId <= 0)
        return;
    m_actionInFlight = true;
    m_acceptButton->setEnabled(false);
    m_declineButton->setEnabled(false);
    m_proposeButton->setEnabled(false);
    m_errorLabel->setVisible(false);

    m_service->declineAppointment(m_selectedAppointmentId, m_selectedCustomerId, m_selectedMechanicId);
}

void MyAppointmentsPage::onProposeClicked()
{
    if (!m_service || m_selectedAppointmentId.isEmpty() || m_selectedCustomerId <= 0 || m_selectedMechanicId <= 0)
        return;

    const QString proposedTime = m_proposedTimeInput->text().trimmed();
    if (proposedTime.isEmpty())
    {
        m_errorLabel->setText(tr("Please enter a proposed date/time in ISO format."));
        m_errorLabel->setVisible(true);
        return;
    }

    m_actionInFlight = true;
    m_acceptButton->setEnabled(false);
    m_declineButton->setEnabled(false);
    m_proposeButton->setEnabled(false);
    m_errorLabel->setVisible(false);

    m_service->proposeAppointmentTime(
        m_selectedAppointmentId,
        m_selectedCustomerId,
        m_selectedMechanicId,
        proposedTime,
        m_proposalNoteInput->text());
}

void MyAppointmentsPage::onAppointmentAccepted()
{
    m_actionInFlight = false;
    m_acceptButton->setEnabled(true);
    m_declineButton->setEnabled(true);
    m_proposeButton->setEnabled(true);

    showList();
    loadAppointments();
}

void MyAppointmentsPage::onAppointmentDeclined()
{
    m_actionInFlight = false;
    m_acceptButton->setEnabled(true);
    m_declineButton->setEnabled(true);
    m_proposeButton->setEnabled(true);

    showList();
    loadAppointments();
}

void MyAppointmentsPage::onAppointmentRescheduleProposed()
{
    m_actionInFlight = false;
    m_acceptButton->setEnabled(true);
    m_declineButton->setEnabled(true);
    m_proposeButton->setEnabled(true);

    showList();
    loadAppointments();
}

void MyAppointmentsPage::onPollTimeout()
{
    if (m_stack->currentIndex() != 0)
    {
        return;
    }
    loadAppointments();
}

void MyAppointmentsPage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (m_pollTimer && !m_pollTimer->isActive())
    {
        m_pollTimer->start();
    }
}

void MyAppointmentsPage::hideEvent(QHideEvent *event)
{
    if (m_pollTimer && m_pollTimer->isActive())
    {
        m_pollTimer->stop();
    }
    QWidget::hideEvent(event);
}
