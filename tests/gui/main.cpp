#include "gui/MainWindow.h"
#include "gui/Theme.h"
#include "gui/components/MessageBubble.h"
#include "gui/components/Sidebar.h"
#include "gui/components/StatusIndicator.h"
#include "gui/components/UserItem.h"
#include "gui/dialogs/DisconnectDialog.h"
#include "gui/dialogs/ErrorDialog.h"
#include "gui/dialogs/SessionDetailsDialog.h"
#include "gui/pages/ChatPage.h"
#include "gui/pages/HomePage.h"
#include "gui/pages/SettingsPage.h"
#include "gui/pages/SetupPage.h"
#include "integration/NavigationController.h"
#include "integration/NetworkChatController.h"

#include <QClipboard>
#include <QComboBox>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QSettings>
#include <QProcess>
#include <QTcpServer>
#include <QTemporaryDir>
#include <QTextEdit>
#include <QtTest>

using namespace nexora;

namespace {

// An accepted dialog may await DeferredDelete while the next one opens.
// Restrict actions to the visible page and the current dialog.
template<class T>
T *visible(QWidget &owner, const QString &name = {}) {
    for (auto *widget : owner.findChildren<T *>())
        if (widget->isVisible() && (name.isEmpty() || widget->objectName() == name))
            return widget;
    return nullptr;
}

bool click(QWidget &root, const QString &name) {
    auto *button = visible<QPushButton>(root, name);
    if (!button || !button->isEnabled()) return false;
    button->click();
    return true;
}

bool edit(QWidget &root, const QString &name, const QString &value) {
    auto *field = visible<QLineEdit>(root, name);
    if (!field || !field->isEnabled() || field->isReadOnly()) return false;
    field->setText(value);
    return true;
}

bool settingsAction(QWidget &root, const QString &text) {
    for (auto *button : root.findChildren<QPushButton *>()) {
        if (button->isVisible() && button->text() == text) {
            button->click();
            return true;
        }
    }
    return false;
}

int freePort() {
    QTcpServer reservation;
    return reservation.listen(QHostAddress::LocalHost, 0) ? reservation.serverPort() : 0;
}

bool join(MainWindow &window, const QString &name, int port, const QString &room = {}) {
    if (!edit(window, "usernameInput", name) || !click(window, "joinCard")) return false;
    if (room.isEmpty()) {
        if (!edit(window, "ipInput", "127.0.0.1") ||
            !edit(window, "portInput", QString::number(port))) return false;
    } else if (!edit(window, "roomIdInput", room)) return false;
    return click(window, "continueButton");
}

bool roomHas(QWidget &window, const QString &username, bool host, bool self) {
    for (auto *item : window.findChildren<UserItem *>())
        if (item->accessibleName().startsWith(username))
            return item->property("host").toBool() == host &&
                   item->property("self").toBool() == self;
    return false;
}

bool checkBubble(MessageBubble *row, const QString &expected, bool own) {
    auto *body = row->findChild<QTextEdit *>();
    return row->isOwnMessage() == own && body && body->toPlainText() == expected;
}

} // namespace

class WindowTests final : public QObject {
    Q_OBJECT
    QTemporaryDir settingsDirectory_;

private slots:
    void initTestCase() {
        QVERIFY(settingsDirectory_.isValid());
        QCoreApplication::setOrganizationName("NexoraQtTests");
        QCoreApplication::setApplicationName("WindowTests");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        for (auto scope : {QSettings::UserScope, QSettings::SystemScope})
            QSettings::setPath(QSettings::IniFormat, scope, settingsDirectory_.path());
        QApplication::setQuitOnLastWindowClosed(false);
        theme::applyTheme();
        registerMetaTypes();
    }

    void init() {
        QSettings().clear();
    }

    void navigationAndSettings() {
        MainWindow window;
        window.show();
        auto *home = visible<HomePage>(window);
        auto *sidebar = visible<Sidebar>(window);
        QVERIFY(home && sidebar);
        QCOMPARE(sidebar->accessibleName(), QString("Guest"));
        QVERIFY(!visible<QPushButton>(window, "backButton"));
        for (const QSize &size : {QSize(800,450), QSize(960,540), QSize(1440,810), QSize(1920,1080)}) {
            window.resize(size);
            QCoreApplication::processEvents();
            auto *network = visible<QPushButton>(window, "networkCard");
            auto *local = visible<QPushButton>(window, "localCard");
            QVERIFY(network && local);
            QVERIFY(home->rect().contains(network->geometry()));
            QVERIFY(home->rect().contains(local->geometry()));
            QVERIFY(network->geometry().right() < local->geometry().left());
        }
        QVERIFY(click(window, "networkCard"));
        auto *page = visible<SetupPage>(window);
        auto *arrow = visible<QPushButton>(window, "backButton");
        QVERIFY(page && arrow && arrow->text().isEmpty());
        QCOMPARE(page->buildSessionConfig(UserRole::Host).system, ChatSystem::Network);
        QSignalSpy starts(page, &SetupPage::startSessionRequested);
        for (const auto &invalid : {QString("  "), QString(50, 'x')}) {
            QVERIFY(edit(window, "usernameInput", invalid));
            QVERIFY(click(window, "hostCard"));
            QVERIFY(!visible<QDialog>(window));
            QCOMPARE(starts.size(), 0);
        }
        QVERIFY(edit(window, "usernameInput", "Ada"));
        auto *input = visible<QLineEdit>(window, "usernameInput");
        QVERIFY(input);
        QTest::keyClick(input, Qt::Key_Return);
        QCOMPARE(starts.size(), 0);
        QVERIFY(!visible<QDialog>(window));
        QVERIFY(click(window, "joinCard"));
        QVERIFY(visible<SessionDetailsDialog>(window));
        QVERIFY(click(window, "cancelButton"));
        QCOMPARE(starts.size(), 0);
        QVERIFY(click(window, "aboutNav"));
        QVERIFY(visible<QWidget>(window, "aboutPage"));
        QVERIFY(sidebar->isVisible());
        QVERIFY(click(window, "backButton"));
        QVERIFY(page->isVisible());
        QVERIFY(click(window, "backButton"));
        QVERIFY(home->isVisible());
        QVERIFY(click(window, "settingsNav"));
        auto *settings = visible<SettingsPage>(window);
        QVERIFY(settings && sidebar->isVisible());
        QSignalSpy saved(settings, &SettingsPage::saved);
        QVERIFY(edit(window, "lastUsername", "  Alice  "));
        QVERIFY(edit(window, "defaultPort", "65536"));
        QVERIFY(settingsAction(window, "Save"));
        QCOMPARE(saved.size(), 0);
        QVERIFY(edit(window, "defaultPort", "5088"));
        QVERIFY(settingsAction(window, "Save"));
        QCOMPARE(saved.size(), 1);
        QCOMPARE(QSettings().value("username").toString(), QString("Alice"));
        QCOMPARE(QSettings().value("port").toInt(), 5088);
        QVERIFY(click(window, "networkNav"));
        const auto restored = page->buildSessionConfig(UserRole::Host);
        QCOMPARE(restored.username, QString("Alice"));
        QCOMPARE(restored.port, 5088);
        QVERIFY(click(window, "settingsNav"));
        QVERIFY(settingsAction(window, "Reset"));
        QCOMPARE(QSettings().value("port").toInt(), DefaultPort);
        QVERIFY(QSettings().value("username").toString().isEmpty());
        QVERIFY(click(window, "homeNav"));
        QVERIFY(home->isVisible());
    }

    void dialogValidationAndClipboard() {
        SessionConfig config;
        config.username = "Host";
        SessionDetailsDialog network(config);
        QSignalSpy accepted(&network, &QDialog::accepted);
        network.open();
        QVERIFY(edit(network, "ipInput", "192.0.2.999"));
        QVERIFY(click(network, "continueButton"));
        QVERIFY(visible<QLabel>(network, "validationError"));
        QVERIFY(edit(network, "ipInput", "192.0.2.1"));
        for (const QString &value : QStringList{"", "65536", "0", "+50", "5xxx"}) {
            QVERIFY(edit(network, "portInput", value));
            QVERIFY(click(network, "continueButton"));
            QVERIFY(visible<QLabel>(network, "validationError"));
            QCOMPARE(accepted.size(), 0);
        }
        auto *ip = visible<QLineEdit>(network, "ipInput");
        QVERIFY(ip);
        QApplication::clipboard()->setText("192.0.2.20:65000");
        ip->selectAll();
        ip->paste();
        QTest::keyClick(ip, Qt::Key_Return);
        QCOMPARE(accepted.size(), 1);
        QCOMPARE(network.config().serverIp, QString("192.0.2.20"));
        QCOMPARE(network.config().port, 65000);

        config.system = ChatSystem::Local;
        SessionDetailsDialog local(config);
        local.open();
        QVERIFY(edit(local, "roomIdInput", "../room"));
        QVERIFY(click(local, "continueButton"));
        QVERIFY(visible<QLabel>(local, "validationError"));
        QVERIFY(edit(local, "roomIdInput", "  ABC123  "));
        QVERIFY(click(local, "continueButton"));
        QCOMPARE(local.result(), int(QDialog::Accepted));
        QCOMPARE(local.config().roomId, QString("ABC123"));

        const QStringList addresses{"192.0.2.20:5050", "192.0.2.21:5050"};
        SessionDetailsDialog adapters(ChatSystem::Network, addresses, false);
        adapters.open();
        auto *selector = visible<QComboBox>(adapters, "endpointSelector");
        QVERIFY(selector && selector->count() == 2);
        selector->setCurrentIndex(1);
        QVERIFY(click(adapters, "copyButton"));
        QCOMPARE(QApplication::clipboard()->text(), addresses.at(1));
        QVERIFY(click(adapters, "closeButton"));

        ErrorDialog error("<b>Plain text</b>");
        error.open();
        auto *message = visible<QLabel>(error, "errorMessage");
        QVERIFY(message);
        QCOMPARE(message->textFormat(), Qt::PlainText);
        QCOMPARE(message->text(), QString("<b>Plain text</b>"));
        QTest::keyClick(&error, Qt::Key_Escape);
        QVERIFY(!error.isVisible());
        DisconnectDialog disconnect(true);
        disconnect.open();
        QTest::keyClick(&disconnect, Qt::Key_Return);
        QVERIFY(!disconnect.isVisible());
        QCOMPARE(disconnect.result(), int(QDialog::Rejected));
    }

    void cancelDuringHandshake_data() {
        QTest::addColumn<bool>("closeWindow");
        QTest::newRow("back to home") << false;
        QTest::newRow("close window") << true;
    }

    void cancelDuringHandshake() {
        QFETCH(bool, closeWindow);
        // Establish TCP, then leave the JOIN_REQUEST unanswered.
        QTcpServer silent;
        QVERIFY(silent.listen(QHostAddress::LocalHost, 0));
        MainWindow window;
        window.show();
        auto *client = window.findChild<NetworkChatController *>();
        QVERIFY(client);
        QSignalSpy finished(client, &IChatController::sessionEnded);
        QSignalSpy errors(client, &IChatController::errorOccurred);
        QVERIFY(click(window, "networkNav"));
        QVERIFY(join(window, "Waiting", silent.serverPort()));
        QTRY_VERIFY_WITH_TIMEOUT(silent.hasPendingConnections(), 3000);
        QCOMPARE(client->status(), ConnectionStatus::Connecting);
        QVERIFY(visible<SetupPage>(window));
        QVERIFY(!click(window, "hostCard") && !click(window, "joinCard"));
        if (closeWindow) window.close();
        else QVERIFY(click(window, "backButton"));
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 3000);
        QCOMPARE(errors.size(), 0);
        if (closeWindow) {
            QTRY_VERIFY(!window.isVisible());
        } else {
            QTRY_VERIFY(visible<HomePage>(window));
            QVERIFY(click(window, "localNav"));
            auto *setup = visible<SetupPage>(window);
            QVERIFY(setup);
            QCOMPARE(setup->buildSessionConfig(UserRole::Join).system, ChatSystem::Local);
        }
    }

    void localProcessPair() {
        // Re-enter just this case in a fresh QApplication to exercise two real PIDs.
        const auto id = qEnvironmentVariable("NEXORA_QTEST_CHILD_ROOM");
        MainWindow window;
        window.show();
        QVERIFY(click(window, "localCard"));
        if (!id.isEmpty()) {
            QVERIFY(join(window,"Second",0,id));
            QTRY_VERIFY_WITH_TIMEOUT(visible<ChatPage>(window),8000);
            QTRY_COMPARE(window.findChildren<UserItem *>().size(),2);
            auto *input=visible<QPlainTextEdit>(window,"messageEdit");
            QVERIFY(input);
            input->setPlainText("Guest process");
            QTest::keyClick(input,Qt::Key_Return);
            QTRY_COMPARE_WITH_TIMEOUT(window.findChildren<MessageBubble *>().size(),2,10000);
            const auto rows=window.findChildren<MessageBubble *>();
            QVERIFY(checkBubble(rows.at(0),"Guest process",true));
            QVERIFY(checkBubble(rows.at(1),"First received",false));
            input->setPlainText("Guest received");
            QTest::keyClick(input,Qt::Key_Return);
            QTRY_VERIFY_WITH_TIMEOUT(visible<ErrorDialog>(window),10000);
            QVERIFY(click(window,"okButton"));
            QTRY_VERIFY(visible<SetupPage>(window));
            return;
        }
        QVERIFY(edit(window,"usernameInput","First"));
        QVERIFY(click(window,"hostCard"));
        QTRY_VERIFY_WITH_TIMEOUT(visible<SessionDetailsDialog>(window),7500);
        auto *room=visible<QLineEdit>(window,"roomValue");
        QVERIFY(room && !room->text().isEmpty());
        auto env=QProcessEnvironment::systemEnvironment();
        env.insert("NEXORA_QTEST_CHILD_ROOM",room->text());
        QVERIFY(click(window,"closeButton"));
        QProcess child;
        child.setProcessEnvironment(env);
        child.setProcessChannelMode(QProcess::ForwardedChannels);
        child.start(QCoreApplication::applicationFilePath(),{"localProcessPair"});
        QTRY_VERIFY_WITH_TIMEOUT(child.state()==QProcess::Running,5000);
        QVERIFY(child.processId()!=QCoreApplication::applicationPid());
        QTRY_COMPARE_WITH_TIMEOUT(window.findChildren<MessageBubble *>().size(),1,15000);
        QVERIFY(checkBubble(window.findChild<MessageBubble *>(),"Guest process",false));
        auto *input=visible<QPlainTextEdit>(window,"messageEdit");
        QVERIFY(input);
        input->setPlainText("First received");
        QTest::keyClick(input,Qt::Key_Return);
        QTRY_COMPARE_WITH_TIMEOUT(window.findChildren<MessageBubble *>().size(),3,10000);
        QVERIFY(checkBubble(window.findChildren<MessageBubble *>().last(),"Guest received",false));
        window.close();
        QVERIFY(click(window,"confirmDisconnect"));
        QTRY_VERIFY_WITH_TIMEOUT(!window.isVisible(),7500);
        QTRY_VERIFY_WITH_TIMEOUT(child.state()==QProcess::NotRunning,15000);
        QCOMPARE(child.exitStatus(),QProcess::NormalExit);
        QCOMPARE(child.exitCode(),0);
    }

    void liveSessions_data() {
        QTest::addColumn<ChatSystem>("system");
        QTest::newRow("network") << ChatSystem::Network;
        QTest::newRow("local") << ChatSystem::Local;
    }

    void liveSessions() {
        QFETCH(ChatSystem, system);
        const bool network = system == ChatSystem::Network;
        MainWindow host, guest;
        host.show();
        guest.show();
        const int port = network ? freePort() : 0;
        QVERIFY(!network || port);
        QVERIFY(click(host, network ? "networkCard" : "localCard"));
        QVERIFY(edit(host, "usernameInput", "  Ana  "));
        QVERIFY(click(host, "hostCard"));
        if (network) {
            QVERIFY(edit(host, "portInput", QString::number(port)));
            QVERIFY(click(host, "continueButton"));
        }
        QTRY_VERIFY_WITH_TIMEOUT(visible<ChatPage>(host), 7500);
        QTRY_COMPARE(host.findChildren<UserItem *>().size(), 1);
        QVERIFY(roomHas(host, "Ana", true, true));
        QVERIFY(host.findChildren<MessageBubble *>().isEmpty());
        if (network) QVERIFY(click(host, "roomDetails"));
        QTRY_VERIFY(visible<SessionDetailsDialog>(host));
        QApplication::clipboard()->clear();
        QVERIFY(click(host, "copyButton"));
        const QString address = QApplication::clipboard()->text();
        QVERIFY(!address.isEmpty());
        if (network) QVERIFY(address.endsWith(':' + QString::number(port)));
        else QVERIFY(validateRoomId(address.toStdString()));
        QVERIFY(click(host, "closeButton"));
        const QString room = network ? QString() : address;

        QVERIFY(click(guest, network ? "networkNav" : "localNav"));
        auto *setup = visible<SetupPage>(guest);
        QVERIFY(setup);
        // A real duplicate rejection must leave setup and its fields usable.
        QVERIFY(join(guest, "Ana", port, room));
        QTRY_VERIFY_WITH_TIMEOUT(visible<QPushButton>(guest, "joinCard") &&
                                  visible<QPushButton>(guest, "joinCard")->isEnabled(), 7500);
        QVERIFY(setup->isVisible());
        QCOMPARE(setup->buildSessionConfig(UserRole::Join).username, QString("Ana"));
        auto *error = visible<ErrorDialog>(guest);
        QVERIFY(error);
        QVERIFY(error->accessibleDescription().contains("username", Qt::CaseInsensitive));
        QVERIFY(click(guest, "okButton"));
        QVERIFY(join(guest, "Sam", port, room));
        QTRY_VERIFY_WITH_TIMEOUT(visible<ChatPage>(guest), 7500);
        for (auto *window : {&host, &guest}) {
            QTRY_COMPARE(window->findChildren<UserItem *>().size(), 2);
            QVERIFY(roomHas(*window, "Ana", true, window == &host));
            QVERIFY(roomHas(*window, "Sam", false, window == &guest));
            const QString name = window == &host ? "Ana" : "Sam";
            auto *sidebar = visible<Sidebar>(*window);
            auto *details = visible<StatusIndicator>(*window, "roomDetails");
            QVERIFY(sidebar && details);
            QCOMPARE(sidebar->accessibleName(), name);
            QVERIFY(details->accessibleName().contains(name));
            QCOMPARE(details->getStatusText(), network ? QString("Online") : QString("Active"));
        }

        const QString first = QString::fromUtf8(u8"مرحبا 👋\n<b>plain</b>");
        const QString second = "Welcome!";
        auto *editor = visible<QPlainTextEdit>(guest, "messageEdit");
        auto *reply = visible<QPlainTextEdit>(host, "messageEdit");
        QVERIFY(editor && reply);
        editor->setPlainText(first);
        QTest::keyClick(editor, Qt::Key_Return);
        QTRY_VERIFY(editor->toPlainText().isEmpty());
        QTRY_COMPARE(host.findChildren<MessageBubble *>().size(), 1);
        reply->setPlainText(second);
        QVERIFY(click(host, "sendButton"));
        QTRY_VERIFY(reply->toPlainText().isEmpty());
        for (auto *window : {&host, &guest}) {
            QTRY_COMPARE(window->findChildren<MessageBubble *>().size(), 2);
            const auto rows = window->findChildren<MessageBubble *>();
            QVERIFY(checkBubble(rows[0], first, window == &guest));
            QVERIFY(checkBubble(rows[1], second, window == &host));
        }

        QVERIFY(click(guest, "backButton"));
        auto *leave = visible<DisconnectDialog>(guest);
        QVERIFY(leave && !leave->accessibleDescription().contains("everyone"));
        QVERIFY(click(guest, "cancelButton"));
        QVERIFY(visible<ChatPage>(guest));
        QVERIFY(click(guest, "disconnectButton"));
        QVERIFY(click(guest, "confirmDisconnect"));
        QTRY_VERIFY_WITH_TIMEOUT(setup->isVisible(), 7500);
        QTRY_COMPARE(host.findChildren<UserItem *>().size(), 1);
        QVERIFY(join(guest, "Sam", port, room));
        QTRY_VERIFY_WITH_TIMEOUT(visible<ChatPage>(guest), 7500);
        QTRY_COMPARE(guest.findChildren<UserItem *>().size(), 2);
        QVERIFY(guest.findChildren<MessageBubble *>().isEmpty());

        host.close();
        auto *confirm = visible<DisconnectDialog>(host);
        QVERIFY(confirm && confirm->accessibleDescription().contains("everyone"));
        QVERIFY(click(host, "cancelButton"));
        QVERIFY(host.isVisible() && visible<ChatPage>(host));
        QVERIFY(click(host, network ? "localNav" : "networkNav"));
        QVERIFY(click(host, "confirmDisconnect"));
        QTRY_VERIFY_WITH_TIMEOUT(visible<SetupPage>(host), 7500);
        const auto next = visible<SetupPage>(host)->buildSessionConfig(UserRole::Host);
        QCOMPARE(next.system, network ? ChatSystem::Local : ChatSystem::Network);
        QTRY_VERIFY_WITH_TIMEOUT(visible<ErrorDialog>(guest), 7500);
        QVERIFY(click(guest, "okButton"));
        QTRY_VERIFY(setup->isVisible());
        QVERIFY(guest.findChildren<MessageBubble *>().isEmpty());
    }
};

QTEST_MAIN(WindowTests)
#include "main.moc"
