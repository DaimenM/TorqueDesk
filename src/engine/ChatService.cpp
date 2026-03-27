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
    auto conversations = db_->listConversationsForUser(userId);
    std::vector<ConversationDTO> result;
    result.reserve(conversations.size());

    for (const auto &conv : conversations)
    {
        ConversationDTO dto;
        dto.id = conv.id;

        // Determine the other participant
        UserId otherId = (conv.participantA == userId) ? conv.participantB : conv.participantA;
        dto.participantId = otherId;

        // Resolve display name
        auto otherUser = db_->getUserRecordById(otherId);
        dto.participantName = otherUser ? otherUser->name : "Unknown";

        // Get last message preview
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
    auto conv = db_->getConversationById(conversationId);
    if (!conv)
        throw std::runtime_error("Conversation not found");

    if (conv->participantA != requestingUserId && conv->participantB != requestingUserId)
        throw std::runtime_error("Not a participant in this conversation");

    ConversationThreadDTO thread;
    thread.conversationId = conversationId;

    // Resolve the other participant's name for the header
    UserId otherId = (conv->participantA == requestingUserId) ? conv->participantB : conv->participantA;
    auto otherUser = db_->getUserRecordById(otherId);
    thread.participantsName = otherUser ? otherUser->name : "Unknown";

    // Load messages and enrich with sender names
    auto messages = db_->listMessagesForConversation(conversationId);

    // Cache user names (only two participants in a conversation)
    std::unordered_map<UserId, std::string> nameCache;
    for (const auto &msg : messages)
    {
        MessageDTO mdto;
        mdto.messageId = msg.id;
        mdto.senderId = msg.senderId;
        mdto.content = msg.content;
        mdto.createdAt = msg.createdAt;
        mdto.isOwn = (msg.senderId == requestingUserId);

        // Resolve sender name with cache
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
    if (!isParticipant(conversationId, senderId))
        throw std::runtime_error("Not a participant in this conversation");

    return db_->createMessage(conversationId, senderId, content);
}

ConversationId ChatService::startConversation(UserId senderId, UserId recipientId, const std::string &content)
{
    // Find or create the conversation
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

    // Send the initial message
    db_->createMessage(convId, senderId, content);
    return convId;
}

bool ChatService::isParticipant(ConversationId conversationId, UserId userId)
{
    auto conv = db_->getConversationById(conversationId);
    if (!conv)
        return false;
    return conv->participantA == userId || conv->participantB == userId;
}
