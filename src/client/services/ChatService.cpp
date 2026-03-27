#include "ChatService.h"

#include <QNetworkReply>
#include <QJsonDocument>

ChatService::ChatService(TorqueNetworkManager *network, QObject *parent)
    : QObject(parent), m_network(network)
{
}

void ChatService::loadConversations()
{
    QNetworkReply *reply = m_network->get("/messages");
    connect(reply, &QNetworkReply::finished, this, &ChatService::onConversationsReply);
}

void ChatService::loadThread(const QString &conversationId)
{
    QNetworkReply *reply = m_network->get("/messages/" + conversationId);
    connect(reply, &QNetworkReply::finished, this, &ChatService::onThreadReply);
}

void ChatService::sendMessage(const QString &conversationId, const QString &content)
{
    QJsonObject body;
    body["content"] = content;
    QByteArray payload = QJsonDocument(body).toJson(QJsonDocument::Compact);

    QNetworkReply *reply = m_network->post("/messages/" + conversationId, payload);
    connect(reply, &QNetworkReply::finished, this, &ChatService::onSendReply);
}

void ChatService::startConversation(int recipientId, const QString &content)
{
    QJsonObject body;
    body["recipientId"] = recipientId;
    body["content"] = content;
    QByteArray payload = QJsonDocument(body).toJson(QJsonDocument::Compact);

    QNetworkReply *reply = m_network->post("/messages", payload);
    connect(reply, &QNetworkReply::finished, this, &ChatService::onStartConversationReply);
}

void ChatService::onConversationsReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        emit errorOccurred(reply->errorString());
        return;
    }

    const QJsonArray conversations = QJsonDocument::fromJson(reply->readAll()).array();
    emit conversationsLoaded(conversations);
}

void ChatService::onThreadReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        emit errorOccurred(reply->errorString());
        return;
    }

    const QJsonObject thread = QJsonDocument::fromJson(reply->readAll()).object();
    emit threadLoaded(thread);
}

void ChatService::onSendReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        emit errorOccurred(reply->errorString());
        return;
    }

    emit messageSent();
}

void ChatService::onStartConversationReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        emit errorOccurred(reply->errorString());
        return;
    }

    const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
    int convId = obj["conversationId"].toInt();
    emit conversationStarted(convId);
}
