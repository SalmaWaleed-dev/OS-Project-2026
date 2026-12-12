#pragma once

#include "common/Message.h"
#include "common/UserInfo.h"
#include <QWidget>

class QHBoxLayout;
class QLabel;
class QPushButton;
class QScrollArea;
class QVBoxLayout;

namespace nexora {
class ChatInput;
class MessageBubble;
class StatusIndicator;
class UserItem;

class ChatPage final : public QWidget {
    Q_OBJECT
public:
    explicit ChatPage(QWidget *parent = nullptr);
    void setChatSystem(ChatSystem system);
    void setCurrentUser(UserInfo user);
    void updateUsers(UserList users);
    void updateConnectionStatus(ConnectionStatus status);
    void updateRoomInfo(QString details);
    void displayMessage(Message message);
    void addSystemMessage(QString text);
    void clearChat();
    void setInputEnabled(bool enabled);
    void sendFinished(bool accepted);
    void scrollToBottom();
    static constexpr int HistoryLimit = 300;

signals:
    void sendMessageRequested(QString text);
    void disconnectRequested();
    void backRequested();
    void detailsRequested();

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void showEvent(QShowEvent *) override;
    bool eventFilter(QObject *, QEvent *) override;

private:
    void applySystemTheme();
    void layoutUsers();
    int firstBubbleTop() const;
    void resizeMessageArea();
    void layoutMessages();
    bool nearBottom() const;

    ChatSystem currentSystem_ = ChatSystem::Network;
    UserInfo currentUser_;
    ConnectionStatus status_ = ConnectionStatus::Disconnected;
    qreal scale_ = 1;
    QVBoxLayout *outer_, *conversation_;
    QHBoxLayout *header_, *columns_, *composer_;
    QPushButton *back_, *disconnect_;
    StatusIndicator *profile_, *active_, *footer_;
    QLabel *usersTitle_;
    QScrollArea *users_, *messages_;
    ChatInput *input_;
    QList<UserItem*> userItems_;
    QList<MessageBubble*> bubbles_;
    uint64_t lastMessageId_ = 0;
};
}
