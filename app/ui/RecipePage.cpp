#include "RecipePage.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>

#include "LanguageManager.h"

RecipePage::RecipePage(QWidget* parent)
    : QFrame(parent) {
    setObjectName("pageFrame");

    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(24);
    layout->setContentsMargins(24, 24, 24, 24);

    auto& lm = LanguageManager::instance();

    recipeList_ = new QListWidget(this);
    recipeList_->setObjectName("recipeList");
    recipeList_->setStyleSheet(R"(
        QListWidget {
            background-color: #EEEEEE;
            border: 2px solid #000;
            border-radius: 4px;
            color: #000;
            font-size: 14px;
        }
        QListWidget::item {
            padding: 12px;
            border-bottom: 2px solid #000;
        }
        QListWidget::item:selected {
            background-color: #1F6F5F;
        }
    )");

    auto* placeholder = new QListWidgetItem();
    placeholder->setText("REC-001 | v1.2.0 | PCBA-MAIN-V2 | Active");
    placeholder->setFlags(placeholder->flags() & ~Qt::ItemIsEditable);
    recipeList_->addItem(placeholder);

    layout->addWidget(recipeList_);

    auto* detailFrame = new QFrame(this);
    detailFrame->setFrameShape(QFrame::StyledPanel);
    detailFrame->setStyleSheet("background-color: #EEEEEE; border: 2px solid #000; border-radius: 4px;");

    auto* detailLayout = new QVBoxLayout(detailFrame);
    detailLayout->setContentsMargins(16, 16, 16, 16);
    detailLayout->setSpacing(12);

    detailLabel_ = new QLabel(lm.text("recipe.detail"), this);
    detailLabel_->setObjectName("sectionLabel");
    detailLayout->addWidget(detailLabel_);

    noEditNote_ = new QLabel(lm.text("recipe.no_edit"), this);
    noEditNote_->setObjectName("mutedLabel");
    noEditNote_->setWordWrap(true);
    detailLayout->addWidget(noEditNote_);

    detailLayout->addStretch();

    layout->addWidget(detailFrame, 1);

    retranslate();
}

void RecipePage::retranslate() {
    auto& lm = LanguageManager::instance();
    detailLabel_->setText(lm.text("recipe.detail"));
    noEditNote_->setText(lm.text("recipe.no_edit"));
}
