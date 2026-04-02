//
// Created by Sviatoslav Kolodii on 2026-03-18.
//

#include "MyJobsPage.h"
#include "../services/DateTimeUtils.h"
#include "../services/MechanicService.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QListWidget>
#include <QListWidgetItem>
#include <QLabel>
#include <QPushButton>
#include <QTabWidget>
#include <QFrame>
#include <QFont>
#include <QJsonObject>
#include <QJsonArray>

namespace
{
    QString stageToDisplayName(const QString &value)
    {
        const QString normalized = value.trimmed().toUpper();
        if (normalized == QStringLiteral("RECEIVED"))
            return QObject::tr("Drop-off");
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
}

MyJobsPage::MyJobsPage(MechanicService *service, QWidget *parent)
    : QWidget(parent), m_service(service)
{
    buildUI();

    connect(m_service, &MechanicService::jobsLoaded,
            this, &MyJobsPage::onJobsLoaded);
    connect(m_service, &MechanicService::completedJobsLoaded,
            this, &MyJobsPage::onCompletedJobsLoaded);
    connect(m_service, &MechanicService::errorOccurred, this, [this](const QString &msg) {
        m_errorLabel->setText(msg);
        m_errorLabel->setVisible(true);
    });
}

MyJobsPage::~MyJobsPage() = default;

void MyJobsPage::setMechanicId(UserId mechanicId)
{
    m_mechanicId = mechanicId;
}

void MyJobsPage::buildUI()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Top bar
    auto *topBar = new QWidget(this);
    topBar->setFixedHeight(52);
    auto *topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(16, 8, 16, 8);

    m_backButton = new QPushButton(tr("Back"), topBar);
    m_backButton->setFlat(true);

    auto *title = new QLabel(tr("My Jobs"), topBar);
    QFont f = title->font();
    f.setPointSize(f.pointSize() + 4);
    f.setBold(true);
    title->setFont(f);

    topLayout->addWidget(m_backButton);
    topLayout->addStretch();
    topLayout->addWidget(title);
    topLayout->addStretch();
    root->addWidget(topBar);

    auto *sep = new QFrame(this);
    sep->setFrameShape(QFrame::HLine);
    sep->setFrameShadow(QFrame::Sunken);
    root->addWidget(sep);

    m_errorLabel = new QLabel(this);
    m_errorLabel->setStyleSheet("color: red;");
    m_errorLabel->setVisible(false);
    m_errorLabel->setContentsMargins(16, 4, 16, 4);
    root->addWidget(m_errorLabel);

    // Tab widget
    m_tabs = new QTabWidget(this);

    // Open jobs tab
    auto *openWidget = new QWidget(m_tabs);
    auto *openLayout = new QVBoxLayout(openWidget);
    openLayout->setContentsMargins(16, 16, 16, 16);

    m_openEmptyLabel = new QLabel(tr("No open jobs at the moment."), openWidget);
    m_openEmptyLabel->setAlignment(Qt::AlignCenter);
    m_openEmptyLabel->setStyleSheet("color: grey;");
    m_openEmptyLabel->setVisible(false);
    openLayout->addWidget(m_openEmptyLabel);

    m_openList = new QListWidget(openWidget);
    m_openList->setAlternatingRowColors(true);
    openLayout->addWidget(m_openList, 1);

    m_tabs->addTab(openWidget, tr("Open Jobs"));

    // Completed jobs tab
    auto *completedWidget = new QWidget(m_tabs);
    auto *completedLayout = new QVBoxLayout(completedWidget);
    completedLayout->setContentsMargins(16, 16, 16, 16);

    m_completedEmptyLabel = new QLabel(tr("No completed jobs yet."), completedWidget);
    m_completedEmptyLabel->setAlignment(Qt::AlignCenter);
    m_completedEmptyLabel->setStyleSheet("color: grey;");
    m_completedEmptyLabel->setVisible(false);
    completedLayout->addWidget(m_completedEmptyLabel);

    m_completedList = new QListWidget(completedWidget);
    m_completedList->setAlternatingRowColors(true);
    completedLayout->addWidget(m_completedList, 1);

    m_tabs->addTab(completedWidget, tr("Completed Jobs"));

    root->addWidget(m_tabs, 1);

    connect(m_backButton, &QPushButton::clicked, this, &MyJobsPage::backRequested);
    connect(m_openList, &QListWidget::itemClicked, this, &MyJobsPage::onItemClicked);
    connect(m_completedList, &QListWidget::itemClicked, this, &MyJobsPage::onItemClicked);
    connect(m_tabs, &QTabWidget::currentChanged, this, &MyJobsPage::onTabChanged);
}

void MyJobsPage::loadJobs()
{
    if (m_mechanicId <= 0) return;
    m_openList->clear();
    m_completedList->clear();
    m_openEmptyLabel->setVisible(false);
    m_completedEmptyLabel->setVisible(false);
    m_errorLabel->setVisible(false);

    m_service->loadJobs(m_mechanicId);
    m_service->loadCompletedJobs(m_mechanicId);
}

void MyJobsPage::onTabChanged(int index)
{
    Q_UNUSED(index);
    // Data is already loaded; nothing to do
}

void MyJobsPage::populateList(QListWidget *list, QLabel *emptyLabel, const QJsonArray &jobs, bool completed)
{
    list->clear();

    if (jobs.isEmpty()) {
        emptyLabel->setVisible(true);
        return;
    }

    for (const QJsonValue &val : jobs) {
        const QJsonObject j = val.toObject();
        const int    jobId    = j["jobId"].toInt();
        const QString vehicle = j["vehicleDescription"].toString(tr("Unknown vehicle"));
        const QString customer= j["customerName"].toString(tr("Unknown"));
        const QString stage   = stageToDisplayName(j["currentStage"].toString());
        const int    pct      = j["percentComplete"].toInt();

        auto *item = new QListWidgetItem(list);
        if (completed) {
            const QString completedAt = DateTimeUtils::formatIsoDateTime(j["completedAt"].toString(), tr("N/A"));
            const bool hasRating = j["hasCustomerRating"].toBool(false);
            const QString ratingText = hasRating
                                           ? tr("Rating %1/5").arg(QString::number(j["customerRating"].toDouble(), 'g', 2))
                                           : tr("Not rated");
            item->setText(QString("Job #%1  |  %2  |  %3  |  Completed %4  |  %5")
                              .arg(jobId).arg(customer).arg(vehicle).arg(completedAt).arg(ratingText));
        } else {
            item->setText(QString("Job #%1  |  %2  |  %3  |  %4 (%5%)")
                              .arg(jobId).arg(customer).arg(vehicle).arg(stage).arg(pct));
        }
        item->setData(Qt::UserRole, jobId);
        list->addItem(item);
    }
}

void MyJobsPage::onJobsLoaded(const QJsonArray &jobs)
{
    populateList(m_openList, m_openEmptyLabel, jobs, false);
}

void MyJobsPage::onCompletedJobsLoaded(const QJsonArray &jobs)
{
    populateList(m_completedList, m_completedEmptyLabel, jobs, true);
}

void MyJobsPage::onItemClicked(QListWidgetItem *item)
{
    if (!item) return;
    emit jobSelected(item->data(Qt::UserRole).toInt());
}
