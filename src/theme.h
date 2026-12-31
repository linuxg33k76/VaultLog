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
    QString brown = "#7d5b28";
    QString selection = "#113352";
    QString red = "#ff5e57";
    QString orange = "#ffa63b";
    QString yellow = "#ffe055";
    QString green = "#42f59e";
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

    // Field Folio leather journal & CRT/Paper properties
    Q_PROPERTY(bool leatherEnabled READ leatherEnabled WRITE setLeatherEnabled NOTIFY changed)
    Q_PROPERTY(bool isHolotape READ isHolotape NOTIFY changed)
    Q_PROPERTY(QString pageMode READ pageMode WRITE setPageMode NOTIFY changed)
    Q_PROPERTY(bool isPaperMode READ isPaperMode NOTIFY changed)
    Q_PROPERTY(QString spineStyle READ spineStyle WRITE setSpineStyle NOTIFY changed)
    Q_PROPERTY(QString editorFontStyle READ editorFontStyle WRITE setEditorFontStyle NOTIFY changed)
    Q_PROPERTY(bool scanlinesEnabled READ scanlinesEnabled WRITE setScanlinesEnabled NOTIFY changed)

    Q_PROPERTY(QString leatherDark READ leatherDark NOTIFY changed)
    Q_PROPERTY(QString leatherPocket READ leatherPocket NOTIFY changed)
    Q_PROPERTY(QString leatherEdge READ leatherEdge NOTIFY changed)
    Q_PROPERTY(QString stitchColor READ stitchColor NOTIFY changed)
    Q_PROPERTY(QString brass READ brass NOTIFY changed)
    Q_PROPERTY(QString brassHighlight READ brassHighlight NOTIFY changed)
    Q_PROPERTY(QString brassShadow READ brassShadow NOTIFY changed)
    Q_PROPERTY(QString warning READ warning NOTIFY changed)
    Q_PROPERTY(QString warningForeground READ warningForeground NOTIFY changed)
    Q_PROPERTY(QString warningBg READ warningBg NOTIFY changed)
    Q_PROPERTY(QString danger READ danger NOTIFY changed)
    Q_PROPERTY(QString dangerHover READ dangerHover NOTIFY changed)
    Q_PROPERTY(QString dangerForeground READ dangerForeground NOTIFY changed)
    Q_PROPERTY(QString success READ success NOTIFY changed)

    Q_PROPERTY(QString pageBg READ pageBg NOTIFY changed)
    Q_PROPERTY(QString pageSurface READ pageSurface NOTIFY changed)
    Q_PROPERTY(QString pageCardBg READ pageCardBg NOTIFY changed)
    Q_PROPERTY(QString pageCardBorder READ pageCardBorder NOTIFY changed)
    Q_PROPERTY(QString pageSelectedText READ pageSelectedText NOTIFY changed)
    Q_PROPERTY(QString pageInk READ pageInk NOTIFY changed)
    Q_PROPERTY(QString pageMuted READ pageMuted NOTIFY changed)
    Q_PROPERTY(QString pageBorder READ pageBorder NOTIFY changed)
    Q_PROPERTY(QString pageRule READ pageRule NOTIFY changed)
    Q_PROPERTY(QString pageMarginRule READ pageMarginRule NOTIFY changed)
    Q_PROPERTY(QString pageAccent READ pageAccent NOTIFY changed)

    Q_PROPERTY(QString mapBackground READ mapBackground CONSTANT)
    Q_PROPERTY(QString badgeRing READ badgeRing CONSTANT)
    Q_PROPERTY(QString holotapeBase READ holotapeBase CONSTANT)
    Q_PROPERTY(QString holotapeEdge READ holotapeEdge CONSTANT)
    Q_PROPERTY(QString holotapeScrew READ holotapeScrew CONSTANT)
    Q_PROPERTY(QString spineShadow READ spineShadow CONSTANT)
    Q_PROPERTY(QString spineBand READ spineBand CONSTANT)
    Q_PROPERTY(QString spineReel READ spineReel CONSTANT)
    Q_PROPERTY(QString spineReelCore READ spineReelCore CONSTANT)

    // 4px-grid spacing & motion tokens
    Q_PROPERTY(int spaceXs READ spaceXs CONSTANT)
    Q_PROPERTY(int spaceSm READ spaceSm CONSTANT)
    Q_PROPERTY(int spaceMd READ spaceMd CONSTANT)
    Q_PROPERTY(int spaceLg READ spaceLg CONSTANT)
    Q_PROPERTY(int spaceXl READ spaceXl CONSTANT)
    Q_PROPERTY(int motionFast READ motionFast CONSTANT)
    Q_PROPERTY(int motionPanel READ motionPanel CONSTANT)
    Q_PROPERTY(bool reducedMotion READ reducedMotion CONSTANT)

    Q_PROPERTY(QString uiFontFamily READ uiFontFamily NOTIFY changed)
    Q_PROPERTY(QString editorFontFamily READ editorFontFamily NOTIFY changed)
    Q_PROPERTY(QString titleFontFamily READ titleFontFamily NOTIFY changed)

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

    bool leatherEnabled() const { return m_leatherEnabled; }
    void setLeatherEnabled(bool enabled);
    bool isHolotape() const { return m_preset == QLatin1String("holotape"); }
    QString pageMode() const { return m_pageMode; }
    void setPageMode(const QString &mode);
    bool isPaperMode() const { return m_leatherEnabled && m_pageMode == QLatin1String("paper"); }
    QString spineStyle() const { return m_spineStyle; }
    void setSpineStyle(const QString &style);
    QString editorFontStyle() const { return m_editorFontStyle; }
    void setEditorFontStyle(const QString &style);
    bool scanlinesEnabled() const { return m_scanlinesEnabled; }
    void setScanlinesEnabled(bool enabled);

    QString leatherDark() const;
    QString leatherPocket() const;
    QString leatherEdge() const;
    QString stitchColor() const;
    QString brass() const { return QStringLiteral("#c49a52"); }
    QString brassHighlight() const { return QStringLiteral("#e5c583"); }
    QString brassShadow() const { return QStringLiteral("#5c431c"); }
    QString warning() const { return m_colors.orange; }
    QString warningForeground() const;
    QString warningBg() const;
    QString danger() const { return m_colors.red; }
    QString dangerHover() const;
    QString dangerForeground() const;
    QString success() const { return m_colors.green; }

    QString pageBg() const;
    QString pageSurface() const;
    QString pageCardBg() const;
    QString pageCardBorder() const;
    QString pageSelectedText() const;
    QString pageInk() const;
    QString pageMuted() const;
    QString pageBorder() const;
    QString pageRule() const;
    QString pageMarginRule() const;
    QString pageAccent() const;

    QString mapBackground() const { return QStringLiteral("#151821"); }
    QString badgeRing() const { return QStringLiteral("#ffffff"); }
    QString holotapeBase() const { return QStringLiteral("#1c2220"); }
    QString holotapeEdge() const { return QStringLiteral("#44534d"); }
    QString holotapeScrew() const { return QStringLiteral("#2b3330"); }
    QString spineShadow() const { return QStringLiteral("#0b0f0e"); }
    QString spineBand() const { return QStringLiteral("#2a1f16"); }
    QString spineReel() const { return QStringLiteral("#1b2321"); }
    QString spineReelCore() const { return QStringLiteral("#0a0d0c"); }

    int spaceXs() const { return 4; }
    int spaceSm() const { return 8; }
    int spaceMd() const { return 12; }
    int spaceLg() const { return 16; }
    int spaceXl() const { return 24; }
    int motionFast() const { return m_reducedMotion ? 0 : 150; }
    int motionPanel() const { return m_reducedMotion ? 0 : 250; }
    bool reducedMotion() const { return m_reducedMotion; }

    QString uiFontFamily() const { return QStringLiteral("JetBrainsMono Nerd Font"); }
    QString editorFontFamily() const;
    QString titleFontFamily() const;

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
    bool m_leatherEnabled = true;
    QString m_pageMode = QStringLiteral("slate");
    QString m_spineStyle = QStringLiteral("bands");
    QString m_editorFontStyle = QStringLiteral("auto");
    bool m_scanlinesEnabled = true;
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
    QString m_hyprctl;
    int m_radius = 0;
    bool m_reducedMotion = false;
    QProcess m_roundingProcess;
    QTimer m_roundingPoll, m_roundingTimeout;
};
