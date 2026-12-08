#pragma once
// NOVEXA theme engine: dark / light / follow-Windows, accent colour, glass strength.
#include <QColor>
class QWidget;

namespace Theme {
bool isDark(int mode);                                       // mode: 0 system, 1 dark, 2 light
void apply(int mode, const QColor& accent, int glass);       // glass: 0..100 card opacity
void applyTitleBar(QWidget* w, bool dark);                   // Windows dark title bar
}
