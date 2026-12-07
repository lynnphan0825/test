#include "SessionManager.h"

SessionManager& SessionManager::instance() {
    static SessionManager s;
    return s;
}

void SessionManager::login(const QString& username,
                           const QString& displayName,
                           Role role) {
    username_    = username;
    displayName_ = displayName.isEmpty() ? username : displayName;
    role_        = role;
    emit loggedIn(username_, role_);
}

void SessionManager::logout() {
    username_.clear();
    displayName_.clear();
    role_ = Role::None;
    emit loggedOut();
}
