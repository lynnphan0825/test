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
    layout->addWidget(productNameLabel_);
    layout->addWidget(recipeVersionLabel_);
    layout->addWidget(lotIdLabel_);
    layout->addSpacing(12);
    layout->addWidget(createSeparator());
    layout->addSpacing(12);

    resultSectionLabel_ = createSectionLabel(lm.text("panel.result"));
    layout->addWidget(resultSectionLabel_);
    layout->addSpacing(8);
    okCountLabel_ = createValueLabel();
    ngCountLabel_ = createValueLabel();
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
    layout->addWidget(oeeALabelCaption_);
    layout->addWidget(oeeALabel_);
    oeePLabelCaption_ = createSectionLabel(lm.text("panel.performance"));
    oeePLabel_ = createDisabledValueLabel();
    layout->addWidget(oeePLabelCaption_);
    layout->addWidget(oeePLabel_);
    oeeQLabelCaption_ = createSectionLabel(lm.text("panel.quality"));
    oeeQLabel_ = createDisabledValueLabel();
    layout->addWidget(oeeQLabelCaption_);
    layout->addWidget(oeeQLabel_);
    oeeTotalLabelCaption_ = createSectionLabel(lm.text("panel.oee_total"));
    oeeTotalLabel_ = createDisabledValueLabel();
    layout->addWidget(oeeTotalLabelCaption_);
    layout->addWidget(oeeTotalLabel_);
    layout->addSpacing(12);
    layout->addWidget(createSeparator());
    layout->addSpacing(12);

    cycleSectionLabel_ = createSectionLabel(lm.text("panel.cycle"));
    layout->addWidget(cycleSectionLabel_);
    layout->addSpacing(8);
    cycleTimeLabel_ = createValueLabel();
    layout->addWidget(cycleTimeLabel_);
    layout->addSpacing(12);
    layout->addWidget(createSeparator());
    layout->addSpacing(12);

    cameraSectionLabel_ = createSectionLabel(lm.text("panel.camera"));
    layout->addWidget(cameraSectionLabel_);
    layout->addSpacing(8);
    cameraResLabel_ = createValueLabel();
    cameraFpsLabel_ = createValueLabel();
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

    okCountLabel_->setText(lm.text("panel.ok_count") + QString(": %1").arg(okCount_));
    ngCountLabel_->setText(lm.text("panel.ng_count") + QString(": %1").arg(ngCount_));
    yieldLabel_->setText(lm.text("panel.yield") + QString(": %1%").arg(yield_, 0, 'f', 1));

    cycleTimeLabel_->setText(lm.text("panel.cycle_time") + QString(": %1 %2").arg(cycleMs_).arg(lm.text("unit.ms")));

    cameraResLabel_->setText(lm.text("panel.resolution") + QString(": %1").arg(camRes_));
    cameraFpsLabel_->setText(lm.text("panel.fps") + QString(": %1 %2").arg(camFps_, 0, 'f', 1).arg(lm.text("unit.fps")));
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
