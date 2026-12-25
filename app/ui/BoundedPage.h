#pragma once

#include <QFrame>
#include <QSize>
#include <QString>
#include <QVector>

#include "FrameView.h"
#include "Recipe.h"

class QAction;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QFormLayout;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QScrollArea;
class QSpinBox;
class QTableWidget;
class QTableWidgetItem;
class QWidget;

// Dev/engineer-only page that edits a recipe's ROI field list. The rectangles
// are drawn over the live frame by FrameView (Main/Camera pages) and are never
// part of any saved image or of the image handed to the inspection engine.
class BoundedPage : public QFrame {
    Q_OBJECT

public:
    explicit BoundedPage(QWidget* parent = nullptr);

    // cropPct is the sensor crop the frame was produced with (100 = full frame);
    // it is recorded in the recipe on save so the coordinates keep their meaning.
    void setFrameSize(const QSize& size, int cropPct = 0);
    void retranslate();
    void reloadProducts();
    bool overlayToMainEnabled() const;
    QString currentProduct() const { return currentProduct_; }
    QVector<FrameView::Overlay> overlays() const;

signals:
    void overlaysChanged();
    void recipeSaved(const QString& path);
    // Product list changed (new recipe saved, renamed or deleted): MainWindow
    // refreshes the InfoPanel product selector without a restart.
    void productsChanged();

private:
    void loadRecipe(const QString& product);
    // Translates recipe_ ROIs to the live frame size (centred crop) so the
    // editor, overlays and Save work in live-frame pixels. Returns true if the
    // coordinates changed (dirty_ is left untouched: Save persists it).
    bool applyLiveFrameToRecipe();
    QString productNameError(const QString& name, bool renaming) const;
    void refreshTable();
    void loadDetailFromRecipe();
    void applyDetailToRecipe();
    void updateDetailVisibility();
    void refreshOverlays();
    void renderFrameLabels();
    void renderWriteTarget();
    QSize effectiveFrameSize() const;
    QString recipePathFor(const QString& product) const;
    bool isNameUsed(const QString& name) const;
    QString uniqueFieldName(const QString& base) const;
    QString cellText(const RoiDef& rd, int column) const;
    void revertCell(QTableWidgetItem* item, int row, int column);
    void notifyInvalid(const QString& detail);
    void warnOnOverlap();
    bool confirmDiscard();

    void onProductChanged(int index);
    void onTableItemChanged(QTableWidgetItem* item);
    void onTableSelectionChanged();
    void onNewProduct();
    void onRenameProduct();
    void onDeleteProduct();
    void onAddField();
    void onDeleteField();
    void onDuplicateField();
    void onBrowseTemplate();
    void onSaveClicked();
    void onReloadClicked();

    Recipe recipe_;
    QString currentProduct_;
    QSize frameSize_;
    int frameCropPct_ = 0;
    bool dirty_ = false;
    bool updatingTable_ = false;
    bool updatingDetail_ = false;
    bool loadingProducts_ = false;

    QLabel* productCaption_ = nullptr;
    QComboBox* productCombo_ = nullptr;
    QLabel* frameCaption_ = nullptr;
    QLabel* frameLabel_ = nullptr;
    QLabel* recipeSizeCaption_ = nullptr;
    QLabel* recipeSizeLabel_ = nullptr;
    QPushButton* saveButton_ = nullptr;
    QPushButton* reloadButton_ = nullptr;
    QPushButton* newProductButton_ = nullptr;
    QPushButton* renameProductButton_ = nullptr;
    QPushButton* deleteProductButton_ = nullptr;
    QCheckBox* showOnMainCheck_ = nullptr;
    QLabel* mismatchBanner_ = nullptr;

    QTableWidget* table_ = nullptr;

    QFrame* fieldsCard_ = nullptr;
    QLabel* fieldsTitle_ = nullptr;
    QLabel* fieldsCountBadge_ = nullptr;

    QFrame* detailCard_ = nullptr;
    QLabel* detailTitle_ = nullptr;
    QLabel* detailFieldBadge_ = nullptr;
    QScrollArea* detailScroll_ = nullptr;
    QWidget* detailBody_ = nullptr;
    QFormLayout* detailForm_ = nullptr;

    QLabel* typeCaption_ = nullptr;
    QComboBox* typeCombo_ = nullptr;
    QLabel* psmCaption_ = nullptr;
    QSpinBox* psmSpin_ = nullptr;
    QCheckBox* invertCheck_ = nullptr;
    QLabel* whitelistCaption_ = nullptr;
    QLineEdit* whitelistEdit_ = nullptr;
    QLabel* expectedCaption_ = nullptr;
    QLineEdit* expectedEdit_ = nullptr;
    QLabel* templateCaption_ = nullptr;
    QLineEdit* templateEdit_ = nullptr;
    QAction* browseAction_ = nullptr;
    QLabel* thresholdCaption_ = nullptr;
    QDoubleSpinBox* thresholdSpin_ = nullptr;

    // TextRules/InkRules keys that used to be reachable only by editing the JSON.
    QLabel* expectedLinesCaption_ = nullptr;
    QPlainTextEdit* expectedLinesEdit_ = nullptr;
    QLabel* formatCaption_ = nullptr;
    QLineEdit* formatEdit_ = nullptr;
    QCheckBox* ambiguousFixCheck_ = nullptr;
    QCheckBox* ignorePunctCheck_ = nullptr;
    QLabel* minMarginCaption_ = nullptr;
    QSpinBox* minMarginSpin_ = nullptr;
    QLabel* minInkCaption_ = nullptr;
    QDoubleSpinBox* minInkSpin_ = nullptr;
    QLabel* refInkRatioCaption_ = nullptr;
    QDoubleSpinBox* refInkRatioSpin_ = nullptr;
    QLabel* refInkWidthCaption_ = nullptr;
    QSpinBox* refInkWidthSpin_ = nullptr;
    QLabel* faintInkFactorCaption_ = nullptr;
    QDoubleSpinBox* faintInkFactorSpin_ = nullptr;
    QLabel* maxShiftCaption_ = nullptr;
    QSpinBox* maxShiftSpin_ = nullptr;

    QPushButton* addButton_ = nullptr;
    QPushButton* removeButton_ = nullptr;
    QPushButton* duplicateButton_ = nullptr;
    QLabel* writeTargetCaption_ = nullptr;
    QLabel* writeTargetLabel_ = nullptr;
    QLabel* dirtyBadge_ = nullptr;
};