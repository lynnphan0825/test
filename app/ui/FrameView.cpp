#include "FrameView.h"

#include <QPainter>
#include <QPaintEvent>

FrameView::FrameView(QWidget* parent) : QWidget(parent) {
    setMinimumSize(640, 480);
    setAutoFillBackground(false);
}

void FrameView::setImage(const QImage& image) {
    image_ = image;
    update();
}

void FrameView::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.fillRect(rect(), QColor(24, 24, 28));

    if (image_.isNull()) {
        painter.setPen(QColor(120, 120, 128));
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("no signal"));
        return;
    }

    const QSize scaled = image_.size().scaled(size(), Qt::KeepAspectRatio);
    QRect target(QPoint(0, 0), scaled);
    target.moveCenter(rect().center());

    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.drawImage(target, image_);
}
