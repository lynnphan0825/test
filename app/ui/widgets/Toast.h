#pragma once

#include <QFrame>

class QLabel;
class QTimer;

class Toast : public QFrame {
    Q_OBJECT
public:
    enum class Severity { Info, Success, Warning, Error };

    explicit Toast(QWidget* parent = nullptr);

    static void showMessage(QWidget* host,
                     const QString& text,
                     Severity severity = Severity::Info,
                     int durationMs = 3000);

    void setText(const QString& text);
    void setSeverity(Severity severity);

protected:
    void showEvent(QShowEvent* e) override;
    void hideEvent(QHideEvent* e) override;

private:
    QLabel* label_ = nullptr;
    QTimer* timer_ = nullptr;
    Severity severity_ = Severity::Info;
};