#include "SettingsPage.h"

#include <QVBoxLayout>

#include "LanguageManager.h"

SettingsPage::SettingsPage(QWidget* parent)
    : QFrame(parent) {
    setObjectName("pageFrame");

    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(24);
    layout->setContentsMargins(24, 24, 24, 24);

    auto& lm = LanguageManager::instance();

    languageNote_ = new QLabel(lm.text("settings.language_note"), this);
    languageNote_->setWordWrap(true);
    languageNote_->setStyleSheet("font-size: 14px; color: #E6E6E6;");
    layout->addWidget(languageNote_);

    notImplemented_ = new QLabel(lm.text("settings.not_implemented"), this);
    notImplemented_->setWordWrap(true);
    notImplemented_->setObjectName("mutedLabel");
    layout->addWidget(notImplemented_);

    layout->addStretch();

    retranslate();
}

void SettingsPage::retranslate() {
    auto& lm = LanguageManager::instance();
    languageNote_->setText(lm.text("settings.language_note"));
    notImplemented_->setText(lm.text("settings.not_implemented"));
}
