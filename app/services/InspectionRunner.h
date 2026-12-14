#pragma once

#include <QImage>
#include <QObject>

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

signals:
    void stateChanged(InspectionState s);
    void inspectionCompleted(InspectionResult result);

private:
    InspectionRunner() = default;
    void setState(InspectionState s);
    InspectionState state_ = InspectionState::Idle;
};
