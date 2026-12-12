#pragma once

#include "QtTypes.h"
#include <QObject>
#include <QStringList>

namespace nexora {

// Main-thread API. One accepted start always ends in exactly one sessionEnded,
// including failed starts and cancellation. Consume only messageReceived for chat.
class IChatController : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    virtual bool isConnected() const = 0;
    virtual quint32 getCurrentUserId() const = 0;
    virtual ConnectionStatus status() const = 0;
    virtual QStringList endpoints() const = 0;
    virtual bool localOnly() const = 0;

public slots:
    virtual void startSession(SessionConfig config) = 0;
    virtual void sendMessage(QString text) = 0;
    virtual void disconnectSession() = 0;

signals:
    void messageReceived(Message message);
    void usersUpdated(UserList users);
    void connectionStatusChanged(ConnectionStatus status);
    void sessionStarted();
    void sessionEnded();
    void errorOccurred(QString message);
    void roomInfoUpdated(QString roomInfo);
    void currentUserUpdated(UserInfo user);
    void sendAccepted(quint64 requestId);
    void sendRejected(quint64 requestId, QString reason);
};

// Shared Qt lifetime and request handling, independent of the selected transport.
class ThreadedChatController : public IChatController {
    Q_OBJECT
public:
    ~ThreadedChatController() override;
    bool isConnected() const override { return status_ == ConnectionStatus::Connected; }
    quint32 getCurrentUserId() const override { return userId_; }
    ConnectionStatus status() const override { return status_; }
    QStringList endpoints() const override { return endpoints_; }
    bool localOnly() const override { return localOnly_; }

public slots:
    void startSession(SessionConfig config) override;
    void sendMessage(QString text) override;
    void disconnectSession() override;

protected:
    explicit ThreadedChatController(ChatSystem system, QObject *parent);

private:
    Q_SIGNAL void stopWorker();
    Q_SIGNAL void submit(quint64 requestId, QString text);

    void setStatus(ConnectionStatus status);
    void completeSession();
    const ChatSystem system_;
    ConnectionStatus status_ = ConnectionStatus::Disconnected;
    quint32 userId_ = 0;
    quint64 generation_ = 0;
    quint64 nextRequest_ = 0;
    quint64 pending_ = 0;
    QStringList endpoints_;
    QString finalError_;
    bool localOnly_ = false;
    CancelToken cancel_;
};

} // namespace nexora
