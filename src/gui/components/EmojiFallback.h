#pragma once
#include <QPlainTextEdit>
#include <QTextEdit>
class QToolButton;

namespace nexora::emoji {
// Called once after QApplication startup. Ordinary installations keep native emoji.
void initialize();
QPlainTextEdit *composer(QWidget *parent);
QTextEdit *message(QWidget *parent);
void formatButton(QToolButton *button, int pixels);
}
