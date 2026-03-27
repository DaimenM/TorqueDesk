//
// Created by Sviatoslav Kolodii on 2026-03-18.
//

#include "JobDetailPage.h"
#include "../api/TorqueNetworkManager.h"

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
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDebug>

namespace {
QString extractErrorMessage(const QByteArray &body, const QString &fallback)
{
    if (body.isEmpty()) {
        return fallback;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(body);
    if (doc.isObject()) {
        const QJsonObject obj = doc.object();
        const QString message = obj.value("error").toString(
            obj.value("message").toString(
                obj.value("detail").toString()));
        if (!message.trimmed().isEmpty()) {
            return message;
        }
    }

    const QString plain = QString::fromUtf8(body).trimmed();
    if (!plain.isEmpty() && !plain.startsWith('<')) {
        return plain;
    }

    return fallback;
}
} // namespace

JobDetailPage::JobDetailPage(TorqueNetworkManager *network, QWidget *parent)
    : QWidget(parent), m_network(network)
{
    buildUI();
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
    m_vehicleLabel  = new QLabel(tr("Loading..."), body);
    m_stageLabel    = new QLabel(tr("Loading..."), body);
    m_progressLabel = new QLabel(tr("Loading..."), body);
    m_startedLabel  = new QLabel(tr("Loading..."), body);
    infoForm->addRow(tr("Customer"),  m_customerLabel);
    infoForm->addRow(tr("Vehicle"),   m_vehicleLabel);
    infoForm->addRow(tr("Stage"),     m_stageLabel);
    infoForm->addRow(tr("Progress"),  m_progressLabel);
    infoForm->addRow(tr("Started"),   m_startedLabel);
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
    m_stageCombo->addItem(tr("Diagnostics"), "DIAGNOSTICS");
    m_stageCombo->addItem(tr("Parts"),       "PARTS");
    m_stageCombo->addItem(tr("Repair"),      "REPAIR");
    m_stageCombo->addItem(tr("QA"),          "QA");
    m_stageCombo->addItem(tr("Done"),        "DONE");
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
    connect(m_backButton,        &QPushButton::clicked, this, &JobDetailPage::backRequested);
    connect(m_updateStageButton, &QPushButton::clicked, this, &JobDetailPage::onUpdateStageClicked);
    connect(m_completeButton,    &QPushButton::clicked, this, &JobDetailPage::onMarkCompleteClicked);
    connect(m_addNoteButton,     &QPushButton::clicked, this, &JobDetailPage::onAddNoteClicked);
    connect(m_noteInput, &QLineEdit::returnPressed, this, &JobDetailPage::onAddNoteClicked);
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

    QNetworkReply *reply = m_network->get(QString("/jobs/%1").arg(m_jobId));
    connect(reply, &QNetworkReply::finished, this, &JobDetailPage::onJobReply);
}

void JobDetailPage::onJobReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    qDebug() << "Job detail reply — status:" << status << "body:" << body;

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        m_errorLabel->setText(extractErrorMessage(body, tr("Failed to load job details.")));
        m_errorLabel->setVisible(true);
        return;
    }

    const QJsonObject j = QJsonDocument::fromJson(body).object();

    m_customerLabel->setText(j["customerName"].toString(tr("N/A")));
    m_vehicleLabel->setText(j["vehicleDescription"].toString(tr("N/A")));
    m_stageLabel->setText(j["currentStage"].toString(tr("N/A")));
    m_progressLabel->setText(QString("%1%").arg(j["percentComplete"].toInt()));
    m_startedLabel->setText(j["startedAt"].toString(tr("N/A")));

    // Select matching stage in combo
    const QString currentStage = j["currentStage"].toString();
    for (int i = 0; i < m_stageCombo->count(); ++i) {
        if (m_stageCombo->itemData(i).toString() == currentStage) {
            m_stageCombo->setCurrentIndex(i);
            break;
        }
    }

    // Populate notes
    m_notesList->clear();
    const QJsonArray notes = j["notes"].toArray();
    for (const QJsonValue &val : notes) {
        const QJsonObject n = val.toObject();
        const QString text = QString("[%1] %2: %3")
            .arg(n["createdAt"].toString())
            .arg(n["type"].toString())
            .arg(n["text"].toString());
        m_notesList->addItem(text);
    }

    // Hide complete button if already done
    const bool isDone = (currentStage.toUpper() == "DONE");
    m_completeButton->setVisible(!isDone);
    m_updateStageButton->setVisible(!isDone);
}

void JobDetailPage::onUpdateStageClicked()
{
    if (m_jobId <= 0 || m_mechanicId <= 0) return;

    const QString stage = m_stageCombo->currentData().toString();

    QJsonObject body;
    body["stage"]            = stage;
    body["percentCompleted"] = 50; // default midpoint; could add a spinbox
    body["note"]             = QString("Stage updated to %1").arg(stage);

    setActionsEnabled(false);

    QNetworkReply *reply = m_network->patch(
        QString("/jobs/%1/stage").arg(m_jobId),
        QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, &JobDetailPage::onUpdateStageReply);
}

void JobDetailPage::onMarkCompleteClicked()
{
    if (m_jobId <= 0 || m_mechanicId <= 0) return;

    QJsonObject body;
    body["note"] = tr("Job marked complete.");

    setActionsEnabled(false);

    QNetworkReply *reply = m_network->post(
        QString("/jobs/%1/complete").arg(m_jobId),
        QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, &JobDetailPage::onCompleteReply);
}

void JobDetailPage::onAddNoteClicked()
{
    const QString text = m_noteInput->text().trimmed();
    if (text.isEmpty() || m_jobId <= 0) return;

    QJsonObject body;
    body["text"] = text;

    setActionsEnabled(false);

    QNetworkReply *reply = m_network->post(
        QString("/jobs/%1/notes").arg(m_jobId),
        QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, &JobDetailPage::onAddNoteReply);
    m_noteInput->clear();
}

void JobDetailPage::onUpdateStageReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();
    setActionsEnabled(true);

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    qDebug() << "Update stage reply — status:" << status << "body:" << body;

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        m_errorLabel->setText(extractErrorMessage(body, tr("Failed to update stage.")));
        m_errorLabel->setVisible(true);
        return;
    }

    m_statusLabel->setText(tr("Stage updated."));
    m_statusLabel->setVisible(true);
    loadJob(m_jobId); // refresh
}

void JobDetailPage::onCompleteReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();
    setActionsEnabled(true);

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    qDebug() << "Complete reply — status:" << status << "body:" << body;

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        m_errorLabel->setText(extractErrorMessage(body, tr("Failed to mark job complete.")));
        m_errorLabel->setVisible(true);
        return;
    }

    m_statusLabel->setText(tr("Job marked as complete."));
    m_statusLabel->setVisible(true);
    loadJob(m_jobId); // refresh
}

void JobDetailPage::onAddNoteReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();
    setActionsEnabled(true);

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    qDebug() << "Add note reply — status:" << status << "body:" << body;

    if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0)) {
        m_errorLabel->setText(extractErrorMessage(body, tr("Failed to add note.")));
        m_errorLabel->setVisible(true);
        return;
    }

    loadJob(m_jobId); // refresh to show new note
}

void JobDetailPage::setActionsEnabled(bool enabled)
{
    m_updateStageButton->setEnabled(enabled);
    m_completeButton->setEnabled(enabled);
    m_addNoteButton->setEnabled(enabled);
    m_noteInput->setEnabled(enabled);
    m_stageCombo->setEnabled(enabled);
}