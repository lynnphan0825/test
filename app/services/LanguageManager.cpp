#include "LanguageManager.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

#include <cstdio>

LanguageManager& LanguageManager::instance() {
    static LanguageManager inst;
    return inst;
}

LanguageManager::LanguageManager() { loadTranslations(currentLang_); }

void LanguageManager::setLanguage(Language lang) {
    if (currentLang_ == lang) {
        return;
    }
    currentLang_ = lang;
    loadTranslations(lang);
    emit languageChanged();
}

QString LanguageManager::text(const QString& key) const {
    const auto it = translations_.constFind(key);
    if (it != translations_.constEnd()) {
        return it.value();
    }
    return key;
}

void LanguageManager::loadTranslations(Language lang) {
    translations_.clear();

    const QString basePath = findI18nPath();
    if (basePath.isEmpty()) {
        std::fprintf(stderr, "[LanguageManager] no i18n directory found (looked under app dir, ../i18n, cwd, build-time AOI_I18N_DIR)\n");
        return;
    }

    QString fileName;
    switch (lang) {
    case Language::English:
        fileName = QStringLiteral("en.json");
        break;
    case Language::Vietnamese:
        fileName = QStringLiteral("vi.json");
        break;
    case Language::Chinese:
        fileName = QStringLiteral("zh.json");
        break;
    }

    const QString fullPath = basePath + QLatin1Char('/') + fileName;
    QFile file(fullPath);
    if (!file.open(QIODevice::ReadOnly)) {
        std::fprintf(stderr, "[LanguageManager] cannot open %s: %s\n",
                     qPrintable(fullPath), qPrintable(file.errorString()));
        return;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) {
        std::fprintf(stderr, "[LanguageManager] %s is not a valid JSON object\n", qPrintable(fullPath));
        return;
    }

    const QJsonObject obj = doc.object();
    for (auto it = obj.constBegin(); it != obj.constEnd(); ++it) {
        translations_.insert(it.key(), it.value().toString());
    }
}

QString LanguageManager::findI18nPath() const {
    const QStringList candidates = {
        QCoreApplication::applicationDirPath() + QStringLiteral("/i18n"),
        QCoreApplication::applicationDirPath() + QStringLiteral("/../i18n"),
        QDir::currentPath() + QStringLiteral("/app/i18n"),
        QStringLiteral(AOI_I18N_DIR),
    };

    for (const QString& path : candidates) {
        if (QDir(path).exists(QStringLiteral("en.json"))) {
            return path;
        }
    }
    return {};
}
