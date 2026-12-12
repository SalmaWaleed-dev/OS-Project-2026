#pragma once
#include "gui/Theme.h"
namespace nexora {
class HomePage final : public theme::Canvas {
    Q_OBJECT
public:
    explicit HomePage(QWidget *parent=nullptr);
signals:
    void networkSelected();
    void localSelected();
private:
    void arrange() override;
    void decorate(QPainter&) override;
    QLabel *heading_, *subtitle_, *slogan_, *mode_;
    QPushButton *network_, *local_;
    QPixmap logo_{":/logo/nexora.png"};
};
}
