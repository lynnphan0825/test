#pragma once

#include <QString>

class QApplication;

namespace aoi {

    // Loads every *.qss under a theme/ directory, in lexicographic order
    // (use 00_, 10_, ... prefixes so alphabetical = cascade order), and
    // applies the merged result to QApplication (typically qApp).
    //
    // Replacing the old single theme.qss file: same behavior, but split
    // into multiple files so each Qt class family has its own home and
    // changes to one file don't conflict with another.
    class ThemeLoader {
    public:
        // Resolve the theme directory. Searches in order:
        //   <appDir>/theme, <appDir>/../theme, <cwd>/theme
        // Returns "" (and sets *error) if none exists.
        static QString themeDir(QString* error = nullptr);

        // Concatenate every *.qss under themeDir in name order.
        // Empty string (and *error set) if themeDir is empty or unreadable.
        static QString merged(const QString& themeDir, QString* error = nullptr);
        static QString merged(QString* error = nullptr);

        // themeDir() + merged() + qApp->setStyleSheet(...).
        // Returns true when applied. Skips silently with a warning when
        // the theme directory cannot be found.
        static bool applyTo(QApplication* app);
    };

} // namespace aoi