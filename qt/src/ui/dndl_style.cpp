#include "dndl_style.h"

#include <QFontDatabase>
#include <QHash>
#include <QRegularExpression>
#include <QStringList>

#include <algorithm>
#include <cmath>

static void initDndlFontResources()
{
    Q_INIT_RESOURCE(fonts);
}

namespace bugshot::ui::dndl {
namespace {

Theme g_theme = Theme::Paper;

struct ColorBinding {
    const char *placeholder;
    const char *token;
};

constexpr ColorBinding kColors[] = {
    {"@CANVAS@", "--dndl-canvas"},
    {"@SURFACE@", "--dndl-surface"},
    {"@SURFACE_RAISED@", "--dndl-surface-raised"},
    {"@SURFACE_SUNKEN@", "--dndl-surface-sunken"},
    {"@SURFACE_INSET@", "--dndl-surface-inset"},
    {"@INK@", "--dndl-ink"},
    {"@INK2@", "--dndl-ink-secondary"},
    {"@INK3@", "--dndl-ink-muted"},
    {"@INK_SUBTLE@", "--dndl-ink-subtle"},
    {"@INK_DISABLED@", "--dndl-ink-disabled"},
    {"@LINE@", "--dndl-line"},
    {"@LINE_SOFT@", "--dndl-line-soft"},
    {"@LINE_STRONG@", "--dndl-line-strong"},
    {"@ACCENT@", "--dndl-accent"},
    {"@ACCENT_SOFT@", "--dndl-accent-soft"},
    {"@ACCENT_HOVER@", "--dndl-accent-hover"},
    {"@LINK@", "--dndl-link"},
    {"@PRIMARY@", "--dndl-primary"},
    {"@PRIMARY_HOVER@", "--dndl-primary-hover"},
    {"@ON_PRIMARY@", "--dndl-on-primary"},
    {"@ON_ACCENT@", "--dndl-accent-fg"},
    {"@HEADER_BG@", "--dndl-header-bg"},
    {"@HEADER_INK@", "--dndl-header-ink"},
    {"@HEADER_MUTED@", "--dndl-header-muted"},
    {"@HEADER_LINE@", "--dndl-header-line"},
    {"@HEADER_SURFACE@", "--dndl-header-surface"},
    {"@HEADER_SURFACE_HOVER@", "--dndl-header-surface-hover"},
    {"@HEADER_BLUE@", "--dndl-header-blue"},
    {"@HEADER_CYAN@", "--dndl-header-cyan"},
    {"@HEADER_YELLOW@", "--dndl-header-yellow"},
    {"@YELLOW@", "--dndl-yellow"},
    {"@YELLOW_600@", "--dndl-yellow-600"},
    {"@ON_YELLOW@", "--dndl-on-yellow"},
    {"@DANGER@", "--dndl-danger"},
    {"@DANGER_FILL@", "--dndl-danger-fill"},
    {"@DANGER_SOFT@", "--dndl-danger-soft"},
    {"@ON_DANGER@", "--dndl-on-danger"},
    {"@HOVER@", "--dndl-hover"},
    {"@FOCUS@", "--dndl-focus"},
    {"@SELECTION@", "--dndl-selection"},
    {"@SCROLLBAR@", "--dndl-scrollbar"},
    {"@BLACK@", "--dndl-black"},
    {"@PANEL_HEAD_BG@", "--dndl-panel-head-bg"},
    {"@PANEL_HEAD_INK@", "--dndl-panel-head-ink"},
};

struct SizeBinding {
    const char *placeholder;
    const char *token;
};

constexpr SizeBinding kSizes[] = {
    {"@SPACE1@", "--dndl-space-1"},
    {"@SPACE2@", "--dndl-space-2"},
    {"@SPACE3@", "--dndl-space-3"},
    {"@SPACE4@", "--dndl-space-4"},
    {"@SPACE5@", "--dndl-space-5"},
    {"@SPACE6@", "--dndl-space-6"},
    {"@SPACE7@", "--dndl-space-7"},
    {"@SPACE8@", "--dndl-space-8"},
    {"@BORDER@", "--dndl-border"},
    {"@BAR@", "--dndl-bar"},
    {"@FOCUS_RING@", "--dndl-focus-ring"},
    {"@CONTROL_XS@", "--dndl-control-xs"},
    {"@CONTROL_SM@", "--dndl-control-sm"},
    {"@CONTROL_MD@", "--dndl-control-md"},
    {"@CONTROL_LG@", "--dndl-control-lg"},
    {"@CONTROL_XL@", "--dndl-control-xl"},
};

// Font sizes are emitted as whole declarations so a missing token never leaves
// an empty "font-size: ;" rule behind.
struct FontDecl {
    const char *placeholder;
    const char *token;
};

constexpr FontDecl kFontDecls[] = {
    {"@FS_11@", "--dndl-fs-11"},
    {"@FS_12@", "--dndl-fs-12"},
    {"@FS_13@", "--dndl-fs-13"},
    {"@FS_14@", "--dndl-fs-14"},
    {"@FS_15@", "--dndl-fs-15"},
    {"@FS_16@", "--dndl-fs-16"},
    {"@FS_17@", "--dndl-fs-17"},
    {"@FS_18@", "--dndl-fs-18"},
    {"@FS_20@", "--dndl-fs-20"},
    {"@FS_22@", "--dndl-fs-22"},
    {"@FS_24@", "--dndl-fs-24"},
    {"@FS_26@", "--dndl-fs-26"},
    {"@FS_32@", "--dndl-fs-32"},
    {"@FS_40@", "--dndl-fs-40"},
    {"@FS_48@", "--dndl-fs-48"},
};

QString tokenText(std::string_view name)
{
    const std::string_view value = dndl4::value(name, isDark());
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

// Saira and IBM Plex Mono are bundled in fonts.qrc because the DNDL 4.0 type
// roles require them and they are not installed system-wide. Noto Sans SC is
// checked against the installed families and falls back down the token stack.
void ensureFonts()
{
    static const bool loaded = [] {
        initDndlFontResources();
        for (const char *path : {":/fonts/Saira-Regular.ttf", ":/fonts/Saira-SemiBold.ttf",
                                 ":/fonts/Saira-Bold.ttf", ":/fonts/Saira-ExtraBold.ttf",
                                 ":/fonts/IBMPlexMono-Regular.ttf"}) {
            QFontDatabase::addApplicationFont(QString::fromLatin1(path));
        }
        return true;
    }();
    (void)loaded;
}

// Qt does not walk the CSS font stack, so the stack from the token is resolved
// once against the families available to this process.
QString resolvedFamily(std::string_view tokenName)
{
    ensureFonts();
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
        chosen = QStringLiteral("Microsoft YaHei");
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
    background: @HEADER_BG@;
    border-bottom: @BORDER@ solid @HEADER_BG@;
}
QFrame#Header QLabel {
    color: @HEADER_INK@;
    background: transparent;
}
QLabel#Wordmark {
    font-family: @FONT_DISPLAY@;
    @FS_20@
    font-weight: 800;
    color: @HEADER_INK@;
}
QLabel#HeaderTag {
    font-family: @FONT_MONO@;
    @FS_11@
    color: @HEADER_MUTED@;
}
QLabel#HeaderKicker {
    font-family: @FONT_SANS@;
    @FS_11@
    font-weight: 600;
    color: @HEADER_MUTED@;
}
QFrame#HeaderBrand {
    background: @HEADER_YELLOW@;
    border: 0;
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
QFrame#LibraryList, QFrame#LibraryDetail {
    background: @SURFACE@;
    border: @BORDER@ solid @LINE@;
}
QFrame#ConfirmPanel {
    background: @SURFACE_SUNKEN@;
    border: @BORDER@ solid @DANGER@;
    border-left: @BAR@ solid @DANGER@;
}
QFrame#EmptyPanel {
    background: @SURFACE@;
    border: @BORDER@ solid @LINE_STRONG@;
    border-top: @BAR@ solid @ACCENT@;
}
QLabel {
    background: transparent;
}
QLabel#Kicker {
    font-family: @FONT_SANS@;
    color: @INK3@;
    @FS_12@
    font-weight: 600;
}
QLabel#SectionTitle {
    font-family: @FONT_SANS@;
    color: @INK@;
    @FS_12@
    font-weight: 700;
    border-left: @BAR@ solid @ACCENT@;
    padding-left: @SPACE2@;
}
QLabel#Mono {
    font-family: @FONT_MONO@;
    color: @INK2@;
    @FS_12@
}
QLabel#Digit {
    font-family: @FONT_DISPLAY@;
    color: @INK@;
    @FS_13@
    font-weight: 600;
}
QLabel#Source {
    font-family: @FONT_DISPLAY@;
    color: @INK@;
    @FS_18@
    font-weight: 700;
}
QLabel#LibraryTitle {
    font-family: @FONT_DISPLAY@;
    color: @INK@;
    @FS_32@
    font-weight: 700;
}
QLabel#LibraryEmptyTitle {
    font-family: @FONT_DISPLAY@;
    color: @INK2@;
    @FS_20@
    font-weight: 700;
}
QLabel#Preview {
    background: @SURFACE_SUNKEN@;
    border: @BORDER@ solid @LINE@;
}
QLabel#DangerText {
    color: @DANGER@;
    @FS_12@
}
QLabel#StatusDot {
    background: @ACCENT@;
    border: 0;
    min-width: 8px;
    max-width: 8px;
    min-height: 8px;
    max-height: 8px;
}
QLabel#StatusDot[tone="danger"] {
    background: @DANGER@;
}
QLabel#StatusDot[tone="warning"] {
    background: @YELLOW@;
}
QPushButton {
    background: @SURFACE_RAISED@;
    color: @INK@;
    border: @BORDER@ solid @LINE_STRONG@;
    padding: 0 @SPACE3@;
    min-height: @CONTROL_SM@;
    font-family: @FONT_SANS@;
    font-weight: 600;
    @FS_13@
}
QPushButton:hover {
    background: @HOVER@;
    border-color: @INK3@;
}
QPushButton:pressed {
    background: @SURFACE_SUNKEN@;
}
QPushButton:disabled {
    background: @SURFACE@;
    color: @INK_DISABLED@;
    border-color: @LINE@;
}
QPushButton#Mini {
    background: transparent;
    min-height: @CONTROL_XS@;
    padding: 0 @SPACE2@;
}
QPushButton#Secondary {
    background: transparent;
    color: @INK@;
    border: @BORDER@ solid @LINE_STRONG@;
}
QPushButton#Secondary:hover {
    background: @ACCENT_SOFT@;
    border-color: @ACCENT@;
}
QPushButton#Primary {
    background: @PRIMARY@;
    color: @ON_PRIMARY@;
    border: @BORDER@ solid @PRIMARY@;
}
QPushButton#Primary:hover {
    background: @PRIMARY_HOVER@;
    border-color: @PRIMARY_HOVER@;
}
QPushButton#Danger {
    background: transparent;
    color: @DANGER@;
    border: @BORDER@ solid @DANGER@;
}
QPushButton#Danger:hover {
    background: @DANGER_SOFT@;
}
QPushButton#HeaderButton {
    background: transparent;
    color: @HEADER_INK@;
    border: @BORDER@ solid @HEADER_LINE@;
    min-height: @CONTROL_SM@;
    padding: 0 @SPACE3@;
    font-family: @FONT_SANS@;
    font-weight: 600;
    @FS_13@
}
QPushButton#HeaderButton:hover {
    background: @HEADER_SURFACE_HOVER@;
    border-color: @HEADER_MUTED@;
}
QPushButton#HeaderButton:pressed {
    background: @HEADER_SURFACE@;
}
QPushButton#HeaderPrimary {
    background: @HEADER_YELLOW@;
    color: @ON_YELLOW@;
    border: @BORDER@ solid @HEADER_YELLOW@;
    min-height: @CONTROL_SM@;
    padding: 0 @SPACE3@;
    font-family: @FONT_SANS@;
    font-weight: 700;
    @FS_13@
}
QPushButton#HeaderPrimary:hover {
    background: @YELLOW_600@;
    border-color: @YELLOW_600@;
}
QPushButton#HeaderPrimary:pressed {
    background: @YELLOW@;
}
QToolButton#HeaderIcon {
    background: transparent;
    border: @BORDER@ solid transparent;
    padding: 0;
    min-height: @CONTROL_SM@;
    max-height: @CONTROL_SM@;
    min-width: @CONTROL_SM@;
    max-width: @CONTROL_SM@;
}
QToolButton#HeaderIcon:hover {
    background: @HEADER_SURFACE_HOVER@;
    border-color: @HEADER_LINE@;
}
QToolButton#HeaderIcon:disabled {
    background: transparent;
    border-color: transparent;
    color: @HEADER_MUTED@;
}
QPushButton:focus, QPushButton#Mini:focus, QPushButton#Secondary:focus,
QPushButton#Primary:focus, QPushButton#Danger:focus,
QPushButton#HeaderButton:focus, QPushButton#HeaderPrimary:focus,
QToolButton#HeaderIcon:focus {
    border: @FOCUS_RING@ solid @FOCUS@;
}
QPushButton:disabled, QPushButton#Mini:disabled, QPushButton#Secondary:disabled,
QPushButton#Primary:disabled, QPushButton#Danger:disabled,
QPushButton#CancelDeleteButton:disabled, QPushButton#ConfirmDeleteButton:disabled {
    background: @SURFACE@;
    color: @INK_DISABLED@;
    border-color: @LINE@;
}
QPushButton#HeaderButton:disabled, QPushButton#HeaderPrimary:disabled, QToolButton#HeaderIcon:disabled {
    background: transparent;
    color: @HEADER_MUTED@;
    border-color: @HEADER_LINE@;
}
QToolButton {
    background: transparent;
    color: @INK@;
    border: @BORDER@ solid transparent;
    font-family: @FONT_SANS@;
    @FS_12@
}
QToolButton:hover {
    background: @HOVER@;
    border-color: @LINE@;
}
QToolButton:checked {
    background: @ACCENT_SOFT@;
    border-color: @ACCENT@;
    color: @LINK@;
}
QToolButton:disabled {
    color: @INK_DISABLED@;
}
QToolButton#RailTool {
    background: transparent;
    color: @INK2@;
    border: 0;
    border-left: @BAR@ solid transparent;
    padding: 0 0 0 @SPACE3@;
    font-family: @FONT_SANS@;
    font-weight: 600;
    @FS_13@
    text-align: left;
}
QToolButton#RailTool:hover {
    background: @HOVER@;
    color: @INK@;
}
QToolButton#RailTool:checked {
    background: @ACCENT_SOFT@;
    color: @LINK@;
    border-left: @BAR@ solid @ACCENT@;
}
QToolButton#RailTool:disabled {
    color: @INK_DISABLED@;
}
QToolButton#RailTool:focus {
    border: @FOCUS_RING@ solid @FOCUS@;
    border-left: @BAR@ solid @FOCUS@;
}
QToolButton#RailTool:checked:focus {
    border: @FOCUS_RING@ solid @FOCUS@;
    border-left: @BAR@ solid @ACCENT@;
}
QToolButton:focus {
    border: @FOCUS_RING@ solid @FOCUS@;
}
QLineEdit {
    background: @SURFACE_RAISED@;
    color: @INK@;
    border: @BORDER@ solid @LINE_STRONG@;
    padding: 0 @SPACE2@;
    min-height: @CONTROL_MD@;
    selection-background-color: @SELECTION@;
    selection-color: @INK@;
    font-family: @FONT_SANS@;
    @FS_13@
}
QLineEdit:disabled {
    background: @SURFACE@;
    color: @INK_DISABLED@;
    border-color: @LINE@;
}
QLineEdit:focus {
    border: @FOCUS_RING@ solid @FOCUS@;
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
    width: @SPACE3@;
    margin: 0;
}
QScrollBar:horizontal {
    background: @SURFACE_SUNKEN@;
    height: @SPACE3@;
    margin: 0;
}
QScrollBar::handle:vertical, QScrollBar::handle:horizontal {
    background: @SCROLLBAR@;
    min-height: @CONTROL_XS@;
    min-width: @CONTROL_XS@;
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
    font-family: @FONT_SANS@;
    @FS_13@
}
QMenu::item {
    padding: @SPACE1@ @SPACE3@;
    min-height: @CONTROL_SM@;
}
QMenu::item:selected {
    background: @ACCENT_SOFT@;
    color: @INK@;
}
QMenu::item:disabled {
    color: @INK_DISABLED@;
}
QMenu::separator {
    height: @BORDER@;
    background: @LINE@;
    margin: @SPACE1@ 0;
}
QToolTip {
    background: @HEADER_BG@;
    color: @HEADER_INK@;
    border: @BORDER@ solid @HEADER_LINE@;
    padding: @SPACE1@ @SPACE2@;
    font-family: @FONT_SANS@;
    @FS_12@
}
QTreeWidget {
    background: @SURFACE@;
    border: 0;
    font-family: @FONT_SANS@;
    @FS_13@
}
QTreeWidget::item {
    min-height: @CONTROL_SM@;
    padding: 0 @SPACE2@;
    border-bottom: @BORDER@ solid @LINE_SOFT@;
}
QTreeWidget::item:hover {
    background: @HOVER@;
}
QTreeWidget::item:selected {
    background: @ACCENT_SOFT@;
    color: @LINK@;
}
QTreeWidget:focus {
    border: @FOCUS_RING@ solid @FOCUS@;
}
QHeaderView::section {
    background: @SURFACE_SUNKEN@;
    color: @INK3@;
    border: 0;
    border-bottom: @BORDER@ solid @LINE@;
    padding: @SPACE1@ @SPACE2@;
    font-family: @FONT_SANS@;
    font-weight: 600;
    @FS_12@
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
        const qreal value = px(binding.token, 0.0);
        replaceAll(QString::fromLatin1(binding.placeholder),
                   value > 0.0 ? QStringLiteral("%1px").arg(value) : QStringLiteral("0px"));
    }
    for (const FontDecl &binding : kFontDecls)
        replaceAll(QString::fromLatin1(binding.placeholder),
                   fontDecl(binding.token));

    replaceAll(QStringLiteral("@FONT_DISPLAY@"), qssFamily("--dndl-font-display"));
    replaceAll(QStringLiteral("@FONT_SANS@"), qssFamily("--dndl-font-sans"));
    replaceAll(QStringLiteral("@FONT_MONO@"), qssFamily("--dndl-font-mono"));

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

QColor canvas() { return color("--dndl-canvas"); }
QColor surface() { return color("--dndl-surface"); }
QColor surfaceRaised() { return color("--dndl-surface-raised"); }
QColor surfaceSunken() { return color("--dndl-surface-sunken"); }
QColor surfaceInset() { return color("--dndl-surface-inset"); }
QColor ink() { return color("--dndl-ink"); }
QColor ink2() { return color("--dndl-ink-secondary"); }
QColor ink3() { return color("--dndl-ink-muted"); }
QColor inkSubtle() { return color("--dndl-ink-subtle"); }
QColor inkDisabled() { return color("--dndl-ink-disabled"); }
QColor line() { return color("--dndl-line"); }
QColor lineStrong() { return color("--dndl-line-strong"); }
QColor lineSoft() { return color("--dndl-line-soft"); }
QColor accent() { return color("--dndl-accent"); }
QColor accentSoft() { return color("--dndl-accent-soft"); }
QColor accentHover() { return color("--dndl-accent-hover"); }
QColor link() { return color("--dndl-link"); }
QColor linkHover() { return color("--dndl-link-hover"); }
QColor primary() { return color("--dndl-primary"); }
QColor primaryHover() { return color("--dndl-primary-hover"); }
QColor onPrimary() { return color("--dndl-on-primary"); }
QColor onAccent() { return color("--dndl-accent-fg"); }
QColor headerBg() { return color("--dndl-header-bg"); }
QColor headerInk() { return color("--dndl-header-ink"); }
QColor headerMuted() { return color("--dndl-header-muted"); }
QColor headerLine() { return color("--dndl-header-line"); }
QColor headerSurface() { return color("--dndl-header-surface"); }
QColor headerSurfaceHover() { return color("--dndl-header-surface-hover"); }
QColor headerBlue() { return color("--dndl-header-blue"); }
QColor headerCyan() { return color("--dndl-header-cyan"); }
QColor headerYellow() { return color("--dndl-header-yellow"); }
QColor yellow() { return color("--dndl-yellow"); }
QColor yellow600() { return color("--dndl-yellow-600"); }
QColor onYellow() { return color("--dndl-on-yellow"); }
QColor success() { return color("--dndl-success"); }
QColor warning() { return color("--dndl-warning"); }
QColor danger() { return color("--dndl-danger"); }
QColor dangerFill() { return color("--dndl-danger-fill"); }
QColor onDanger() { return color("--dndl-on-danger"); }
QColor focus() { return color("--dndl-focus"); }
QColor overlay() { return color("--dndl-overlay"); }
QColor selection() { return color("--dndl-selection"); }
QColor scrollbar() { return color("--dndl-scrollbar"); }
QColor black() { return color("--dndl-black"); }
QColor panelHeadBg() { return color("--dndl-panel-head-bg"); }
QColor panelHeadInk() { return color("--dndl-panel-head-ink"); }

QFont displayFont(int pixelSize, bool heavy)
{
    return roleFont("--dndl-font-display", pixelSize, heavy ? QFont::ExtraBold : QFont::Bold);
}

QFont sansFont(int pixelSize, bool bold)
{
    return roleFont("--dndl-font-sans", pixelSize, bold ? QFont::DemiBold : QFont::Normal);
}

QFont narrowFont(int pixelSize, bool bold)
{
    return displayFont(pixelSize, bold);
}

QFont monoFont(int pixelSize, bool bold)
{
    return roleFont("--dndl-font-mono", pixelSize, bold ? QFont::DemiBold : QFont::Normal);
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
