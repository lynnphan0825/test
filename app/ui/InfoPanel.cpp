#include "InfoPanel.h"

#include <QVBoxLayout>

#include "LanguageManager.h"

InfoPanel::InfoPanel(QWidget* parent)
    : QFrame(parent) {
    setObjectName("infoPanel");
    setFixedWidth(300);

    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(0);
    layout->setContentsMargins(16, 16, 16, 16);

    auto& lm = LanguageManager::instance();

    productSectionLabel_ = createSectionLabel(lm.text("panel.product"));
    layout->addWidget(productSectionLabel_);
    layout->addSpacing(8);
    productNameLabel_ = createValueLabel();
    recipeVersionLabel_ = createValueLabel();
    lotIdLabel_ = createValueLabel();
    lotCountLabel_ = createValueLabel();
    lotCountLabel_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    lotCountLabel_->setMinimumWidth(80);
    layout->addWidget(productNameLabel_);
    layout->addWidget(recipeVersionLabel_);
    layout->addWidget(lotIdLabel_);
    layout->addWidget(lotCountLabel_);
    layout->addSpacing(12);
    layout->addWidget(createSeparator());
    layout->addSpacing(12);

    resultSectionLabel_ = createSectionLabel(lm.text("panel.result"));
    layout->addWidget(resultSectionLabel_);
    layout->addSpacing(8);
    okCountLabel_ = createValueLabel();
    okCountLabel_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    okCountLabel_->setMinimumWidth(80);
    ngCountLabel_ = createValueLabel();
    ngCountLabel_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    ngCountLabel_->setMinimumWidth(80);
    yieldLabel_ = createValueLabel();
    layout->addWidget(okCountLabel_);
    layout->addWidget(ngCountLabel_);
    layout->addWidget(yieldLabel_);
    layout->addSpacing(12);
    layout->addWidget(createSeparator());
    layout->addSpacing(12);

    oeeSectionLabel_ = createSectionLabel(lm.text("panel.oee"));
    layout->addWidget(oeeSectionLabel_);
    layout->addSpacing(8);
    oeeALabelCaption_ = createSectionLabel(lm.text("panel.availability"));
    oeeALabel_ = createDisabledValueLabel();
    oeeALabel_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    oeeALabel_->setMinimumWidth(80);
    layout->addWidget(oeeALabelCaption_);
    layout->addWidget(oeeALabel_);
    oeePLabelCaption_ = createSectionLabel(lm.text("panel.performance"));
    oeePLabel_ = createDisabledValueLabel();
    oeePLabel_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    oeePLabel_->setMinimumWidth(80);
    layout->addWidget(oeePLabelCaption_);
    layout->addWidget(oeePLabel_);
    oeeQLabelCaption_ = createSectionLabel(lm.text("panel.quality"));
    oeeQLabel_ = createDisabledValueLabel();
    oeeQLabel_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    oeeQLabel_->setMinimumWidth(80);
    layout->addWidget(oeeQLabelCaption_);
    layout->addWidget(oeeQLabel_);
    oeeTotalLabelCaption_ = createSectionLabel(lm.text("panel.oee_total"));
    oeeTotalLabel_ = createDisabledValueLabel();
    oeeTotalLabel_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    oeeTotalLabel_->setMinimumWidth(80);
    layout->addWidget(oeeTotalLabelCaption_);
    layout->addWidget(oeeTotalLabel_);
    layout->addSpacing(12);
    layout->addWidget(createSeparator());
    layout->addSpacing(12);

    cycleSectionLabel_ = createSectionLabel(lm.text("panel.cycle"));
    layout->addWidget(cycleSectionLabel_);
    layout->addSpacing(8);
    cycleTimeLabel_ = createValueLabel();
    cycleTimeLabel_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    cycleTimeLabel_->setMinimumWidth(80);
    layout->addWidget(cycleTimeLabel_);
    layout->addSpacing(12);
    layout->addWidget(createSeparator());
    layout->addSpacing(12);

    cameraSectionLabel_ = createSectionLabel(lm.text("panel.camera"));
    layout->addWidget(cameraSectionLabel_);
    layout->addSpacing(8);
    cameraResLabel_ = createValueLabel();
    cameraFpsLabel_ = createValueLabel();
    cameraFpsLabel_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    cameraFpsLabel_->setMinimumWidth(80);
    layout->addWidget(cameraResLabel_);
    layout->addWidget(cameraFpsLabel_);

    layout->addStretch();

    renderValues();
    retranslate();
}

void InfoPanel::setProductName(const QString& name) {
    productName_ = name;
    productNameLabel_->setText(name);
}

void InfoPanel::setRecipeVersion(const QString& version) {
    recipeVersion_ = version;
    recipeVersionLabel_->setText(version);
}

void InfoPanel::setLotId(const QString& lotId) {
    lotId_ = lotId;
    lotIdLabel_->setText(lotId);
}

void InfoPanel::setLotCount(int count) {
    lotCount_ = count;
    renderValues();
}

void InfoPanel::setOkCount(int count) {
    okCount_ = count;
    renderValues();
}

void InfoPanel::setNgCount(int count) {
    ngCount_ = count;
    renderValues();
}

void InfoPanel::setYield(double percent) {
    yield_ = percent;
    renderValues();
}

void InfoPanel::setOee(double total, double availability, double performance, double quality) {
    oeeTotal_ = total;
    oeeAvail_ = availability;
    oeePerf_ = performance;
    oeeQual_ = quality;
    renderValues();
}

void InfoPanel::setProdMode(bool isProd) {
    (void)isProd;
}

void InfoPanel::setCycleTimeMs(int ms) {
    cycleMs_ = ms;
    renderValues();
}

void InfoPanel::setCameraResolution(const QString& resolution) {
    camRes_ = resolution;
    renderValues();
}

void InfoPanel::setCameraFps(double fps) {
    camFps_ = fps;
    renderValues();
}

void InfoPanel::retranslate() {
    auto& lm = LanguageManager::instance();

    productSectionLabel_->setText(lm.text("panel.product"));
    resultSectionLabel_->setText(lm.text("panel.result"));
    oeeSectionLabel_->setText(lm.text("panel.oee"));
    cycleSectionLabel_->setText(lm.text("panel.cycle"));
    cameraSectionLabel_->setText(lm.text("panel.camera"));

    oeeALabelCaption_->setText(lm.text("panel.availability"));
    oeePLabelCaption_->setText(lm.text("panel.performance"));
    oeeQLabelCaption_->setText(lm.text("panel.quality"));
    oeeTotalLabelCaption_->setText(lm.text("panel.oee_total"));

    renderValues();
}

void InfoPanel::renderValues() {
    auto& lm = LanguageManager::instance();

    productNameLabel_->setText(lm.text("panel.product_name") + ": " + productName_);
    recipeVersionLabel_->setText(lm.text("panel.recipe_version") + ": " + recipeVersion_);
    lotIdLabel_->setText(lm.text("panel.lot_id") + ": " + lotId_);
    lotCountLabel_->setText(lm.text("panel.lot_count") + QString(": %1").arg(lotCount_));

    okCountLabel_->setText(lm.text("panel.ok_count") + QString(": %1").arg(okCount_));
    ngCountLabel_->setText(lm.text("panel.ng_count") + QString(": %1").arg(ngCount_));
    yieldLabel_->setText(lm.text("panel.yield") + QString(": %1%").arg(yield_, 0, 'f', 1));

    cycleTimeLabel_->setText(lm.text("panel.cycle_time") + QString(": %1 %2").arg(cycleMs_).arg(lm.text("unit.ms")));

    cameraResLabel_->setText(lm.text("panel.resolution") + QString(": %1").arg(camRes_));
    cameraFpsLabel_->setText(lm.text("panel.fps") + QString(": %1 %2").arg(camFps_, 0, 'f', 1).arg(lm.text("unit.fps")));

    oeeALabel_->setText(QString("%1%").arg(oeeAvail_, 0, 'f', 1));
    oeePLabel_->setText(QString("%1%").arg(oeePerf_, 0, 'f', 1));
    oeeQLabel_->setText(QString("%1%").arg(oeeQual_, 0, 'f', 1));
    oeeTotalLabel_->setText(QString("%1%").arg(oeeTotal_, 0, 'f', 1));
}

QLabel* InfoPanel::createSectionLabel(const QString& text) {
    auto* label = new QLabel(text, this);
    label->setObjectName("sectionLabel");
    return label;
}

QLabel* InfoPanel::createValueLabel() {
    auto* label = new QLabel(this);
    label->setObjectName("valueLabel");
    return label;
}

QLabel* InfoPanel::createDisabledValueLabel() {
    auto* label = new QLabel("--", this);
    label->setObjectName("disabledValueLabel");
    return label;
}

QFrame* InfoPanel::createSeparator() {
    auto* frame = new QFrame(this);
    frame->setObjectName("separator");
    frame->setFrameShape(QFrame::HLine);
    frame->setFrameShadow(QFrame::Plain);
    return frame;
}
