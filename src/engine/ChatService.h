/**
 * @file ChatService.h
 * @brief Service-layer chat workflows for conversations and messages.
 * @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
 */
#pragma once

#include "DatabaseManager.h"
#include "torquedesk/DTO.h"

#include <string>
#include <vector>

/**
 * @brief Service for conversation list, thread reads, and message posting.
 *
 * @details ChatService composes DatabaseManager chat primitives into the
 * workflows used by the HTTP layer: listing conversation summaries, fetching a
 * full thread, sending a message, and starting a new conversation. It also
 * enforces participant checks for protected operations and maps DB records into
 * frontend-facing DTO shapes.
 *
 * @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
 */
class ChatService
{
public:
    /**
     * @brief Constructs a chat service backed by a shared database manager.
     *
     * @details The manager is injected by the server's service context and is
     * not owned by ChatService. The pointer is stored directly and expected to
     * remain valid for the service lifetime.
     *
     * @param db Pointer to the shared DatabaseManager instance.
     * @return None.
     */
    explicit ChatService(DatabaseManager *db);

    /**
     * @brief Lists all conversations visible to a user.
     *
     * @details Reads all conversation rows where the user appears in either
     * participant slot, in the order returned by DatabaseManager
     * (currently newest conversation records first by createdAt). Each summary
     * is enriched with the counterpart participant's display name and, when
     * available, the latest message preview.
     *
     * @param userId User requesting their conversation list.
     * @return A vector of conversation summary DTOs.
     * @throws std::runtime_error If an underlying database operation fails.
     */
    std::vector<ConversationDTO> listConversations(UserId userId);

    /**
     * @brief Retrieves a full conversation thread for an authorized participant.
     *
     * @details Verifies that the target conversation exists and that the
     * requesting user is one of its participants before returning the ordered
     * message thread and participant display metadata. Message ordering follows
     * DatabaseManager::listMessagesForConversation (currently createdAt ASC).
     *
     * @param conversationId Conversation identifier to load.
     * @param requestingUserId User attempting to access the conversation.
     * @return A thread DTO containing participant information and message history.
     * @throws std::runtime_error If the conversation does not exist or access is denied.
     * @throws std::runtime_error If an underlying database operation fails.
     */
    ConversationThreadDTO getThread(ConversationId conversationId, UserId requestingUserId);

    /**
     * @brief Sends a new message into an existing conversation.
     *
     * @details Enforces participant membership before persisting the message so
     * only authorized users can post into the thread. Message content is passed
     * through as-is to the persistence layer.
     *
     * @param conversationId Target conversation identifier.
     * @param senderId User sending the message.
     * @param content Message body text.
     * @return The identifier of the created message record.
     * @throws std::runtime_error If the sender is not a conversation participant.
     * @throws std::runtime_error If the database insert fails.
     */
    MessageId sendMessage(ConversationId conversationId, UserId senderId, const std::string &content);

    /**
     * @brief Starts a conversation between two users and posts an initial message.
     *
     * @details Attempts to find an existing two-party conversation for the same
     * user pair first (pair matching is order-insensitive at the database
     * layer). If none exists, creates a new conversation record, then appends
     * the supplied content as a message in that conversation.
     *
     * @param senderId User authoring the first message.
     * @param recipientId User receiving the first message.
     * @param content Initial message body text.
     * @return The conversation identifier (existing or newly created).
     * @throws std::runtime_error If conversation lookup/creation or message
     *         insertion fails.
     */
    ConversationId startConversation(UserId senderId, UserId recipientId, const std::string &content);

    /**
     * @brief Checks whether a user belongs to a conversation.
     *
     * @details Performs a lightweight membership lookup used by mutating chat
     * operations to guard against unauthorized access. If the conversation is
     * missing, returns false.
     *
     * @param conversationId Conversation identifier to inspect.
     * @param userId User identifier to verify against participant slots.
     * @return True when the user is a participant; otherwise false.
     * @throws std::runtime_error If the conversation lookup fails.
     */
    bool isParticipant(ConversationId conversationId, UserId userId);

private:
    DatabaseManager *db_; /**< Shared database dependency used for chat persistence. */
};
