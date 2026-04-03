/**
 * @file ChatService.cpp
 * @brief Implementation of ChatService — handles conversation and message workflows by communicating with the backend API
 * @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
 */

#include "ChatService.h"

#include <QNetworkReply>
#include <QJsonDocument>

ChatService::ChatService(TorqueNetworkManager *network, QObject *parent)
    : QObject(parent), m_network(network)
{
}

void ChatService::loadConversations()
{
    // Keep transport concerns in TorqueNetworkManager and keep this service focused
    // on endpoint-level parsing/signals for chat-specific UI flows.
    QNetworkReply *reply = m_network->get("/messages");
    // Route this specific reply to a dedicated slot so each operation can parse
    // its own response shape without branching on URL/method later.
    connect(reply, &QNetworkReply::finished, this, &ChatService::onConversationsReply);
}

void ChatService::loadThread(const QString &conversationId)
{
    // Conversation ID is embedded in the resource path to match REST routing
    // on the server (GET /messages/{id}).
    QNetworkReply *reply = m_network->get("/messages/" + conversationId);
    connect(reply, &QNetworkReply::finished, this, &ChatService::onThreadReply);
}

void ChatService::sendMessage(const QString &conversationId, const QString &content)
{
    QJsonObject body;
    // Only send the field the server expects from client input; sender identity
    // is derived server-side from the JWT, not from this payload.
    body["content"] = content;
    // Compact JSON avoids extra whitespace in chat traffic without changing data.
    QByteArray payload = QJsonDocument(body).toJson(QJsonDocument::Compact);

    QNetworkReply *reply = m_network->post("/messages/" + conversationId, payload);
    connect(reply, &QNetworkReply::finished, this, &ChatService::onSendReply);
}

void ChatService::startConversation(int recipientId, const QString &content)
{
    QJsonObject body;
    // Server contract requires recipientId + initial content in one request so
    // conversation creation and first message happen as one backend operation.
    body["recipientId"] = recipientId;
    body["content"] = content;
    QByteArray payload = QJsonDocument(body).toJson(QJsonDocument::Compact);

    QNetworkReply *reply = m_network->post("/messages", payload);
    connect(reply, &QNetworkReply::finished, this, &ChatService::onStartConversationReply);
}

void ChatService::onConversationsReply()
{
    // sender() lets one slot safely recover the concrete reply that triggered it.
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    // Replies are QObject-based and must be released on the Qt event loop thread;
    // deleteLater() is safe even though we still read from reply in this scope.
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError)
    {
        // Request-scoped failures are surfaced here; cross-cutting auth/server
        // errors are handled globally by TorqueNetworkManager.
        emit errorOccurred(reply->errorString());
        return;
    }

    // This endpoint returns a JSON array of conversation summaries.
    const QJsonArray conversations = QJsonDocument::fromJson(reply->readAll()).array();
    emit conversationsLoaded(conversations);
}

void ChatService::onThreadReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError)
    {
        emit errorOccurred(reply->errorString());
        return;
    }

    // Thread payload is a structured object (participants + message list),
    // so we parse as object instead of array.
    const QJsonObject thread = QJsonDocument::fromJson(reply->readAll()).object();
    emit threadLoaded(thread);
}

void ChatService::onSendReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError)
    {
        emit errorOccurred(reply->errorString());
        return;
    }

    // Callers only need completion for optimistic UI refresh; no response body
    // is required in the current flow.
    emit messageSent();
}

void ChatService::onStartConversationReply()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError)
    {
        emit errorOccurred(reply->errorString());
        return;
    }

    // Server returns {"conversationId": ...}; emitting it lets the UI jump
    // directly into the new thread without refetching the full list first.
    const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
    int convId = obj["conversationId"].toInt();
    emit conversationStarted(convId);
}
