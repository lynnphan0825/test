#include "OeeCounter.h"

OeeCounter& OeeCounter::instance() {
    static OeeCounter c;
    return c;
}

void OeeCounter::reset() {
    ok_ = 0;
    ng_ = 0;
    runSeconds_ = 0.0;
    emit countersChanged();
}

void OeeCounter::recordOk() { ++ok_; emit countersChanged(); }
void OeeCounter::recordNg() { ++ng_; emit countersChanged(); }
void OeeCounter::addRunSeconds(double sec) { runSeconds_ += sec; emit countersChanged(); }

double OeeCounter::yieldPercent() const {
    const int t = total();
    return t > 0 ? (ok_ * 100.0 / t) : 100.0;
}

double OeeCounter::availability() const {
    return plannedSeconds_ > 0
        ? (runSeconds_ * 100.0 / plannedSeconds_)
        : 100.0;
}

double OeeCounter::performance() const {
    const double produced = total() * idealCycleSeconds_;
    return runSeconds_ > 0.0
        ? (produced * 100.0 / runSeconds_)
        : 100.0;
}

double OeeCounter::quality() const { return yieldPercent(); }

double OeeCounter::oee() const {
    return (availability() * performance() * quality()) / 10000.0;
}
