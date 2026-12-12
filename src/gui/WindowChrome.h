#pragma once
#include <QWidget>

namespace nexora {
class TitleBar final : public QWidget {
public:
    explicit TitleBar(QWidget *parent);
private:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseDoubleClickEvent(QMouseEvent*) override;
};
class Edge final : public QWidget {
public:
    explicit Edge(QWidget *parent);
private:
    void resizeEvent(QResizeEvent*) override;
    void paintEvent(QPaintEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    Qt::Edges sides(QPoint) const;
};
}
