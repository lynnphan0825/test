#pragma once

#include <QObject>
#include <QString>

class SessionManager : public QObject {
    Q_OBJECT
public:
    enum class Role {
        None,
        Admin,
        Operator,
    };
    Q_ENUM(Role)

    static SessionManager& instance();

    void login(const QString& username,
               const QString& displayName,
               Role role);
    void logout();

    bool isLoggedIn() const { return role_ != Role::None; }
    bool isAdmin()    const { return role_ == Role::Admin; }
    bool isOperator() const { return role_ == Role::Operator; }

    QString username()    const { return username_; }
    QString displayName() const { return displayName_; }
    Role    role()        const { return role_; }

signals:
    void loggedIn(const QString& username, Role role);
    void loggedOut();

private:
    SessionManager() = default;

    QString  username_;
    QString  displayName_;
    Role     role_ = Role::None;
};
