#include "InspectionRunner.h"

#include <QRandomGenerator>
#include <QTimer>

#include "AppLogger.h"
#include "OeeCounter.h"

InspectionRunner& InspectionRunner::instance() {
    static InspectionRunner r;
    return r;
}

void InspectionRunner::setState(InspectionState s) {
    if (state_ == s) return;
    state_ = s;
    emit stateChanged(s);
}

void InspectionRunner::startInspection() {
    if (state_ == InspectionState::Capturing || state_ == InspectionState::Processing) return;

    AppLogger::instance().info(QStringLiteral("Inspection started"));
    setState(InspectionState::Capturing);

    QTimer::singleShot(400, this, [this]() {
        setState(InspectionState::Processing);

        QTimer::singleShot(400, this, [this]() {
            const bool ok = QRandomGenerator::global()->bounded(100) < 80;
            forceResult(ok);
        });
    });
}

void InspectionRunner::stopInspection() {
    setState(InspectionState::Idle);
    AppLogger::instance().info(QStringLiteral("Inspection stopped"));
}

void InspectionRunner::forceResult(bool ok) {
    auto& oee = OeeCounter::instance();
    if (ok) {
        oee.recordOk();
        AppLogger::instance().info(QStringLiteral("Result: PASS"));
        setState(InspectionState::Pass);
    } else {
        oee.recordNg();
        AppLogger::instance().warn(QStringLiteral("Result: FAIL"));
        setState(InspectionState::Fail);
    }

    QTimer::singleShot(1500, this, [this]() {
        if (state_ == InspectionState::Pass || state_ == InspectionState::Fail) {
            setState(InspectionState::Ready);
        }
    });
}
