#pragma once

#include "gui/Theme.h"

#include <QDialog>
#include <QHBoxLayout>
#include <QVariant>
#include <QVBoxLayout>

namespace nexora::dialogUi {

inline QLabel *label(QVBoxLayout *layout, const QString &text, const QString &name) {
    auto *view = new QLabel(layout->parentWidget());
    view->setObjectName(name);
    view->setTextFormat(Qt::PlainText);
    view->setText(text);
    view->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    view->setWordWrap(true);
    view->setFont(theme::font(17));
    layout->addWidget(view);
    return view;
}

inline QVBoxLayout *setup(QDialog *dialog, const QString &name, const QString &title) {
    dialog->setObjectName(name);
    dialog->setWindowFlag(Qt::FramelessWindowHint);
    dialog->setAttribute(Qt::WA_TranslucentBackground);
    dialog->setAttribute(Qt::WA_StyledBackground);
    dialog->setWindowTitle(title);
    dialog->setAccessibleName(title);
    dialog->setFixedWidth(464);
    auto *layout = new QVBoxLayout(dialog);
    layout->setContentsMargins(30, 26, 30, 26);
    layout->setSpacing(12);
    auto *heading = label(layout, title, "dialogTitle");
    heading->setFont(theme::font(26, 700));
    return layout;
}

inline QHBoxLayout *actions(QVBoxLayout *layout) {
    layout->addSpacing(9);
    auto *row = new QHBoxLayout;
    layout->addLayout(row);
    row->setSpacing(12);
    row->addStretch();
    return row;
}

inline QPushButton *action(QHBoxLayout *row, const QString &title, const QString &name,
                           const char *style = nullptr) {
    auto *button = new QPushButton(title, row->parentWidget());
    button->setObjectName(name);
    button->setAutoDefault(true);
    button->setFont(theme::font(17, 700));
    button->setMinimumWidth(115);
    button->setCursor(Qt::PointingHandCursor);
    if (style) button->setProperty(style, true);
    row->addWidget(button);
    return button;
}

} // namespace nexora::dialogUi
