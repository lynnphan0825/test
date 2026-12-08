#pragma once

#include <QDialog>

class QFrame;
class QLabel;
class QPushButton;
class QTimer;
class QWidget;
class QCheckBox;

class FloatingLabelLineEdit;

#include "AuthService.h"
#include "SessionManager.h"

class LoginDialog : public QDialog {
    Q_OBJECT
public:
    explicit LoginDialog(QWidget* parent = nullptr);

private slots:
    void onLoginClicked();
    void onLockTick();
    void onAuthLoginSucceeded(const QString& username,
                              SessionManager::Role role);
    void onAuthLoginFailed(AuthService::LoginResult reason,
                           const QString& username);

private:
    void setupUi();
    void retranslate();
    void wireAuthSignals();
    void loadRememberedUsername();
    void saveRememberedUsername(const QString& username);
    void setLockedState(int secondsRemaining);
    void clearError();
    void playAppearAnimation();

    QFrame*      imagePanel_      = nullptr;
    QPushButton* closeButton_     = nullptr;
    QLabel*      formTitle_       = nullptr;

    FloatingLabelLineEdit* usernameField_ = nullptr;
    FloatingLabelLineEdit* passwordField_ = nullptr;

    QCheckBox*    rememberCheck_  = nullptr;
    QLabel*       errorLabel_     = nullptr;
    QLabel*       lockLabel_      = nullptr;
    QPushButton*  loginButton_    = nullptr;

    QTimer*       lockTimer_      = nullptr;
};