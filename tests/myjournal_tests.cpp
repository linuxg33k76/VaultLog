#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QtTest>

#include "backend.h"
#include "moonphase.h"
#include "storage.h"
#include "theme.h"
#include "translator.h"

class MyJournalTests : public QObject {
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
        QCOMPARE(omarchy.accent(), QString("#2b82d9"));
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
    }

private:
    static void write(const QString &path, const QByteArray &contents)
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(contents), contents.size());
    }
};

QTEST_MAIN(MyJournalTests)
#include "myjournal_tests.moc"
