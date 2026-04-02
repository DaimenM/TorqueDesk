/**
 * @file ChatService.h
 * @brief Business logic for conversations and chat messages.
 * @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
 */
#pragma once

#include "DatabaseManager.h"
#include "torquedesk/DTO.h"

#include <string>
#include <vector>

/// @brief Service for conversation list, thread reads, and message sending.
/// @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
class ChatService
{
public:
    /// @brief Construct the chat service with a database dependency.
    /// @param db Pointer to the shared DatabaseManager.
    explicit ChatService(DatabaseManager *db);

    /// @brief List conversations for a user, enriched with participant name + last message preview.
    /// @param userId User requesting their conversation list.
    /// @return Vector of conversation summaries.
    std::vector<ConversationDTO> listConversations(UserId userId);

    /// @brief Get a full conversation thread with all messages.
    /// @param conversationId Conversation to fetch.
    /// @param requestingUserId User requesting access to the thread.
    /// @return Conversation thread with participant header and messages.
    /// @throws std::runtime_error If the conversation is missing or access is denied.
    ConversationThreadDTO getThread(ConversationId conversationId, UserId requestingUserId);

    /// @brief Send a message to an existing conversation.
    /// @param conversationId Target conversation.
    /// @param senderId User sending the message.
    /// @param content Message body.
    /// @return Created message id.
    /// @throws std::runtime_error If the sender is not a participant.
    MessageId sendMessage(ConversationId conversationId, UserId senderId, const std::string &content);

    /// @brief Start a new conversation (or find existing) and send the first message.
    /// @param senderId User sending the first message.
    /// @param recipientId User receiving the first message.
    /// @param content Initial message body.
    /// @return Conversation id for the reused or newly created conversation.
    ConversationId startConversation(UserId senderId, UserId recipientId, const std::string &content);

    /// @brief Verify that a user is a participant in a conversation.
    /// @param conversationId Conversation to check.
    /// @param userId User to validate against the participants.
    /// @return True if the user is a participant.
    bool isParticipant(ConversationId conversationId, UserId userId);

private:
    DatabaseManager *db_; ///< Shared DB instance.
};
