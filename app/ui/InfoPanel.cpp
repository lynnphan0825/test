#include "InfoPanel.h"

#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include "LanguageManager.h"

InfoPanel::InfoPanel(QWidget* parent)
    : QFrame(parent) {
    setObjectName("infoPanel");
    setFixedWidth(300);

    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(12);
    layout->setContentsMargins(14, 14, 14, 14);

    // ------------------------------------------------------------------
    // 1. PRODUCT
    // ------------------------------------------------------------------
    auto* productBlock = new QVBoxLayout;
    productBlock->setSpacing(6);
    productSectionLabel_ = createSectionLabel({});
    productBlock->addWidget(productSectionLabel_);

    auto* productCard = createCard();
    auto* productCardLayout = new QVBoxLayout(productCard);
    productCardLayout->setContentsMargins(12, 10, 12, 10);
    productCardLayout->setSpacing(8);

    productTypeLabel_ = createKeyLabel();
    productTypeCombo_ = new QComboBox(productCard);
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
    productCardLayout->addLayout(typeRow);
    productCardLayout->addWidget(createHairline());

    auto* infoRows = new QVBoxLayout;
    infoRows->setContentsMargins(0, 0, 0, 0);
    infoRows->setSpacing(6);

    productNameCaption_ = createKeyLabel();
    productNameLabel_ = createValueLabel(true);
    fccIdCaption_ = createKeyLabel();
    fccIdLabel_ = createValueLabel(true);
    serialIdCaption_ = createKeyLabel();
    serialIdLabel_ = createValueLabel(true);
    lotCountCaption_ = createKeyLabel();
    lotCountLabel_ = createValueLabel();

    addKeyValueRow(infoRows, productNameCaption_, productNameLabel_);
    addKeyValueRow(infoRows, fccIdCaption_, fccIdLabel_);
    addKeyValueRow(infoRows, serialIdCaption_, serialIdLabel_);
    addKeyValueRow(infoRows, lotCountCaption_, lotCountLabel_);
    productCardLayout->addLayout(infoRows);

    productBlock->addWidget(productCard);
    layout->addLayout(productBlock);

    // ------------------------------------------------------------------
    // 2. RESULT (OK / NG KPI tiles + Yield row)
    // ------------------------------------------------------------------
    auto* resultBlock = new QVBoxLayout;
    resultBlock->setSpacing(6);
    resultSectionLabel_ = createSectionLabel({});
    resultBlock->addWidget(resultSectionLabel_);

    auto* resultCard = createCard();
    auto* resultCardLayout = new QVBoxLayout(resultCard);
    resultCardLayout->setContentsMargins(12, 10, 12, 10);
    resultCardLayout->setSpacing(8);

    auto* kpiRow = new QHBoxLayout;
    kpiRow->setContentsMargins(0, 0, 0, 0);
    kpiRow->setSpacing(8);

    auto* okTile = new QFrame(resultCard);
    okTile->setObjectName("kpiTileOk");
    auto* okLayout = new QVBoxLayout(okTile);
    okLayout->setContentsMargins(10, 6, 10, 6);
    okLayout->setSpacing(2);
    okCaption_ = new QLabel(okTile);
    okCaption_->setObjectName("kpiCaptionOk");
    okCountLabel_ = new QLabel(okTile);
    okCountLabel_->setObjectName("kpiValueOk");
    okLayout->addWidget(okCaption_);
    okLayout->addWidget(okCountLabel_);

    auto* ngTile = new QFrame(resultCard);
    ngTile->setObjectName("kpiTileNg");
    auto* ngLayout = new QVBoxLayout(ngTile);
    ngLayout->setContentsMargins(10, 6, 10, 6);
    ngLayout->setSpacing(2);
    ngCaption_ = new QLabel(ngTile);
    ngCaption_->setObjectName("kpiCaptionNg");
    ngCountLabel_ = new QLabel(ngTile);
    ngCountLabel_->setObjectName("kpiValueNg");
    ngLayout->addWidget(ngCaption_);
    ngLayout->addWidget(ngCountLabel_);

    kpiRow->addWidget(okTile, 1);
    kpiRow->addWidget(ngTile, 1);
    resultCardLayout->addLayout(kpiRow);
    resultCardLayout->addWidget(createHairline());

    yieldCaption_ = createKeyLabel();
    yieldLabel_ = createValueLabel();
    yieldLabel_->setObjectName("infoHighlightValue");
    auto* yieldRow = new QVBoxLayout;
    yieldRow->setContentsMargins(0, 0, 0, 0);
    addKeyValueRow(yieldRow, yieldCaption_, yieldLabel_);
    resultCardLayout->addLayout(yieldRow);

    resultBlock->addWidget(resultCard);
    layout->addLayout(resultBlock);

    // ------------------------------------------------------------------
    // 3. OEE (2x2 Grid)
    // ------------------------------------------------------------------
    auto* oeeBlock = new QVBoxLayout;
    oeeBlock->setSpacing(6);
    oeeSectionLabel_ = createSectionLabel({});
    oeeBlock->addWidget(oeeSectionLabel_);

    auto* oeeCard = createCard();
    auto* oeeGrid = new QGridLayout(oeeCard);
    oeeGrid->setContentsMargins(10, 10, 10, 10);
    oeeGrid->setSpacing(8);
    oeeGrid->setColumnStretch(0, 1);
    oeeGrid->setColumnStretch(1, 1);

    auto makeOeeTile = [this, oeeCard](QLabel*& captionOut, QLabel*& valueOut, bool highlight = false) {
        auto* tile = new QFrame(oeeCard);
        tile->setObjectName(highlight ? "oeeTileTotal" : "oeeTile");
        auto* v = new QVBoxLayout(tile);
        v->setContentsMargins(10, 6, 10, 6);
        v->setSpacing(2);
        captionOut = new QLabel(tile);
        captionOut->setObjectName("oeeCaption");
        valueOut = createOeeValueLabel();
        v->addWidget(captionOut);
        v->addWidget(valueOut);
        return tile;
        };

    oeeGrid->addWidget(makeOeeTile(oeeALabelCaption_, oeeALabel_), 0, 0);
    oeeGrid->addWidget(makeOeeTile(oeePLabelCaption_, oeePLabel_), 0, 1);
    oeeGrid->addWidget(makeOeeTile(oeeQLabelCaption_, oeeQLabel_), 1, 0);
    oeeGrid->addWidget(makeOeeTile(oeeTotalLabelCaption_, oeeTotalLabel_, true), 1, 1);

    oeeBlock->addWidget(oeeCard);
    layout->addLayout(oeeBlock);

    // ------------------------------------------------------------------
    // 4. CYCLE TIME
    // ------------------------------------------------------------------
    auto* cycleBlock = new QVBoxLayout;
    cycleBlock->setSpacing(6);
    cycleSectionLabel_ = createSectionLabel({});
    cycleBlock->addWidget(cycleSectionLabel_);

    auto* cycleCard = createCard();
    auto* cycleCardLayout = new QVBoxLayout(cycleCard);
    cycleCardLayout->setContentsMargins(12, 10, 12, 10);
    cycleCardLayout->setSpacing(0);
    cycleTimeCaption_ = createKeyLabel();
    cycleTimeLabel_ = createValueLabel();
    cycleTimeLabel_->setObjectName("infoHighlightValue");
    addKeyValueRow(cycleCardLayout, cycleTimeCaption_, cycleTimeLabel_);

    cycleBlock->addWidget(cycleCard);
    layout->addLayout(cycleBlock);

    layout->addStretch(1);

    retranslate();
}

void InfoPanel::setProductName(const QString& name) {
    productName_ = name;
    renderValues();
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

void InfoPanel::setCycleTimeMs(int lastMs, double averageMs, int samples) {
    cycleMs_ = lastMs;
    cycleAvgMs_ = averageMs;
    cycleSamples_ = samples;
    renderValues();
}

void InfoPanel::setProductTypes(const QStringList& names, const QString& selected) {
    if (!productTypeCombo_) return;
    const QSignalBlocker block(productTypeCombo_);
    productTypeCombo_->clear();
    productTypeCombo_->addItems(names);
    if (!names.isEmpty()) {
        int idx = names.indexOf(selected);
        if (idx < 0) idx = 0;
        productTypeCombo_->setCurrentIndex(idx);
    }
}

QString InfoPanel::currentProductType() const {
    if (!productTypeCombo_ || productTypeCombo_->count() == 0) return QString();
    return productTypeCombo_->currentText();
}

void InfoPanel::retranslate() {
    auto& lm = LanguageManager::instance();

    productSectionLabel_->setText(lm.text("panel.product"));
    productTypeLabel_->setText(lm.text("panel.product_type"));
    productNameCaption_->setText(lm.text("panel.product_name"));
    fccIdCaption_->setText(lm.text("panel.fcc_id"));
    serialIdCaption_->setText(lm.text("panel.serial_id"));
    lotCountCaption_->setText(lm.text("panel.lot_count"));

    resultSectionLabel_->setText(lm.text("panel.result"));
    okCaption_->setText(lm.text("panel.ok_count"));
    ngCaption_->setText(lm.text("panel.ng_count"));
    yieldCaption_->setText(lm.text("panel.yield"));

    oeeSectionLabel_->setText(lm.text("panel.oee"));
    oeeALabelCaption_->setText(lm.text("panel.availability"));
    oeePLabelCaption_->setText(lm.text("panel.performance"));
    oeeQLabelCaption_->setText(lm.text("panel.quality"));
    oeeTotalLabelCaption_->setText(lm.text("panel.oee_total"));

    cycleSectionLabel_->setText(lm.text("panel.cycle"));
    cycleTimeCaption_->setText(lm.text("panel.cycle_time"));

    renderValues();
}

void InfoPanel::renderValues() {
    auto& lm = LanguageManager::instance();

    productNameLabel_->setText(productName_.isEmpty() ? QStringLiteral("---") : productName_);
    fccIdLabel_->setText(fccId_.isEmpty() ? QStringLiteral("---") : fccId_);
    serialIdLabel_->setText(serialId_.isEmpty() ? QStringLiteral("---") : serialId_);
    lotCountLabel_->setText(QString::number(lotCount_));

    okCountLabel_->setText(QString::number(okCount_));
    ngCountLabel_->setText(QString::number(ngCount_));
    yieldLabel_->setText(QStringLiteral("%1%").arg(yield_, 0, 'f', 1));

    // "last / average ms" over the rolling window; dashes before the first run.
    if (cycleSamples_ > 0) {
        cycleTimeLabel_->setText(QStringLiteral("%1 / %2 %3")
            .arg(cycleMs_)
            .arg(qRound(cycleAvgMs_))
            .arg(lm.text("unit.ms")));
    } else {
        cycleTimeLabel_->setText(QStringLiteral("---"));
    }

    oeeALabel_->setText(QStringLiteral("%1%").arg(oeeAvail_, 0, 'f', 1));
    oeePLabel_->setText(QStringLiteral("%1%").arg(oeePerf_, 0, 'f', 1));
    oeeQLabel_->setText(QStringLiteral("%1%").arg(oeeQual_, 0, 'f', 1));
    oeeTotalLabel_->setText(QStringLiteral("%1%").arg(oeeTotal_, 0, 'f', 1));
}

QFrame* InfoPanel::createCard() {
    auto* card = new QFrame(this);
    card->setObjectName("infoCard");
    return card;
}

QFrame* InfoPanel::createHairline() {
    auto* line = new QFrame(this);
    line->setObjectName("infoHairline");
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Plain);
    return line;
}

QLabel* InfoPanel::createSectionLabel(const QString& text) {
    auto* label = new QLabel(text, this);
    label->setObjectName("infoSectionTitle");
    return label;
}

QLabel* InfoPanel::createKeyLabel() {
    auto* label = new QLabel(this);
    label->setObjectName("infoKeyLabel");
    return label;
}

QLabel* InfoPanel::createValueLabel(bool selectable) {
    auto* label = new QLabel(this);
    label->setObjectName("infoValueLabel");
    label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    label->setWordWrap(true);
    if (selectable) {
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    }
    return label;
}

QLabel* InfoPanel::createOeeValueLabel() {
    auto* label = new QLabel(QStringLiteral("--"), this);
    label->setObjectName("oeeValue");
    return label;
}

void InfoPanel::addKeyValueRow(QVBoxLayout* cardLayout, QLabel* keyLabel, QLabel* valueLabel) {
    auto* row = new QHBoxLayout;
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(8);
    row->addWidget(keyLabel, 0, Qt::AlignTop);
    row->addWidget(valueLabel, 1);
    cardLayout->addLayout(row);
}