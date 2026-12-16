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

    // Lifetime handling. A toast can be hidden before it expires - most often
    // because its parent page is switched away in the QStackedWidget. The
    // countdown is paused on hide and resumed on the next show with whatever
    // time was left, so a toast can never come back and stay forever.
    int durationMs_ = 0;    // requested lifetime; <= 0 means "until hidden explicitly"
    int remainingMs_ = 0;   // lifetime left when the countdown was paused
};
