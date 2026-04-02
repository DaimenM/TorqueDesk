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
class QDoubleValidator;
class MechanicService;

class JobDetailPage : public QWidget {
    Q_OBJECT

public:
    explicit JobDetailPage(MechanicService *service, QWidget *parent = nullptr);
    ~JobDetailPage() override;

    void setMechanicId(UserId mechanicId);
    void loadJob(int jobId);

    signals:
        void backRequested();

private slots:
    void onJobLoaded(const QJsonObject &job);
    void onUpdateStageClicked();
    void onMarkCompleteClicked();
    void onAddNoteClicked();
    void onAddLabourItemClicked();

private:
    void buildUI();
    void setActionsEnabled(bool enabled);
    void setReadOnlyForCompleted(bool readOnly);

    MechanicService      *m_service    = nullptr;
    UserId                m_mechanicId = -1;
    int                   m_jobId      = -1;

    // Info labels
    QLabel *m_customerLabel   = nullptr;
    QLabel *m_vehicleLabel    = nullptr;
    QLabel *m_stageLabel      = nullptr;
    QLabel *m_progressLabel   = nullptr;
    QLabel *m_startedLabel    = nullptr;
    QLabel *m_customerRatingLabel = nullptr;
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

    // Labour costs
    QLabel      *m_totalHoursLabel      = nullptr;
    QLabel      *m_totalCostLabel       = nullptr;
    QListWidget *m_labourItemsList      = nullptr;
    QLineEdit   *m_labourDescInput      = nullptr;
    QLineEdit   *m_labourHoursInput     = nullptr;
    QLineEdit   *m_labourRateInput      = nullptr;
    QPushButton *m_addLabourButton      = nullptr;
};