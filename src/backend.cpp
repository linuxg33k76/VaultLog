#include "backend.h"
#include "importexport.h"
#include "markdownpreview.h"
#include "moonphase.h"
#include "pdfexporter.h"

#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHash>
#include <QImage>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QQuickTextDocument>
#include <QRegularExpression>
#include <QTextBlockFormat>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextImageFormat>
#include <QUrl>
#include <QVariantMap>
#include <algorithm>
#include <cmath>

Backend::Backend(Theme *theme, FilePicker *filePicker, const QString &settingsOrg,
                 const QString &settingsApp, const QString &extraDictDir, QObject *parent)
    : QObject(parent),
      m_theme(theme),
      m_filePicker(filePicker),
      m_settings(settingsOrg, settingsApp),
      m_spellChecker(extraDictDir) {
    const QString configuredRoot = m_settings.value("storage/dataRoot").toString().trimmed();
    m_needsDataRootSetup = configuredRoot.isEmpty();
    Storage defaultProbe;
    m_defaultSuggestedDataRoot = defaultProbe.rootDir();
    m_storage.setRootDir(configuredRoot);
    m_spellChecker.setPersonalDictionaryPath(m_storage.rootDir() + "/.myjournal_dictionary.txt");
    m_spellCheckEnabled = m_settings.value("editor/spellCheck", true).toBool();
    m_grammarCheckEnabled = m_settings.value("editor/grammarCheck", true).toBool();
    const QStringList ignoredRules = m_settings.value("editor/ignoredGrammarRules").toStringList();
    for (const QString &r : ignoredRules)
        m_ignoredGrammarRules.insert(r);
    const QString savedDict = m_settings.value("editor/dictionary").toString();
    if (!savedDict.isEmpty())
        m_spellChecker.loadDictionary(savedDict);
    m_activeJournal = m_settings.value("ui/activeJournal").toString();
    m_maxImageDimension = m_settings.value("media/maxImageDimension", 1920).toInt();
    m_jpegQuality = m_settings.value("media/jpegQuality", 82).toInt();
    m_scrollSpeed = std::clamp(m_settings.value("ui/scrollSpeed", 2.5).toDouble(), 0.5, 5.0);
    const QString savedViewMode = m_settings.value("ui/viewMode", QStringLiteral("split")).toString().trimmed().toLower();
    m_viewMode = (savedViewMode == QLatin1String("edit") || savedViewMode == QLatin1String("preview"))
                     ? savedViewMode : QStringLiteral("split");
    m_windowWidth = std::clamp(m_settings.value("ui/windowWidth", 1220).toInt(), 360, 4096);
    m_windowHeight = std::clamp(m_settings.value("ui/windowHeight", 780).toInt(), 320, 4096);
    m_temperatureUnit = m_settings.value("weather/unit", "C").toString().toUpper() == "F"
                            ? QStringLiteral("F") : QStringLiteral("C");
    m_autoFetchWeather = m_settings.value("weather/autoFetch", true).toBool();
    m_autoDetectLocation = m_settings.value("location/autoDetect", true).toBool();
    m_reminderEnabled = m_settings.value("notifications/enabled", false).toBool();
    m_reminderTime = m_settings.value("notifications/time", "20:00").toString();
    m_rcloneRemote = m_settings.value("cloud/rcloneRemote").toString();
    loadFavorites();
    m_defaultLocation = m_settings.value("location/defaultName").toString();
    if (m_settings.contains("location/defaultLat"))
        m_defaultLatitude = m_settings.value("location/defaultLat").toDouble();
    if (m_settings.contains("location/defaultLon"))
        m_defaultLongitude = m_settings.value("location/defaultLon").toDouble();

    if (m_theme) {
        if (m_settings.contains("ui/themePreset"))
            m_theme->setPreset(m_settings.value("ui/themePreset").toString());
        m_theme->setLeatherEnabled(m_settings.value("ui/leatherEnabled", true).toBool());
        m_theme->setPageMode(m_settings.value("ui/pageMode", "slate").toString());
        m_theme->setSpineStyle(m_settings.value("ui/spineStyle", "bands").toString());
        m_theme->setEditorFontStyle(m_settings.value("ui/editorFontStyle", "auto").toString());
        m_theme->setScanlinesEnabled(m_settings.value("ui/scanlinesEnabled", true).toBool());
    }

    m_notifier.setReminder(m_reminderEnabled, m_reminderTime);

    m_autosaveTimer.setSingleShot(true);
    m_autosaveTimer.setInterval(1200);
    connect(&m_autosaveTimer, &QTimer::timeout, this, &Backend::saveCurrentEntry);
    connect(this, &Backend::selectionChanged, this, &Backend::wordCountChanged);

    m_diagTimer.setSingleShot(true);
    m_diagTimer.setInterval(1000);
    connect(&m_diagTimer, &QTimer::timeout, this, &Backend::recheckDiagnostics);

    m_watchDebounce.setSingleShot(true);
    m_watchDebounce.setInterval(650);
    connect(&m_watchDebounce, &QTimer::timeout, this, &Backend::handleExternalFileChange);
    connect(&m_folderWatcher, &QFileSystemWatcher::directoryChanged, this, [this](const QString &) {
        if (!m_selfWriteTimer.isValid() || m_selfWriteTimer.elapsed() > 2000)
            m_watchDebounce.start();
    });
    connect(&m_folderWatcher, &QFileSystemWatcher::fileChanged, this, [this](const QString &) {
        if (!m_selfWriteTimer.isValid() || m_selfWriteTimer.elapsed() > 2000)
            m_watchDebounce.start();
    });

    connect(&m_spellChecker, &SpellChecker::dictionaryChanged, this, [this] {
        emit proofreadChanged();
        refreshHighlighter();
        recheckDiagnostics();
    });
    connect(&m_spellChecker, &SpellChecker::personalDictionaryChanged, this, [this] {
        emit proofreadChanged();
        refreshHighlighter();
        recheckDiagnostics();
    });
    connect(&m_spellChecker, &SpellChecker::downloadFinished, this, [this](bool ok, const QString &msg) {
        setStatus(msg);
        emit proofreadChanged();
        if (ok) {
            refreshHighlighter();
            recheckDiagnostics();
        }
    });

    connect(&m_weather, &WeatherLocation::busyChanged, this, &Backend::busyChanged);
    connect(&m_rclone, &RcloneSync::stateChanged, this, &Backend::busyChanged);
    connect(&m_rclone, &RcloneSync::syncFinished, this, [this](bool ok, const QString &msg) {
        setStatus(msg);
        if (ok)
            reload();
    });

    connect(&m_weather, &WeatherLocation::locationDetected, this,
            [this](const QString &label, double lat, double lon) {
        if (m_autoDetectLocation) {
            m_defaultLocation = label;
            m_defaultLatitude = lat;
            m_defaultLongitude = lon;
            m_settings.setValue("location/defaultName", label);
            m_settings.setValue("location/defaultLat", lat);
            m_settings.setValue("location/defaultLon", lon);
            emit settingsChanged();
        }

        if (m_hasSelection && (m_pendingLocationEntryId.isEmpty() || m_pendingLocationEntryId == m_current.id)) {
            updateLocation(label, lat, lon);
            if (m_autoFetchWeather)
                fetchWeatherForEntry();
        }
        m_pendingLocationEntryId.clear();
        clearWeatherError();
        setStatus(tr("Location detected: %1").arg(label));
    });

    connect(&m_weather, &WeatherLocation::locationSearchResults, this, [this](const QVariantList &results) {
        m_locationResults = results;
        emit locationResultsChanged();
    });

    connect(&m_weather, &WeatherLocation::weatherFetched, this,
            [this](const QString &, double tempC, int code) {
        const QString formatted = WeatherLocation::formatWeather(code, tempC, m_temperatureUnit);
        if (m_hasSelection && (m_pendingWeatherEntryId.isEmpty() || m_pendingWeatherEntryId == m_current.id)) {
            m_current.weather = formatted;
            m_current.temperatureC = tempC;
            m_current.weatherCode = code;
            emit selectionChanged();
            markDirty(true);
            scheduleAutosave();
        }
        m_pendingWeatherEntryId.clear();
        clearWeatherError();
        setStatus(tr("Weather updated: %1").arg(formatted));
    });

    connect(&m_weather, &WeatherLocation::errorOccurred, this, [this](const QString &msg) {
        // If live location detection failed on a new entry, fall back to the saved default location.
        if (!m_pendingLocationEntryId.isEmpty()
            && m_hasSelection
            && m_current.id == m_pendingLocationEntryId
            && m_current.location.isEmpty()
            && !m_defaultLocation.isEmpty()
            && !std::isnan(m_defaultLatitude)
            && !std::isnan(m_defaultLongitude)) {
            m_pendingLocationEntryId.clear();
            updateLocation(m_defaultLocation, m_defaultLatitude, m_defaultLongitude);
            if (m_autoFetchWeather)
                fetchWeatherForEntry();
            setStatus(tr("%1 — using fallback location: %2").arg(msg, m_defaultLocation));
            return;
        }
        m_pendingLocationEntryId.clear();
        m_weatherError = msg;
        m_weatherErrorAction = m_lastWeatherAction.isEmpty() ? QStringLiteral("location") : m_lastWeatherAction;
        emit weatherErrorChanged();
        setStatus(msg);
    });

    connect(&m_notifier, &Notifier::notificationError, this, [this](const QString &msg) {
        setStatus(msg);
    });

    if (!m_needsDataRootSetup) {
        m_storage.ensureDefaultJournal();
        reload();
    }
}

Backend::~Backend() {
    if (m_importExportThread)
        m_importExportThread->wait();
    if (m_dirty && m_hasSelection)
        saveCurrentEntry();
}

void Backend::setDataRoot(const QString &path) {
    const QString cleaned = QDir::cleanPath(path.trimmed());
    if (cleaned.isEmpty())
        return;
    if (cleaned == m_storage.rootDir() && !m_needsDataRootSetup)
        return;
    completeDataRootSetup(cleaned);
}

void Backend::pickSetupDataRoot() {
    if (!m_filePicker) {
        setStatus(tr("File picker is unavailable."));
        return;
    }
    m_filePicker->openDirectory(tr("Choose Primary Journal Storage Folder"), [this](const QString &path, const QString &err) {
        if (!err.isEmpty()) {
            setStatus(err);
            return;
        }
        if (!path.isEmpty())
            emit setupDataRootPicked(QDir::cleanPath(path.trimmed()));
    });
}

bool Backend::completeDataRootSetup(const QString &path) {
    const QString cleaned = QDir::cleanPath(path.trimmed());
    if (cleaned.isEmpty()) {
        setStatus(tr("Please choose a valid folder path."));
        return false;
    }
    if (!QDir().mkpath(cleaned)) {
        setStatus(tr("Could not create or access folder: %1").arg(cleaned));
        return false;
    }
    if (m_dirty && m_hasSelection)
        saveCurrentEntry();

    m_storage.setRootDir(cleaned);
    m_settings.setValue("storage/dataRoot", m_storage.rootDir());
    m_spellChecker.setPersonalDictionaryPath(m_storage.rootDir() + "/.myjournal_dictionary.txt");
    m_storage.ensureDefaultJournal();
    m_hasSelection = false;
    m_current = {};

    const bool wasInitialSetup = m_needsDataRootSetup;
    m_needsDataRootSetup = false;
    if (wasInitialSetup)
        emit dataRootSetupChanged();

    emit settingsChanged();
    reload();
    setStatus(tr("Storage folder set to %1").arg(m_storage.rootDir()));
    return true;
}

void Backend::setActiveJournal(const QString &journal) {
    if (journal == m_activeJournal)
        return;
    if (m_dirty && m_hasSelection)
        saveCurrentEntry();
    m_activeJournal = journal;
    m_settings.setValue("ui/activeJournal", m_activeJournal);
    emit filterChanged();
    recomputeStreaks();
    rebuildFilteredEntries(true);
}

void Backend::setSearchQuery(const QString &query) {
    if (query == m_searchQuery)
        return;
    m_searchQuery = query;
    emit filterChanged();
    rebuildFilteredEntries(false);
}

void Backend::setTagFilter(const QString &tag) {
    const QString normalized = (m_tagFilter == tag) ? QString() : tag;
    if (normalized == m_tagFilter)
        return;
    if (m_dirty && m_hasSelection)
        saveCurrentEntry();
    m_tagFilter = normalized;
    emit filterChanged();
    rebuildFilteredEntries(true);
}

void Backend::setQuickFilter(const QString &filter) {
    if (filter == m_quickFilter)
        return;
    if (m_dirty && m_hasSelection)
        saveCurrentEntry();
    m_quickFilter = filter;
    emit filterChanged();
    rebuildFilteredEntries(true);
}

void Backend::clearAllFilters() {
    const bool changed = !m_activeJournal.isEmpty() || !m_searchQuery.isEmpty()
                         || !m_tagFilter.isEmpty() || m_quickFilter != QStringLiteral("all");
    if (!changed)
        return;
    if (m_dirty && m_hasSelection)
        saveCurrentEntry();
    m_activeJournal.clear();
    m_searchQuery.clear();
    m_tagFilter.clear();
    m_quickFilter = QStringLiteral("all");
    m_settings.setValue("ui/activeJournal", m_activeJournal);
    emit filterChanged();
    recomputeStreaks();
    rebuildFilteredEntries(true);
}

void Backend::recomputeStreaks() {
    // Streaks follow the active journal when filtered, or all journals when viewing All.
    QList<JournalEntry> streakScope;
    if (m_activeJournal.isEmpty()) {
        streakScope = m_allEntries;
    } else {
        for (const JournalEntry &e : m_allEntries) {
            if (e.journal == m_activeJournal)
                streakScope.append(e);
        }
    }
    m_streaks = Storage::computeStreaks(streakScope);
    m_notifier.setJournaledToday(m_streaks.journaledToday);
}

void Backend::reload() {
    m_journals = m_storage.listJournals();
    m_journalIcons.clear();
    for (const QString &j : m_journals)
        m_journalIcons.insert(j, m_storage.journalIcon(j));
    if (!m_activeJournal.isEmpty() && !m_journals.contains(m_activeJournal))
        m_activeJournal.clear();

    m_allEntries = m_storage.loadAllEntries();

    // Compute per-journal counts, tag counts, conflict count, and streaks.
    m_journalCounts.clear();
    m_conflictCount = 0;
    QHash<QString, int> tagCounts;
    for (const JournalEntry &e : m_allEntries) {
        if (e.isSyncConflict)
            ++m_conflictCount;
        m_journalCounts[e.journal] = m_journalCounts.value(e.journal).toInt() + 1;
        for (const QString &tag : e.tags)
            tagCounts[tag] = tagCounts.value(tag) + 1;
    }

    QList<QPair<QString, int>> sortedTags;
    for (auto it = tagCounts.cbegin(); it != tagCounts.cend(); ++it)
        sortedTags.append({it.key(), it.value()});
    std::sort(sortedTags.begin(), sortedTags.end(), [](const auto &a, const auto &b) {
        if (a.second != b.second)
            return a.second > b.second;
        return a.first.compare(b.first, Qt::CaseInsensitive) < 0;
    });

    m_allTags.clear();
    for (const auto &pair : sortedTags) {
        QVariantMap item;
        item.insert("name", pair.first);
        item.insert("count", pair.second);
        m_allTags.append(item);
    }

    recomputeStreaks();

    rebuildFilteredEntries(false);

    if (m_hasSelection) {
        const auto it = std::find_if(m_allEntries.cbegin(), m_allEntries.cend(),
                                     [this](const JournalEntry &e) { return e.id == m_current.id; });
        if (it != m_allEntries.cend()) {
            m_current = *it;
            emit selectionChanged();
        } else {
            m_hasSelection = false;
            m_current = {};
            emit selectionChanged();
        }
    } else if (!m_filteredEntries.isEmpty()) {
        selectEntry(m_filteredEntries.first().toMap().value("id").toString());
    }

    rebuildFolderWatcher();
    emit syncStateChanged();

    emit libraryChanged();
}

void Backend::rebuildFilteredEntries(bool syncSelectionToFilter) {
    m_filteredEntries.clear();
    m_mapEntries.clear();
    m_chronologicalEntries.clear();
    const QDate today = QDate::currentDate();
    const QString query = m_searchQuery.trimmed().toLower();

    // Build chronological file list for PDF file-range selection (respecting activeJournal if set, or all).
    QList<JournalEntry> chrono = m_allEntries;
    std::sort(chrono.begin(), chrono.end(), [](const JournalEntry &a, const JournalEntry &b) {
        if (a.dateTime != b.dateTime)
            return a.dateTime < b.dateTime;
        return a.id < b.id;
    });
    for (const JournalEntry &e : chrono) {
        QVariantMap item;
        item.insert("id", e.id);
        item.insert("journal", e.journal);
        item.insert("label", QString("%1 — %2").arg(QFileInfo(e.filePath).fileName(), e.title));
        m_chronologicalEntries.append(item);
    }

    for (const JournalEntry &e : m_allEntries) {
        if (!m_activeJournal.isEmpty() && e.journal != m_activeJournal)
            continue;

        if (m_quickFilter == "today" && e.dateTime.date() != today)
            continue;
        if (m_quickFilter == "onthisday" &&
            (e.dateTime.date().month() != today.month() || e.dateTime.date().day() != today.day()))
            continue;
        if (m_quickFilter == "media" && e.assets.isEmpty())
            continue;

        if (!m_tagFilter.isEmpty()) {
            bool hasTag = false;
            for (const QString &t : e.tags) {
                if (t.compare(m_tagFilter, Qt::CaseInsensitive) == 0) {
                    hasTag = true;
                    break;
                }
            }
            if (!hasTag)
                continue;
        }

        if (!query.isEmpty()) {
            const bool matches =
                e.title.toLower().contains(query) ||
                e.body.toLower().contains(query) ||
                e.location.toLower().contains(query) ||
                e.weather.toLower().contains(query) ||
                e.tags.join(' ').toLower().contains(query);
            if (!matches)
                continue;
        }

        if (!std::isnan(e.latitude) && !std::isnan(e.longitude)) {
            QVariantMap pin;
            pin.insert("id", e.id);
            pin.insert("title", e.title);
            pin.insert("journal", e.journal);
            pin.insert("dateText", e.dateTime.toString("yyyy-MM-dd HH:mm"));
            pin.insert("location", e.location);
            pin.insert("weather", WeatherLocation::convertWeatherDisplay(e.weather, e.temperatureC, m_temperatureUnit));
            pin.insert("moonEmoji", e.moonEmoji);
            pin.insert("latitude", e.latitude);
            pin.insert("longitude", e.longitude);
            pin.insert("thumbnailUrl", e.thumbnailPath.isEmpty() ? QString() : QUrl::fromLocalFile(e.thumbnailPath).toString());
            m_mapEntries.append(pin);
        }

        QVariantMap map;
        map.insert("id", e.id);
        map.insert("journal", e.journal);
        map.insert("title", e.title);
        map.insert("dayNumber", e.dateTime.toString("dd"));
        map.insert("dayShort", e.dateTime.toString("ddd"));
        map.insert("monthYear", e.dateTime.toString("MMM yyyy"));
        map.insert("timeText", e.dateTime.toString("HH:mm"));
        map.insert("dateGroup", e.dateTime.toString("MMMM yyyy"));
        map.insert("moonEmoji", e.moonEmoji);
        map.insert("moonPhase", e.moonPhase);
        map.insert("weather", WeatherLocation::convertWeatherDisplay(e.weather, e.temperatureC, m_temperatureUnit));
        map.insert("location", e.location);
        map.insert("tags", e.tags);
        map.insert("hasAssets", !e.assets.isEmpty());
        map.insert("isSyncConflict", e.isSyncConflict);
        map.insert("conflictInfo", e.conflictInfo);
        map.insert("thumbnailUrl", e.thumbnailPath.isEmpty() ? QString() : QUrl::fromLocalFile(e.thumbnailPath).toString());

        QString excerpt = e.body;
        excerpt.replace(QRegularExpression("!\\[[^\\]]*\\]\\([^\\)]*\\)"), " ");
        excerpt.replace(QRegularExpression("[#*`_>\\-]+"), " ");
        excerpt = excerpt.simplified();
        if (excerpt.size() > 130)
            excerpt = excerpt.left(127).trimmed() + "...";
        map.insert("excerpt", excerpt);

        m_filteredEntries.append(map);
    }

    if (syncSelectionToFilter) {
        bool currentStillVisible = false;
        if (m_hasSelection) {
            for (const QVariant &v : m_filteredEntries) {
                if (v.toMap().value("id").toString() == m_current.id) {
                    currentStillVisible = true;
                    break;
                }
            }
        }
        if (!currentStillVisible) {
            if (!m_filteredEntries.isEmpty()) {
                selectEntry(m_filteredEntries.first().toMap().value("id").toString());
            } else if (m_hasSelection) {
                m_hasSelection = false;
                m_current = {};
                m_spellIssues.clear();
                m_grammarIssues.clear();
                m_proofreadIssues.clear();
                emit selectionChanged();
                emit diagnosticsChanged();
            }
        }
    }

    emit libraryChanged();
}

void Backend::newEntry() {
    if (m_dirty && m_hasSelection)
        saveCurrentEntry();

    const QString targetJournal = !m_activeJournal.isEmpty() ? m_activeJournal
                                : !m_journals.isEmpty() ? m_journals.first()
                                : QStringLiteral("Personal");

    QString err;
    JournalEntry created = m_storage.createEntry(targetJournal, QDateTime::currentDateTime(), {}, &err);
    if (created.filePath.isEmpty()) {
        setStatus(err.isEmpty() ? tr("Failed to create entry.") : err);
        return;
    }

    const bool hasSavedDefault = !m_defaultLocation.isEmpty()
                                 && !std::isnan(m_defaultLatitude)
                                 && !std::isnan(m_defaultLongitude);
    if (!m_autoDetectLocation && hasSavedDefault) {
        created.location = m_defaultLocation;
        created.latitude = m_defaultLatitude;
        created.longitude = m_defaultLongitude;
        m_storage.saveEntry(created);
    }

    m_current = created;
    m_hasSelection = true;
    markDirty(false);
    reload();
    selectEntry(created.id);

    if (m_streaks.currentStreak > m_lastNotifiedMilestone && isMilestoneStreak(m_streaks.currentStreak)) {
        m_lastNotifiedMilestone = m_streaks.currentStreak;
        m_notifier.sendNotification(
            tr("Streak Milestone!"),
            tr("You have journaled for %1 consecutive days.").arg(m_streaks.currentStreak));
    }

    if (m_autoDetectLocation) {
        detectLocationForEntry();
    } else if (m_autoFetchWeather) {
        if (!std::isnan(m_current.latitude) && !std::isnan(m_current.longitude))
            fetchWeatherForEntry();
        else
            detectLocationForEntry();
    }

    setStatus(tr("Created %1").arg(QFileInfo(created.filePath).fileName()));
}

void Backend::selectEntry(const QString &id) {
    if (m_hasSelection && m_current.id == id)
        return;
    if (m_dirty && m_hasSelection)
        saveCurrentEntry();

    const auto it = std::find_if(m_allEntries.cbegin(), m_allEntries.cend(),
                                 [&id](const JournalEntry &e) { return e.id == id; });
    if (it == m_allEntries.cend())
        return;

    m_current = *it;
    m_hasSelection = true;
    markDirty(false);
    emit selectionChanged();
    recheckDiagnostics();
}

void Backend::updateTitle(const QString &title) {
    if (!m_hasSelection || m_current.title == title)
        return;
    m_current.title = title;
    markDirty(true);
    scheduleAutosave();
}

void Backend::updateBody(const QString &body) {
    if (!m_hasSelection || m_current.body == body)
        return;
    m_current.body = body;
    markDirty(true);
    scheduleAutosave();
    m_diagTimer.start();
    emit wordCountChanged();
    emit bodyEdited();
}

bool Backend::updateBodyFromDocument(QQuickTextDocument *doc) {
    if (!m_hasSelection || !doc || !doc->textDocument())
        return false;
    const QString entryDirPath = m_current.filePath.isEmpty()
                                     ? QString()
                                     : QFileInfo(m_current.filePath).dir().absolutePath();
    const QString md = MarkdownPreview::documentToMarkdown(doc->textDocument(), entryDirPath);
    if (md == m_current.body)
        return false;
    m_current.body = md;
    markDirty(true);
    scheduleAutosave();
    m_diagTimer.start();
    emit wordCountChanged();
    emit bodyEdited();
    return true;
}

bool Backend::applyRichTextFormat(QQuickTextDocument *doc, int selectionStart, int selectionEnd,
                                  const QString &formatAction) {
    if (!m_hasSelection || !doc || !doc->textDocument())
        return false;

    QTextDocument *td = doc->textDocument();
    QTextCursor cursor(td);
    const int docLen = td->characterCount() > 0 ? td->characterCount() - 1 : 0;
    const int s = std::clamp(std::min(selectionStart, selectionEnd), 0, docLen);
    const int e = std::clamp(std::max(selectionStart, selectionEnd), 0, docLen);
    cursor.setPosition(s);
    cursor.setPosition(e, QTextCursor::KeepAnchor);

    if (formatAction == "bold") {
        QTextCharFormat fmt;
        const bool isBold = cursor.charFormat().fontWeight() >= QFont::Bold;
        fmt.setFontWeight(isBold ? QFont::Normal : QFont::Bold);
        cursor.mergeCharFormat(fmt);
    } else if (formatAction == "italic") {
        QTextCharFormat fmt;
        fmt.setFontItalic(!cursor.charFormat().fontItalic());
        cursor.mergeCharFormat(fmt);
    } else if (formatAction == "underline") {
        QTextCharFormat fmt;
        fmt.setFontUnderline(!cursor.charFormat().fontUnderline());
        cursor.mergeCharFormat(fmt);
    } else if (formatAction == "strike") {
        QTextCharFormat fmt;
        fmt.setFontStrikeOut(!cursor.charFormat().fontStrikeOut());
        cursor.mergeCharFormat(fmt);
    } else if (formatAction == "code") {
        QTextCharFormat fmt;
        const bool isMono = cursor.charFormat().fontFixedPitch();
        fmt.setFontFixedPitch(!isMono);
        fmt.setFontFamilies(isMono ? QStringList{} : QStringList{QStringLiteral("monospace")});
        cursor.mergeCharFormat(fmt);
    } else if (formatAction == "h1" || formatAction == "h2" || formatAction == "h3" || formatAction == "p") {
        QTextBlockFormat bf;
        const int targetLevel = (formatAction == "h1") ? 1 : (formatAction == "h2") ? 2 : (formatAction == "h3") ? 3 : 0;
        const int curLevel = cursor.blockFormat().headingLevel();
        const int newLevel = (curLevel == targetLevel) ? 0 : targetLevel;
        bf.setHeadingLevel(newLevel);
        cursor.mergeBlockFormat(bf);
        QTextCharFormat cf;
        cf.setFontWeight(newLevel > 0 ? QFont::Bold : QFont::Normal);
        cf.setProperty(QTextFormat::FontSizeAdjustment, newLevel == 1 ? 3 : newLevel == 2 ? 2 : newLevel == 3 ? 1 : 0);
        QTextCursor blockCursor = cursor;
        blockCursor.select(QTextCursor::BlockUnderCursor);
        blockCursor.mergeCharFormat(cf);
    } else {
        return false;
    }

    return updateBodyFromDocument(doc);
}

bool Backend::updateDateTimeStrings(const QString &dateStr, const QString &timeStr) {
    if (!m_hasSelection)
        return false;
    const QDate d = QDate::fromString(dateStr.trimmed(), "yyyy-MM-dd");
    const QTime t = QTime::fromString(timeStr.trimmed(), "HH:mm");
    if (!d.isValid() || !t.isValid()) {
        setStatus(tr("Use YYYY-MM-DD and HH:MM format for date and time."));
        return false;
    }

    m_current.dateTime = QDateTime(d, t);
    applyMoonForCurrentDate();
    emit selectionChanged();
    markDirty(true);
    return saveCurrentEntry();
}

void Backend::updateLocation(const QString &label, double latitude, double longitude) {
    if (!m_hasSelection)
        return;
    m_current.location = label.trimmed();
    m_current.latitude = latitude;
    m_current.longitude = longitude;
    emit selectionChanged();
    markDirty(true);
    scheduleAutosave();
}

void Backend::updateWeather(const QString &weatherText) {
    if (!m_hasSelection)
        return;
    m_current.weather = weatherText.trimmed();
    emit selectionChanged();
    markDirty(true);
    scheduleAutosave();
}

void Backend::addTag(const QString &tag) {
    if (!m_hasSelection)
        return;
    QString clean = tag.trimmed();
    if (clean.startsWith('#'))
        clean.remove(0, 1);
    if (clean.isEmpty())
        return;
    for (const QString &existing : m_current.tags) {
        if (existing.compare(clean, Qt::CaseInsensitive) == 0)
            return;
    }
    m_current.tags.append(clean);
    emit selectionChanged();
    markDirty(true);
    scheduleAutosave();
}

void Backend::removeTag(const QString &tag) {
    if (!m_hasSelection)
        return;
    m_current.tags.removeAll(tag);
    emit selectionChanged();
    markDirty(true);
    scheduleAutosave();
}

void Backend::moveEntryToJournal(const QString &journal) {
    if (!m_hasSelection || journal.isEmpty() || journal == m_current.journal)
        return;
    m_current.journal = journal;
    markDirty(true);
    saveCurrentEntry();
}

bool Backend::saveCurrentEntry() {
    m_autosaveTimer.stop();
    if (!m_hasSelection)
        return false;

    const QString oldFilePath = m_current.filePath;
    const QString oldId = m_current.id;
    const QStringList oldTags = m_current.tags;
    const QString oldTitle = m_current.title;
    if (m_current.title.trimmed().isEmpty())
        m_current.title = Storage::deriveTitle(m_current);

    // Keep in-memory body/title intact across reload() so autosave never appends
    // a trailing newline or resets the user's cursor while actively typing.
    const QString inMemoryBody = m_current.body;
    const QString inMemoryTitle = m_current.title;

    QString err;
    suppressSelfWatch();
    if (!m_storage.saveEntry(m_current, &err)) {
        setStatus(err.isEmpty() ? tr("Failed to save entry.") : err);
        return false;
    }

    if (m_externalUpdateAvailable) {
        m_externalUpdateAvailable = false;
        emit syncStateChanged();
    }
    markDirty(false);

    const bool relocated = (oldFilePath != m_current.filePath);
    if (relocated) {
        reload();
        if (m_hasSelection && m_current.body != inMemoryBody && (inMemoryBody + '\n') == m_current.body)
            m_current.body = inMemoryBody;
        if (m_hasSelection && m_current.title != inMemoryTitle && !inMemoryTitle.trimmed().isEmpty())
            m_current.title = inMemoryTitle;
        emit selectionChanged();
    } else {
        // Fast in-place update: avoid rescanning every entry file on disk during autosave.
        const auto it = std::find_if(m_allEntries.begin(), m_allEntries.end(),
                                     [&oldId](const JournalEntry &e) { return e.id == oldId; });
        bool metaChanged = (oldTitle != m_current.title || oldTags != m_current.tags);
        if (it != m_allEntries.end()) {
            const bool bodyPrefixChanged = (it->body.left(180) != m_current.body.left(180));
            metaChanged = metaChanged || bodyPrefixChanged || (it->assets != m_current.assets);
            *it = m_current;
        } else {
            m_allEntries.append(m_current);
            metaChanged = true;
        }

        if (oldTags != m_current.tags) {
            QHash<QString, int> tagCounts;
            for (const JournalEntry &e : m_allEntries) {
                for (const QString &tag : e.tags)
                    tagCounts[tag] = tagCounts.value(tag) + 1;
            }
            QList<QPair<QString, int>> sortedTags;
            for (auto tit = tagCounts.cbegin(); tit != tagCounts.cend(); ++tit)
                sortedTags.append({tit.key(), tit.value()});
            std::sort(sortedTags.begin(), sortedTags.end(), [](const auto &a, const auto &b) {
                if (a.second != b.second)
                    return a.second > b.second;
                return a.first.compare(b.first, Qt::CaseInsensitive) < 0;
            });
            m_allTags.clear();
            for (const auto &pair : sortedTags) {
                QVariantMap item;
                item.insert("name", pair.first);
                item.insert("count", pair.second);
                m_allTags.append(item);
            }
        }

        if (metaChanged) {
            rebuildFilteredEntries(false);
            emit libraryChanged();
        }
    }

    setStatus(tr("Saved %1").arg(QFileInfo(m_current.filePath).fileName()));
    return true;
}

bool Backend::isAssetSharedByOtherEntry(const QString &targetEntryFilePath,
                                        const QDir &entryDir,
                                        const QString &targetAbsAssetPath) const {
    const QString targetAbsFile = QDir::cleanPath(targetEntryFilePath);
    for (const JournalEntry &other : m_allEntries) {
        if (QDir::cleanPath(other.filePath) == targetAbsFile)
            continue;
        const QDir otherDir = QFileInfo(other.filePath).dir();
        if (otherDir.absolutePath() != entryDir.absolutePath())
            continue;
        for (const QString &otherRel : other.assets) {
            QString onorm = QDir::fromNativeSeparators(otherRel.trimmed());
            if (onorm.startsWith("./"))
                onorm = onorm.mid(2);
            if (QDir::cleanPath(otherDir.filePath(onorm)) == targetAbsAssetPath)
                return true;
        }
    }
    return false;
}

bool Backend::deleteCurrentEntry() {
    if (!m_hasSelection)
        return false;
    return deleteEntryById(m_current.id);
}

bool Backend::deleteEntryById(const QString &id) {
    if (id.trimmed().isEmpty())
        return false;

    const bool deletingCurrent = (m_hasSelection && m_current.id == id);
    if (deletingCurrent)
        m_autosaveTimer.stop();

    JournalEntry target;
    bool found = false;
    if (deletingCurrent) {
        target = m_current;
        found = true;
    } else {
        const auto it = std::find_if(m_allEntries.cbegin(), m_allEntries.cend(),
                                     [&id](const JournalEntry &e) { return e.id == id; });
        if (it != m_allEntries.cend()) {
            target = *it;
            found = true;
        }
    }

    if (!found) {
        setStatus(tr("Could not find entry to delete."));
        return false;
    }

    // Collect every unique Assets/... file referenced by this entry (frontmatter + body).
    QStringList entryAssets = target.assets;
    static const QRegularExpression assetRefRe(R"re((Assets/[^\s\)\]"'>]+))re");
    auto refIt = assetRefRe.globalMatch(target.body);
    while (refIt.hasNext()) {
        const QString rel = refIt.next().captured(1);
        if (!entryAssets.contains(rel))
            entryAssets.append(rel);
    }

    const QDir entryDir = QFileInfo(target.filePath).dir();
    const QString assetsDirAbs = QDir::cleanPath(entryDir.filePath(QStringLiteral("Assets")));

    QString err;
    suppressSelfWatch();
    if (!m_storage.deleteEntry(target, &err)) {
        setStatus(err);
        return false;
    }

    // Remove only Assets/ files belonging exclusively to this entry.
    int removedAssets = 0;
    int keptSharedAssets = 0;
    QSet<QString> handledAbs;
    for (const QString &rawRel : entryAssets) {
        QString normRel = QDir::fromNativeSeparators(rawRel.trimmed());
        if (normRel.startsWith("./"))
            normRel = normRel.mid(2);
        normRel = QDir::cleanPath(normRel);
        if (!normRel.startsWith("Assets/") || normRel.contains(".."))
            continue;
        const QString absAsset = QDir::cleanPath(entryDir.filePath(normRel));
        if (!absAsset.startsWith(assetsDirAbs + "/") || handledAbs.contains(absAsset))
            continue;
        handledAbs.insert(absAsset);
        if (!QFileInfo::exists(absAsset))
            continue;

        if (isAssetSharedByOtherEntry(target.filePath, entryDir, absAsset)) {
            ++keptSharedAssets;
        } else if (QFile::remove(absAsset)) {
            ++removedAssets;
        }
    }

    if (deletingCurrent) {
        m_hasSelection = false;
        m_current = {};
        if (m_externalUpdateAvailable) {
            m_externalUpdateAvailable = false;
            emit syncStateChanged();
        }
        markDirty(false);
        reload();
    } else {
        const bool preserveDirty = m_dirty && m_hasSelection;
        const JournalEntry unsavedCurrent = m_current;
        reload();
        if (preserveDirty && m_hasSelection && m_current.id == unsavedCurrent.id) {
            m_current = unsavedCurrent;
            markDirty(true);
            emit selectionChanged();
        }
    }

    const QString label = target.title.isEmpty() ? QFileInfo(target.filePath).fileName() : target.title;
    if (removedAssets > 0 && keptSharedAssets > 0) {
        setStatus(tr("Deleted \"%1\" and %2 asset(s) (%3 shared kept).")
                      .arg(label).arg(removedAssets).arg(keptSharedAssets));
    } else if (removedAssets > 0) {
        setStatus(tr("Deleted \"%1\" and %2 asset(s).").arg(label).arg(removedAssets));
    } else if (keptSharedAssets > 0) {
        setStatus(tr("Deleted \"%1\" (%2 shared asset(s) kept).").arg(label).arg(keptSharedAssets));
    } else {
        setStatus(tr("Deleted \"%1\".").arg(label));
    }
    return true;
}

bool Backend::createJournal(const QString &name, const QString &icon) {
    QString err;
    suppressSelfWatch();
    if (!m_storage.createJournal(name, icon, &err)) {
        setStatus(err);
        return false;
    }
    const QString clean = Storage::sanitizeJournalName(name);
    reload();
    setActiveJournal(clean);
    setStatus(tr("Created journal \"%1\"").arg(clean));
    return true;
}

bool Backend::renameJournal(const QString &oldName, const QString &newName) {
    return updateJournal(oldName, newName, {});
}

bool Backend::updateJournal(const QString &oldName, const QString &newName, const QString &icon) {
    if (m_dirty && m_hasSelection)
        saveCurrentEntry();

    const QString cleanOld = Storage::sanitizeJournalName(oldName);
    const QString cleanNew = Storage::sanitizeJournalName(newName);
    const bool renamed = (cleanOld != cleanNew);

    QString err;
    suppressSelfWatch();
    if (renamed && !m_storage.renameJournal(cleanOld, cleanNew, &err)) {
        setStatus(err);
        return false;
    }
    if (!icon.trimmed().isEmpty() && !m_storage.setJournalIcon(cleanNew, icon.trimmed(), &err)) {
        setStatus(err);
        return false;
    }

    bool filterUpdated = false;
    if (renamed) {
        if (m_activeJournal == cleanOld) {
            m_activeJournal = cleanNew;
            m_settings.setValue("ui/activeJournal", m_activeJournal);
            filterUpdated = true;
        }
        if (m_hasSelection && m_current.journal == cleanOld) {
            m_current.journal = cleanNew;
            const QString oldPrefix = cleanOld + "/";
            if (m_current.id.startsWith(oldPrefix))
                m_current.id = cleanNew + "/" + m_current.id.mid(oldPrefix.size());
            m_current.filePath = QDir::cleanPath(m_storage.rootDir() + "/" + m_current.id);
        }
    }

    reload();
    if (filterUpdated)
        emit filterChanged();
    if (renamed)
        setStatus(tr("Renamed journal \"%1\" to \"%2\"").arg(cleanOld, cleanNew));
    else
        setStatus(tr("Updated journal \"%1\"").arg(cleanNew));
    return true;
}

bool Backend::setJournalIcon(const QString &journal, const QString &icon) {
    QString err;
    if (!m_storage.setJournalIcon(journal, icon, &err)) {
        setStatus(err);
        return false;
    }
    reload();
    setStatus(tr("Updated icon for \"%1\"").arg(journal));
    return true;
}

void Backend::chooseDataRoot() {
    if (!m_filePicker) {
        setStatus(tr("File picker is unavailable."));
        return;
    }
    m_filePicker->openDirectory(tr("Choose Journal Storage Folder"), [this](const QString &path, const QString &err) {
        if (!err.isEmpty()) {
            setStatus(err);
            return;
        }
        if (!path.isEmpty())
            setDataRoot(path);
    });
}

void Backend::attachImageDialog() {
    if (!m_hasSelection || !m_filePicker)
        return;
    m_filePicker->openFile(
        tr("Attach Image"),
        {"image/png", "image/jpeg", "image/webp", "image/gif"},
        [this](const QString &path, const QString &err) {
            if (!err.isEmpty()) {
                setStatus(err);
                return;
            }
            if (!path.isEmpty())
                attachFileFromPath(path);
        });
}

void Backend::attachPdfDialog() {
    if (!m_hasSelection || !m_filePicker)
        return;
    m_filePicker->openFile(
        tr("Attach PDF"),
        {"application/pdf"},
        [this](const QString &path, const QString &err) {
            if (!err.isEmpty()) {
                setStatus(err);
                return;
            }
            if (!path.isEmpty())
                attachFileFromPath(path);
        });
}

bool Backend::attachFileFromPath(const QString &path, int cursorPosition) {
    if (!m_hasSelection)
        return false;

    QString localPath = path;
    if (localPath.startsWith("file://"))
        localPath = QUrl(localPath).toLocalFile();

    const QFileInfo fi(localPath);
    if (!fi.exists()) {
        setStatus(tr("File not found: %1").arg(localPath));
        return false;
    }

    QString err;
    const QString ext = fi.suffix().toLower();
    if (ext == "pdf") {
        const QString rel = m_storage.attachPdf(m_current, localPath, &err);
        if (rel.isEmpty()) {
            setStatus(err);
            return false;
        }
        const QString snippet = QString("\n[%1](%2)\n").arg(fi.fileName(), rel);
        insertSnippetIntoBody(snippet, cursorPosition);
        saveCurrentEntry();
        setStatus(tr("Attached PDF to Assets."));
        return true;
    }

    const qint64 beforeBytes = fi.size();
    const QString rel = m_storage.attachCompressedImage(m_current, localPath, m_maxImageDimension, m_jpegQuality, &err);
    if (rel.isEmpty()) {
        setStatus(err);
        return false;
    }

    const QString absDest = QFileInfo(m_current.filePath).dir().filePath(rel);
    const qint64 afterBytes = QFileInfo(absDest).size();
    const QString snippet = QString("\n![%1](%2)\n").arg(fi.completeBaseName(), rel);
    insertSnippetIntoBody(snippet, cursorPosition);
    saveCurrentEntry();
    setStatus(tr("Compressed image (%1 KB -> %2 KB) into Assets.")
                  .arg(std::max<qint64>(1, beforeBytes / 1024))
                  .arg(std::max<qint64>(1, afterBytes / 1024)));
    return true;
}

bool Backend::attachQImage(const QImage &image, int cursorPosition, const QString &nameHint) {
    if (!m_hasSelection || image.isNull())
        return false;

    QString err;
    const QString rel = m_storage.attachCompressedQImage(
        m_current, image, nameHint, m_maxImageDimension, m_jpegQuality, &err);
    if (rel.isEmpty()) {
        setStatus(err);
        return false;
    }

    const QString absDest = QFileInfo(m_current.filePath).dir().filePath(rel);
    const qint64 afterBytes = QFileInfo(absDest).size();
    const QString snippet = QString("\n![%1](%2)\n").arg(nameHint, rel);
    insertSnippetIntoBody(snippet, cursorPosition);
    saveCurrentEntry();
    setStatus(tr("Pasted image (%1 KB) into Assets.").arg(std::max<qint64>(1, afterBytes / 1024)));
    return true;
}

namespace {

QImage readClipboardImage(const QClipboard *cb) {
    if (!cb)
        return {};
    const QMimeData *mime = cb->mimeData();
    if (mime) {
        if (mime->hasImage()) {
            QImage img = qvariant_cast<QImage>(mime->imageData());
            if (!img.isNull())
                return img;
        }
        // Wayland compositors frequently expose raw image/* MIME formats without hasImage().
        const QStringList preferredFormats{
            QStringLiteral("image/png"),
            QStringLiteral("image/jpeg"),
            QStringLiteral("image/webp"),
            QStringLiteral("image/gif"),
            QStringLiteral("image/bmp"),
        };
        for (const QString &fmt : preferredFormats) {
            if (mime->hasFormat(fmt)) {
                const QByteArray bytes = mime->data(fmt);
                QImage img = QImage::fromData(bytes);
                if (!img.isNull())
                    return img;
            }
        }
        for (const QString &fmt : mime->formats()) {
            if (fmt.startsWith(QLatin1String("image/"))) {
                QImage img = QImage::fromData(mime->data(fmt));
                if (!img.isNull())
                    return img;
            }
        }
    }
    const QImage direct = cb->image();
    if (!direct.isNull())
        return direct;
    return {};
}

} // namespace

bool Backend::pasteFromClipboard(int cursorPosition) {
    if (!m_hasSelection)
        return false;

    const QClipboard *cb = QGuiApplication::clipboard();
    if (!cb)
        return false;

    const QImage clipImg = readClipboardImage(cb);
    if (!clipImg.isNull())
        return attachQImage(clipImg, cursorPosition, QStringLiteral("pasted-image"));

    const QMimeData *mime = cb->mimeData();
    if (!mime)
        return false;

    if (mime->hasUrls()) {
        bool attachedAny = false;
        for (const QUrl &url : mime->urls()) {
            if (!url.isLocalFile())
                continue;
            const QString local = url.toLocalFile();
            const QString ext = QFileInfo(local).suffix().toLower();
            if (ext == "png" || ext == "jpg" || ext == "jpeg" || ext == "webp" || ext == "gif" || ext == "pdf") {
                if (attachFileFromPath(local, cursorPosition))
                    attachedAny = true;
            }
        }
        if (attachedAny)
            return true;
    }

    return false;
}

namespace {

void insertImageAtCursor(QTextDocument *td, int cursorPosition, const QString &absPath,
                         const QString &alt, int maxImageWidth) {
    if (!td)
        return;
    const int maxPos = td->characterCount() > 0 ? td->characterCount() - 1 : 0;
    const int pos = (cursorPosition >= 0 && cursorPosition <= maxPos) ? cursorPosition : maxPos;
    QTextCursor cursor(td);
    cursor.setPosition(pos);

    QImageReader reader(absPath);
    reader.setAutoTransform(true);
    QSize sz = reader.size();
    QTextImageFormat imgFmt;
    imgFmt.setName(QUrl::fromLocalFile(absPath).toString());
    imgFmt.setProperty(QTextFormat::ImageAltText, alt);
    imgFmt.setProperty(QTextFormat::ImageTitle, alt);
    if (sz.isValid() && sz.width() > 0 && sz.height() > 0) {
        int w = sz.width();
        int h = sz.height();
        if (maxImageWidth > 0 && w > maxImageWidth) {
            h = qMax(1, (h * maxImageWidth) / w);
            w = maxImageWidth;
        }
        imgFmt.setWidth(w);
        imgFmt.setHeight(h);
    } else if (maxImageWidth > 0) {
        imgFmt.setWidth(maxImageWidth);
    }

    if (pos > 0 && td->characterAt(pos - 1) != QChar::ParagraphSeparator)
        cursor.insertBlock();
    cursor.insertImage(imgFmt);
    cursor.insertBlock();
}

void insertPdfLinkAtCursor(QTextDocument *td, int cursorPosition, const QString &absPath,
                           const QString &label) {
    if (!td)
        return;
    const int maxPos = td->characterCount() > 0 ? td->characterCount() - 1 : 0;
    const int pos = (cursorPosition >= 0 && cursorPosition <= maxPos) ? cursorPosition : maxPos;
    QTextCursor cursor(td);
    cursor.setPosition(pos);
    QTextCharFormat linkFmt;
    linkFmt.setAnchor(true);
    linkFmt.setAnchorHref(QUrl::fromLocalFile(absPath).toString());
    linkFmt.setFontUnderline(true);
    cursor.insertText(label, linkFmt);
    cursor.insertBlock();
}

} // namespace

bool Backend::attachFileIntoRichDocument(QQuickTextDocument *doc, const QString &path,
                                         int cursorPosition, int maxImageWidth) {
    if (!m_hasSelection || !doc || !doc->textDocument())
        return false;

    QString localPath = path;
    if (localPath.startsWith("file://"))
        localPath = QUrl(localPath).toLocalFile();

    const QFileInfo fi(localPath);
    if (!fi.exists()) {
        setStatus(tr("File not found: %1").arg(localPath));
        return false;
    }

    QString err;
    const QString ext = fi.suffix().toLower();
    if (ext == "pdf") {
        const QString rel = m_storage.attachPdf(m_current, localPath, &err);
        if (rel.isEmpty()) {
            setStatus(err);
            return false;
        }
        const QString absDest = QFileInfo(m_current.filePath).dir().filePath(rel);
        insertPdfLinkAtCursor(doc->textDocument(), cursorPosition, absDest, fi.fileName());
        updateBodyFromDocument(doc);
        saveCurrentEntry();
        setStatus(tr("Attached PDF to Assets."));
        return true;
    }

    const qint64 beforeBytes = fi.size();
    const QString rel = m_storage.attachCompressedImage(m_current, localPath, m_maxImageDimension, m_jpegQuality, &err);
    if (rel.isEmpty()) {
        setStatus(err);
        return false;
    }

    const QString absDest = QFileInfo(m_current.filePath).dir().filePath(rel);
    const qint64 afterBytes = QFileInfo(absDest).size();
    insertImageAtCursor(doc->textDocument(), cursorPosition, absDest, fi.completeBaseName(), maxImageWidth);
    updateBodyFromDocument(doc);
    saveCurrentEntry();
    setStatus(tr("Compressed image (%1 KB -> %2 KB) into Assets.")
                  .arg(std::max<qint64>(1, beforeBytes / 1024))
                  .arg(std::max<qint64>(1, afterBytes / 1024)));
    return true;
}

bool Backend::pasteIntoRichDocument(QQuickTextDocument *doc, int cursorPosition, int maxImageWidth) {
    if (!m_hasSelection || !doc || !doc->textDocument())
        return false;

    const QClipboard *cb = QGuiApplication::clipboard();
    if (!cb)
        return false;

    const QImage img = readClipboardImage(cb);
    if (!img.isNull()) {
        QString err;
        const QString rel = m_storage.attachCompressedQImage(
            m_current, img, QStringLiteral("pasted-image"), m_maxImageDimension, m_jpegQuality, &err);
        if (rel.isEmpty()) {
            setStatus(err);
            return false;
        }
        const QString absDest = QFileInfo(m_current.filePath).dir().filePath(rel);
        const qint64 afterBytes = QFileInfo(absDest).size();
        insertImageAtCursor(doc->textDocument(), cursorPosition, absDest, QStringLiteral("pasted-image"), maxImageWidth);
        updateBodyFromDocument(doc);
        saveCurrentEntry();
        setStatus(tr("Pasted image (%1 KB) into Assets.").arg(std::max<qint64>(1, afterBytes / 1024)));
        return true;
    }

    const QMimeData *mime = cb->mimeData();
    if (!mime)
        return false;

    if (mime->hasUrls()) {
        bool attachedAny = false;
        for (const QUrl &url : mime->urls()) {
            if (!url.isLocalFile())
                continue;
            const QString local = url.toLocalFile();
            const QString ext = QFileInfo(local).suffix().toLower();
            if (ext == "png" || ext == "jpg" || ext == "jpeg" || ext == "webp" || ext == "gif" || ext == "pdf") {
                if (attachFileIntoRichDocument(doc, local, cursorPosition, maxImageWidth))
                    attachedAny = true;
            }
        }
        if (attachedAny)
            return true;
    }

    return false;
}

void Backend::insertSnippetIntoBody(const QString &snippet, int cursorPosition) {
    if (cursorPosition >= 0 && cursorPosition <= m_current.body.size())
        m_current.body.insert(cursorPosition, snippet);
    else
        m_current.body += snippet;
    emit selectionChanged();
    emit insertMarkdownSnippet(snippet);
}

void Backend::openAsset(const QString &relativeAssetPath) {
    if (!m_hasSelection)
        return;
    const QString abs = QFileInfo(m_current.filePath).dir().filePath(relativeAssetPath);
    if (QFileInfo::exists(abs))
        QDesktopServices::openUrl(QUrl::fromLocalFile(abs));
}

QString Backend::syncthingStatusSummary() const {
    if (m_storage.rootDir().isEmpty())
        return tr("Choose a storage folder first.");
    QStringList parts;
    if (syncthingDetected())
        parts << tr("Syncthing folder detected (.stfolder found)");
    else
        parts << tr("Standard folder (share via Syncthing to sync across workstations)");
    if (hasStignore())
        parts << tr(".stignore present");
    else
        parts << tr("no .stignore yet");
    if (m_conflictCount > 0)
        parts << tr("%1 sync conflict(s)").arg(m_conflictCount);
    return parts.join(" · ");
}

bool Backend::writeSyncthingIgnore() {
    QString err;
    suppressSelfWatch();
    if (!m_storage.ensureSyncthingIgnore(&err)) {
        setStatus(err);
        return false;
    }
    emit syncStateChanged();
    setStatus(tr("Updated .stignore with recommended Syncthing rules."));
    return true;
}

bool Backend::keepConflictAsNewEntry() {
    if (!m_hasSelection || !m_current.isSyncConflict)
        return false;
    QString err;
    suppressSelfWatch();
    if (!m_storage.promoteConflictToNewEntry(m_current, &err)) {
        setStatus(err);
        return false;
    }
    markDirty(false);
    reload();
    emit selectionChanged();
    setStatus(tr("Saved conflict copy as %1").arg(QFileInfo(m_current.filePath).fileName()));
    return true;
}

void Backend::selectNextConflict() {
    if (m_conflictCount == 0)
        return;
    int startIdx = -1;
    if (m_hasSelection) {
        for (int i = 0; i < m_allEntries.size(); ++i) {
            if (m_allEntries[i].id == m_current.id) {
                startIdx = i;
                break;
            }
        }
    }
    for (int offset = 1; offset <= m_allEntries.size(); ++offset) {
        const JournalEntry &e = m_allEntries[(startIdx + offset) % m_allEntries.size()];
        if (e.isSyncConflict) {
            if (m_activeJournal != "" && m_activeJournal != e.journal)
                setActiveJournal("");
            selectEntry(e.id);
            return;
        }
    }
}

void Backend::reloadCurrentEntryFromDisk() {
    m_externalUpdateAvailable = false;
    markDirty(false);
    reload();
    emit syncStateChanged();
    setStatus(tr("Reloaded latest entry from disk."));
}

void Backend::dismissExternalUpdate() {
    m_externalUpdateAvailable = false;
    emit syncStateChanged();
    setStatus(tr("Keeping your local edits — saving will overwrite the synced file."));
}

void Backend::copyToClipboard(const QString &text) {
    if (QClipboard *cb = QGuiApplication::clipboard()) {
        cb->setText(text);
        setStatus(tr("Copied to clipboard."));
    }
}

void Backend::suppressSelfWatch() {
    m_selfWriteTimer.restart();
}

void Backend::rebuildFolderWatcher() {
    const QStringList oldDirs = m_folderWatcher.directories();
    if (!oldDirs.isEmpty())
        m_folderWatcher.removePaths(oldDirs);
    const QStringList oldFiles = m_folderWatcher.files();
    if (!oldFiles.isEmpty())
        m_folderWatcher.removePaths(oldFiles);

    const QString root = m_storage.rootDir();
    if (root.isEmpty() || !QDir(root).exists())
        return;

    QStringList dirsToWatch;
    dirsToWatch.append(root);
    QDirIterator it(root, QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString d = it.next();
        const QString rel = QDir(root).relativeFilePath(d);
        if (rel.startsWith('.') || rel.contains("/.") || rel.endsWith("/Assets") || rel.contains("/Assets/"))
            continue;
        dirsToWatch.append(d);
        if (dirsToWatch.size() >= 200)
            break;
    }
    m_folderWatcher.addPaths(dirsToWatch);

    if (m_hasSelection && !m_current.filePath.isEmpty() && QFileInfo::exists(m_current.filePath))
        m_folderWatcher.addPath(m_current.filePath);
}

void Backend::handleExternalFileChange() {
    if (m_autosaveTimer.isActive()) {
        // Defer external sync reload while the user is actively typing.
        m_watchDebounce.start();
        return;
    }
    if (m_dirty && m_hasSelection && !m_current.filePath.isEmpty() && QFileInfo::exists(m_current.filePath)) {
        const JournalEntry diskEntry = m_storage.loadEntryFromFile(m_current.filePath, m_current.journal);
        if (diskEntry.body != m_current.body || diskEntry.title != m_current.title) {
            if (!m_externalUpdateAvailable) {
                m_externalUpdateAvailable = true;
                emit syncStateChanged();
                setStatus(tr("Active entry changed on disk (sync) — click Reload or keep your edits."));
            }
        }
        rebuildFolderWatcher();
        return;
    }
    const QString prevId = m_hasSelection ? m_current.id : QString();
    reload();
    if (!prevId.isEmpty() && m_hasSelection && m_current.id == prevId)
        setStatus(tr("Synced updates from disk."));
    else if (m_conflictCount > 0)
        setStatus(tr("Detected %1 sync conflict(s) in journal folder.").arg(m_conflictCount));
}

bool Backend::deleteAsset(const QString &relativeAssetPath) {
    if (!m_hasSelection || relativeAssetPath.trimmed().isEmpty())
        return false;

    QString normRel = QDir::fromNativeSeparators(relativeAssetPath.trimmed());
    if (normRel.startsWith("./"))
        normRel = normRel.mid(2);
    normRel = QDir::cleanPath(normRel);

    const QDir entryDir = QFileInfo(m_current.filePath).dir();
    const QString targetAbs = QDir::cleanPath(entryDir.filePath(normRel));
    const QString currentAbsFile = QDir::cleanPath(m_current.filePath);

    // Only delete the file from Assets/ if no other entry in the same folder references it.
    const bool sharedByOtherEntry = isAssetSharedByOtherEntry(currentAbsFile, entryDir, targetAbs);

    QString err;
    suppressSelfWatch();
    if (!m_storage.removeAsset(m_current, normRel, !sharedByOtherEntry, &err)) {
        setStatus(err);
        return false;
    }

    const QString fileName = QFileInfo(normRel).fileName();
    if (!saveCurrentEntry())
        return false;

    // Force QML bindings and editors to refresh immediately.
    emit selectionChanged();
    emit libraryChanged();
    if (sharedByOtherEntry)
        setStatus(tr("Removed \"%1\" from this entry (file kept because another entry uses it).").arg(fileName));
    else
        setStatus(tr("Deleted \"%1\" from entry and Assets.").arg(fileName));
    return true;
}

void Backend::detectLocationForEntry() {
    m_lastWeatherAction = QStringLiteral("location");
    clearWeatherError();
    m_pendingLocationEntryId = m_hasSelection ? m_current.id : QString();
    m_weather.detectLocation();
}

void Backend::searchLocations(const QString &query) {
    m_weather.searchLocations(query);
}

void Backend::addFavoriteLocation(const QString &label, double latitude, double longitude) {
    const QString clean = label.trimmed();
    if (clean.isEmpty())
        return;

    for (const QVariant &v : m_favoriteLocations) {
        const QVariantMap m = v.toMap();
        if (m.value("label").toString().compare(clean, Qt::CaseInsensitive) == 0) {
            setStatus(tr("\"%1\" is already in favorites.").arg(clean));
            return;
        }
    }

    QVariantMap entry;
    entry.insert("label", clean);
    entry.insert("latitude", latitude);
    entry.insert("longitude", longitude);
    m_favoriteLocations.append(entry);
    saveFavorites();
    emit settingsChanged();
    setStatus(tr("Saved \"%1\" to favorite locations.").arg(clean));
}

void Backend::removeFavoriteLocation(int index) {
    if (index < 0 || index >= m_favoriteLocations.size())
        return;
    m_favoriteLocations.removeAt(index);
    saveFavorites();
    emit settingsChanged();
}

void Backend::applyFavoriteLocation(int index) {
    if (index < 0 || index >= m_favoriteLocations.size())
        return;
    const QVariantMap fav = m_favoriteLocations.at(index).toMap();
    const QString label = fav.value("label").toString();
    const double lat = fav.contains("latitude") && !fav.value("latitude").isNull()
                           ? fav.value("latitude").toDouble()
                           : std::numeric_limits<double>::quiet_NaN();
    const double lon = fav.contains("longitude") && !fav.value("longitude").isNull()
                           ? fav.value("longitude").toDouble()
                           : std::numeric_limits<double>::quiet_NaN();

    if (m_hasSelection) {
        updateLocation(label, lat, lon);
        if (m_autoFetchWeather && !std::isnan(lat) && !std::isnan(lon))
            fetchWeatherForEntry();
        setStatus(tr("Location set to %1").arg(label));
    }
}

void Backend::loadFavorites() {
    m_favoriteLocations.clear();
    const QByteArray raw = m_settings.value("location/favoritesJson").toByteArray();
    if (raw.isEmpty())
        return;
    const QJsonArray arr = QJsonDocument::fromJson(raw).array();
    for (const QJsonValue &v : arr) {
        const QJsonObject obj = v.toObject();
        QVariantMap map;
        map.insert("label", obj.value("label").toString());
        if (obj.contains("latitude") && obj.value("latitude").isDouble())
            map.insert("latitude", obj.value("latitude").toDouble());
        else
            map.insert("latitude", std::numeric_limits<double>::quiet_NaN());
        if (obj.contains("longitude") && obj.value("longitude").isDouble())
            map.insert("longitude", obj.value("longitude").toDouble());
        else
            map.insert("longitude", std::numeric_limits<double>::quiet_NaN());
        if (!map.value("label").toString().isEmpty())
            m_favoriteLocations.append(map);
    }
}

void Backend::saveFavorites() {
    QJsonArray arr;
    for (const QVariant &v : m_favoriteLocations) {
        const QVariantMap m = v.toMap();
        QJsonObject obj;
        obj.insert("label", m.value("label").toString());
        const double lat = m.value("latitude").toDouble();
        const double lon = m.value("longitude").toDouble();
        if (!std::isnan(lat) && !std::isnan(lon)) {
            obj.insert("latitude", lat);
            obj.insert("longitude", lon);
        }
        arr.append(obj);
    }
    m_settings.setValue("location/favoritesJson", QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

void Backend::fetchWeatherForEntry() {
    if (!m_hasSelection)
        return;
    double lat = m_current.latitude;
    double lon = m_current.longitude;
    if (std::isnan(lat) || std::isnan(lon)) {
        lat = m_defaultLatitude;
        lon = m_defaultLongitude;
    }
    if (std::isnan(lat) || std::isnan(lon)) {
        setStatus(tr("Set or detect a location first to fetch weather."));
        return;
    }
    m_lastWeatherAction = QStringLiteral("weather");
    clearWeatherError();
    m_pendingWeatherEntryId = m_current.id;
    m_weather.fetchWeather(lat, lon, m_current.dateTime);
}

void Backend::retryLastWeatherAction() {
    const QString action = m_weatherErrorAction.isEmpty() ? m_lastWeatherAction : m_weatherErrorAction;
    clearWeatherError();
    if (action == QLatin1String("weather"))
        fetchWeatherForEntry();
    else
        detectLocationForEntry();
}

void Backend::clearWeatherError() {
    if (m_weatherError.isEmpty() && m_weatherErrorAction.isEmpty())
        return;
    m_weatherError.clear();
    m_weatherErrorAction.clear();
    emit weatherErrorChanged();
}

void Backend::sendTestNotification() {
    if (m_notifier.sendNotification(
            tr("VaultLog Reminder"),
            tr("Current streak: %1 days. Keep writing!").arg(m_streaks.currentStreak))) {
        setStatus(tr("Sent desktop notification."));
    }
}

void Backend::triggerRclonePush() {
    m_rclone.push(m_storage.rootDir(), m_rcloneRemote);
}

void Backend::triggerRclonePull() {
    m_rclone.pull(m_storage.rootDir(), m_rcloneRemote);
}

void Backend::setThemePreset(const QString &preset) {
    if (!m_theme)
        return;
    m_theme->setPreset(preset);
    m_settings.setValue("ui/themePreset", m_theme->preset());
}

void Backend::setLeatherEnabled(bool enabled) {
    if (!m_theme)
        return;
    m_theme->setLeatherEnabled(enabled);
    m_settings.setValue("ui/leatherEnabled", m_theme->leatherEnabled());
}

void Backend::setPageMode(const QString &mode) {
    if (!m_theme)
        return;
    m_theme->setPageMode(mode);
    m_settings.setValue("ui/pageMode", m_theme->pageMode());
    emit selectionChanged();
}

void Backend::setSpineStyle(const QString &style) {
    if (!m_theme)
        return;
    m_theme->setSpineStyle(style);
    m_settings.setValue("ui/spineStyle", m_theme->spineStyle());
}

void Backend::setEditorFontStyle(const QString &style) {
    if (!m_theme)
        return;
    m_theme->setEditorFontStyle(style);
    m_settings.setValue("ui/editorFontStyle", m_theme->editorFontStyle());
}

void Backend::setScanlinesEnabled(bool enabled) {
    if (!m_theme)
        return;
    m_theme->setScanlinesEnabled(enabled);
    m_settings.setValue("ui/scanlinesEnabled", m_theme->scanlinesEnabled());
}

void Backend::runAsyncImportExport(
    const QString &initialStage,
    std::function<ImportExportResult(const ImportExportProgress &)> workerTask,
    std::function<void(const ImportExportResult &)> onFinishedOnMainThread) {
    if (m_importExportBusy) {
        setStatus(tr("An import or export operation is already working."));
        return;
    }

    m_importExportBusy = true;
    m_importExportProgress = -1.0;
    m_importExportStatusText = initialStage.isEmpty() ? tr("Working...") : initialStage;
    m_importExportMessage.clear();
    emit importExportMessageChanged();
    emit importExportBusyChanged();
    emit busyChanged();
    setStatus(m_importExportStatusText);

    QPointer<Backend> self(this);
    QThread *thread = QThread::create([self, workerTask = std::move(workerTask),
                                       onFinishedOnMainThread = std::move(onFinishedOnMainThread)]() mutable {
        const ImportExportProgress progressCb = [self](int done, int total, const QString &stage) {
            if (!self)
                return;
            QMetaObject::invokeMethod(self, [self, done, total, stage]() {
                if (!self || !self->m_importExportBusy)
                    return;
                self->m_importExportStatusText = stage.isEmpty() ? tr("Working...") : stage;
                self->m_importExportProgress = (total > 0) ? std::clamp(double(done) / double(total), 0.0, 1.0) : -1.0;
                emit self->importExportBusyChanged();
                self->setStatus(self->m_importExportStatusText);
            }, Qt::QueuedConnection);
        };

        const ImportExportResult res = workerTask(progressCb);
        if (!self)
            return;
        QMetaObject::invokeMethod(self, [self, res, onFinishedOnMainThread = std::move(onFinishedOnMainThread)]() mutable {
            if (!self)
                return;
            self->m_importExportBusy = false;
            self->m_importExportProgress = -1.0;
            self->m_importExportStatusText.clear();
            emit self->importExportBusyChanged();
            emit self->busyChanged();
            if (onFinishedOnMainThread)
                onFinishedOnMainThread(res);
        }, Qt::QueuedConnection);
    });

    m_importExportThread = thread;
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    thread->start();
}

void Backend::importObsidianDialog(const QString &targetJournal) {
    if (!m_filePicker) {
        setStatus(tr("File picker is unavailable."));
        return;
    }
    m_filePicker->openDirectory(tr("Select Obsidian Vault Folder"), [this, targetJournal](const QString &path, const QString &err) {
        if (!err.isEmpty()) {
            m_importExportMessage = err;
            emit importExportMessageChanged();
            setStatus(err);
            return;
        }
        if (!path.isEmpty())
            startObsidianImport(path, targetJournal);
    });
}

void Backend::startObsidianImport(const QString &vaultDir, const QString &targetJournal) {
    const Storage storageCopy(m_storage.rootDir());
    runAsyncImportExport(
        tr("Working... Scanning Obsidian vault..."),
        [storageCopy, vaultDir, targetJournal](const ImportExportProgress &progress) {
            return ImportExport::importObsidianVault(storageCopy, vaultDir, targetJournal, progress);
        },
        [this](const ImportExportResult &res) {
            m_importExportMessage = res.ok ? res.summary : res.error;
            emit importExportMessageChanged();
            setStatus(m_importExportMessage);
            if (res.ok)
                reload();
        });
}

bool Backend::importObsidianPath(const QString &vaultDir, const QString &targetJournal) {
    const ImportExportResult res = ImportExport::importObsidianVault(m_storage, vaultDir, targetJournal);
    m_importExportMessage = res.ok ? res.summary : res.error;
    emit importExportMessageChanged();
    setStatus(m_importExportMessage);
    if (res.ok)
        reload();
    return res.ok;
}

void Backend::pickDayOneImportFile() {
    if (!m_filePicker) {
        setStatus(tr("File picker is unavailable."));
        return;
    }
    m_filePicker->openFile(
        tr("Select DayOne Export (.zip or Journal.json)"),
        {"application/zip", "application/json"},
        [this](const QString &path, const QString &err) {
            if (!err.isEmpty()) {
                m_importExportMessage = err;
                emit importExportMessageChanged();
                setStatus(err);
                return;
            }
            if (path.isEmpty())
                return;
            const QFileInfo fi(path);
            QString suggested = fi.completeBaseName();
            if (suggested.compare(QStringLiteral("Journal"), Qt::CaseInsensitive) == 0
                || suggested.compare(QStringLiteral("entries"), Qt::CaseInsensitive) == 0
                || suggested.isEmpty()) {
                suggested = QStringLiteral("DayOne");
            }
            emit dayOneImportFileSelected(path, Storage::sanitizeJournalName(suggested));
        });
}

void Backend::importDayOneDialog(const QString &targetJournal, const QString &journalIcon) {
    if (!m_filePicker) {
        setStatus(tr("File picker is unavailable."));
        return;
    }
    m_filePicker->openFile(
        tr("Select DayOne Export (.zip or Journal.json)"),
        {"application/zip", "application/json"},
        [this, targetJournal, journalIcon](const QString &path, const QString &err) {
            if (!err.isEmpty()) {
                m_importExportMessage = err;
                emit importExportMessageChanged();
                setStatus(err);
                return;
            }
            if (!path.isEmpty())
                startDayOneImport(path, targetJournal, journalIcon);
        });
}

void Backend::startDayOneImport(const QString &sourcePath, const QString &targetJournal,
                                const QString &journalIcon) {
    const Storage storageCopy(m_storage.rootDir());
    const QString cleanedTarget = Storage::sanitizeJournalName(
        targetJournal.trimmed().isEmpty() ? QStringLiteral("DayOne") : targetJournal.trimmed());
    const QString cleanIcon = journalIcon.trimmed();

    runAsyncImportExport(
        tr("Working... Preparing DayOne import..."),
        [storageCopy, sourcePath, cleanedTarget](const ImportExportProgress &progress) {
            return ImportExport::importDayOne(storageCopy, sourcePath, cleanedTarget, progress);
        },
        [this, cleanedTarget, cleanIcon](const ImportExportResult &res) {
            m_importExportMessage = res.ok ? res.summary : res.error;
            emit importExportMessageChanged();
            setStatus(m_importExportMessage);
            if (res.ok) {
                if (!cleanIcon.isEmpty())
                    m_storage.setJournalIcon(cleanedTarget, cleanIcon);
                reload();
            }
        });
}

bool Backend::importDayOnePath(const QString &sourcePath, const QString &targetJournal,
                               const QString &journalIcon) {
    const QString cleanedTarget = Storage::sanitizeJournalName(
        targetJournal.trimmed().isEmpty() ? QStringLiteral("DayOne") : targetJournal.trimmed());
    const ImportExportResult res = ImportExport::importDayOne(m_storage, sourcePath, cleanedTarget);
    m_importExportMessage = res.ok ? res.summary : res.error;
    emit importExportMessageChanged();
    setStatus(m_importExportMessage);
    if (res.ok) {
        if (!journalIcon.trimmed().isEmpty())
            m_storage.setJournalIcon(cleanedTarget, journalIcon.trimmed());
        reload();
    }
    return res.ok;
}

void Backend::exportDayOneDialog(const QString &journalFilter) {
    if (!m_filePicker) {
        setStatus(tr("File picker is unavailable."));
        return;
    }
    const QString name = (journalFilter.isEmpty() ? QStringLiteral("MyJournal") : journalFilter) + "-DayOne.zip";
    m_filePicker->saveFile(
        tr("Export DayOne Archive"),
        name,
        {"application/zip"},
        [this, journalFilter](const QString &path, const QString &err) {
            if (!err.isEmpty()) {
                m_importExportMessage = err;
                emit importExportMessageChanged();
                setStatus(err);
                return;
            }
            if (!path.isEmpty())
                startDayOneExport(journalFilter, path);
        });
}

void Backend::startDayOneExport(const QString &journalFilter, const QString &outputZipPath) {
    QList<JournalEntry> scoped;
    for (const JournalEntry &e : m_allEntries) {
        if (journalFilter.isEmpty() || e.journal == journalFilter)
            scoped.append(e);
    }
    runAsyncImportExport(
        tr("Working... Exporting DayOne archive..."),
        [scoped, outputZipPath](const ImportExportProgress &progress) {
            return ImportExport::exportToDayOne(scoped, outputZipPath, progress);
        },
        [this](const ImportExportResult &res) {
            m_importExportMessage = res.ok ? res.summary : res.error;
            emit importExportMessageChanged();
            setStatus(m_importExportMessage);
        });
}

bool Backend::exportDayOnePath(const QString &journalFilter, const QString &outputZipPath) {
    QList<JournalEntry> scoped;
    for (const JournalEntry &e : m_allEntries) {
        if (journalFilter.isEmpty() || e.journal == journalFilter)
            scoped.append(e);
    }
    const ImportExportResult res = ImportExport::exportToDayOne(scoped, outputZipPath);
    m_importExportMessage = res.ok ? res.summary : res.error;
    emit importExportMessageChanged();
    setStatus(m_importExportMessage);
    return res.ok;
}

void Backend::exportPdfDialog(const QString &journalFilter, const QString &scopeMode,
                              const QString &fromDateStr, const QString &toDateStr,
                              const QString &startId, const QString &endId,
                              bool pageBreakPerEntry) {
    if (!m_filePicker) {
        setStatus(tr("File picker is unavailable."));
        return;
    }
    const QString name = (journalFilter.isEmpty() ? QStringLiteral("MyJournal") : journalFilter) + ".pdf";
    m_filePicker->saveFile(
        tr("Export Journal to PDF"),
        name,
        {"application/pdf"},
        [=](const QString &path, const QString &err) {
            if (!err.isEmpty()) {
                m_importExportMessage = err;
                emit importExportMessageChanged();
                setStatus(err);
                return;
            }
            if (!path.isEmpty())
                exportPdfPath(journalFilter, scopeMode, fromDateStr, toDateStr, startId, endId, pageBreakPerEntry, path);
        });
}

bool Backend::exportPdfPath(const QString &journalFilter, const QString &scopeMode,
                            const QString &fromDateStr, const QString &toDateStr,
                            const QString &startId, const QString &endId,
                            bool pageBreakPerEntry, const QString &outputPdfPath) {
    const QDate fromD = QDate::fromString(fromDateStr.trimmed(), "yyyy-MM-dd");
    const QDate toD = QDate::fromString(toDateStr.trimmed(), "yyyy-MM-dd");
    const QList<JournalEntry> scoped = PdfExporter::filterEntries(
        m_allEntries, journalFilter, scopeMode, fromD, toD, startId, endId);

    const QString docTitle = journalFilter.isEmpty() ? QStringLiteral("MyJournal") : journalFilter;
    QString err;
    if (!PdfExporter::exportToPdf(scoped, outputPdfPath, docTitle, pageBreakPerEntry, &err)) {
        m_importExportMessage = err;
        emit importExportMessageChanged();
        setStatus(err);
        return false;
    }
    m_importExportMessage = tr("Exported %1 entries to %2").arg(scoped.size()).arg(QFileInfo(outputPdfPath).fileName());
    emit importExportMessageChanged();
    emit pdfExportSucceeded(outputPdfPath);
    setStatus(m_importExportMessage);
    return true;
}

QString Backend::selectedWeather() const {
    return WeatherLocation::convertWeatherDisplay(m_current.weather, m_current.temperatureC, m_temperatureUnit);
}

QString Backend::selectedPreviewMarkdown() const {
    return previewMarkdownForWidth(0);
}

QString Backend::previewMarkdownForWidth(int maxImageWidth) const {
    if (!m_hasSelection)
        return {};
    QString md = m_current.body;
    const QDir entryDir = QFileInfo(m_current.filePath).dir();

    if (maxImageWidth > 0) {
        static const QRegularExpression imgRe(R"re(!\[([^\]]*)\]\((Assets/[^\)]+)\))re");
        int imgOffset = 0;
        QString imgOut;
        auto imgIt = imgRe.globalMatch(md);
        while (imgIt.hasNext()) {
            const auto m = imgIt.next();
            imgOut += md.mid(imgOffset, m.capturedStart() - imgOffset);
            const QString alt = m.captured(1).toHtmlEscaped();
            const QString abs = QDir::cleanPath(entryDir.filePath(m.captured(2)));
            const QString url = QUrl::fromLocalFile(abs).toString().toHtmlEscaped();
            QImageReader reader(abs);
            reader.setAutoTransform(true);
            const QSize sz = reader.size();
            if (sz.isValid() && sz.width() > maxImageWidth) {
                const int scaledH = qMax(1, (sz.height() * maxImageWidth) / sz.width());
                imgOut += QString("<img src=\"%1\" alt=\"%2\" width=\"%3\" height=\"%4\"/>")
                              .arg(url, alt)
                              .arg(maxImageWidth)
                              .arg(scaledH);
            } else {
                imgOut += QString("![%1](%2)").arg(m.captured(1), QUrl::fromLocalFile(abs).toString());
            }
            imgOffset = m.capturedEnd();
        }
        imgOut += md.mid(imgOffset);
        md = imgOut;
    }

    static const QRegularExpression relAssetRe(R"re(\((Assets/[^\)]+)\))re");
    int offset = 0;
    QString out;
    auto it = relAssetRe.globalMatch(md);
    while (it.hasNext()) {
        const auto m = it.next();
        out += md.mid(offset, m.capturedStart(1) - offset);
        const QString abs = QDir::cleanPath(entryDir.filePath(m.captured(1)));
        out += QUrl::fromLocalFile(abs).toString();
        offset = m.capturedEnd(1);
    }
    out += md.mid(offset);
    return out;
}

QString Backend::selectedPreviewHtml() const {
    return previewHtmlForWidth(0);
}

QString Backend::previewHtmlForWidth(int maxImageWidth) const {
    if (!m_hasSelection)
        return {};
    MarkdownPreviewTheme themeColors;
    if (m_theme) {
        themeColors.foreground = QColor(m_theme->pageInk());
        themeColors.muted = QColor(m_theme->pageMuted());
        themeColors.accent = QColor(m_theme->pageAccent());
        themeColors.surfaceElevated = QColor(m_theme->pageSurface());
        themeColors.border = QColor(m_theme->pageBorder());
    }
    const QString entryDirPath = m_current.filePath.isEmpty()
                                     ? QString()
                                     : QFileInfo(m_current.filePath).dir().absolutePath();
    return MarkdownPreview::toHtml(m_current.body, entryDirPath, maxImageWidth, themeColors);
}

QVariantList Backend::selectedAssets() const {
    QVariantList list;
    if (!m_hasSelection)
        return list;
    const QDir entryDir = QFileInfo(m_current.filePath).dir();
    for (const QString &rel : m_current.assets) {
        const QString abs = QDir::cleanPath(entryDir.filePath(rel));
        QVariantMap item;
        item.insert("relativePath", rel);
        item.insert("fileName", QFileInfo(rel).fileName());
        item.insert("fileUrl", QUrl::fromLocalFile(abs).toString());
        item.insert("isPdf", QFileInfo(rel).suffix().toLower() == "pdf");
        item.insert("exists", QFileInfo::exists(abs));
        list.append(item);
    }
    return list;
}

int Backend::selectedWordCount() const {
    if (!m_hasSelection || m_current.body.isEmpty())
        return 0;
    int count = 0;
    bool inWord = false;
    for (QChar ch : m_current.body) {
        if (ch.isSpace()) {
            inWord = false;
        } else if (!inWord) {
            inWord = true;
            ++count;
        }
    }
    return count;
}

void Backend::setMaxImageDimension(int dim) {
    const int clamped = std::clamp(dim, 640, 4096);
    if (clamped == m_maxImageDimension)
        return;
    m_maxImageDimension = clamped;
    m_settings.setValue("media/maxImageDimension", m_maxImageDimension);
    emit settingsChanged();
}

void Backend::setJpegQuality(int quality) {
    const int clamped = std::clamp(quality, 40, 95);
    if (clamped == m_jpegQuality)
        return;
    m_jpegQuality = clamped;
    m_settings.setValue("media/jpegQuality", m_jpegQuality);
    emit settingsChanged();
}

void Backend::setScrollSpeed(double speed) {
    const double clamped = std::clamp(std::round(speed * 4.0) / 4.0, 0.5, 5.0);
    if (qFuzzyCompare(clamped, m_scrollSpeed))
        return;
    m_scrollSpeed = clamped;
    m_settings.setValue("ui/scrollSpeed", m_scrollSpeed);
    emit settingsChanged();
}

void Backend::setViewMode(const QString &mode) {
    const QString lower = mode.trimmed().toLower();
    const QString normalized = (lower == QLatin1String("edit") || lower == QLatin1String("preview"))
                                   ? lower : QStringLiteral("split");
    if (normalized == m_viewMode)
        return;
    m_viewMode = normalized;
    m_settings.setValue("ui/viewMode", m_viewMode);
    emit settingsChanged();
}

void Backend::saveWindowSize(int width, int height) {
    const int clampedW = std::clamp(width, 360, 4096);
    const int clampedH = std::clamp(height, 320, 4096);
    if (clampedW == m_windowWidth && clampedH == m_windowHeight)
        return;
    m_windowWidth = clampedW;
    m_windowHeight = clampedH;
    m_settings.setValue("ui/windowWidth", m_windowWidth);
    m_settings.setValue("ui/windowHeight", m_windowHeight);
}

void Backend::setTemperatureUnit(const QString &unit) {
    const QString normalized = (unit.trimmed().toUpper() == "F") ? QStringLiteral("F") : QStringLiteral("C");
    if (normalized == m_temperatureUnit)
        return;
    m_temperatureUnit = normalized;
    m_settings.setValue("weather/unit", m_temperatureUnit);
    emit settingsChanged();
    emit selectionChanged();
    rebuildFilteredEntries();
}

void Backend::setAutoFetchWeather(bool enabled) {
    if (enabled == m_autoFetchWeather)
        return;
    m_autoFetchWeather = enabled;
    m_settings.setValue("weather/autoFetch", m_autoFetchWeather);
    emit settingsChanged();
}

void Backend::setAutoDetectLocation(bool enabled) {
    if (enabled == m_autoDetectLocation)
        return;
    m_autoDetectLocation = enabled;
    m_settings.setValue("location/autoDetect", m_autoDetectLocation);
    emit settingsChanged();
}

void Backend::clearDefaultLocation() {
    if (m_defaultLocation.isEmpty() && std::isnan(m_defaultLatitude) && std::isnan(m_defaultLongitude))
        return;
    m_defaultLocation.clear();
    m_defaultLatitude = std::numeric_limits<double>::quiet_NaN();
    m_defaultLongitude = std::numeric_limits<double>::quiet_NaN();
    m_settings.remove("location/defaultName");
    m_settings.remove("location/defaultLat");
    m_settings.remove("location/defaultLon");
    emit settingsChanged();
    setStatus(tr("Cleared saved default location."));
}

void Backend::setReminderEnabled(bool enabled) {
    if (enabled == m_reminderEnabled)
        return;
    m_reminderEnabled = enabled;
    m_settings.setValue("notifications/enabled", m_reminderEnabled);
    m_notifier.setReminder(m_reminderEnabled, m_reminderTime);
    emit settingsChanged();
}

void Backend::setReminderTime(const QString &hhmm) {
    if (hhmm == m_reminderTime)
        return;
    m_reminderTime = hhmm;
    m_settings.setValue("notifications/time", m_reminderTime);
    m_notifier.setReminder(m_reminderEnabled, m_reminderTime);
    emit settingsChanged();
}

void Backend::setRcloneRemote(const QString &remote) {
    if (remote.trimmed() == m_rcloneRemote)
        return;
    m_rcloneRemote = remote.trimmed();
    m_settings.setValue("cloud/rcloneRemote", m_rcloneRemote);
    emit settingsChanged();
}

void Backend::setStatus(const QString &msg) {
    m_statusMessage = msg;
    emit statusChanged();
}

void Backend::scheduleAutosave() {
    m_autosaveTimer.start();
}

void Backend::markDirty(bool dirty) {
    if (dirty == m_dirty)
        return;
    m_dirty = dirty;
    emit dirtyChanged();
}

void Backend::applyMoonForCurrentDate() {
    const MoonInfo moon = MoonPhase::calculate(m_current.dateTime);
    m_current.moonPhase = moon.phaseName;
    m_current.moonEmoji = moon.emoji;
    m_current.moonIllumination = moon.illumination;
}

bool Backend::isMilestoneStreak(int streak) const {
    return streak == 3 || streak == 7 || streak == 14 || streak == 30 || streak == 60 || streak == 100 || streak == 365;
}

void Backend::setSpellCheckEnabled(bool enabled) {
    if (m_spellCheckEnabled == enabled)
        return;
    m_spellCheckEnabled = enabled;
    m_settings.setValue("editor/spellCheck", m_spellCheckEnabled);
    emit proofreadChanged();
    refreshHighlighter();
    recheckDiagnostics();
}

void Backend::setGrammarCheckEnabled(bool enabled) {
    if (m_grammarCheckEnabled == enabled)
        return;
    m_grammarCheckEnabled = enabled;
    m_settings.setValue("editor/grammarCheck", m_grammarCheckEnabled);
    emit proofreadChanged();
    refreshHighlighter();
    recheckDiagnostics();
}

void Backend::setCurrentDictionary(const QString &name) {
    if (m_spellChecker.loadDictionary(name)) {
        m_settings.setValue("editor/dictionary", m_spellChecker.currentDictionary());
        setStatus(tr("Spellcheck dictionary set to %1").arg(m_spellChecker.currentDictionary()));
    }
}

void Backend::attachHighlighter(QObject *quickTextDoc) {
    auto *qtd = qobject_cast<QQuickTextDocument *>(quickTextDoc);
    if (!qtd || !qtd->textDocument())
        return;
    if (m_highlighter)
        m_highlighter->deleteLater();
    m_highlighter = new JournalHighlighter(&m_spellChecker, qtd->textDocument());
    refreshHighlighter();
}

void Backend::downloadEnUsDictionary() {
    setStatus(tr("Downloading en_US Hunspell dictionary..."));
    m_spellChecker.downloadEnUsDictionary();
}

bool Backend::addWordToPersonalDictionary(const QString &word) {
    const bool ok = m_spellChecker.addPersonalWord(word);
    if (ok)
        setStatus(tr("Added \"%1\" to personal dictionary.").arg(word.trimmed()));
    return ok;
}

bool Backend::removeWordFromPersonalDictionary(const QString &word) {
    return m_spellChecker.removePersonalWord(word);
}

void Backend::clearPersonalDictionary() {
    m_spellChecker.clearPersonalDictionary();
    setStatus(tr("Cleared personal dictionary."));
}

void Backend::ignoreWordForSession(const QString &word) {
    m_spellChecker.ignoreForSession(word);
    setStatus(tr("Ignored \"%1\" for this session.").arg(word.trimmed()));
}

void Backend::ignoreGrammarRule(const QString &ruleId) {
    if (ruleId.isEmpty() || m_ignoredGrammarRules.contains(ruleId))
        return;
    m_ignoredGrammarRules.insert(ruleId);
    m_settings.setValue("editor/ignoredGrammarRules", QStringList(m_ignoredGrammarRules.values()));
    refreshHighlighter();
    recheckDiagnostics();
    setStatus(tr("Ignored grammar rule \"%1\".").arg(ruleId));
}

void Backend::resetIgnoredGrammarRules() {
    m_ignoredGrammarRules.clear();
    m_settings.remove("editor/ignoredGrammarRules");
    refreshHighlighter();
    recheckDiagnostics();
    setStatus(tr("Reset ignored grammar rules."));
}

QVariantMap Backend::issueAtCursor(int cursorPos) const {
    if (!m_hasSelection || cursorPos < 0)
        return {};

    if (m_spellCheckEnabled) {
        for (const SpellIssue &si : m_spellIssues) {
            if (cursorPos >= si.start && cursorPos <= si.start + si.length) {
                QVariantMap m;
                m.insert("found", true);
                m.insert("kind", QStringLiteral("spell"));
                m.insert("start", si.start);
                m.insert("length", si.length);
                m.insert("word", si.word);
                m.insert("message", tr("Spelling: \"%1\"").arg(si.word));
                m.insert("suggestions", m_spellChecker.suggestions(si.word, 5));
                return m;
            }
        }
    }

    if (m_grammarCheckEnabled) {
        for (const GrammarIssue &gi : m_grammarIssues) {
            if (cursorPos >= gi.start && cursorPos <= gi.start + gi.length) {
                QVariantMap m;
                m.insert("found", true);
                m.insert("kind", QStringLiteral("grammar"));
                m.insert("start", gi.start);
                m.insert("length", gi.length);
                m.insert("word", gi.matchedText);
                m.insert("message", gi.message);
                m.insert("replacement", gi.replacement);
                m.insert("ruleId", gi.ruleId);
                return m;
            }
        }
    }

    return {};
}

bool Backend::applyTextReplacement(int start, int length, const QString &replacement) {
    if (!m_hasSelection || start < 0 || length < 0 || start + length > m_current.body.size())
        return false;
    m_current.body.replace(start, length, replacement);
    emit selectionChanged();
    emit insertMarkdownSnippet(QString());
    markDirty(true);
    scheduleAutosave();
    recheckDiagnostics();
    return true;
}

void Backend::recheckDiagnostics() {
    m_diagTimer.stop();
    m_spellIssues.clear();
    m_grammarIssues.clear();
    m_proofreadIssues.clear();

    if (!m_hasSelection) {
        emit diagnosticsChanged();
        return;
    }

    if (m_spellCheckEnabled && m_spellChecker.hasDictionary()) {
        // Skip expensive Hunspell suggest() during background typing scans;
        // suggestions load lazily on right-click or when ProofreadDialog opens.
        m_spellIssues = JournalHighlighter::checkSpellingInDocument(m_current.body, m_spellChecker, false);
        for (const SpellIssue &si : m_spellIssues) {
            QVariantMap m;
            m.insert("kind", QStringLiteral("spell"));
            m.insert("start", si.start);
            m.insert("length", si.length);
            m.insert("word", si.word);
            m.insert("message", tr("Unknown word: \"%1\"").arg(si.word));
            m.insert("replacement", QString());
            m.insert("suggestions", QStringList());
            m_proofreadIssues.append(m);
        }
    }

    if (m_grammarCheckEnabled) {
        m_grammarIssues = GrammarChecker::checkDocument(m_current.body, m_ignoredGrammarRules);
        for (const GrammarIssue &gi : m_grammarIssues) {
            QVariantMap m;
            m.insert("kind", QStringLiteral("grammar"));
            m.insert("start", gi.start);
            m.insert("length", gi.length);
            m.insert("word", gi.matchedText);
            m.insert("message", gi.message);
            m.insert("replacement", gi.replacement);
            m.insert("ruleId", gi.ruleId);
            m_proofreadIssues.append(m);
        }
    }

    std::sort(m_proofreadIssues.begin(), m_proofreadIssues.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value("start").toInt() < b.toMap().value("start").toInt();
    });

    emit diagnosticsChanged();
}

void Backend::prepareProofreadSuggestions() {
    if (!m_hasSelection || !m_spellCheckEnabled || !m_spellChecker.hasDictionary())
        return;

    bool changed = false;
    for (int i = 0; i < m_proofreadIssues.size(); ++i) {
        QVariantMap m = m_proofreadIssues.at(i).toMap();
        if (m.value("kind").toString() != QLatin1String("spell"))
            continue;
        if (!m.value("suggestions").toStringList().isEmpty())
            continue;
        const QStringList suggs = m_spellChecker.suggestions(m.value("word").toString(), 5);
        m.insert("suggestions", suggs);
        m.insert("replacement", suggs.isEmpty() ? QString() : suggs.first());
        m_proofreadIssues[i] = m;
        changed = true;
    }
    if (changed)
        emit diagnosticsChanged();
}

void Backend::refreshHighlighter() {
    if (!m_highlighter)
        return;
    m_highlighter->setSpellEnabled(m_spellCheckEnabled);
    m_highlighter->setGrammarEnabled(m_grammarCheckEnabled);
    m_highlighter->setIgnoredGrammarRules(m_ignoredGrammarRules);
}
