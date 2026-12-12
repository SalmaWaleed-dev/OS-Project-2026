#pragma once
#include "gui/Theme.h"
namespace nexora {
class AboutPage final: public theme::Canvas {
    Q_OBJECT
public:
    explicit AboutPage(QWidget* parent=nullptr);
signals:
    void backRequested();
private:
    void arrange() override;
    QPushButton *back_;
    QLabel *title_, *body_;
};
}
