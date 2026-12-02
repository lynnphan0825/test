#pragma once

#include <QObject>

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

    void startInspection();
    void stopInspection();
    void forceResult(bool ok);
    InspectionState state() const { return state_; }

signals:
    void stateChanged(InspectionState s);

private:
    InspectionRunner() = default;
    void setState(InspectionState s);
    InspectionState state_ = InspectionState::Idle;
};
