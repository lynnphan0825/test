#include "FrameView.h"

#include <QFontDatabase>
#include <QFontMetrics>
#include <QPainter>
#include <QPaintEvent>

namespace {

// QFont::pointSizeF() returns -1 when the font has no point size set
// (only a family, common for the default app font). Multiplying by 1.4
// then yields -1.4 and triggers QFont::setPointSizeF(): "point size <= 0".
qreal safePointSize(const QFont& f) {
    const qreal ps = f.pointSizeF();
    if (ps > 0.0) return ps;
    if (f.pixelSize() > 0) {
        return f.pixelSize() * 72.0 / 96.0;
    }
    return 10.0;
}

}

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

void FrameView::setOverlays(const QVector<Overlay>& overlays) {
    // Frames arrive continuously; skip the repaint when nothing changed.
    if (overlays_ == overlays) return;
    overlays_ = overlays;
    update();
}

void FrameView::clearOverlays() {
    if (overlays_.isEmpty()) return;
    overlays_.clear();
    update();
}

void FrameView::paintOverlays(QPainter& painter, const QRect& target) const {
    if (overlays_.isEmpty() || image_.isNull()) return;
    if (image_.width() <= 0 || image_.height() <= 0) return;

    const QRect imageRect(QPoint(0, 0), image_.size());
    const qreal sx = static_cast<qreal>(target.width()) / image_.width();
    const qreal sy = static_cast<qreal>(target.height()) / image_.height();

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, false);

    for (const Overlay& overlay : overlays_) {
        const QRect clipped = overlay.rect.intersected(imageRect);
        if (clipped.isEmpty()) continue;

        QRect box(qRound(clipped.x() * sx), qRound(clipped.y() * sy),
                  qRound(clipped.width() * sx), qRound(clipped.height() * sy));
        box.moveTo(target.x() + box.x(), target.y() + box.y());
        if (box.width() < 1 || box.height() < 1) continue;

        // 1 px black outer rect for contrast on any background, 2 px coloured inner.
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor(0, 0, 0), 1));
        painter.drawRect(box.adjusted(0, 0, -1, -1));
        painter.setPen(QPen(overlay.color, 2));
        painter.drawRect(box.adjusted(1, 1, -2, -2));

        if (box.width() < 40 || box.height() < 18) continue;
        if (overlay.label.isEmpty()) continue;

        QFont labelFont = painter.font();
        labelFont.setBold(false);
        labelFont.setPointSizeF(safePointSize(labelFont) * 0.8);
        painter.setFont(labelFont);

        const QFontMetrics metrics(labelFont);
        const int pad = 3;
        const int chipWidth = qMin(metrics.horizontalAdvance(overlay.label) + pad * 2, box.width());
        QRect chip(box.x(), box.y(), chipWidth, metrics.height() + pad * 2);
        painter.fillRect(chip, QColor(0, 0, 0, 160));
        painter.setPen(QColor(255, 255, 255));
        painter.drawText(chip.adjusted(pad, 0, -pad, 0), Qt::AlignLeft | Qt::AlignVCenter,
                         overlay.label);
    }

    painter.restore();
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

        // Rectangles are painted on screen only - image_ is never modified, so a
        // saved or inspected frame never carries them.
        paintOverlays(painter, target);
    } else {
        QFont big = painter.font();
        big.setPointSizeF(safePointSize(big) * 1.4);
        big.setBold(true);
        painter.setFont(big);
        painter.setPen(QColor(140, 140, 150));
        const QString text = (state_ == State::NoImage) ? QStringLiteral("no image")
                                                          : QStringLiteral("no signal");
        painter.drawText(rect(), Qt::AlignCenter, text);

        if (!errorText_.isEmpty()) {
            QFont small = painter.font();
            small.setBold(false);
            small.setPointSizeF(safePointSize(big) * 0.7);
            painter.setFont(small);
            painter.setPen(QColor(220, 130, 130));
            QRect errRect = rect();
            errRect.setHeight(rect().height() / 5);
            errRect.moveTop(rect().height() / 2 + safePointSize(big) * 1.4);
            errRect.adjust(20, 0, -20, 0);
            painter.drawText(errRect, Qt::AlignCenter | Qt::TextWordWrap, errorText_);
        }
    }

    if (!hint_.isEmpty()) {
        QFont f = painter.font();
        f.setPointSizeF(safePointSize(f) * 1.4);
        f.setBold(true);
        painter.setFont(f);
        painter.setPen(QColor(220, 220, 230, 220));
        QRect hintRect = rect();
        hintRect.setHeight(rect().height() / 3);
        hintRect.moveTop((rect().height() - hintRect.height()) / 2);
        painter.drawText(hintRect, Qt::AlignCenter, hint_);
    }
}
