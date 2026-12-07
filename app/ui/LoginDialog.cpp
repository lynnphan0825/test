#include "LoginDialog.h"

#include <QCheckBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QPropertyAnimation>
#include <QSettings>
#include <QTimer>
#include <QVBoxLayout>

#include "AppLogger.h"
#include "AuthService.h"
#include "LanguageManager.h"
#include "LoginImagePanel.h"
#include "SessionManager.h"
#include "widgets/Toast.h"

namespace { constexpr const char* kName = "LoginDialog"; }

LoginDialog::LoginDialog(QWidget* parent) : QDialog(parent) {
    setObjectName("loginDialog");
    setModal(true);
    setWindowTitle(tr("Login"));
    resize(1050, 700);
    setFixedSize(1050, 700);

    setupUi();
    retranslate();
    wireAuthSignals();
    loadRememberedUsername();

    clearError();
    setLockedState(0);
    playAppearAnimation();
}

void LoginDialog::setupUi() {
    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    imagePanel_ = new LoginImagePanel(this);
    imagePanel_->setObjectName("loginImagePanel");
    root->addWidget(imagePanel_, 2);

    auto* formContainer = new QWidget(this);
    formContainer->setObjectName("loginFormContainer");
    formContainer->setFixedWidth(350);
    formContainer->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);

    auto* formRoot = new QVBoxLayout(formContainer);
    formRoot->setContentsMargins(32, 36, 32, 36);
    formRoot->setSpacing(8);

    formTitle_ = new QLabel(formContainer);
    formTitle_->setObjectName("formTitle");
    QFont ft = formTitle_->font();
    ft.setPointSize(ft.pointSize() + 6);
    ft.setBold(true);
    formTitle_->setFont(ft);
    formRoot->addWidget(formTitle_);

    formRoot->addSpacing(20);

    usernameLabel_ = new QLabel(formContainer);
    formRoot->addWidget(usernameLabel_);

    usernameEdit_ = new QLineEdit(formContainer);
    usernameEdit_->setObjectName("loginUsername");
    usernameEdit_->setMinimumHeight(32);
    formRoot->addWidget(usernameEdit_);

    formRoot->addSpacing(10);

    passwordLabel_ = new QLabel(formContainer);
    formRoot->addWidget(passwordLabel_);

    passwordEdit_ = new QLineEdit(formContainer);
    passwordEdit_->setObjectName("loginPassword");
    passwordEdit_->setEchoMode(QLineEdit::Password);
    passwordEdit_->setMinimumHeight(32);
    formRoot->addWidget(passwordEdit_);

    formRoot->addSpacing(6);

    rememberCheck_ = new QCheckBox(formContainer);
    rememberCheck_->setObjectName("loginRemember");
    rememberCheck_->setChecked(true);
    formRoot->addWidget(rememberCheck_);

    formRoot->addSpacing(8);

    errorLabel_ = new QLabel(formContainer);
    errorLabel_->setObjectName("loginError");
    errorLabel_->setStyleSheet("color: #f55; font-weight: bold;");
    errorLabel_->setWordWrap(true);
    errorLabel_->setVisible(false);
    formRoot->addWidget(errorLabel_);

    lockLabel_ = new QLabel(formContainer);
    lockLabel_->setObjectName("loginLock");
    lockLabel_->setStyleSheet("color: #fa3; font-weight: bold;");
    lockLabel_->setWordWrap(true);
    lockLabel_->setVisible(false);
    formRoot->addWidget(lockLabel_);

    formRoot->addStretch();

    loginButton_ = new QPushButton(formContainer);
    loginButton_->setObjectName("loginButton");
    loginButton_->setDefault(true);
    loginButton_->setMinimumHeight(40);
    formRoot->addWidget(loginButton_);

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

    root->addWidget(formContainer, 1);
}

void LoginDialog::retranslate() {
    auto& lm = LanguageManager::instance();
    formTitle_->setText(lm.text("authTitle"));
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
    Q_UNUSED(role);
    AppLogger::instance().info(
        QString("[%1] login ok: %2").arg(kName, username));
    saveRememberedUsername(username);
    Toast::showMessage(this, LanguageManager::instance().text("authWelcome").arg(username),
                       Toast::Severity::Success, 2500);
    accept();
}

void LoginDialog::onAuthLoginFailed(AuthService::LoginResult reason,
                                    const QString& username) {
    Q_UNUSED(reason); Q_UNUSED(username);
    AppLogger::instance().warn(QString("[%1] login failed").arg(kName));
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
        const auto& lm = LanguageManager::instance();
        lockLabel_->setText(lm.text("authLocked").arg(secondsRemaining));
        lockLabel_->setVisible(true);
        loginButton_->setEnabled(false);
        if (!lockTimer_->isActive()) lockTimer_->start();
    } else {
        lockLabel_->setVisible(false);
        lockTimer_->stop();
        loginButton_->setEnabled(true);
    }
}

void LoginDialog::playAppearAnimation() {
    setWindowOpacity(0.0);

    QRect endGeo = geometry();
    QRect startGeo(endGeo.x() + endGeo.width()  * 3 / 100,
                   endGeo.y() + endGeo.height() * 3 / 100,
                   endGeo.width()  * 94 / 100,
                   endGeo.height() * 94 / 100);
    setGeometry(startGeo);

    auto* opacityAnim = new QPropertyAnimation(this, "windowOpacity");
    opacityAnim->setDuration(350);
    opacityAnim->setStartValue(0.0);
    opacityAnim->setEndValue(1.0);
    opacityAnim->setEasingCurve(QEasingCurve::OutCubic);

    auto* geoAnim = new QPropertyAnimation(this, "geometry");
    geoAnim->setDuration(350);
    geoAnim->setStartValue(startGeo);
    geoAnim->setEndValue(endGeo);
    geoAnim->setEasingCurve(QEasingCurve::OutCubic);

    opacityAnim->start(QAbstractAnimation::DeleteWhenStopped);
    geoAnim->start(QAbstractAnimation::DeleteWhenStopped);
}