#pragma once

#include <QObject>
#include <QString>
#include <QVector>
#include <memory>

class MotionService : public QObject {
    Q_OBJECT

public:
    enum class State {
        Disconnected,
        Idle,
        Moving,
        Error,
    };
    Q_ENUM(State)

    struct AxisState {
        int     id           = -1;
        bool    servoOn      = false;
        bool    moving       = false;
        double  position     = 0.0;
        double  targetPos    = 0.0;
        QString name;
    };

    static MotionService& instance();

    bool initialize();
    void shutdown();

    State state() const { return state_; }
    const QVector<AxisState>& axes() const { return axes_; }
    int axisCount() const { return axes_.size(); }
    QString lastError() const { return lastError_; }

    bool setServoOn(int axis, bool on);
    bool moveAbsolute(int axis, double position, double maxSpeedPps);
    bool moveRelative(int axis, double distance, double maxSpeedPps);
    bool home(int axis);
    bool stopMove(int axis);
    bool emergencyStop(int axis);
    bool refreshPosition(int axis);

signals:
    void stateChanged(State s);
    void axesChanged();
    void positionChanged(int axis, double position);
    void motionComplete(int axis, bool success);
    void errorOccurred(const QString& message);

private:
    explicit MotionService(QObject* parent = nullptr);
    ~MotionService() override;

    MotionService(const MotionService&) = delete;
    MotionService& operator=(const MotionService&) = delete;

    void setState(State s);
    void pollPositions();
    void logErr(const char* what, int code);

    State state_ = State::Disconnected;
    QVector<AxisState> axes_;
    QString lastError_;
};
