#pragma once

#include <QObject>
#include <QString>
#include <QJsonArray>
#include <QJsonObject>

#include "../api/TorqueNetworkManager.h"

class ChatService : public QObject
{
    Q_OBJECT

public:
    explicit ChatService(TorqueNetworkManager *network, QObject *parent = nullptr);

    /// @brief Load all conversations for the authenticated user.
    void loadConversations();

    /// @brief Load a full message thread for a conversation.
    void loadThread(const QString &conversationId);

    /// @brief Send a message to an existing conversation.
    void sendMessage(const QString &conversationId, const QString &content);

    /// @brief Start a new conversation with a recipient.
    void startConversation(int recipientId, const QString &content);

signals:
    void conversationsLoaded(const QJsonArray &conversations);
    void threadLoaded(const QJsonObject &thread);
    void messageSent();
    void conversationStarted(int conversationId);
    void errorOccurred(const QString &message);

private slots:
    void onConversationsReply();
    void onThreadReply();
    void onSendReply();
    void onStartConversationReply();

private:
    TorqueNetworkManager *m_network;
};
