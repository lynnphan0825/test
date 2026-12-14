#include "InfoPanel.h"

#include <QComboBox>
#include <QHBoxLayout>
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
    productTypeLabel_ = new QLabel(this);
    productTypeLabel_->setObjectName("valueLabel");
    productTypeLabel_->setText(lm.text("panel.product_type") + ":");
    productTypeCombo_ = new QComboBox(this);
    productTypeCombo_->setObjectName("productTypeCombo");
    productTypeCombo_->setMinimumWidth(120);
    connect(productTypeCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
        this, [this](int index) {
            if (index < 0) return;
            emit productTypeChanged(productTypeCombo_->itemText(index));
        });
    auto* typeRow = new QHBoxLayout;
    typeRow->setContentsMargins(0, 0, 0, 0);
    typeRow->setSpacing(8);
    typeRow->addWidget(productTypeLabel_);
    typeRow->addWidget(productTypeCombo_, 1);
    layout->addLayout(typeRow);
    layout->addWidget(productTypeCombo_);
    productNameLabel_ = createValueLabel();
    fccIdLabel_ = createValueLabel();
    serialIdLabel_ = createValueLabel();
    lotCountLabel_ = createValueLabel();
    layout->addWidget(productNameLabel_);
    layout->addWidget(fccIdLabel_);
    layout->addWidget(serialIdLabel_);
    layout->addWidget(lotCountLabel_);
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

    layout->addStretch();

    renderValues();
    retranslate();
}

void InfoPanel::setProductName(const QString& name) {
    productName_ = name;
    productNameLabel_->setText(name);
}

void InfoPanel::setFccId(const QString& id) {
    fccId_ = id;
    renderValues();
}

void InfoPanel::setSerialId(const QString& id) {
    serialId_ = id;
    renderValues();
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

void InfoPanel::setProductTypes(const QStringList& names, const QString& selected) {
    if (!productTypeCombo_) return;
    {
        const QSignalBlocker block(productTypeCombo_);
        productTypeCombo_->clear();
        productTypeCombo_->addItems(names);
        if (!names.isEmpty()) {
            int idx = names.indexOf(selected);
            if (idx < 0) idx = 0;
            productTypeCombo_->setCurrentIndex(idx);
        }
    }
}

QString InfoPanel::currentProductType() const {
    if (!productTypeCombo_ || productTypeCombo_->count() == 0) return QString();
    return productTypeCombo_->currentText();
}

void InfoPanel::retranslate() {
    auto& lm = LanguageManager::instance();

    productSectionLabel_->setText(lm.text("panel.product"));
    productTypeLabel_->setText(lm.text("panel.product_type") + ":");
    resultSectionLabel_->setText(lm.text("panel.result"));
    oeeSectionLabel_->setText(lm.text("panel.oee"));
    cycleSectionLabel_->setText(lm.text("panel.cycle"));
    oeeALabelCaption_->setText(lm.text("panel.availability"));
    oeePLabelCaption_->setText(lm.text("panel.performance"));
    oeeQLabelCaption_->setText(lm.text("panel.quality"));
    oeeTotalLabelCaption_->setText(lm.text("panel.oee_total"));

    renderValues();
}

void InfoPanel::renderValues() {
    auto& lm = LanguageManager::instance();

    productNameLabel_->setText(lm.text("panel.product_name") + ": " + productName_);
    fccIdLabel_->setText(lm.text("panel.fcc_id") + ": " + fccId_);
    serialIdLabel_->setText(lm.text("panel.serial_id") + ": " + serialId_);
    lotCountLabel_->setText(lm.text("panel.lot_count") + QString(": %1").arg(lotCount_));

    okCountLabel_->setText(lm.text("panel.ok_count") + QString(": %1").arg(okCount_));
    ngCountLabel_->setText(lm.text("panel.ng_count") + QString(": %1").arg(ngCount_));
    yieldLabel_->setText(lm.text("panel.yield") + QString(": %1%").arg(yield_, 0, 'f', 1));

    cycleTimeLabel_->setText(lm.text("panel.cycle_time") + QString(": %1 %2").arg(cycleMs_).arg(lm.text("unit.ms")));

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
