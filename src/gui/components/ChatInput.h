#pragma once

#include <QWidget>
class QFrame;
class QLabel;
class QPlainTextEdit;
class QPushButton;

namespace nexora {
class ChatInput final : public QWidget {
    Q_OBJECT
public:
    explicit ChatInput(QWidget *parent = nullptr);
    QString getMessage() const;
    void clearMessage();
    void setInputEnabled(bool enabled);
    bool validateMessage() const;
    void setScale(qreal scale);
    void sendFinished(bool accepted);
    void focusEditor();

signals:
    void messageSubmitted(QString text);

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    bool eventFilter(QObject *, QEvent *) override;

private:
    void submit();
    void updateSendButton();
    void showEmojiPicker();
    void layoutControls();

    QPlainTextEdit *edit_;
    QPushButton *attachment_, *emoji_, *send_;
    QLabel *counter_;
    QFrame *picker_;
    qreal scale_ = 1;
    bool enabled_ = false, pending_ = false;
};
}
