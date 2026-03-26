//
// Created by Sviatoslav Kolodii on 2026-03-18.
//

#pragma once

#include <QWidget>
#include <QString>
#include "torquedesk/Types.h"

class QLabel;
class QPushButton;
class QListWidget;
class QLineEdit;
class QComboBox;
class TorqueNetworkManager;

class JobDetailPage : public QWidget {
    Q_OBJECT

public:
    explicit JobDetailPage(TorqueNetworkManager *network, QWidget *parent = nullptr);
    ~JobDetailPage() override;

    void setMechanicId(UserId mechanicId);
    void loadJob(int jobId);

    signals:
        void backRequested();

private slots:
    void onJobReply();
    void onUpdateStageReply();
    void onCompleteReply();
    void onAddNoteReply();
    void onUpdateStageClicked();
    void onMarkCompleteClicked();
    void onAddNoteClicked();

private:
    void buildUI();
    void setActionsEnabled(bool enabled);

    TorqueNetworkManager *m_network    = nullptr;
    UserId                m_mechanicId = -1;
    int                   m_jobId      = -1;

    // Info labels
    QLabel *m_customerLabel   = nullptr;
    QLabel *m_vehicleLabel    = nullptr;
    QLabel *m_stageLabel      = nullptr;
    QLabel *m_progressLabel   = nullptr;
    QLabel *m_startedLabel    = nullptr;
    QLabel *m_errorLabel      = nullptr;
    QLabel *m_statusLabel     = nullptr;

    // Notes list
    QListWidget *m_notesList  = nullptr;

    // Actions
    QComboBox   *m_stageCombo       = nullptr;
    QPushButton *m_updateStageButton= nullptr;
    QLineEdit   *m_noteInput        = nullptr;
    QPushButton *m_addNoteButton    = nullptr;
    QPushButton *m_completeButton   = nullptr;
    QPushButton *m_backButton       = nullptr;
};