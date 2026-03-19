//
// Created by Sviatoslav Kolodii on 2026-03-18.
//

#include "MessagesPage.h"


#include "../api/TorqueNetworkManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QListWidget>
#include <QListWidgetItem>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFont>
#include <QFrame>
#include <QScrollBar>

MessagesPage::MessagesPage(TorqueNetworkManager *network, QWidget *parent)
    : QWidget(parent), m_network(network)
{
    buildUI();
}

MessagesPage::~MessagesPage() = default;



void MessagesPage::buildUI(){
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout -> setContentsMargins(0,0,0,0);
    rootLayout -> setSpacing(0);

    auto *topBar = new QWidget(this);
    topBar->setFixedHeight(52);
    auto *topBarLayout = new QHBoxLayout(topBar);
    topBarLayout->setContentsMargins(16,8,16,8);

    m_backButton = new QPushButton(tr("Back"), topBar);
    m_backButton -> setFlat(true);

    auto *pageTitle = new QLabel(tr("Messages"), topBar);
    QFont f = pageTitle->font();
    f.setPointSize(f.pointSize() + 4);
    f.setBold(true);
    pageTitle -> setFont(f);

    topBarLayout->addWidget(m_backButton);
    topBarLayout -> addStretch();
    topBarLayout->addWidget(pageTitle);
    topBarLayout -> addStretch();

    rootLayout -> addWidget(topBar);


    auto *sep = new QFrame(this);
    sep ->setFrameShape(QFrame::HLine);
    sep->setFrameShadow(QFrame::Sunken);
    rootLayout ->addWidget(sep);


    auto *bodyLayout = new QHBoxLayout();
    bodyLayout->setContentsMargins(0,0,0,0);
    bodyLayout-> setSpacing(0);

    m_conversationList = new QListWidget(this);
    m_conversationList->setFixedWidth(220);
    m_conversationList->setAlternatingRowColors(true);

    m_rightStack = new QStackedWidget(this);

    m_placeholderLabel= new QLabel(tr ("Select a conversation"), m_rightStack);
    m_placeholderLabel->setAlignment(Qt::AlignCenter);
    m_placeholderLabel ->setStyleSheet("color: grey;");
    m_rightStack->addWidget(m_placeholderLabel);

    m_chatPanel  = new QWidget(m_rightStack );
    auto *chatLayout = new QVBoxLayout(m_chatPanel);
    chatLayout->setContentsMargins(12,12,12,12);
    chatLayout ->setSpacing (8);

    m_chatTitleLabel = new QLabel(m_chatPanel);
    QFont titleFont= m_chatTitleLabel -> font();
    titleFont.setBold(true);
    titleFont.setPointSize(titleFont.pointSize() + 2);
    m_chatTitleLabel->setFont(titleFont);
    chatLayout ->addWidget(m_chatTitleLabel);

    m_scrollArea  = new QScrollArea(m_chatPanel);
    m_scrollArea -> setWidgetResizable(true);
    m_scrollArea -> setFrameShape(QFrame::NoFrame);

    m_bubblesContainer = new QWidget();
    m_bubblesLayout = new QVBoxLayout(m_bubblesContainer);
    m_bubblesLayout -> setAlignment(Qt::AlignTop);
    m_bubblesLayout -> addSpacing(6);
    m_scrollArea->setWidget(m_bubblesContainer);
    chatLayout -> addWidget(m_scrollArea, 1);


    auto *inputRow = new QHBoxLayout();
    m_messageInput = new QLineEdit(m_chatPanel);
    m_messageInput->setPlaceholderText(tr("Type a message..."));
    m_messageInput -> setMinimumHeight(36);

    m_sendButton = new QPushButton(tr("Send"), m_chatPanel);
    m_sendButton->setMinimumHeight(36);


    inputRow->addWidget(m_messageInput, 1);
    inputRow -> addWidget(m_sendButton);
    chatLayout -> addLayout(inputRow);

    m_rightStack->addWidget(m_chatPanel);
    m_rightStack->setCurrentIndex(0);

    bodyLayout -> addWidget(m_conversationList);

    auto *divider = new QFrame(this);
    divider->setFrameShape(QFrame::VLine);
    divider->setFrameShadow(QFrame::Sunken);
    bodyLayout->addWidget(divider);

    bodyLayout->addWidget(m_rightStack, 1);
    rootLayout->addLayout(bodyLayout, 1);

    //Connections
    connect(m_backButton, &QPushButton::clicked, this, &MessagesPage::backRequested);
    connect(m_conversationList, &QListWidget::itemClicked, this, &MessagesPage::onConversationSelected);
    connect(m_sendButton, &QPushButton::clicked, this, &MessagesPage::onSendClicked);
    connect(m_messageInput, &QLineEdit::returnPressed, this, &MessagesPage::onSendClicked);
}

void MessagesPage::loadConversations(){
    m_conversationList->clear();
    setThreadVisible(false);

    QNetworkReply * reply = m_network -> get("/messages");
    connect (reply, &QNetworkReply::finished, this, &MessagesPage::onConversationsReply);
}

void MessagesPage::onConversationSelected(QListWidgetItem *item){
    if (!item) return;
    const QString id = item->data(Qt::UserRole).toString();
    loadThread(id);
}

void MessagesPage::onSendClicked(){
    const QString text = m_messageInput->text().trimmed();
    if (text.isEmpty() || m_activeConversationId.isEmpty()) return;

    QJsonObject body;
    body ["content"] = text;
    const QByteArray payload = QJsonDocument(body).toJson(QJsonDocument::Compact);

    QNetworkReply *reply = m_network -> post("/messages/" + m_activeConversationId, payload);
    connect(reply, &QNetworkReply::finished, this, &MessagesPage::onSendReply);

    m_messageInput -> clear();
    m_sendButton -> setEnabled(false);
}

void MessagesPage::onConversationsReply(){
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) return;

    const QJsonArray conversations = QJsonDocument::fromJson(reply -> readAll()).array();

    m_conversationList -> clear();
    for (const QJsonValue &val : conversations){
        const QJsonObject obj = val.toObject();
        const QString id      = obj["id"].toString();
        const QString name    = obj["participantName"].toString(tr("Unknown"));
        const QString preview = obj["lastMessage"].toString();

        auto *item = new QListWidgetItem(m_conversationList);
        item -> setText(name + "\n" + preview.left(40));
        item -> setData(Qt::UserRole, id);
        m_conversationList -> addItem(item);
    }
}

void MessagesPage::onThreadReply(){
    auto *reply = qobject_cast <QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    if (reply-> error() != QNetworkReply::NoError) return;

    const QJsonObject thread = QJsonDocument::fromJson(reply -> readAll()).object();
    m_chatTitleLabel->setText(thread["participantsName"].toString(tr("Conversation")));
    clearThread();

    const QJsonArray messages= thread ["messages"].toArray();
    for (const QJsonValue &val : messages) {
        const QJsonObject msg = val.toObject();
        const bool isOwn      = msg["isOwn"].toBool(false);
        const QString sender  = msg["senderName"].toString();
        const QString body    = msg["content"].toString();
        appendBubble(sender, body, isOwn);
    }

    QScrollBar *sb = m_scrollArea->verticalScrollBar();
    sb->setValue(sb->maximum());

    setThreadVisible(true);
}

void MessagesPage::onSendReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    m_sendButton->setEnabled(true);

    if (reply->error() != QNetworkReply::NoError) return;

    // Reload the thread to show the sent message
    loadThread(m_activeConversationId);
}


void MessagesPage::loadThread(const QString &conversationId)
{
    m_activeConversationId = conversationId;
    clearThread();

    QNetworkReply *reply = m_network->get("/messages/" + conversationId);
    connect(reply, &QNetworkReply::finished,
            this, &MessagesPage::onThreadReply);
}

void MessagesPage::appendBubble(const QString &sender,
                                const QString &body,
                                bool isOwn)
{
    auto *row = new QHBoxLayout();
    row->setContentsMargins(4, 2, 4, 2);

    auto *bubble = new QLabel(body);
    bubble->setWordWrap(true);
    bubble->setMaximumWidth(340);
    bubble->setContentsMargins(10, 6, 10, 6);
    bubble->setTextInteractionFlags(Qt::TextSelectableByMouse);

    if (isOwn) {
        bubble->setStyleSheet(
            "background-color: #0078d7; color: white; border-radius: 12px;");
        row->addStretch();
        row->addWidget(bubble);
    } else {
        bubble->setStyleSheet(
            "background-color: #e9e9e9; color: black; border-radius: 12px;");
        bubble->setToolTip(sender);
        row->addWidget(bubble);
        row->addStretch();
    }

    auto *rowWidget = new QWidget();
    rowWidget->setLayout(row);
    m_bubblesLayout->addWidget(rowWidget);
}

void MessagesPage::clearThread()
{
    while (QLayoutItem *item = m_bubblesLayout->takeAt(0)) {
        if (QWidget *w = item->widget()) w->deleteLater();
        delete item;
    }
}

void MessagesPage::setThreadVisible(bool visible)
{
    m_rightStack->setCurrentIndex(visible ? 1 : 0);
}