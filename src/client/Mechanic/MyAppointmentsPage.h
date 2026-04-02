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
class QJsonArray;
class QLineEdit;
class MechanicService;
class QTimer;
class QShowEvent;
class QHideEvent;

class MyAppointmentsPage : public QWidget {
    Q_OBJECT

public:
    explicit MyAppointmentsPage(MechanicService *service, QWidget *parent = nullptr);
    ~MyAppointmentsPage() override;

    void setMechanicId(UserId mechanicId);
    void loadAppointments();

    signals:
        void backRequested();

private slots:
    void onAppointmentsLoaded(const QJsonArray &appointments);
    void onAppointmentSelected(QListWidgetItem *item);
    void onAcceptClicked();
    void onDeclineClicked();
    void onProposeClicked();
    void onAppointmentAccepted();
    void onAppointmentDeclined();
    void onAppointmentRescheduleProposed();
    void onPollTimeout();

private:
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void buildUI();
    void showList();
    void showDetail(const QString &appointmentId,
                    const QString &customerName,
                    const QString &vehicle,
                    const QString &symptoms,
                    const QString &scheduledAt,
                    const QString &status);

    MechanicService      *m_service     = nullptr;
    UserId                m_mechanicId  = -1;
    QString               m_selectedAppointmentId;
    QString               m_selectedStatus;
    UserId                m_selectedCustomerId = -1;
    UserId                m_selectedMechanicId = -1;
    QTimer               *m_pollTimer = nullptr;
    bool                  m_requestInFlight = false;
    bool                  m_actionInFlight = false;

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
    QLabel      *m_proposalTitle    = nullptr;
    QLineEdit   *m_proposedTimeInput = nullptr;
    QLineEdit   *m_proposalNoteInput = nullptr;
    QPushButton *m_acceptButton     = nullptr;
    QPushButton *m_declineButton    = nullptr;
    QPushButton *m_proposeButton    = nullptr;
    QPushButton *m_detailBackButton = nullptr;

    QLabel      *m_errorLabel  = nullptr;
    QPushButton *m_backButton  = nullptr;
};