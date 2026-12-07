# AoiSystem fonts folder

Drop your custom font files here (.ttf or .otf).

Recommended free fonts (Google Fonts, 100% free):
- Inter         - https://fonts.google.com/specimen/Inter
- Poppins       - https://fonts.google.com/specimen/Poppins
- Manrope       - https://fonts.google.com/specimen/Manrope
- JetBrains Mono (mono) - https://fonts.google.com/specimen/JetBrains+Mono

After downloading fonts, edit app/CMakeLists.txt to embed them as Qt resources:

```cmake
set(AOI_FONTS
    ${CMAKE_CURRENT_SOURCE_DIR}/../assets/fonts/Inter-Regular.ttf
    ${CMAKE_CURRENT_SOURCE_DIR}/../assets/fonts/Inter-Bold.ttf
)

qt_add_resources(aoi_app "fonts"
    PREFIX "/fonts"
    FILES ${AOI_FONTS}
)
```

Then in app/main.cpp, call loadFonts() before showing MainWindow:

```cpp
#include <QFontDatabase>
#include <QFont>

void loadFonts() {
    int id = QFontDatabase::addApplicationFont(":/fonts/Inter-Regular.ttf");
    if (id != -1) {
        QString family = QFontDatabase::applicationFontFamilies(id).at(0);
        QApplication::setFont(QFont(family, 10));
    }
}

// in main():
QApplication app(argc, argv);
loadFonts();
```

theme.qss uses fallback chain (no changes needed):
```css
font-family: "Inter", "Segoe UI", "Arial", sans-serif;
```