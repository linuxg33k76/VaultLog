#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QProcess>
#include <QStringList>
#include <QTimer>

struct ThemeColors {
    bool isDark = true;
    QString accent = "#6e81c3";
    QString background = "#111322";
    QString sidebarBg = "#0d0e1a";
    QString surface = "#181a29";
    QString surfaceElevated = "#292b38";
    QString foreground = "#D0DADC";
    QString muted = "#9ca4a5";
    QString border = "#292b38";
};

class Theme : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString preset READ preset WRITE setPreset NOTIFY changed)
    Q_PROPERTY(QStringList availablePresets READ availablePresets CONSTANT)
    Q_PROPERTY(bool isDark READ isDark NOTIFY changed)
    Q_PROPERTY(QString accent READ accent NOTIFY changed)
    Q_PROPERTY(QString accentForeground READ accentForeground NOTIFY changed)
    Q_PROPERTY(QString background READ background NOTIFY changed)
    Q_PROPERTY(QString sidebarBg READ sidebarBg NOTIFY changed)
    Q_PROPERTY(QString surface READ surface NOTIFY changed)
    Q_PROPERTY(QString surfaceElevated READ surfaceElevated NOTIFY changed)
    Q_PROPERTY(QString foreground READ foreground NOTIFY changed)
    Q_PROPERTY(QString muted READ muted NOTIFY changed)
    Q_PROPERTY(QString border READ border NOTIFY changed)
    Q_PROPERTY(int radius READ radius NOTIFY changed)

public:
    explicit Theme(const QString &currentDirectory = {}, QObject *parent = nullptr, const QString &hyprctl = {});
    ~Theme() override;

    QString preset() const { return m_preset; }
    void setPreset(const QString &preset);
    QStringList availablePresets() const;

    bool isDark() const { return m_colors.isDark; }
    QString accent() const { return m_colors.accent; }
    QString accentForeground() const;
    QString background() const { return m_colors.background; }
    QString sidebarBg() const { return m_colors.sidebarBg; }
    QString surface() const { return m_colors.surface; }
    QString surfaceElevated() const { return m_colors.surfaceElevated; }
    QString foreground() const { return m_colors.foreground; }
    QString muted() const { return m_colors.muted; }
    QString border() const { return m_colors.border; }
    int radius() const { return m_radius; }

    static QString readAccent(const QString &path);
    static ThemeColors readOmarchyColors(const QString &path);
    static ThemeColors presetColors(const QString &preset);

signals:
    void changed();

private:
    void reload();
    void refreshRounding();

    QString m_directory;
    QString m_preset = "omarchy";
    ThemeColors m_colors;
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
    QString m_hyprctl;
    int m_radius = 0;
    QProcess m_roundingProcess;
    QTimer m_roundingPoll, m_roundingTimeout;
};
