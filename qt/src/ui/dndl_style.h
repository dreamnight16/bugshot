#pragma once

#include <QColor>
#include <QFont>
#include <QString>

#include <dndl4_tokens.h>

#include <string_view>

namespace bugshot::ui::dndl {

// DNDL 4.0 has two themes with one token table and one component set. The theme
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
QColor surfaceInset();
QColor ink();
QColor ink2();
QColor ink3();
QColor inkSubtle();
QColor inkDisabled();
QColor line();
QColor lineStrong();
QColor lineSoft();
QColor accent();
QColor accentSoft();
QColor accentHover();
QColor link();
QColor linkHover();
QColor primary();
QColor primaryHover();
QColor onPrimary();
QColor onAccent();
QColor headerBg();
QColor headerInk();
QColor headerMuted();
QColor headerLine();
QColor headerSurface();
QColor headerSurfaceHover();
QColor headerBlue();
QColor headerCyan();
QColor headerYellow();
QColor yellow();
QColor yellow600();
QColor onYellow();
QColor success();
QColor warning();
QColor danger();
QColor dangerFill();
QColor onDanger();
QColor focus();
QColor overlay();
QColor selection();
QColor scrollbar();
QColor black();
QColor panelHeadBg();
QColor panelHeadInk();

// The four DNDL type roles. Each resolves the token font stack against the
// families this build actually has (Saira and IBM Plex Mono ship in fonts.qrc),
// so no product code names a family.
QFont displayFont(int pixelSize, bool heavy = false);
QFont sansFont(int pixelSize, bool bold = false);
QFont narrowFont(int pixelSize, bool bold = false);
QFont monoFont(int pixelSize, bool bold = false);

QString styleSheet(Theme theme);

// Fixed-layer measurements. Inline variables keep Qt call sites readable while
// every value still comes from the generated token header.
inline const int kMeasureRail = pxInt("--dndl-rail", 200);
inline const int kMeasureTop = pxInt("--dndl-topbar", 56);
inline const int kMeasureInspector = 320;
inline const int kControlXs = pxInt("--dndl-control-xs", 24);
inline const int kControlSm = pxInt("--dndl-control-sm", 30);
inline const int kControlMd = pxInt("--dndl-control-md", 36);
inline const int kControlLg = pxInt("--dndl-control-lg", 44);
inline const int kControlXl = pxInt("--dndl-control-xl", 48);
inline const int kBar = pxInt("--dndl-bar", 4);
inline const int kFocusRing = pxInt("--dndl-focus-ring", 2);
inline const int kSpace1 = pxInt("--dndl-space-1", 4);
inline const int kSpace2 = pxInt("--dndl-space-2", 8);
inline const int kSpace3 = pxInt("--dndl-space-3", 12);
inline const int kSpace4 = pxInt("--dndl-space-4", 16);
inline const int kSpace5 = pxInt("--dndl-space-5", 20);
inline const int kSpace6 = pxInt("--dndl-space-6", 24);
inline const int kSpace7 = pxInt("--dndl-space-7", 32);
inline const int kSpace8 = pxInt("--dndl-space-8", 40);

} // namespace bugshot::ui::dndl
