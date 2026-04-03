/**
 * @file ChatService.h
 * @brief Declaration of ChatService — client-side service for conversation and message workflows.
 * @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
 */

#pragma once

#include <QObject>
#include <QString>
#include <QJsonArray>
#include <QJsonObject>

#include "../api/TorqueNetworkManager.h"

/**
 * @brief Client-side service for chat operations.
 *
 * @details ChatService provides methods to load conversation summaries, fetch full message threads, send messages, and start new conversations by communicating with the backend API through TorqueNetworkManager. It emits signals when operations complete successfully or when errors occur, allowing UI components to react accordingly.
 *
 */
class ChatService : public QObject
{
    Q_OBJECT

public:
    /**
     * @brief Constructs the ChatService with a reference to the network manager.
     *
     * @details The network manager is used to perform API calls for all chat-related operations. The service connects to the finished signals of the network replies to handle responses and emit appropriate signals for the UI layer.
     *
     * @param network Pointer to the TorqueNetworkManager instance used for API communication.
     * @param parent Optional QObject parent for memory management; defaults to nullptr.
     * @return None.
     */
    explicit ChatService(TorqueNetworkManager *network, QObject *parent = nullptr);

    /**
     * @brief Load the list of conversations for the current user.
     *
     * @details Initiates an API call to fetch conversation summaries. On success, emits conversationsLoaded with the retrieved data; on failure, emits errorOccurred with an error message.
     *
     * @return None.
     */
    void loadConversations();

    /**
     * @brief Load the full message thread for a specific conversation.
     *
     * @details Initiates an API call to fetch the message history and participant information for the specified conversation. On success, emits threadLoaded with the thread data; on failure, emits errorOccurred with an error message.
     *
     * @param conversationId The identifier of the conversation to load.
     * @return None.
     */
    void loadThread(const QString &conversationId);

    /**
     * @brief Send a message in an existing conversation.
     *
     * @details Initiates an API call to post a new message to the specified conversation. On success, emits messageSent; on failure, emits errorOccurred with an error message.
     *
     * @param conversationId The identifier of the conversation to which the message will be sent.
     * @param content The text content of the message to send.
     * @return None.
     */
    void sendMessage(const QString &conversationId, const QString &content);

    /**
     * @brief Start a new conversation with a recipient and an initial message.
     *
     * @details Initiates an API call to create a new conversation with the specified recipient and sends the initial message as part of the conversation creation. On success, emits conversationStarted with the new conversation's identifier; on failure, emits errorOccurred with an error message.
     *
     * @param recipientId The user identifier of the conversation recipient.
     * @param content The text content of the initial message to send in the new conversation.
     * @return None.
     */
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
