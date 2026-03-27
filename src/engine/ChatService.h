/**
 * @file ChatService.h
 * @brief Business logic for conversations and chat messages.
 */
#pragma once

#include "DatabaseManager.h"
#include "torquedesk/DTO.h"

#include <string>
#include <vector>

class ChatService
{
public:
    explicit ChatService(DatabaseManager *db);

    /// @brief List conversations for a user, enriched with participant name + last message preview.
    std::vector<ConversationDTO> listConversations(UserId userId);

    /// @brief Get a full conversation thread with all messages.
    ConversationThreadDTO getThread(ConversationId conversationId, UserId requestingUserId);

    /// @brief Send a message to an existing conversation.
    MessageId sendMessage(ConversationId conversationId, UserId senderId, const std::string &content);

    /// @brief Start a new conversation (or find existing) and send the first message.
    ConversationId startConversation(UserId senderId, UserId recipientId, const std::string &content);

    /// @brief Verify that a user is a participant in a conversation.
    bool isParticipant(ConversationId conversationId, UserId userId);

private:
    DatabaseManager *db_;
};
