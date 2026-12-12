#include "MessageBubble.h"
#include "EmojiFallback.h"
#include "gui/Theme.h"
#include <QDateTime>
#include <QLabel>
#include <QPainter>
#include <QTextEdit>
#include <QTextDocument>

namespace nexora {
MessageBubble::MessageBubble(const Message &message, bool ownMessage, ChatSystem system,
                             QWidget *parent)
    : QWidget(parent), own_(ownMessage), sender_(new QLabel(this)), time_(new QLabel(this)),
      body_(emoji::message(this)), senderName_(QString::fromStdString(message.senderName)) {
    setObjectName("messageBubble");
    setProperty("ownMessage", own_);
    setProperty("local", system == ChatSystem::Local);
    const auto text = QString::fromStdString(message.text);
    const auto sent = QDateTime::fromSecsSinceEpoch(message.timestamp).toString("hh:mm AP");
    setAccessibleName(senderName_ + ", " + sent + ", " + text);
    for (auto *label : {sender_, time_}) {
        label->setTextFormat(Qt::PlainText);
        label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        label->setStyleSheet("background:transparent; color:#fdfbff; border:none; padding:0;");
    }
    sender_->setObjectName("messageSender");
    sender_->setToolTip(senderName_.toHtmlEscaped());
    time_->setObjectName("messageTime");
    time_->setStyleSheet("background:transparent; color:#dad7ff; border:none; padding:0;");
    time_->setText(sent);
    if (own_) {
        time_->setToolTip(system == ChatSystem::Network
            ? tr("Accepted by the server") : tr("Added to the shared queue"));
    }

    // A read-only text document keeps both arbitrary word wrapping and native text selection.
    body_->setObjectName("messageText");
    body_->setReadOnly(true);
    body_->setAcceptRichText(false);
    body_->setFrameShape(QFrame::NoFrame);
    body_->setStyleSheet("background:transparent; color:#fbfbff; border:none; padding:0;"
                         "selection-background-color:#7051e7; selection-color:white;");
    body_->setFocusPolicy(Qt::ClickFocus);
    body_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    body_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    body_->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    body_->document()->setDocumentMargin(0);
    body_->setPlainText(text);
}

void MessageBubble::positionInRow(int rowWidth, int top, qreal scale) {
    scale_ = scale;
    auto px = [scale](int n) { return qRound(n*scale); };
    const QFont nameFont = theme::font(24*scale, 700);
    const QFont textFont = theme::font(24*scale);
    const QFont timeFont = theme::font(19*scale);
    sender_->setFont(nameFont);
    time_->setFont(timeFont);
    body_->setFont(textFont);
    body_->document()->setDefaultFont(textFont);

    const int left = px(22), right = px(19);
    const int timeWidth = QFontMetrics(timeFont).horizontalAdvance(time_->text()) + 3;
    const int checkWidth = own_ ? px(32) : 0;
    const int meta = timeWidth + checkWidth + px(26);
    const int maxWidth = qMax(px(225), qRound(rowWidth*.86));
    const int nameWidth = QFontMetrics(nameFont).horizontalAdvance(senderName_) + 2;
    // Account for any wide fallback glyphs (including emoji) before assigning the wrap width.
    auto *doc = body_->document();
    doc->setTextWidth(-1);
    const int textWidth = qCeil(doc->idealWidth()) + 3;
    const int content = qMin(maxWidth - left - right, qMax(nameWidth, textWidth + meta));
    const int bubbleWidth = left + content + right;
    const int wrapWidth = qMax(1, content-meta);
    doc->setTextWidth(wrapWidth);
    const int textHeight = qCeil(doc->size().height());
    const int bubbleHeight = qMax(px(own_ ? 101 : 96), px(49)+textHeight+px(15));
    const int x = own_ ? rowWidth - bubbleWidth - px(14) : px(30);
    setGeometry(qMax(0,x), top, bubbleWidth, bubbleHeight);
    sender_->setText(QFontMetrics(nameFont).elidedText(senderName_, Qt::ElideRight, content));
    sender_->setGeometry(left, px(11), content, px(36));
    body_->setGeometry(left, px(49), wrapWidth, textHeight+2);
    time_->setGeometry(width()-right-checkWidth-timeWidth, height()-px(40), timeWidth, px(29));
}

void MessageBubble::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal s = scale_, w = width(), h = height();
    const QRectF outline = QRectF(rect()).adjusted(s,s,-s,-s);
    QLinearGradient fill(0,0,w,qMin(h,135*s));
    QLinearGradient border(0,0,w,h);
    if (own_) {
        fill.setColorAt(0, QColor("#6218eb"));
        fill.setColorAt(.55, QColor("#4b0bd1"));
        fill.setColorAt(.88, QColor("#4009bd"));
        fill.setColorAt(1, QColor("#4532dc"));
        border.setColorAt(0, QColor("#8144fe"));
        border.setColorAt(.68, QColor("#4108ba"));
        border.setColorAt(1, QColor("#6559f8"));
    } else {
        fill.setColorAt(0, QColor("#19184d"));
        fill.setColorAt(.35, QColor("#141643"));
        fill.setColorAt(1, QColor("#0d173e"));
        border.setColorAt(0, QColor("#262664"));
        border.setColorAt(.6, QColor("#131944"));
        border.setColorAt(1, QColor("#0c1237"));
    }
    p.setBrush(fill);
    p.setPen(QPen(border, s));
    p.drawRoundedRect(outline, 22*s, 22*s);
    if (own_) {
        QRadialGradient glint(outline.bottomRight(),110*s);
        glint.setColorAt(0,QColor(99,176,255,182));
        glint.setColorAt(.48,QColor(91,92,250,70));
        glint.setColorAt(1,Qt::transparent);
        p.setPen(Qt::NoPen);p.setBrush(glint);
        p.drawRoundedRect(outline,22*s,22*s);
        const qreal x = w-42*s, y = h-24*s;
        p.setPen(QPen(QColor("#cdbfff"), 2*s, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        for (int i : {0,9}) {
            const qreal start = x+i*s;
            p.drawPolyline(QPolygonF{{start,y}, {start+4*s,y+4*s}, {start+14*s,y-8*s}});
        }
    }
}
}
