#pragma once

#include <QElapsedTimer>
#include <QImage>
#include <QObject>

#include "CycleStats.h"
#include "InspectionTypes.h"

enum class InspectionState {
    Idle,
    Ready,
    Capturing,
    Processing,
    Pass,
    Fail,
};

class InspectionRunner : public QObject {
    Q_OBJECT

public:
    static InspectionRunner& instance();

    void startInspection(const QImage& frame, const QString& productName = QString());
    void stopInspection();
    void forceResult(bool ok);
    InspectionState state() const { return state_; }

    // Wait between Trigger and frame capture. Default 400 ms (safe); loaded from
    // app_settings.json (capturingDelayMs) at startup.
    void setCapturingDelayMs(int ms) { capturingDelayMs_ = qMax(0, ms); }
    int capturingDelayMs() const { return capturingDelayMs_; }

    // Cycle time = trigger -> verdict, i.e. what the operator waits for. The
    // 1.5 s Pass/Fail dwell after the verdict is deliberately excluded.
    int lastCycleMs() const { return cycle_.last(); }
    double averageCycleMs() const { return cycle_.average(); }
    int cycleSamples() const { return cycle_.count(); }

signals:
    void stateChanged(InspectionState s);
    void inspectionCompleted(InspectionResult result);
    void cycleTimeChanged(int lastMs, double averageMs, int samples);

private:
    InspectionRunner() = default;
    void setState(InspectionState s);
    InspectionState state_ = InspectionState::Idle;
    int capturingDelayMs_ = 400;
    CycleStats cycle_;
    QElapsedTimer cycleTimer_;
};
