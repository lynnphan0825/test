#pragma once

#include <QFrame>
#include <QLineEdit>

class QLabel;
class QPropertyAnimation;

class FloatingLabelLineEdit : public QFrame {
    Q_OBJECT
public:
    explicit FloatingLabelLineEdit(QWidget* parent = nullptr);

    QString text() const;
    void setText(const QString& text);
    void setPlaceholder(const QString& text);
    void setEchoMode(QLineEdit::EchoMode mode);

signals:
    void textChanged(const QString& text);
    void returnPressed();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private slots:
    void onTextChanged(const QString& text);

private:
    void updateLabelPosition(bool floating);

    QLineEdit*          edit_      = nullptr;
    QLabel*             label_     = nullptr;
    QPropertyAnimation*  labelAnim_ = nullptr;
    bool                floating_  = false;
};