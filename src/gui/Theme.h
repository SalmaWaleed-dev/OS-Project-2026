#pragma once
#include <QPushButton>
#include <QPainter>
#include <QLabel>
namespace nexora::theme {
QFont font(qreal pixels, int weight=400);
void applyTheme();
void icon(QPainter& painter, QString name, QRectF bounds, QColor color);
QPushButton *backButton(QWidget *parent);
void glow(QPainter& p, const QRectF& box, qreal radius, QColor color, qreal spread=9);
void roundFill(QPainter& p, QRectF box, qreal radius, QBrush fill, QBrush border, qreal stroke=1);
QLinearGradient gradient(QRectF box, QColor a, QColor b, bool diagonal=true);

// The reference crop defines a logical layout. Extra space centers the content
// instead of stretching glyphs, cards or circular icons on ultrawide monitors.
class Canvas : public QWidget {
public:
    explicit Canvas(QWidget *parent=nullptr, const QString &art="setup");
protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    virtual void decorate(QPainter&) {}
    virtual void arrange() {}
    void place(QWidget *w, QRectF r, qreal size=0, int weight=400);
    QLabel *label(QString text);
    void rules(QPainter&, qreal midY, qreal gap, bool purple);
    qreal scale_ = 1;
private:
    QPixmap art_;
    QPointF origin_;
};
}
