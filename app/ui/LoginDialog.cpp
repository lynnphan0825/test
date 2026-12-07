#include "LoginDialog.h"

#include <QCheckBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QTimer>
#include <QVBoxLayout>

#include "AppLogger.h"
#include "widgets/Toast.h"
#include "AuthService.h"
#include "LanguageManager.h"
#include "SessionManager.h"

namespace { constexpr const char* kName = "LoginDialog"; }

LoginDialog::LoginDialog(QWidget* parent) : QDialog(parent) {
    setObjectName("loginDialog");
    setModal(true);
    setWindowTitle(tr("Login"));
    setFixedSize(420, 340);

    setupUi();
    retranslate();
    wireAuthSignals();
    loadRememberedUsername();

    clearError();
    setLockedState(0);
}

void LoginDialog::setupUi() {
    auto* root = new QVBoxLayout(this);
    root->setSpacing(12);
    root->setContentsMargins(32, 28, 32, 28);

    titleLabel_ = new QLabel(this);
    titleLabel_->setObjectName("loginTitle");
    titleLabel_->setAlignment(Qt::AlignCenter);
    QFont f = titleLabel_->font();
    f.setPointSize(f.pointSize() + 6);
    f.setBold(true);
    titleLabel_->setFont(f);
    root->addWidget(titleLabel_);

    root->addSpacing(8);

    auto* form = new QFormLayout();
    form->setSpacing(10);
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);

    usernameLabel_ = new QLabel(this);
    usernameEdit_  = new QLineEdit(this);
    usernameEdit_->setObjectName("loginUsername");
    usernameEdit_->setMinimumWidth(220);
    form->addRow(usernameLabel_, usernameEdit_);

    passwordLabel_ = new QLabel(this);
    passwordEdit_  = new QLineEdit(this);
    passwordEdit_->setObjectName("loginPassword");
    passwordEdit_->setEchoMode(QLineEdit::Password);
    passwordEdit_->setMinimumWidth(220);
    form->addRow(passwordLabel_, passwordEdit_);

    root->addLayout(form);

    rememberCheck_ = new QCheckBox(this);
    rememberCheck_->setObjectName("loginRemember");
    rememberCheck_->setChecked(true);
    root->addWidget(rememberCheck_);

    errorLabel_ = new QLabel(this);
    errorLabel_->setObjectName("loginError");
    errorLabel_->setStyleSheet("color: #f55; font-weight: bold;");
    errorLabel_->setWordWrap(true);
    errorLabel_->setVisible(false);
    root->addWidget(errorLabel_);

    lockLabel_ = new QLabel(this);
    lockLabel_->setObjectName("loginLock");
    lockLabel_->setStyleSheet("color: #fa3; font-weight: bold;");
    lockLabel_->setWordWrap(true);
    lockLabel_->setVisible(false);
    root->addWidget(lockLabel_);

    root->addStretch();

    auto* btnRow = new QHBoxLayout();
    btnRow->addStretch();
    loginButton_ = new QPushButton(this);
    loginButton_->setObjectName("loginButton");
    loginButton_->setDefault(true);
    loginButton_->setMinimumWidth(120);
    btnRow->addWidget(loginButton_);
    root->addLayout(btnRow);

    connect(loginButton_, &QPushButton::clicked,
            this, &LoginDialog::onLoginClicked);
    connect(passwordEdit_, &QLineEdit::returnPressed,
            this, &LoginDialog::onLoginClicked);
    connect(usernameEdit_, &QLineEdit::returnPressed,
            this, &LoginDialog::onLoginClicked);

    lockTimer_ = new QTimer(this);
    lockTimer_->setInterval(1000);
    connect(lockTimer_, &QTimer::timeout,
            this, &LoginDialog::onLockTick);
}

void LoginDialog::retranslate() {
    auto& lm = LanguageManager::instance();
    titleLabel_->setText(lm.text("authTitle"));
    usernameLabel_->setText(lm.text("authUsername"));
    passwordLabel_->setText(lm.text("authPassword"));
    rememberCheck_->setText(lm.text("authRemember"));
    loginButton_->setText(lm.text("authLogin"));
}

void LoginDialog::wireAuthSignals() {
    auto& auth = AuthService::instance();
    connect(&auth, &AuthService::loginSucceeded,
            this, &LoginDialog::onAuthLoginSucceeded);
    connect(&auth, &AuthService::loginFailed,
            this, &LoginDialog::onAuthLoginFailed);
}

void LoginDialog::loadRememberedUsername() {
    QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                       "Pegatron", "AoiSystem");
    const QString last = settings.value("auth/lastUser").toString();
    if (!last.isEmpty()) {
        usernameEdit_->setText(last);
        rememberCheck_->setChecked(true);
        passwordEdit_->setFocus();
    } else {
        usernameEdit_->setFocus();
    }
}

void LoginDialog::saveRememberedUsername(const QString& username) {
    QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                       "Pegatron", "AoiSystem");
    if (rememberCheck_->isChecked()) {
        settings.setValue("auth/lastUser", username);
    } else {
        settings.remove("auth/lastUser");
    }
}

void LoginDialog::onLoginClicked() {
    clearError();
    auto& auth = AuthService::instance();
    if (auth.isLocked()) {
        setLockedState(auth.lockSecondsRemaining());
        return;
    }
    const QString username = usernameEdit_->text().trimmed();
    const QString password = passwordEdit_->text();
    auth.login(username, password);
}

void LoginDialog::onAuthLoginSucceeded(const QString& username,
                                       SessionManager::Role role) {
    AppLogger::instance().info(
        QString("[%1] login ok: %2 role=%3")
            .arg(kName, username).arg(static_cast<int>(role)));
    saveRememberedUsername(username);
    const QString welcomeText = LanguageManager::instance().text("authWelcome").arg(username);
    Toast::showMessage(this, welcomeText, Toast::Severity::Success, 2500);
    accept();
}

void LoginDialog::onAuthLoginFailed(AuthService::LoginResult reason,
                                    const QString& username) {
    AppLogger::instance().warn(
        QString("[%1] login failed: reason=%2 user=%3")
            .arg(kName).arg(static_cast<int>(reason)).arg(username));
    passwordEdit_->clear();
    passwordEdit_->setFocus();
    const QString invalidText = LanguageManager::instance().text("authInvalid");
    errorLabel_->setText(invalidText);
    errorLabel_->setVisible(true);
    setLockedState(AuthService::instance().lockSecondsRemaining());
}

void LoginDialog::onLockTick() {
    const auto& auth = AuthService::instance();
    const int sec = auth.lockSecondsRemaining();
    if (sec <= 0) {
        lockTimer_->stop();
        setLockedState(0);
        return;
    }
    setLockedState(sec);
}

void LoginDialog::setError(const QString& key) {
    errorLabel_->setText(tr(key.toUtf8().constData()));
    errorLabel_->setVisible(true);
}

void LoginDialog::clearError() {
    errorLabel_->clear();
    errorLabel_->setVisible(false);
}

void LoginDialog::setLockedState(int secondsRemaining) {
    if (secondsRemaining > 0) {
        const bool wasLocked = lockLabel_->isVisible();
        const auto& lm3 = LanguageManager::instance();
        if (!wasLocked) {
            Toast::showMessage(this, lm3.text("authTooMany"),
                        Toast::Severity::Warning, 4000);
        }
        lockLabel_->setText(
            lm3.text("authLocked").arg(secondsRemaining));
        lockLabel_->setVisible(true);
        loginButton_->setEnabled(false);
        if (!lockTimer_->isActive()) lockTimer_->start();
    } else {
        lockLabel_->setVisible(false);
        lockTimer_->stop();
        loginButton_->setEnabled(true);
    }
}