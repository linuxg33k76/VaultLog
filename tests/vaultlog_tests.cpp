#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QTemporaryDir>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextImageFormat>
#include <QTimeZone>
#include <QtTest>

#include "backend.h"
#include "grammarchecker.h"
#include "importexport.h"
#include "journalhighlighter.h"
#include "maptileprovider.h"
#include "markdownpreview.h"
#include "moonphase.h"
#include "pdfexporter.h"
#include "spellchecker.h"
#include "storage.h"
#include "theme.h"
#include "translator.h"
#include "weatherlocation.h"

class VaultLogTests : public QObject {
    Q_OBJECT

private slots:
    void storageCreatesStructuredMarkdownAndAssets()
    {
        QTemporaryDir dir;
        Storage storage(dir.path());
        QVERIFY(storage.createJournal("Travel"));

        const QDateTime dt(QDate(2026, 11, 28), QTime(9, 30), QTimeZone::LocalTime);
        JournalEntry first = storage.createEntry("Travel", dt, "Arrived in Kyoto #japan #autumn");
        QCOMPARE(first.entryNumber, 1);
        QCOMPARE(first.filePath, dir.path() + "/Travel/2026/11/2026-11-28-01.md");
        QVERIFY(QFileInfo::exists(first.filePath));
        QVERIFY(first.tags.contains("japan"));
        QVERIFY(first.tags.contains("autumn"));

        JournalEntry second = storage.createEntry("Travel", dt, "Evening ramen");
        QCOMPARE(second.entryNumber, 2);
        QCOMPARE(second.filePath, dir.path() + "/Travel/2026/11/2026-11-28-02.md");

        // Reload and verify frontmatter round-trip.
        const QList<JournalEntry> loaded = storage.loadAllEntries("Travel");
        QCOMPARE(loaded.size(), 2);
        QCOMPARE(loaded.first().journal, QString("Travel"));
        QVERIFY(!loaded.first().moonPhase.isEmpty());

        // Blank entry default title includes the year.
        const JournalEntry blank = storage.createEntry("Travel", QDateTime(QDate(2026, 11, 29), QTime(9, 0)));
        QCOMPARE(blank.title, QString("Sunday, Nov 29, 2026"));
    }

    void imageCompressionDownscalesAndStoresInAssets()
    {
        QTemporaryDir dir;
        Storage storage(dir.path());
        const QDateTime dt(QDate(2026, 5, 14), QTime(14, 0));
        JournalEntry entry = storage.createEntry("Personal", dt, "Photo test");

        // Create a large photo-like PNG image (2800x2000) with smooth gradients + film grain.
        QImage big(2800, 2000, QImage::Format_RGB32);
        quint32 rng = 0x12345678u;
        for (int y = 0; y < big.height(); ++y) {
            QRgb *row = reinterpret_cast<QRgb *>(big.scanLine(y));
            for (int x = 0; x < big.width(); ++x) {
                rng = rng * 1664525u + 1013904223u;
                const int grain = static_cast<int>((rng >> 24) & 0x1F) - 16;
                const int r = qBound(0, (x * 255) / big.width() + grain, 255);
                const int g = qBound(0, (y * 255) / big.height() + grain, 255);
                const int b = qBound(0, 128 + grain, 255);
                row[x] = qRgb(r, g, b);
            }
        }
        const QString srcPng = dir.filePath("sample.png");
        QVERIFY(big.save(srcPng, "PNG"));

        QString err;
        const QString rel = storage.attachCompressedImage(entry, srcPng, 1600, 80, &err);
        QVERIFY2(!rel.isEmpty(), qPrintable(err));
        QVERIFY(rel.startsWith("Assets/"));

        const QString destAbs = dir.path() + "/Personal/2026/05/" + rel;
        QVERIFY(QFileInfo::exists(destAbs));
        QVERIFY(QFileInfo(destAbs).size() < QFileInfo(srcPng).size());

        QImage compressed(destAbs);
        QVERIFY(compressed.width() <= 1600 && compressed.height() <= 1600);
    }

    void movingEntryDateRelocatesFileAndAssets()
    {
        QTemporaryDir dir;
        Storage storage(dir.path());
        const QDateTime nov(QDate(2026, 11, 28), QTime(10, 0));
        JournalEntry entry = storage.createEntry("Personal", nov, "Relocate me");

        QImage img(400, 300, QImage::Format_RGB32);
        img.fill(Qt::blue);
        const QString src = dir.filePath("blue.png");
        QVERIFY(img.save(src, "PNG"));

        const QString rel = storage.attachCompressedImage(entry, src);
        QVERIFY(!rel.isEmpty());
        entry.body += "\n![img](" + rel + ")\n";
        QVERIFY(storage.saveEntry(entry));

        const QString oldFile = entry.filePath;
        const QString oldAsset = dir.path() + "/Personal/2026/11/" + rel;
        QVERIFY(QFileInfo::exists(oldFile));
        QVERIFY(QFileInfo::exists(oldAsset));

        // Change date to December 2026.
        entry.dateTime = QDateTime(QDate(2026, 12, 2), QTime(18, 15));
        QVERIFY(storage.saveEntry(entry));

        QVERIFY(!QFileInfo::exists(oldFile));
        QVERIFY(!QFileInfo::exists(oldAsset));
        QCOMPARE(entry.filePath, dir.path() + "/Personal/2026/12/2026-12-02-01.md");
        QVERIFY(QFileInfo::exists(entry.filePath));
        QVERIFY(QFileInfo::exists(dir.path() + "/Personal/2026/12/" + entry.assets.first()));
    }

    void streakCalculationTracksCurrentAndLongest()
    {
        const QDate today(2026, 11, 28);
        auto makeEntry = [](QDate d) {
            JournalEntry e;
            e.dateTime = QDateTime(d, QTime(12, 0));
            return e;
        };

        // 4-day historic streak in Oct, 2-day current streak (yesterday + today), duplicate same-day entry.
        QList<JournalEntry> entries{
            makeEntry(QDate(2026, 10, 1)),
            makeEntry(QDate(2026, 10, 2)),
            makeEntry(QDate(2026, 10, 3)),
            makeEntry(QDate(2026, 10, 4)),
            makeEntry(QDate(2026, 11, 27)),
            makeEntry(QDate(2026, 11, 28)),
            makeEntry(QDate(2026, 11, 28)),
        };

        const StreakStats stats = Storage::computeStreaks(entries, today);
        QCOMPARE(stats.currentStreak, 2);
        QCOMPARE(stats.longestStreak, 4);
        QCOMPARE(stats.totalEntries, 7);
        QCOMPARE(stats.activeDays, 6);
        QCOMPARE(stats.journaledToday, true);

        // Yesterday grace: if not journaled today, streak ending yesterday still counts.
        const StreakStats grace = Storage::computeStreaks(entries, QDate(2026, 11, 29));
        QCOMPARE(grace.currentStreak, 2);
        QCOMPARE(grace.journaledToday, false);

        // Broken streak when gap > 1 day.
        const StreakStats broken = Storage::computeStreaks(entries, QDate(2026, 11, 30));
        QCOMPARE(broken.currentStreak, 0);
    }

    void moonPhaseMatchesAstronomicalReference()
    {
        const MoonInfo newMoon = MoonPhase::calculate(QDateTime(QDate(2000, 1, 6), QTime(18, 14), QTimeZone::UTC));
        QCOMPARE(newMoon.phaseName, QString("New Moon"));
        QCOMPARE(newMoon.illumination, 0);

        const MoonInfo fullMoon = MoonPhase::calculate(QDateTime(QDate(2000, 1, 21), QTime(12, 0), QTimeZone::UTC));
        QCOMPARE(fullMoon.phaseName, QString("Full Moon"));
        QVERIFY(fullMoon.illumination >= 98);
    }

    void themeFollowsOmarchyAndPresets()
    {
        QTemporaryDir dir;
        Theme fallback(dir.path());
        QCOMPARE(fallback.accent(), QString("#FFD60A"));
        QCOMPARE(fallback.accentForeground(), QString("black"));

        QDir(dir.path()).mkpath("theme");
        write(dir.path() + "/theme/colors.toml", "mode = \"dark\"\naccent = \"#112233\"\nbackground = \"#101218\"\n");

        Theme omarchy(dir.path());
        QCOMPARE(omarchy.accent(), QString("#112233"));
        QCOMPARE(omarchy.background(), QString("#101218"));
        QCOMPARE(omarchy.accentForeground(), QString("white"));

        omarchy.setPreset("dayone-light");
        QCOMPARE(omarchy.isDark(), false);
        QCOMPARE(omarchy.accent(), QString("#1a69bd"));
    }

    void themePresetsMeetWcagAA()
    {
        auto relLum = [](const QString &hex) {
            const QColor c(hex);
            auto lin = [](double v) { return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
            return 0.2126 * lin(c.redF()) + 0.7152 * lin(c.greenF()) + 0.0722 * lin(c.blueF());
        };
        auto ratio = [&](const QString &a, const QString &b) {
            const double l1 = relLum(a), l2 = relLum(b);
            return (std::max(l1, l2) + 0.05) / (std::min(l1, l2) + 0.05);
        };

        Theme t;
        for (const QString &preset : t.availablePresets()) {
            if (preset == "omarchy")
                continue;
            t.setPreset(preset);
            QVERIFY2(ratio(t.foreground(), t.background()) >= 4.5, qPrintable(preset + " fg/bg"));
            QVERIFY2(ratio(t.muted(), t.surfaceElevated()) >= 4.5, qPrintable(preset + " muted/elev"));
            QVERIFY2(ratio(t.accent(), t.background()) >= 4.5, qPrintable(preset + " acc/bg"));
            QVERIFY2(ratio(t.accentForeground(), t.accent()) >= 4.5, qPrintable(preset + " onAcc/acc"));
            QVERIFY2(ratio(t.dangerForeground(), t.danger()) >= 4.5, qPrintable(preset + " onDanger/danger"));
            QVERIFY2(ratio(t.warningForeground(), t.warning()) >= 4.5, qPrintable(preset + " onWarn/warn"));
        }
    }

    void persistsViewModeAndWindowSize()
    {
        QTemporaryDir dir;
        Theme theme(dir.path());
        const QString prevConfigHome = qEnvironmentVariable("XDG_CONFIG_HOME");
        qputenv("XDG_CONFIG_HOME", dir.path().toUtf8());
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, dir.path());

        {
            Backend b(&theme);
            b.setViewMode("preview");
            QCOMPARE(b.viewMode(), QString("preview"));
            b.setViewMode("invalid");
            QCOMPARE(b.viewMode(), QString("split"));
            b.setViewMode("edit");
            QCOMPARE(b.viewMode(), QString("edit"));

            b.saveWindowSize(100, 100);
            QCOMPARE(b.windowWidth(), 360);
            QCOMPARE(b.windowHeight(), 320);
            b.saveWindowSize(960, 640);
            QCOMPARE(b.windowWidth(), 960);
            QCOMPARE(b.windowHeight(), 640);
        }

        if (prevConfigHome.isEmpty())
            qunsetenv("XDG_CONFIG_HOME");
        else
            qputenv("XDG_CONFIG_HOME", prevConfigHome.toUtf8());
    }

    void themeHonorsReducedMotionEnv()
    {
        QTemporaryDir dir;
        const QString prev = qEnvironmentVariable("PREFERS_REDUCED_MOTION");
        qputenv("PREFERS_REDUCED_MOTION", "1");
        Theme reduced(dir.path());
        QVERIFY(reduced.reducedMotion());
        QCOMPARE(reduced.motionFast(), 0);
        QCOMPARE(reduced.motionPanel(), 0);

        if (prev.isEmpty())
            qunsetenv("PREFERS_REDUCED_MOTION");
        else
            qputenv("PREFERS_REDUCED_MOTION", prev.toUtf8());

        Theme normal(dir.path());
        QVERIFY(!normal.reducedMotion());
        QVERIFY(normal.motionFast() > 0);
    }

    void themeReadsOmarchyFullKeysAndFieldFolioModes()
    {
        QTemporaryDir dir;
        QDir(dir.path()).mkpath("theme");
        write(dir.path() + "/theme/colors.toml",
              "mode = \"dark\"\n"
              "accent = \"#2ec4ff\"\n"
              "background = \"#040d16\"\n"
              "dark_background = \"#030910\"\n"
              "darker_background = \"#02060b\"\n"
              "lighter_background = \"#0a1a2a\"\n"
              "foreground = \"#7ce3ff\"\n"
              "dark_foreground = \"#4fa1b8\"\n"
              "brown = \"#7d5b28\"\n"
              "selection = \"#113352\"\n");

        Theme theme(dir.path());
        QCOMPARE(theme.background(), QString("#040d16"));
        QCOMPARE(theme.sidebarBg(), QString("#030910"));
        QCOMPARE(theme.surfaceElevated(), QString("#0a1a2a"));
        QVERIFY(QColor(theme.surface()).isValid());
        QCOMPARE(theme.muted(), QString("#4fa1b8"));
        QVERIFY(theme.leatherEnabled());
        QCOMPARE(theme.pageMode(), QString("slate"));
        QCOMPARE(theme.isPaperMode(), false);
        QCOMPARE(theme.spineStyle(), QString("bands"));
        QCOMPARE(theme.editorFontStyle(), QString("auto"));
        QCOMPARE(theme.scanlinesEnabled(), true);

        // Switching to paper mode flips page ink to dark ink on warm paper
        theme.setPageMode("paper");
        QCOMPARE(theme.isPaperMode(), true);
        QVERIFY(QColor(theme.pageBg()).lightness() > QColor(theme.pageInk()).lightness());
        QCOMPARE(theme.editorFontFamily(), QString("Liberation Serif"));

        theme.setSpineStyle("rings");
        QCOMPARE(theme.spineStyle(), QString("rings"));

        theme.setEditorFontStyle("mono");
        QCOMPARE(theme.editorFontStyle(), QString("mono"));
        QCOMPARE(theme.editorFontFamily(), QString("iA Writer Mono S"));

        theme.setEditorFontStyle("serif");
        QCOMPARE(theme.editorFontFamily(), QString("Liberation Serif"));

        theme.setScanlinesEnabled(false);
        QCOMPARE(theme.scanlinesEnabled(), false);

        // Field Folio preset works standalone
        theme.setPreset("field-folio");
        QVERIFY(theme.isDark());
        QVERIFY(!theme.isHolotape());
        QVERIFY(theme.availablePresets().contains("field-folio"));
        QVERIFY(!theme.brass().isEmpty());

        // Holotape preset activates cassette deck theme with amber accent & phosphor foreground
        theme.setPreset("holotape");
        QVERIFY(theme.isDark());
        QVERIFY(theme.isHolotape());
        QVERIFY(theme.availablePresets().contains("holotape"));
        QCOMPARE(theme.accent(), QString("#e5a93c"));
        QCOMPARE(theme.foreground(), QString("#b9f2c8"));

        // Switch back to field-folio before testing leather toggle
        theme.setPreset("field-folio");
        theme.setPageMode("paper");
        // Disabling leather turns off paper mode override
        theme.setLeatherEnabled(false);
        QCOMPARE(theme.isPaperMode(), false);
        QCOMPARE(theme.pageBg(), theme.background());
    }

    void themeFollowsHyprlandRounding()
    {
        QTemporaryDir dir;
        const QString response = dir.filePath("response.json");
        const QString command = dir.filePath("hyprctl");
        write(command, "#!/bin/sh\ncat '" + response.toUtf8() + "'\n");
        QVERIFY(QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        write(response, "{\"int\":0}");

        Theme theme(dir.path(), nullptr, command);
        QCOMPARE(theme.radius(), 0);
        write(response, "{\"int\":8}");
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorHandlesFallbacksAndPlurals()
    {
        QTemporaryDir dir;
        Translator fallback(dir.path() + "/language", dir.path());
        QCOMPARE(fallback.language(), QString("en"));
        QVERIFY(fallback.translate("Main", "Save").isNull());

        write(dir.path() + "/language", "pt-BR\n");
        write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})");
        write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})");

        Translator ptBr(dir.path() + "/language", dir.path());
        QCOMPARE(ptBr.language(), QString("pt-BR"));
        QCOMPARE(ptBr.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(ptBr.translate("Main", "Open"), QString("Abrir"));
    }

    void backendFiltersBySearchTagAndJournal()
    {
        QTemporaryDir dataDir;
        QTemporaryDir themeDir;
        Theme theme(themeDir.path());
        Backend backend(&theme, nullptr, "MyJournalTests", QUuid::createUuid().toString(QUuid::Id128));
        backend.setDataRoot(dataDir.path());

        QVERIFY(backend.createJournal("Work"));
        backend.setActiveJournal("Work");
        backend.newEntry();
        backend.updateTitle("Sprint Review");
        backend.updateBody("Shipped the release #work #milestone");
        QVERIFY(backend.saveCurrentEntry());

        backend.setActiveJournal("Personal");
        backend.newEntry();
        backend.updateTitle("Weekend Hike");
        backend.updateBody("Saw an eagle #nature");
        QVERIFY(backend.saveCurrentEntry());

        backend.setActiveJournal("");
        QCOMPARE(backend.entries().size(), 2);

        backend.setSearchQuery("eagle");
        QCOMPARE(backend.entries().size(), 1);
        QCOMPARE(backend.entries().first().toMap().value("title").toString(), QString("Weekend Hike"));

        backend.setSearchQuery("");
        backend.setTagFilter("milestone");
        QCOMPARE(backend.entries().size(), 1);
        QCOMPARE(backend.entries().first().toMap().value("title").toString(), QString("Sprint Review"));

        // Verify filter methods are Q_INVOKABLE for QML callers (sidebar + search bar)
        QVERIFY(QMetaObject::invokeMethod(&backend, "clearAllFilters"));
        QCOMPARE(backend.entries().size(), 2);
        QCOMPARE(backend.tagFilter(), QString());
        QCOMPARE(backend.activeJournal(), QString());
        QCOMPARE(backend.quickFilter(), QString("all"));

        // Create an older entry and a media+location entry to test Today, On This Day, With Media, Map sync, and Streaks
        const QDate todayDate = QDate::currentDate();
        Storage directStorage(dataDir.path());
        JournalEntry lastYear = directStorage.createEntry(
            "Work", QDateTime(todayDate.addYears(-1), QTime(8, 30)),
            "Annual review #milestone");
        lastYear.latitude = 40.0;
        lastYear.longitude = -105.0;
        QImage pic(200, 150, QImage::Format_RGB32);
        pic.fill(QColor("#225588"));
        const QString picPath = dataDir.filePath("media-test.png");
        QVERIFY(pic.save(picPath, "PNG"));
        const QString rel = directStorage.attachCompressedImage(lastYear, picPath);
        lastYear.body += QString("\n![Media](%1)\n").arg(rel);
        QVERIFY(directStorage.saveEntry(lastYear));
        backend.reload();

        QCOMPARE(backend.entries().size(), 3);
        QCOMPARE(backend.mapEntries().size(), 1);

        QVERIFY(QMetaObject::invokeMethod(&backend, "setQuickFilter", Q_ARG(QString, QString("today"))));
        QCOMPARE(backend.entries().size(), 2);
        QCOMPARE(backend.mapEntries().size(), 0); // lastYear entry is filtered out of map view too

        QVERIFY(QMetaObject::invokeMethod(&backend, "setQuickFilter", Q_ARG(QString, QString("onthisday"))));
        QCOMPARE(backend.entries().size(), 3);
        QCOMPARE(backend.mapEntries().size(), 1);

        QVERIFY(QMetaObject::invokeMethod(&backend, "setQuickFilter", Q_ARG(QString, QString("media"))));
        QCOMPARE(backend.entries().size(), 1);
        QCOMPARE(backend.mapEntries().size(), 1);

        QVERIFY(QMetaObject::invokeMethod(&backend, "setQuickFilter", Q_ARG(QString, QString("all"))));
        QVERIFY(QMetaObject::invokeMethod(&backend, "setActiveJournal", Q_ARG(QString, QString("Personal"))));
        QCOMPARE(backend.entries().size(), 1);
        QCOMPARE(backend.totalEntries(), 1);
        QCOMPARE(backend.mapEntries().size(), 0);
    }

    void pdfExportSupportsFullAndRangeModes()
    {
        QTemporaryDir dataDir;
        Storage storage(dataDir.path());
        JournalEntry e1 = storage.createEntry("Personal", QDateTime(QDate(2026, 10, 1), QTime(9, 0)), "October entry");
        JournalEntry e2 = storage.createEntry("Personal", QDateTime(QDate(2026, 11, 10), QTime(10, 0)), "Mid November entry");
        JournalEntry e3 = storage.createEntry("Personal", QDateTime(QDate(2026, 11, 28), QTime(11, 0)), "Late November entry");

        // Attach an image to e3 to verify image embedding in PDF export.
        QImage img(400, 300, QImage::Format_RGB32);
        img.fill(QColor("#336699"));
        const QString imgSrc = dataDir.filePath("pic.png");
        QVERIFY(img.save(imgSrc, "PNG"));
        const QString rel = storage.attachCompressedImage(e3, imgSrc);
        e3.body += QString("\n![Pic](%1)\n").arg(rel);
        QVERIFY(storage.saveEntry(e3));

        const QList<JournalEntry> all = storage.loadAllEntries("Personal");
        QCOMPARE(all.size(), 3);

        // Date range filter
        const QList<JournalEntry> novOnly = PdfExporter::filterEntries(
            all, "Personal", "date_range", QDate(2026, 11, 1), QDate(2026, 11, 30), {}, {});
        QCOMPARE(novOnly.size(), 2);

        // File range filter (e1 to e2)
        const QList<JournalEntry> fileSlice = PdfExporter::filterEntries(
            all, "Personal", "file_range", {}, {}, e1.id, e2.id);
        QCOMPARE(fileSlice.size(), 2);

        // Full PDF output
        const QString pdfPath = dataDir.filePath("journal.pdf");
        QString err;
        QVERIFY2(PdfExporter::exportToPdf(all, pdfPath, "Personal Journal", true, &err), qPrintable(err));
        QFile pdfFile(pdfPath);
        QVERIFY(pdfFile.open(QIODevice::ReadOnly));
        QVERIFY(pdfFile.size() > 1000);
        QVERIFY(pdfFile.read(5) == "%PDF-");

        // Backend signal emits only on successful PDF export (used to auto-close ExportPdfDialog)
        QTemporaryDir themeDir;
        Theme theme(themeDir.path());
        Backend backend(&theme, nullptr, "MyJournalTests", QUuid::createUuid().toString(QUuid::Id128));
        backend.setDataRoot(dataDir.path());
        QSignalSpy pdfSpy(&backend, &Backend::pdfExportSucceeded);
        QVERIFY(!backend.exportPdfPath("Personal", "full", {}, {}, {}, {}, false, ""));
        QCOMPARE(pdfSpy.count(), 0);
        const QString backendPdfPath = dataDir.filePath("backend-journal.pdf");
        QVERIFY(backend.exportPdfPath("Personal", "full", {}, {}, {}, {}, false, backendPdfPath));
        QCOMPARE(pdfSpy.count(), 1);
        QCOMPARE(pdfSpy.takeFirst().at(0).toString(), backendPdfPath);
    }

    void obsidianImportMigratesMarkdownAndAssets()
    {
        QTemporaryDir vaultDir;
        QTemporaryDir dataDir;

        // Create an Obsidian note with YAML frontmatter and an ![[image]] embed in an Attachments subfolder.
        QDir(vaultDir.path()).mkpath("Attachments");
        QDir(vaultDir.path()).mkpath("Daily");
        QImage pic(800, 600, QImage::Format_RGB32);
        pic.fill(QColor("#cc6633"));
        QVERIFY(pic.save(vaultDir.path() + "/Attachments/sunset.png", "PNG"));

        write(vaultDir.path() + "/Daily/2026-09-15.md",
              "---\ntitle: Autumn Sunset\ndate: 2026-09-15T19:30:00\ntags:\n  - sky\n---\n\nGolden hour!\n![[sunset.png]]\n#evening\n");

        Storage storage(dataDir.path());
        const ImportExportResult res = ImportExport::importObsidianVault(storage, vaultDir.path(), "ObsidianVault");
        QVERIFY2(res.ok, qPrintable(res.error));
        QCOMPARE(res.entryCount, 1);
        QCOMPARE(res.assetCount, 1);

        const QList<JournalEntry> imported = storage.loadAllEntries("ObsidianVault");
        QCOMPARE(imported.size(), 1);
        QCOMPARE(imported.first().title, QString("Autumn Sunset"));
        QCOMPARE(imported.first().filePath, dataDir.path() + "/ObsidianVault/2026/09/2026-09-15-01.md");
        QVERIFY(imported.first().tags.contains("sky"));
        QVERIFY(imported.first().tags.contains("evening"));
        QCOMPARE(imported.first().assets.size(), 1);
        QVERIFY(imported.first().assets.first().startsWith("Assets/"));
        QVERIFY(!imported.first().thumbnailPath.isEmpty());
    }

    void dayOneExportAndImportRoundTrips()
    {
        QTemporaryDir srcDataDir;
        QTemporaryDir dstDataDir;

        Storage src(srcDataDir.path());
        JournalEntry entry = src.createEntry(
            "Travel",
            QDateTime(QDate(2026, 8, 20), QTime(15, 45), QTimeZone::LocalTime),
            "Hiked up the pass #mountains");
        entry.title = "Alpine Pass";
        entry.location = "Rocky Mountain NP";
        entry.latitude = 40.3428;
        entry.longitude = -105.6836;
        entry.weather = "Clear, 16.5°C";
        entry.temperatureC = 16.5;

        QImage photo(640, 480, QImage::Format_RGB32);
        photo.fill(QColor("#228844"));
        const QString srcPhoto = srcDataDir.filePath("alpine.png");
        QVERIFY(photo.save(srcPhoto, "PNG"));
        const QString rel = src.attachCompressedImage(entry, srcPhoto);
        entry.body += QString("\n![Pass](%1)\n").arg(rel);
        QVERIFY(src.saveEntry(entry));

        const QString zipPath = srcDataDir.filePath("dayone-export.zip");
        const ImportExportResult exp = ImportExport::exportToDayOne(src.loadAllEntries("Travel"), zipPath);
        QVERIFY2(exp.ok, qPrintable(exp.error));
        QCOMPARE(exp.entryCount, 1);
        QCOMPARE(exp.assetCount, 1);
        QVERIFY(QFileInfo::exists(zipPath));

        Storage dst(dstDataDir.path());
        const ImportExportResult imp = ImportExport::importDayOne(dst, zipPath, "ImportedDayOne");
        QVERIFY2(imp.ok, qPrintable(imp.error));
        QCOMPARE(imp.entryCount, 1);
        QCOMPARE(imp.assetCount, 1);

        const QList<JournalEntry> roundTripped = dst.loadAllEntries("ImportedDayOne");
        QCOMPARE(roundTripped.size(), 1);
        QCOMPARE(roundTripped.first().location, QString("Rocky Mountain NP"));
        QVERIFY(qAbs(roundTripped.first().latitude - 40.3428) < 0.001);
        QVERIFY(roundTripped.first().tags.contains("mountains"));
        QCOMPARE(roundTripped.first().assets.size(), 1);
        QVERIFY(!roundTripped.first().thumbnailPath.isEmpty());

        // Backend DayOne import preserves custom journal name & icon
        QTemporaryDir backendDstDir;
        QTemporaryDir backendThemeDir;
        Theme theme(backendThemeDir.path());
        Backend backend(&theme, nullptr, "MyJournalTests", QUuid::createUuid().toString(QUuid::Id128));
        backend.setDataRoot(backendDstDir.path());
        QVERIFY(backend.importDayOnePath(zipPath, "Alpine Archive", "🏔️"));
        QVERIFY(backend.journals().contains("Alpine Archive"));
        QCOMPARE(backend.journalIcons().value("Alpine Archive").toString(), QString("🏔️"));
        QCOMPARE(backend.journalCounts().value("Alpine Archive").toInt(), 1);

        // Async DayOne import toggles importExportBusy ("Working...") then completes cleanly
        QSignalSpy busySpy(&backend, &Backend::importExportBusyChanged);
        backend.startDayOneImport(zipPath, "Async Archive", "✈️");
        QVERIFY(backend.importExportBusy());
        QVERIFY(backend.isBusy());
        QVERIFY(backend.importExportStatusText().contains("Working"));
        QTRY_VERIFY(!backend.importExportBusy());
        QVERIFY(busySpy.count() >= 2);
        QVERIFY(!backend.isBusy());
        QVERIFY(backend.journals().contains("Async Archive"));
        QCOMPARE(backend.journalIcons().value("Async Archive").toString(), QString("✈️"));
        QCOMPARE(backend.journalCounts().value("Async Archive").toInt(), 1);
    }

    void mapTileProviderGeneratesOfflineFallback()
    {
        QTemporaryDir cacheDir;
        MapTileProvider provider(cacheDir.path());
        const QImage tile = MapTileProvider::fallbackGridTile(3, 1, 2);
        QCOMPARE(tile.width(), 256);
        QCOMPARE(tile.height(), 256);
    }

    void temperatureUnitConvertsBetweenCelsiusAndFahrenheit()
    {
        QCOMPARE(WeatherLocation::formatWeather(0, 20.0, "C"), QString("☀️ Clear, 20.0°C"));
        QCOMPARE(WeatherLocation::formatWeather(0, 20.0, "F"), QString("☀️ Clear, 68.0°F"));
        QCOMPARE(WeatherLocation::convertWeatherDisplay("☀️ Clear, 20.0°C", 20.0, "F"), QString("☀️ Clear, 68.0°F"));
        QCOMPARE(WeatherLocation::convertWeatherDisplay("☀️ Clear, 68.0°F", std::numeric_limits<double>::quiet_NaN(), "C"),
                 QString("☀️ Clear, 20.0°C"));

        QTemporaryDir dataDir;
        QTemporaryDir themeDir;
        Theme theme(themeDir.path());
        Backend backend(&theme, nullptr, "MyJournalTests", QUuid::createUuid().toString(QUuid::Id128));
        backend.setAutoFetchWeather(false);
        backend.setDataRoot(dataDir.path());
        backend.newEntry();
        backend.updateWeather("☀️ Clear, 0.0°C");
        QCOMPARE(backend.selectedWeather(), QString("☀️ Clear, 0.0°C"));
        backend.setTemperatureUnit("F");
        QCOMPARE(backend.selectedWeather(), QString("☀️ Clear, 32.0°F"));
    }

    void journalIconsPersistForNewAndExistingJournals()
    {
        QTemporaryDir dataDir;
        QTemporaryDir themeDir;
        Theme theme(themeDir.path());
        Backend backend(&theme, nullptr, "MyJournalTests", QUuid::createUuid().toString(QUuid::Id128));
        backend.setAutoFetchWeather(false);
        backend.setDataRoot(dataDir.path());

        QVERIFY(backend.createJournal("Gratitude", "🙏"));
        QCOMPARE(backend.journalIcons().value("Gratitude").toString(), QString("🙏"));

        QVERIFY(backend.setJournalIcon("Personal", "🌿"));
        QCOMPARE(backend.journalIcons().value("Personal").toString(), QString("🌿"));
        QCOMPARE(Storage(dataDir.path()).journalIcon("Personal"), QString("🌿"));
    }

    void renamingJournalMovesFolderAndUpdatesEntries()
    {
        QTemporaryDir dataDir;
        QTemporaryDir themeDir;
        Theme theme(themeDir.path());
        Backend backend(&theme, nullptr, "MyJournalTests", QUuid::createUuid().toString(QUuid::Id128));
        backend.setAutoFetchWeather(false);
        backend.setDataRoot(dataDir.path());

        QVERIFY(backend.createJournal("Travel", "✈️"));
        backend.setActiveJournal("Travel");
        backend.newEntry();
        backend.updateTitle("Mountain Pass");
        backend.updateBody("Reached the summit.");
        QVERIFY(backend.saveCurrentEntry());
        const QString oldEntryPath = backend.selectedFilePath();
        QVERIFY(oldEntryPath.contains("/Travel/"));

        // Rename active journal + change icon in one action
        QVERIFY(backend.updateJournal("Travel", "Adventures", "🏔️"));
        QVERIFY(!QDir(dataDir.path() + "/Travel").exists());
        QVERIFY(QDir(dataDir.path() + "/Adventures").exists());
        QVERIFY(backend.journals().contains("Adventures"));
        QVERIFY(!backend.journals().contains("Travel"));
        QCOMPARE(backend.journalIcons().value("Adventures").toString(), QString("🏔️"));
        QCOMPARE(backend.activeJournal(), QString("Adventures"));
        QCOMPARE(backend.selectedJournal(), QString("Adventures"));
        QVERIFY(backend.selectedFilePath().contains("/Adventures/"));
        QVERIFY(QFileInfo::exists(backend.selectedFilePath()));

        // Verify markdown frontmatter updated to the new journal name
        QFile renamedFile(backend.selectedFilePath());
        QVERIFY(renamedFile.open(QIODevice::ReadOnly));
        const JournalEntry reparsed = Storage::parseMarkdown(QString::fromUtf8(renamedFile.readAll()));
        QCOMPARE(reparsed.journal, QString("Adventures"));

        // Collision with existing journal is rejected cleanly
        QVERIFY(!backend.updateJournal("Adventures", "Personal", "🏔️"));
        QVERIFY(QDir(dataDir.path() + "/Adventures").exists());
        QVERIFY(QDir(dataDir.path() + "/Personal").exists());
    }

    void favoriteLocationsSaveAndApply()
    {
        QTemporaryDir dataDir;
        QTemporaryDir themeDir;
        Theme theme(themeDir.path());
        Backend backend(&theme, nullptr, "MyJournalTests", QUuid::createUuid().toString(QUuid::Id128));
        backend.setAutoFetchWeather(false);
        backend.setDataRoot(dataDir.path());
        backend.newEntry();

        backend.addFavoriteLocation("Home Base", 40.015, -105.2705);
        QCOMPARE(backend.favoriteLocations().size(), 1);
        backend.applyFavoriteLocation(0);
        QCOMPARE(backend.selectedLocation(), QString("Home Base"));
        QVERIFY(qAbs(backend.selectedLatitude() - 40.015) < 0.001);

        backend.removeFavoriteLocation(0);
        QCOMPARE(backend.favoriteLocations().size(), 0);
    }

    void pastedImageAttachesIntoAssetsAndBodyAtCursor()
    {
        QTemporaryDir dataDir;
        QTemporaryDir themeDir;
        Theme theme(themeDir.path());
        Backend backend(&theme, nullptr, "MyJournalTests", QUuid::createUuid().toString(QUuid::Id128));
        backend.setAutoFetchWeather(false);
        backend.setDataRoot(dataDir.path());
        backend.newEntry();
        backend.updateBody("Hello world");

        QImage clipImg(600, 400, QImage::Format_ARGB32);
        clipImg.fill(QColor(120, 180, 220, 200));

        QVERIFY(backend.attachQImage(clipImg, 5, "clip-shot"));
        QVERIFY(backend.selectedBody().startsWith("Hello\n![clip-shot](Assets/"));
        QVERIFY(backend.selectedBody().trimmed().endsWith(" world"));
        QCOMPARE(backend.selectedAssets().size(), 1);
        QVERIFY(backend.selectedAssets().first().toMap().value("exists").toBool());
    }

    void deletingAssetRemovesReferenceAndFileSafely()
    {
        QTemporaryDir dataDir;
        QTemporaryDir themeDir;
        Theme theme(themeDir.path());
        Backend backend(&theme, nullptr, "MyJournalTests", QUuid::createUuid().toString(QUuid::Id128));
        backend.setAutoFetchWeather(false);
        backend.setDataRoot(dataDir.path());
        backend.newEntry();
        backend.updateBody("Before photo");

        QImage img(400, 300, QImage::Format_RGB32);
        img.fill(QColor("#336699"));
        QVERIFY(backend.attachQImage(img, backend.selectedBody().size(), "delete-me"));
        QCOMPARE(backend.selectedAssets().size(), 1);

        const QString rel = backend.selectedAssets().first().toMap().value("relativePath").toString();
        const QString abs = QFileInfo(backend.selectedFilePath()).dir().filePath(rel);
        QVERIFY(QFileInfo::exists(abs));
        QVERIFY(backend.selectedBody().contains(rel));

        // Path traversal attempt is rejected.
        QVERIFY(!backend.deleteAsset("../outside.txt"));
        QVERIFY(QFileInfo::exists(abs));

        // Deleting a legitimate asset removes it from entry, body, and Assets/ folder.
        QVERIFY(backend.deleteAsset(rel));
        QCOMPARE(backend.selectedAssets().size(), 0);
        QVERIFY(!backend.selectedBody().contains(rel));
        QVERIFY(!QFileInfo::exists(abs));

        // Shared asset referenced by another entry in the same month folder is unlinked, not deleted.
        QVERIFY(backend.attachQImage(img, backend.selectedBody().size(), "shared-shot"));
        const QString sharedRel = backend.selectedAssets().first().toMap().value("relativePath").toString();
        const QString sharedAbs = QFileInfo(backend.selectedFilePath()).dir().filePath(sharedRel);
        const QString firstEntryId = backend.selectedId();
        QVERIFY(QFileInfo::exists(sharedAbs));

        backend.newEntry();
        backend.updateBody(QString("Reuse ![shared](%1)").arg(sharedRel));
        QVERIFY(backend.saveCurrentEntry());

        backend.selectEntry(firstEntryId);
        QVERIFY(backend.deleteAsset(sharedRel));
        QCOMPARE(backend.selectedAssets().size(), 0);
        QVERIFY(QFileInfo::exists(sharedAbs));
    }

    void syncthingIgnoreConflictDetectionAndPromotion()
    {
        QTemporaryDir dataDir;
        QTemporaryDir themeDir;
        Theme theme(themeDir.path());
        Backend backend(&theme, nullptr, "MyJournalTests", QUuid::createUuid().toString(QUuid::Id128));
        backend.setAutoFetchWeather(false);
        backend.setDataRoot(dataDir.path());

        QVERIFY(!backend.syncthingDetected());
        QVERIFY(!backend.hasStignore());
        QVERIFY(QDir(dataDir.path()).mkdir(".stfolder"));
        QVERIFY(backend.syncthingDetected());

        // Write .stignore and verify idempotent update preserves custom rules.
        QVERIFY(backend.writeSyncthingIgnore());
        QVERIFY(backend.hasStignore());
        QFile stignore(dataDir.path() + "/.stignore");
        QVERIFY(stignore.open(QIODevice::ReadWrite | QIODevice::Append));
        stignore.write("custom-ignore.txt\n");
        stignore.close();
        QVERIFY(backend.writeSyncthingIgnore());
        QVERIFY(stignore.open(QIODevice::ReadOnly));
        const QString ignoreContent = QString::fromUtf8(stignore.readAll());
        QVERIFY(ignoreContent.contains("custom-ignore.txt"));
        QVERIFY(ignoreContent.contains(".myjournal_export_*.pdf"));
        stignore.close();

        // Create a normal entry and a simulated Syncthing conflict copy alongside it.
        const QString monthDir = dataDir.path() + "/Personal/2026/12";
        QVERIFY(QDir().mkpath(monthDir));
        write(monthDir + "/2026-12-23-01.md",
              "---\ntitle: Original Log\ndate: 2026-12-23T10:00:00\n---\n\nOriginal text.\n");
        write(monthDir + "/2026-12-23-01.sync-conflict-20261223-210500-ABC1234.md",
              "---\ntitle: Conflicted Log\ndate: 2026-12-23T10:00:00\n---\n\nRemote edit text.\n");

        backend.reload();
        QCOMPARE(backend.conflictCount(), 1);
        backend.selectNextConflict();
        QVERIFY(backend.selectedIsConflict());
        QVERIFY(backend.selectedConflictInfo().contains("ABC1234"));

        // Saving edits to a conflict entry keeps it isolated in its conflict file.
        backend.updateBody("Remote edit text updated.");
        QVERIFY(backend.saveCurrentEntry());
        QVERIFY(backend.selectedIsConflict());
        QVERIFY(QFileInfo::exists(monthDir + "/2026-12-23-01.md"));

        // Promoting conflict creates a clean new sequential entry and removes the conflict file.
        QVERIFY(backend.keepConflictAsNewEntry());
        QVERIFY(!backend.selectedIsConflict());
        QCOMPARE(backend.conflictCount(), 0);
        QVERIFY(!QFileInfo::exists(monthDir + "/2026-12-23-01.sync-conflict-20261223-210500-ABC1234.md"));
        QVERIFY(QFileInfo::exists(monthDir + "/2026-12-23-02.md"));
    }

    void scrollSpeedPersistsAndClampsSafely()
    {
        QTemporaryDir dataDir;
        QTemporaryDir themeDir;
        Theme theme(themeDir.path());
        const QString settingsApp = QUuid::createUuid().toString(QUuid::Id128);
        Backend backend(&theme, nullptr, "MyJournalTests", settingsApp);
        backend.setAutoFetchWeather(false);
        backend.setDataRoot(dataDir.path());

        QCOMPARE(backend.scrollSpeed(), 2.5);
        backend.setScrollSpeed(10.0);
        QCOMPARE(backend.scrollSpeed(), 5.0);
        backend.setScrollSpeed(0.1);
        QCOMPARE(backend.scrollSpeed(), 0.5);
        backend.setScrollSpeed(3.12);
        QCOMPARE(backend.scrollSpeed(), 3.0);
        backend.setScrollSpeed(3.75);
        QCOMPARE(backend.scrollSpeed(), 3.75);

        Backend reloaded(&theme, nullptr, "MyJournalTests", settingsApp);
        QCOMPARE(reloaded.scrollSpeed(), 3.75);
    }

    void defaultStorageIsHomeVaultLogAndSavePreservesBody()
    {
        Storage defaultStorage;
        QCOMPARE(defaultStorage.rootDir(), QDir::cleanPath(QDir::homePath() + "/VaultLog"));

        QTemporaryDir dataDir;
        QTemporaryDir themeDir;
        Theme theme(themeDir.path());
        Backend backend(&theme, nullptr, "MyJournalTests", QUuid::createUuid().toString(QUuid::Id128));
        backend.setAutoFetchWeather(false);
        backend.setDataRoot(dataDir.path());

        backend.newEntry();
        backend.updateBody("Typing first sentence");
        QVERIFY(backend.saveCurrentEntry());
        // Initial save must not inject a trailing newline into the live editor buffer.
        QCOMPARE(backend.selectedBody(), QString("Typing first sentence"));
    }

    void autoDetectLocationTogglePersistsAndControlsDefaultFallback()
    {
        QTemporaryDir dataDir;
        QTemporaryDir themeDir;
        Theme theme(themeDir.path());
        const QString settingsApp = QUuid::createUuid().toString(QUuid::Id128);

        // Seed a saved default location in QSettings for this isolated test app.
        {
            QSettings seeded("MyJournalTests", settingsApp);
            seeded.setValue("location/defaultName", "Old City, CO");
            seeded.setValue("location/defaultLat", 39.7392);
            seeded.setValue("location/defaultLon", -104.9903);
        }

        Backend backend(&theme, nullptr, "MyJournalTests", settingsApp);
        backend.setDataRoot(dataDir.path());
        backend.setAutoFetchWeather(false);

        // Auto-detect defaults to true: new entries do NOT immediately stamp the stale default location.
        QVERIFY(backend.autoDetectLocation());
        QCOMPARE(backend.defaultLocation(), QString("Old City, CO"));
        backend.newEntry();
        QCOMPARE(backend.selectedLocation(), QString());

        // Switching to pinned mode (autoDetectLocation = false) persists and pre-fills the saved default.
        backend.setAutoDetectLocation(false);
        Backend pinned(&theme, nullptr, "MyJournalTests", settingsApp);
        pinned.setDataRoot(dataDir.path());
        pinned.setAutoFetchWeather(false);
        QVERIFY(!pinned.autoDetectLocation());
        pinned.newEntry();
        QCOMPARE(pinned.selectedLocation(), QString("Old City, CO"));

        // Clearing the default removes it cleanly.
        pinned.clearDefaultLocation();
        QCOMPARE(pinned.defaultLocation(), QString());
    }

    void deleteEntryByIdDeletesExactTargetWithoutAffectingOtherEntry()
    {
        QTemporaryDir dataDir;
        QTemporaryDir themeDir;
        Theme theme(themeDir.path());
        Backend backend(&theme, nullptr, "MyJournalTests", QUuid::createUuid().toString(QUuid::Id128));
        backend.setAutoFetchWeather(false);
        backend.setDataRoot(dataDir.path());

        backend.newEntry();
        backend.updateTitle("First Entry");
        backend.updateBody("Keep this entry");
        QVERIFY(backend.saveCurrentEntry());
        const QString firstId = backend.selectedId();
        const QString firstPath = backend.selectedFilePath();

        backend.newEntry();
        backend.updateTitle("Second Entry");
        backend.updateBody("Delete this entry");
        QVERIFY(backend.saveCurrentEntry());
        const QString secondId = backend.selectedId();
        const QString secondPath = backend.selectedFilePath();

        // Keep first entry selected and dirty, then delete the second entry explicitly by ID.
        backend.selectEntry(firstId);
        backend.updateBody("Keep this entry (edited)");
        QVERIFY(backend.dirty());
        QVERIFY(backend.deleteEntryById(secondId));
        QVERIFY(QFileInfo::exists(firstPath));
        QVERIFY(!QFileInfo::exists(secondPath));
        QCOMPARE(backend.selectedId(), firstId);
        QCOMPARE(backend.selectedBody(), QString("Keep this entry (edited)"));
        QVERIFY(backend.dirty());
        QCOMPARE(backend.entries().size(), 1);
    }

    void deletingEntryRemovesOnlyItsExclusiveAssets()
    {
        QTemporaryDir dataDir;
        QTemporaryDir themeDir;
        Theme theme(themeDir.path());
        Backend backend(&theme, nullptr, "MyJournalTests", QUuid::createUuid().toString(QUuid::Id128));
        backend.setAutoFetchWeather(false);
        backend.setDataRoot(dataDir.path());

        QImage img(320, 240, QImage::Format_RGB32);
        img.fill(QColor("#4477aa"));

        backend.newEntry();
        backend.updateTitle("Entry A");
        backend.updateBody("A text");
        QVERIFY(backend.attachQImage(img, 6, "exclusive-a"));
        QVERIFY(backend.attachQImage(img, backend.selectedBody().size(), "shared-ab"));
        QVERIFY(backend.saveCurrentEntry());
        const QString entryAId = backend.selectedId();
        const QDir monthDir = QFileInfo(backend.selectedFilePath()).dir();
        QCOMPARE(backend.selectedAssets().size(), 2);
        const QString exclusiveRel = backend.selectedAssets().at(0).toMap().value("relativePath").toString();
        const QString sharedRel = backend.selectedAssets().at(1).toMap().value("relativePath").toString();
        const QString exclusiveAbs = monthDir.filePath(exclusiveRel);
        const QString sharedAbs = monthDir.filePath(sharedRel);
        QVERIFY(QFileInfo::exists(exclusiveAbs));
        QVERIFY(QFileInfo::exists(sharedAbs));

        backend.newEntry();
        backend.updateTitle("Entry B");
        backend.updateBody(QString("Uses ![shared](%1)").arg(sharedRel));
        QVERIFY(backend.saveCurrentEntry());

        // Deleting Entry A removes exclusive-a but keeps shared-ab because Entry B still uses it.
        QVERIFY(backend.deleteEntryById(entryAId));
        QVERIFY(!QFileInfo::exists(exclusiveAbs));
        QVERIFY(QFileInfo::exists(sharedAbs));
    }

    void markdownPreviewDocumentRoundTripsToMarkdown()
    {
        QTemporaryDir entryDir;
        QVERIFY(QDir(entryDir.path()).mkpath("Assets"));
        QImage img(640, 320, QImage::Format_RGB32);
        img.fill(QColor("#336699"));
        QVERIFY(img.save(entryDir.filePath("Assets/sample.png"), "PNG"));

        const QString sourceMd =
            "# Title Heading\n\n"
            "Paragraph with **bold**, *italic*, <u>underlined</u>, and `code`.\n\n"
            "![sample](Assets/sample.png)\n\n"
            "> Quoted thought\n\n"
            "- Item one\n"
            "- Item two\n\n"
            "```\nint x = 42;\n```";

        const QString html = MarkdownPreview::toHtml(sourceMd, entryDir.path(), 320);
        QTextDocument doc;
        doc.setHtml(html);

        const QString roundTripped = MarkdownPreview::documentToMarkdown(&doc, entryDir.path());
        QVERIFY(roundTripped.contains("# Title Heading"));
        QVERIFY(roundTripped.contains("**bold**"));
        QVERIFY(roundTripped.contains("*italic*"));
        QVERIFY(roundTripped.contains("<u>underlined</u>"));
        QVERIFY(roundTripped.contains("`code`"));
        QVERIFY(roundTripped.contains("Assets/sample.png"));
        QVERIFY(roundTripped.contains("> Quoted thought"));
        QVERIFY(roundTripped.contains("- Item one"));
        QVERIFY(roundTripped.contains("- Item two"));
        QVERIFY(roundTripped.contains("int x = 42;"));
    }

    void attachFileIntoRichDocumentInsertsImageAndPersistsMarkdown()
    {
        QTemporaryDir dataDir;
        QTemporaryDir themeDir;
        Theme theme(themeDir.path());
        Backend backend(&theme, nullptr, "MyJournalTests", QUuid::createUuid().toString(QUuid::Id128));
        backend.setAutoFetchWeather(false);
        backend.setDataRoot(dataDir.path());
        backend.newEntry();
        backend.updateBody("Intro paragraph");
        QVERIFY(backend.saveCurrentEntry());

        QImage img(500, 300, QImage::Format_RGB32);
        img.fill(QColor("#228866"));
        const QString srcPath = dataDir.filePath("drop-test.png");
        QVERIFY(img.save(srcPath, "PNG"));

        QTextDocument textDoc;
        textDoc.setPlainText("Intro paragraph");
        QTextCursor cursor(&textDoc);
        cursor.movePosition(QTextCursor::End);
        cursor.insertBlock();
        QTextImageFormat fmt;
        fmt.setName(QUrl::fromLocalFile(QFileInfo(backend.selectedFilePath()).dir().filePath("Assets/drop-test.jpg")).toString());
        fmt.setProperty(QTextFormat::ImageAltText, QStringLiteral("drop-test"));
        cursor.insertImage(fmt);

        const QString entryDirPath = QFileInfo(backend.selectedFilePath()).dir().absolutePath();
        const QString md = MarkdownPreview::documentToMarkdown(&textDoc, entryDirPath);
        QVERIFY(md.contains("Intro paragraph"));
        QVERIFY(md.contains("![drop-test](Assets/drop-test.jpg)"));
    }

    void spellCheckerAndPersonalDictionaryWorkWithHunspell()
    {
        QTemporaryDir dictDir;
        QTemporaryDir dataDir;
        QTemporaryDir themeDir;

        // Write a valid minimal Hunspell en_US dictionary for deterministic offline testing.
        write(dictDir.filePath("en_US.aff"), "SET UTF-8\nTRY esianrtolcdugmphbyfvkwz\n");
        write(dictDir.filePath("en_US.dic"), "9\nhello\nworld\nmorning\njournal\nwalk\nwrote\nin\nmy\nOmarchy\n");

        Theme theme(themeDir.path());
        Backend backend(&theme, nullptr, "MyJournalTests", QUuid::createUuid().toString(QUuid::Id128), dictDir.path());
        backend.setAutoFetchWeather(false);
        backend.setDataRoot(dataDir.path());
        QVERIFY(backend.hasSpellDictionary());

        backend.newEntry();
        backend.updateBody("Hello wrld! Wrote in my customword journal #mytag `codeword`");
        QTRY_COMPARE(backend.spellIssueCount(), 2); // "wrld" and "customword" (ignores #mytag and `codeword`)

        const int wrldPos = backend.selectedBody().indexOf("wrld");
        const QVariantMap atWrld = backend.issueAtCursor(wrldPos + 1);
        QCOMPARE(atWrld.value("found").toBool(), true);
        QCOMPARE(atWrld.value("kind").toString(), QString("spell"));
        QVERIFY(atWrld.value("suggestions").toStringList().contains("world"));

        // Replace misspelled word using suggestion
        QVERIFY(backend.applyTextReplacement(atWrld.value("start").toInt(), atWrld.value("length").toInt(), "world"));
        QCOMPARE(backend.spellIssueCount(), 1); // Only "customword" remains

        // Add "customword" to personal dictionary -> persisted & issue disappears
        QVERIFY(backend.addWordToPersonalDictionary("customword"));
        QCOMPARE(backend.spellIssueCount(), 0);
        QVERIFY(backend.personalDictionaryWords().contains("customword"));
        QVERIFY(QFileInfo::exists(dataDir.path() + "/.myjournal_dictionary.txt"));

        // Remove from personal dictionary -> flagged again
        QVERIFY(backend.removeWordFromPersonalDictionary("customword"));
        QCOMPARE(backend.spellIssueCount(), 1);
    }

    void grammarCheckerDetectsAndIgnoresMarkdown()
    {
        const QList<GrammarIssue> issues = GrammarChecker::checkDocument(
            "this is a apple and the the dog could of gone. i'm alot happier !\n"
            "```\nthis is a apple in code\n```\n"
            "Check `#mytag` and [this link](https://example.com/a_apple).\n");

        QStringList rules;
        for (const GrammarIssue &gi : issues)
            rules << gi.ruleId;

        QVERIFY(rules.contains("sentence-cap"));
        QVERIFY(rules.contains("article-a-an"));
        QVERIFY(rules.contains("repeated-word"));
        QVERIFY(rules.contains("modal-of"));
        QVERIFY(rules.contains("capitalize-i"));
        QVERIFY(rules.contains("alot"));
        QVERIFY(rules.contains("space-before-punct"));

        // Verify code fence and link URL were skipped (only 1 article-a-an issue, not 3).
        QCOMPARE(rules.count("article-a-an"), 1);
    }

    void markdownPreviewRendersInlineImagesAndSpacedHeadings()
    {
        QTemporaryDir entryDir;
        QVERIFY(QDir(entryDir.path()).mkpath("Assets"));
        QImage img(800, 400, QImage::Format_RGB32);
        img.fill(QColor("#336699"));
        QVERIFY(img.save(entryDir.filePath("Assets/ridge_view.png"), "PNG"));

        const QString md =
            "# Main Heading\n"
            "First paragraph with **bold**, *italic*, <u>underlined</u>, ~~old~~, and `inline_code`.\n"
            "Look at this inline image ![ridge](./Assets/ridge_view.png) right inside a sentence #hiking.\n"
            "### Second Section\n"
            "> A thoughtful quote\n"
            "- [x] Packed gear\n"
            "- [ ] Start early\n"
            "```\nint x = 1;\n```\n";

        const QString html = MarkdownPreview::toHtml(md, entryDir.path(), 320);

        // Headings render with spacing separation before subsequent heading sections
        QVERIFY(html.contains("<h1 "));
        QVERIFY(html.contains("Main Heading</h1>"));
        QVERIFY(html.contains("<h3 "));
        QVERIFY(html.contains("Second Section</h3>"));
        const int idxSecondHeading = html.indexOf("<h3 ");
        QVERIFY(idxSecondHeading > 0);
        QVERIFY(html.left(idxSecondHeading).contains("&nbsp;</p>"));

        // Inline image resolved cleanly and scaled proportionally to maxImageWidth=320 (800x400 -> 320x160)
        QVERIFY(html.contains("<img src=\"file://"));
        QVERIFY(html.contains("ridge_view.png\""));
        QVERIFY(html.contains("width=\"320\" height=\"160\""));

        // Inline code underscored text was not turned into <i>
        QVERIFY(html.contains("inline_code"));
        QVERIFY(!html.contains("<i>code</i>"));

        // Quotes, checklists, underline, strike, hashtag, and code fence all rendered cleanly
        QVERIFY(html.contains("A thoughtful quote"));
        QVERIFY(html.contains("&#9745;"));
        QVERIFY(html.contains("&#9744;"));
        QVERIFY(html.contains("<u>underlined</u>"));
        QVERIFY(html.contains("line-through"));
        QVERIFY(html.contains("#hiking"));
        QVERIFY(html.contains("<pre "));
    }

    void markdownPreviewPreservesExtraBlankLines()
    {
        const QString spacerTag = QStringLiteral("<p style=\"margin-top:0px; margin-bottom:0px;\">&nbsp;</p>");

        // 1 blank line (normal paragraph break): no extra spacer
        const QString singleBreak = "Para one\n\nPara two";
        const QString singleHtml = MarkdownPreview::toHtml(singleBreak, {}, 400);
        QCOMPARE(singleHtml.count(spacerTag), 0);

        // 2 consecutive blank lines -> 1 spacer; 3 consecutive -> 2 spacers
        const QString multiMd = "Para one\n\n\nPara two\n\n\n\n## Next Heading\n\nAfter\n\n\n```\nline1\n\nline2\n```";
        const QString multiHtml = MarkdownPreview::toHtml(multiMd, {}, 400);
        QCOMPARE(multiHtml.count(spacerTag), 4); // 1 after Para one, 2 before Heading, 1 before code block
        // Explicit spacers before heading suppress the smaller auto-spacer
        QVERIFY(!multiHtml.contains("font-size:8px;\">&nbsp;</p>"));

        // Round-trip through QTextDocument preserves exact extra blank lines
        QTextDocument doc;
        doc.setHtml(multiHtml);
        const QString roundTripped = MarkdownPreview::documentToMarkdown(&doc);
        QCOMPARE(roundTripped, multiMd);

        // Heading with NO extra blank line still does NOT gain phantom blank lines on round-trip
        const QString headingMd = "Intro\n\n## Section\n\nBody";
        const QString headingHtml = MarkdownPreview::toHtml(headingMd, {}, 400);
        QVERIFY(headingHtml.contains("font-size:8px;\">&nbsp;</p>"));
        QTextDocument hDoc;
        hDoc.setHtml(headingHtml);
        QCOMPARE(MarkdownPreview::documentToMarkdown(&hDoc), headingMd);
    }

    void firstLaunchPromptsAndPersistsPrimaryFolder()
    {
        QTemporaryDir baseDir;
        QTemporaryDir themeDir;
        Theme theme(themeDir.path());
        const QString settingsApp = QUuid::createUuid().toString(QUuid::Id128);

        Backend firstRun(&theme, nullptr, "MyJournalTests", settingsApp);
        QVERIFY(firstRun.needsDataRootSetup());
        QVERIFY(!firstRun.defaultSuggestedDataRoot().isEmpty());

        const QString chosenRoot = baseDir.filePath("PrimaryJournals");
        QSignalSpy setupSpy(&firstRun, &Backend::dataRootSetupChanged);
        QVERIFY(firstRun.completeDataRootSetup(chosenRoot));
        QVERIFY(!firstRun.needsDataRootSetup());
        QCOMPARE(setupSpy.count(), 1);
        QCOMPARE(firstRun.dataRoot(), QDir::cleanPath(chosenRoot));
        QVERIFY(QDir(chosenRoot + "/Personal").exists());
        QVERIFY(firstRun.journals().contains("Personal"));

        // Subsequent launches remember the configured folder and do not prompt again
        Backend secondRun(&theme, nullptr, "MyJournalTests", settingsApp);
        QVERIFY(!secondRun.needsDataRootSetup());
        QCOMPARE(secondRun.dataRoot(), QDir::cleanPath(chosenRoot));
        QVERIFY(secondRun.journals().contains("Personal"));
    }

private:
    static void write(const QString &path, const QByteArray &contents)
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(contents), contents.size());
    }
};

QTEST_MAIN(VaultLogTests)
#include "vaultlog_tests.moc"
