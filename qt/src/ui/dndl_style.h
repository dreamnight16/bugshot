#pragma once

#include <QColor>
#include <QFont>
#include <QString>

#include <dndl_tokens.h>

#include <string_view>

class QGraphicsDropShadowEffect;
class QWidget;

namespace bugshot::ui::dndl {

inline constexpr int kMeasureRail = ::dndl::tokens::kSpaceRail;
inline constexpr int kMeasureTop = ::dndl::tokens::kSpaceTop;
inline constexpr int kControlHeight = ::dndl::tokens::kControlHeight;
// DNDL .d-mini; the 62px top bar stacks a group label above its controls, so 40px does not fit.
inline constexpr int kCompactControlHeight = 34;
inline constexpr int kShape1 = ::dndl::tokens::kShape1;
inline constexpr int kShape2 = ::dndl::tokens::kShape2;
inline constexpr int kSpace1 = ::dndl::tokens::kSpace1;
inline constexpr int kSpace2 = ::dndl::tokens::kSpace2;
inline constexpr int kSpace3 = ::dndl::tokens::kSpace3;
inline constexpr int kSpace4 = ::dndl::tokens::kSpace4;

QString token(std::string_view name);
QString cssColor(std::string_view name);
QColor color(std::string_view name);
qreal px(std::string_view name, qreal fallback = 0.0);
qreal edge();

QColor bg();
QColor surface();
QColor surface2();
QColor ink();
QColor muted();
QColor primary();
QColor primaryDeep();
QColor onPrimary();
QColor secondary();
QColor focus();
QColor focusRing();
QColor line();
QColor lineStrong();
QColor coral();
QColor coralDeep();

QFont displayFont(int pixelSize);
QFont uiFont(int pixelSize, bool bold = false);
QFont monoFont(int pixelSize, bool bold = false);

QString styleSheet();

QGraphicsDropShadowEffect *applyHardShadow(QWidget *widget, int offset = 4);

} // namespace bugshot::ui::dndl
