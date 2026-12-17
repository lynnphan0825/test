#include "InspectionRunner.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QMetaObject>
#include <QTimer>
#include <QtConcurrent/QtConcurrentRun>

#include "AppLogger.h"
#include "IInspectionEngine.h"
#include "OeeCounter.h"
#include "Recipe.h"

namespace {

Recipe loadRecipeOrDefault(const QString& productName) {
    const QString fileName = productName.isEmpty()
        ? QStringLiteral("parrot_x100.json")
        : (productName + QStringLiteral(".json"));
    const QStringList candidates = {
        QCoreApplication::applicationDirPath() + QStringLiteral("/data/recipes/") + fileName,
        QCoreApplication::applicationDirPath() + QStringLiteral("/../data/recipes/") + fileName,
        QStringLiteral("data/recipes/") + fileName,
    };
    for (const auto& p : candidates) {
        if (QFile::exists(p)) {
            QString err;
            auto r = Recipe::loadFromJson(p, &err);
            if (r.isValid()) {
                AppLogger::instance().info(QStringLiteral("[Inspection] recipe loaded: %1 (%2 fields)").arg(p).arg(r.rois.size()));
                return r;
            }
            AppLogger::instance().warn(QStringLiteral("[Inspection] recipe load failed: %1 (%2)").arg(p).arg(err));
        }
    }
    AppLogger::instance().warn(QStringLiteral("[Inspection] no recipe found; inspection will return empty result"));
    return makeDefaultRecipe();
}

}

InspectionRunner& InspectionRunner::instance() {
    static InspectionRunner r;
    return r;
}

void InspectionRunner::setState(InspectionState s) {
    if (state_ == s) return;
    state_ = s;
    emit stateChanged(s);
}

void InspectionRunner::startInspection(const QImage& frame, const QString& productName) {
    if (state_ == InspectionState::Capturing || state_ == InspectionState::Processing) return;

    AppLogger::instance().info(QStringLiteral("Inspection started (frame=%1x%2, product=%3)")
        .arg(frame.width()).arg(frame.height())
        .arg(productName.isEmpty() ? QStringLiteral("(none)") : productName));
    cycleTimer_.start();
    setState(InspectionState::Capturing);

    QTimer::singleShot(400, this, [this, frame, productName]() {
        setState(InspectionState::Processing);

        const QImage frameCopy = frame;
        const Recipe recipe = loadRecipeOrDefault(productName);

        (void)QtConcurrent::run([this, frameCopy, recipe]() {
            static std::unique_ptr<IInspectionEngine> engine = createInspectionEngine();
            InspectionResult result = engine->inspect(frameCopy, recipe.rois);
            QMetaObject::invokeMethod(this, [this, result]() {
                AppLogger::instance().info(QStringLiteral("[Inspection] scan complete in %1 ms (engine=%2, pass=%3)")
                    .arg(result.elapsedMs).arg("engine").arg(result.overallPass ? "yes" : "no"));
                emit inspectionCompleted(result);

                // Cycle time: trigger -> verdict (the display dwell is excluded).
                const int cycleMs = static_cast<int>(cycleTimer_.elapsed());
                cycle_.push(cycleMs);
                AppLogger::instance().info(
                    QStringLiteral("[Cycle] last=%1 ms avg=%2 ms over %3 run(s) analyze=%4 ms")
                        .arg(cycleMs)
                        .arg(cycle_.average(), 0, 'f', 0)
                        .arg(cycle_.count())
                        .arg(result.elapsedMs));
                emit cycleTimeChanged(cycleMs, cycle_.average(), cycle_.count());

                // Real verdict from the inspection engine. (Was a random 80/20
                // demo result, which made the OEE counters and Pass/Fail state
                // disagree with the actual ROIs.)
                if (!result.valid) {
                    const QString why = result.error.isEmpty() ? QStringLiteral("unknown reason") : result.error;
                    AppLogger::instance().warn(
                        QStringLiteral("[Inspection] result invalid (%1); recording NG").arg(why));
                    forceResult(false);
                    return;
                }
                forceResult(result.overallPass);
            }, Qt::QueuedConnection);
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
