#include "FloatingLabelLineEdit.h"

#include <QFocusEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPropertyAnimation>
#include <QStyle>
#include <QVBoxLayout>

FloatingLabelLineEdit::FloatingLabelLineEdit(QWidget* parent) : QFrame(parent) {
    setObjectName("floatingLabelLineEdit");
    setAttribute(Qt::WA_StyledBackground, true);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 4, 0, 0);
    layout->setSpacing(6);

    label_ = new QLabel(this);
    label_->setObjectName("floatingLabel");
    layout->addWidget(label_);

    edit_ = new QLineEdit(this);
    edit_->setObjectName("floatingEdit");
    edit_->setMinimumHeight(40);
    layout->addWidget(edit_);

    connect(edit_, &QLineEdit::textChanged, this, &FloatingLabelLineEdit::onTextChanged);
    connect(edit_, &QLineEdit::returnPressed, this, &FloatingLabelLineEdit::returnPressed);
}

QString FloatingLabelLineEdit::text() const {
    return edit_->text();
}

void FloatingLabelLineEdit::setText(const QString& text) {
    edit_->setText(text);
}

void FloatingLabelLineEdit::setPlaceholder(const QString& text) {
    label_->setText(text);
    edit_->setPlaceholderText("Enter " + text.toLower() + "...");
}

void FloatingLabelLineEdit::setEchoMode(QLineEdit::EchoMode mode) {
    edit_->setEchoMode(mode);
}

bool FloatingLabelLineEdit::eventFilter(QObject* watched, QEvent* event) {
    return QFrame::eventFilter(watched, event);
}

void FloatingLabelLineEdit::onTextChanged(const QString& text) {
    emit textChanged(text);
}

void FloatingLabelLineEdit::updateLabelPosition(bool floating) {
    Q_UNUSED(floating);
}
