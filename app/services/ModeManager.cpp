#include "ModeManager.h"

ModeManager& ModeManager::instance() {
    static ModeManager m;
    return m;
}

void ModeManager::setMode(AppMode mode) {
    if (mode == mode_) return;
    mode_ = mode;
    emit modeChanged(mode_);
}
