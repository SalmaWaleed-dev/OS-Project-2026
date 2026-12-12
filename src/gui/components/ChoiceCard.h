#pragma once
#include <QPushButton>
namespace nexora {
class ChoiceCard final : public QPushButton {
public:
    enum Kind { Network, Local, Host, Join };
    ChoiceCard(Kind kind, QWidget *parent);
    void setBusy(bool busy);
private:
    void paintEvent(QPaintEvent*) override;
    void drawSymbol(QPainter &p, QRectF bounds);
    Kind kind_;
    QString title_, first_, second_, action_;
    bool busy_ = false;
};
}
