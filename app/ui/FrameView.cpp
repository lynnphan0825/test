#include "FrameView.h"

#include <QPainter>
#include <QPaintEvent>

FrameView::FrameView(QWidget* parent) : QWidget(parent) {
    setMinimumSize(640, 480);
    setAutoFillBackground(false);
}

void FrameView::setImage(const QImage& image) {
    image_ = image;
    state_ = image.isNull() ? state_ : State::Image;
    update();
}

void FrameView::clearImage() {
    image_ = {};
    update();
}

void FrameView::setState(State state) {
    state_ = state;
    if (state != State::Image) {
        image_ = {};
    }
    update();
}

void FrameView::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.fillRect(rect(), QColor(24, 24, 28));

    if (state_ == State::Image && !image_.isNull()) {
        const QSize scaled = image_.size().scaled(size(), Qt::KeepAspectRatio);
        QRect target(QPoint(0, 0), scaled);
        target.moveCenter(rect().center());

        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter.drawImage(target, image_);
        return;
    }

    painter.setPen(QColor(120, 120, 128));
    const QString text = (state_ == State::NoImage) ? QStringLiteral("no image")
                                                     : QStringLiteral("no signal");
    painter.drawText(rect(), Qt::AlignCenter, text);
}
