#pragma once

#include <QMap>
#include <QObject>
#include <QString>

enum class Language { English, Vietnamese, Chinese };

class LanguageManager : public QObject {
    Q_OBJECT

public:
    static LanguageManager& instance();
    void setLanguage(Language lang);
    QString text(const QString& key) const;
    Language currentLanguage() const { return currentLang_; }

signals:
    void languageChanged();

private:
    LanguageManager();
    void loadTranslations(Language lang);
    QString findI18nPath() const;

    Language currentLang_ = Language::Vietnamese;
    QMap<QString, QString> translations_;
};
