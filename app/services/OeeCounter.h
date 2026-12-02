#pragma once

#include <QObject>

class OeeCounter : public QObject {
    Q_OBJECT

public:
    static OeeCounter& instance();

    void reset();
    void recordOk();
    void recordNg();
    void setPlannedSeconds(int sec) { plannedSeconds_ = sec; }
    void addRunSeconds(double sec);

    int okCount() const { return ok_; }
    int ngCount() const { return ng_; }
    int total() const { return ok_ + ng_; }
    double yieldPercent() const;

    double availability() const;
    double performance() const;
    double quality() const;
    double oee() const;

signals:
    void countersChanged();

private:
    OeeCounter() = default;

    int ok_ = 0;
    int ng_ = 0;
    int plannedSeconds_ = 28800;
    double runSeconds_ = 0.0;
    double idealCycleSeconds_ = 2.5;
};
