//
// Created by Sviatoslav Kolodii on 2026-03-18.
//

#ifndef TORQUEDESK_MESSAGESPAGE_H
#define TORQUEDESK_MESSAGESPAGE_H

#include <QWidget>
#include <QString>
#include <QJsonArray>

class QVBoxLayout;
class QHBoxLayout;
class QListWidget;
class QListWidgetItem;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QStackedWidget;
class TorqueNetworkManager;

class MessagesPage : public QWidget{
Q_OBJECT

public:
    explicit MessagesPage(TorqueNetworkManager *network, QWidget *parent = nullptr);
    ~MessagesPage() override;
    void loadConversations();

signals:
    void backRequested();

private slots:
    void onConversationSelected(QListWidgetItem *item);
    void onSendClicked();
    void onConversationsReply();
    void onThreadReply();
    void onSendReply();

private:
    void buildUI();
    void loadThread(const QString &conversationId);
    void appendBubble(const QString &sender, const QString &body,bool isOwn);
    void clearThread();
    void setThreadVisible(bool visible);


    TorqueNetworkManager *m_network = nullptr;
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
};


#endif //TORQUEDESK_MESSAGESPAGE_H