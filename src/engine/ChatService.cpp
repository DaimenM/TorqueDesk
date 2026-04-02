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

        // get the other participant id
        UserId otherId = (conv.participantA == userId) ? conv.participantB : conv.participantA;
        dto.participantId = otherId;

        // load participant name
        auto otherUser = db_->getUserRecordById(otherId);
        dto.participantName = otherUser ? otherUser->name : "Unknown";

        // load last message preview if present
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

    // set header name for the other participant
    UserId otherId = (conv->participantA == requestingUserId) ? conv->participantB : conv->participantA;
    auto otherUser = db_->getUserRecordById(otherId);
    thread.participantsName = otherUser ? otherUser->name : "Unknown";

    // load messages for this conversation
    auto messages = db_->listMessagesForConversation(conversationId);

    // cache sender names while iterating
    std::unordered_map<UserId, std::string> nameCache;
    for (const auto &msg : messages)
    {
        MessageDTO mdto;
        mdto.messageId = msg.id;
        mdto.senderId = msg.senderId;
        mdto.content = msg.content;
        mdto.createdAt = msg.createdAt;
        mdto.isOwn = (msg.senderId == requestingUserId);

        // reuse sender name if we already looked it up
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
    // use existing conversation if found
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

    // create the first message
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
