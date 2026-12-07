#pragma once

#include <QObject>
#include <QString>
#include <QVector>
#include "SessionManager.h"

struct UserRecord {
    QString username;
    QString passwordHash;   // SHA-256 lowercase hex
    SessionManager::Role role = SessionManager::Role::None;
    QString displayName;
};

class AuthService : public QObject {
    Q_OBJECT
public:
    enum class LoginResult {
        Success,
        UnknownUser,
        WrongPassword,
        EmptyInput,
        Locked,
        NoUsersFile,
    };
    Q_ENUM(LoginResult)

    static AuthService& instance();

    bool loadUsers(const QString& path = QString());

    LoginResult login(const QString& username, const QString& password);
    bool        isLoggedIn() const;
    void        logout();

    bool isLocked() const;
    int  failedAttempts() const { return failedAttempts_; }
    int  remainingAttempts() const;
    int  lockSecondsRemaining() const;

    const QVector<UserRecord>& users() const { return users_; }

    QString hashPassword(const QString& password) const;
    QString usersPath() const;

signals:
    void loginSucceeded(const QString& username, SessionManager::Role role);
    void loginFailed(LoginResult reason, const QString& username);
    void loggedOut();

private:
    AuthService() = default;

    QVector<UserRecord> users_;

    int     failedAttempts_ = 0;
    qint64  lockUntilMs_    = 0;
};
