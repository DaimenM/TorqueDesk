//
// Created by Sviatoslav Kolodii on 2026-03-18.
//

#pragma once

#include <QWidget>
#include <QString>
#include "torquedesk/Types.h"

class QListWidget;
class QListWidgetItem;
class QLabel;
class QPushButton;
class QTabWidget;
class MechanicService;

class MyJobsPage : public QWidget {
    Q_OBJECT

public:
    explicit MyJobsPage(MechanicService *service, QWidget *parent = nullptr);
    ~MyJobsPage() override;

    void setMechanicId(UserId mechanicId);
    void loadJobs();

    signals:
        void backRequested();
    void jobSelected(int jobId);

private slots:
    void onJobsLoaded(const QJsonArray &jobs);
    void onCompletedJobsLoaded(const QJsonArray &jobs);
    void onItemClicked(QListWidgetItem *item);
    void onTabChanged(int index);

private:
    void buildUI();
    void populateList(QListWidget *list, QLabel *emptyLabel, const QJsonArray &jobs, bool completed);

    MechanicService      *m_service    = nullptr;
    UserId                m_mechanicId = -1;

    QTabWidget  *m_tabs           = nullptr;
    QListWidget *m_openList       = nullptr;
    QListWidget *m_completedList  = nullptr;
    QLabel      *m_openEmptyLabel = nullptr;
    QLabel      *m_completedEmptyLabel = nullptr;
    QLabel      *m_errorLabel     = nullptr;
    QPushButton *m_backButton     = nullptr;
};
