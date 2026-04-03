/**
 * @file ChatService.cpp
 * @brief Business logic for conversations and chat messages.
 */
#include "ChatService.h"

#include <stdexcept>
#include <unordered_map>

ChatService::ChatService(DatabaseManager *db) : db_(db) {}

std::vector<ConversationDTO> ChatService::listConversations(UserId userId)
{
    // Pull all conversations containing userId. DatabaseManager currently orders
    // these rows by conversation createdAt descending.
    auto conversations = db_->listConversationsForUser(userId);
    std::vector<ConversationDTO> result;
    // Reserve once so DTO push_back operations do not repeatedly reallocate.
    result.reserve(conversations.size());

    for (const auto &conv : conversations)
    {
        ConversationDTO dto;
        dto.id = conv.id;

        // Conversations are stored as a two-participant pair, so derive the
        // counterpart participant relative to the current user.
        UserId otherId = (conv.participantA == userId) ? conv.participantB : conv.participantA;
        dto.participantId = otherId;

        // Resolve display name from the users table at read time. If the user
        // row is unavailable, preserve a usable fallback label.
        auto otherUser = db_->getUserRecordById(otherId);
        dto.participantName = otherUser ? otherUser->name : "Unknown";

        // Last-message preview is optional: conversations with no messages leave
        // preview fields at their default empty values.
        auto lastMsg = db_->getLastMessage(conv.id);
        if (lastMsg)
        {
            dto.lastMessage = lastMsg->content;
            dto.lastMessageAt = lastMsg->createdAt;
        }

        result.push_back(std::move(dto));
    }
    return result;
}

ConversationThreadDTO ChatService::getThread(ConversationId conversationId, UserId requestingUserId)
{
    // Validate conversation existence before any participant checks.
    auto conv = db_->getConversationById(conversationId);
    if (!conv)
        throw std::runtime_error("Conversation not found");

    // Reject non-participants before exposing thread metadata or message content.
    if (conv->participantA != requestingUserId && conv->participantB != requestingUserId)
        throw std::runtime_error("Not a participant in this conversation");

    ConversationThreadDTO thread;
    thread.conversationId = conversationId;

    // Thread metadata exposes the counterpart participant's display name.
    UserId otherId = (conv->participantA == requestingUserId) ? conv->participantB : conv->participantA;
    auto otherUser = db_->getUserRecordById(otherId);
    thread.participantsName = otherUser ? otherUser->name : "Unknown";

    // DatabaseManager currently returns messages ordered by createdAt ascending.
    auto messages = db_->listMessagesForConversation(conversationId);

    // Cache sender-name lookups by senderId to avoid repeated user queries.
    std::unordered_map<UserId, std::string> nameCache;
    for (const auto &msg : messages)
    {
        MessageDTO mdto;
        mdto.messageId = msg.id;
        mdto.senderId = msg.senderId;
        mdto.content = msg.content;
        mdto.createdAt = msg.createdAt;
        // Mark message ownership relative to the requesting user.
        mdto.isOwn = (msg.senderId == requestingUserId);

        // Reuse cached sender names; query once per distinct sender otherwise.
        auto it = nameCache.find(msg.senderId);
        if (it != nameCache.end())
        {
            mdto.senderName = it->second;
        }
        else
        {
            auto user = db_->getUserRecordById(msg.senderId);
            std::string name = user ? user->name : "Unknown";
            nameCache[msg.senderId] = name;
            mdto.senderName = name;
        }

        thread.messages.push_back(std::move(mdto));
    }
    return thread;
}

MessageId ChatService::sendMessage(ConversationId conversationId, UserId senderId, const std::string &content)
{
    // Enforce that only conversation participants can append messages.
    if (!isParticipant(conversationId, senderId))
        throw std::runtime_error("Not a participant in this conversation");

    // Message validation/constraints beyond membership are handled by the DB layer.
    return db_->createMessage(conversationId, senderId, content);
}

ConversationId ChatService::startConversation(UserId senderId, UserId recipientId, const std::string &content)
{
    // Conversation identity is the user pair; findConversation normalizes pair
    // ordering, so lookup is order-insensitive for sender/recipient.
    auto existing = db_->findConversation(senderId, recipientId);
    ConversationId convId;
    if (existing)
    {
        convId = existing->id;
    }
    else
    {
        convId = db_->createConversation(senderId, recipientId);
    }

    // Append the supplied content as a message in whichever conversation was
    // selected above. This is a second DB write and is not wrapped in a
    // transaction with conversation creation.
    db_->createMessage(convId, senderId, content);
    return convId;
}

bool ChatService::isParticipant(ConversationId conversationId, UserId userId)
{
    // Nonexistent conversation maps to false for simple membership checks.
    auto conv = db_->getConversationById(conversationId);
    if (!conv)
        return false;
    return conv->participantA == userId || conv->participantB == userId;
}
