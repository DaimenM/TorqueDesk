//
// Created by Sviatoslav Kolodii on 2026-03-18.
//

#include "MyJobsPage.h"
#include "../api/TorqueNetworkManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QListWidget>
#include <QListWidgetItem>
#include <QLabel>
#include <QPushButton>
#include <QFrame>
#include <QFont>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDebug>

MyJobsPage::MyJobsPage(TorqueNetworkManager *network, QWidget *parent)
    : QWidget(parent), m_network(network)
{
    buildUI();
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

    auto *body = new QWidget(this);
    auto *bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(16, 16, 16, 16);

    m_emptyLabel = new QLabel(tr("No open jobs at the moment."), body);
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->setStyleSheet("color: grey;");
    m_emptyLabel->setVisible(false);
    bodyLayout->addWidget(m_emptyLabel);

    m_list = new QListWidget(body);
    m_list->setAlternatingRowColors(true);
    bodyLayout->addWidget(m_list, 1);

    root->addWidget(body, 1);

    connect(m_backButton, &QPushButton::clicked, this, &MyJobsPage::backRequested);
    connect(m_list, &QListWidget::itemClicked, this, &MyJobsPage::onItemClicked);
}

void MyJobsPage::loadJobs()
{
    if (m_mechanicId <= 0) return;
    m_list->clear();
    m_emptyLabel->setVisible(false);
    m_errorLabel->setVisible(false);

    QNetworkReply *reply = m_network->get(
        QString("/mechanics/%1/jobs").arg(m_mechanicId));
    connect(reply, &QNetworkReply::finished, this, &MyJobsPage::onJobsReply);
}

void MyJobsPage::onJobsReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    qDebug() << "Jobs reply — status:" << status << "body:" << body;

    if (reply->error() != QNetworkReply::NoError) {
        m_errorLabel->setText(tr("Failed to load jobs."));
        m_errorLabel->setVisible(true);
        return;
    }

    const QJsonArray jobs = QJsonDocument::fromJson(body).array();
    m_list->clear();

    if (jobs.isEmpty()) {
        m_emptyLabel->setVisible(true);
        return;
    }

    for (const QJsonValue &val : jobs) {
        const QJsonObject j = val.toObject();
        const int    jobId    = j["jobId"].toInt();
        const QString vehicle = j["vehicleDescription"].toString(tr("Unknown vehicle"));
        const QString customer= j["customerName"].toString(tr("Unknown"));
        const QString stage   = j["currentStage"].toString();
        const int    pct      = j["percentComplete"].toInt();

        auto *item = new QListWidgetItem(m_list);
        item->setText(QString("Job #%1  |  %2  |  %3  |  %4 (%5%)")
                          .arg(jobId).arg(customer).arg(vehicle).arg(stage).arg(pct));
        item->setData(Qt::UserRole, jobId);
        m_list->addItem(item);
    }
}

void MyJobsPage::onItemClicked(QListWidgetItem *item)
{
    if (!item) return;
    emit jobSelected(item->data(Qt::UserRole).toInt());
}