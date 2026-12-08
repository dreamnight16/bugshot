#include "ui/dndl_style.h"

#include <QFontDatabase>
#include <QGraphicsDropShadowEffect>
#include <QStringList>
#include <QWidget>

#include <initializer_list>

namespace bugshot::ui::dndl {
namespace {

QString preferredFamily(std::initializer_list<const char *> candidates, const QString &fallback)
{
    static const QStringList installed = QFontDatabase::families();
    for (const char *candidate : candidates) {
        const QString family = QString::fromLatin1(candidate);
        if (installed.contains(family, Qt::CaseInsensitive))
            return family;
    }
    return fallback;
}

QString systemFamily()
{
    return QFontDatabase::systemFont(QFontDatabase::GeneralFont).family();
}

QString sizeCss(std::string_view name, qreal fallback)
{
    return QString::number(px(name, fallback), 'f', 0) + QStringLiteral("px");
}

} // namespace

QString token(std::string_view name)
{
    const std::string_view value = ::dndl::tokens::productValue("shot", name);
    if (value.empty())
        return {};
    return QString::fromLatin1(value.data(), static_cast<int>(value.size()));
}

QColor color(std::string_view name)
{
    const QString value = token(name);
    if (value.startsWith(QStringLiteral("rgba("))) {
        const int close = value.lastIndexOf(QLatin1Char(')'));
        const QStringList parts = value.mid(5, close - 5).split(QLatin1Char(','));
        if (parts.size() == 4) {
            QColor parsed(parts.at(0).trimmed().toInt(), parts.at(1).trimmed().toInt(),
                          parts.at(2).trimmed().toInt());
            parsed.setAlphaF(qBound(0.0, parts.at(3).trimmed().toDouble(), 1.0));
            return parsed;
        }
    }
    return QColor(value);
}

QString cssColor(std::string_view name)
{
    const QColor value = color(name);
    if (!value.isValid())
        return QStringLiteral("transparent");
    return value.alpha() == 255 ? value.name(QColor::HexRgb) : value.name(QColor::HexArgb);
}

qreal px(std::string_view name, qreal fallback)
{
    QString value = token(name);
    if (value.endsWith(QStringLiteral("px")))
        value.chop(2);
    bool ok = false;
    const qreal parsed = value.toDouble(&ok);
    return ok ? parsed : fallback;
}

qreal edge()
{
    return px("--edge", 1.5);
}

QColor bg() { return color("--sys-bg"); }
QColor surface() { return color("--sys-surface"); }
QColor surface2() { return color("--sys-surface-2"); }
QColor ink() { return color("--sys-ink"); }
QColor muted() { return color("--sys-muted"); }
QColor primary() { return color("--sys-primary"); }
QColor primaryDeep() { return color("--ref-blue-deep"); }
QColor onPrimary() { return color("--sys-on-primary"); }
QColor secondary() { return color("--sys-secondary"); }
QColor focus() { return color("--sys-focus"); }

// DNDL 2.0.1 splits the focus role out of the accent role: --sys-focus is an acid
// fill colour, while --sys-focus-ring is ink on the light palettes. Headers built
// before 2.0.1 lack the token, so fall back to ink instead of painting transparent.
QColor focusRing()
{
    const QColor ring = color("--sys-focus-ring");
    return ring.isValid() ? ring : ink();
}
QColor line() { return color("--sys-line"); }
QColor lineStrong() { return color("--sys-line-strong"); }
QColor coral() { return color("--ref-coral"); }
QColor coralDeep() { return color("--ref-coral-deep"); }

QFont displayFont(int pixelSize)
{
    QFont font(preferredFamily({"Dela Gothic One", "Segoe UI Black"}, systemFamily()));
    font.setPixelSize(pixelSize);
    font.setBold(true);
    return font;
}

QFont uiFont(int pixelSize, bool bold)
{
    QFont font(preferredFamily({"M PLUS Rounded 1c", "Segoe UI"}, systemFamily()));
    font.setPixelSize(pixelSize);
    font.setBold(bold);
    return font;
}

QFont monoFont(int pixelSize, bool bold)
{
    QFont font(preferredFamily({"IBM Plex Mono", "Cascadia Mono", "Consolas"},
                               QFontDatabase::systemFont(QFontDatabase::FixedFont).family()));
    font.setPixelSize(pixelSize);
    font.setBold(bold);
    font.setStyleHint(QFont::Monospace);
    return font;
}

QString styleSheet()
{
    const QString uiFamily = QLatin1Char('"') + uiFont(14).family() + QLatin1Char('"');
    const QString monoFamily = QLatin1Char('"') + monoFont(11).family() + QLatin1Char('"');
    const QString displayFamily = QLatin1Char('"') + displayFont(21).family() + QLatin1Char('"');
    const QString border = QString::number(edge(), 'f', 1) + QStringLiteral("px");

    QString css = QStringLiteral(R"QSS(
QMainWindow { background:@BG@; color:@INK@; font-family:@UI_FAMILY@; font-size:@BODY_SIZE@; }
QWidget { color:@INK@; font-family:@UI_FAMILY@; font-size:@BODY_SIZE@; }
QLabel { background:transparent; color:@INK@; }
QFrame#Header { background:@SURFACE@; border-bottom:@EDGE@ solid @LINE_STRONG@; }
QFrame#Rail { background:@SURFACE_2@; border-right:@EDGE@ solid @LINE_STRONG@; }
QFrame#Inspector { background:@SURFACE@; border-left:@EDGE@ solid @LINE_STRONG@; }
QFrame#Footer { background:@SURFACE_2@; border-top:@EDGE@ solid @LINE_STRONG@; }
QFrame#CommandGroup, QFrame#HistoryGroup, QFrame#SessionGroup { background:@SURFACE_2@; border:@EDGE@ solid @LINE@; border-radius:@SHAPE_2@px; }
QFrame#Divider { background:@LINE_STRONG@; border:none; }
QFrame#Rule { background:@LINE@; border:none; }
QLabel#Wordmark { font-family:@DISPLAY_FAMILY@; font-size:21px; letter-spacing:1px; color:@INK@; }
QLabel#Kicker { color:@MUTED@; font-family:@MONO_FAMILY@; font-size:@META_SIZE@; font-weight:600; }
QLabel#Source { font-size:18px; font-weight:700; color:@INK@; }
QLabel#Mono { color:@MUTED@; font-family:@MONO_FAMILY@; font-size:@LABEL_SIZE@; }
QLabel#SectionNumber { color:@PRIMARY@; font-family:@MONO_FAMILY@; font-size:@META_SIZE@; font-weight:700; }
QLabel#Chip { background:@SURFACE_2@; border:@EDGE@ solid @LINE@; border-radius:@SHAPE_1@px; padding:3px 8px; color:@MUTED@; font-family:@MONO_FAMILY@; font-size:@META_SIZE@; }
QPushButton { border:@EDGE@ solid @LINE_STRONG@; background:transparent; color:@INK@; padding:0 12px; min-height:34px; border-radius:@SHAPE_1@px; font-family:@MONO_FAMILY@; font-size:@META_SIZE@; font-weight:600; }
QPushButton:hover { background:@SURFACE_2@; border-color:@INK@; color:@INK@; }
QPushButton:pressed { background:@INK@; border-color:@INK@; color:@SURFACE@; }
QPushButton:focus { border:2px solid @FOCUS_RING@; }
QPushButton#Accent:focus, QPushButton#AccentMini:focus { border:2px solid @PRIMARY@; }
QPushButton#Primary:focus, QPushButton#PrimaryMini:focus { border:2px solid @ON_PRIMARY@; }
QPushButton#Danger:focus { background:@INK@; border:2px solid @INK@; color:@SURFACE@; }
QPushButton:disabled { color:@MUTED@; border-color:@LINE@; }
QPushButton#Mini { min-height:30px; padding:0 9px; }
QPushButton#Accent, QPushButton#AccentMini { background:@FOCUS@; border-color:@INK@; color:@INK@; font-weight:700; }
QPushButton#Accent:hover, QPushButton#AccentMini:hover { background:@SURFACE@; border-color:@INK@; }
QPushButton#AccentMini { min-height:30px; padding:0 9px; }
QPushButton#Primary, QPushButton#PrimaryMini { background:@PRIMARY@; border-color:@INK@; color:@ON_PRIMARY@; font-weight:700; }
QPushButton#Primary:hover, QPushButton#PrimaryMini:hover { background:@PRIMARY_DEEP@; border-color:@INK@; }
QPushButton#PrimaryMini { min-height:30px; padding:0 9px; }
QToolButton { border:@EDGE@ solid transparent; border-radius:@SHAPE_2@px; color:@MUTED@; padding:4px; font-family:@UI_FAMILY@; font-size:@META_SIZE@; font-weight:600; }
QToolButton:hover { background:@SURFACE@; border-color:@LINE@; color:@INK@; }
QToolButton:checked { background:@FOCUS@; border-color:@INK@; color:@INK@; }
QToolButton:focus { border:2px solid @FOCUS_RING@; }
QToolButton:checked:focus { border:2px solid @PRIMARY@; }
QToolButton#IconButton { background:@SURFACE@; border:@EDGE@ solid @LINE@; border-radius:@SHAPE_1@px; padding:0; }
QToolButton#IconButton:hover { background:@SURFACE_2@; border-color:@INK@; }
QToolButton#IconButton:focus { border:2px solid @FOCUS_RING@; }
QLineEdit { background:@SURFACE_2@; border:@EDGE@ solid @LINE_STRONG@; border-radius:@SHAPE_1@px; padding:8px 10px; color:@INK@; selection-background-color:@PRIMARY@; selection-color:@ON_PRIMARY@; }
QLineEdit:focus { border:2px solid @FOCUS_RING@; }
QLineEdit:disabled { color:@MUTED@; border-color:@LINE@; }
QMenu { background:@SURFACE@; border:@EDGE@ solid @INK@; color:@INK@; padding:4px; }
QMenu::item { padding:8px 24px 8px 12px; border-radius:@SHAPE_1@px; }
QMenu::item:selected { background:@PRIMARY@; color:@ON_PRIMARY@; }
QMenu::item:disabled { color:@MUTED@; }
QMenu::separator { height:1px; background:@LINE@; margin:4px 8px; }
QMessageBox, QDialog, QFileDialog { background:@SURFACE@; color:@INK@; }
QMessageBox QLabel { color:@INK@; }
QToolTip { background:@SURFACE@; color:@INK@; border:@EDGE@ solid @INK@; padding:4px 8px; }
QScrollArea { background:@BG@; border:none; }
QScrollBar:vertical { background:@SURFACE_2@; width:10px; margin:0; }
QScrollBar::handle:vertical { background:@LINE_STRONG@; min-height:28px; border-radius:5px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; }
QScrollBar:horizontal { background:@SURFACE_2@; height:10px; margin:0; }
QScrollBar::handle:horizontal { background:@LINE_STRONG@; min-width:28px; border-radius:5px; }
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width:0; }
QWidget#SessionLibraryPage { background:@BG@; }
QLabel#LibraryTitle { color:@INK@; font-family:@DISPLAY_FAMILY@; font-size:26px; }
QLabel#LibraryEmptyTitle { color:@INK@; font-family:@DISPLAY_FAMILY@; font-size:20px; }
QFrame#LibraryList, QFrame#LibraryDetail { background:@SURFACE@; border:@EDGE@ solid @LINE_STRONG@; }
QTreeWidget { background:transparent; border:none; color:@INK@; outline:0; }
QTreeWidget::item { min-height:44px; border-bottom:1px solid @LINE@; padding:0 6px; }
QTreeWidget::item:selected { background:@FOCUS@; color:@INK@; }
QHeaderView::section { background:@SURFACE_2@; color:@MUTED@; border:none; border-bottom:@EDGE@ solid @LINE_STRONG@; padding:8px 6px; font-family:@MONO_FAMILY@; font-size:@META_SIZE@; font-weight:600; }
QLabel#Preview { background:@SURFACE_2@; border:@EDGE@ solid @LINE@; color:@MUTED@; }
QFrame#ConfirmPanel { background:@SURFACE_2@; border:@EDGE@ solid @CORAL@; }
QLabel#DangerText { color:@CORAL_DEEP@; }
QPushButton#Danger { background:@CORAL@; border-color:@INK@; color:@INK@; font-weight:700; }
QPushButton#Danger:hover { background:@SURFACE@; border-color:@INK@; }
)QSS");

    const auto set = [&css](const char *placeholder, const QString &value) {
        css.replace(QString::fromLatin1(placeholder), value);
    };
    set("@BG@", cssColor("--sys-bg"));
    set("@SURFACE@", cssColor("--sys-surface"));
    set("@SURFACE_2@", cssColor("--sys-surface-2"));
    set("@INK@", cssColor("--sys-ink"));
    set("@MUTED@", cssColor("--sys-muted"));
    set("@PRIMARY@", cssColor("--sys-primary"));
    set("@PRIMARY_DEEP@", cssColor("--ref-blue-deep"));
    set("@ON_PRIMARY@", cssColor("--sys-on-primary"));
    set("@FOCUS@", cssColor("--sys-focus"));
    set("@FOCUS_RING@", focusRing().name(QColor::HexRgb));
    set("@CORAL@", cssColor("--ref-coral"));
    set("@CORAL_DEEP@", cssColor("--ref-coral-deep"));
    set("@LINE@", cssColor("--sys-line"));
    set("@LINE_STRONG@", cssColor("--sys-line-strong"));
    set("@EDGE@", border);
    set("@UI_FAMILY@", uiFamily);
    set("@MONO_FAMILY@", monoFamily);
    set("@DISPLAY_FAMILY@", displayFamily);
    set("@BODY_SIZE@", sizeCss("--text-body", 14));
    set("@LABEL_SIZE@", sizeCss("--text-label", 11));
    set("@META_SIZE@", sizeCss("--text-meta", 10));
    set("@SHAPE_1@", QString::number(kShape1));
    set("@SHAPE_2@", QString::number(kShape2));
    return css;
}

QGraphicsDropShadowEffect *applyHardShadow(QWidget *widget, int offset)
{
    auto *effect = new QGraphicsDropShadowEffect(widget);
    effect->setBlurRadius(0);
    effect->setOffset(offset, offset);
    effect->setColor(ink());
    widget->setGraphicsEffect(effect);
    return effect;
}

} // namespace bugshot::ui::dndl
