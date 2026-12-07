#pragma once

#include <QFrame>

class LoginImagePanel : public QFrame {
    Q_OBJECT
public:
    explicit LoginImagePanel(QWidget* parent = nullptr);

    bool hasImage() const { return !bgPixmap_.isNull(); }

protected:
    void paintEvent(QPaintEvent* e) override;

private:
    QPixmap bgPixmap_;
};
