#pragma once

#include "filepicker.h"
#include "grammarchecker.h"
#include "importexport.h"
#include "journalhighlighter.h"
#include "journaltypes.h"
#include "notifier.h"
#include "rclonesync.h"
#include "spellchecker.h"
#include "storage.h"
#include "theme.h"
#include "weatherlocation.h"

#include <QElapsedTimer>
#include <QFileSystemWatcher>
#include <QObject>
#include <QPointer>
#include <QQuickTextDocument>
#include <QSet>
#include <QSettings>
#include <QThread>
#include <QTimer>
#include <QVariantList>

class QDir;

class Backend : public QObject {
    Q_OBJECT

    // Storage & filtering
    Q_PROPERTY(QString dataRoot READ dataRoot WRITE setDataRoot NOTIFY settingsChanged)
    Q_PROPERTY(bool needsDataRootSetup READ needsDataRootSetup NOTIFY dataRootSetupChanged)
    Q_PROPERTY(QString defaultSuggestedDataRoot READ defaultSuggestedDataRoot CONSTANT)
    Q_PROPERTY(QStringList journals READ journals NOTIFY libraryChanged)
    Q_PROPERTY(QString activeJournal READ activeJournal WRITE setActiveJournal NOTIFY filterChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY filterChanged)
    Q_PROPERTY(QString tagFilter READ tagFilter WRITE setTagFilter NOTIFY filterChanged)
    Q_PROPERTY(QString quickFilter READ quickFilter WRITE setQuickFilter NOTIFY filterChanged)
    Q_PROPERTY(QVariantList entries READ entries NOTIFY libraryChanged)
    Q_PROPERTY(QVariantList mapEntries READ mapEntries NOTIFY libraryChanged)
    Q_PROPERTY(QVariantList journalEntriesChronological READ journalEntriesChronological NOTIFY libraryChanged)
    Q_PROPERTY(QVariantList allTags READ allTags NOTIFY libraryChanged)
    Q_PROPERTY(QVariantMap journalCounts READ journalCounts NOTIFY libraryChanged)
    Q_PROPERTY(QVariantMap journalIcons READ journalIcons NOTIFY libraryChanged)

    // Streaks
    Q_PROPERTY(int currentStreak READ currentStreak NOTIFY libraryChanged)
    Q_PROPERTY(int longestStreak READ longestStreak NOTIFY libraryChanged)
    Q_PROPERTY(int totalEntries READ totalEntries NOTIFY libraryChanged)
    Q_PROPERTY(int activeDays READ activeDays NOTIFY libraryChanged)
    Q_PROPERTY(bool journaledToday READ journaledToday NOTIFY libraryChanged)

    // Selected entry
    Q_PROPERTY(bool hasSelection READ hasSelection NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedId READ selectedId NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedJournal READ selectedJournal NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedTitle READ selectedTitle NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedBody READ selectedBody NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedPreviewMarkdown READ selectedPreviewMarkdown NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedPreviewHtml READ selectedPreviewHtml NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedDateIso READ selectedDateIso NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedDateInput READ selectedDateInput NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedTimeInput READ selectedTimeInput NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedMoonPhase READ selectedMoonPhase NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedMoonEmoji READ selectedMoonEmoji NOTIFY selectionChanged)
    Q_PROPERTY(int selectedMoonIllumination READ selectedMoonIllumination NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedWeather READ selectedWeather NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedLocation READ selectedLocation NOTIFY selectionChanged)
    Q_PROPERTY(double selectedLatitude READ selectedLatitude NOTIFY selectionChanged)
    Q_PROPERTY(double selectedLongitude READ selectedLongitude NOTIFY selectionChanged)
    Q_PROPERTY(QStringList selectedTags READ selectedTags NOTIFY selectionChanged)
    Q_PROPERTY(QVariantList selectedAssets READ selectedAssets NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedFilePath READ selectedFilePath NOTIFY selectionChanged)
    Q_PROPERTY(int selectedWordCount READ selectedWordCount NOTIFY wordCountChanged)
    Q_PROPERTY(bool selectedIsConflict READ selectedIsConflict NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedConflictInfo READ selectedConflictInfo NOTIFY selectionChanged)
    Q_PROPERTY(bool dirty READ dirty NOTIFY dirtyChanged)

    // Syncthing & live sync
    Q_PROPERTY(bool syncthingDetected READ syncthingDetected NOTIFY syncStateChanged)
    Q_PROPERTY(bool hasStignore READ hasStignore NOTIFY syncStateChanged)
    Q_PROPERTY(QString syncthingStatusSummary READ syncthingStatusSummary NOTIFY syncStateChanged)
    Q_PROPERTY(int conflictCount READ conflictCount NOTIFY libraryChanged)
    Q_PROPERTY(bool externalUpdateAvailable READ externalUpdateAvailable NOTIFY syncStateChanged)

    // Preferences & services
    Q_PROPERTY(int maxImageDimension READ maxImageDimension WRITE setMaxImageDimension NOTIFY settingsChanged)
    Q_PROPERTY(int jpegQuality READ jpegQuality WRITE setJpegQuality NOTIFY settingsChanged)
    Q_PROPERTY(double scrollSpeed READ scrollSpeed WRITE setScrollSpeed NOTIFY settingsChanged)
    Q_PROPERTY(QString viewMode READ viewMode WRITE setViewMode NOTIFY settingsChanged)
    Q_PROPERTY(int windowWidth READ windowWidth NOTIFY windowSizeChanged)
    Q_PROPERTY(int windowHeight READ windowHeight NOTIFY windowSizeChanged)
    Q_PROPERTY(QString temperatureUnit READ temperatureUnit WRITE setTemperatureUnit NOTIFY settingsChanged)
    Q_PROPERTY(bool autoFetchWeather READ autoFetchWeather WRITE setAutoFetchWeather NOTIFY settingsChanged)
    Q_PROPERTY(bool autoDetectLocation READ autoDetectLocation WRITE setAutoDetectLocation NOTIFY settingsChanged)
    Q_PROPERTY(QString defaultLocation READ defaultLocation NOTIFY settingsChanged)
    Q_PROPERTY(bool reminderEnabled READ reminderEnabled WRITE setReminderEnabled NOTIFY settingsChanged)
    Q_PROPERTY(QString reminderTime READ reminderTime WRITE setReminderTime NOTIFY settingsChanged)
    Q_PROPERTY(QString rcloneRemote READ rcloneRemote WRITE setRcloneRemote NOTIFY settingsChanged)
    Q_PROPERTY(QVariantList favoriteLocations READ favoriteLocations NOTIFY settingsChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusChanged)
    Q_PROPERTY(QString weatherError READ weatherError NOTIFY weatherErrorChanged)
    Q_PROPERTY(QString weatherErrorAction READ weatherErrorAction NOTIFY weatherErrorChanged)
    Q_PROPERTY(QString importExportMessage READ importExportMessage NOTIFY importExportMessageChanged)
    Q_PROPERTY(bool importExportBusy READ importExportBusy NOTIFY importExportBusyChanged)
    Q_PROPERTY(QString importExportStatusText READ importExportStatusText NOTIFY importExportBusyChanged)
    Q_PROPERTY(double importExportProgress READ importExportProgress NOTIFY importExportBusyChanged)
    Q_PROPERTY(bool isBusy READ isBusy NOTIFY busyChanged)
    Q_PROPERTY(QVariantList locationResults READ locationResults NOTIFY locationResultsChanged)
    Q_PROPERTY(QObject *rclone READ rclone CONSTANT)

    // Spell & grammar checking
    Q_PROPERTY(bool spellCheckEnabled READ spellCheckEnabled WRITE setSpellCheckEnabled NOTIFY proofreadChanged)
    Q_PROPERTY(bool grammarCheckEnabled READ grammarCheckEnabled WRITE setGrammarCheckEnabled NOTIFY proofreadChanged)
    Q_PROPERTY(bool hasSpellDictionary READ hasSpellDictionary NOTIFY proofreadChanged)
    Q_PROPERTY(bool downloadingDictionary READ downloadingDictionary NOTIFY proofreadChanged)
    Q_PROPERTY(QStringList availableDictionaries READ availableDictionaries NOTIFY proofreadChanged)
    Q_PROPERTY(QString currentDictionary READ currentDictionary WRITE setCurrentDictionary NOTIFY proofreadChanged)
    Q_PROPERTY(QStringList personalDictionaryWords READ personalDictionaryWords NOTIFY proofreadChanged)
    Q_PROPERTY(int spellIssueCount READ spellIssueCount NOTIFY diagnosticsChanged)
    Q_PROPERTY(int grammarIssueCount READ grammarIssueCount NOTIFY diagnosticsChanged)
    Q_PROPERTY(QVariantList proofreadIssues READ proofreadIssues NOTIFY diagnosticsChanged)

public:
    explicit Backend(Theme *theme = nullptr, FilePicker *filePicker = nullptr,
                     const QString &settingsOrg = QStringLiteral("MyJournal"),
                     const QString &settingsApp = QStringLiteral("myjournal"),
                     const QString &extraDictDir = QString(),
                     QObject *parent = nullptr);
    ~Backend() override;

    QString dataRoot() const { return m_storage.rootDir(); }
    Q_INVOKABLE void setDataRoot(const QString &path);
    bool needsDataRootSetup() const { return m_needsDataRootSetup; }
    QString defaultSuggestedDataRoot() const { return m_defaultSuggestedDataRoot; }
    Q_INVOKABLE void pickSetupDataRoot();
    Q_INVOKABLE bool completeDataRootSetup(const QString &path);

    QStringList journals() const { return m_journals; }
    QString activeJournal() const { return m_activeJournal; }
    Q_INVOKABLE void setActiveJournal(const QString &journal);

    QString searchQuery() const { return m_searchQuery; }
    Q_INVOKABLE void setSearchQuery(const QString &query);

    QString tagFilter() const { return m_tagFilter; }
    Q_INVOKABLE void setTagFilter(const QString &tag);

    QString quickFilter() const { return m_quickFilter; }
    Q_INVOKABLE void setQuickFilter(const QString &filter);
    Q_INVOKABLE void clearAllFilters();

    QVariantList entries() const { return m_filteredEntries; }
    QVariantList mapEntries() const { return m_mapEntries; }
    QVariantList journalEntriesChronological() const { return m_chronologicalEntries; }
    QVariantList allTags() const { return m_allTags; }
    QVariantMap journalCounts() const { return m_journalCounts; }
    QVariantMap journalIcons() const { return m_journalIcons; }

    int currentStreak() const { return m_streaks.currentStreak; }
    int longestStreak() const { return m_streaks.longestStreak; }
    int totalEntries() const { return m_streaks.totalEntries; }
    int activeDays() const { return m_streaks.activeDays; }
    bool journaledToday() const { return m_streaks.journaledToday; }

    bool hasSelection() const { return m_hasSelection; }
    QString selectedId() const { return m_current.id; }
    QString selectedJournal() const { return m_current.journal; }
    QString selectedTitle() const { return m_current.title; }
    QString selectedBody() const { return m_current.body; }
    QString selectedPreviewMarkdown() const;
    Q_INVOKABLE QString previewMarkdownForWidth(int maxImageWidth) const;
    QString selectedPreviewHtml() const;
    Q_INVOKABLE QString previewHtmlForWidth(int maxImageWidth) const;
    QString selectedDateIso() const { return m_current.dateTime.toString(Qt::ISODate); }
    QString selectedDateInput() const { return m_current.dateTime.toString("yyyy-MM-dd"); }
    QString selectedTimeInput() const { return m_current.dateTime.toString("HH:mm"); }
    QString selectedMoonPhase() const { return m_current.moonPhase; }
    QString selectedMoonEmoji() const { return m_current.moonEmoji; }
    int selectedMoonIllumination() const { return m_current.moonIllumination; }
    QString selectedWeather() const;
    QString selectedLocation() const { return m_current.location; }
    double selectedLatitude() const { return m_current.latitude; }
    double selectedLongitude() const { return m_current.longitude; }
    QStringList selectedTags() const { return m_current.tags; }
    QVariantList selectedAssets() const;
    QString selectedFilePath() const { return m_current.filePath; }
    int selectedWordCount() const;
    bool selectedIsConflict() const { return m_hasSelection && m_current.isSyncConflict; }
    QString selectedConflictInfo() const { return m_hasSelection ? m_current.conflictInfo : QString(); }
    bool dirty() const { return m_dirty; }

    bool syncthingDetected() const { return m_storage.hasSyncthingFolder(); }
    bool hasStignore() const { return m_storage.hasSyncthingIgnore(); }
    QString syncthingStatusSummary() const;
    int conflictCount() const { return m_conflictCount; }
    bool externalUpdateAvailable() const { return m_externalUpdateAvailable; }

    int maxImageDimension() const { return m_maxImageDimension; }
    void setMaxImageDimension(int dim);
    int jpegQuality() const { return m_jpegQuality; }
    void setJpegQuality(int quality);
    double scrollSpeed() const { return m_scrollSpeed; }
    void setScrollSpeed(double speed);
    QString viewMode() const { return m_viewMode; }
    void setViewMode(const QString &mode);
    int windowWidth() const { return m_windowWidth; }
    int windowHeight() const { return m_windowHeight; }
    Q_INVOKABLE void saveWindowSize(int width, int height);
    QString temperatureUnit() const { return m_temperatureUnit; }
    void setTemperatureUnit(const QString &unit);
    bool autoFetchWeather() const { return m_autoFetchWeather; }
    void setAutoFetchWeather(bool enabled);
    bool autoDetectLocation() const { return m_autoDetectLocation; }
    void setAutoDetectLocation(bool enabled);
    QString defaultLocation() const { return m_defaultLocation; }
    Q_INVOKABLE void clearDefaultLocation();
    bool reminderEnabled() const { return m_reminderEnabled; }
    void setReminderEnabled(bool enabled);
    QString reminderTime() const { return m_reminderTime; }
    void setReminderTime(const QString &hhmm);
    QString rcloneRemote() const { return m_rcloneRemote; }
    void setRcloneRemote(const QString &remote);
    QVariantList favoriteLocations() const { return m_favoriteLocations; }

    QString statusMessage() const { return m_statusMessage; }
    QString weatherError() const { return m_weatherError; }
    QString weatherErrorAction() const { return m_weatherErrorAction; }
    Q_INVOKABLE void retryLastWeatherAction();
    Q_INVOKABLE void clearWeatherError();
    QString importExportMessage() const { return m_importExportMessage; }
    bool importExportBusy() const { return m_importExportBusy; }
    QString importExportStatusText() const { return m_importExportStatusText; }
    double importExportProgress() const { return m_importExportProgress; }
    bool isBusy() const { return m_weather.busy() || m_rclone.syncing() || m_importExportBusy; }
    QVariantList locationResults() const { return m_locationResults; }
    QObject *rclone() { return &m_rclone; }

    bool spellCheckEnabled() const { return m_spellCheckEnabled; }
    void setSpellCheckEnabled(bool enabled);
    bool grammarCheckEnabled() const { return m_grammarCheckEnabled; }
    void setGrammarCheckEnabled(bool enabled);
    bool hasSpellDictionary() const { return m_spellChecker.hasDictionary(); }
    bool downloadingDictionary() const { return m_spellChecker.downloading(); }
    QStringList availableDictionaries() const { return m_spellChecker.availableDictionaries(); }
    QString currentDictionary() const { return m_spellChecker.currentDictionary(); }
    Q_INVOKABLE void setCurrentDictionary(const QString &name);
    QStringList personalDictionaryWords() const { return m_spellChecker.personalWords(); }
    int spellIssueCount() const { return m_spellIssues.size(); }
    int grammarIssueCount() const { return m_grammarIssues.size(); }
    QVariantList proofreadIssues() const { return m_proofreadIssues; }

    // Invokable actions
    Q_INVOKABLE void reload();
    Q_INVOKABLE void newEntry();
    Q_INVOKABLE void selectEntry(const QString &id);
    Q_INVOKABLE void updateTitle(const QString &title);
    Q_INVOKABLE void updateBody(const QString &body);
    Q_INVOKABLE bool updateBodyFromDocument(QQuickTextDocument *doc);
    Q_INVOKABLE bool applyRichTextFormat(QQuickTextDocument *doc, int selectionStart, int selectionEnd,
                                         const QString &formatAction);
    Q_INVOKABLE bool updateDateTimeStrings(const QString &dateStr, const QString &timeStr);
    Q_INVOKABLE void updateLocation(const QString &label, double latitude, double longitude);
    Q_INVOKABLE void updateWeather(const QString &weatherText);
    Q_INVOKABLE void addTag(const QString &tag);
    Q_INVOKABLE void removeTag(const QString &tag);
    Q_INVOKABLE void moveEntryToJournal(const QString &journal);
    Q_INVOKABLE bool saveCurrentEntry();
    Q_INVOKABLE bool deleteCurrentEntry();
    Q_INVOKABLE bool deleteEntryById(const QString &id);

    Q_INVOKABLE bool createJournal(const QString &name, const QString &icon = QString());
    Q_INVOKABLE bool renameJournal(const QString &oldName, const QString &newName);
    Q_INVOKABLE bool updateJournal(const QString &oldName, const QString &newName, const QString &icon = QString());
    Q_INVOKABLE bool setJournalIcon(const QString &journal, const QString &icon);
    Q_INVOKABLE void chooseDataRoot();
    Q_INVOKABLE void attachImageDialog();
    Q_INVOKABLE void attachPdfDialog();
    Q_INVOKABLE bool attachFileFromPath(const QString &path, int cursorPosition = -1);
    Q_INVOKABLE bool attachFileIntoRichDocument(QQuickTextDocument *doc, const QString &path,
                                                int cursorPosition = -1, int maxImageWidth = 0);
    Q_INVOKABLE bool pasteFromClipboard(int cursorPosition = -1);
    Q_INVOKABLE bool pasteIntoRichDocument(QQuickTextDocument *doc, int cursorPosition = -1,
                                           int maxImageWidth = 0);
    Q_INVOKABLE bool attachQImage(const QImage &image, int cursorPosition = -1,
                                  const QString &nameHint = QStringLiteral("pasted-image"));
    Q_INVOKABLE void openAsset(const QString &relativeAssetPath);
    Q_INVOKABLE bool deleteAsset(const QString &relativeAssetPath);

    Q_INVOKABLE void detectLocationForEntry();
    Q_INVOKABLE void searchLocations(const QString &query);
    Q_INVOKABLE void addFavoriteLocation(const QString &label, double latitude, double longitude);
    Q_INVOKABLE void removeFavoriteLocation(int index);
    Q_INVOKABLE void applyFavoriteLocation(int index);
    Q_INVOKABLE void fetchWeatherForEntry();
    Q_INVOKABLE void sendTestNotification();
    Q_INVOKABLE void triggerRclonePush();
    Q_INVOKABLE void triggerRclonePull();
    Q_INVOKABLE bool writeSyncthingIgnore();
    Q_INVOKABLE bool keepConflictAsNewEntry();
    Q_INVOKABLE void selectNextConflict();
    Q_INVOKABLE void reloadCurrentEntryFromDisk();
    Q_INVOKABLE void dismissExternalUpdate();
    Q_INVOKABLE void copyToClipboard(const QString &text);
    Q_INVOKABLE void setThemePreset(const QString &preset);
    Q_INVOKABLE void setLeatherEnabled(bool enabled);
    Q_INVOKABLE void setPageMode(const QString &mode);
    Q_INVOKABLE void setSpineStyle(const QString &style);
    Q_INVOKABLE void setEditorFontStyle(const QString &style);
    Q_INVOKABLE void setScanlinesEnabled(bool enabled);

    // Phase 2: Import, Export, PDF
    Q_INVOKABLE void importObsidianDialog(const QString &targetJournal);
    Q_INVOKABLE void startObsidianImport(const QString &vaultDir, const QString &targetJournal);
    Q_INVOKABLE bool importObsidianPath(const QString &vaultDir, const QString &targetJournal);
    Q_INVOKABLE void pickDayOneImportFile();
    Q_INVOKABLE void importDayOneDialog(const QString &targetJournal, const QString &journalIcon = QString());
    Q_INVOKABLE void startDayOneImport(const QString &sourcePath, const QString &targetJournal,
                                         const QString &journalIcon = QString());
    Q_INVOKABLE bool importDayOnePath(const QString &sourcePath, const QString &targetJournal,
                                       const QString &journalIcon = QString());
    Q_INVOKABLE void exportDayOneDialog(const QString &journalFilter);
    Q_INVOKABLE void startDayOneExport(const QString &journalFilter, const QString &outputZipPath);
    Q_INVOKABLE bool exportDayOnePath(const QString &journalFilter, const QString &outputZipPath);
    Q_INVOKABLE void exportPdfDialog(const QString &journalFilter, const QString &scopeMode,
                                        const QString &fromDateStr, const QString &toDateStr,
                                        const QString &startId, const QString &endId,
                                        bool pageBreakPerEntry);
    Q_INVOKABLE bool exportPdfPath(const QString &journalFilter, const QString &scopeMode,
                                   const QString &fromDateStr, const QString &toDateStr,
                                   const QString &startId, const QString &endId,
                                   bool pageBreakPerEntry, const QString &outputPdfPath);

    // Spell & grammar actions
    Q_INVOKABLE void attachHighlighter(QObject *quickTextDoc);
    Q_INVOKABLE void downloadEnUsDictionary();
    Q_INVOKABLE bool addWordToPersonalDictionary(const QString &word);
    Q_INVOKABLE bool removeWordFromPersonalDictionary(const QString &word);
    Q_INVOKABLE void clearPersonalDictionary();
    Q_INVOKABLE void ignoreWordForSession(const QString &word);
    Q_INVOKABLE void ignoreGrammarRule(const QString &ruleId);
    Q_INVOKABLE void resetIgnoredGrammarRules();
    Q_INVOKABLE QVariantMap issueAtCursor(int cursorPos) const;
    Q_INVOKABLE void prepareProofreadSuggestions();
    Q_INVOKABLE bool applyTextReplacement(int start, int length, const QString &replacement);

signals:
    void settingsChanged();
    void windowSizeChanged();
    void dataRootSetupChanged();
    void setupDataRootPicked(const QString &path);
    void libraryChanged();
    void filterChanged();
    void selectionChanged();
    void bodyEdited();
    void wordCountChanged();
    void dirtyChanged();
    void statusChanged();
    void weatherErrorChanged();
    void importExportMessageChanged();
    void importExportBusyChanged();
    void busyChanged();
    void locationResultsChanged();
    void proofreadChanged();
    void diagnosticsChanged();
    void syncStateChanged();
    void insertMarkdownSnippet(const QString &snippet);
    void dayOneImportFileSelected(const QString &path, const QString &suggestedJournal);
    void pdfExportSucceeded(const QString &outputPath);

private:
    bool isAssetSharedByOtherEntry(const QString &targetEntryFilePath,
                                   const QDir &entryDir,
                                   const QString &targetAbsAssetPath) const;
    void rebuildFilteredEntries(bool syncSelectionToFilter = false);
    void recomputeStreaks();
    void setStatus(const QString &msg);
    void scheduleAutosave();
    void markDirty(bool dirty);
    void applyMoonForCurrentDate();
    bool isMilestoneStreak(int streak) const;

    void loadFavorites();
    void saveFavorites();
    void insertSnippetIntoBody(const QString &snippet, int cursorPosition);
    void recheckDiagnostics();
    void refreshHighlighter();
    void rebuildFolderWatcher();
    void handleExternalFileChange();
    void suppressSelfWatch();
    void runAsyncImportExport(const QString &initialStage,
                              std::function<ImportExportResult(const ImportExportProgress &)> workerTask,
                              std::function<void(const ImportExportResult &)> onFinishedOnMainThread);

    Theme *m_theme = nullptr;
    FilePicker *m_filePicker = nullptr;
    QSettings m_settings;
    Storage m_storage;
    WeatherLocation m_weather;
    Notifier m_notifier;
    RcloneSync m_rclone;
    SpellChecker m_spellChecker;
    QPointer<JournalHighlighter> m_highlighter;

    QStringList m_journals;
    QList<JournalEntry> m_allEntries;
    QVariantList m_filteredEntries;
    QVariantList m_mapEntries;
    QVariantList m_chronologicalEntries;
    QVariantList m_allTags;
    QVariantMap m_journalCounts;
    QVariantMap m_journalIcons;
    StreakStats m_streaks;

    QString m_activeJournal;
    QString m_searchQuery;
    QString m_tagFilter;
    QString m_quickFilter = QStringLiteral("all");

    JournalEntry m_current;
    bool m_hasSelection = false;
    bool m_dirty = false;
    QTimer m_autosaveTimer;

    int m_maxImageDimension = 1920;
    int m_jpegQuality = 82;
    double m_scrollSpeed = 2.5;
    QString m_viewMode = QStringLiteral("split");
    int m_windowWidth = 1220;
    int m_windowHeight = 780;
    QString m_temperatureUnit = QStringLiteral("C");
    bool m_autoFetchWeather = true;
    bool m_autoDetectLocation = true;
    bool m_reminderEnabled = false;
    QString m_reminderTime = QStringLiteral("20:00");
    QString m_rcloneRemote;
    QVariantList m_favoriteLocations;
    QString m_defaultLocation;
    double m_defaultLatitude = std::numeric_limits<double>::quiet_NaN();
    double m_defaultLongitude = std::numeric_limits<double>::quiet_NaN();

    QString m_statusMessage;
    QString m_weatherError;
    QString m_weatherErrorAction;
    QString m_lastWeatherAction;
    QFileSystemWatcher m_folderWatcher;
    QTimer m_watchDebounce;
    QElapsedTimer m_selfWriteTimer;
    bool m_externalUpdateAvailable = false;
    int m_conflictCount = 0;
    QString m_importExportMessage;
    bool m_needsDataRootSetup = false;
    QString m_defaultSuggestedDataRoot;
    bool m_importExportBusy = false;
    QString m_importExportStatusText;
    double m_importExportProgress = -1.0;
    QPointer<QThread> m_importExportThread;
    QVariantList m_locationResults;
    QString m_pendingWeatherEntryId;
    QString m_pendingLocationEntryId;
    int m_lastNotifiedMilestone = 0;

    bool m_spellCheckEnabled = true;
    bool m_grammarCheckEnabled = true;
    QSet<QString> m_ignoredGrammarRules;
    QTimer m_diagTimer;
    QList<SpellIssue> m_spellIssues;
    QList<GrammarIssue> m_grammarIssues;
    QVariantList m_proofreadIssues;
};
