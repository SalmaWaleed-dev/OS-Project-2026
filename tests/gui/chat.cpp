#include "gui/Theme.h"
#include "gui/components/ChatInput.h"
#include "gui/components/MessageBubble.h"
#include "gui/components/StatusIndicator.h"
#include "gui/components/UserItem.h"
#include "gui/pages/ChatPage.h"

#include <QPlainTextEdit>
#include <QFontDatabase>
#include <QScrollArea>
#include <QScrollBar>
#include <QTextEdit>
#include <QToolButton>
#include <QtTest>

using namespace nexora;

class ChatTests : public QObject {
    Q_OBJECT

    static void start(ChatPage &page, ChatSystem system = ChatSystem::Network) {
        page.resize(1190,750);
        page.show();
        page.setChatSystem(system);
        page.setCurrentUser({2,"Sam"});
        page.updateUsers({{1,"Alex",UserRole::Host},{2,"Sam"}});
        page.updateConnectionStatus(ConnectionStatus::Connected);
        QCoreApplication::processEvents();
    }

private slots:
    void initTestCase() { theme::applyTheme(); }

    void membershipAndActions() {
        ChatPage page;
        start(page, ChatSystem::Local);
        const auto users = page.findChildren<UserItem*>();
        QCOMPARE(users.size(), 2);
        QVERIFY(users.first()->property("host").toBool());
        QVERIFY(!users.first()->property("self").toBool());
        QVERIFY(!users.last()->property("host").toBool());
        QVERIFY(users.last()->property("self").toBool());
        auto *title = page.findChild<QLabel*>("usersTitle");
        auto *profile = page.findChild<StatusIndicator*>("roomDetails");
        auto *footer = page.findChild<StatusIndicator*>("roomFooter");
        auto *pill = page.findChild<StatusIndicator*>("activePill");
        auto *back = page.findChild<QPushButton*>("backButton");
        auto *disconnect = page.findChild<QPushButton*>("disconnectButton");
        QVERIFY(title && profile && footer && pill && back && disconnect);
        QCOMPARE(title->text(), QString("Active Users (2)"));
        QCOMPARE(profile->getStatusText(), QString("Active"));
        QCOMPARE(footer->getStatusText(), QString("Local Chat Active"));
        QVERIFY(profile->accessibleName().contains("Sam"));
        QVERIFY(pill->isVisible());
        QVERIFY(page.rect().contains(footer->geometry()));
        QVERIFY(!pill->geometry().intersects(disconnect->geometry()));
        QVERIFY(back->text().isEmpty());
        page.updateRoomInfo("A18B2C");
        QVERIFY(footer->toolTip().contains("A18B2C"));
        QSignalSpy details(&page,&ChatPage::detailsRequested);
        QSignalSpy leave(&page,&ChatPage::disconnectRequested);
        QSignalSpy goBack(&page,&ChatPage::backRequested);
        for (auto *action : {profile,footer,pill})
            QTest::mouseClick(action,Qt::LeftButton);
        QCOMPARE(details.count(), 3);
        QTest::mouseClick(disconnect,Qt::LeftButton);
        QTest::mouseClick(back,Qt::LeftButton);
        QCOMPARE(leave.count(), 1);
        QCOMPARE(goBack.count(), 1);
        page.updateUsers({{1,"Alex",UserRole::Host}});
        QCOMPARE(title->text(), QString("Active Users (1)"));
        page.clearChat();
        QVERIFY(page.findChildren<UserItem*>().isEmpty());
        QVERIFY(!pill->isVisible());
        QVERIFY(!profile->isEnabled());
        start(page);
        QCOMPARE(title->text(), QString("Online Users (2)"));
        QCOMPARE(profile->getStatusText(), QString("Online"));
        QCOMPARE(footer->getStatusText(), QString("Connected to Server"));
        QVERIFY(!pill->isVisible());
    }

    void composer() {
        ChatPage page;
        start(page);
        auto *edit = page.findChild<QPlainTextEdit*>("messageEdit");
        auto *send = page.findChild<QPushButton*>("sendButton");
        auto *emoji = page.findChild<QPushButton*>("emojiButton");
        auto *attach = page.findChild<QPushButton*>("attachmentButton");
        auto *count = page.findChild<QLabel*>("byteCounter");
        QVERIFY(edit && send && emoji && count && attach);
        QVERIFY(!attach->isEnabled() && !attach->toolTip().isEmpty());
        QVERIFY(!send->isEnabled());
        QSignalSpy submit(&page,&ChatPage::sendMessageRequested);
        edit->setPlainText(" \t\n");
        QVERIFY(!send->isEnabled());
        QTest::keyClick(edit,Qt::Key_Return);
        QCOMPARE(submit.count(), 0);
        edit->setPlainText(QString::fromUtf8(u8"🔥").repeated(64));
        QVERIFY(!send->isEnabled());
        QCOMPARE(count->text(), QString("256/255"));
        QVERIFY(count->isVisible());
        edit->setPlainText(QString(255,'a'));
        QVERIFY(send->isEnabled());
        edit->clear();
        QTest::keyClicks(edit,"  first");
        QTest::keyClick(edit,Qt::Key_Return,Qt::ShiftModifier);
        QTest::keyClicks(edit,"second  ");
        QCOMPARE(submit.count(), 0);
        const QString draft = "  first\nsecond  ";
        QCOMPARE(edit->toPlainText(),draft);
        QTest::keyClick(edit,Qt::Key_Return);
        QCOMPARE(submit.count(), 1);
        QCOMPARE(submit.first().first().toString(),draft);
        QVERIFY(edit->isReadOnly() && !send->isEnabled() && !emoji->isEnabled());
        QTest::keyClick(edit,Qt::Key_Return);
        QCOMPARE(submit.count(), 1);
        page.sendFinished(false);
        QCOMPARE(edit->toPlainText(),draft);
        QVERIFY(!edit->isReadOnly());
        QTest::mouseClick(send,Qt::LeftButton);
        QCOMPARE(submit.count(), 2);
        page.sendFinished(true);
        QVERIFY(edit->toPlainText().isEmpty());
        QVERIFY(page.findChildren<MessageBubble*>().isEmpty());
        QTest::mouseClick(emoji,Qt::LeftButton);
        auto *pick = page.findChild<QToolButton*>();
        QVERIFY(pick && pick->isVisible());
        QTest::mouseClick(pick,Qt::LeftButton);
        QCOMPARE(edit->toPlainText(),QString::fromUtf8(u8"👋"));
        page.updateConnectionStatus(ConnectionStatus::Disconnecting);
        QVERIFY(!send->isEnabled() && edit->isReadOnly());
        page.clearChat();
        QVERIFY(edit->toPlainText().isEmpty());
    }

    void fallbackEmojiStaySelectable() {
        const auto previous = qApp->property("nexoraEmojiFallback");
        QVERIFY(QFontDatabase::addApplicationFont(":/fonts/NotoEmoji-Regular.ttf") >= 0);
        qApp->setProperty("nexoraEmojiFallback",true);
        ChatPage page;
        start(page);
        const QString body = QString::fromUtf8(u8"👋👋  مرحبا  ✅ ❤️");
        auto *edit = page.findChild<QPlainTextEdit*>("messageEdit");
        QVERIFY(edit);
        edit->setPlainText(body);
        page.displayMessage({1,1,"Alex",body.toStdString(),1});
        QCoreApplication::processEvents();
        auto *view=page.findChild<QTextEdit*>("messageText");
        QVERIFY(view);
        QCOMPARE(view->toPlainText(),body);
        QCOMPARE(edit->toPlainText(),body);
        // Rendering fallback glyphs must not replace characters in the document.
        auto image = view->viewport()->grab().toImage();
        int yellow=0;
        for(int y=0;y<image.height();++y) for(int x=0;x<image.width();++x) {
            auto c=image.pixelColor(x,y);
            if (c.red()>200 && c.green()>145 && c.blue()<90) ++yellow;
        }
        QVERIFY(yellow>30);
        view->selectAll();
        QCOMPARE(view->textCursor().selectedText(),body);
        qApp->setProperty("nexoraEmojiFallback",previous);
    }

    void bubblesAndScrolling() {
        ChatPage page;
        start(page);
        auto *scroll = page.findChild<QScrollArea*>("messageScroll");
        QVERIFY(scroll);
        page.displayMessage({1,2,"Sam","<b>plain</b>",1});
        page.displayMessage({1,2,"Sam","<b>plain</b>",1});
        page.displayMessage({2,1,"Alex","Hello",2});
        const auto rows = page.findChildren<MessageBubble*>();
        QCOMPARE(rows.size(),2);
        QVERIFY(rows.first()->isOwnMessage());
        QVERIFY(!rows.last()->isOwnMessage());
        QVERIFY(rows.first()->x() > scroll->width()/2);
        QVERIFY(rows.last()->x() < scroll->width()/2);
        auto *text = rows.first()->findChild<QTextEdit*>();
        QVERIFY(text);
        QCOMPARE(text->toPlainText(), QString("<b>plain</b>"));
        page.displayMessage({3,1,"Alex",std::string(255,'x'),3});
        for (QSize size : {QSize(800,500),QSize(1190,750),QSize(1620,930)}) {
            page.resize(size);
            QCoreApplication::processEvents();
            auto *longRow = page.findChildren<MessageBubble*>().last();
            QVERIFY(longRow->height() > rows.first()->height());
            QVERIFY(longRow->geometry().right() < scroll->viewport()->width());
            QCOMPARE(longRow->findChild<QTextEdit*>()->verticalScrollBar()->maximum(),0);
        }
        auto *bar = scroll->verticalScrollBar();
        for (uint64_t id=4; id<=12; ++id)
            page.displayMessage({id,1,"Alex","Follow",1});
        QTRY_VERIFY(bar->maximum()>0);
        QTRY_COMPARE(bar->value(),bar->maximum());
        bar->setValue(50);
        page.displayMessage({13,1,"Alex","No jump",1});
        QCoreApplication::processEvents();
        QCOMPARE(bar->value(),50);
        page.scrollToBottom();
        for (uint64_t id=14; id<=ChatPage::HistoryLimit+1; ++id)
            page.displayMessage({id,1,"Alex","History",1});
        QCOMPARE(page.findChildren<MessageBubble*>().size(),ChatPage::HistoryLimit);
        QTRY_COMPARE(bar->value(),bar->maximum());
        page.clearChat();
        QVERIFY(page.findChildren<MessageBubble*>().isEmpty());
        page.displayMessage({1,1,"Alex","Next room",1});
        QCOMPARE(page.findChildren<MessageBubble*>().size(),1);
    }
};

QTEST_MAIN(ChatTests)
#include "chat.moc"
