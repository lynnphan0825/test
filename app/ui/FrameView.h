#pragma once

#include <QColor>
#include <QImage>
#include <QRect>
#include <QString>
#include <QVector>
#include <QWidget>

class QPainter;

class FrameView final : public QWidget {
    Q_OBJECT

public:
    enum class State {
        NoSignal,
        NoImage,
        Image,
    };

    // A rectangle painted over the image, in image pixel coordinates. Overlays are
    // screen-only: they never touch the stored image.
    struct Overlay {
        QRect   rect;
        QString label;
        QColor  color;

        bool operator==(const Overlay& other) const {
            return rect == other.rect && label == other.label && color == other.color;
        }
    };

    explicit FrameView(QWidget* parent = nullptr);

    void setImage(const QImage& image);
    void clearImage();
    void setState(State state);
    void setHint(const QString& text);
    void setErrorText(const QString& text);
    void setOverlays(const QVector<Overlay>& overlays);
    void clearOverlays();
    bool hasImage() const { return !image_.isNull(); }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void paintOverlays(QPainter& painter, const QRect& target) const;

    QImage image_;
    QVector<Overlay> overlays_;
    State state_ = State::NoSignal;
    QString hint_;
    QString errorText_;
};
