#include "ChatInput.h"
#include "EmojiFallback.h"
#include "common/Constants.h"
#include "gui/Theme.h"

#include <QAbstractTextDocumentLayout>
#include <QGridLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QToolButton>

namespace nexora {
namespace {
class ComposerButton final : public QPushButton {
public:
    enum Action { Attach, Emoji, Send };
    ComposerButton(Action action, QWidget *parent) : QPushButton(parent), action_(action) {
        setCursor(action == Attach ? Qt::ArrowCursor : Qt::PointingHandCursor);
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(width()/80., height()/80.);
        const bool hover = underMouse() && isEnabled();
        const QColor white("#f9f6ff");
        if (action_ == Send) {
            QLinearGradient surface(9, 3, 50, 79);
            surface.setColorAt(0, QColor("#ae44ff"));
            surface.setColorAt(.3, QColor("#8a28fa"));
            surface.setColorAt(.8, QColor("#6111ed"));
            surface.setColorAt(1, QColor("#671adf"));
            QLinearGradient border(0,0,0,80);
            border.setColorAt(0, QColor("#c86cff"));
            border.setColorAt(1, QColor("#6826db"));
            p.setPen(QPen(border, 1.8));
            p.setBrush(surface);
            p.drawRoundedRect(QRectF(2,2,76,76), 19,19);
            if (hover || isEnabled()) {
                p.setBrush(hover ? QColor(211,174,255,65) : QColor(194,144,255,26));
                p.drawRoundedRect(QRectF(2,2,76,76), 19,19);
            }
            p.setPen(Qt::NoPen);
            p.setBrush(white);
            p.drawPolygon(QPolygonF{{23,24}, {27,23}, {60,37}, {60,41}, {27,57}, {24,55},
                                     {24,52}, {34,40}, {45,39}, {33,37}, {23,27}});
        } else {
            p.setPen(QPen(hover ? Qt::white : white, 3.1, Qt::SolidLine,
                          Qt::RoundCap, Qt::RoundJoin));
            if (action_ == Emoji) {
                p.drawEllipse(QPointF(40,40),19,19);
                p.drawArc(QRectF(30,29,20,21), 208*16, 124*16);
                p.setBrush(white);
                p.setPen(Qt::NoPen);
                p.drawEllipse(QPointF(34,36), 2.2,2.2);
                p.drawEllipse(QPointF(46,36), 2.2,2.2);
            } else {
                QPainterPath clip;
                clip.moveTo(55,41);
                clip.lineTo(41,55);
                clip.cubicTo(28,68,14,50,25,38);
                clip.lineTo(41,22);
                clip.cubicTo(51,12,63,25,54,35);
                clip.lineTo(40,49);
                clip.cubicTo(35,54,28,47,33,42);
                clip.lineTo(46,29);
                p.drawPath(clip);
            }
        }
        if (hasFocus() || (hover && action_ != Send)) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor("#c9a2ff"), 2));
            p.drawRoundedRect(QRectF(3,3,74,74), 18,18);
        }
    }

private:
    Action action_;
};
}

ChatInput::ChatInput(QWidget *parent)
    : QWidget(parent), edit_(emoji::composer(this)),
      attachment_(new ComposerButton(ComposerButton::Attach, this)),
      emoji_(new ComposerButton(ComposerButton::Emoji, this)),
      send_(new ComposerButton(ComposerButton::Send, this)),
      counter_(new QLabel(this)), picker_(new QFrame(this, Qt::Popup)) {
    setObjectName("chatInput");
    setFocusProxy(edit_);
    edit_->setObjectName("messageEdit");
    edit_->setAccessibleName(tr("Message"));
    edit_->setPlaceholderText(tr("Type a message..."));
    edit_->setToolTip(tr("Enter to send · Shift+Enter for a new line"));
    edit_->setFrameShape(QFrame::NoFrame);
    edit_->setStyleSheet("background:transparent; border:none; color:#fafaff; padding:0;"
                         "selection-background-color:#7051e7; selection-color:white;");
    QPalette colors = edit_->palette();
    colors.setColor(QPalette::PlaceholderText, QColor("#c3c2e3"));
    edit_->setPalette(colors);
    edit_->document()->setDocumentMargin(0);
    edit_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    edit_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    edit_->setTabChangesFocus(true);
    edit_->installEventFilter(this);
    attachment_->setObjectName("attachmentButton");
    attachment_->setAccessibleName(tr("Attachments unavailable"));
    attachment_->setEnabled(false);
    attachment_->setToolTip(tr("Nexora supports text messages only. File sharing is unavailable."));
    emoji_->setObjectName("emojiButton");
    emoji_->setAccessibleName(tr("Insert emoji"));
    emoji_->setToolTip(emoji_->accessibleName());
    send_->setObjectName("sendButton");
    send_->setAccessibleName(tr("Send message"));
    counter_->setObjectName("byteCounter");
    counter_->setAlignment(Qt::AlignCenter);
    counter_->setToolTip(tr("UTF-8 bytes"));
    picker_->setObjectName("emojiPicker");
    picker_->setStyleSheet("QFrame#emojiPicker {background:#10143b; border:1px solid #7051e7;}"
                           "QToolButton {border:none; border-radius:7px; background:transparent;}"
                           "QToolButton:hover, QToolButton:focus {background:#5730b7;}");
    auto *grid = new QGridLayout(picker_);
    grid->setSpacing(3);
    int index = 0;
    for (const auto *symbol : {u8"👋", u8"😀", u8"😊", u8"😂", u8"🥳", u8"❤️", u8"🎉", u8"🔥",
                               u8"👍", u8"👏", u8"✅", u8"🚀", u8"💜", u8"🤝", u8"🙏", u8"⭐"}) {
        auto *button = new QToolButton(picker_);
        button->setText(QString::fromUtf8(symbol));
        button->setAccessibleName(button->text());
        button->setFocusPolicy(Qt::StrongFocus);
        grid->addWidget(button, index/4, index%4);
        ++index;
        connect(button, &QToolButton::clicked, this, [this, button] {
            picker_->hide();
            if (enabled_ && !pending_) {
                edit_->insertPlainText(button->text());
                focusEditor();
            }
        });
    }
    connect(emoji_, &QPushButton::clicked, this, &ChatInput::showEmojiPicker);
    connect(send_, &QPushButton::clicked, this, &ChatInput::submit);
    connect(edit_, &QPlainTextEdit::textChanged, this, &ChatInput::updateSendButton);
    connect(edit_->document()->documentLayout(), &QAbstractTextDocumentLayout::documentSizeChanged,
            this, &ChatInput::layoutControls);
    updateSendButton();
}

void ChatInput::showEmojiPicker() {
    if (pending_ || !enabled_)
        return;
    for (auto *button : picker_->findChildren<QToolButton*>()) {
        const int size = qMax(34, qRound(52*scale_));
        button->setFixedSize(size,size);
        button->setFont(theme::font(size*.56));
        emoji::formatButton(button,qRound(size*.65));
    }
    picker_->adjustSize();
    const auto at = emoji_->mapToGlobal(QPoint());
    const auto screen = emoji_->screen()->availableGeometry();
    const int x = at.x() + emoji_->width() - picker_->width();
    const int y = at.y() - picker_->height() - 6;
    picker_->move(qMax(x, screen.left()), qMax(y, screen.top()));
    picker_->show();
    picker_->findChild<QToolButton*>()->setFocus();
}

QString ChatInput::getMessage() const { return edit_->toPlainText(); }

void ChatInput::clearMessage() {
    pending_ = false;
    edit_->clear();
    updateSendButton();
}

void ChatInput::setInputEnabled(bool enabled) {
    enabled_ = enabled;
    if (!enabled)
        picker_->hide();
    updateSendButton();
}

bool ChatInput::validateMessage() const {
    return bool(nexora::validateMessage(getMessage().toStdString()));
}

void ChatInput::updateSendButton() {
    const bool editable = enabled_ && !pending_;
    edit_->setReadOnly(!editable);
    emoji_->setEnabled(editable);
    send_->setEnabled(editable && validateMessage());
    const auto bytes = getMessage().toUtf8().size();
    const bool tooLong = bytes > MaxMessageBytes;
    counter_->setVisible(bytes >= MaxMessageBytes - 40);
    counter_->setText(tr("%1/%2").arg(bytes).arg(MaxMessageBytes));
    counter_->setStyleSheet(tooLong ? "color:#ff749f; background:transparent;"
                                    : "color:#bdb7ff; background:transparent;");
    send_->setToolTip(pending_ ? tr("Waiting for acceptance…") :
                      tooLong ? tr("Reduce the message to %1 UTF-8 bytes.").arg(MaxMessageBytes) :
                      tr("Send message (Enter)"));
    layoutControls();
}

void ChatInput::submit() {
    if (!enabled_ || pending_ || !validateMessage())
        return;
    pending_ = true;
    picker_->hide();
    updateSendButton();
    emit messageSubmitted(getMessage());
}

void ChatInput::sendFinished(bool accepted) {
    if (!pending_)
        return;
    pending_ = false;
    if (accepted)
        edit_->clear();
    updateSendButton();
    focusEditor();
}

void ChatInput::focusEditor() {
    if (enabled_)
        edit_->setFocus(Qt::OtherFocusReason);
}

bool ChatInput::eventFilter(QObject *object, QEvent *event) {
    if (object == edit_) {
        if (event->type() == QEvent::FocusIn || event->type() == QEvent::FocusOut)
            update();
        if (event->type() == QEvent::KeyPress) {
            const auto *key = static_cast<QKeyEvent *>(event);
            if ((key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter)
                    && !(key->modifiers() & Qt::ShiftModifier)) {
                if (!key->isAutoRepeat())
                    submit();
                return true;
            }
        }
    }
    return QWidget::eventFilter(object, event);
}

void ChatInput::setScale(qreal scale) {
    scale_ = scale;
    edit_->setFont(theme::font(27*scale));
    edit_->viewport()->setFont(edit_->font());
    edit_->document()->setDefaultFont(edit_->font());
    edit_->viewport()->setPalette(edit_->palette());
    counter_->setFont(theme::font(17*scale));
    layoutControls();
    update();
}

void ChatInput::resizeEvent(QResizeEvent *) {
    layoutControls();
}

void ChatInput::layoutControls() {
    const int side = qRound(80*scale_);
    const int top = (height()-side)/2;
    const int sendX = width()-qRound(100*scale_);
    const int emojiX = sendX-qRound(94*scale_);
    send_->setGeometry(sendX,top,side,side);
    emoji_->setGeometry(emojiX,top,side,side);
    attachment_->setGeometry(qRound(19*scale_),top,side,side);
    const int start = qRound(120*scale_);
    const int extra = !counter_->isHidden() ? qRound(98*scale_) : 0;
    counter_->setGeometry(emojiX-extra, top, extra, side);
    const int lineHeight = edit_->fontMetrics().height()+3;
    const bool multiline = edit_->document()->lineCount() > 1;
    const int editorHeight = qMin(side-qRound(6*scale_), multiline ? 2*lineHeight : lineHeight);
    edit_->setGeometry(start, (height()-editorHeight)/2,
                       qMax(1, emojiX-extra-start), editorHeight);
}

void ChatInput::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal s = scale_, w = width(), h = height();
    const QRectF box = QRectF(rect()).adjusted(s,s,-s,-s);
    QLinearGradient surface(0,0,w,h);
    surface.setColorAt(0, QColor("#0b1035"));
    surface.setColorAt(.46, QColor("#040b2c"));
    surface.setColorAt(1, QColor("#0c0b36"));
    p.setPen(QPen(QColor("#141948"), 1.6*s));
    p.setBrush(surface);
    p.drawRoundedRect(box, 27*s,27*s);

    const QRectF field(18*s, (h-80*s)/2, w-132*s, 80*s);
    QLinearGradient fieldFill(0,0,w,0);
    fieldFill.setColorAt(0, QColor("#090f3a"));
    fieldFill.setColorAt(.5, QColor("#061132"));
    fieldFill.setColorAt(1, QColor("#080e39"));
    QLinearGradient outline(0,0,w,h);
    outline.setColorAt(0, edit_->hasFocus() ? QColor("#7364dc") : QColor("#524cae"));
    outline.setColorAt(.7, QColor("#393b8f"));
    outline.setColorAt(1, QColor("#5037ab"));
    p.setPen(QPen(outline, 1.9*s));
    p.setBrush(fieldFill);
    p.drawRoundedRect(field, 27*s,27*s);

    QRadialGradient glow(w-60*s, h/2, 68*s);
    glow.setColorAt(.44, QColor(128,28,251,74));
    glow.setColorAt(1, Qt::transparent);
    p.fillRect(rect(), glow);
}
}
