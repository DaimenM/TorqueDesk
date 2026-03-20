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
class TorqueNetworkManager;

class MyJobsPage : public QWidget {
    Q_OBJECT

public:
    explicit MyJobsPage(TorqueNetworkManager *network, QWidget *parent = nullptr);
    ~MyJobsPage() override;

    void setMechanicId(UserId mechanicId);
    void loadJobs();

    signals:
        void backRequested();
    void jobSelected(int jobId);

private slots:
    void onJobsReply();
    void onItemClicked(QListWidgetItem *item);

private:
    void buildUI();

    TorqueNetworkManager *m_network    = nullptr;
    UserId                m_mechanicId = -1;

    QListWidget *m_list       = nullptr;
    QLabel      *m_emptyLabel = nullptr;
    QLabel      *m_errorLabel = nullptr;
    QPushButton *m_backButton = nullptr;
};