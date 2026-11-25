#pragma once

#include <QFrame>
#include <QLabel>

class SettingsPage : public QFrame {
    Q_OBJECT

public:
    explicit SettingsPage(QWidget* parent = nullptr);

    void retranslate();

private:
    QLabel* languageNote_ = nullptr;
    QLabel* notImplemented_ = nullptr;
};
