#include "MotionService.h"

#include <QTimer>
#include <cstdio>
#include <QtGlobal>

#include "AppLogger.h"

#ifdef AOI_WITH_ADLINK
#ifdef _WIN32
#include <windows.h>
#endif
#include "APS168.h"
#endif

namespace {
constexpr const char* kName = "MotionService";
}

MotionService::MotionService(QObject* parent) : QObject(parent) {}

MotionService::~MotionService() {
    shutdown();
}

MotionService& MotionService::instance() {
    static MotionService s;
    return s;
}

void MotionService::setState(State s) {
    if (state_ == s) return;
    state_ = s;
    emit stateChanged(s);
}

void MotionService::logErr(const char* what, int code) {
    std::fprintf(stderr, "[%s] %s failed: 0x%x\n", kName, what, code);
    AppLogger::instance().error(QString("[%1] %2 failed: 0x%3")
        .arg(kName).arg(what).arg(code, 8, 16, QLatin1Char('0')));
    setState(State::Error);
    emit errorOccurred(QString("%1 failed: 0x%2").arg(what).arg(code, 8, 16, QLatin1Char('0')));
}

bool MotionService::initialize() {
#ifdef AOI_MOCK_MODE
    std::fprintf(stderr, "[%s] MOCK MODE - simulating 3 axes\n", kName);

    axes_.clear();
    const char* names[3] = {"X", "Y", "Z"};
    for (int i = 0; i < 3; ++i) {
        AxisState s;
        s.id = i;
        s.name = QString("Mock Axis %1 (%2)").arg(i).arg(names[i]);
        axes_.push_back(s);
    }
    lastError_.clear();
    setState(State::Idle);
    emit axesChanged();

    auto* pollTimer = new QTimer(this);
    connect(pollTimer, &QTimer::timeout, this, &MotionService::pollPositions);
    pollTimer->start(100);
    return true;
#elif defined(AOI_WITH_ADLINK)
    std::fprintf(stderr, "[%s] init start\n", kName);
    AppLogger::instance().info(QString("[%1] MotionService.initialize() starting").arg(kName));

    int boardId[8] = {0};
    const int rc = APS_initial(boardId, 0);
    std::fprintf(stderr, "[%s] APS_initial rc=%d boardIds=[%d,%d,%d,%d,%d,%d,%d,%d]\n",
                 kName, rc,
                 boardId[0], boardId[1], boardId[2], boardId[3],
                 boardId[4], boardId[5], boardId[6], boardId[7]);
    AppLogger::instance().info(QString("[%1] APS_initial rc=%1").arg(kName).arg(rc));

    if (rc < 0) {
        lastError_ = QString("APS_initial failed: 0x%1")
            .arg(static_cast<unsigned>(rc), 8, 16, QLatin1Char('0'));
        logErr("APS_initial", rc);
        return false;
    }

    axes_.clear();
    const int maxAxes = 8;
    for (int i = 0; i < maxAxes; ++i) {
        int boardIdOut = -1, axisNo = -1, portId = -1, moduleId = -1;
        const int infoRc = APS_get_axis_info(i, &boardIdOut, &axisNo, &portId, &moduleId);
        std::fprintf(stderr, "[%s] APS_get_axis_info(%d) rc=%d board=%d axis=%d port=%d module=%d\n",
                     kName, i, infoRc, boardIdOut, axisNo, portId, moduleId);
        if (infoRc == 0 && boardIdOut >= 0) {
            AxisState s;
            s.id = i;
            s.name = QString("Axis %1 (board=%2 axis=%3 port=%4)")
                .arg(i).arg(boardIdOut).arg(axisNo).arg(portId);
            axes_.push_back(s);
        }
    }
    lastError_.clear();
    std::fprintf(stderr, "[%s] APS_initial ok, %d axes detected\n", kName, axes_.size());
    AppLogger::instance().info(QString("[%1] APS_initial ok, %2 axes detected")
        .arg(kName).arg(axes_.size()));
    setState(State::Idle);
    emit axesChanged();

    auto* pollTimer = new QTimer(this);
    connect(pollTimer, &QTimer::timeout, this, &MotionService::pollPositions);
    pollTimer->start(100);
    return true;
#else
    std::fprintf(stderr, "[%s] built without AOI_WITH_ADLINK\n", kName);
    lastError_ = "Built without AOI_WITH_ADLINK";
    AppLogger::instance().warn("[MotionService] built without AOI_WITH_ADLINK");
    return false;
#endif
}

void MotionService::shutdown() {
#ifdef AOI_WITH_ADLINK
    if (state_ == State::Disconnected) return;
    for (const auto& a : axes_) {
        if (a.moving) APS_emg_stop(a.id);
    }
    axes_.clear();
    emit axesChanged();
    const int rc = APS_close();
    if (rc < 0) logErr("APS_close", rc);
#endif
    setState(State::Disconnected);
}

bool MotionService::setServoOn(int axis, bool on) {
#ifdef AOI_WITH_ADLINK
    const int rc = APS_set_servo_on(axis, on ? 1 : 0);
    if (rc < 0) { logErr("APS_set_servo_on", rc); return false; }
    for (auto& a : axes_) {
        if (a.id == axis) { a.servoOn = on; break; }
    }
    emit axesChanged();
    return true;
#else
    (void)axis; (void)on;
    return false;
#endif
}

bool MotionService::moveAbsolute(int axis, double position, double maxSpeedPps) {
#ifdef AOI_MOCK_MODE
    for (auto& a : axes_) {
        if (a.id == axis) { a.targetPos = position; a.moving = true; break; }
    }
    setState(State::Moving);
    return true;
#elif defined(AOI_WITH_ADLINK)
    const int rc = APS_absolute_move(axis, static_cast<I32>(position),
                                         static_cast<I32>(maxSpeedPps));
    if (rc < 0) { logErr("APS_absolute_move", rc); return false; }
    for (auto& a : axes_) {
        if (a.id == axis) { a.moving = true; a.targetPos = position; break; }
    }
    setState(State::Moving);
    emit motionComplete(axis, true);
    return true;
#else
    (void)axis; (void)position; (void)maxSpeedPps;
    return false;
#endif
}

bool MotionService::moveRelative(int axis, double distance, double maxSpeedPps) {
#ifdef AOI_MOCK_MODE
    for (auto& a : axes_) {
        if (a.id == axis) { a.targetPos += distance; a.moving = true; break; }
    }
    setState(State::Moving);
    return true;
#elif defined(AOI_WITH_ADLINK)
    const int rc = APS_relative_move(axis, static_cast<I32>(distance),
                                         static_cast<I32>(maxSpeedPps));
    if (rc < 0) { logErr("APS_relative_move", rc); return false; }
    for (auto& a : axes_) {
        if (a.id == axis) { a.moving = true; a.targetPos += distance; break; }
    }
    setState(State::Moving);
    emit motionComplete(axis, true);
    return true;
#else
    (void)axis; (void)distance; (void)maxSpeedPps;
    return false;
#endif
}

bool MotionService::home(int axis) {
#ifdef AOI_MOCK_MODE
    for (auto& a : axes_) {
        if (a.id == axis) { a.targetPos = 0; a.moving = true; break; }
    }
    setState(State::Moving);
    return true;
#elif defined(AOI_WITH_ADLINK)
    const int rc = APS_home_move(axis);
    if (rc < 0) { logErr("APS_home_move", rc); return false; }
    for (auto& a : axes_) {
        if (a.id == axis) { a.moving = true; a.targetPos = 0; break; }
    }
    setState(State::Moving);
    return true;
#else
    (void)axis;
    return false;
#endif
}

bool MotionService::stopMove(int axis) {
#ifdef AOI_MOCK_MODE
    for (auto& a : axes_) {
        if (a.id == axis) { a.moving = false; break; }
    }
    setState(State::Idle);
    return true;
#elif defined(AOI_WITH_ADLINK)
    const int rc = APS_stop_move(axis);
    if (rc < 0) { logErr("APS_stop_move", rc); return false; }
    for (auto& a : axes_) {
        if (a.id == axis) { a.moving = false; break; }
    }
    setState(State::Idle);
    return true;
#else
    (void)axis;
    return false;
#endif
}

bool MotionService::emergencyStop(int axis) {
#ifdef AOI_MOCK_MODE
    for (auto& a : axes_) {
        if (a.id == axis) { a.moving = false; break; }
    }
    setState(State::Idle);
    return true;
#elif defined(AOI_WITH_ADLINK)
    const int rc = APS_emg_stop(axis);
    if (rc < 0) { logErr("APS_emg_stop", rc); return false; }
    for (auto& a : axes_) {
        if (a.id == axis) { a.moving = false; break; }
    }
    setState(State::Idle);
    return true;
#else
    (void)axis;
    return false;
#endif
}

bool MotionService::refreshPosition(int axis) {
#ifdef AOI_MOCK_MODE
    for (auto& a : axes_) {
        if (a.id == axis) {
            if (a.moving) {
                const double diff = a.targetPos - a.position;
                a.position += diff * 0.1;
                if (qAbs(diff) < 0.5) { a.moving = false; a.position = a.targetPos; }
            }
            emit positionChanged(axis, a.position);
            return true;
        }
    }
    return false;
#elif defined(AOI_WITH_ADLINK)
    I32 pos = 0;
    const int rc = APS_get_position(axis, &pos);
    if (rc < 0) { logErr("APS_get_position", rc); return false; }
    for (auto& a : axes_) {
        if (a.id == axis) {
            a.position = static_cast<double>(pos);
            break;
        }
    }
    emit positionChanged(axis, static_cast<double>(pos));
    return true;
#else
    (void)axis;
    return false;
#endif
}

void MotionService::pollPositions() {
#ifdef AOI_WITH_ADLINK
    for (int i = 0; i < axes_.size(); ++i) {
        refreshPosition(axes_[i].id);

        int motionStatus = APS_motion_status(axes_[i].id);
        const bool wasMoving = axes_[i].moving;
        const bool isMoving = (motionStatus != 0);
        if (wasMoving != isMoving) {
            axes_[i].moving = isMoving;
            emit axesChanged();
            if (!isMoving) emit motionComplete(axes_[i].id, true);
        }
    }
    if (state_ == State::Moving) {
        bool anyMoving = false;
        for (const auto& a : axes_) if (a.moving) { anyMoving = true; break; }
        if (!anyMoving) setState(State::Idle);
    }
#endif
}
