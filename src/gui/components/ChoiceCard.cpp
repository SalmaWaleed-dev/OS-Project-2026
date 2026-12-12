#include "ChoiceCard.h"
#include "gui/Theme.h"
#include <QPainterPath>
namespace nexora {
using namespace theme;
ChoiceCard::ChoiceCard(Kind k, QWidget *parent) : QPushButton(parent),kind_(k) {
    const char* names[]={"networkCard","localCard","hostCard","joinCard"};
    setObjectName(names[k]);
    switch(k) {
    case Network: title_=tr("Network Chat"); first_=tr("Chat over TCP/IP"); second_=tr("across multiple devices."); break;
    case Local: title_=tr("Local Chat"); first_=tr("Chat locally using"); second_=tr("Shared Memory."); break;
    case Host: title_=tr("Host"); first_=tr("Create a new chat room"); second_=tr("and start chatting."); break;
    case Join: title_=tr("Join"); first_=tr("Join an existing chat room."); break;
    }
    action_ = k==Host ? tr("Create Room") : k==Join ? tr("Join Room") : tr("Enter");
    setText(action_);
    setAccessibleName(title_+" · "+action_);
    setAccessibleDescription(first_+" "+second_);
    setCursor(Qt::PointingHandCursor);
}
void ChoiceCard::setBusy(bool busy) { busy_=busy;update(); }
void ChoiceCard::drawSymbol(QPainter &p, QRectF bounds) {
    p.save();
    p.translate(bounds.topLeft()); p.scale(bounds.width()/50,bounds.height()/36);
    QColor c = kind_==Network?"#ef78ff":"#13eaff";
    QRadialGradient haze(25,15,25);
    haze.setColorAt(0,QColor(c.red(),c.green(),c.blue(),55));haze.setColorAt(1,Qt::transparent);
    p.fillRect(QRectF(-3,-10,56,55),haze);
    QLinearGradient fill(15,0,27,36);
    fill.setColorAt(0,kind_==Network?"#ffa0fb":"#1ffff1");
    fill.setColorAt(1,kind_==Network?"#bc39ef":kind_==Host?"#1095ff":"#00b7f2");
    p.setPen(Qt::NoPen);p.setBrush(fill);
    if(kind_==Network) {
        p.setBrush(Qt::NoBrush);p.setPen(QPen(fill,5.6,Qt::SolidLine,Qt::FlatCap));
        for (double rad : {29.5,18.5}) p.drawArc(QRectF(25-rad,33-rad,rad*2,rad*2),44*16,92*16);
        p.setBrush(fill);p.setPen(Qt::NoPen);
        p.drawPolygon(QPolygonF{{18.5,29},{21,26},{25,25},{29,26},{31.5,29},{25,36}});
    } else if (kind_==Local) {
        for (int x: {9,41}) {
            p.drawEllipse(QPointF(x,11.3),5.1,5.5);
            QPainterPath path;
            path.moveTo(x-9,31);path.cubicTo(x-9,16,x+9,16,x+9,31);path.closeSubpath();
            QPainterPath cut;cut.addEllipse(QPointF(25,33),15.4,15.);
            p.drawPath(path.subtracted(cut));
        }
        p.drawEllipse(QPointF(25,8),7.2,7.5);
        QPainterPath path;
        path.moveTo(12,34);path.cubicTo(12,15,38,15,38,34);path.closeSubpath();p.drawPath(path);
    } else if(kind_==Host) {
        p.drawPolygon(QPolygonF{{4,9},{16,17},{25,3},{34,17},{46,9},{41.7,28.5},{8.3,28.5}});
        for(auto a:{QPointF(4,9),QPointF(25,3),QPointF(46,9)}) p.drawEllipse(a,3,3);
        p.drawRoundedRect(QRectF(8.5,30,33,5),2.5,2.5);
    } else {
        QPainterPath door;
        door.moveTo(26,11);door.lineTo(26,4);door.lineTo(40,4);door.lineTo(40,28);
        door.quadTo(40,33,35,33);door.lineTo(26,33);
        p.setBrush(Qt::NoBrush); p.setPen(QPen(fill,7,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));p.drawPath(door);
        p.setPen(QPen(fill,5.2,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.drawLine(5,26,31,26);p.drawPolyline(QPolygonF{{24,19},{31,26},{24,33}});
    }
    p.restore();
}
void ChoiceCard::paintEvent(QPaintEvent*) {
    QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
    p.scale(width()/274.,height()/192.);
    p.translate(12,10+(isDown()?1:0));
    bool teal=kind_==Local||kind_==Join, purple=kind_==Network;
    QRectF body(0,0,250,171);
    QColor start=teal?"#005c62":purple?"#3b0797":"#003dcc";
    QColor end=teal?"#00577c":purple?"#2b1bad":"#0141ac";
    QColor edge=teal?"#26fff1":purple?"#fb89ff":"#51faff";
    QColor rim=teal?"#00aecd":purple?"#5359ff":"#008cff";
    if(!isEnabled() && !busy_) p.setOpacity(.64);
    glow(p,body,20,QColor(rim.red(),rim.green(),rim.blue(),underMouse()?146:46),11);
    QLinearGradient fill(0,0,250,55);
    fill.setColorAt(0,start);fill.setColorAt(.2,teal?"#003048":purple?"#200866":"#021b66");
    fill.setColorAt(.75,teal?"#012e45":purple?"#0b0e50":"#021149");
    fill.setColorAt(1,teal?"#004361":purple?"#161778":"#022076");
    QLinearGradient outline=gradient(body,edge,rim);
    outline.setColorAt(.4,teal?"#039eaf":purple?"#783def":"#2467ce");
    p.save();
    p.setOpacity(p.opacity()*.86);
    roundFill(p,body,20,fill,outline,1.25);p.restore();
    p.save(); QPainterPath clip;clip.addRoundedRect(body,20,20);p.setClipPath(clip);
    glow(p,body,20,end,34);
    glow(p,body,20,QColor(edge.red(),edge.green(),edge.blue(),48),17);
    for(auto pt: {body.topLeft(),body.bottomRight()}) {
        QRadialGradient g(pt,84);
        QColor peak=pt==body.topLeft()?edge:end;
        peak.setAlpha(kind_==Host?46:42);
        g.setColorAt(0,peak);
        g.setColorAt(.56,QColor(start.red(),start.green(),start.blue(),52));g.setColorAt(1,Qt::transparent);
        p.fillRect(body,g);
    }
    p.restore();
    // Narrow highlights follow the curved edge, including the blue flare on Host.
    QLinearGradient light(0,0,92,68);
    QColor hot=edge;
    hot.setAlpha(kind_==Host?238:166);
    light.setColorAt(0,hot);
    light.setColorAt(.75,Qt::transparent);
    if (kind_==Host) {
        for (int i=9; i>0; --i) {
            p.setOpacity(.047);
            roundFill(p,body,20,Qt::NoBrush,light,i*1.45);
        }
        p.setOpacity(1);
    }
    roundFill(p,body,20,Qt::NoBrush,light,1.35);
    if(hasFocus() || underMouse()) roundFill(p,body,20,QColor(255,255,255,9),hasFocus()?QColor(Qt::white):edge,1.6);
    drawSymbol(p,kind_==Local?QRectF(98,13,54,35):purple?QRectF(100,14,50,35):QRectF(102,16,46,36));
    auto text=[&](qreal y,QString s,qreal size,int weight) {
        p.setFont(theme::font(size*10,weight)); p.setPen(Qt::white);
        p.save();p.scale(.1,.1);
        p.drawText(QRectF(0,(y-13)*10,2500,260),Qt::AlignCenter,s);p.restore();
    };
    text(kind_==Host||kind_==Join?70:68,title_,19.4,800);
    text(92,first_,kind_==Network?12.6:13.5,400);text(108,second_,kind_==Network?12.1:13.5,400);
    qreal w=kind_==Host?131:kind_==Join?129:purple?120:116;
    QRectF pill(125-w/2,126,w,33);
    glow(p,pill,16,teal?QColor(0,209,198,130):end,10);
    QLinearGradient button=gradient(pill,teal?"#01b2b4":purple?"#af1be8":"#009aff",teal?"#00888d":purple?"#1625eb":"#0059f2",false);
    button.setColorAt(.64,teal?"#005e6d":purple?"#331cb8":"#013fd7");
    roundFill(p,pill,16,button,gradient(pill,edge,rim),1.6);
    p.save();QPainterPath lip;lip.addRoundedRect(pill,16,16);p.setClipPath(lip);glow(p,pill,16,edge,9);p.restore();
    p.setPen(Qt::white);
    p.setFont(theme::font(138,800));
    p.save();p.scale(.1,.1);
    p.drawText(QRectF(pill.x()*10,1260,(w-(busy_?0:23))*10,330),Qt::AlignCenter,busy_?tr("Connecting…"):action_);
    p.restore();
    if(!busy_) theme::icon(p,"arrow",{pill.right()-(kind_==Host?31.:kind_==Join?34.:41.),134,17,17},Qt::white);
}
}
