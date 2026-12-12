#include "network/server/TcpServer.h"
#include "network/client/TcpClient.h"
#include "local/LocalChatSession.h"
#include "SessionWorker.h"

#include <QDebug>
#include <QNetworkInterface>
#include <QThread>
#include <utility>

namespace nexora {
namespace {

QString description(const char *operation, const Result &result)
{
    if (result) return {};
    // Native details may contain private data. Keep logs limited to operation/code.
    qWarning() << operation << "failed with code" << static_cast<int>(result.code);
    return result.message.empty() ? QStringLiteral("The session failed. Please try again.")
                                  : QString::fromUtf8(result.message);
}

QStringList hostEndpoints(int port)
{
    QStringList lan, other;
    for (const auto &adapter : QNetworkInterface::allInterfaces()) {
        const auto flags = adapter.flags();
        if (!(flags & QNetworkInterface::IsUp) || !(flags & QNetworkInterface::IsRunning) ||
            (flags & QNetworkInterface::IsLoopBack)) continue;
        for (const auto &entry : adapter.addressEntries()) {
            const auto ip = entry.ip();
            if (ip.protocol() != QAbstractSocket::IPv4Protocol || ip.isLoopback() ||
                ip.isMulticast() || !ip.toIPv4Address() || ip == QHostAddress::Broadcast) continue;
            const quint32 address = ip.toIPv4Address();
            const bool privateAddress = (address >> 24) == 10 ||
                                        (address >> 20) == 0xac1 || (address >> 16) == 0xc0a8;
            (privateAddress ? lan : other).append(ip.toString() + ':' + QString::number(port));
        }
    }
    lan.append(other);
    lan.removeDuplicates();
    return lan;
}

Result unexpectedFailure()
{
    return Result::fail(ErrorCode::ResourceError, "An unexpected session error occurred. Please reconnect.");
}

} // namespace

SessionWorker::SessionWorker(SessionConfig config, CancelToken cancel)
    : config_(std::move(config)), cancel_(std::move(cancel))
{
}

SessionWorker::~SessionWorker() = default;

Callbacks SessionWorker::callbacks()
{
    // This context outlives native threads. Even a synchronous startup callback
    // is posted to our event loop, so ready is emitted before any initial data.
    Callbacks cb;
    cb.onMessage = [this](Message value) {
        QMetaObject::invokeMethod(this, [this, value = std::move(value)]() mutable {
            if (active_) emit message(std::move(value));
        }, Qt::QueuedConnection);
    };
    cb.onUsers = [this](UserList value) {
        QMetaObject::invokeMethod(this, [this, value = std::move(value)]() mutable {
            if (active_) emit users(std::move(value));
        }, Qt::QueuedConnection);
    };
    cb.onError = [this](Result failure) {
        QMetaObject::invokeMethod(this, [this, failure = std::move(failure)] {
            if (active_) emit error(description("session", failure));
        }, Qt::QueuedConnection);
    };
    cb.onEnded = [this](Result reason) {
        QMetaObject::invokeMethod(this, [this, reason = std::move(reason)] {
            if (active_) finish(reason ? Result::fail(ErrorCode::RoomClosed, "The host closed the room.")
                                       : reason);
        }, Qt::QueuedConnection);
    };
    cb.onSendResult = [this](uint64_t requestId, Result result) {
        QMetaObject::invokeMethod(this, [this, requestId, result = std::move(result)] {
            if (active_) emit sendResult(requestId, description("send", result));
        }, Qt::QueuedConnection);
    };
    return cb;
}

Result SessionWorker::open(UserInfo &user, QString &info, QStringList &endpoints, bool &localOnly)
{
    if (!config_.username.isValidUtf16())
        return Result::fail(ErrorCode::InvalidInput, "The username contains an invalid character.");
    const auto name = trim(config_.username.toStdString());
    if (auto validation = validateUsername(name); !validation) return validation;
    const bool host = config_.role == UserRole::Host;
    if (config_.system == ChatSystem::Network) {
        if (auto validation = validatePort(config_.port); !validation) return validation;
        const auto ip = host ? std::string("127.0.0.1") : config_.serverIp.trimmed().toStdString();
        if (auto validation = validateIPv4(ip); !validation) return validation;
        if (host) {
            server_ = std::make_unique<TcpServer>();
            if (auto result = server_->start(config_.port); !result) return result;
        }
        client_ = std::make_unique<TcpClient>();
        client_->setCallbacks(callbacks());
        auto result = client_->connectToServer(ip, config_.port, name,
                                               host ? server_->hostToken() : std::string{}, cancel_);
        if (!result) return result;
        user = {client_->getClientId(), name, config_.role, true};
        if (host) {
            endpoints = hostEndpoints(config_.port);
            localOnly = endpoints.isEmpty();
        }
        if (endpoints.isEmpty())
            endpoints.append(QString::fromStdString(ip) + ':' + QString::number(config_.port));
        info = endpoints.first();
    } else {
        const auto room = host ? generateRoomId() : config_.roomId.trimmed().toStdString();
        if (auto validation = validateRoomId(room); !validation) return validation;
        local_ = std::make_unique<LocalChatSession>();
        local_->setCallbacks(callbacks());
        auto result = host ? local_->hostRoom(name, room, cancel_)
                           : local_->joinRoom(name, room, cancel_);
        if (!result) return result;
        user = {local_->getUserId(), name, config_.role, true};
        info = QString::fromStdString(local_->getRoomId());
    }
    return Result::success();
}

void SessionWorker::start()
{
    if (finished_ || active_) return;
    if (cancel_->load()) return stop();
    try {
        UserInfo user;
        QString info;
        QStringList endpoints;
        bool localOnly = false;
        auto result = open(user, info, endpoints, localOnly);
        if (!result || cancel_->load()) return finish(result);
        active_ = true;
        emit ready(user, info, endpoints, localOnly);
    } catch (...) {
        finish(unexpectedFailure());
    }
}

void SessionWorker::send(quint64 requestId, QString text)
{
    if (!active_ || cancel_->load()) return;
    try {
        const auto bytes = text.toStdString();
        auto result = text.isValidUtf16() ? validateMessage(bytes)
                                          : Result::fail(ErrorCode::InvalidInput,
                                                         "The message contains an invalid character.");
        if (result) result = client_ ? client_->sendMessage(bytes, requestId)
                                     : local_->sendMessage(bytes, requestId);
        // A successful return only means the request was submitted. Acceptance
        // comes through onSendResult after server echo or IPC commit.
        if (!result) emit sendResult(requestId, description("submit", result));
    } catch (...) {
        finish(unexpectedFailure());
    }
}

void SessionWorker::stop()
{
    finish(Result::success());
}

void SessionWorker::finish(Result result)
{
    if (finished_) return;
    finished_ = true;
    active_ = false;
    try {
        if (server_) server_->stop();
        if (client_) client_->disconnect();
        if (local_) local_->disconnect();
    } catch (...) {
        qWarning() << "Native session shutdown failed";
        result = unexpectedFailure();
    }
    // Release all native resources before signaling completion. No future native
    // callback can enqueue work after the final receiver has been joined.
    local_.reset();
    client_.reset();
    server_.reset();
    emit stopped(cancel_->load() ? QString{} : description("session", result));
    QThread::currentThread()->quit();
}

} // namespace nexora
