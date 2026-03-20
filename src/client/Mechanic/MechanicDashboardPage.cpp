//
// Created by Sviatoslav Kolodii on 2026-03-18.
//

#include "MechanicDashboardPage.h"
#include "MyAppointmentsPage.h"
#include "MyJobsPage.h"
#include "JobDetailPage.h"
#include "../api/TorqueNetworkManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QFrame>
#include <QFont>

MechanicDashboardPage::MechanicDashboardPage(TorqueNetworkManager *network, QWidget *parent)
    : QWidget(parent), m_network(network)
{
    buildUI();
}

MechanicDashboardPage::~MechanicDashboardPage() = default;

void MechanicDashboardPage::setMechanicId(UserId mechanicId){
    m_mechanicId = mechanicId;
    m_appointmentsPage->setMechanicId(mechanicId);
    m_jobsPage->setMechanicId(mechanicId);
    m_jobDetailPage->setMechanicId(mechanicId);
}

void MechanicDashboardPage::loadDashboard()
{
    showHub();
}

void MechanicDashboardPage::buildUI()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_stack = new QStackedWidget(this);
    root->addWidget(m_stack);

    // ── Hub page ──────────────────────────────────────────────────────────
    m_hubPage = new QWidget(m_stack);
    auto *hubLayout = new QVBoxLayout(m_hubPage);
    hubLayout->setContentsMargins(40, 40, 40, 40);
    hubLayout->setSpacing(20);

    auto *title = new QLabel(tr("Mechanic Dashboard"), m_hubPage);
    QFont tf = title->font();
    tf.setPointSize(tf.pointSize() + 6);
    tf.setBold(true);
    title->setFont(tf);
    title->setAlignment(Qt::AlignCenter);
    hubLayout->addWidget(title);

    hubLayout->addStretch(1);

    auto *appointmentsBtn = new QPushButton(tr("Appointment Requests"), m_hubPage);
    auto *jobsBtn         = new QPushButton(tr("My Jobs"),              m_hubPage);
    auto *messagesBtn     = new QPushButton(tr("Messages"),             m_hubPage);
    auto *profileBtn      = new QPushButton(tr("Profile"),              m_hubPage);

    appointmentsBtn->setMinimumHeight(50);
    jobsBtn->setMinimumHeight(50);
    messagesBtn->setMinimumHeight(50);
    profileBtn->setMinimumHeight(50);

    QFont btnFont = appointmentsBtn->font();
    btnFont.setPointSize(btnFont.pointSize() + 2);
    appointmentsBtn->setFont(btnFont);
    jobsBtn->setFont(btnFont);
    messagesBtn->setFont(btnFont);
    profileBtn->setFont(btnFont);

    hubLayout->addWidget(appointmentsBtn);
    hubLayout->addWidget(jobsBtn);
    hubLayout->addWidget(messagesBtn);
    hubLayout->addWidget(profileBtn);
    hubLayout->addStretch(1);

    m_backButton = new QPushButton(tr("Log Out"), m_hubPage);
    hubLayout->addWidget(m_backButton, 0, Qt::AlignLeft);

    // ── Sub-pages ─────────────────────────────────────────────────────────
    m_appointmentsPage = new MyAppointmentsPage(m_network, m_stack);
    m_jobsPage         = new MyJobsPage(m_network, m_stack);
    m_jobDetailPage    = new JobDetailPage(m_network, m_stack);

    m_stack->addWidget(m_hubPage);           // HubIndex = 0
    m_stack->addWidget(m_appointmentsPage);  // AppointmentsIndex = 1
    m_stack->addWidget(m_jobsPage);          // JobsIndex = 2
    m_stack->addWidget(m_jobDetailPage);     // JobDetailIndex = 3

    // ── Connections ───────────────────────────────────────────────────────
    connect(m_backButton,       &QPushButton::clicked,
            this, &MechanicDashboardPage::backRequested);
    connect(appointmentsBtn,    &QPushButton::clicked,
            this, &MechanicDashboardPage::showAppointments);
    connect(jobsBtn,            &QPushButton::clicked,
            this, &MechanicDashboardPage::showJobs);
    connect(messagesBtn,        &QPushButton::clicked,
            this, &MechanicDashboardPage::messagesRequested);
    connect(profileBtn,         &QPushButton::clicked,
            this, &MechanicDashboardPage::profileRequested);

    connect(m_appointmentsPage, &MyAppointmentsPage::backRequested,
            this, &MechanicDashboardPage::showHub);
    connect(m_jobsPage,         &MyJobsPage::backRequested,
            this, &MechanicDashboardPage::showHub);
    connect(m_jobsPage,         &MyJobsPage::jobSelected,
            this, &MechanicDashboardPage::showJobDetail);
    connect(m_jobDetailPage,    &JobDetailPage::backRequested,
            this, &MechanicDashboardPage::showJobs);
}

void MechanicDashboardPage::showHub()
{
    m_stack->setCurrentIndex(HubIndex);
}

void MechanicDashboardPage::showAppointments()
{
    m_appointmentsPage->loadAppointments();
    m_stack->setCurrentIndex(AppointmentsIndex);
}

void MechanicDashboardPage::showJobs()
{
    m_jobsPage->loadJobs();
    m_stack->setCurrentIndex(JobsIndex);
}

void MechanicDashboardPage::showJobDetail(int jobId)
{
    m_jobDetailPage->loadJob(jobId);
    m_stack->setCurrentIndex(JobDetailIndex);
}