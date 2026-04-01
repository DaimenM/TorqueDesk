//
// Created by Sviatoslav Kolodii on 2026-03-18.
//

#ifndef TORQUEDESK_MESSAGESPAGE_H
#define TORQUEDESK_MESSAGESPAGE_H

#include <QWidget>
#include <QString>
#include <QJsonArray>
#include <QJsonObject>
#include <QTimer>

class QVBoxLayout;
class QHBoxLayout;
class QListWidget;
class QListWidgetItem;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QStackedWidget;
class ChatService;

class MessagesPage : public QWidget{
Q_OBJECT

public:
    explicit MessagesPage(ChatService *chatService, QWidget *parent = nullptr);
    ~MessagesPage() override;
    void loadConversations();
    void stopPolling();

signals:
    void backRequested();

private slots:
    void onConversationSelected(QListWidgetItem *item);
    void onSendClicked();
    void onConversationsLoaded(const QJsonArray &conversations);
    void onThreadLoaded(const QJsonObject &thread);
    void onMessageSent();

private:
    void buildUI();
    void appendBubble(const QString &sender, const QString &body,bool isOwn);
    void clearThread();
    void setThreadVisible(bool visible);


    ChatService *m_chatService = nullptr;
    QString m_activeConversationId;

    QListWidget *m_conversationList = nullptr;
    QLabel *m_placeholderLabel = nullptr;

    QWidget *m_chatPanel = nullptr;

    QLabel * m_chatTitleLabel = nullptr;
    QWidget  *m_bubblesContainer = nullptr;
    QVBoxLayout *m_bubblesLayout = nullptr;
    QScrollArea *m_scrollArea = nullptr;
    QLineEdit *m_messageInput = nullptr;
    QPushButton *m_sendButton = nullptr, *m_backButton = nullptr;
    QStackedWidget *m_rightStack = nullptr;
    QTimer *m_pollTimer = nullptr;
};


#endif //TORQUEDESK_MESSAGESPAGE_H
