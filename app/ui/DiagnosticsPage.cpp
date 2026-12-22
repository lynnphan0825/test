#include "DiagnosticsPage.h"

#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QStyle>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QUrl>
#include <QVBoxLayout>

#include "AppLogger.h"
#include "LanguageManager.h"
#include "widgets/Toast.h"

namespace {

    constexpr int kMaxLogEntries = 2000;

}  // namespace

DiagnosticsPage::DiagnosticsPage(QWidget* parent)
    : QFrame(parent) {
    setObjectName("pageFrame");
    setProperty("role", "diagnostics");

    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(12);
    layout->setContentsMargins(20, 16, 20, 16);

    // ------------------------------------------------------------------
    // 1. Top 4 Telemetry KPI Cards
    // ------------------------------------------------------------------
    auto* kpiRow = new QHBoxLayout();
    kpiRow->setSpacing(12);

    sourceCaption_ = createCaptionLabel("diag.camera_source");
    sourceLabel_ = createValueLabel();
    resolutionCaption_ = createCaptionLabel("diag.resolution");
    resolutionLabel_ = createValueLabel();
    fpsCaption_ = createCaptionLabel("diag.input_fps");
    fpsLabel_ = createValueLabel();
    framesCaption_ = createCaptionLabel("diag.frames_received");
    framesLabel_ = createValueLabel();

    auto makeKpiCard = [this](QLabel* cap, QLabel* val) {
        auto* card = new QFrame(this);
        card->setObjectName("diagKpiCard");
        auto* v = new QVBoxLayout(card);
        v->setContentsMargins(14, 9, 14, 9);
        v->setSpacing(3);
        v->addWidget(cap);
        v->addWidget(val);
        return card;
        };

    kpiRow->addWidget(makeKpiCard(sourceCaption_, sourceLabel_), 1);
    kpiRow->addWidget(makeKpiCard(resolutionCaption_, resolutionLabel_), 1);
    kpiRow->addWidget(makeKpiCard(fpsCaption_, fpsLabel_), 1);
    kpiRow->addWidget(makeKpiCard(framesCaption_, framesLabel_), 1);
    layout->addLayout(kpiRow);

    // ------------------------------------------------------------------
    // 2. MES Connection & Test Card
    // ------------------------------------------------------------------
    auto* mesCard = new QFrame(this);
    mesCard->setObjectName("diagMesCard");
    auto* mesCardLayout = new QVBoxLayout(mesCard);
    mesCardLayout->setContentsMargins(1, 1, 1, 1);
    mesCardLayout->setSpacing(0);

    auto* mesHeader = new QFrame(mesCard);
    mesHeader->setObjectName("diagCardHeader");
    auto* mesHeaderLayout = new QHBoxLayout(mesHeader);
    mesHeaderLayout->setContentsMargins(12, 8, 12, 8);
    mesHeaderLayout->setSpacing(8);

    auto* mesTitle = new QLabel(tr("MES connection"), mesHeader);
    mesTitle->setObjectName("diagMesTitle");
    mesEndpointBadge_ = new QLabel(tr("Not configured"), mesHeader);
    mesEndpointBadge_->setObjectName("diagEndpointBadge");
    mesStatusPill_ = new QLabel(tr("IDLE"), mesHeader);
    mesStatusPill_->setObjectName("diagMesPill");
    mesStatusPill_->setProperty("state", "idle");

    mesReloadButton_ = new QPushButton(tr("Reload Config"), mesHeader);
    mesReloadButton_->setObjectName("diagToolButton");
    mesReloadButton_->setCursor(Qt::PointingHandCursor);

    mesHeaderLayout->addWidget(mesTitle);
    mesHeaderLayout->addWidget(mesEndpointBadge_);
    mesHeaderLayout->addStretch(1);
    mesHeaderLayout->addWidget(mesStatusPill_);
    mesHeaderLayout->addWidget(mesReloadButton_);
    mesCardLayout->addWidget(mesHeader);

    auto* mesBody = new QWidget(mesCard);
    mesBody->setObjectName("diagMesBody");
    auto* mesBodyLayout = new QVBoxLayout(mesBody);
    mesBodyLayout->setContentsMargins(12, 10, 12, 10);
    mesBodyLayout->setSpacing(8);

    auto* mesControlRow = new QHBoxLayout();
    mesControlRow->setSpacing(8);

    auto* serialCap = new QLabel(tr("Serial / ISN:"), mesBody);
    serialCap->setObjectName("diagFieldCaption");
    mesSerialEdit_ = new QLineEdit(QStringLiteral("TEST_ISN_001"), mesBody);
    mesSerialEdit_->setMinimumWidth(180);
    mesSerialEdit_->setMaximumWidth(260);
    mesSerialEdit_->setPlaceholderText(tr("TEST_ISN_001 / FAIL_STATION / SLOW"));

    auto* prodCap = new QLabel(tr("Product:"), mesBody);
    prodCap->setObjectName("diagFieldCaption");
    mesProductEdit_ = new QLineEdit(QStringLiteral("MVP_PRODUCT"), mesBody);
    mesProductEdit_->setMinimumWidth(140);
    mesProductEdit_->setMaximumWidth(220);

    mesTestButton_ = new QPushButton(tr("Send"), mesBody);
    mesTestButton_->setObjectName("diagMesSendButton");
    mesTestButton_->setCursor(Qt::PointingHandCursor);

    mesQueryButton_ = new QPushButton(tr("Get"), mesBody);
    mesQueryButton_->setObjectName("diagToolButton");
    mesQueryButton_->setCursor(Qt::PointingHandCursor);

    mesControlRow->addWidget(serialCap);
    mesControlRow->addWidget(mesSerialEdit_);
    mesControlRow->addWidget(prodCap);
    mesControlRow->addWidget(mesProductEdit_);
    mesControlRow->addStretch(1);
    mesControlRow->addWidget(mesTestButton_);
    mesControlRow->addWidget(mesQueryButton_);
    mesBodyLayout->addLayout(mesControlRow);


    auto* mesIoRow = new QVBoxLayout();
    mesIoRow->setSpacing(4);

    auto makeIoLine = [mesBody](const QString& tag, QLabel*& outLabel) {
        auto* row = new QHBoxLayout();
        row->setSpacing(8);
        auto* tagLbl = new QLabel(tag, mesBody);
        tagLbl->setObjectName("diagIoTag");
        tagLbl->setFixedWidth(56);
        outLabel = new QLabel(QStringLiteral("--"), mesBody);
        outLabel->setObjectName("diagIoText");
        outLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        outLabel->setWordWrap(true);
        row->addWidget(tagLbl, 0, Qt::AlignTop);
        row->addWidget(outLabel, 1);
        return row;
        };

    mesIoRow->addLayout(makeIoLine(tr("Sent:"), mesRequestLabel_));
    mesIoRow->addLayout(makeIoLine(tr("Recv:"), mesResponseLabel_));
    mesBodyLayout->addLayout(mesIoRow);

    mesCardLayout->addWidget(mesBody);
    layout->addWidget(mesCard);

    // ------------------------------------------------------------------
    // 3. Log Viewer Card
    // ------------------------------------------------------------------
    auto* logCard = new QFrame(this);
    logCard->setObjectName("diagCard");
    auto* logCardLayout = new QVBoxLayout(logCard);
    logCardLayout->setContentsMargins(1, 1, 1, 1);
    logCardLayout->setSpacing(0);

    auto* logHeader = new QFrame(logCard);
    logHeader->setObjectName("diagCardHeader");
    auto* toolbarLayout = new QHBoxLayout(logHeader);
    toolbarLayout->setContentsMargins(12, 8, 12, 8);
    toolbarLayout->setSpacing(8);

    levelFilterCombo_ = new QComboBox(logHeader);
    levelFilterCombo_->addItem(tr("All Levels"), QStringLiteral("ALL"));
    levelFilterCombo_->addItem(tr("Warn & Error"), QStringLiteral("WARN"));
    levelFilterCombo_->addItem(tr("Error Only"), QStringLiteral("ERROR"));
    levelFilterCombo_->setMinimumWidth(118);

    searchEdit_ = new QLineEdit(logHeader);
    searchEdit_->setPlaceholderText(tr("Filter log text..."));
    searchEdit_->setClearButtonEnabled(true);
    searchEdit_->setMinimumWidth(170);
    searchEdit_->setMaximumWidth(260);

    warnBadge_ = new QLabel(logHeader);
    warnBadge_->setObjectName("diagWarnBadge");

    errorBadge_ = new QLabel(logHeader);
    errorBadge_->setObjectName("diagErrorBadge");

    autoScrollCheck_ = new QCheckBox(tr("Auto-scroll"), logHeader);
    autoScrollCheck_->setObjectName("diagCheck");
    autoScrollCheck_->setChecked(true);

    copyButton_ = new QPushButton(tr("Copy"), logHeader);
    copyButton_->setObjectName("diagToolButton");
    copyButton_->setCursor(Qt::PointingHandCursor);

    clearButton_ = new QPushButton(tr("Clear"), logHeader);
    clearButton_->setObjectName("diagToolButton");
    clearButton_->setCursor(Qt::PointingHandCursor);

    openFolderButton_ = new QPushButton(tr("Log Folder"), logHeader);
    openFolderButton_->setObjectName("diagToolButton");
    openFolderButton_->setCursor(Qt::PointingHandCursor);

    toolbarLayout->addWidget(levelFilterCombo_);
    toolbarLayout->addWidget(searchEdit_);
    toolbarLayout->addWidget(warnBadge_);
    toolbarLayout->addWidget(errorBadge_);
    toolbarLayout->addStretch(1);
    toolbarLayout->addWidget(autoScrollCheck_);
    toolbarLayout->addWidget(copyButton_);
    toolbarLayout->addWidget(clearButton_);
    toolbarLayout->addWidget(openFolderButton_);
    logCardLayout->addWidget(logHeader);

    logEdit_ = new QPlainTextEdit(logCard);
    logEdit_->setObjectName("diagLogEdit");
    logEdit_->setReadOnly(true);
    logEdit_->setFrameShape(QFrame::NoFrame);
    logEdit_->setMaximumBlockCount(kMaxLogEntries);
    logEdit_->setMinimumHeight(180);
    logCardLayout->addWidget(logEdit_, 1);

    auto* logFooter = new QFrame(logCard);
    logFooter->setObjectName("diagCardFooter");
    auto* footerLayout = new QHBoxLayout(logFooter);
    footerLayout->setContentsMargins(12, 6, 12, 6);
    footerLayout->setSpacing(8);

    const QString logPath = AppLogger::instance().logFilePath();
    logPathLabel_ = new QLabel(
        logPath.isEmpty() ? QStringLiteral("--") : QDir::toNativeSeparators(logPath),
        logFooter);
    logPathLabel_->setObjectName("diagPathLabel");
    logPathLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    footerLayout->addWidget(logPathLabel_, 1);
    logCardLayout->addWidget(logFooter);

    layout->addWidget(logCard, 1);

    connect(levelFilterCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
        this, [this](int) { rebuildLogView(); });
    connect(searchEdit_, &QLineEdit::textChanged,
        this, [this](const QString&) { rebuildLogView(); });
    connect(copyButton_, &QPushButton::clicked, this, &DiagnosticsPage::onCopyLogs);
    connect(clearButton_, &QPushButton::clicked, this, &DiagnosticsPage::onClearLogs);
    connect(openFolderButton_, &QPushButton::clicked, this, &DiagnosticsPage::onOpenLogFolder);

    connect(mesReloadButton_, &QPushButton::clicked,
        this, &DiagnosticsPage::reloadMesConfigRequested);
    connect(mesTestButton_, &QPushButton::clicked, this, [this]() {
        const QString serial = mesSerialEdit_->text().trimmed();
        if (serial.isEmpty()) {
            Toast::showMessage(this, tr("Please enter a Serial / ISN to test"),
                Toast::Severity::Warning, 2500);
            return;
        }
        emit testMesRequested(serial, mesProductEdit_->text().trimmed());
        });

    connect(mesQueryButton_, &QPushButton::clicked, this, [this]() {
        const QString serial = mesSerialEdit_->text().trimmed();
        if (serial.isEmpty()) {
            Toast::showMessage(this, tr("Please enter a Serial / ISN to test"),
                Toast::Severity::Warning, 2500);
            return;
        }
        emit queryMesRequested(serial);
        });

    updateBadges();
    retranslate();
    renderValues();
}

void DiagnosticsPage::setMesConfigInfo(const MesConfig& cfg) {
    if (!cfg.isValid()) {
        mesEndpointBadge_->setText(tr("No URL configured"));
        return;
    }
    const QString stateTag = cfg.enabled ? cfg.payloadFormat.toUpper() : tr("DISABLED");
    mesEndpointBadge_->setText(QStringLiteral("%1  [%2]").arg(cfg.url, stateTag));
}

void DiagnosticsPage::setMesContext(const QString& serial, const QString& product) {
    const QString s = serial.trimmed();
    if (!s.isEmpty()) {
        const QString cur = mesSerialEdit_->text().trimmed();
        if (cur.isEmpty() || cur == QLatin1String("TEST_ISN_001") || cur == lastAutoSerial_) {
            mesSerialEdit_->setText(s);
            lastAutoSerial_ = s;
        }
    }
    const QString p = product.trimmed();
    if (!p.isEmpty()) {
        const QString cur = mesProductEdit_->text().trimmed();
        if (cur.isEmpty() || cur == QLatin1String("MVP_PRODUCT") || cur == lastAutoProduct_) {
            mesProductEdit_->setText(p);
            lastAutoProduct_ = p;
        }
    }
}

void DiagnosticsPage::onMesSendingStarted(const QString& serial, const QString& requestPreview) {
    Q_UNUSED(serial);
    mesTestButton_->setEnabled(false);
    mesQueryButton_->setEnabled(false);
    mesRequestLabel_->setText(requestPreview);
    mesResponseLabel_->setText(tr("Waiting for MES response..."));
    setMesPillState(tr("SENDING..."), QStringLiteral("sending"));
}

void DiagnosticsPage::onMesSendFinished(const MesResult& result) {
    mesTestButton_->setEnabled(true);
    mesQueryButton_->setEnabled(true);
    mesRequestLabel_->setText(result.requestPreview);

    if (result.timedOut) {
        setMesPillState(QStringLiteral("TIMEOUT | %1 ms").arg(result.latencyMs), QStringLiteral("error"));
        mesResponseLabel_->setText(result.message);
        return;
    }
    if (result.networkError) {
        setMesPillState(QStringLiteral("NET ERROR | HTTP %1").arg(result.httpStatus), QStringLiteral("error"));
        mesResponseLabel_->setText(result.message);
        return;
    }

    const QString summary = QStringLiteral("HTTP %1 | status=%2 | req=%3 | prod=%4 | frame=%5 | model=%6:%7 | defects=%8 | err=%9 | raw=%10")
        .arg(result.httpStatus)
        .arg(result.status)
        .arg(result.requestId)
        .arg(result.productId)
        .arg(result.frameId)
        .arg(result.modelId, result.modelVersion)
        .arg(result.defects.size())
        .arg(result.errorCode.isEmpty() ? QStringLiteral("-") : result.errorCode)
        .arg(result.rawResponse);
    mesResponseLabel_->setText(summary);

    if (result.ok) {
        setMesPillState(QStringLiteral("OK | HTTP %1 | %2 ms").arg(result.httpStatus).arg(result.latencyMs),
            QStringLiteral("ok"));
    }
    else if (result.status == QLatin1String("NG")) {
        setMesPillState(QStringLiteral("NG (HTTP %1) | %2").arg(result.httpStatus).arg(result.errorCode),
            QStringLiteral("error"));
    }
    else {
        setMesPillState(QStringLiteral("ERROR (HTTP %1) | %2").arg(result.httpStatus).arg(result.message),
            QStringLiteral("error"));
    }
}

void DiagnosticsPage::onMesQueryFinished(const MesResult& result) {
    onMesSendFinished(result);
}
void DiagnosticsPage::setMesPillState(const QString& text, const QString& state) {
    mesStatusPill_->setText(text);
    mesStatusPill_->setProperty("state", state);
    mesStatusPill_->style()->unpolish(mesStatusPill_);
    mesStatusPill_->style()->polish(mesStatusPill_);
}

void DiagnosticsPage::setCameraSource(const QString& source) {
    camSource_ = source;
    renderValues();
}

void DiagnosticsPage::setResolution(const QString& resolution) {
    camResolution_ = resolution;
    renderValues();
}

void DiagnosticsPage::setInputFps(double fps) {
    inputFps_ = fps;
    renderValues();
}

void DiagnosticsPage::setFramesReceived(quint64 count) {
    framesReceived_ = count;
    renderValues();
}

void DiagnosticsPage::appendLog(const QString& level, const QString& message) {
    const LogEntry entry{
        QDateTime::currentDateTime().toString("HH:mm:ss.zzz"),
        level,
        message
    };

    entries_.push_back(entry);
    if (entries_.size() > kMaxLogEntries) {
        entries_.pop_front();
    }

    const QString upper = level.toUpper();
    if (upper.contains(QLatin1String("ERR")) || upper.contains(QLatin1String("FATAL"))) {
        ++errorCount_;
    }
    else if (upper.contains(QLatin1String("WARN"))) {
        ++warnCount_;
    }
    updateBadges();

    if (matchesFilter(entry)) {
        appendFormattedEntry(entry);
    }
}

bool DiagnosticsPage::matchesFilter(const LogEntry& entry) const {
    const QString mode = levelFilterCombo_->currentData().toString();
    const QString upper = entry.level.toUpper();
    if (mode == QLatin1String("ERROR")) {
        if (!upper.contains(QLatin1String("ERR")) && !upper.contains(QLatin1String("FATAL"))) {
            return false;
        }
    }
    else if (mode == QLatin1String("WARN")) {
        if (!upper.contains(QLatin1String("WARN"))
            && !upper.contains(QLatin1String("ERR"))
            && !upper.contains(QLatin1String("FATAL"))) {
            return false;
        }
    }

    const QString needle = searchEdit_->text().trimmed();
    if (!needle.isEmpty()) {
        const bool found = entry.message.contains(needle, Qt::CaseInsensitive)
            || entry.level.contains(needle, Qt::CaseInsensitive)
            || entry.timestamp.contains(needle, Qt::CaseInsensitive);
        if (!found) return false;
    }
    return true;
}

void DiagnosticsPage::appendFormattedEntry(const LogEntry& entry) {
    const bool atBottom = autoScrollCheck_->isChecked();
    QScrollBar* sb = logEdit_->verticalScrollBar();
    const int savedScroll = sb ? sb->value() : 0;

    QTextCursor cursor(logEdit_->document());
    cursor.movePosition(QTextCursor::End);
    if (!logEdit_->document()->isEmpty()) {
        cursor.insertBlock();
    }

    QTextCharFormat tsFmt;
    tsFmt.setForeground(QColor("#64748B"));
    cursor.insertText(QString("[%1] ").arg(entry.timestamp), tsFmt);

    const QString upper = entry.level.toUpper();
    QTextCharFormat lvlFmt;
    QTextCharFormat msgFmt;
    if (upper.contains(QLatin1String("ERR")) || upper.contains(QLatin1String("FATAL"))) {
        lvlFmt.setForeground(QColor("#DC2626"));
        lvlFmt.setFontWeight(QFont::Bold);
        msgFmt.setForeground(QColor("#991B1B"));
    }
    else if (upper.contains(QLatin1String("WARN"))) {
        lvlFmt.setForeground(QColor("#D97706"));
        lvlFmt.setFontWeight(QFont::Bold);
        msgFmt.setForeground(QColor("#92400E"));
    }
    else {
        lvlFmt.setForeground(QColor("#0F766E"));
        lvlFmt.setFontWeight(QFont::DemiBold);
        msgFmt.setForeground(QColor("#1E293B"));
    }

    cursor.insertText(QString("[%1] ").arg(entry.level), lvlFmt);
    cursor.insertText(entry.message, msgFmt);

    if (sb) {
        sb->setValue(atBottom ? sb->maximum() : savedScroll);
    }
}

void DiagnosticsPage::rebuildLogView() {
    logEdit_->clear();
    for (const LogEntry& entry : entries_) {
        if (matchesFilter(entry)) {
            appendFormattedEntry(entry);
        }
    }
}

void DiagnosticsPage::updateBadges() {
    warnBadge_->setText(QString("Warn: %1").arg(warnCount_));
    errorBadge_->setText(QString("Error: %1").arg(errorCount_));
}

void DiagnosticsPage::onCopyLogs() {
    if (auto* cb = QGuiApplication::clipboard()) {
        cb->setText(logEdit_->toPlainText());
        Toast::showMessage(this, tr("Logs copied to clipboard"), Toast::Severity::Info, 2000);
    }
}

void DiagnosticsPage::onClearLogs() {
    entries_.clear();
    logEdit_->clear();
    warnCount_ = 0;
    errorCount_ = 0;
    updateBadges();
}

void DiagnosticsPage::onOpenLogFolder() {
    const QString path = AppLogger::instance().logFilePath();
    if (path.isEmpty()) return;
    QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
}

void DiagnosticsPage::retranslate() {
    auto& lm = LanguageManager::instance();
    sourceCaption_->setText(lm.text("diag.camera_source"));
    resolutionCaption_->setText(lm.text("diag.resolution"));
    fpsCaption_->setText(lm.text("diag.input_fps"));
    framesCaption_->setText(lm.text("diag.frames_received"));
    logEdit_->setPlaceholderText(lm.text("diag.log"));
    renderValues();
}

void DiagnosticsPage::renderValues() {
    auto& lm = LanguageManager::instance();
    sourceLabel_->setText(camSource_);
    resolutionLabel_->setText(camResolution_);
    fpsLabel_->setText(QString::number(inputFps_, 'f', 1) + " " + lm.text("unit.fps"));
    framesLabel_->setText(QString::number(framesReceived_));
}

QLabel* DiagnosticsPage::createCaptionLabel(const QString& key) {
    auto* label = new QLabel(key, this);
    label->setObjectName("diagKpiCaption");
    return label;
}

QLabel* DiagnosticsPage::createValueLabel() {
    auto* label = new QLabel(this);
    label->setObjectName("diagKpiValue");
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return label;
}