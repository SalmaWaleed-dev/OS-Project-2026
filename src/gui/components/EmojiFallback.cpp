#include "EmojiFallback.h"
#include <QApplication>
#include <QFile>
#include <QFontDatabase>
#include <QPainter>
#include <QSyntaxHighlighter>
#include <QTextBlock>
#include <QTextBoundaryFinder>
#include <QToolButton>

namespace nexora::emoji {
namespace {
bool useFallback() { return qApp->property("nexoraEmojiFallback").toBool(); }
QString imageFor(const QString &cluster) {
    auto points=cluster.toUcs4();
    if (points.size()==2 && points[1]==0xfe0f) points.removeLast();
    if (points.size()!=1 || points.front()<0x2000) return {};
    auto key=QString(":/emoji/%1.png").arg(uint(points.front()),0,16);
    return QFile::exists(key)?key:QString{};
}

// Only style grapheme clusters. The document keeps the actual Unicode sequence
// for selection, accessibility, byte counts, IME editing and the transport.
class Glyphs final : public QSyntaxHighlighter {
public:
    explicit Glyphs(QTextDocument *doc): QSyntaxHighlighter(doc) {}
    void highlightBlock(const QString &s) override {
        QTextBoundaryFinder boundaries(QTextBoundaryFinder::Grapheme,s);
        int start=0;
        for(int end=boundaries.toNextBoundary();end>=0;start=end,end=boundaries.toNextBoundary()) {
            if (s[start].unicode()<0x2000) continue;
            const auto cluster=s.mid(start,end-start);
            const QString file=imageFor(cluster);
            const auto scalar=cluster.toUcs4().value(0);
            if (file.isEmpty() && (scalar<0x1f000 || scalar>0x1faff)) continue;
            QTextCharFormat format;
            format.setFontFamilies({"Noto Emoji"});
            if (!file.isEmpty()) {
                format.setForeground(Qt::transparent);
                format.setProperty(QTextFormat::UserProperty,file);
            }
            setFormat(start,end-start,format);
        }
    }
};

template<class Editor> class PortableEditor final : public Editor {
public:
    explicit PortableEditor(QWidget *parent): Editor(parent) {
        new Glyphs(this->document());
    }
private:
    void paintEvent(QPaintEvent *event) override {
        Editor::paintEvent(event);
        QPainter p(this->viewport());
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const qreal size=this->font().pixelSize()*1.16;
        for(auto block=this->document()->begin();block.isValid();block=block.next()) {
            const auto spans=block.layout()->formats();
            for(const auto &span:spans) {
                const auto file=span.format.property(QTextFormat::UserProperty).toString();
                if (file.isEmpty()) continue;
                QTextCursor cursor(block);
                cursor.setPosition(block.position()+span.start);
                // Consecutive equal format runs can coalesce in a text layout.
                const int limit=cursor.position()+span.length;
                while (cursor.position()<limit) {
                    const auto at=this->cursorRect(cursor);
                    if (at.top()>=this->viewport()->height()) break;
                    const QPixmap glyph(file);
                    p.drawPixmap(QRectF(at.left(), at.center().y()-size*.5, size*1.06,size),
                                 glyph,glyph.rect());
                    if(!cursor.movePosition(QTextCursor::NextCharacter)) break;
                }
            }
        }
    }
};
}

void initialize() {
    const auto fonts=QFontDatabase::families();
#ifdef Q_OS_WIN
    const bool color=fonts.contains("Segoe UI Emoji");
#else
    const bool color=fonts.contains("Noto Color Emoji") || fonts.contains("Apple Color Emoji");
#endif
    if(!color && QFontDatabase::addApplicationFont(":/fonts/NotoEmoji-Regular.ttf")>=0)
        qApp->setProperty("nexoraEmojiFallback",true);
}
QPlainTextEdit *composer(QWidget *parent) {
    if(useFallback()) return new PortableEditor<QPlainTextEdit>(parent);
    return new QPlainTextEdit(parent);
}
QTextEdit *message(QWidget *parent) {
    if(useFallback()) return new PortableEditor<QTextEdit>(parent);
    return new QTextEdit(parent);
}
void formatButton(QToolButton *button,int pixels) {
    if(!useFallback()) return;
    const auto file=imageFor(button->text());
    if(file.isEmpty()) return;
    button->setIcon(QIcon(file));
    button->setIconSize({pixels,pixels});
    button->setToolButtonStyle(Qt::ToolButtonIconOnly);
}
}
