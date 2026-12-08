#pragma once

#include <QColor>
#include <QFont>
#include <QString>

#include <dndl3_tokens.h>

#include <string_view>

namespace bugshot::ui::dndl {

// DNDL 3.0 has two themes with one token table and one component set. The theme
// is process state because Qt Style Sheets resolve values at build time, not
// through a custom-property cascade.
enum class Theme { Paper, Terminal };

void setTheme(Theme theme);
Theme theme();
bool isDark();
void toggleTheme();

QString token(std::string_view name);
QColor color(std::string_view name);
QString cssColor(std::string_view name);
qreal px(std::string_view name, qreal fallback = 0.0);
int pxInt(std::string_view name, int fallback = 0);
int fontSize(std::string_view name, int fallback = 0);

QColor canvas();
QColor surface();
QColor surfaceRaised();
QColor surfaceSunken();
QColor ink();
QColor ink2();
QColor ink3();
QColor line();
QColor lineStrong();
QColor lineSoft();
QColor signal();
QColor signalInk();
QColor onSignal();
QColor onInk();
QColor brand();
QColor success();
QColor warning();
QColor danger();
QColor focus();
QColor overlay();

// The four DNDL type roles. Each resolves the token font stack against the
// families this machine actually has, so no product code names a family.
QFont displayFont(int pixelSize);
QFont sansFont(int pixelSize, bool bold = false);
QFont narrowFont(int pixelSize, bool bold = false);
QFont monoFont(int pixelSize, bool bold = false);

QString styleSheet(Theme theme);

// Fixed-layer measurements. Inline variables keep Qt call sites readable while
// every value still comes from the generated token header.
inline const int kMeasureRail = pxInt("--d3-rail", 56);
inline const int kMeasureTop = pxInt("--d3-topbar", 56);
inline const int kControlXs = pxInt("--d3-control-xs", 28);
inline const int kControlSm = pxInt("--d3-control-sm", 32);
inline const int kControlMd = pxInt("--d3-control-md", 40);
inline const int kControlLg = pxInt("--d3-control-lg", 48);
inline const int kSpace05 = pxInt("--d3-space-05", 2);
inline const int kSpace1 = pxInt("--d3-space-1", 4);
inline const int kSpace2 = pxInt("--d3-space-2", 8);
inline const int kSpace3 = pxInt("--d3-space-3", 12);
inline const int kSpace4 = pxInt("--d3-space-4", 16);
inline const int kSpace5 = pxInt("--d3-space-5", 24);
inline const int kSpace6 = pxInt("--d3-space-6", 32);

} // namespace bugshot::ui::dndl
