#pragma once

#include "QtTypes.h"
#include <QObject>
#include <QStringList>

namespace nexora {

class TcpServer;
class TcpClient;
class LocalChatSession;

// One worker per session. It owns the native objects and joins their receiver
// threads before it exits its Qt event loop. No native handle reaches a widget.
class SessionWorker final : public QObject {
    Q_OBJECT
public:
    SessionWorker(SessionConfig config, CancelToken cancel);
    ~SessionWorker() override;

public slots:
    void start();
    void send(quint64 requestId, QString text);
    void stop();

signals:
    void ready(UserInfo user, QString roomInfo, QStringList endpoints, bool localOnly);
    void message(Message value);
    void users(UserList list);
    void error(QString text);
    void sendResult(quint64 requestId, QString error);
    void stopped(QString error);

private:
    Result open(UserInfo &user, QString &info, QStringList &endpoints, bool &localOnly);
    Callbacks callbacks();
    void finish(Result result);

    SessionConfig config_;
    CancelToken cancel_;
    bool active_ = false;
    bool finished_ = false;
    std::unique_ptr<TcpServer> server_;
    std::unique_ptr<TcpClient> client_;
    std::unique_ptr<LocalChatSession> local_;
};

} // namespace nexora
