#pragma once

#include <QDialog>

class QFrame;
class QLabel;
class QLineEdit;
class QCheckBox;
class QPushButton;
class QTimer;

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
    void setError(const QString& key);
    void setLockedState(int secondsRemaining);
    void clearError();
    void playAppearAnimation();

    QFrame*      imagePanel_     = nullptr;
    QLineEdit*   usernameEdit_   = nullptr;
    QLineEdit*   passwordEdit_   = nullptr;
    QCheckBox*   rememberCheck_  = nullptr;
    QPushButton* loginButton_    = nullptr;
    QLabel*      formTitle_      = nullptr;
    QLabel*      usernameLabel_  = nullptr;
    QLabel*      passwordLabel_  = nullptr;
    QLabel*      errorLabel_     = nullptr;
    QLabel*      lockLabel_      = nullptr;
    QTimer*      lockTimer_      = nullptr;
};