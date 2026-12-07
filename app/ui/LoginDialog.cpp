#include "LoginDialog.h"

#include <QCheckBox>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScreen>
#include <QSettings>
#include <QTimer>
#include <QVBoxLayout>

#include "AppLogger.h"
#include "AuthService.h"
#include "FloatingLabelLineEdit.h"
#include "LanguageManager.h"
#include "LoginImagePanel.h"
#include "SessionManager.h"
#include "widgets/Toast.h"

namespace { constexpr const char* kName = "LoginDialog"; }

class TitleBar : public QFrame {
public:
    explicit TitleBar(QWidget* parent = nullptr) : QFrame(parent) {
        setObjectName("loginTitleBar");
        setFixedHeight(36);

        auto* layout = new QHBoxLayout(this);
        layout->setContentsMargins(16, 0, 4, 0);
        layout->setSpacing(0);

        appTitleLabel_ = new QLabel(this);
        appTitleLabel_->setObjectName("appTitleLabel");
        layout->addWidget(appTitleLabel_);

        layout->addStretch();

        closeButton_ = new QPushButton(this);
        closeButton_->setObjectName("loginCloseButton");
        closeButton_->setText(QString(QChar(0x00D7)));
        closeButton_->setFixedSize(36, 36);
        closeButton_->setCursor(Qt::PointingHandCursor);
        closeButton_->setToolTip(tr("Close"));
        layout->addWidget(closeButton_);
    }

    void setAppTitle(const QString& title) {
        appTitleLabel_->setText(title);
    }

    QPushButton* closeButton() const { return closeButton_; }

protected:
    void mousePressEvent(QMouseEvent* e) override {
        if (e->button() == Qt::LeftButton) {
            dragPos_ = e->globalPosition().toPoint() -
                        window()->frameGeometry().topLeft();
            e->accept();
        }
    }
    void mouseMoveEvent(QMouseEvent* e) override {
        if (e->buttons() & Qt::LeftButton && !dragPos_.isNull()) {
            window()->move(e->globalPosition().toPoint() - dragPos_);
            e->accept();
        }
    }
    void mouseReleaseEvent(QMouseEvent* e) override {
        dragPos_ = QPoint();
        QFrame::mouseReleaseEvent(e);
    }
    void mouseDoubleClickEvent(QMouseEvent* e) override {
        QFrame::mouseDoubleClickEvent(e);
    }

private:
    QLabel*     appTitleLabel_ = nullptr;
    QPushButton* closeButton_   = nullptr;
    QPoint      dragPos_;
};

LoginDialog::LoginDialog(QWidget* parent) : QDialog(parent) {
    setObjectName("loginDialog");
    setModal(true);
    setWindowFlags(Qt::FramelessWindowHint | Qt::Dialog);
    setAttribute(Qt::WA_TranslucentBackground, false);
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

    auto* formLayout = new QVBoxLayout(formContainer);
    formLayout->setContentsMargins(0, 0, 0, 0);
    formLayout->setSpacing(0);

    auto* titleBar = new TitleBar(formContainer);
    titleBar->setAppTitle("AoiSystem");
    connect(titleBar->closeButton(), &QPushButton::clicked,
            this, &LoginDialog::reject);
    formLayout->addWidget(titleBar);

    auto* formInner = new QWidget(formContainer);
    formInner->setObjectName("formInner");
    auto* formInnerLayout = new QVBoxLayout(formInner);
    formInnerLayout->setContentsMargins(36, 24, 36, 28);
    formInnerLayout->setSpacing(8);
    formLayout->addWidget(formInner, 1);

    formTitle_ = new QLabel(formInner);
    formTitle_->setObjectName("formTitle");
    QFont ft = formTitle_->font();
    ft.setPointSize(ft.pointSize() + 10);
    ft.setBold(true);
    formTitle_->setFont(ft);
    formInnerLayout->addWidget(formTitle_);

    formSubtitle_ = new QLabel(formInner);
    formSubtitle_->setObjectName("formSubtitle");
    formInnerLayout->addWidget(formSubtitle_);

    formInnerLayout->addSpacing(18);

    usernameField_ = new FloatingLabelLineEdit(formInner);
    usernameField_->setObjectName("loginUsernameField");
    formInnerLayout->addWidget(usernameField_);

    formInnerLayout->addSpacing(4);

    passwordField_ = new FloatingLabelLineEdit(formInner);
    passwordField_->setObjectName("loginPasswordField");
    passwordField_->setEchoMode(QLineEdit::Password);
    formInnerLayout->addWidget(passwordField_);

    formInnerLayout->addSpacing(8);

    rememberCheck_ = new QPushButton(formInner);
    rememberCheck_->setObjectName("loginRemember");
    rememberCheck_->setCheckable(true);
    rememberCheck_->setChecked(true);
    rememberCheck_->setCursor(Qt::PointingHandCursor);
    formInnerLayout->addWidget(rememberCheck_);

    formInnerLayout->addSpacing(6);

    errorLabel_ = new QLabel(formInner);
    errorLabel_->setObjectName("loginError");
    errorLabel_->setWordWrap(true);
    errorLabel_->setVisible(false);
    formInnerLayout->addWidget(errorLabel_);

    lockLabel_ = new QLabel(formInner);
    lockLabel_->setObjectName("loginLock");
    lockLabel_->setWordWrap(true);
    lockLabel_->setVisible(false);
    formInnerLayout->addWidget(lockLabel_);

    formInnerLayout->addStretch();

    loginButton_ = new QPushButton(formInner);
    loginButton_->setObjectName("loginButton");
    loginButton_->setDefault(true);
    loginButton_->setMinimumHeight(44);
    loginButton_->setCursor(Qt::PointingHandCursor);
    formInnerLayout->addWidget(loginButton_);

    root->addWidget(formContainer, 1);

    connect(loginButton_, &QPushButton::clicked,
            this, &LoginDialog::onLoginClicked);
    connect(passwordField_, &FloatingLabelLineEdit::returnPressed,
            this, &LoginDialog::onLoginClicked);
    connect(usernameField_, &FloatingLabelLineEdit::returnPressed,
            this, &LoginDialog::onLoginClicked);

    lockTimer_ = new QTimer(this);
    lockTimer_->setInterval(1000);
    connect(lockTimer_, &QTimer::timeout,
            this, &LoginDialog::onLockTick);
}

void LoginDialog::retranslate() {
    auto& lm = LanguageManager::instance();
    formTitle_->setText(lm.text("authTitle"));
    formSubtitle_->setText(tr("Sign in to continue"));
    usernameField_->setPlaceholder(lm.text("authUsername"));
    passwordField_->setPlaceholder(lm.text("authPassword"));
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
        usernameField_->setText(last);
        rememberCheck_->setChecked(true);
        passwordField_->setFocus();
    } else {
        usernameField_->setFocus();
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
    auth.login(usernameField_->text().trimmed(),
               passwordField_->text());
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
    passwordField_->setText("");
    passwordField_->setFocus();
    errorLabel_->setText(LanguageManager::instance().text("authInvalid"));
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

void LoginDialog::clearError() {
    errorLabel_->clear();
    errorLabel_->setVisible(false);
}

void LoginDialog::playAppearAnimation() {
    QScreen* screen = QGuiApplication::primaryScreen();
    const QRect avail = screen->availableGeometry();

    const int finalW = 1050;
    const int finalH = 700;

    const QRect endGeo(
        avail.x() + (avail.width()  - finalW) / 2,
        avail.y() + (avail.height() - finalH) / 2,
        finalW, finalH
    );

    const int startW = finalW / 2;
    const int startH = finalH / 2;
    const QRect startGeo(
        avail.x() + (avail.width()  - startW) / 2,
        avail.y() + (avail.height() - startH) / 2,
        startW, startH
    );

    setGeometry(startGeo);
    setWindowOpacity(0.0);

    auto* opacityAnim = new QPropertyAnimation(this, "windowOpacity");
    opacityAnim->setDuration(450);
    opacityAnim->setStartValue(0.0);
    opacityAnim->setEndValue(1.0);
    opacityAnim->setEasingCurve(QEasingCurve::OutCubic);

    auto* geoAnim = new QPropertyAnimation(this, "geometry");
    geoAnim->setDuration(450);
    geoAnim->setStartValue(startGeo);
    geoAnim->setEndValue(endGeo);
    geoAnim->setEasingCurve(QEasingCurve::OutBack);

    opacityAnim->start(QAbstractAnimation::DeleteWhenStopped);
    geoAnim->start(QAbstractAnimation::DeleteWhenStopped);
}
