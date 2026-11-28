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

bool colorsEqual(const ThemeColors &a, const ThemeColors &b) {
    return a.isDark == b.isDark &&
           a.accent == b.accent &&
           a.background == b.background &&
           a.sidebarBg == b.sidebarBg &&
           a.surface == b.surface &&
           a.surfaceElevated == b.surfaceElevated &&
           a.foreground == b.foreground &&
           a.muted == b.muted &&
           a.border == b.border;
}

} // namespace

Theme::Theme(const QString &directory, QObject *parent, const QString &hyprctl)
    : QObject(parent),
      m_directory(directory.isEmpty() ? QDir::homePath() + "/.local/state/omarchy/current" : directory) {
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
    return {"omarchy", "dayone-dark", "dayone-light", "sepia", "nord"};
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

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return colors;

    const QString text = QString::fromUtf8(file.readAll());
    const QString mode = extractTomlString(text, "mode").toLower();
    if (mode == "light")
        colors.isDark = false;
    else if (mode == "dark")
        colors.isDark = true;

    auto pick = [&](const QString &primary, const QString &fallback = {}) -> QString {
        QString v = extractTomlHex(text, primary);
        if (v.isEmpty() && !fallback.isEmpty())
            v = extractTomlHex(text, fallback);
        return v;
    };

    if (const QString v = pick("accent"); !v.isEmpty()) colors.accent = v;
    if (const QString v = pick("background", "bg"); !v.isEmpty()) colors.background = v;
    if (const QString v = pick("dark_bg", "darker_bg"); !v.isEmpty()) colors.sidebarBg = v;
    else colors.sidebarBg = QColor(colors.background).darker(colors.isDark ? 115 : 104).name();

    if (const QString v = pick("lighter_bg", "selection"); !v.isEmpty()) {
        colors.surfaceElevated = v;
        colors.border = v;
    }
    const QColor bg(colors.background);
    colors.surface = colors.isDark ? bg.lighter(115).name() : bg.darker(102).name();

    if (const QString v = pick("foreground", "fg"); !v.isEmpty()) colors.foreground = v;
    if (const QString v = pick("dark_fg", "muted"); !v.isEmpty()) colors.muted = v;

    return colors;
}

ThemeColors Theme::presetColors(const QString &preset) {
    if (preset == "dayone-dark") {
        return {true, "#4da6ff", "#17191e", "#111317", "#1d2027", "#282c36", "#eaedf3", "#8b93a5", "#2d323e"};
    }
    if (preset == "dayone-light") {
        return {false, "#2b82d9", "#ffffff", "#f4f6f9", "#f9fafc", "#eaeff5", "#1c222b", "#647082", "#dde3ec"};
    }
    if (preset == "sepia") {
        return {false, "#b4632c", "#f7f1e3", "#ede3ce", "#fcf8ee", "#e5d7be", "#3b2f24", "#7b6855", "#dfd0b6"};
    }
    if (preset == "nord") {
        return {true, "#88c0d0", "#2e3440", "#242933", "#3b4252", "#434c5e", "#eceff4", "#9aa5b8", "#4c566a"};
    }
    return {};
}

// Black or white, whichever reads on the accent (WCAG relative luminance).
QString Theme::accentForeground() const {
    const QColor c(m_colors.accent);
    auto linear = [](double v) { return v <= .04045 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4); };
    const double luminance = .2126 * linear(c.redF()) + .7152 * linear(c.greenF()) + .0722 * linear(c.blueF());
    return luminance > .179 ? "black" : "white";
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
