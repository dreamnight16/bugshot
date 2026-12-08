#include "dndl_style.h"

#include <QFontDatabase>
#include <QHash>
#include <QRegularExpression>
#include <QStringList>

#include <algorithm>
#include <cmath>

namespace bugshot::ui::dndl {
namespace {

Theme g_theme = Theme::Paper;

struct ColorBinding {
    const char *placeholder;
    const char *token;
};

constexpr ColorBinding kColors[] = {
    {"@CANVAS@", "--d3-canvas"},
    {"@SURFACE@", "--d3-surface"},
    {"@SURFACE_RAISED@", "--d3-surface-raised"},
    {"@SURFACE_SUNKEN@", "--d3-surface-sunken"},
    {"@INK@", "--d3-ink"},
    {"@INK2@", "--d3-ink-2"},
    {"@INK3@", "--d3-ink-3"},
    {"@LINE@", "--d3-line"},
    {"@LINE_SOFT@", "--d3-line-soft"},
    {"@LINE_STRONG@", "--d3-line-strong"},
    {"@SIGNAL@", "--d3-signal"},
    {"@SIGNAL_INK@", "--d3-signal-ink"},
    {"@SIGNAL_SOFT@", "--d3-signal-soft"},
    {"@ON_SIGNAL@", "--d3-on-signal"},
    {"@ON_INK@", "--d3-on-ink"},
    {"@DANGER@", "--d3-danger"},
    {"@FOCUS@", "--d3-focus"},
};

struct SizeBinding {
    const char *placeholder;
    const char *token;
};

constexpr SizeBinding kSizes[] = {
    {"@SPACE1@", "--d3-space-1"},
    {"@SPACE2@", "--d3-space-2"},
    {"@SPACE3@", "--d3-space-3"},
    {"@SPACE4@", "--d3-space-4"},
    {"@BORDER@", "--d3-border"},
    {"@BORDER_STRONG@", "--d3-border-strong"},
    {"@CONTROL_XS@", "--d3-control-xs"},
    {"@CONTROL_SM@", "--d3-control-sm"},
    {"@SCROLLBAR@", "--d3-space-3"},
};

// Font sizes are emitted as whole declarations: the generated header lost the
// type-scale tokens once already, and a missing token must not leave an empty
// "font-size: ;" rule behind.
struct FontDecl {
    const char *placeholder;
    const char *token;
};

constexpr FontDecl kFontDecls[] = {
    {"@FS_2XS@", "--d3-fs-2xs"},
    {"@FS_XS@", "--d3-fs-xs"},
    {"@FS_SM@", "--d3-fs-sm"},
    {"@FS_MD@", "--d3-fs-md"},
    {"@FS_BASE@", "--d3-fs-base"},
    {"@FS_LG@", "--d3-fs-lg"},
    {"@FS_XL@", "--d3-fs-xl"},
    {"@FS_2XL@", "--d3-fs-2xl"},
    {"@FS_3XL@", "--d3-fs-3xl"},
    {"@FS_4XL@", "--d3-fs-4xl"},
    {"@FS_5XL@", "--d3-fs-5xl"},
    {"@FS_6XL@", "--d3-fs-6xl"},
};

QString tokenText(std::string_view name)
{
    const std::string_view value = dndl3::value(name, isDark());
    return QString::fromUtf8(value.data(), int(value.size()));
}

QString qssColor(const QString &tokenName)
{
    const QColor value = color(tokenName.toStdString());
    if (!value.isValid())
        return QStringLiteral("transparent");
    if (value.alpha() == 255)
        return value.name(QColor::HexRgb);
    return QStringLiteral("rgba(%1, %2, %3, %4%)")
        .arg(value.red())
        .arg(value.green())
        .arg(value.blue())
        .arg(qRound(value.alphaF() * 100.0));
}

QStringList splitFamilies(const QString &stack)
{
    QStringList families;
    for (const QString &part : stack.split(QLatin1Char(','))) {
        QString family = part.trimmed();
        if (family.size() >= 2 && family.startsWith(QLatin1Char('"'))
            && family.endsWith(QLatin1Char('"')))
            family = family.mid(1, family.size() - 2);
        family = family.trimmed();
        if (!family.isEmpty())
            families.append(family);
    }
    return families;
}

bool isGenericFamily(const QString &family)
{
    static const QStringList generic{
        QStringLiteral("serif"),        QStringLiteral("sans-serif"),
        QStringLiteral("monospace"),    QStringLiteral("system-ui"),
        QStringLiteral("-apple-system"), QStringLiteral("ui-sans-serif"),
        QStringLiteral("ui-serif"),     QStringLiteral("ui-monospace"),
        QStringLiteral("cursive"),      QStringLiteral("fantasy"),
    };
    return generic.contains(family, Qt::CaseInsensitive);
}

// DNDL names real families per role: serif for display, sans for UI, narrow for
// numerals, mono for technical text. Qt does not walk the CSS font stack, so the
// stack from the token is resolved once against the installed families.
QString resolvedFamily(std::string_view tokenName)
{
    static QHash<QString, QString> cache;
    const QString key = QString::fromLatin1(tokenName.data(), int(tokenName.size()));
    const auto cached = cache.constFind(key);
    if (cached != cache.constEnd())
        return cached.value();

    const QStringList candidates = splitFamilies(tokenText(tokenName));
    const QStringList installed = QFontDatabase::families();
    QString chosen;
    for (const QString &candidate : candidates) {
        if (isGenericFamily(candidate))
            continue;
        if (installed.contains(candidate, Qt::CaseInsensitive)) {
            chosen = candidate;
            break;
        }
        if (chosen.isEmpty())
            chosen = candidate;
    }
    if (chosen.isEmpty())
        chosen = QStringLiteral("Segoe UI");
    cache.insert(key, chosen);
    return chosen;
}

QString qssFamily(std::string_view tokenName)
{
    return QStringLiteral("\"%1\"").arg(resolvedFamily(tokenName));
}

QString fontDecl(std::string_view tokenName)
{
    const int size = fontSize(tokenName, 0);
    if (size <= 0)
        return QString();
    return QStringLiteral("font-size: %1px;").arg(size);
}

QFont roleFont(std::string_view tokenName, int pixelSize, QFont::Weight weight)
{
    QFont font;
    font.setFamilies({resolvedFamily(tokenName)});
    if (pixelSize > 0)
        font.setPixelSize(pixelSize);
    font.setWeight(weight);
    return font;
}

QString buildStyleSheet()
{
    QString sheet = QString::fromUtf8(R"QSS(
QMainWindow, QDialog, QMessageBox, QFileDialog {
    background: @CANVAS@;
    color: @INK@;
}
QWidget {
    color: @INK@;
}
QWidget#EditorPage, QWidget#SessionLibraryPage, QStackedWidget#BodyStack {
    background: @CANVAS@;
}
QFrame#Header {
    background: @SURFACE@;
    border-bottom: @BORDER@ solid @LINE@;
}
QFrame#Rail {
    background: @SURFACE@;
    border-right: @BORDER@ solid @LINE@;
}
QFrame#Inspector {
    background: @SURFACE@;
    border-left: @BORDER@ solid @LINE@;
}
QFrame#Footer {
    background: @SURFACE_SUNKEN@;
    border-top: @BORDER@ solid @LINE@;
}
QFrame#Rule {
    background: @LINE@;
    border: 0;
}
QFrame#CommandGroup, QFrame#HistoryGroup, QFrame#SessionGroup {
    border-left: @BORDER@ solid @LINE@;
}
QFrame#LibraryList, QFrame#LibraryDetail {
    background: @SURFACE@;
    border: @BORDER@ solid @LINE@;
}
QFrame#ConfirmPanel {
    background: @SURFACE_SUNKEN@;
    border: @BORDER@ solid @DANGER@;
}
QLabel {
    background: transparent;
}
QLabel#Kicker {
    color: @INK3@;
    @FS_XS@
    font-weight: 600;
}
QLabel#Mono {
    font-family: @FONT_MONO@;
    color: @INK2@;
    @FS_XS@
}
QLabel#Digit {
    font-family: @FONT_NARROW@;
    color: @INK@;
    @FS_XS@
    font-weight: 600;
}
QLabel#SectionNumber {
    font-family: @FONT_NARROW@;
    color: @SIGNAL_INK@;
    @FS_2XL@
    font-weight: 600;
}
QLabel#Source {
    font-family: @FONT_DISPLAY@;
    @FS_LG@
    font-weight: 600;
}
QLabel#LibraryTitle {
    font-family: @FONT_DISPLAY@;
    @FS_3XL@
    font-weight: 700;
}
QLabel#LibraryEmptyTitle {
    font-family: @FONT_DISPLAY@;
    color: @INK2@;
    @FS_XL@
    font-weight: 600;
}
QLabel#Wordmark {
    font-family: @FONT_DISPLAY@;
    @FS_XL@
    font-weight: 700;
}
QLabel#Preview {
    background: @SURFACE_SUNKEN@;
    border: @BORDER@ solid @LINE@;
}
QLabel#DangerText {
    color: @DANGER@;
    @FS_XS@
}
QPushButton {
    background: @SURFACE_RAISED@;
    color: @INK@;
    border: @BORDER@ solid @LINE_STRONG@;
    padding: 0 @SPACE3@;
    min-height: @CONTROL_XS@;
    font-family: @FONT_SANS@;
    font-weight: 600;
    @FS_SM@
}
QPushButton:hover {
    background: @SIGNAL_SOFT@;
    border-color: @SIGNAL@;
}
QPushButton:pressed {
    background: @SURFACE_SUNKEN@;
}
QPushButton:disabled {
    background: @SURFACE@;
    color: @INK3@;
    border-color: @LINE@;
}
/* Qt's stylesheet parser has no outline property, so the 2px focus ring is a
   border. It does not change the widget geometry. */
QPushButton:focus, QToolButton:focus, QLineEdit:focus {
    border: @BORDER_STRONG@ solid @FOCUS@;
}
QPushButton#Mini {
    background: transparent;
    border: @BORDER@ solid @LINE_STRONG@;
}
QPushButton#Mini:hover {
    background: @SURFACE_SUNKEN@;
    border-color: @INK3@;
}
QPushButton#AccentMini:focus {
    border: @BORDER_STRONG@ solid @FOCUS@;
}
QPushButton#AccentMini {
    background: transparent;
    color: @SIGNAL_INK@;
    border: @BORDER@ solid @SIGNAL@;
}
QPushButton#AccentMini:hover {
    background: @SIGNAL_SOFT@;
}
QPushButton#Primary, QPushButton#PrimaryMini {
    background: @SIGNAL@;
    color: @ON_SIGNAL@;
    border: @BORDER@ solid @SIGNAL@;
}
QPushButton#Primary:hover, QPushButton#PrimaryMini:hover {
    background: @SIGNAL_INK@;
    border-color: @SIGNAL_INK@;
}
QPushButton#Danger {
    background: transparent;
    color: @DANGER@;
    border: @BORDER@ solid @DANGER@;
}
QPushButton#Danger:hover {
    background: @SURFACE_SUNKEN@;
}
/* A variant's id selector outranks a bare QPushButton:focus rule, so each named
   variant repeats the 2px ring or keyboard users lose it on that action. */
QPushButton#Mini:focus, QPushButton#Primary:focus, QPushButton#PrimaryMini:focus,
QPushButton#Danger:focus, QToolButton#RailTool:focus {
    border: @BORDER_STRONG@ solid @FOCUS@;
}
QPushButton#Danger:disabled, QPushButton#Primary:disabled, QPushButton#PrimaryMini:disabled,
QPushButton#Mini:disabled, QPushButton#AccentMini:disabled {
    background: @SURFACE@;
    color: @INK3@;
    border-color: @LINE@;
}
QToolButton {
    background: transparent;
    color: @INK@;
    border: @BORDER@ solid transparent;
    font-family: @FONT_SANS@;
    @FS_2XS@
}
QToolButton:hover {
    background: @SURFACE_SUNKEN@;
    border-color: @LINE@;
}
QToolButton:checked {
    background: @SIGNAL_SOFT@;
    border-color: @SIGNAL@;
    color: @SIGNAL_INK@;
}
QToolButton:disabled {
    color: @INK3@;
}
QToolButton#RailTool {
    font-weight: 600;
    padding: 4px 0;
}
QToolButton#RailTool:checked {
    color: @SIGNAL_INK@;
}
QLineEdit {
    background: @SURFACE_RAISED@;
    color: @INK@;
    border: @BORDER@ solid @LINE_STRONG@;
    padding: 0 @SPACE2@;
    min-height: @CONTROL_XS@;
    selection-background-color: @SIGNAL@;
    selection-color: @ON_SIGNAL@;
    font-family: @FONT_SANS@;
    @FS_SM@
}
QLineEdit:disabled {
    background: @SURFACE@;
    color: @INK3@;
    border-color: @LINE@;
}
QLineEdit:focus {
    border: @BORDER_STRONG@ solid @FOCUS@;
}
QScrollArea#CanvasScroll {
    background: @SURFACE_SUNKEN@;
    border: 0;
}
QScrollArea, QScrollArea > QWidget > QWidget {
    background: transparent;
}
QScrollBar:vertical {
    background: @SURFACE_SUNKEN@;
    width: @SCROLLBAR@;
    margin: 0;
}
QScrollBar:horizontal {
    background: @SURFACE_SUNKEN@;
    height: @SCROLLBAR@;
    margin: 0;
}
QScrollBar::handle:vertical, QScrollBar::handle:horizontal {
    background: @LINE_STRONG@;
    min-height: 24px;
    min-width: 24px;
}
QScrollBar::handle:vertical:hover, QScrollBar::handle:horizontal:hover {
    background: @INK3@;
}
QScrollBar::add-line, QScrollBar::sub-line {
    width: 0;
    height: 0;
}
QScrollBar::add-page, QScrollBar::sub-page {
    background: transparent;
}
QMenu {
    background: @SURFACE_RAISED@;
    color: @INK@;
    border: @BORDER@ solid @LINE_STRONG@;
    padding: @SPACE1@;
}
QMenu::item {
    padding: @SPACE1@ @SPACE3@;
    min-height: @CONTROL_XS@;
}
QMenu::item:selected {
    background: @SIGNAL_SOFT@;
    color: @INK@;
}
QMenu::separator {
    height: @BORDER@;
    background: @LINE@;
    margin: @SPACE1@ 0;
}
QToolTip {
    background: @INK@;
    color: @ON_INK@;
    border: @BORDER@ solid @INK@;
    padding: @SPACE1@ @SPACE2@;
    font-family: @FONT_SANS@;
    @FS_XS@
}
QTreeWidget {
    background: @SURFACE@;
    border: 0;
    font-family: @FONT_SANS@;
    @FS_SM@
}
QTreeWidget::item {
    min-height: @CONTROL_SM@;
    padding: 0 @SPACE2@;
    border-bottom: @BORDER@ solid @LINE_SOFT@;
}
QTreeWidget::item:hover {
    background: @SURFACE_SUNKEN@;
}
QTreeWidget::item:selected {
    background: @SIGNAL_SOFT@;
    color: @INK@;
}
QTreeWidget:focus {
    border: @BORDER_STRONG@ solid @FOCUS@;
}
QHeaderView::section {
    background: @SURFACE_SUNKEN@;
    color: @INK3@;
    border: 0;
    border-bottom: @BORDER@ solid @LINE@;
    padding: @SPACE1@ @SPACE2@;
    font-family: @FONT_SANS@;
    font-weight: 600;
    @FS_2XS@
}
QDialog QPushButton, QMessageBox QPushButton {
    min-height: @CONTROL_SM@;
}
)QSS");

    const auto replaceAll = [&sheet](const QString &placeholder, const QString &value) {
        sheet.replace(placeholder, value);
    };

    for (const ColorBinding &binding : kColors)
        replaceAll(QString::fromLatin1(binding.placeholder),
                   qssColor(QString::fromLatin1(binding.token)));
    for (const SizeBinding &binding : kSizes) {
        const int value = pxInt(binding.token, 0);
        replaceAll(QString::fromLatin1(binding.placeholder),
                   value > 0 ? QStringLiteral("%1px").arg(value) : QStringLiteral("0px"));
    }
    for (const FontDecl &binding : kFontDecls)
        replaceAll(QString::fromLatin1(binding.placeholder),
                   fontDecl(binding.token));

    replaceAll(QStringLiteral("@FONT_DISPLAY@"), qssFamily("--d3-font-display"));
    replaceAll(QStringLiteral("@FONT_SANS@"), qssFamily("--d3-font-sans"));
    replaceAll(QStringLiteral("@FONT_NARROW@"), qssFamily("--d3-font-narrow"));
    replaceAll(QStringLiteral("@FONT_MONO@"), qssFamily("--d3-font-mono"));

    QRegularExpression emptyDecl(QStringLiteral("\\n\\s*font-size:\\s*;"));
    sheet.remove(emptyDecl);
    return sheet;
}

} // namespace

void setTheme(Theme newTheme)
{
    g_theme = newTheme;
}

Theme theme()
{
    return g_theme;
}

bool isDark()
{
    return g_theme == Theme::Terminal;
}

void toggleTheme()
{
    setTheme(isDark() ? Theme::Paper : Theme::Terminal);
}

QString token(std::string_view name)
{
    return tokenText(name);
}

QColor color(std::string_view name)
{
    const QString value = token(name).trimmed();
    if (value.isEmpty())
        return QColor();

    const QColor direct(value);
    if (direct.isValid())
        return direct;

    static const QRegularExpression rgbaPattern(
        QStringLiteral("^rgba?\\(\\s*(\\d+)\\s*,\\s*(\\d+)\\s*,\\s*(\\d+)\\s*(?:,\\s*([0-9.]+%?))?\\s*\\)$"));
    const QRegularExpressionMatch match = rgbaPattern.match(value);
    if (!match.hasMatch())
        return QColor();
    int alpha = 255;
    const QString alphaText = match.captured(4);
    if (!alphaText.isEmpty()) {
        if (alphaText.endsWith(QLatin1Char('%')))
            alpha = qRound(alphaText.chopped(1).toDouble() * 2.55);
        else {
            const double raw = alphaText.toDouble();
            alpha = raw <= 1.0 ? qRound(raw * 255.0) : qRound(raw);
        }
    }
    return QColor(match.captured(1).toInt(), match.captured(2).toInt(),
                  match.captured(3).toInt(), std::clamp(alpha, 0, 255));
}

QString cssColor(std::string_view name)
{
    const QColor value = color(name);
    if (!value.isValid())
        return QStringLiteral("transparent");
    if (value.alpha() == 255)
        return value.name(QColor::HexRgb);
    return QStringLiteral("rgba(%1, %2, %3, %4)")
        .arg(value.red())
        .arg(value.green())
        .arg(value.blue())
        .arg(QString::number(value.alphaF(), 'f', 3));
}

qreal px(std::string_view name, qreal fallback)
{
    QString value = token(name).trimmed();
    if (value.endsWith(QStringLiteral("px")))
        value.chop(2);
    bool ok = false;
    const qreal parsed = value.toDouble(&ok);
    return ok ? parsed : fallback;
}

int pxInt(std::string_view name, int fallback)
{
    return qRound(px(name, fallback));
}

int fontSize(std::string_view name, int fallback)
{
    QString value = token(name).trimmed();
    if (value.endsWith(QStringLiteral("px"))) {
        value.chop(2);
        bool ok = false;
        const int parsed = value.toInt(&ok);
        return ok ? parsed : fallback;
    }
    if (value.endsWith(QStringLiteral("rem"))) {
        value.chop(3);
        bool ok = false;
        const double parsed = value.toDouble(&ok);
        return ok ? qRound(parsed * 16.0) : fallback;
    }
    bool ok = false;
    const double parsed = value.toDouble(&ok);
    return ok ? qRound(parsed) : fallback;
}

QColor canvas() { return color("--d3-canvas"); }
QColor surface() { return color("--d3-surface"); }
QColor surfaceRaised() { return color("--d3-surface-raised"); }
QColor surfaceSunken() { return color("--d3-surface-sunken"); }
QColor ink() { return color("--d3-ink"); }
QColor ink2() { return color("--d3-ink-2"); }
QColor ink3() { return color("--d3-ink-3"); }
QColor line() { return color("--d3-line"); }
QColor lineStrong() { return color("--d3-line-strong"); }
QColor lineSoft() { return color("--d3-line-soft"); }
QColor signal() { return color("--d3-signal"); }
QColor signalInk() { return color("--d3-signal-ink"); }
QColor onSignal() { return color("--d3-on-signal"); }
QColor onInk() { return color("--d3-on-ink"); }
QColor brand() { return color("--d3-brand"); }
QColor success() { return color("--d3-success"); }
QColor warning() { return color("--d3-warning"); }
QColor danger() { return color("--d3-danger"); }
QColor focus() { return color("--d3-focus"); }
QColor overlay() { return color("--d3-overlay"); }

QFont displayFont(int pixelSize)
{
    return roleFont("--d3-font-display", pixelSize, QFont::Bold);
}

QFont sansFont(int pixelSize, bool bold)
{
    return roleFont("--d3-font-sans", pixelSize, bold ? QFont::DemiBold : QFont::Normal);
}

QFont narrowFont(int pixelSize, bool bold)
{
    return roleFont("--d3-font-narrow", pixelSize, bold ? QFont::DemiBold : QFont::Normal);
}

QFont monoFont(int pixelSize, bool bold)
{
    return roleFont("--d3-font-mono", pixelSize, bold ? QFont::DemiBold : QFont::Normal);
}

QString styleSheet(Theme requested)
{
    const Theme previous = g_theme;
    g_theme = requested;
    const QString sheet = buildStyleSheet();
    g_theme = previous;
    return sheet;
}

QString styleSheet()
{
    return buildStyleSheet();
}

} // namespace bugshot::ui::dndl
