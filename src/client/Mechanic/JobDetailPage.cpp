//
// Created by Sviatoslav Kolodii on 2026-03-18.
//

#include "JobDetailPage.h"
#include "../services/DateTimeUtils.h"
#include "../services/MechanicService.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QListWidget>
#include <QLineEdit>
#include <QComboBox>
#include <QFrame>
#include <QFont>
#include <QJsonObject>
#include <QJsonArray>
#include <QDoubleValidator>

#include <optional>

namespace
{
    int percentCompleteForStage(JobStage stage)
    {
        switch (stage)
        {
        case JobStage::RECEIVED:
            return 0;
        case JobStage::DIAGNOSTICS:
            return 20;
        case JobStage::PARTS:
            return 40;
        case JobStage::REPAIR:
            return 60;
        case JobStage::QA:
            return 80;
        case JobStage::DONE:
            return 100;
        }
        return 0;
    }

    QString jobStageToDisplayName(const QString &value)
    {
        const QString normalized = value.trimmed().toUpper();
        if (normalized == QStringLiteral("RECEIVED"))
            return QObject::tr("Awaiting vehicle drop-off");
        if (normalized == QStringLiteral("DIAGNOSTICS"))
            return QObject::tr("Diagnostics");
        if (normalized == QStringLiteral("PARTS"))
            return QObject::tr("Parts");
        if (normalized == QStringLiteral("REPAIR"))
            return QObject::tr("Repair");
        if (normalized == QStringLiteral("QA"))
            return QObject::tr("QA");
        if (normalized == QStringLiteral("DONE"))
            return QObject::tr("Done");
        return value;
    }

    QString jobStageToApiToken(JobStage stage)
    {
        switch (stage)
        {
        case JobStage::RECEIVED:
            return QStringLiteral("RECEIVED");
        case JobStage::DIAGNOSTICS:
            return QStringLiteral("DIAGNOSTICS");
        case JobStage::PARTS:
            return QStringLiteral("PARTS");
        case JobStage::REPAIR:
            return QStringLiteral("REPAIR");
        case JobStage::QA:
            return QStringLiteral("QA");
        case JobStage::DONE:
            return QStringLiteral("DONE");
        }
        return QStringLiteral("RECEIVED");
    }

    std::optional<JobStage> parseJobStage(const QString &value)
    {
        const QString normalized = value.trimmed().toUpper();
        if (normalized == QStringLiteral("RECEIVED"))
            return JobStage::RECEIVED;
        if (normalized == QStringLiteral("DIAGNOSTICS"))
            return JobStage::DIAGNOSTICS;
        if (normalized == QStringLiteral("PARTS"))
            return JobStage::PARTS;
        if (normalized == QStringLiteral("REPAIR"))
            return JobStage::REPAIR;
        if (normalized == QStringLiteral("QA"))
            return JobStage::QA;
        if (normalized == QStringLiteral("DONE"))
            return JobStage::DONE;
        return std::nullopt;
    }
}

JobDetailPage::JobDetailPage(MechanicService *service, QWidget *parent)
    : QWidget(parent), m_service(service)
{
    buildUI();

    connect(m_service, &MechanicService::jobLoaded,
            this, &JobDetailPage::onJobLoaded);
    connect(m_service, &MechanicService::stageUpdated, this, [this]()
            {
        m_statusLabel->setText(tr("Stage updated."));
        m_statusLabel->setVisible(true);
        setActionsEnabled(true);
        loadJob(m_jobId); });
    connect(m_service, &MechanicService::jobCompleted, this, [this]()
            {
        m_statusLabel->setText(tr("Job marked as complete."));
        m_statusLabel->setVisible(true);
        setActionsEnabled(true);
        loadJob(m_jobId); });
    connect(m_service, &MechanicService::noteAdded, this, [this]()
            {
        setActionsEnabled(true);
        loadJob(m_jobId); });
    connect(m_service, &MechanicService::labourItemAdded, this, [this]()
            {
        m_statusLabel->setText(tr("Labour item added."));
        m_statusLabel->setVisible(true);
        setActionsEnabled(true);
        loadJob(m_jobId); });
    connect(m_service, &MechanicService::errorOccurred, this, [this](const QString &msg)
            {
        setActionsEnabled(true);
        m_errorLabel->setText(msg);
        m_errorLabel->setVisible(true); });
}

JobDetailPage::~JobDetailPage() = default;

void JobDetailPage::setMechanicId(UserId mechanicId)
{
    m_mechanicId = mechanicId;
}

void JobDetailPage::buildUI()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Top bar
    auto *topBar = new QWidget(this);
    topBar->setFixedHeight(52);
    auto *topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(16, 8, 16, 8);

    m_backButton = new QPushButton(tr("← Back"), topBar);
    m_backButton->setFlat(true);

    auto *pageTitle = new QLabel(tr("Job Details"), topBar);
    QFont f = pageTitle->font();
    f.setPointSize(f.pointSize() + 4);
    f.setBold(true);
    pageTitle->setFont(f);

    topLayout->addWidget(m_backButton);
    topLayout->addStretch();
    topLayout->addWidget(pageTitle);
    topLayout->addStretch();
    root->addWidget(topBar);

    auto *sep = new QFrame(this);
    sep->setFrameShape(QFrame::HLine);
    sep->setFrameShadow(QFrame::Sunken);
    root->addWidget(sep);

    // Scrollable body
    auto *body = new QWidget(this);
    auto *bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(40, 24, 40, 24);
    bodyLayout->setSpacing(16);
    root->addWidget(body, 1);

    // Status / error labels
    m_errorLabel = new QLabel(body);
    m_errorLabel->setStyleSheet("color: red;");
    m_errorLabel->setVisible(false);
    bodyLayout->addWidget(m_errorLabel);

    m_statusLabel = new QLabel(body);
    m_statusLabel->setStyleSheet("color: green;");
    m_statusLabel->setVisible(false);
    bodyLayout->addWidget(m_statusLabel);

    // ── Info form ─────────────────────────────────────────────────────────
    auto *infoForm = new QFormLayout();
    infoForm->setSpacing(8);
    m_customerLabel = new QLabel(tr("Loading..."), body);
    m_vehicleLabel = new QLabel(tr("Loading..."), body);
    m_stageLabel = new QLabel(tr("Loading..."), body);
    m_progressLabel = new QLabel(tr("Loading..."), body);
    m_startedLabel = new QLabel(tr("Loading..."), body);
    m_customerRatingLabel = new QLabel(tr("Loading..."), body);
    infoForm->addRow(tr("Customer"), m_customerLabel);
    infoForm->addRow(tr("Vehicle"), m_vehicleLabel);
    infoForm->addRow(tr("Stage"), m_stageLabel);
    infoForm->addRow(tr("Progress"), m_progressLabel);
    infoForm->addRow(tr("Work order opened"), m_startedLabel);
    infoForm->addRow(tr("Customer rating"), m_customerRatingLabel);
    bodyLayout->addLayout(infoForm);

    // ── Notes log ─────────────────────────────────────────────────────────
    auto *notesTitle = new QLabel(tr("Activity Log"), body);
    QFont nf = notesTitle->font();
    nf.setBold(true);
    notesTitle->setFont(nf);
    bodyLayout->addWidget(notesTitle);

    m_notesList = new QListWidget(body);
    m_notesList->setFixedHeight(150);
    m_notesList->setAlternatingRowColors(true);
    bodyLayout->addWidget(m_notesList);

    // ── Add note ──────────────────────────────────────────────────────────
    auto *noteRow = new QHBoxLayout();
    m_noteInput = new QLineEdit(body);
    m_noteInput->setPlaceholderText(tr("Add a note..."));
    m_addNoteButton = new QPushButton(tr("Add Note"), body);
    noteRow->addWidget(m_noteInput, 1);
    noteRow->addWidget(m_addNoteButton);
    bodyLayout->addLayout(noteRow);

    // ── Labour Costs ──────────────────────────────────────────────────────
    auto *labourSep = new QFrame(body);
    labourSep->setFrameShape(QFrame::HLine);
    labourSep->setFrameShadow(QFrame::Sunken);
    bodyLayout->addWidget(labourSep);

    auto *labourTitle = new QLabel(tr("Labour Costs"), body);
    labourTitle->setFont(nf);
    bodyLayout->addWidget(labourTitle);

    auto *costForm = new QFormLayout();
    m_totalHoursLabel = new QLabel(tr("0.0"), body);
    m_totalCostLabel = new QLabel(tr("$0.00"), body);
    costForm->addRow(tr("Total Hours"), m_totalHoursLabel);
    costForm->addRow(tr("Total Labour Cost"), m_totalCostLabel);
    bodyLayout->addLayout(costForm);

    m_labourItemsList = new QListWidget(body);
    m_labourItemsList->setFixedHeight(120);
    m_labourItemsList->setAlternatingRowColors(true);
    bodyLayout->addWidget(m_labourItemsList);

    auto *labourRow = new QHBoxLayout();
    m_labourDescInput = new QLineEdit(body);
    m_labourDescInput->setPlaceholderText(tr("Service description"));
    m_labourHoursInput = new QLineEdit(body);
    m_labourHoursInput->setPlaceholderText(tr("Hours"));
    m_labourHoursInput->setFixedWidth(80);
    m_labourHoursInput->setValidator(new QDoubleValidator(0.01, 9999.0, 2, m_labourHoursInput));
    m_labourRateInput = new QLineEdit(body);
    m_labourRateInput->setPlaceholderText(tr("Rate/hr"));
    m_labourRateInput->setFixedWidth(80);
    m_labourRateInput->setValidator(new QDoubleValidator(0.0, 9999.0, 2, m_labourRateInput));
    m_addLabourButton = new QPushButton(tr("Add Labour"), body);
    labourRow->addWidget(m_labourDescInput, 1);
    labourRow->addWidget(m_labourHoursInput);
    labourRow->addWidget(m_labourRateInput);
    labourRow->addWidget(m_addLabourButton);
    bodyLayout->addLayout(labourRow);

    // ── Stage update ──────────────────────────────────────────────────────
    auto *stageSep = new QFrame(body);
    stageSep->setFrameShape(QFrame::HLine);
    stageSep->setFrameShadow(QFrame::Sunken);
    bodyLayout->addWidget(stageSep);

    auto *stageTitle = new QLabel(tr("Update Stage"), body);
    stageTitle->setFont(nf);
    bodyLayout->addWidget(stageTitle);

    auto *stageRow = new QHBoxLayout();
    m_stageCombo = new QComboBox(body);
    m_stageCombo->addItem(tr("Diagnostics"), static_cast<int>(JobStage::DIAGNOSTICS));
    m_stageCombo->addItem(tr("Parts"), static_cast<int>(JobStage::PARTS));
    m_stageCombo->addItem(tr("Repair"), static_cast<int>(JobStage::REPAIR));
    m_stageCombo->addItem(tr("QA"), static_cast<int>(JobStage::QA));
    m_stageCombo->addItem(tr("Done"), static_cast<int>(JobStage::DONE));
    m_updateStageButton = new QPushButton(tr("Update Stage"), body);
    stageRow->addWidget(m_stageCombo, 1);
    stageRow->addWidget(m_updateStageButton);
    bodyLayout->addLayout(stageRow);

    // ── Mark complete ─────────────────────────────────────────────────────
    m_completeButton = new QPushButton(tr("Mark Job Complete"), body);
    m_completeButton->setMinimumHeight(40);
    m_completeButton->setStyleSheet("background-color: #28a745; color: white;");
    bodyLayout->addWidget(m_completeButton);

    bodyLayout->addStretch();

    // ── Connections ───────────────────────────────────────────────────────
    connect(m_backButton, &QPushButton::clicked, this, &JobDetailPage::backRequested);
    connect(m_updateStageButton, &QPushButton::clicked, this, &JobDetailPage::onUpdateStageClicked);
    connect(m_completeButton, &QPushButton::clicked, this, &JobDetailPage::onMarkCompleteClicked);
    connect(m_addNoteButton, &QPushButton::clicked, this, &JobDetailPage::onAddNoteClicked);
    connect(m_noteInput, &QLineEdit::returnPressed, this, &JobDetailPage::onAddNoteClicked);
    connect(m_addLabourButton, &QPushButton::clicked, this, &JobDetailPage::onAddLabourItemClicked);
}

void JobDetailPage::loadJob(int jobId)
{
    m_jobId = jobId;
    m_errorLabel->setVisible(false);
    m_statusLabel->setVisible(false);
    m_notesList->clear();

    m_customerLabel->setText(tr("Loading..."));
    m_vehicleLabel->setText(tr("Loading..."));
    m_stageLabel->setText(tr("Loading..."));
    m_progressLabel->setText(tr("Loading..."));
    m_startedLabel->setText(tr("Loading..."));
    m_customerRatingLabel->setText(tr("Loading..."));

    setReadOnlyForCompleted(false);

    m_service->loadJobDetail(m_jobId);
}

void JobDetailPage::onJobLoaded(const QJsonObject &j)
{
    m_customerLabel->setText(j["customerName"].toString(tr("N/A")));
    m_vehicleLabel->setText(j["vehicleDescription"].toString(tr("N/A")));
    const QString currentStageText = j["currentStage"].toString();
    m_stageLabel->setText(currentStageText.isEmpty() ? tr("N/A") : jobStageToDisplayName(currentStageText));
    m_progressLabel->setText(QString("%1%").arg(j["percentComplete"].toInt()));
    m_startedLabel->setText(DateTimeUtils::formatIsoDateTime(j["startedAt"].toString(), tr("N/A")));
    const bool hasCustomerRating = j["hasCustomerRating"].toBool(false);
    if (hasCustomerRating)
    {
        m_customerRatingLabel->setText(tr("%1/5").arg(QString::number(j["customerRating"].toDouble(), 'g', 2)));
    }
    else
    {
        m_customerRatingLabel->setText(tr("Not rated yet"));
    }

    // Select matching stage in combo
    const std::optional<JobStage> currentStage = parseJobStage(currentStageText);
    if (currentStage.has_value())
    {
        const int stageValue = static_cast<int>(*currentStage);
        for (int i = 0; i < m_stageCombo->count(); ++i)
        {
            if (m_stageCombo->itemData(i).toInt() == stageValue)
            {
                m_stageCombo->setCurrentIndex(i);
                break;
            }
        }
    }

    // Populate notes
    m_notesList->clear();
    const QJsonArray notes = j["notes"].toArray();
    for (const QJsonValue &val : notes)
    {
        const QJsonObject n = val.toObject();
        const QString createdAtDisplay = DateTimeUtils::formatIsoDateTime(n["createdAt"].toString(), tr("N/A"));
        const QString text = QString("[%1] %2: %3")
                                 .arg(createdAtDisplay)
                                 .arg(n["type"].toString())
                                 .arg(n["text"].toString());
        m_notesList->addItem(text);
    }

    // Populate labour items
    m_labourItemsList->clear();
    const QJsonArray labourItems = j["labourItems"].toArray();
    for (const QJsonValue &val : labourItems)
    {
        const QJsonObject item = val.toObject();
        m_labourItemsList->addItem(
            QString("%1 - %2h @ $%3/h = $%4")
                .arg(item["description"].toString())
                .arg(item["hours"].toDouble(), 0, 'f', 1)
                .arg(item["ratePerHour"].toDouble(), 0, 'f', 2)
                .arg(item["subtotal"].toDouble(), 0, 'f', 2));
    }
    m_totalHoursLabel->setText(QString::number(j["totalHours"].toDouble(), 'f', 1));
    m_totalCostLabel->setText(QString("$%1").arg(j["totalLabourCost"].toDouble(), 0, 'f', 2));

    // Completed jobs are read-only for mechanics.
    const bool isDone = currentStage.has_value() && *currentStage == JobStage::DONE;
    setReadOnlyForCompleted(isDone);
}

void JobDetailPage::onUpdateStageClicked()
{
    if (m_jobId <= 0 || m_mechanicId <= 0)
        return;

    bool ok = false;
    const int stageValue = m_stageCombo->currentData().toInt(&ok);
    if (!ok)
    {
        m_errorLabel->setText(tr("Unable to determine selected stage."));
        m_errorLabel->setVisible(true);
        return;
    }

    const JobStage stage = static_cast<JobStage>(stageValue);
    const QString stageToken = jobStageToApiToken(stage);

    setActionsEnabled(false);

    m_service->updateJobStage(
        m_jobId,
        m_mechanicId,
        stage,
        percentCompleteForStage(stage),
        QString("Stage updated to %1").arg(stageToken));
}

void JobDetailPage::onMarkCompleteClicked()
{
    if (m_jobId <= 0 || m_mechanicId <= 0)
        return;

    setActionsEnabled(false);

    m_service->completeJob(m_jobId, m_mechanicId, tr("Job marked complete."));
}

void JobDetailPage::onAddNoteClicked()
{
    const QString text = m_noteInput->text().trimmed();
    if (text.isEmpty() || m_jobId <= 0 || m_mechanicId <= 0)
        return;

    setActionsEnabled(false);

    m_service->addNote(m_jobId, m_mechanicId, text);
    m_noteInput->clear();
}

void JobDetailPage::onAddLabourItemClicked()
{
    const QString desc = m_labourDescInput->text().trimmed();
    if (desc.isEmpty() || m_jobId <= 0 || m_mechanicId <= 0)
    {
        m_errorLabel->setText(tr("Please enter a service description."));
        m_errorLabel->setVisible(true);
        return;
    }

    bool hoursOk = false;
    const double hours = m_labourHoursInput->text().toDouble(&hoursOk);
    if (!hoursOk || hours <= 0)
    {
        m_errorLabel->setText(tr("Please enter valid hours (> 0)."));
        m_errorLabel->setVisible(true);
        return;
    }

    bool rateOk = false;
    const double rate = m_labourRateInput->text().toDouble(&rateOk);
    if (!rateOk || rate < 0)
    {
        m_errorLabel->setText(tr("Please enter a valid rate."));
        m_errorLabel->setVisible(true);
        return;
    }

    setActionsEnabled(false);
    m_errorLabel->setVisible(false);

    m_service->addLabourItem(m_jobId, m_mechanicId, desc, hours, rate);
    m_labourDescInput->clear();
    m_labourHoursInput->clear();
}

void JobDetailPage::setActionsEnabled(bool enabled)
{
    m_updateStageButton->setEnabled(enabled);
    m_completeButton->setEnabled(enabled);
    m_addNoteButton->setEnabled(enabled);
    m_noteInput->setEnabled(enabled);
    m_stageCombo->setEnabled(enabled);
    m_addLabourButton->setEnabled(enabled);
    m_labourDescInput->setEnabled(enabled);
    m_labourHoursInput->setEnabled(enabled);
    m_labourRateInput->setEnabled(enabled);
}

void JobDetailPage::setReadOnlyForCompleted(bool readOnly)
{
    const bool editable = !readOnly;

    m_stageCombo->setVisible(editable);
    m_updateStageButton->setVisible(editable);
    m_completeButton->setVisible(editable);
    m_noteInput->setVisible(editable);
    m_addNoteButton->setVisible(editable);
    m_labourDescInput->setVisible(editable);
    m_labourHoursInput->setVisible(editable);
    m_labourRateInput->setVisible(editable);
    m_addLabourButton->setVisible(editable);

    m_stageCombo->setEnabled(editable);
    m_updateStageButton->setEnabled(editable);
    m_completeButton->setEnabled(editable);
    m_noteInput->setEnabled(editable);
    m_addNoteButton->setEnabled(editable);
    m_labourDescInput->setEnabled(editable);
    m_labourHoursInput->setEnabled(editable);
    m_labourRateInput->setEnabled(editable);
    m_addLabourButton->setEnabled(editable);
}
