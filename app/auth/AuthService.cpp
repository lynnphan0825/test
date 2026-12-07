#include "AuthService.h"

#include <QCryptographicHash>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>

#include "AppLogger.h"

namespace { constexpr const char* kName = "AuthService"; }

AuthService& AuthService::instance() {
    static AuthService s;
    return s;
}

QString AuthService::usersPath() const {
    return QCoreApplication::applicationDirPath() + "/users.json";
}

QString AuthService::hashPassword(const QString& password) const {
    const QByteArray bytes = QCryptographicHash::hash(
        password.toUtf8(), QCryptographicHash::Sha256);
    return QString::fromLatin1(bytes.toHex());
}

bool AuthService::loadUsers(const QString& path) {
    const QString p = path.isEmpty() ? usersPath() : path;
    QFile f(p);
    if (!f.open(QIODevice::ReadOnly)) {
        AppLogger::instance().warn(
            QString("[%1] users.json not found at %2").arg(kName, p));
        users_.clear();
        emit loginFailed(LoginResult::NoUsersFile, QString());
        return false;
    }

    QJsonParseError err;
    const auto doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError) {
        AppLogger::instance().warn(
            QString("[%1] users.json parse error: %2")
                .arg(kName, err.errorString()));
        users_.clear();
        return false;
    }

    const auto arr = doc.object().value("users").toArray();
    users_.clear();
    for (const auto& v : arr) {
        const auto obj = v.toObject();
        UserRecord u;
        u.username     = obj.value("username").toString();
        u.passwordHash = obj.value("password_hash").toString();
        const QString roleStr = obj.value("role").toString();
        u.role = (roleStr == "admin")
            ? SessionManager::Role::Admin
            : SessionManager::Role::Operator;
        u.displayName  = obj.value("displayName").toString(u.username);
        if (!u.username.isEmpty() && !u.passwordHash.isEmpty()) {
            users_.push_back(u);
        }
    }

    AppLogger::instance().info(
        QString("[%1] Loaded %2 users").arg(kName).arg(users_.size()));
    return !users_.isEmpty();
}

AuthService::LoginResult AuthService::login(const QString& username,
                                            const QString& password) {
    if (isLocked()) return LoginResult::Locked;
    if (username.isEmpty() || password.isEmpty())
        return LoginResult::EmptyInput;

    const auto it = std::find_if(users_.cbegin(), users_.cend(),
        [&](const UserRecord& u) { return u.username == username; });

    if (it == users_.cend()) {
        ++failedAttempts_;
        if (failedAttempts_ >= 5) {
            lockUntilMs_ = QDateTime::currentMSecsSinceEpoch() + 30000;
        }
        emit loginFailed(LoginResult::UnknownUser, username);
        return LoginResult::UnknownUser;
    }

    const QString hash = hashPassword(password);
    if (hash.compare(it->passwordHash, Qt::CaseInsensitive) != 0) {
        ++failedAttempts_;
        if (failedAttempts_ >= 5) {
            lockUntilMs_ = QDateTime::currentMSecsSinceEpoch() + 30000;
        }
        emit loginFailed(LoginResult::WrongPassword, username);
        return LoginResult::WrongPassword;
    }

    failedAttempts_ = 0;
    lockUntilMs_    = 0;
    SessionManager::instance().login(it->username, it->displayName, it->role);
    emit loginSucceeded(it->username, it->role);
    return LoginResult::Success;
}

bool AuthService::isLoggedIn() const {
    return SessionManager::instance().isLoggedIn();
}

void AuthService::logout() {
    SessionManager::instance().logout();
    emit loggedOut();
}

bool AuthService::isLocked() const {
    return lockUntilMs_ > 0
        && QDateTime::currentMSecsSinceEpoch() < lockUntilMs_;
}

int AuthService::remainingAttempts() const {
    return qMax(0, 5 - failedAttempts_);
}

int AuthService::lockSecondsRemaining() const {
    if (!isLocked()) return 0;
    const qint64 ms = lockUntilMs_ - QDateTime::currentMSecsSinceEpoch();
    return static_cast<int>((ms + 999) / 1000);
}
