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
    connect(timer_, &QTimer::timeout, this, [this] {
        // Expired for good: hide so the host repaints at once, then drop the
        // widget. hide() alone never deletes it (WA_DeleteOnClose needs close()),
        // which used to leave every toast alive as an invisible child.
        remainingMs_ = 0;
        hide();
        deleteLater();
    });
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
    // Resume a countdown that was paused by hideEvent (parent page switched away
    // and back). Without this the timer stayed stopped and the toast never left.
    if (remainingMs_ > 0 && !timer_->isActive()) {
        timer_->start(remainingMs_);
    }
}

void Toast::hideEvent(QHideEvent* e) {
    if (timer_->isActive()) {
        remainingMs_ = timer_->remainingTime();
        timer_->stop();
    }
    QFrame::hideEvent(e);
}

void Toast::showMessage(QWidget* host,
                 const QString& text,
                 Severity severity,
                 int durationMs) {
    if (!host) return;

    // Only one toast per host: an older one would sit at the same position and
    // look like a stuck message.
    const auto stale = host->findChildren<Toast*>(QString(), Qt::FindDirectChildrenOnly);
    for (Toast* old : stale) {
        old->hide();
        old->deleteLater();
    }

    auto* t = new Toast(host);
    t->durationMs_ = durationMs > 0 ? durationMs : 0;
    t->remainingMs_ = t->durationMs_;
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
    t->show();   // showEvent starts the countdown from remainingMs_
}
