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

void FrameView::setHint(const QString& text) {
    hint_ = text;
    update();
}

void FrameView::setErrorText(const QString& text) {
    errorText_ = text;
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
    } else {
        QFont big = painter.font();
        big.setPointSizeF(big.pointSizeF() * 1.4);
        big.setBold(true);
        painter.setFont(big);
        painter.setPen(QColor(140, 140, 150));
        const QString text = (state_ == State::NoImage) ? QStringLiteral("no image")
                                                          : QStringLiteral("no signal");
        painter.drawText(rect(), Qt::AlignCenter, text);

        if (!errorText_.isEmpty()) {
            QFont small = painter.font();
            small.setBold(false);
            small.setPointSizeF(big.pointSizeF() * 0.7);
            painter.setFont(small);
            painter.setPen(QColor(220, 130, 130));
            QRect errRect = rect();
            errRect.setHeight(rect().height() / 5);
            errRect.moveTop(rect().height() / 2 + big.pointSizeF() * 1.4);
            errRect.adjust(20, 0, -20, 0);
            painter.drawText(errRect, Qt::AlignCenter | Qt::TextWordWrap, errorText_);
        }
    }

    if (!hint_.isEmpty()) {
        QFont f = painter.font();
        f.setPointSizeF(f.pointSizeF() * 1.4);
        f.setBold(true);
        painter.setFont(f);
        painter.setPen(QColor(220, 220, 230, 220));
        QRect hintRect = rect();
        hintRect.setHeight(rect().height() / 3);
        hintRect.moveTop((rect().height() - hintRect.height()) / 2);
        painter.drawText(hintRect, Qt::AlignCenter, hint_);
    }
}
