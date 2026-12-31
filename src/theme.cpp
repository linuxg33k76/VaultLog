// Theme watching follows Omacut (MIT, David Heinemeier Hansson).
#include "theme.h"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>
#include <cmath>

namespace {

QString extractTomlString(const QString &text, const QString &key) {
    const QRegularExpression re(
        QStringLiteral(R"re(^\s*%1\s*=\s*["']([^"']+)["'])re").arg(QRegularExpression::escape(key)),
        QRegularExpression::MultilineOption);
    const auto m = re.match(text);
    return m.hasMatch() ? m.captured(1).trimmed() : QString();
}

QString extractTomlHex(const QString &text, const QString &key) {
    const QString val = extractTomlString(text, key);
    static const QRegularExpression hexRe("^#[0-9a-fA-F]{6}$");
    return hexRe.match(val).hasMatch() ? val : QString();
}

QColor blendColors(const QColor &a, const QColor &b, double t) {
    const double u = 1.0 - t;
    return QColor::fromRgbF(
        a.redF() * u + b.redF() * t,
        a.greenF() * u + b.greenF() * t,
        a.blueF() * u + b.blueF() * t);
}

QString contrastTextFor(const QString &bgHex) {
    const QColor c(bgHex);
    auto linear = [](double v) { return v <= .04045 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4); };
    const double luminance = .2126 * linear(c.redF()) + .7152 * linear(c.greenF()) + .0722 * linear(c.blueF());
    return luminance > .179 ? QStringLiteral("black") : QStringLiteral("white");
}

bool colorsEqual(const ThemeColors &a, const ThemeColors &b) {
    return a.isDark == b.isDark &&
           a.accent == b.accent &&
           a.background == b.background &&
           a.sidebarBg == b.sidebarBg &&
           a.surface == b.surface &&
           a.surfaceElevated == b.surfaceElevated &&
           a.foreground == b.foreground &&
           a.muted == b.muted &&
           a.border == b.border &&
           a.brown == b.brown &&
           a.selection == b.selection &&
           a.red == b.red &&
           a.orange == b.orange &&
           a.yellow == b.yellow &&
           a.green == b.green;
}

} // namespace

Theme::Theme(const QString &directory, QObject *parent, const QString &hyprctl)
    : QObject(parent),
      m_directory(directory.isEmpty() ? QDir::homePath() + "/.local/state/omarchy/current" : directory) {
    m_reducedMotion = (qEnvironmentVariableIntValue("PREFERS_REDUCED_MOTION") == 1)
                      || (qEnvironmentVariableIntValue("REDUCED_MOTION") == 1)
                      || (qEnvironmentVariableIntValue("QT_QUICK_CONTROLS_REDUCED_MOTION") == 1);
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(80);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_debounce.start(); });
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_debounce.start(); });
    connect(&m_debounce, &QTimer::timeout, this, &Theme::reload);

    m_hyprctl = !hyprctl.isEmpty() ? hyprctl
              : directory.isEmpty() && !qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE")
                  ? QStandardPaths::findExecutable("hyprctl") : QString();
    m_roundingTimeout.setSingleShot(true);
    m_roundingTimeout.setInterval(500);
    connect(&m_roundingTimeout, &QTimer::timeout, &m_roundingProcess, &QProcess::kill);
    connect(&m_roundingProcess, &QProcess::errorOccurred, this, [this] { m_roundingTimeout.stop(); });
    connect(&m_roundingProcess, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        m_roundingTimeout.stop();
        const auto value = QJsonDocument::fromJson(m_roundingProcess.readAllStandardOutput()).object().value("int");
        if (code != 0 || status != QProcess::NormalExit || !value.isDouble() || value.toInt(-1) < 0)
            return;
        if (value.toInt() != m_radius) {
            m_radius = value.toInt();
            emit changed();
        }
    });
    m_roundingPoll.setInterval(1000);
    connect(&m_roundingPoll, &QTimer::timeout, this, &Theme::refreshRounding);
    if (!m_hyprctl.isEmpty())
        m_roundingPoll.start();
    reload();
}

Theme::~Theme() {
    if (m_roundingProcess.state() != QProcess::NotRunning) {
        m_roundingProcess.kill();
        m_roundingProcess.waitForFinished(1000);
    }
}

void Theme::setPreset(const QString &preset) {
    const QString normalized = availablePresets().contains(preset) ? preset : QStringLiteral("omarchy");
    if (normalized == m_preset)
        return;
    m_preset = normalized;
    reload();
    emit changed();
}

QStringList Theme::availablePresets() const {
    return {"omarchy", "field-folio", "holotape", "dayone-dark", "dayone-light", "sepia", "nord"};
}

void Theme::setLeatherEnabled(bool enabled) {
    if (m_leatherEnabled == enabled)
        return;
    m_leatherEnabled = enabled;
    emit changed();
}

void Theme::setPageMode(const QString &mode) {
    const QString norm = (mode.trimmed().toLower() == "paper") ? QStringLiteral("paper") : QStringLiteral("slate");
    if (m_pageMode == norm)
        return;
    m_pageMode = norm;
    emit changed();
}

void Theme::setSpineStyle(const QString &style) {
    const QString norm = (style.trimmed().toLower() == "rings") ? QStringLiteral("rings") : QStringLiteral("bands");
    if (m_spineStyle == norm)
        return;
    m_spineStyle = norm;
    emit changed();
}

void Theme::setEditorFontStyle(const QString &style) {
    const QString lower = style.trimmed().toLower();
    const QString norm = (lower == "serif" || lower == "mono") ? lower : QStringLiteral("auto");
    if (m_editorFontStyle == norm)
        return;
    m_editorFontStyle = norm;
    emit changed();
}

void Theme::setScanlinesEnabled(bool enabled) {
    if (m_scanlinesEnabled == enabled)
        return;
    m_scanlinesEnabled = enabled;
    emit changed();
}

QString Theme::leatherDark() const {
    if (isHolotape())
        return QStringLiteral("#1d2422");
    if (!m_leatherEnabled)
        return m_colors.sidebarBg;
    if (!m_colors.isDark)
        return QStringLiteral("#2b1d14");
    const QColor base("#1e1610");
    return blendColors(base, QColor(m_colors.background), 0.24).name();
}

QString Theme::leatherPocket() const {
    if (isHolotape())
        return QStringLiteral("#171d1b");
    if (!m_leatherEnabled)
        return m_colors.sidebarBg;
    if (!m_colors.isDark)
        return QStringLiteral("#22160f");
    const QColor base("#15100c");
    return blendColors(base, QColor(m_colors.sidebarBg), 0.30).name();
}

QString Theme::leatherEdge() const {
    if (isHolotape())
        return QStringLiteral("#44534d");
    if (!m_leatherEnabled)
        return m_colors.border;
    return blendColors(QColor("#523b26"), QColor(m_colors.brown), 0.35).name();
}

QString Theme::stitchColor() const {
    if (isHolotape())
        return QStringLiteral("#e5a93c");
    if (!m_leatherEnabled)
        return m_colors.border;
    return blendColors(QColor(m_colors.brown).lighter(145), QColor(m_colors.accent), 0.18).name();
}

QString Theme::pageBg() const {
    return isPaperMode() ? QStringLiteral("#efe5cf") : m_colors.background;
}

QString Theme::pageSurface() const {
    return isPaperMode() ? QStringLiteral("#e5d8bc") : m_colors.surface;
}

QString Theme::pageCardBg() const {
    return isPaperMode() ? QStringLiteral("#faf4e8") : m_colors.surfaceElevated;
}

QString Theme::pageCardBorder() const {
    return isPaperMode() ? QStringLiteral("#c7b796") : pageBorder();
}

QString Theme::pageSelectedText() const {
    return isPaperMode() ? QStringLiteral("#f5efe0") : accentForeground();
}

QString Theme::warningBg() const {
    if (isPaperMode())
        return QStringLiteral("#f3e1c2");
    const QColor w(m_colors.orange);
    return QColor(w.red(), w.green(), w.blue(), 42).name(QColor::HexArgb);
}

QString Theme::dangerHover() const {
    return QColor(m_colors.red).darker(m_colors.isDark ? 118 : 112).name();
}

QString Theme::pageInk() const {
    return isPaperMode() ? QStringLiteral("#2b2117") : m_colors.foreground;
}

QString Theme::pageMuted() const {
    return isPaperMode() ? QStringLiteral("#6b5842") : m_colors.muted;
}

QString Theme::pageBorder() const {
    return isPaperMode() ? QStringLiteral("#c7b796") : m_colors.border;
}

QString Theme::pageRule() const {
    return isPaperMode() ? QStringLiteral("#d8cbb0") : QColor(m_colors.muted).darker(140).name();
}

QString Theme::pageMarginRule() const {
    return isPaperMode() ? QStringLiteral("#c48175") : QColor(m_colors.accent).darker(160).name();
}

QString Theme::pageAccent() const {
    if (isPaperMode()) {
        // Darken bright CRT accents slightly so text/links remain readable on parchment
        const QColor a(m_colors.accent);
        auto linear = [](double v) { return v <= .04045 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4); };
        const double lum = .2126 * linear(a.redF()) + .7152 * linear(a.greenF()) + .0722 * linear(a.blueF());
        return lum > 0.35 ? blendColors(a, QColor("#2a1e12"), 0.50).name() : m_colors.accent;
    }
    return m_colors.accent;
}

QString Theme::editorFontFamily() const {
    if (m_editorFontStyle == QLatin1String("serif"))
        return QStringLiteral("Liberation Serif");
    if (m_editorFontStyle == QLatin1String("mono"))
        return QStringLiteral("iA Writer Mono S");
    return isPaperMode() ? QStringLiteral("Liberation Serif") : QStringLiteral("JetBrainsMono Nerd Font");
}

QString Theme::titleFontFamily() const {
    if (m_editorFontStyle == QLatin1String("mono"))
        return QStringLiteral("JetBrainsMono Nerd Font");
    if (m_editorFontStyle == QLatin1String("serif"))
        return QStringLiteral("Liberation Serif");
    return isPaperMode() ? QStringLiteral("Liberation Serif") : QStringLiteral("JetBrainsMono Nerd Font");
}

void Theme::refreshRounding() {
    if (m_hyprctl.isEmpty() || m_roundingProcess.state() != QProcess::NotRunning)
        return;
    m_roundingProcess.start(m_hyprctl, {"-j", "getoption", "decoration:rounding"});
    m_roundingTimeout.start();
}

QString Theme::readAccent(const QString &path) {
    QFile file(path);
    if (file.open(QIODevice::ReadOnly)) {
        const QString accent = extractTomlHex(QString::fromUtf8(file.readAll()), "accent");
        if (!accent.isEmpty())
            return accent;
    }
    return "#FFD60A";
}

ThemeColors Theme::readOmarchyColors(const QString &path) {
    ThemeColors colors;
    colors.accent = "#FFD60A";
    colors.background = "#0e0e10";
    colors.sidebarBg = "#09090b";
    colors.surface = "#151519";
    colors.surfaceElevated = "#202026";
    colors.foreground = "#e6e6e8";
    colors.muted = "#8e8e96";
    colors.border = "#27272e";
    colors.brown = "#7d5b28";
    colors.selection = "#2b2b34";
    colors.red = "#ff5e57";
    colors.orange = "#ffa63b";
    colors.yellow = "#ffe055";
    colors.green = "#42f59e";

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return colors;

    const QString text = QString::fromUtf8(file.readAll());
    const QString mode = extractTomlString(text, "mode").toLower();
    if (mode == "light")
        colors.isDark = false;
    else if (mode == "dark")
        colors.isDark = true;

    auto pick = [&](const QString &primary, const QString &fallback = {}, const QString &fallback2 = {}) -> QString {
        QString v = extractTomlHex(text, primary);
        if (v.isEmpty() && !fallback.isEmpty())
            v = extractTomlHex(text, fallback);
        if (v.isEmpty() && !fallback2.isEmpty())
            v = extractTomlHex(text, fallback2);
        return v;
    };

    if (const QString v = pick("accent"); !v.isEmpty()) colors.accent = v;
    if (const QString v = pick("background", "bg"); !v.isEmpty()) colors.background = v;
    if (const QString v = pick("dark_background", "dark_bg", "darker_background"); !v.isEmpty())
        colors.sidebarBg = v;
    else if (const QString v = pick("darker_bg"); !v.isEmpty())
        colors.sidebarBg = v;
    else
        colors.sidebarBg = QColor(colors.background).darker(colors.isDark ? 115 : 104).name();

    if (const QString v = pick("lighter_background", "lighter_bg", "selection"); !v.isEmpty()) {
        colors.surfaceElevated = v;
        colors.border = pick("muted", "selection", "lighter_background");
        if (colors.border.isEmpty())
            colors.border = v;
    }
    const QColor bg(colors.background);
    if (const QString v = pick("lighter_background", "lighter_bg"); !v.isEmpty())
        colors.surface = blendColors(bg, QColor(v), 0.55).name();
    else
        colors.surface = colors.isDark ? bg.lighter(115).name() : bg.darker(102).name();

    if (const QString v = pick("foreground", "fg"); !v.isEmpty()) colors.foreground = v;
    if (const QString v = pick("dark_foreground", "dark_fg", "muted"); !v.isEmpty()) colors.muted = v;
    if (const QString v = pick("selection"); !v.isEmpty()) colors.selection = v;
    if (const QString v = pick("brown"); !v.isEmpty()) colors.brown = v;
    if (const QString v = pick("red"); !v.isEmpty()) colors.red = v;
    if (const QString v = pick("orange"); !v.isEmpty()) colors.orange = v;
    if (const QString v = pick("yellow"); !v.isEmpty()) colors.yellow = v;
    if (const QString v = pick("green"); !v.isEmpty()) colors.green = v;

    return colors;
}

ThemeColors Theme::presetColors(const QString &preset) {
    if (preset == "field-folio") {
        return {true, "#c49a52", "#1a1410", "#130e0b", "#211914", "#2e231c", "#eadbc2", "#a08b70", "#4f3b28",
                "#8c6223", "#3d2c1e", "#e06c5c", "#e09f3e", "#f0cf65", "#7ec482"};
    }
    if (preset == "holotape") {
        return {true, "#e5a93c", "#141918", "#1c2220", "#1d2523", "#2a3431", "#b9f2c8", "#7aa38b", "#44534d",
                "#8f6224", "#264236", "#e06253", "#e5a93c", "#f2d06b", "#62e08a"};
    }
    if (preset == "dayone-dark") {
        return {true, "#4da6ff", "#17191e", "#111317", "#1d2027", "#282c36", "#eaedf3", "#8b93a5", "#2d323e",
                "#7d5b28", "#23364d", "#ff5e57", "#ffa63b", "#ffe055", "#42f59e"};
    }
    if (preset == "dayone-light") {
        return {false, "#1a69bd", "#ffffff", "#f4f6f9", "#f9fafc", "#eaeff5", "#1c222b", "#525e6f", "#dde3ec",
                "#8c6223", "#d4e6fa", "#c0392b", "#a0550c", "#c9971c", "#1b7a46"};
    }
    if (preset == "sepia") {
        return {false, "#8f491e", "#f7f1e3", "#ede3ce", "#fcf8ee", "#e5d7be", "#3b2f24", "#5c4c3d", "#dfd0b6",
                "#8c5219", "#dfd0b6", "#a63325", "#8f4c10", "#b88a1e", "#3b6129"};
    }
    if (preset == "nord") {
        return {true, "#93cad9", "#2e3440", "#242933", "#3b4252", "#434c5e", "#eceff4", "#b4bfd1", "#4c566a",
                "#7d5b28", "#434c5e", "#e08189", "#dca089", "#ebcb8b", "#a3be8c"};
    }
    return {};
}

// Black or white, whichever reads on the color (WCAG relative luminance).
QString Theme::accentForeground() const {
    return contrastTextFor(m_colors.accent);
}

QString Theme::dangerForeground() const {
    return contrastTextFor(m_colors.red);
}

QString Theme::warningForeground() const {
    return contrastTextFor(m_colors.orange);
}

void Theme::reload() {
    refreshRounding();
    const auto paths = m_watcher.files() + m_watcher.directories();
    if (!paths.isEmpty())
        m_watcher.removePaths(paths);

    QString ancestor = m_directory;
    while (!QFileInfo::exists(ancestor) && ancestor != "/")
        ancestor = QFileInfo(ancestor).absolutePath();
    QStringList candidates{ancestor, QFileInfo(ancestor).absolutePath(), m_directory,
                           m_directory + "/theme", m_directory + "/theme/colors.toml"};
    candidates.removeDuplicates();
    for (const auto &path : candidates)
        if (QFileInfo::exists(path))
            m_watcher.addPath(path);

    const ThemeColors next = (m_preset == "omarchy")
        ? readOmarchyColors(m_directory + "/theme/colors.toml")
        : presetColors(m_preset);

    if (!colorsEqual(next, m_colors)) {
        m_colors = next;
        emit changed();
    }
}
