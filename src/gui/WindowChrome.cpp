#include "WindowChrome.h"
#include "Theme.h"
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QWindow>
#include <QPainterPath>

namespace nexora {
namespace {
void toggleMaximized(QWidget *w) {
    if (w->isMaximized()) w->showNormal(); else w->showMaximized();
}
class WindowButton final : public QPushButton {
public:
    WindowButton(int kind,QWidget *parent) : QPushButton(parent),kind_(kind) {
        const char* names[]={"Minimize","Maximize or restore","Close"};
        setAccessibleName(names[kind]);setToolTip(names[kind]);
        setFocusPolicy(Qt::NoFocus);
        setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Expanding);
        connect(this,&QPushButton::clicked,this,[this]{
            if(!kind_) window()->showMinimized();
            else if(kind_==1) toggleMaximized(window());
            else window()->close();
        });
    }
    QSize sizeHint() const override {return {0,0};}
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        if(underMouse())p.fillRect(rect(),kind_==2?QColor("#c1265a"):QColor("#31226d"));
        p.translate(width()/2.,height()/2.);
        p.scale(height()/34.,height()/34.);
        p.setPen(QPen(QColor("#f8fbff"),1.32));
        if(!kind_) p.drawLine(-6,0,6,0);
        else if(kind_==1) {
            if (window()->isMaximized()) {
                p.drawRect(-3,-6,9,9);p.setBrush(QColor("#091039"));p.drawRect(-6,-3,9,9);
            } else p.drawRoundedRect(QRectF(-5.4,-5.4,10.8,10.8),.5,.5);
        } else { p.drawLine(-5,-5,5,5);p.drawLine(-5,5,5,-5); }
    }
private:
    int kind_;
};
}
TitleBar::TitleBar(QWidget *parent):QWidget(parent) {
    setObjectName("titleBar");
    auto *layout=new QHBoxLayout(this);
    layout->setSpacing(0);layout->setContentsMargins(0,0,0,0);
    layout->addStretch(683);
    for(int i=0;i<3;++i) layout->addWidget(new WindowButton(i,this),41);
    layout->addStretch(12);
}
void TitleBar::paintEvent(QPaintEvent*) {
    QPainter p(this);p.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
    p.scale(width()/818.,height()/34.);
    QLinearGradient fill(0,0,818,34);
    fill.setColorAt(0,"#260d61");fill.setColorAt(.12,"#0d1041");fill.setColorAt(.54,"#080c35");
    fill.setColorAt(.8,"#0b144b");fill.setColorAt(1,"#050c31");
    p.fillRect(QRectF(0,0,818,34),fill);p.setPen(QColor("#1b2460"));
    p.drawLine(QPointF(0,33.5),QPointF(818,33.5));p.drawLine(142,0,142,34);
    p.drawPixmap(QRect(19,8,22,18),QPixmap(":/logo/small.png"));
    p.setFont(theme::font(136,700));p.setPen(Qt::white);
    p.scale(.1,.1);p.drawText(QRectF(495,0,740,340),Qt::AlignLeft|Qt::AlignVCenter,"Nexora");
}
void TitleBar::mousePressEvent(QMouseEvent *e) {
    if(e->button()==Qt::LeftButton && window()->windowHandle()) window()->windowHandle()->startSystemMove();
}
void TitleBar::mouseDoubleClickEvent(QMouseEvent *e) {
    if(e->button()==Qt::LeftButton) toggleMaximized(window());
}
Edge::Edge(QWidget *parent):QWidget(parent) {setMouseTracking(true);}
void Edge::resizeEvent(QResizeEvent*) {
    QPainterPath inside;
    const double radius = qMax(1.,width()*.0145-6);
    inside.addRoundedRect(QRectF(rect()).adjusted(6,6,-6,-6),radius,radius);
    setMask(QRegion(rect()) - QRegion(inside.toFillPolygon().toPolygon()));
}
Qt::Edges Edge::sides(QPoint pt) const {
    Qt::Edges edges;
    if(pt.x()<18) edges|=Qt::LeftEdge;
    if(pt.x()>width()-18) edges|=Qt::RightEdge;
    if(pt.y()<18) edges|=Qt::TopEdge;
    if(pt.y()>height()-18) edges|=Qt::BottomEdge;
    return edges;
}
void Edge::mouseMoveEvent(QMouseEvent *e) {
    if(window()->isMaximized()) {unsetCursor();return;}
    auto edges=sides(e->pos());
    bool l=edges.testFlag(Qt::LeftEdge),r=edges.testFlag(Qt::RightEdge);
    bool t=edges.testFlag(Qt::TopEdge),b=edges.testFlag(Qt::BottomEdge);
    setCursor((l&&t)||(r&&b)?Qt::SizeFDiagCursor:(l&&b)||(r&&t)?Qt::SizeBDiagCursor:
              (l||r)?Qt::SizeHorCursor:Qt::SizeVerCursor);
}
void Edge::mousePressEvent(QMouseEvent *e) {
    if(e->button()==Qt::LeftButton && !window()->isMaximized())
        window()->windowHandle()->startSystemResize(sides(e->pos()));
}
void Edge::paintEvent(QPaintEvent*) {
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
    auto rectF=QRectF(rect()).adjusted(1,1,-1,-1);
    auto g=theme::gradient(rectF,"#c649ff","#2764ed");
    g.setColorAt(.34,"#6730dc");g.setColorAt(.65,"#6346dd");
    const int radius=window()->isMaximized()?0:qRound(width()*.0145);
    theme::glow(p,rectF,radius,QColor(77,43,239,98),5);
    theme::roundFill(p,rectF,radius,Qt::NoBrush,g,2);
}
}
