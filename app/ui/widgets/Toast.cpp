#include "Toast.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QShowEvent>
#include <QStyle>
#include <QTimer>

Toast::Toast(QWidget* parent) : QFrame(parent) {
    setObjectName("toast");
    setAttribute(Qt::WA_TransparentForMouseEvents, false);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);

    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(16, 10, 16, 10);

    label_ = new QLabel(this);
    label_->setObjectName("toastLabel");
    label_->setWordWrap(true);
    label_->setAlignment(Qt::AlignCenter);
    root->addWidget(label_);

    timer_ = new QTimer(this);
    timer_->setSingleShot(true);
    connect(timer_, &QTimer::timeout, this, &Toast::hide);
}

void Toast::setText(const QString& text) {
    label_->setText(text);
    adjustSize();
}

void Toast::setSeverity(Severity severity) {
    severity_ = severity;
    setProperty("state", severity == Severity::Info     ? "info"
                          : severity == Severity::Success  ? "success"
                          : severity == Severity::Warning  ? "warning"
                                                           : "error");
    style()->unpolish(this);
    style()->polish(this);
}

void Toast::showEvent(QShowEvent* e) {
    QFrame::showEvent(e);
    raise();
}

void Toast::hideEvent(QHideEvent* e) {
    timer_->stop();
    QFrame::hideEvent(e);
}

void Toast::showMessage(QWidget* host,
                 const QString& text,
                 Severity severity,
                 int durationMs) {
    if (!host) return;
    auto* t = new Toast(host);
    t->setAttribute(Qt::WA_DeleteOnClose, true);
    t->setText(text);
    t->setSeverity(severity);
    t->adjustSize();

    const int marginX = 16;
    const int marginY = 16;
    const QSize sz = t->sizeHint();
    const QRect pr = host->rect();
    int x = pr.x() + pr.width()  - sz.width()  - marginX;
    int y = pr.y() + marginY;
    t->move(x, y);
    t->show();
    if (durationMs > 0) t->timer_->start(durationMs);
}