//
// Created by Sviatoslav Kolodii on 2026-03-18.
//

#pragma once

#include <QWidget>
#include <QString>
#include "torquedesk/Types.h"

class QLabel;
class QPushButton;
class QStackedWidget;
class MechanicService;
class MyAppointmentsPage;
class MyJobsPage;
class JobDetailPage;

class MechanicDashboardPage : public QWidget {
    Q_OBJECT

public:
    explicit MechanicDashboardPage(MechanicService *service, QWidget *parent = nullptr);
    ~MechanicDashboardPage() override;

    void setMechanicId(UserId mechanicId);
    void loadDashboard();

    signals:
        void backRequested();
    void profileRequested();
    void messagesRequested();

private:
    void buildUI();
    void showHub();
    void showAppointments();
    void showJobs();
    void showJobDetail(int jobId);

    MechanicService       *m_service    = nullptr;
    int m_mechanicId = -1;

    enum DashIndex { HubIndex = 0, AppointmentsIndex = 1, JobsIndex = 2, JobDetailIndex = 3 };

    QStackedWidget       *m_stack              = nullptr;
    QWidget              *m_hubPage            = nullptr;
    MyAppointmentsPage   *m_appointmentsPage   = nullptr;
    MyJobsPage           *m_jobsPage           = nullptr;
    JobDetailPage        *m_jobDetailPage      = nullptr;

    QPushButton *m_backButton = nullptr;
};