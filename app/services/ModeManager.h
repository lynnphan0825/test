#pragma once

#include <QObject>

enum class AppMode { Dev, Prod };

class ModeManager : public QObject {
    Q_OBJECT

public:
    static ModeManager& instance();

    void setMode(AppMode mode);
    AppMode mode() const { return mode_; }
    bool isDev() const { return mode_ == AppMode::Dev; }
    bool isProd() const { return mode_ == AppMode::Prod; }

signals:
    void modeChanged(AppMode newMode);

private:
    ModeManager() = default;
    AppMode mode_ = AppMode::Dev;
};
