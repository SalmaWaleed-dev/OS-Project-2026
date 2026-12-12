#include "Theme.h"
#include "components/EmojiFallback.h"
#include <QApplication>
#include <QFile>
#include <QFontDatabase>
#include <QPainterPath>

namespace nexora::theme {
QFont font(qreal pixels, int weight) {
    QFont result("Lato");
    result.setPixelSize(qMax(9, qRound(pixels)));
    result.setWeight(QFont::Weight(weight));
    result.setHintingPreference(QFont::PreferNoHinting);
    return result;
}
void applyTheme() {
    emoji::initialize();
    for (auto name: {"Regular","Bold","Heavy"})
        if (QFontDatabase::addApplicationFont(QString(":/fonts/Lato-%1.ttf").arg(name)) < 0)
            qWarning("Nexora font unavailable");
    qApp->setFont(font(17));
    QString css;
    for (auto name : {"main","network","local"}) {
        QFile file(QString(":/styles/%1.qss").arg(name));
        if (!file.open(QIODevice::ReadOnly)) qFatal("Nexora theme is missing");
        css += QString::fromUtf8(file.readAll()) + '\n';
    }
    qApp->setStyleSheet(css);
    qApp->setWindowIcon(QIcon(":/logo/small.png"));
}
QLinearGradient gradient(QRectF box, QColor a, QColor b, bool diagonal) {
    QLinearGradient g(box.topLeft(),diagonal ? box.bottomRight() : box.topRight());
    g.setColorAt(0,a); g.setColorAt(1,b);
    return g;
}
void roundFill(QPainter& p, QRectF box, qreal radius, QBrush fill, QBrush border, qreal stroke) {
    p.setPen(QPen(border,stroke)); p.setBrush(fill);
    p.drawRoundedRect(box,radius,radius);
}
void glow(QPainter& p, const QRectF& box, qreal radius, QColor color, qreal spread) {
    p.save();
    p.setBrush(Qt::NoBrush);
    for(int i=10;i>0;--i) {
        QColor c = color;
        c.setAlphaF(color.alphaF()*(11-i)*0.009);
        p.setPen(QPen(c,spread*.2*i));
        p.drawRoundedRect(box,radius,radius);
    }
    p.restore();
}
void icon(QPainter& p, QString name, QRectF r, QColor c) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(r.topLeft());
    p.scale(r.width()/24, r.height()/24);
    p.setBrush(c); p.setPen(Qt::NoPen);
    QPainterPath path;
    if(name=="profile") {
        p.drawEllipse(QPointF(12,6.1),5,5.2);
        path.moveTo(2,22); path.cubicTo(1,9,23,9,22,22); path.closeSubpath();
        p.drawPath(path);
    } else if(name=="crown") {
        p.drawPolygon(QPolygonF{{1.6,6.3},{7.7,11},{12,3},{16.5,11},{22.4,6.3},{20.2,18},{3.8,18}});
        for (auto a : {QPointF(1.8,6.3),QPointF(12,2.8),QPointF(22.2,6.3)}) p.drawEllipse(a,1.65,1.65);
        p.drawRoundedRect(QRectF(3.6,19,16.8,2.8),1.4,1.4);
    } else if(name=="back" || name=="arrow") {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(c,name=="back"?3.4:2.7,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        if(name=="back") p.drawPolyline(QPolygonF{{15.3,4},{6.8,12},{15.3,20}});
        else {
            p.drawLine(QPointF(2,12),QPointF(21,12));
            p.drawPolyline(QPolygonF{{14,5},{21,12},{14,19}});
        }
    } else if (name=="home") {
        p.drawPolygon(QPolygonF{{0,11},{12,1},{24,11},{21,12},{21,22},{15,22},{15,15},{9,15},{9,22},{3,22},{3,12}});
    } else if (name=="about") {
        path.addEllipse(QPointF(12,12),11.5,11.5);
        path.addRoundedRect(QRectF(10.6,10,2.8,9),1,1);
        path.addEllipse(QPointF(12,6.5),1.65,1.65);
        p.drawPath(path);
    } else if (name=="settings") {
        path.addEllipse(QPointF(12,12),9.1,9.1);
        path.addEllipse(QPointF(12,12),4.6,4.6);
        p.drawPath(path);
        for(int i=0;i<8;++i) {
            p.translate(12,12);p.rotate(45);p.translate(-12,-12);
            p.drawRoundedRect(QRectF(9.3,.3,5.4,5),1.6,1.6);
        }
    } else {
        if (name=="local") { p.translate(24,0);p.scale(-1,1); }
        path.addRoundedRect(QRectF(1,2,22,18.6),5,5);
        path.addRoundedRect(QRectF(4.3,5.3,15.4,11.1),2.7,2.7);
        p.drawPath(path);
        p.drawPolygon(QPolygonF{{4,18},{2.6,24},{12,19}});
        for(int i: {7,12,17}) p.drawEllipse(QPointF(i,11),1.2,1.2);
    }
    p.restore();
}
class Back final : public QPushButton {
public:
    using QPushButton::QPushButton;
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(width()/36., height()/36.);
        const QRectF box(1.3,1.3,33.4,33.4);
        glow(p,box,17,QColor(95,22,246,130),4);
        roundFill(p,box,17,underMouse() || isDown()?QColor("#3c1887"):QColor(10,12,54,140),
                  hasFocus()?QBrush(Qt::white):QBrush(gradient(box,"#861cff","#d588fe")),1.5);
        theme::icon(p,"back",{9,9,18,18},Qt::white);
    }
};
QPushButton *backButton(QWidget *parent) {
    auto b=new Back(parent);
    b->setObjectName("backButton"); b->setAccessibleName(QObject::tr("Back"));
    b->setCursor(Qt::PointingHandCursor); b->setToolTip(QObject::tr("Back"));
    return b;
}
Canvas::Canvas(QWidget *parent,const QString &art): QWidget(parent),art_(":/images/"+art+".png") {}
void Canvas::resizeEvent(QResizeEvent*) {
    scale_=qMin(width()/676.,height()/419.);
    origin_={(width()-676*scale_)/2,(height()-419*scale_)/2};
    arrange();
}
void Canvas::place(QWidget *w, QRectF r, qreal size, int weight) {
    w->setGeometry(QRectF(origin_+r.topLeft()*scale_,r.size()*scale_).toRect());
    if (size) w->setFont(theme::font(size*scale_,weight));
}
QLabel *Canvas::label(QString text) {
    auto w = new QLabel(text,this);
    w->setTextFormat(Qt::PlainText);
    w->setAlignment(Qt::AlignCenter);
    w->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return w;
}
void Canvas::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
    p.drawPixmap(rect(),art_);
    p.translate(origin_); p.scale(scale_,scale_);
    decorate(p);
}
void Canvas::rules(QPainter& p, qreal y, qreal gap, bool purple) {
    for(int d : {-1,1}) {
        QPointF from(338+d*gap,y), to(338+d*239,y);
        QLinearGradient grad(from,to);
        grad.setColorAt(0,purple && d==-1?"#cc6fed":"#5badd7");
        grad.setColorAt(1,Qt::transparent);
        p.setPen(QPen(grad,1.45));p.drawLine(from,to);
    }
}
}
