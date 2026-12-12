#include "integration/LocalChatController.h"
#include "integration/NavigationController.h"
#include "integration/NetworkChatController.h"
#include "local/IpcNames.h"
#include "local/synchronization/Semaphore.h"

#include <QSignalSpy>
#include <QStackedWidget>
#include <QTcpServer>
#include <QTest>
#include <QThread>

using namespace nexora;

namespace {

std::unique_ptr<IChatController> controller(ChatSystem system)
{
    if (system == ChatSystem::Network) return std::make_unique<NetworkChatController>();
    return std::make_unique<LocalChatController>();
}

int availablePort()
{
    QTcpServer reservation;
    if (!reservation.listen(QHostAddress::LocalHost, 0)) return 0;
    return reservation.serverPort();
}

} // namespace

class IntegrationTests : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        registerMetaTypes();
    }

    void navigation()
    {
        QStackedWidget stack;
        for (int i = 0; i < 5; ++i) stack.addWidget(new QWidget);
        NavigationController nav(&stack);
        QSignalSpy confirmations(&nav, &NavigationController::disconnectConfirmationRequired);
        QSignalSpy cancellations(&nav, &NavigationController::cancellationRequired);
        nav.openLocalSetup();
        QCOMPARE(nav.selectedSystem(), ChatSystem::Local);
        QCOMPARE(stack.currentIndex(), static_cast<int>(Page::Setup));
        nav.setConnecting(true);
        nav.goBack();
        QCOMPARE(cancellations.size(), 1);
        QCOMPARE(nav.currentPage(), Page::Setup);
        nav.sessionEnded();
        QCOMPARE(nav.currentPage(), Page::Home);
        nav.openNetworkSetup();
        nav.setConnecting(true);
        nav.openChat();
        nav.openLocalSetup();
        QCOMPARE(confirmations.size(), 1);
        QCOMPARE(nav.selectedSystem(), ChatSystem::Network);
        nav.cancelNavigation();
        QCOMPARE(nav.currentPage(), Page::Chat);
        nav.openLocalSetup();
        nav.goHome(); // repeated action must not replace the accepted destination
        QCOMPARE(confirmations.size(), 2);
        nav.sessionEnded();
        QCOMPARE(nav.currentPage(), Page::Setup);
        QCOMPARE(nav.selectedSystem(), ChatSystem::Local);
        nav.navigateTo(Page::Settings);
        nav.navigateTo(Page::About);
        nav.goBack();
        QCOMPARE(nav.currentPage(), Page::Settings);
        nav.goBack();
        QCOMPARE(nav.currentPage(), Page::Setup);
        nav.goBack();
        QCOMPARE(nav.currentPage(), Page::Home);
        nav.openLocalSetup();
        nav.openChat();
        nav.sessionEnded();
        QCOMPARE(nav.currentPage(), Page::Setup);
        QVERIFY(!nav.isActive());
    }

    void failureAndCancellation()
    {
        NetworkChatController c;
        QSignalSpy errors(&c, &IChatController::errorOccurred);
        QSignalSpy ended(&c, &IChatController::sessionEnded);
        QSignalSpy started(&c, &IChatController::sessionStarted);

        SessionConfig config;
        config.username = QStringLiteral("Eve");
        config.serverIp = QStringLiteral("999.0.0.5");
        c.startSession(config);
        QTRY_COMPARE_WITH_TIMEOUT(ended.size(), 1, 7000);
        QCOMPARE(errors.size(), 1);
        QCOMPARE(started.size(), 0);
        QCOMPARE(c.status(), ConnectionStatus::Disconnected);

        // Accept TCP but deliberately never answer JOIN_REQUEST. Cancellation
        // must reach native I/O even while the Qt worker loop is occupied.
        QTcpServer stalled;
        QVERIFY(stalled.listen(QHostAddress::LocalHost, 0));
        config.serverIp = QStringLiteral("127.0.0.1");
        config.port = stalled.serverPort();
        c.startSession(config);
        QTRY_VERIFY_WITH_TIMEOUT(stalled.hasPendingConnections(), 2500);
        QCOMPARE(c.status(), ConnectionStatus::Connecting);
        c.disconnectSession();
        c.disconnectSession();
        QTRY_COMPARE_WITH_TIMEOUT(ended.size(), 2, 2500);
        QCOMPARE(errors.size(), 1);
        QCOMPARE(started.size(), 0);
        QCOMPARE(c.getCurrentUserId(), 0u);
        stalled.close();

        // Also cover cancellation before the worker processes its first command.
        for (int i = 0; i < 3; ++i) {
            c.startSession(config);
            c.disconnectSession();
            QTRY_COMPARE_WITH_TIMEOUT(ended.size(), 3 + i, 2500);
        }
        QCOMPARE(errors.size(), 1);
        QCOMPARE(started.size(), 0);
    }

    void cancelBlockedLocalJoin()
    {
        // A host holding the startup semaphore must not freeze a joining GUI.
        // Keep it held through cancellation to prove the token interrupts wait.
        const auto room = generateRoomId();
        Semaphore semaphore;
        QVERIFY(semaphore.create(ipcName(room, "Lock")));
        {
            SemaphoreGuard guard(semaphore);
            QVERIFY(guard);
            LocalChatController guest;
            QSignalSpy errors(&guest, &IChatController::errorOccurred);
            QSignalSpy ended(&guest, &IChatController::sessionEnded);
            QSignalSpy started(&guest, &IChatController::sessionStarted);
            SessionConfig config;
            config.system = ChatSystem::Local;
            config.username = QStringLiteral("Guest");
            config.roomId = QString::fromStdString(room);
            guest.startSession(config);
            QTest::qWait(150);
            QCOMPARE(guest.status(), ConnectionStatus::Connecting);
            guest.disconnectSession();
            QTRY_COMPARE_WITH_TIMEOUT(ended.size(), 1, 2500);
            QCOMPARE(started.size(), 0);
            QCOMPARE(errors.size(), 0);
            QCOMPARE(semaphore.wait(5).code, ErrorCode::Timeout);
        }
        SemaphoreGuard again(semaphore);
        QVERIFY(again);
    }

    void sessions_data()
    {
        QTest::addColumn<ChatSystem>("system");
        QTest::newRow("loopback TCP") << ChatSystem::Network;
        QTest::newRow("shared memory") << ChatSystem::Local;
    }

    void reentrantRestart()
    {
        LocalChatController room;
        SessionConfig config;
        config.system = ChatSystem::Local;
        config.role = UserRole::Host;
        config.username = QStringLiteral("First");
        QSignalSpy started(&room, &IChatController::sessionStarted);
        QSignalSpy ended(&room, &IChatController::sessionEnded);
        QSignalSpy users(&room, &IChatController::usersUpdated);
        QSignalSpy errors(&room, &IChatController::errorOccurred);
        connect(&room, &IChatController::sessionStarted, this, [&] {
            // The older worker may already have posted a snapshot.
            if (started.size() == 1) room.disconnectSession();
        });
        connect(&room, &IChatController::sessionEnded, this, [&] {
            if (ended.size() == 1) {
                config.username = QStringLiteral("Second");
                room.startSession(config);
            }
        });
        room.startSession(config);
        QTRY_COMPARE_WITH_TIMEOUT(started.size(), 2, 7000);
        QTRY_COMPARE_WITH_TIMEOUT(users.size(), 1, 5000);
        const auto members = users.first().first().value<UserList>();
        QCOMPARE(members.size(), 1u);
        QCOMPARE(QString::fromStdString(members.front().username), config.username);
        room.disconnectSession();
        QTRY_COMPARE_WITH_TIMEOUT(ended.size(), 2, 7000);
        QCOMPARE(errors.size(), 0);
    }

    void sessions()
    {
        QFETCH(ChatSystem, system);
        auto host = controller(system);
        auto guest = controller(system);
        QSignalSpy hostStarted(host.get(), &IChatController::sessionStarted);
        QSignalSpy hostUser(host.get(), &IChatController::currentUserUpdated);
        QSignalSpy hostInfo(host.get(), &IChatController::roomInfoUpdated);
        QSignalSpy hostUsers(host.get(), &IChatController::usersUpdated);
        QSignalSpy hostMessages(host.get(), &IChatController::messageReceived);
        QSignalSpy guestStarted(guest.get(), &IChatController::sessionStarted);
        QSignalSpy guestMessages(guest.get(), &IChatController::messageReceived);
        QSignalSpy accepted(guest.get(), &IChatController::sendAccepted);
        QSignalSpy rejected(guest.get(), &IChatController::sendRejected);
        QSignalSpy guestError(guest.get(), &IChatController::errorOccurred);
        QSignalSpy guestEnded(guest.get(), &IChatController::sessionEnded);
        QSignalSpy hostEnded(host.get(), &IChatController::sessionEnded);

        bool ordered = true;
        connect(host.get(), &IChatController::usersUpdated, this, [&] {
            ordered &= host->getCurrentUserId() != 0 && host->isConnected() &&
                       hostStarted.size() == 1 && QThread::currentThread() == thread();
        });
        SessionConfig config;
        config.system = system;
        config.role = UserRole::Host;
        config.username = QStringLiteral("  هالة  ");
        if (system == ChatSystem::Network) config.port = availablePort();
        QVERIFY(config.port);
        host->startSession(config);
        host->startSession(config);
        QTRY_COMPARE_WITH_TIMEOUT(hostStarted.size(), 1, 7000);
        QCOMPARE(hostUser.size(), 1);
        const auto user = hostUser.first().first().value<UserInfo>();
        QCOMPARE(user.role, UserRole::Host);
        QCOMPARE(QString::fromStdString(user.username), QStringLiteral("هالة"));
        QCOMPARE(user.userId, host->getCurrentUserId());
        QCOMPARE(hostInfo.size(), 1);
        const auto info = hostInfo.first().first().toString();
        if (system == ChatSystem::Network) {
            QVERIFY(host->endpoints().contains(info));
            QVERIFY(info.endsWith(':' + QString::number(config.port)));
            QCOMPARE(info.startsWith("127."), host->localOnly());
        } else {
            QVERIFY(validateRoomId(info.toStdString()));
            config.roomId = info;
        }
        config.role = UserRole::Join;
        guest->startSession(config); // duplicate name
        QTRY_COMPARE_WITH_TIMEOUT(guestEnded.size(), 1, 7000);
        QCOMPARE(guestError.size(), 1);
        QCOMPARE(guestStarted.size(), 0);
        config.username = QStringLiteral("Ada");
        guest->startSession(config);
        QTRY_COMPARE_WITH_TIMEOUT(guestStarted.size(), 1, 7000);
        QVERIFY(guest->getCurrentUserId() != user.userId);
        QTRY_VERIFY_WITH_TIMEOUT(!hostUsers.isEmpty() &&
                                hostUsers.last().first().value<UserList>().size() == 2, 5000);
        QVERIFY(ordered);
        guest->sendMessage(QStringLiteral("   "));
        QTRY_COMPARE_WITH_TIMEOUT(rejected.size(), 1, 2500);
        QVERIFY(!rejected.first().at(1).toString().isEmpty());
        const auto body = QStringLiteral("مرحبا 👋\n<plain text>");
        guest->sendMessage(body);
        guest->sendMessage(QStringLiteral("duplicate click"));
        QTRY_COMPARE_WITH_TIMEOUT(accepted.size(), 1, 5000);
        QVERIFY(accepted.first().first().toULongLong() > rejected.first().first().toULongLong());
        QTRY_COMPARE_WITH_TIMEOUT(hostMessages.size(), 1, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(guestMessages.size(), 1, 5000);
        const auto echoed = guestMessages.first().first().value<Message>();
        QCOMPARE(echoed.senderId, guest->getCurrentUserId());
        QCOMPARE(QString::fromStdString(echoed.text), body);
        QCOMPARE(echoed.messageId, hostMessages.first().first().value<Message>().messageId);

        guest->disconnectSession();
        QTRY_COMPARE_WITH_TIMEOUT(guestEnded.size(), 2, 7000);
        QCOMPARE(guestError.size(), 1);
        QTRY_COMPARE_WITH_TIMEOUT(hostUsers.last().first().value<UserList>().size(), 1u, 5000);
        guest->startSession(config);
        QTRY_COMPARE_WITH_TIMEOUT(guestStarted.size(), 2, 7000);
        host->sendMessage(QStringLiteral("Welcome back"));
        QTRY_COMPARE_WITH_TIMEOUT(guestMessages.size(), 2, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(hostMessages.size(), 2, 5000);
        QCOMPARE(QString::fromStdString(guestMessages.last().first().value<Message>().text),
                 QStringLiteral("Welcome back"));
        host->disconnectSession();
        QTRY_COMPARE_WITH_TIMEOUT(hostEnded.size(), 1, 7000);
        QTRY_COMPARE_WITH_TIMEOUT(guestEnded.size(), 3, 7000);
        QCOMPARE(guestError.size(), 2);
        QCOMPARE(host->status(), ConnectionStatus::Disconnected);
        QCOMPARE(guest->getCurrentUserId(), 0u);
        QVERIFY(host->endpoints().isEmpty());
        QCOMPARE(hostMessages.size(), 2);
        QCOMPARE(guestMessages.size(), 2);
    }
};

QTEST_MAIN(IntegrationTests)
#include "main.moc"
