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
class QStackedWidget;
class TorqueNetworkManager;

class MyAppointmentsPage : public QWidget {
    Q_OBJECT

public:
    explicit MyAppointmentsPage(TorqueNetworkManager *network, QWidget *parent = nullptr);
    ~MyAppointmentsPage() override;

    void setMechanicId(UserId mechanicId);
    void loadAppointments();

    signals:
        void backRequested();

private slots:
    void onAppointmentsReply();
    void onAppointmentSelected(QListWidgetItem *item);
    void onAcceptClicked();
    void onDeclineClicked();
    void onAcceptReply();
    void onDeclineReply();

private:
    void buildUI();
    void showList();
    void showDetail(const QString &appointmentId,
                    const QString &customerName,
                    const QString &vehicle,
                    const QString &symptoms,
                    const QString &scheduledAt,
                    const QString &status);

    TorqueNetworkManager *m_network     = nullptr;
    UserId                m_mechanicId  = -1;
    QString               m_selectedAppointmentId;

    // List panel
    QStackedWidget *m_stack        = nullptr;
    QWidget        *m_listPanel    = nullptr;
    QListWidget    *m_list         = nullptr;
    QLabel         *m_emptyLabel   = nullptr;

    // Detail panel
    QWidget     *m_detailPanel      = nullptr;
    QLabel      *m_detailCustomer   = nullptr;
    QLabel      *m_detailVehicle    = nullptr;
    QLabel      *m_detailSymptoms   = nullptr;
    QLabel      *m_detailScheduled  = nullptr;
    QLabel      *m_detailStatus     = nullptr;
    QPushButton *m_acceptButton     = nullptr;
    QPushButton *m_declineButton    = nullptr;
    QPushButton *m_detailBackButton = nullptr;

    QLabel      *m_errorLabel  = nullptr;
    QPushButton *m_backButton  = nullptr;
};