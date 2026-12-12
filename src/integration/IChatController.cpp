#include "IChatController.h"
#include "SessionWorker.h"

#include <QThread>
#include <QTimer>
#include <utility>

namespace nexora {

ThreadedChatController::ThreadedChatController(ChatSystem system, QObject *parent)
    : IChatController(parent), system_(system)
{
}

ThreadedChatController::~ThreadedChatController()
{
    // Normal window close waits asynchronously for sessionEnded. If the facade
    // disappears early, the independently owned thread can still clean itself up.
    if (cancel_) {
        cancel_->store(true);
        emit stopWorker();
    }
}

void ThreadedChatController::setStatus(ConnectionStatus status)
{
    if (status_ == status) return;
    status_ = status;
    emit connectionStatusChanged(status);
}

void ThreadedChatController::startSession(SessionConfig config)
{
    if (status_ != ConnectionStatus::Disconnected) return;
    config.system = system_;
    cancel_ = std::make_shared<std::atomic_bool>(false);
    const auto generation = ++generation_;
    auto *worker = new SessionWorker(std::move(config), cancel_);
    auto *thread = new QThread;
    thread->setObjectName(system_ == ChatSystem::Network ? "TCP session" : "IPC session");
    worker->moveToThread(thread);

    // One connected worker per generation. No pointer to the worker is needed
    // after startup, even when the worker exits first after a remote disconnect.
    connect(thread, &QThread::started, worker, &SessionWorker::start, Qt::QueuedConnection);
    connect(this, &ThreadedChatController::stopWorker, worker, &SessionWorker::stop, Qt::QueuedConnection);
    connect(this, &ThreadedChatController::submit, worker, &SessionWorker::send, Qt::QueuedConnection);
    connect(thread, &QThread::finished, worker, &QObject::deleteLater);
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);

    connect(worker, &SessionWorker::ready, this,
            [this, generation](UserInfo user, QString info, QStringList endpoints, bool localOnly) {
        // A slot can enter a nested Qt event loop. Recheck the generation after
        // every signal before touching any state that could belong to a new room.
        const auto opening = [this, generation] {
            return generation == generation_ && status_ == ConnectionStatus::Connecting;
        };
        if (!opening()) return;
        userId_ = user.userId;
        endpoints_ = std::move(endpoints);
        localOnly_ = localOnly;
        emit currentUserUpdated(user);
        if (!opening()) return;
        emit roomInfoUpdated(info);
        if (!opening()) return;
        setStatus(ConnectionStatus::Connected);
        if (generation == generation_ && isConnected()) emit sessionStarted();
    });
    const auto live = [this, generation] { return generation_ == generation && isConnected(); };
    connect(worker, &SessionWorker::message, this, [this, live](Message message) {
        if (live()) emit messageReceived(std::move(message));
    });
    connect(worker, &SessionWorker::users, this, [this, live](UserList users) {
        if (live()) emit usersUpdated(std::move(users));
    });
    connect(worker, &SessionWorker::error, this, [this, live](QString text) {
        if (live()) emit errorOccurred(text);
    });
    connect(worker, &SessionWorker::sendResult, this,
            [this, live](quint64 requestId, QString reason) {
        if (!live() || !pending_ || pending_ != requestId) return;
        pending_ = 0;
        if (reason.isEmpty()) emit sendAccepted(requestId);
        else emit sendRejected(requestId, reason);
    });
    connect(worker, &SessionWorker::stopped, this, [this, generation](QString reason) {
        if (generation == generation_ && status_ != ConnectionStatus::Disconnecting)
            finalError_ = reason;
    });
    connect(thread, &QThread::finished, this, [this, generation] {
        if (generation == generation_) completeSession();
    });

    thread->start();
    setStatus(ConnectionStatus::Connecting);
}

void ThreadedChatController::sendMessage(QString text)
{
    if (pending_) return; // The composer permits one unacknowledged request.
    const auto id = ++nextRequest_;
    if (!isConnected()) {
        emit sendRejected(id, tr("Connect to a room before sending."));
        return;
    }
    pending_ = id;
    emit submit(id, std::move(text));

    // A TCP peer can silently vanish while a complete frame awaits an echo.
    // Never retry an uncertain send, which could duplicate an accepted message.
    if (system_ == ChatSystem::Network) {
        QTimer::singleShot(2 * TimeoutMs, this, [this, id] {
            if (!isConnected() || pending_ != id) return;
            finalError_ = tr("The server did not confirm the message. Delivery is unknown. Reconnect to continue.");
            disconnectSession();
        });
    }
}

void ThreadedChatController::disconnectSession()
{
    if (!cancel_ || status_ == ConnectionStatus::Disconnecting) return;
    cancel_->store(true);
    emit stopWorker();
    setStatus(ConnectionStatus::Disconnecting);
}

void ThreadedChatController::completeSession()
{
    cancel_.reset();
    userId_ = 0;
    endpoints_.clear();
    localOnly_ = false;
    pending_ = 0;
    if (!finalError_.isEmpty()) {
        setStatus(ConnectionStatus::Error);
        emit errorOccurred(std::exchange(finalError_, QString()));
    }
    setStatus(ConnectionStatus::Disconnected);
    emit sessionEnded();
}

} // namespace nexora
