#include "BoundedPage.h"

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QScrollArea>
#include <QSpinBox>
#include <QSplitter>
#include <QTableWidget>
#include <QVBoxLayout>

#include <functional>

#include "AppLogger.h"
#include "LanguageManager.h"
#include "Recipe.h"
#include "widgets/Toast.h"

namespace {

    enum Column {
        ColName = 0,
        ColType,
        ColX,
        ColY,
        ColW,
        ColH,
        ColOn,
    };

    // Row order of the "Field detail" form. updateDetailVisibility() refers to
    // these by name so adding a row never silently shifts another row's rule.
    enum DetailRow {
        RowType = 0,
        RowPsm,
        RowInvert,
        RowWhitelist,
        RowExpected,
        RowTemplate,
        RowThreshold,
        RowExpectedLines,
        RowFormat,
        RowAmbiguousFix,
        RowIgnorePunct,
        RowMinMargin,
        RowMinInk,
        RowRefInkRatio,
        RowRefInkWidth,
        RowFaintInkFactor,
        RowMaxShift,
    };

    // Rows that describe a "text" (OCR) field, rows that describe a "logo" field,
    // and rows that describe both. kSharedRows is applied after the other two so a
    // shared row is not hidden by a type whose list does not mention it.
    constexpr DetailRow kTextRows[] = {
        RowPsm,
        RowInvert,
        RowWhitelist,
        RowExpected,
        RowExpectedLines,
        RowFormat,
        RowAmbiguousFix,
        RowIgnorePunct,
        RowMinMargin,
        RowMinInk,
        RowRefInkRatio,
        RowRefInkWidth,
        RowFaintInkFactor,
    };

    constexpr DetailRow kLogoRows[] = {
        RowTemplate,
        RowThreshold,
        RowMaxShift,
    };

    constexpr DetailRow kSharedRows[] = {
        RowMinInk,
    };

    constexpr int kExpectedLinesHeight = 72; // ~3 lines of the default font

    constexpr int kMinSide = 32;         // smallest accepted ROI width/height
    constexpr int kFallbackWidth = 5472; // same default CameraConfig uses
    constexpr int kFallbackHeight = 3648;

    QString sizeText(const QSize& size) {
        return QStringLiteral("%1 x %2").arg(size.width()).arg(size.height());
    }

    // Small "..." glyph used as a trailing action inside the template line edit.
    QIcon ellipsisIcon() {
        QPixmap pixmap(16, 16);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(71, 85, 105));
        for (int i = 0; i < 3; ++i) {
            painter.drawEllipse(QPointF(4 + i * 4, 8), 1.4, 1.4);
        }
        painter.end();
        return QIcon(pixmap);
    }

    QFrame* makeVDivider(QWidget* parent) {
        auto* line = new QFrame(parent);
        line->setObjectName("boundedVDivider");
        line->setFixedSize(1, 22);
        return line;
    }

    bool rectInsideFrame(const QRect& rect, const QSize& frame) {
        return rect.width() > 0 && rect.height() > 0
            && rect.x() >= 0 && rect.y() >= 0
            && rect.x() + rect.width() <= frame.width()
            && rect.y() + rect.height() <= frame.height();
    }

    // Rewrites only the "productName" field of a recipe file, keeping every other
    // key untouched. Used when a product is renamed: the file moves, its content
    // keeps describing the same recipe.
    void rewriteRecipeProductName(const QString& path, const QString& productName) {
        QFile in(path);
        if (!in.open(QIODevice::ReadOnly)) return;
        QJsonParseError pe{};
        const QJsonDocument doc = QJsonDocument::fromJson(in.readAll(), &pe);
        in.close();
        if (pe.error != QJsonParseError::NoError || !doc.isObject()) return;
        QJsonObject obj = doc.object();
        obj.insert(QStringLiteral("productName"), productName);
        QSaveFile out(path);
        if (!out.open(QIODevice::WriteOnly)) return;
        out.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
        out.commit();
    }

    // Small modal dialog for "New product" / "Rename product". errorFor() returns
    // an empty string when the typed name is acceptable, otherwise the message
    // shown inline. Returns the accepted name or an empty string when cancelled.
    QString askProductName(QWidget* parent, const QString& title, const QString& hint,
                           const QString& initial,
                           const std::function<QString(const QString&)>& errorFor) {
        auto& lm = LanguageManager::instance();

        QDialog dlg(parent);
        dlg.setObjectName("productNameDialog");
        dlg.setModal(true);
        dlg.setMinimumWidth(400);
        dlg.setWindowTitle(title);

        auto* layout = new QVBoxLayout(&dlg);
        layout->setContentsMargins(20, 18, 20, 16);
        layout->setSpacing(10);

        auto* titleLabel = new QLabel(title, &dlg);
        titleLabel->setObjectName("productDialogTitle");
        layout->addWidget(titleLabel);

        auto* hintLabel = new QLabel(hint, &dlg);
        hintLabel->setObjectName("productDialogHint");
        hintLabel->setWordWrap(true);
        layout->addWidget(hintLabel);

        auto* edit = new QLineEdit(&dlg);
        edit->setObjectName("productDialogEdit");
        edit->setText(initial);
        edit->selectAll();
        layout->addWidget(edit);

        auto* errorLabel = new QLabel(&dlg);
        errorLabel->setObjectName("productDialogError");
        errorLabel->setWordWrap(true);
        errorLabel->setVisible(false);
        layout->addWidget(errorLabel);

        auto* buttonRow = new QHBoxLayout();
        buttonRow->addStretch(1);
        auto* cancelButton = new QPushButton(lm.text("bounded.dialog_cancel"), &dlg);
        cancelButton->setObjectName("productDialogCancel");
        auto* okButton = new QPushButton(lm.text("bounded.dialog_ok"), &dlg);
        okButton->setObjectName("productDialogOk");
        okButton->setDefault(true);
        buttonRow->addWidget(cancelButton);
        buttonRow->addWidget(okButton);
        layout->addLayout(buttonRow);

        auto tryAccept = [&]() {
            const QString name = edit->text().trimmed();
            const QString err = errorFor(name);
            if (!err.isEmpty()) {
                errorLabel->setText(err);
                errorLabel->setVisible(true);
                edit->setFocus();
                return;
            }
            dlg.accept();
        };
        QObject::connect(okButton, &QPushButton::clicked, &dlg, tryAccept);
        QObject::connect(cancelButton, &QPushButton::clicked, &dlg, &QDialog::reject);
        QObject::connect(edit, &QLineEdit::returnPressed, &dlg, tryAccept);
        QObject::connect(edit, &QLineEdit::textChanged, &dlg, [errorLabel](const QString&) {
            errorLabel->setVisible(false);
        });

        if (dlg.exec() != QDialog::Accepted) return {};
        return edit->text().trimmed();
    }

}  // namespace

BoundedPage::BoundedPage(QWidget* parent)
    : QFrame(parent) {
    setObjectName("pageFrame");
    setProperty("role", "bounded");

    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(12);
    layout->setContentsMargins(20, 18, 20, 18);

    // (1) Top bar card: product selector, size chips, main overlay toggle, reload/save
    auto* topBar = new QFrame(this);
    topBar->setObjectName("boundedTopBar");
    auto* topRow = new QHBoxLayout(topBar);
    topRow->setContentsMargins(14, 10, 14, 10);
    topRow->setSpacing(10);

    productCaption_ = new QLabel(topBar);
    productCaption_->setObjectName("fieldCaption");
    productCombo_ = new QComboBox(topBar);
    productCombo_->setMinimumWidth(190);
    topRow->addWidget(productCaption_);
    topRow->addWidget(productCombo_);

    // Product lifecycle actions live right next to the selector they act on.
    newProductButton_ = new QPushButton(topBar);
    newProductButton_->setObjectName("newProductButton");
    renameProductButton_ = new QPushButton(topBar);
    renameProductButton_->setObjectName("renameProductButton");
    deleteProductButton_ = new QPushButton(topBar);
    deleteProductButton_->setObjectName("deleteProductButton");
    topRow->addWidget(newProductButton_);
    topRow->addWidget(renameProductButton_);
    topRow->addWidget(deleteProductButton_);

    topRow->addWidget(makeVDivider(topBar));

    auto* frameChip = new QFrame(topBar);
    frameChip->setObjectName("metricChip");
    auto* frameChipLayout = new QHBoxLayout(frameChip);
    frameChipLayout->setContentsMargins(10, 5, 10, 5);
    frameChipLayout->setSpacing(6);
    frameCaption_ = new QLabel(frameChip);
    frameCaption_->setObjectName("metricCaption");
    frameLabel_ = new QLabel(frameChip);
    frameLabel_->setObjectName("metricValue");
    frameChipLayout->addWidget(frameCaption_);
    frameChipLayout->addWidget(frameLabel_);
    topRow->addWidget(frameChip);

    auto* recipeChip = new QFrame(topBar);
    recipeChip->setObjectName("metricChip");
    auto* recipeChipLayout = new QHBoxLayout(recipeChip);
    recipeChipLayout->setContentsMargins(10, 5, 10, 5);
    recipeChipLayout->setSpacing(6);
    recipeSizeCaption_ = new QLabel(recipeChip);
    recipeSizeCaption_->setObjectName("metricCaption");
    recipeSizeLabel_ = new QLabel(recipeChip);
    recipeSizeLabel_->setObjectName("metricValue");
    recipeChipLayout->addWidget(recipeSizeCaption_);
    recipeChipLayout->addWidget(recipeSizeLabel_);
    topRow->addWidget(recipeChip);

    topRow->addStretch(1);

    showOnMainCheck_ = new QCheckBox(topBar);
    showOnMainCheck_->setObjectName("boundedCheck");
    showOnMainCheck_->setChecked(false);
    topRow->addWidget(showOnMainCheck_);

    topRow->addWidget(makeVDivider(topBar));

    reloadButton_ = new QPushButton(topBar);
    reloadButton_->setObjectName("reloadRecipeButton");
    saveButton_ = new QPushButton(topBar);
    saveButton_->setObjectName("saveRecipeButton");
    topRow->addWidget(reloadButton_);
    topRow->addWidget(saveButton_);

    layout->addWidget(topBar);

    // (2) Frame-size mismatch warning banner
    mismatchBanner_ = new QLabel(this);
    mismatchBanner_->setObjectName("warningBanner");
    mismatchBanner_->setWordWrap(true);
    mismatchBanner_->setVisible(false);
    layout->addWidget(mismatchBanner_);

    // (3) Left card: ROI field table + list actions
    fieldsCard_ = new QFrame(this);
    fieldsCard_->setObjectName("boundedCard");
    fieldsCard_->setMinimumWidth(460);
    auto* fieldsCardLayout = new QVBoxLayout(fieldsCard_);
    fieldsCardLayout->setContentsMargins(1, 1, 1, 1);
    fieldsCardLayout->setSpacing(0);

    auto* fieldsHeader = new QFrame(fieldsCard_);
    fieldsHeader->setObjectName("cardHeader");
    auto* fieldsHeaderLayout = new QHBoxLayout(fieldsHeader);
    fieldsHeaderLayout->setContentsMargins(14, 10, 14, 10);
    fieldsHeaderLayout->setSpacing(8);
    fieldsTitle_ = new QLabel(fieldsHeader);
    fieldsTitle_->setObjectName("cardTitle");
    fieldsCountBadge_ = new QLabel(QStringLiteral("0"), fieldsHeader);
    fieldsCountBadge_->setObjectName("fieldsCountBadge");
    fieldsHeaderLayout->addWidget(fieldsTitle_);
    fieldsHeaderLayout->addWidget(fieldsCountBadge_);
    fieldsHeaderLayout->addStretch(1);
    fieldsCardLayout->addWidget(fieldsHeader);

    table_ = new QTableWidget(fieldsCard_);
    table_->setObjectName("boundedTable");
    table_->setColumnCount(7);
    table_->setFrameShape(QFrame::NoFrame);
    table_->setAlternatingRowColors(true);
    table_->setShowGrid(false);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed
        | QAbstractItemView::SelectedClicked);
    table_->verticalHeader()->setVisible(false);
    table_->verticalHeader()->setDefaultSectionSize(36);
    table_->setMinimumWidth(420);
    {
        auto* header = table_->horizontalHeader();
        header->setStretchLastSection(false);
        header->setHighlightSections(false);
        header->setFixedHeight(34);
        header->setSectionResizeMode(ColName, QHeaderView::Stretch);
        for (int col : {ColType, ColX, ColY, ColW, ColH, ColOn}) {
            header->setSectionResizeMode(col, QHeaderView::Fixed);
        }
        table_->setColumnWidth(ColType, 74);
        for (int col : {ColX, ColY, ColW, ColH}) table_->setColumnWidth(col, 74);
        table_->setColumnWidth(ColOn, 48);
    }
    fieldsCardLayout->addWidget(table_, 1);

    auto* fieldsFooter = new QFrame(fieldsCard_);
    fieldsFooter->setObjectName("cardFooter");
    auto* listRow = new QHBoxLayout(fieldsFooter);
    listRow->setContentsMargins(12, 9, 12, 9);
    listRow->setSpacing(8);
    addButton_ = new QPushButton(fieldsFooter);
    addButton_->setObjectName("addFieldButton");
    duplicateButton_ = new QPushButton(fieldsFooter);
    duplicateButton_->setObjectName("duplicateFieldButton");
    removeButton_ = new QPushButton(fieldsFooter);
    removeButton_->setObjectName("removeFieldButton");
    listRow->addWidget(addButton_);
    listRow->addWidget(duplicateButton_);
    listRow->addStretch(1);
    listRow->addWidget(removeButton_);
    fieldsCardLayout->addWidget(fieldsFooter);

    // (4) Right card: properties of the selected field
    detailCard_ = new QFrame(this);
    detailCard_->setObjectName("boundedCard");
    detailCard_->setMinimumWidth(340);
    auto* detailCardLayout = new QVBoxLayout(detailCard_);
    detailCardLayout->setContentsMargins(1, 1, 1, 1);
    detailCardLayout->setSpacing(0);

    auto* detailHeader = new QFrame(detailCard_);
    detailHeader->setObjectName("cardHeader");
    auto* detailHeaderLayout = new QHBoxLayout(detailHeader);
    detailHeaderLayout->setContentsMargins(14, 10, 14, 10);
    detailHeaderLayout->setSpacing(8);
    detailTitle_ = new QLabel(detailHeader);
    detailTitle_->setObjectName("cardTitle");
    detailFieldBadge_ = new QLabel(detailHeader);
    detailFieldBadge_->setObjectName("detailFieldBadge");
    detailFieldBadge_->setVisible(false);
    detailHeaderLayout->addWidget(detailTitle_);
    detailHeaderLayout->addStretch(1);
    detailHeaderLayout->addWidget(detailFieldBadge_);
    detailCardLayout->addWidget(detailHeader);

    // The form is taller than the page once every rule key has a row, so it lives
    // in a scroll area; the detail card itself keeps its fixed width.
    detailScroll_ = new QScrollArea(detailCard_);
    detailScroll_->setWidgetResizable(true);
    detailScroll_->setFrameShape(QFrame::NoFrame);
    detailScroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    detailScroll_->viewport()->setAutoFillBackground(false);

    detailBody_ = new QWidget(detailScroll_);
    detailBody_->setObjectName("detailBody");
    detailBody_->setAutoFillBackground(false);
    auto* detailLayout = new QFormLayout(detailBody_);
    detailLayout->setContentsMargins(16, 16, 16, 16);
    detailLayout->setHorizontalSpacing(14);
    detailLayout->setVerticalSpacing(12);
    detailLayout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    detailLayout->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    detailForm_ = detailLayout;

    typeCaption_ = new QLabel(detailBody_);
    typeCaption_->setObjectName("fieldCaption");
    typeCombo_ = new QComboBox(detailBody_);
    typeCombo_->addItem(QStringLiteral("text"), QStringLiteral("text"));
    typeCombo_->addItem(QStringLiteral("logo"), QStringLiteral("logo"));
    detailLayout->addRow(typeCaption_, typeCombo_);

    psmCaption_ = new QLabel(detailBody_);
    psmCaption_->setObjectName("fieldCaption");
    psmSpin_ = new QSpinBox(detailBody_);
    psmSpin_->setRange(6, 13);
    psmSpin_->setValue(7);
    detailLayout->addRow(psmCaption_, psmSpin_);

    invertCheck_ = new QCheckBox(detailBody_);
    invertCheck_->setObjectName("boundedCheck");
    detailLayout->addRow(QString(), invertCheck_);

    whitelistCaption_ = new QLabel(detailBody_);
    whitelistCaption_->setObjectName("fieldCaption");
    whitelistEdit_ = new QLineEdit(detailBody_);
    detailLayout->addRow(whitelistCaption_, whitelistEdit_);

    expectedCaption_ = new QLabel(detailBody_);
    expectedCaption_->setObjectName("fieldCaption");
    expectedEdit_ = new QLineEdit(detailBody_);
    detailLayout->addRow(expectedCaption_, expectedEdit_);

    templateCaption_ = new QLabel(detailBody_);
    templateCaption_->setObjectName("fieldCaption");
    templateEdit_ = new QLineEdit(detailBody_);
    browseAction_ = templateEdit_->addAction(ellipsisIcon(), QLineEdit::TrailingPosition);
    detailLayout->addRow(templateCaption_, templateEdit_);

    thresholdCaption_ = new QLabel(detailBody_);
    thresholdCaption_->setObjectName("fieldCaption");
    thresholdSpin_ = new QDoubleSpinBox(detailBody_);
    thresholdSpin_->setRange(0.0, 1.0);
    thresholdSpin_->setSingleStep(0.01);
    thresholdSpin_->setDecimals(2);
    thresholdSpin_->setValue(0.85);
    detailLayout->addRow(thresholdCaption_, thresholdSpin_);

    // expectedText: one expected line per row, so the whole contract is visible.
    expectedLinesCaption_ = new QLabel(detailBody_);
    expectedLinesCaption_->setObjectName("fieldCaption");
    expectedLinesEdit_ = new QPlainTextEdit(detailBody_);
    expectedLinesEdit_->setFixedHeight(kExpectedLinesHeight);
    detailLayout->addRow(expectedLinesCaption_, expectedLinesEdit_);

    formatCaption_ = new QLabel(detailBody_);
    formatCaption_->setObjectName("fieldCaption");
    formatEdit_ = new QLineEdit(detailBody_);
    detailLayout->addRow(formatCaption_, formatEdit_);

    ambiguousFixCheck_ = new QCheckBox(detailBody_);
    ambiguousFixCheck_->setObjectName("boundedCheck");
    detailLayout->addRow(QString(), ambiguousFixCheck_);

    ignorePunctCheck_ = new QCheckBox(detailBody_);
    ignorePunctCheck_->setObjectName("boundedCheck");
    detailLayout->addRow(QString(), ignorePunctCheck_);

    minMarginCaption_ = new QLabel(detailBody_);
    minMarginCaption_->setObjectName("fieldCaption");
    minMarginSpin_ = new QSpinBox(detailBody_);
    minMarginSpin_->setRange(0, 2000);
    detailLayout->addRow(minMarginCaption_, minMarginSpin_);

    minInkCaption_ = new QLabel(detailBody_);
    minInkCaption_->setObjectName("fieldCaption");
    minInkSpin_ = new QDoubleSpinBox(detailBody_);
    minInkSpin_->setRange(0.0, 1.0);
    minInkSpin_->setSingleStep(0.005);
    minInkSpin_->setDecimals(3);
    detailLayout->addRow(minInkCaption_, minInkSpin_);

    refInkRatioCaption_ = new QLabel(detailBody_);
    refInkRatioCaption_->setObjectName("fieldCaption");
    refInkRatioSpin_ = new QDoubleSpinBox(detailBody_);
    refInkRatioSpin_->setRange(0.0, 1.0);
    refInkRatioSpin_->setSingleStep(0.001);
    refInkRatioSpin_->setDecimals(4);
    detailLayout->addRow(refInkRatioCaption_, refInkRatioSpin_);

    refInkWidthCaption_ = new QLabel(detailBody_);
    refInkWidthCaption_->setObjectName("fieldCaption");
    refInkWidthSpin_ = new QSpinBox(detailBody_);
    refInkWidthSpin_->setRange(0, 20000);
    detailLayout->addRow(refInkWidthCaption_, refInkWidthSpin_);

    faintInkFactorCaption_ = new QLabel(detailBody_);
    faintInkFactorCaption_->setObjectName("fieldCaption");
    faintInkFactorSpin_ = new QDoubleSpinBox(detailBody_);
    faintInkFactorSpin_->setRange(0.0, 1.0);
    faintInkFactorSpin_->setSingleStep(0.05);
    faintInkFactorSpin_->setDecimals(2);
    detailLayout->addRow(faintInkFactorCaption_, faintInkFactorSpin_);

    maxShiftCaption_ = new QLabel(detailBody_);
    maxShiftCaption_->setObjectName("fieldCaption");
    maxShiftSpin_ = new QSpinBox(detailBody_);
    maxShiftSpin_->setRange(0, 2000);
    detailLayout->addRow(maxShiftCaption_, maxShiftSpin_);

    detailScroll_->setWidget(detailBody_);
    detailCardLayout->addWidget(detailScroll_, 1);

    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setObjectName("boundedSplitter");
    splitter->setChildrenCollapsible(false);
    splitter->addWidget(fieldsCard_);
    splitter->addWidget(detailCard_);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);
    splitter->setSizes({ 760, 480 });
    layout->addWidget(splitter, 1);

    // (5) Footer bar: absolute save target path + unsaved pill
    auto* footer = new QFrame(this);
    footer->setObjectName("boundedFooter");
    auto* footerLayout = new QHBoxLayout(footer);
    footerLayout->setContentsMargins(12, 7, 12, 7);
    footerLayout->setSpacing(10);

    writeTargetCaption_ = new QLabel(footer);
    writeTargetCaption_->setObjectName("fieldCaption");
    writeTargetLabel_ = new QLabel(footer);
    writeTargetLabel_->setObjectName("writeTargetPath");
    writeTargetLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    dirtyBadge_ = new QLabel(footer);
    dirtyBadge_->setObjectName("dirtyBadge");
    dirtyBadge_->setVisible(false);

    footerLayout->addWidget(writeTargetCaption_);
    footerLayout->addWidget(writeTargetLabel_, 1);
    footerLayout->addWidget(dirtyBadge_);
    layout->addWidget(footer);

    connect(productCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
        this, &BoundedPage::onProductChanged);
    connect(table_, &QTableWidget::itemChanged, this, &BoundedPage::onTableItemChanged);
    connect(table_, &QTableWidget::itemSelectionChanged, this, &BoundedPage::onTableSelectionChanged);
    connect(saveButton_, &QPushButton::clicked, this, &BoundedPage::onSaveClicked);
    connect(reloadButton_, &QPushButton::clicked, this, &BoundedPage::onReloadClicked);
    connect(newProductButton_, &QPushButton::clicked, this, &BoundedPage::onNewProduct);
    connect(renameProductButton_, &QPushButton::clicked, this, &BoundedPage::onRenameProduct);
    connect(deleteProductButton_, &QPushButton::clicked, this, &BoundedPage::onDeleteProduct);
    connect(addButton_, &QPushButton::clicked, this, &BoundedPage::onAddField);
    connect(removeButton_, &QPushButton::clicked, this, &BoundedPage::onDeleteField);
    connect(duplicateButton_, &QPushButton::clicked, this, &BoundedPage::onDuplicateField);
    connect(browseAction_, &QAction::triggered, this, &BoundedPage::onBrowseTemplate);
    connect(showOnMainCheck_, &QCheckBox::toggled, this, [this](bool) { refreshOverlays(); });

    connect(typeCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
        this, [this](int) {
            applyDetailToRecipe();
            updateDetailVisibility();
        });
    connect(psmSpin_, QOverload<int>::of(&QSpinBox::valueChanged),
        this, [this](int) { applyDetailToRecipe(); });
    connect(invertCheck_, &QCheckBox::toggled, this, [this](bool) { applyDetailToRecipe(); });
    connect(whitelistEdit_, &QLineEdit::textChanged, this, [this](const QString&) { applyDetailToRecipe(); });
    connect(expectedEdit_, &QLineEdit::textChanged, this, [this](const QString&) { applyDetailToRecipe(); });
    connect(templateEdit_, &QLineEdit::textChanged, this, [this](const QString&) { applyDetailToRecipe(); });
    connect(thresholdSpin_, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
        this, [this](double) { applyDetailToRecipe(); });
    connect(expectedLinesEdit_, &QPlainTextEdit::textChanged,
        this, [this]() { applyDetailToRecipe(); });
    connect(formatEdit_, &QLineEdit::textChanged, this, [this](const QString&) { applyDetailToRecipe(); });
    connect(ambiguousFixCheck_, &QCheckBox::toggled, this, [this](bool) { applyDetailToRecipe(); });
    connect(ignorePunctCheck_, &QCheckBox::toggled, this, [this](bool) { applyDetailToRecipe(); });
    connect(minMarginSpin_, QOverload<int>::of(&QSpinBox::valueChanged),
        this, [this](int) { applyDetailToRecipe(); });
    connect(minInkSpin_, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
        this, [this](double) { applyDetailToRecipe(); });
    connect(refInkRatioSpin_, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
        this, [this](double) { applyDetailToRecipe(); });
    connect(refInkWidthSpin_, QOverload<int>::of(&QSpinBox::valueChanged),
        this, [this](int) { applyDetailToRecipe(); });
    connect(faintInkFactorSpin_, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
        this, [this](double) { applyDetailToRecipe(); });
    connect(maxShiftSpin_, QOverload<int>::of(&QSpinBox::valueChanged),
        this, [this](int) { applyDetailToRecipe(); });

    retranslate();
    reloadProducts();
}

void BoundedPage::setFrameSize(const QSize& size, int cropPct) {
    // Called for every incoming frame: only a real size change needs work.
    if (size == frameSize_ && cropPct == frameCropPct_) return;
    frameSize_ = size;
    frameCropPct_ = cropPct;
    if (applyLiveFrameToRecipe()) {
        refreshTable();
        refreshOverlays();
    }
    renderFrameLabels();
}

// Keeps the in-memory recipe in the coordinate space of the live frame. The
// recipe file records the frame it was authored against; when the camera
// delivers another size (centred crop) the ROIs shift by half the size delta so
// the editor, the overlay and Save all speak live-frame pixels. dirty_ is not
// touched: a translation alone is a view normalisation, Save persists it.
bool BoundedPage::applyLiveFrameToRecipe() {
    if (frameSize_.width() <= 0 || frameSize_.height() <= 0) return false;
    if (!recipe_.frameSize.isValid() || recipe_.frameSize == frameSize_) return false;

    const QSize from = recipe_.frameSize;
    QVector<RoiDef> rois = recipe_.rois;
    const QStringList outside = translateRoisToFrame(from, frameSize_, rois);
    const int dx = (frameSize_.width() - from.width()) / 2;
    const int dy = (frameSize_.height() - from.height()) / 2;

    AppLogger::instance().info(
        QStringLiteral("[Bounded] recipe '%1' translated %2x%3 -> live %4x%5 (dx=%6, dy=%7)")
            .arg(currentProduct_)
            .arg(from.width()).arg(from.height())
            .arg(frameSize_.width()).arg(frameSize_.height())
            .arg(dx).arg(dy));
    for (const QString& name : outside) {
        AppLogger::instance().warn(
            QStringLiteral("[Bounded] ROI '%1' is outside the live frame %2x%3 after translation")
                .arg(name).arg(frameSize_.width()).arg(frameSize_.height()));
    }

    recipe_.rois = rois;
    recipe_.frameSize = frameSize_;
    recipe_.frameCropPct = frameCropPct_;
    return true;
}

void BoundedPage::retranslate() {
    auto& lm = LanguageManager::instance();
    productCaption_->setText(lm.text("bounded.product"));
    frameCaption_->setText(lm.text("bounded.frame"));
    recipeSizeCaption_->setText(lm.text("bounded.recipe_size"));
    saveButton_->setText(lm.text("bounded.save"));
    reloadButton_->setText(lm.text("bounded.reload"));
    showOnMainCheck_->setText(lm.text("bounded.show_on_main"));
    newProductButton_->setText(lm.text("bounded.new_product"));
    renameProductButton_->setText(lm.text("bounded.rename_product"));
    deleteProductButton_->setText(lm.text("bounded.delete_product"));
    newProductButton_->setToolTip(lm.text("bounded.new_product"));
    renameProductButton_->setToolTip(lm.text("bounded.rename_product"));
    deleteProductButton_->setToolTip(lm.text("bounded.delete_product"));

    table_->setHorizontalHeaderLabels(QStringList()
        << lm.text("bounded.col_name")
        << lm.text("bounded.col_type")
        << lm.text("bounded.col_x")
        << lm.text("bounded.col_y")
        << lm.text("bounded.col_w")
        << lm.text("bounded.col_h")
        << lm.text("bounded.col_on"));

    for (int col = ColName; col <= ColOn; ++col) {
        if (auto* h = table_->horizontalHeaderItem(col)) {
            h->setTextAlignment(col == ColName ? (Qt::AlignLeft | Qt::AlignVCenter)
                : Qt::AlignCenter);
        }
    }

    fieldsTitle_->setText(lm.text("bounded.fields"));
    detailTitle_->setText(lm.text("bounded.detail"));
    typeCaption_->setText(lm.text("bounded.type"));
    psmCaption_->setText(lm.text("bounded.psm"));
    invertCheck_->setText(lm.text("bounded.invert"));
    whitelistCaption_->setText(lm.text("bounded.whitelist"));
    expectedCaption_->setText(lm.text("bounded.expected"));
    templateCaption_->setText(lm.text("bounded.template"));
    thresholdCaption_->setText(lm.text("bounded.threshold"));
    expectedLinesCaption_->setText(lm.text("bounded.expected_lines"));
    formatCaption_->setText(lm.text("bounded.format"));
    ambiguousFixCheck_->setText(lm.text("bounded.ambiguous_fix"));
    ignorePunctCheck_->setText(lm.text("bounded.ignore_punct"));
    minMarginCaption_->setText(lm.text("bounded.min_margin"));
    minInkCaption_->setText(lm.text("bounded.min_ink"));
    refInkRatioCaption_->setText(lm.text("bounded.ref_ink_ratio"));
    refInkWidthCaption_->setText(lm.text("bounded.ref_ink_width"));
    faintInkFactorCaption_->setText(lm.text("bounded.faint_ink_factor"));
    maxShiftCaption_->setText(lm.text("bounded.max_shift"));
    browseAction_->setToolTip(lm.text("bounded.template"));

    addButton_->setText(lm.text("bounded.add"));
    removeButton_->setText(lm.text("bounded.remove"));
    duplicateButton_->setText(lm.text("bounded.duplicate"));

    writeTargetCaption_->setText(lm.text("bounded.write_target"));
    dirtyBadge_->setText(lm.text("bounded.unsaved"));

    renderFrameLabels();
    renderWriteTarget();
}

void BoundedPage::reloadProducts() {
    QString err;
    const QStringList products = Recipe::listAvailableProducts(&err);
    if (products.isEmpty()) {
        AppLogger::instance().warn(QStringLiteral("[Bounded] no products available: %1").arg(err));
    }

    loadingProducts_ = true;
    productCombo_->clear();
    productCombo_->addItems(products);
    int index = productCombo_->findText(currentProduct_);
    if (index < 0 && productCombo_->count() > 0) index = 0;
    if (index >= 0) productCombo_->setCurrentIndex(index);
    loadingProducts_ = false;

    onProductChanged(productCombo_->currentIndex());
}

void BoundedPage::onProductChanged(int index) {
    if (loadingProducts_) return;

    if (dirty_ && !confirmDiscard()) {
        loadingProducts_ = true;
        const int previous = productCombo_->findText(currentProduct_);
        productCombo_->setCurrentIndex(previous >= 0 ? previous : 0);
        loadingProducts_ = false;
        return;
    }

    currentProduct_ = (index >= 0) ? productCombo_->itemText(index) : QString();
    loadRecipe(currentProduct_);
}

void BoundedPage::loadRecipe(const QString& product) {
    if (product.isEmpty()) {
        recipe_ = Recipe();
    }
    else {
        const QString path = recipePathFor(product);
        QString err;
        recipe_ = Recipe::loadFromJson(path, &err);
        if (!err.isEmpty()) {
            AppLogger::instance().warn(QStringLiteral("[Bounded] cannot load %1: %2").arg(path, err));
            Toast::showMessage(this, err, Toast::Severity::Warning, 4000);
        }
    }

    dirty_ = false;
    applyLiveFrameToRecipe();
    refreshTable();
    renderFrameLabels();
    renderWriteTarget();
    refreshOverlays();
}

void BoundedPage::refreshTable() {
    const int previousRow = table_->currentRow();
    const QFont monoFont(QStringLiteral("Consolas"));

    updatingTable_ = true;
    table_->clearContents();
    table_->setRowCount(recipe_.rois.size());
    for (int row = 0; row < recipe_.rois.size(); ++row) {
        const RoiDef& rd = recipe_.rois.at(row);
        for (int column = ColName; column <= ColOn; ++column) {
            auto* item = new QTableWidgetItem;
            if (column == ColOn) {
                item->setFlags((item->flags() & ~Qt::ItemIsEditable) | Qt::ItemIsUserCheckable);
                item->setCheckState(rd.enabled ? Qt::Checked : Qt::Unchecked);
            }
            else {
                item->setText(cellText(rd, column));
                if (column == ColName) {
                    item->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
                }
                else {
                    item->setTextAlignment(Qt::AlignCenter);
                    if (column == ColType) {
                        item->setFlags(item->flags() & ~Qt::ItemIsEditable);
                    }
                    else {
                        item->setFont(monoFont);
                    }
                }
            }
            table_->setItem(row, column, item);
        }
    }
    updatingTable_ = false;

    fieldsCountBadge_->setText(QString::number(recipe_.rois.size()));

    if (previousRow >= 0 && previousRow < recipe_.rois.size()) {
        table_->setCurrentCell(previousRow, ColName);
    }
    else if (!recipe_.rois.isEmpty()) {
        table_->setCurrentCell(0, ColName);
    }
    loadDetailFromRecipe();
}

QString BoundedPage::cellText(const RoiDef& rd, int column) const {
    switch (column) {
    case ColName: return rd.name;
    case ColType: return rd.type;
    case ColX:    return QString::number(rd.roi.x());
    case ColY:    return QString::number(rd.roi.y());
    case ColW:    return QString::number(rd.roi.width());
    case ColH:    return QString::number(rd.roi.height());
    default:      return {};
    }
}

void BoundedPage::onTableItemChanged(QTableWidgetItem* item) {
    if (updatingTable_ || !item) return;
    const int row = item->row();
    const int column = item->column();
    if (row < 0 || row >= recipe_.rois.size()) return;
    if (column < ColName || column > ColOn) return;

    RoiDef& rd = recipe_.rois[row];

    if (column == ColOn) {
        rd.enabled = (item->checkState() == Qt::Checked);
    }
    else if (column == ColName) {
        const QString name = item->text().trimmed();
        const QRegularExpression namePattern(QStringLiteral("^[a-z0-9_]+$"));
        if (!namePattern.match(name).hasMatch()) {
            notifyInvalid(item->text());
            revertCell(item, row, column);
            return;
        }
        bool duplicate = false;
        for (int other = 0; other < recipe_.rois.size(); ++other) {
            if (other != row && recipe_.rois.at(other).name == name) {
                duplicate = true;
                break;
            }
        }
        if (duplicate) {
            notifyInvalid(name);
            revertCell(item, row, column);
            return;
        }
        rd.name = name;
    }
    else {
        bool ok = false;
        const int value = item->text().toInt(&ok);
        const QSize frameSize = effectiveFrameSize();
        QRect rect = rd.roi;
        if (ok) {
            switch (column) {
            case ColX: rect.moveLeft(value); break;
            case ColY: rect.moveTop(value); break;
            case ColW: rect.setWidth(value); break;
            case ColH: rect.setHeight(value); break;
            default: break;
            }
            ok = rect.x() >= 0 && rect.y() >= 0
                && rect.width() >= kMinSide && rect.height() >= kMinSide
                && rect.x() + rect.width() <= frameSize.width()
                && rect.y() + rect.height() <= frameSize.height();
        }
        if (!ok) {
            notifyInvalid(item->text());
            revertCell(item, row, column);
            return;
        }
        rd.roi = rect;
    }

    // Normalise the cell text (e.g. a trimmed name) now that the value is accepted.
    const QString canonical = cellText(rd, column);
    if (column != ColOn && canonical != item->text()) {
        updatingTable_ = true;
        item->setText(canonical);
        updatingTable_ = false;
    }

    dirty_ = true;
    renderWriteTarget();
    refreshOverlays();
    loadDetailFromRecipe();
}

void BoundedPage::revertCell(QTableWidgetItem* item, int row, int column) {
    if (row < 0 || row >= recipe_.rois.size()) return;
    updatingTable_ = true;
    if (column == ColOn) {
        item->setCheckState(recipe_.rois.at(row).enabled ? Qt::Checked : Qt::Unchecked);
    }
    else {
        item->setText(cellText(recipe_.rois.at(row), column));
    }
    updatingTable_ = false;
}

void BoundedPage::notifyInvalid(const QString& detail) {
    auto& lm = LanguageManager::instance();
    const QString text = lm.text("bounded.invalid_value").arg(detail);
    AppLogger::instance().warn(QStringLiteral("[Bounded] %1").arg(text));
    Toast::showMessage(this, text, Toast::Severity::Warning, 3000);
}

void BoundedPage::onTableSelectionChanged() {
    if (updatingTable_) return;
    loadDetailFromRecipe();
}

void BoundedPage::loadDetailFromRecipe() {
    const int row = table_->currentRow();
    const bool hasSelection = (row >= 0 && row < recipe_.rois.size());

    detailBody_->setEnabled(hasSelection);
    removeButton_->setEnabled(hasSelection);
    duplicateButton_->setEnabled(hasSelection);

    updatingDetail_ = true;
    if (hasSelection) {
        const RoiDef& rd = recipe_.rois.at(row);
        detailFieldBadge_->setText(rd.name);
        detailFieldBadge_->setVisible(true);

        int typeIndex = typeCombo_->findData(rd.type);
        if (typeIndex < 0) typeIndex = 0;
        typeCombo_->setCurrentIndex(typeIndex);
        psmSpin_->setValue(rd.psm);
        invertCheck_->setChecked(rd.invert);
        whitelistEdit_->setText(rd.whitelist);
        expectedEdit_->setText(rd.expected);
        templateEdit_->setText(rd.templatePath);
        thresholdSpin_->setValue(rd.matchThreshold);
        expectedLinesEdit_->setPlainText(rd.expectedText.join(QLatin1Char('\n')));
        formatEdit_->setText(rd.format);
        ambiguousFixCheck_->setChecked(rd.ambiguousFix);
        ignorePunctCheck_->setChecked(rd.ignoreTrailingPunct);
        minMarginSpin_->setValue(rd.minMarginPx);
        minInkSpin_->setValue(rd.minInkRatio);
        refInkRatioSpin_->setValue(rd.refInkRatio);
        refInkWidthSpin_->setValue(rd.refInkWidth);
        faintInkFactorSpin_->setValue(rd.faintInkFactor);
        maxShiftSpin_->setValue(rd.maxShiftPx);
    }
    else {
        detailFieldBadge_->clear();
        detailFieldBadge_->setVisible(false);
    }
    updatingDetail_ = false;
    updateDetailVisibility();
}

void BoundedPage::applyDetailToRecipe() {
    if (updatingDetail_) return;
    const int row = table_->currentRow();
    if (row < 0 || row >= recipe_.rois.size()) return;

    RoiDef& rd = recipe_.rois[row];
    const QString type = typeCombo_->currentData().toString();
    if (!type.isEmpty()) rd.type = type;
    rd.psm = psmSpin_->value();
    rd.invert = invertCheck_->isChecked();
    rd.whitelist = whitelistEdit_->text();
    rd.expected = expectedEdit_->text();
    rd.templatePath = templateEdit_->text();
    rd.matchThreshold = thresholdSpin_->value();

    // One expected line per row; blank rows and stray indentation are dropped so
    // the saved contract never contains an empty "expected" line.
    QStringList expectedLines;
    const QStringList rawLines =
        expectedLinesEdit_->toPlainText().split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString& raw : rawLines) {
        const QString line = raw.trimmed();
        if (!line.isEmpty()) expectedLines << line;
    }
    rd.expectedText = expectedLines;
    rd.format = formatEdit_->text();
    rd.ambiguousFix = ambiguousFixCheck_->isChecked();
    rd.ignoreTrailingPunct = ignorePunctCheck_->isChecked();
    rd.minMarginPx = minMarginSpin_->value();
    rd.minInkRatio = minInkSpin_->value();
    rd.refInkRatio = refInkRatioSpin_->value();
    rd.refInkWidth = refInkWidthSpin_->value();
    rd.faintInkFactor = faintInkFactorSpin_->value();
    rd.maxShiftPx = maxShiftSpin_->value();

    updatingTable_ = true;
    if (auto* typeItem = table_->item(row, ColType)) {
        typeItem->setText(rd.type);
    }
    updatingTable_ = false;

    dirty_ = true;
    renderWriteTarget();
    refreshOverlays();
}

// The right-hand pane shows one property per row; rows that do not apply to the
// selected field type are hidden instead of being left editable but meaningless.
void BoundedPage::updateDetailVisibility() {
    if (!detailForm_) return;
    const bool isLogo = typeCombo_->currentData().toString() == QStringLiteral("logo");
    detailForm_->setRowVisible(RowType, true);
    for (const DetailRow row : kTextRows) {
        detailForm_->setRowVisible(row, !isLogo);
    }
    for (const DetailRow row : kLogoRows) {
        detailForm_->setRowVisible(row, isLogo);
    }
    for (const DetailRow row : kSharedRows) {
        detailForm_->setRowVisible(row, true);
    }
}

void BoundedPage::onAddField() {
    const QSize frameSize = effectiveFrameSize();

    RoiDef rd;
    rd.name = uniqueFieldName(QStringLiteral("field"));
    rd.type = QStringLiteral("text");
    const int w = qMin(200, qMax(kMinSide, frameSize.width() - 40));
    const int h = qMin(100, qMax(kMinSide, frameSize.height() - 40));
    rd.roi = QRect(20, 20, w, h);
    rd.psm = 7;
    rd.enabled = true;

    recipe_.rois.push_back(rd);
    dirty_ = true;
    refreshTable();
    table_->setCurrentCell(recipe_.rois.size() - 1, ColName);
    renderWriteTarget();
    refreshOverlays();
}

void BoundedPage::onDeleteField() {
    const int row = table_->currentRow();
    if (row < 0 || row >= recipe_.rois.size()) return;

    AppLogger::instance().info(QStringLiteral("[Bounded] field removed: %1")
        .arg(recipe_.rois.at(row).name));
    recipe_.rois.remove(row);
    dirty_ = true;
    refreshTable();
    renderWriteTarget();
    refreshOverlays();
}

void BoundedPage::onDuplicateField() {
    const int row = table_->currentRow();
    if (row < 0 || row >= recipe_.rois.size()) return;

    RoiDef copy = recipe_.rois.at(row);
    copy.name = uniqueFieldName(copy.name.isEmpty() ? QStringLiteral("field") : copy.name);
    recipe_.rois.insert(row + 1, copy);
    dirty_ = true;
    refreshTable();
    table_->setCurrentCell(row + 1, ColName);
    renderWriteTarget();
    refreshOverlays();
}

// Product name doubles as the recipe file name (<name>.json), the product
// selector entry and the MES productId, so it is restricted to ASCII letters,
// digits, '_' and '-' and must not collide with another recipe (Windows file
// names are case-insensitive).
QString BoundedPage::productNameError(const QString& name, bool renaming) const {
    auto& lm = LanguageManager::instance();
    if (name.isEmpty()) return lm.text("bounded.name_empty");

    static const QRegularExpression pattern(QStringLiteral("^[A-Za-z0-9_-]{1,48}$"));
    if (!pattern.match(name).hasMatch()) return lm.text("bounded.name_invalid");

    if (renaming && name.compare(currentProduct_, Qt::CaseInsensitive) == 0) {
        return lm.text("bounded.name_same");
    }

    QStringList taken = Recipe::listAvailableProducts();
    for (int i = 0; i < productCombo_->count(); ++i) {
        taken << productCombo_->itemText(i);
    }
    for (const QString& p : taken) {
        if (p.isEmpty()) continue;
        if (renaming && p.compare(currentProduct_, Qt::CaseInsensitive) == 0) continue;
        if (p.compare(name, Qt::CaseInsensitive) == 0) return lm.text("bounded.name_exists").arg(p);
    }
    return {};
}

void BoundedPage::onNewProduct() {
    auto& lm = LanguageManager::instance();

    const QString base = currentProduct_.isEmpty() ? QStringLiteral("product") : currentProduct_;
    QString suggestion = base + QStringLiteral("_copy");
    for (int i = 2; i < 1000 && !productNameError(suggestion, false).isEmpty(); ++i) {
        suggestion = base + QStringLiteral("_copy%1").arg(i);
    }

    const QString name = askProductName(this, lm.text("bounded.new_product_title"),
        lm.text("bounded.new_product_hint").arg(currentProduct_.isEmpty() ? QStringLiteral("--") : currentProduct_),
        suggestion,
        [this](const QString& n) { return productNameError(n, false); });
    if (name.isEmpty()) return;

    // Clone from the recipe currently on screen (unsaved edits included); the
    // new product exists only in memory until Save writes <name>.json.
    const QString source = currentProduct_;
    Recipe clone = recipe_;
    clone.productName = name;
    if (frameSize_.isValid()) {
        clone.frameSize = frameSize_;
        clone.frameCropPct = frameCropPct_;
    }
    if (clone.rois.isEmpty()) {
        RoiDef rd;
        rd.name = QStringLiteral("field_1");
        rd.type = QStringLiteral("text");
        rd.psm = 7;
        rd.enabled = true;
        rd.roi = QRect(20, 20, 200, 100);
        clone.rois.push_back(rd);
    }

    recipe_ = clone;
    currentProduct_ = name;
    dirty_ = true;

    loadingProducts_ = true;
    productCombo_->addItem(name);
    productCombo_->setCurrentIndex(productCombo_->count() - 1);
    loadingProducts_ = false;

    refreshTable();
    renderFrameLabels();
    renderWriteTarget();
    refreshOverlays();

    AppLogger::instance().info(QStringLiteral("[Bounded] new product '%1' cloned from '%2' (unsaved)")
        .arg(name, source.isEmpty() ? QStringLiteral("(blank)") : source));
    Toast::showMessage(this, lm.text("bounded.new_product_created").arg(name),
        Toast::Severity::Success, 3500);
}

void BoundedPage::onRenameProduct() {
    auto& lm = LanguageManager::instance();
    if (currentProduct_.isEmpty()) return;

    const QString oldName = currentProduct_;
    const QString newName = askProductName(this, lm.text("bounded.rename_product_title"),
        lm.text("bounded.rename_product_hint").arg(oldName), oldName,
        [this](const QString& n) { return productNameError(n, true); });
    if (newName.isEmpty() || newName == oldName) return;

    QStringList dirs;
    for (const QString& d : { Recipe::recipesWriteDir(), Recipe::recipesDir() }) {
        if (!d.isEmpty() && !dirs.contains(d)) dirs << d;
    }

    struct Move { QString oldPath; QString newPath; };
    QVector<Move> moves;
    for (const QString& dir : dirs) {
        const QString oldPath = dir + QLatin1Char('/') + oldName + QStringLiteral(".json");
        const QString newPath = dir + QLatin1Char('/') + newName + QStringLiteral(".json");
        if (!QFile::exists(oldPath)) continue;
        if (QFile::exists(newPath)) {
            const QString msg = lm.text("bounded.rename_failed").arg(QDir::toNativeSeparators(newPath));
            AppLogger::instance().error(QStringLiteral("[Bounded] %1").arg(msg));
            Toast::showMessage(this, msg, Toast::Severity::Error, 5000);
            return;
        }
        moves.push_back({ oldPath, newPath });
    }

    // Rename the file(s) on disk (source recipes dir + build mirror) when present;
    // an unsaved product exists only in the combo, so this list is just empty.
    QVector<Move> done;
    for (const Move& m : moves) {
        if (!QFile::rename(m.oldPath, m.newPath)) {
            for (const Move& d : done) QFile::rename(d.newPath, d.oldPath);
            const QString msg = lm.text("bounded.rename_failed").arg(QDir::toNativeSeparators(m.oldPath));
            AppLogger::instance().error(QStringLiteral("[Bounded] %1").arg(msg));
            Toast::showMessage(this, msg, Toast::Severity::Error, 5000);
            return;
        }
        rewriteRecipeProductName(m.newPath, newName);
        done.push_back(m);
    }

    recipe_.productName = newName;
    currentProduct_ = newName;

    loadingProducts_ = true;
    const int idx = productCombo_->findText(oldName);
    if (idx >= 0) {
        productCombo_->setItemText(idx, newName);
        productCombo_->setCurrentIndex(idx);
    }
    else {
        productCombo_->addItem(newName);
        productCombo_->setCurrentIndex(productCombo_->count() - 1);
    }
    loadingProducts_ = false;

    renderWriteTarget();
    AppLogger::instance().info(QStringLiteral("[Bounded] product renamed: %1 -> %2").arg(oldName, newName));
    Toast::showMessage(this, lm.text("bounded.renamed").arg(oldName, newName),
        Toast::Severity::Success, 3000);
    emit productsChanged();
}

void BoundedPage::onDeleteProduct() {
    auto& lm = LanguageManager::instance();
    if (currentProduct_.isEmpty()) return;

    const QString name = currentProduct_;
    const auto answer = QMessageBox::question(this, lm.text("bounded.delete_product"),
        lm.text("bounded.delete_confirm").arg(name),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) return;

    QStringList dirs;
    for (const QString& d : { Recipe::recipesWriteDir(), Recipe::recipesDir() }) {
        if (!d.isEmpty() && !dirs.contains(d)) dirs << d;
    }
    // Recipe files go to the Recycle Bin, never a hard delete.
    for (const QString& dir : dirs) {
        const QString path = dir + QLatin1Char('/') + name + QStringLiteral(".json");
        if (!QFile::exists(path)) continue;
        if (!QFile::moveToTrash(path)) {
            const QString msg = lm.text("bounded.delete_failed").arg(QDir::toNativeSeparators(path));
            AppLogger::instance().error(QStringLiteral("[Bounded] %1").arg(msg));
            Toast::showMessage(this, msg, Toast::Severity::Error, 5000);
            return;
        }
    }

    AppLogger::instance().info(QStringLiteral("[Bounded] product deleted: %1").arg(name));
    Toast::showMessage(this, lm.text("bounded.deleted").arg(name), Toast::Severity::Success, 2500);

    // Drop the deleted product and open the next one (or an empty editor).
    dirty_ = false;
    const int removedIndex = productCombo_->findText(name);
    loadingProducts_ = true;
    if (removedIndex >= 0) productCombo_->removeItem(removedIndex);
    loadingProducts_ = false;
    currentProduct_.clear();
    reloadProducts();
    emit productsChanged();
}

void BoundedPage::onBrowseTemplate() {
    const QString path = QFileDialog::getOpenFileName(this,
        LanguageManager::instance().text("bounded.template"),
        templateEdit_->text(),
        QStringLiteral("Images (*.png *.bmp *.jpg *.jpeg);;All files (*)"));
    if (path.isEmpty()) return;
    templateEdit_->setText(QDir::toNativeSeparators(path));
}

void BoundedPage::onSaveClicked() {
    auto& lm = LanguageManager::instance();
    if (currentProduct_.isEmpty()) {
        const QString text = lm.text("bounded.save_failed").arg(QStringLiteral("--"));
        AppLogger::instance().error(QStringLiteral("[Bounded] save without product selected"));
        Toast::showMessage(this, text, Toast::Severity::Error, 4000);
        return;
    }

    const QString dir = Recipe::recipesWriteDir();
    if (dir.isEmpty()) {
        const QString text = lm.text("bounded.save_failed").arg(lm.text("bounded.write_target"));
        AppLogger::instance().error(QStringLiteral("[Bounded] no recipes directory to write to"));
        Toast::showMessage(this, text, Toast::Severity::Error, 5000);
        return;
    }

    warnOnOverlap();

    // Record the frame the coordinates were authored against, so the file keeps
    // describing its own coordinate space even if the crop changes later.
    if (frameSize_.isValid()) {
        recipe_.frameSize = frameSize_;
        recipe_.frameCropPct = frameCropPct_;
    }
    // The product name is the file stem; keep the JSON field in sync (matters
    // for a product cloned on the New product button).
    recipe_.productName = currentProduct_;

    const QString path = dir + QLatin1Char('/') + currentProduct_ + QStringLiteral(".json");
    QString err;
    if (!recipe_.saveToJson(path, &err)) {
        AppLogger::instance().error(QStringLiteral("[Bounded] save failed: %1").arg(err));
        Toast::showMessage(this, lm.text("bounded.save_failed").arg(err), Toast::Severity::Error, 5000);
        return;
    }

    // A newly created product was not in the selector list yet: add it now.
    loadingProducts_ = true;
    if (productCombo_->findText(currentProduct_) < 0) {
        productCombo_->addItem(currentProduct_);
        productCombo_->setCurrentIndex(productCombo_->count() - 1);
    }
    loadingProducts_ = false;

    dirty_ = false;
    renderWriteTarget();
    renderFrameLabels();
    Toast::showMessage(this, lm.text("bounded.saved").arg(QFileInfo(path).fileName()),
        Toast::Severity::Success, 3000);
    emit recipeSaved(path);
    emit productsChanged();
}

void BoundedPage::onReloadClicked() {
    if (currentProduct_.isEmpty()) return;
    if (!confirmDiscard()) return;
    loadRecipe(currentProduct_);
}

void BoundedPage::warnOnOverlap() {
    QStringList overlaps;
    for (int i = 0; i < recipe_.rois.size(); ++i) {
        const RoiDef& a = recipe_.rois.at(i);
        if (!a.enabled || a.type != QStringLiteral("text")) continue;
        for (int j = i + 1; j < recipe_.rois.size(); ++j) {
            const RoiDef& b = recipe_.rois.at(j);
            if (!b.enabled || b.type != QStringLiteral("text")) continue;
            if (a.roi.intersects(b.roi)) {
                overlaps << QStringLiteral("%1/%2").arg(a.name, b.name);
            }
        }
    }
    if (overlaps.isEmpty()) return;

    const QString list = overlaps.join(QStringLiteral(", "));
    AppLogger::instance().warn(QStringLiteral("[Bounded] overlapping enabled text fields: %1").arg(list));
    Toast::showMessage(this,
        LanguageManager::instance().text("bounded.overlap_warn").arg(list),
        Toast::Severity::Warning, 4000);
}

bool BoundedPage::confirmDiscard() {
    if (!dirty_) return true;
    auto& lm = LanguageManager::instance();
    const auto answer = QMessageBox::question(this, lm.text("bounded.reload"),
        lm.text("bounded.confirm_discard"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    return answer == QMessageBox::Yes;
}

void BoundedPage::refreshOverlays() {
    emit overlaysChanged();
}

QVector<FrameView::Overlay> BoundedPage::overlays() const {
    QVector<FrameView::Overlay> result;
    for (const RoiDef& rd : recipe_.rois) {
        if (!rd.enabled || rd.roi.isEmpty()) continue;
        FrameView::Overlay overlay;
        overlay.rect = rd.roi;
        overlay.label = rd.name;
        overlay.color = (rd.type == QStringLiteral("logo")) ? QColor(255, 170, 0)
            : QColor(255, 0, 0);
        result.push_back(overlay);
    }
    return result;
}

bool BoundedPage::overlayToMainEnabled() const {
    return showOnMainCheck_ ? showOnMainCheck_->isChecked() : false;
}

QSize BoundedPage::effectiveFrameSize() const {
    if (frameSize_.width() > 0 && frameSize_.height() > 0) {
        return frameSize_;
    }
    if (recipe_.frameSize.isValid()) return recipe_.frameSize;
    return QSize(kFallbackWidth, kFallbackHeight);
}

QString BoundedPage::recipePathFor(const QString& product) const {
    if (product.isEmpty()) return {};
    const QString fileName = product + QStringLiteral(".json");

    const QString writeDir = Recipe::recipesWriteDir();
    if (!writeDir.isEmpty()) {
        const QString candidate = writeDir + QLatin1Char('/') + fileName;
        if (QFile::exists(candidate)) return candidate;
    }
    const QString readDir = Recipe::recipesDir();
    if (!readDir.isEmpty() && readDir != writeDir) {
        const QString candidate = readDir + QLatin1Char('/') + fileName;
        if (QFile::exists(candidate)) return candidate;
    }
    return writeDir.isEmpty() ? QString() : writeDir + QLatin1Char('/') + fileName;
}

bool BoundedPage::isNameUsed(const QString& name) const {
    for (const RoiDef& rd : recipe_.rois) {
        if (rd.name == name) return true;
    }
    return false;
}

QString BoundedPage::uniqueFieldName(const QString& base) const {
    for (int i = 1; i < 10000; ++i) {
        const QString candidate = base + QLatin1Char('_') + QString::number(i);
        if (!isNameUsed(candidate)) return candidate;
    }
    return base + QStringLiteral("_new");
}

void BoundedPage::renderFrameLabels() {
    auto& lm = LanguageManager::instance();

    const bool hasFrame = frameSize_.width() > 0 && frameSize_.height() > 0;
    frameLabel_->setText(hasFrame ? sizeText(frameSize_) : QStringLiteral("--"));
    recipeSizeLabel_->setText(recipe_.frameSize.isValid() ? sizeText(recipe_.frameSize)
        : QStringLiteral("--"));

    // Enabled ROIs that no longer fit the live frame (e.g. after a frame-size
    // translation or a smaller crop): the operator must see this before saving.
    QStringList outside;
    if (hasFrame) {
        for (const RoiDef& rd : recipe_.rois) {
            if (!rd.enabled) continue;
            if (!rectInsideFrame(rd.roi, frameSize_)) outside << rd.name;
        }
    }

    const bool mismatch = hasFrame && recipe_.frameSize.isValid()
        && frameSize_ != recipe_.frameSize;
    if (!outside.isEmpty()) {
        mismatchBanner_->setVisible(true);
        mismatchBanner_->setText(lm.text("bounded.roi_outside")
            .arg(outside.join(QStringLiteral(", ")), sizeText(frameSize_)));
    }
    else if (mismatch) {
        mismatchBanner_->setVisible(true);
        mismatchBanner_->setText(lm.text("bounded.frame_mismatch")
            .arg(sizeText(recipe_.frameSize))
            .arg(sizeText(frameSize_)));
    }
    else {
        mismatchBanner_->setVisible(false);
    }
}

void BoundedPage::renderWriteTarget() {
    auto& lm = LanguageManager::instance();
    const QString path = currentProduct_.isEmpty() ? QString() : recipePathFor(currentProduct_);

    const QString text = path.isEmpty() ? QStringLiteral("--")
        : QDir::toNativeSeparators(QFileInfo(path).absoluteFilePath());
    writeTargetLabel_->setText(text);
    dirtyBadge_->setText(lm.text("bounded.unsaved"));
    dirtyBadge_->setVisible(dirty_);

    const bool hasProduct = !currentProduct_.isEmpty();
    renameProductButton_->setEnabled(hasProduct);
    deleteProductButton_->setEnabled(hasProduct);
}