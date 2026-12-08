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
    layout->setContentsMargins(12, 6, 12, 6);
    layout->setSpacing(2);

    label_ = new QLabel(this);
    label_->setObjectName("floatingLabel");
    label_->setMaximumHeight(0);
    layout->addWidget(label_);

    edit_ = new QLineEdit(this);
    edit_->setObjectName("floatingEdit");
    edit_->setMinimumHeight(28);
    layout->addWidget(edit_);

    labelAnim_ = new QPropertyAnimation(label_, "maximumHeight", this);
    labelAnim_->setDuration(180);
    labelAnim_->setEasingCurve(QEasingCurve::OutCubic);

    edit_->installEventFilter(this);
    connect(edit_, &QLineEdit::textChanged, this, &FloatingLabelLineEdit::onTextChanged);
    connect(edit_, &QLineEdit::returnPressed, this, &FloatingLabelLineEdit::returnPressed);
}


QString FloatingLabelLineEdit::text() const {
    return edit_->text();
}

void FloatingLabelLineEdit::setText(const QString& text) {
    edit_->setText(text);
    updateLabelPosition(!text.isEmpty());
}

void FloatingLabelLineEdit::setPlaceholder(const QString& text) {
    label_->setText(text);
    edit_->setPlaceholderText(text);
}

void FloatingLabelLineEdit::setEchoMode(QLineEdit::EchoMode mode) {
    edit_->setEchoMode(mode);
}

bool FloatingLabelLineEdit::eventFilter(QObject* watched, QEvent* event) {
    if (watched == edit_) {
        if (event->type() == QEvent::FocusIn) {
            updateLabelPosition(true);
        } else if (event->type() == QEvent::FocusOut) {
            if (edit_->text().isEmpty()) updateLabelPosition(false);
        }
    }
    return QFrame::eventFilter(watched, event);
}

void FloatingLabelLineEdit::onTextChanged(const QString& text) {
    if (!floating_ && !text.isEmpty()) updateLabelPosition(true);
    emit textChanged(text);
}

void FloatingLabelLineEdit::updateLabelPosition(bool floating) {
    if (floating == floating_) return;
    floating_ = floating;

    labelAnim_->stop();
    labelAnim_->setStartValue(label_->maximumHeight());
    labelAnim_->setEndValue(floating ? 18 : 0);
    labelAnim_->start();

    setProperty("floating", floating);
    style()->unpolish(this);
    style()->polish(this);
}
