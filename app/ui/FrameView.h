#pragma once

#include <QImage>
#include <QString>
#include <QWidget>

class FrameView final : public QWidget {
    Q_OBJECT

public:
    enum class State {
        NoSignal,
        NoImage,
        Image,
    };

    explicit FrameView(QWidget* parent = nullptr);

    void setImage(const QImage& image);
    void clearImage();
    void setState(State state);
    void setHint(const QString& text);
    void setErrorText(const QString& text);
    bool hasImage() const { return !image_.isNull(); }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QImage image_;
    State state_ = State::NoSignal;
    QString hint_;
    QString errorText_;
};
