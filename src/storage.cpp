#include "storage.h"
#include "moonphase.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QUuid>
#include <algorithm>
#include <cmath>

namespace {

bool isImageExtension(const QString &path) {
    const QString ext = QFileInfo(path).suffix().toLower();
    return ext == "jpg" || ext == "jpeg" || ext == "png" || ext == "webp" || ext == "gif";
}

QString yamlEscape(const QString &value) {
    QString out = value;
    out.replace('\\', "\\\\");
    out.replace('"', "\\\"");
    out.replace('\n', ' ');
    return '"' + out + '"';
}

QString yamlUnquote(const QString &value) {
    QString v = value.trimmed();
    if (v.size() >= 2 && ((v.startsWith('"') && v.endsWith('"')) || (v.startsWith('\'') && v.endsWith('\'')))) {
        v = v.mid(1, v.size() - 2);
        v.replace("\\\"", "\"");
        v.replace("\\\\", "\\");
    }
    return v;
}

QString sanitizeFileBase(const QString &name) {
    QString out = name.trimmed();
    out.replace(QRegularExpression("[^A-Za-z0-9._-]+"), "-");
    out.remove(QRegularExpression("^-+|-+$"));
    return out.isEmpty() ? QStringLiteral("attachment") : out;
}

void mergeTags(QStringList &target, const QStringList &incoming) {
    QSet<QString> seen;
    for (const QString &t : target)
        seen.insert(t.toLower());
    for (const QString &raw : incoming) {
        const QString clean = raw.trimmed().startsWith('#') ? raw.trimmed().mid(1) : raw.trimmed();
        if (!clean.isEmpty() && !seen.contains(clean.toLower())) {
            seen.insert(clean.toLower());
            target.append(clean);
        }
    }
}

} // namespace

Storage::Storage(const QString &rootDir) {
    setRootDir(rootDir);
}

void Storage::setRootDir(const QString &rootDir) {
    if (!rootDir.trimmed().isEmpty()) {
        m_rootDir = QDir::cleanPath(rootDir.trimmed());
    } else {
        m_rootDir = QDir::cleanPath(QDir::homePath() + "/VaultLog");
    }
}

QString Storage::sanitizeJournalName(const QString &name) {
    QString clean = name.trimmed();
    clean.replace(QRegularExpression("[/\\\\:*?\"<>|]+"), "-");
    clean.remove(QRegularExpression("^\\.+"));
    return clean.trimmed();
}

QStringList Storage::listJournals() const {
    QDir root(m_rootDir);
    if (!root.exists())
        return {};
    const QStringList dirs = root.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase);
    QStringList result;
    for (const QString &d : dirs) {
        if (!d.startsWith('.'))
            result.append(d);
    }
    return result;
}

bool Storage::createJournal(const QString &name, QString *error) const {
    return createJournal(name, {}, error);
}

bool Storage::createJournal(const QString &name, const QString &icon, QString *error) const {
    const QString clean = sanitizeJournalName(name);
    if (clean.isEmpty()) {
        if (error) *error = QObject::tr("Journal name cannot be empty.");
        return false;
    }
    QDir root(m_rootDir);
    if (!root.mkpath(clean)) {
        if (error) *error = QObject::tr("Could not create journal folder: %1").arg(m_rootDir + "/" + clean);
        return false;
    }
    if (!icon.trimmed().isEmpty())
        setJournalIcon(clean, icon.trimmed());
    return true;
}

bool Storage::renameJournal(const QString &oldName, const QString &newName, QString *error) const {
    const QString cleanOld = sanitizeJournalName(oldName);
    const QString cleanNew = sanitizeJournalName(newName);
    if (cleanOld.isEmpty() || cleanNew.isEmpty()) {
        if (error) *error = QObject::tr("Journal name cannot be empty.");
        return false;
    }

    const QString oldPath = m_rootDir + "/" + cleanOld;
    const QString newPath = m_rootDir + "/" + cleanNew;
    if (!QDir(oldPath).exists()) {
        if (error) *error = QObject::tr("Journal folder does not exist: %1").arg(cleanOld);
        return false;
    }

    if (cleanOld == cleanNew)
        return true;

    QDir root(m_rootDir);
    const QFileInfo oldFi(oldPath);
    const QFileInfo newFi(newPath);
    const bool sameTargetOnCaseInsensitiveFs =
        newFi.exists() && oldFi.canonicalFilePath() == newFi.canonicalFilePath();

    if (newFi.exists() && !sameTargetOnCaseInsensitiveFs) {
        if (error) *error = QObject::tr("A journal named \"%1\" already exists.").arg(cleanNew);
        return false;
    }

    if (sameTargetOnCaseInsensitiveFs) {
        const QString tempName = QString(".rename_tmp_%1").arg(QUuid::createUuid().toString(QUuid::Id128));
        if (!root.rename(cleanOld, tempName) || !root.rename(tempName, cleanNew)) {
            if (error) *error = QObject::tr("Could not rename journal folder to \"%1\".").arg(cleanNew);
            return false;
        }
    } else if (!root.rename(cleanOld, cleanNew)) {
        if (error) *error = QObject::tr("Could not rename journal folder to \"%1\".").arg(cleanNew);
        return false;
    }

    // Update frontmatter `journal:` field across all markdown entries inside the renamed folder.
    QDirIterator it(newPath, {"*.md"}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString filePath = it.next();
        if (filePath.contains("/Assets/") || QFileInfo(filePath).fileName().startsWith('.'))
            continue;
        JournalEntry entry = loadEntryFromFile(filePath, cleanNew);
        entry.journal = cleanNew;
        writeAtomic(filePath, serializeEntry(entry).toUtf8(), nullptr);
    }

    return true;
}

QString Storage::journalIcon(const QString &journal) const {
    const QString clean = sanitizeJournalName(journal);
    if (clean.isEmpty())
        return QStringLiteral("📓");
    QFile file(m_rootDir + "/" + clean + "/.journal.json");
    if (file.open(QIODevice::ReadOnly)) {
        const QString icon = QJsonDocument::fromJson(file.readAll()).object().value("icon").toString().trimmed();
        if (!icon.isEmpty())
            return icon;
    }
    return QStringLiteral("📓");
}

bool Storage::setJournalIcon(const QString &journal, const QString &icon, QString *error) const {
    const QString clean = sanitizeJournalName(journal);
    if (clean.isEmpty()) {
        if (error) *error = QObject::tr("Journal name cannot be empty.");
        return false;
    }
    QDir root(m_rootDir);
    if (!root.mkpath(clean)) {
        if (error) *error = QObject::tr("Could not access journal folder.");
        return false;
    }
    QJsonObject obj;
    const QString metaPath = m_rootDir + "/" + clean + "/.journal.json";
    QFile existing(metaPath);
    if (existing.open(QIODevice::ReadOnly))
        obj = QJsonDocument::fromJson(existing.readAll()).object();

    const QString trimmed = icon.trimmed();
    obj.insert("icon", trimmed.isEmpty() ? QStringLiteral("📓") : trimmed);
    return writeAtomic(metaPath, QJsonDocument(obj).toJson(QJsonDocument::Compact), error);
}

bool Storage::ensureDefaultJournal() const {
    if (!QDir().mkpath(m_rootDir))
        return false;
    if (listJournals().isEmpty())
        return createJournal(QStringLiteral("Personal"));
    return true;
}

QString Storage::monthAssetsDir(const QString &rootDir, const QString &journal, const QDate &date) {
    const QString year = QString::number(date.year()).rightJustified(4, '0');
    const QString month = QString::number(date.month()).rightJustified(2, '0');
    return QDir::cleanPath(QString("%1/%2/%3/%4/Assets").arg(rootDir, journal, year, month));
}

QString Storage::entryFilePath(const QString &rootDir, const QString &journal, const QDate &date, int entryNumber) {
    const QString year = QString::number(date.year()).rightJustified(4, '0');
    const QString month = QString::number(date.month()).rightJustified(2, '0');
    const QString file = QString("%1-%2-%3-%4.md")
                             .arg(year, month)
                             .arg(date.day(), 2, 10, QLatin1Char('0'))
                             .arg(entryNumber, 2, 10, QLatin1Char('0'));
    return QDir::cleanPath(QString("%1/%2/%3/%4/%5").arg(rootDir, journal, year, month, file));
}

int Storage::nextEntryNumber(const QString &journal, const QDate &date) const {
    const QString year = QString::number(date.year()).rightJustified(4, '0');
    const QString month = QString::number(date.month()).rightJustified(2, '0');
    const QString dayPrefix = QString("%1-%2-%3-")
                                  .arg(year, month)
                                  .arg(date.day(), 2, 10, QLatin1Char('0'));
    const QDir monthDir(QString("%1/%2/%3/%4").arg(m_rootDir, journal, year, month));
    if (!monthDir.exists())
        return 1;

    int maxNum = 0;
    const QStringList files = monthDir.entryList({dayPrefix + "*.md"}, QDir::Files);
    static const QRegularExpression numRe("-(\\d+)\\.md$");
    for (const QString &f : files) {
        const auto m = numRe.match(f);
        if (m.hasMatch())
            maxNum = std::max(maxNum, m.captured(1).toInt());
    }
    return maxNum + 1;
}

QList<JournalEntry> Storage::loadAllEntries(const QString &journalFilter) const {
    QList<JournalEntry> entries;
    QStringList journals;
    if (!journalFilter.isEmpty()) {
        if (QDir(m_rootDir + "/" + journalFilter).exists())
            journals << journalFilter;
    } else {
        journals = listJournals();
    }

    for (const QString &journal : journals) {
        const QString journalPath = m_rootDir + "/" + journal;
        QDirIterator it(journalPath, {"*.md"}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString filePath = it.next();
            if (filePath.contains("/Assets/") || QFileInfo(filePath).fileName().startsWith('.'))
                continue;
            JournalEntry entry = loadEntryFromFile(filePath, journal);
            if (!entry.filePath.isEmpty()) {
                entry.id = QDir(m_rootDir).relativeFilePath(filePath);
                entries.append(entry);
            }
        }
    }

    std::sort(entries.begin(), entries.end(), [](const JournalEntry &a, const JournalEntry &b) {
        if (a.dateTime != b.dateTime)
            return a.dateTime > b.dateTime;
        return a.entryNumber > b.entryNumber;
    });

    return entries;
}

JournalEntry Storage::loadEntryFromFile(const QString &filePath, const QString &journalName) const {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const QString content = QString::fromUtf8(file.readAll());
    JournalEntry entry = parseMarkdown(content, filePath, journalName);
    if (entry.journal.isEmpty() && !m_rootDir.isEmpty()) {
        const QString rel = QDir(m_rootDir).relativeFilePath(filePath);
        entry.journal = rel.section('/', 0, 0);
        entry.id = rel;
    }
    return entry;
}

JournalEntry Storage::parseMarkdown(const QString &content, const QString &filePath, const QString &journalName) {
    JournalEntry entry;
    entry.filePath = filePath;
    entry.journal = journalName;

    const QFileInfo fi(filePath);
    const QString fileName = fi.fileName();
    static const QRegularExpression conflictRe(
        "^(\\d{4})-(\\d{2})-(\\d{2})-(\\d+)\\.sync-conflict-([0-9]{8})-([0-9]{6})(?:-([^.]+))?\\.md$");
    static const QRegularExpression nameRe("^(\\d{4})-(\\d{2})-(\\d{2})-(\\d+)\\.md$");
    const auto conflictMatch = conflictRe.match(fileName);
    const auto nameMatch = nameRe.match(fileName);
    QDate fileDate;
    if (conflictMatch.hasMatch()) {
        fileDate = QDate(conflictMatch.captured(1).toInt(), conflictMatch.captured(2).toInt(), conflictMatch.captured(3).toInt());
        entry.entryNumber = conflictMatch.captured(4).toInt();
        entry.isSyncConflict = true;
        const QString d = conflictMatch.captured(5);
        const QString t = conflictMatch.captured(6);
        const QString dev = conflictMatch.captured(7);
        QString info = QString("%1-%2-%3 %4:%5")
                           .arg(d.mid(0, 4), d.mid(4, 2), d.mid(6, 2), t.mid(0, 2), t.mid(2, 2));
        if (!dev.isEmpty())
            info += " · " + dev.left(7);
        entry.conflictInfo = info;
    } else if (fileName.contains(".sync-conflict-")) {
        entry.isSyncConflict = true;
        entry.conflictInfo = QObject::tr("Sync conflict copy");
    } else if (nameMatch.hasMatch()) {
        fileDate = QDate(nameMatch.captured(1).toInt(), nameMatch.captured(2).toInt(), nameMatch.captured(3).toInt());
        entry.entryNumber = nameMatch.captured(4).toInt();
    }

    QString normalized = content;
    normalized.replace("\r\n", "\n");

    QString body = normalized;
    if (normalized.startsWith("---\n")) {
        const int endIdx = normalized.indexOf("\n---\n", 4);
        const int endAtEof = (endIdx < 0 && normalized.endsWith("\n---")) ? normalized.size() - 4 : endIdx;
        if (endAtEof >= 4) {
            const QString frontmatter = normalized.mid(4, endAtEof - 4);
            body = (endIdx >= 0) ? normalized.mid(endIdx + 5) : QString();
            if (body.startsWith('\n'))
                body.remove(0, 1);

            const QStringList lines = frontmatter.split('\n');
            QString activeListKey;
            for (const QString &rawLine : lines) {
                if (rawLine.trimmed().isEmpty())
                    continue;
                if (rawLine.startsWith("  - ") || rawLine.startsWith("- ")) {
                    const QString item = yamlUnquote(rawLine.trimmed().mid(2));
                    if (activeListKey == "tags")
                        mergeTags(entry.tags, {item});
                    else if (activeListKey == "assets" && !item.isEmpty())
                        entry.assets.append(item);
                    continue;
                }

                const int colon = rawLine.indexOf(':');
                if (colon <= 0)
                    continue;
                const QString key = rawLine.left(colon).trimmed();
                const QString val = rawLine.mid(colon + 1).trimmed();
                activeListKey.clear();

                if (val.isEmpty()) {
                    activeListKey = key;
                    continue;
                }

                if (key == "title") {
                    entry.title = yamlUnquote(val);
                } else if (key == "date") {
                    entry.dateTime = QDateTime::fromString(yamlUnquote(val), Qt::ISODate);
                } else if (key == "journal" && entry.journal.isEmpty()) {
                    entry.journal = yamlUnquote(val);
                } else if (key == "moon_phase") {
                    entry.moonPhase = yamlUnquote(val);
                } else if (key == "moon_emoji") {
                    entry.moonEmoji = yamlUnquote(val);
                } else if (key == "moon_illumination") {
                    entry.moonIllumination = val.toInt();
                } else if (key == "weather") {
                    entry.weather = yamlUnquote(val);
                } else if (key == "temperature_c") {
                    bool ok = false;
                    const double d = val.toDouble(&ok);
                    if (ok) entry.temperatureC = d;
                } else if (key == "weather_code") {
                    bool ok = false;
                    const int c = val.toInt(&ok);
                    if (ok) entry.weatherCode = c;
                } else if (key == "location") {
                    entry.location = yamlUnquote(val);
                } else if (key == "latitude") {
                    bool ok = false;
                    const double d = val.toDouble(&ok);
                    if (ok) entry.latitude = d;
                } else if (key == "longitude") {
                    bool ok = false;
                    const double d = val.toDouble(&ok);
                    if (ok) entry.longitude = d;
                } else if (key == "tags" && val.startsWith('[') && val.endsWith(']')) {
                    const QStringList items = val.mid(1, val.size() - 2).split(',', Qt::SkipEmptyParts);
                    for (const QString &t : items)
                        mergeTags(entry.tags, {yamlUnquote(t)});
                } else if (key == "assets" && val.startsWith('[') && val.endsWith(']')) {
                    const QStringList items = val.mid(1, val.size() - 2).split(',', Qt::SkipEmptyParts);
                    for (const QString &a : items) {
                        const QString clean = yamlUnquote(a);
                        if (!clean.isEmpty())
                            entry.assets.append(clean);
                    }
                }
            }
        }
    }

    entry.body = body;
    if (!entry.dateTime.isValid()) {
        if (fileDate.isValid())
            entry.dateTime = QDateTime(fileDate, QTime(12, 0));
        else if (fi.exists())
            entry.dateTime = fi.birthTime().isValid() ? fi.birthTime() : fi.lastModified();
        else
            entry.dateTime = QDateTime::currentDateTime();
    }

    const MoonInfo moon = MoonPhase::calculate(entry.dateTime);
    if (entry.moonPhase.isEmpty())
        entry.moonPhase = moon.phaseName;
    if (entry.moonEmoji.isEmpty())
        entry.moonEmoji = moon.emoji;
    if (entry.moonIllumination == 0 && moon.illumination > 0)
        entry.moonIllumination = moon.illumination;

    // Also discover any Assets/... links referenced directly in Markdown body.
    static const QRegularExpression assetRefRe(R"re((Assets/[^\s\)\]"'>]+))re");
    auto it = assetRefRe.globalMatch(entry.body);
    while (it.hasNext()) {
        const QString rel = it.next().captured(1);
        if (!entry.assets.contains(rel))
            entry.assets.append(rel);
    }

    mergeTags(entry.tags, extractBodyHashtags(entry.body));

    if (!filePath.isEmpty()) {
        const QDir entryDir = fi.dir();
        for (const QString &rel : entry.assets) {
            if (isImageExtension(rel)) {
                const QString abs = QDir::cleanPath(entryDir.filePath(rel));
                if (QFileInfo::exists(abs)) {
                    entry.thumbnailPath = abs;
                    break;
                }
            }
        }
    }

    if (entry.title.isEmpty())
        entry.title = deriveTitle(entry);

    return entry;
}

QString Storage::serializeEntry(const JournalEntry &entry) {
    QStringList yaml;
    yaml << "---";
    if (!entry.title.isEmpty())
        yaml << "title: " + yamlEscape(entry.title);
    yaml << "date: " + entry.dateTime.toString(Qt::ISODate);
    if (!entry.journal.isEmpty())
        yaml << "journal: " + yamlEscape(entry.journal);

    const MoonInfo moon = MoonPhase::calculate(entry.dateTime);
    yaml << "moon_phase: " + yamlEscape(entry.moonPhase.isEmpty() ? moon.phaseName : entry.moonPhase);
    yaml << "moon_emoji: " + yamlEscape(entry.moonEmoji.isEmpty() ? moon.emoji : entry.moonEmoji);
    yaml << "moon_illumination: " + QString::number(entry.moonPhase.isEmpty() ? moon.illumination : entry.moonIllumination);

    if (!entry.weather.isEmpty())
        yaml << "weather: " + yamlEscape(entry.weather);
    if (!std::isnan(entry.temperatureC))
        yaml << "temperature_c: " + QString::number(entry.temperatureC, 'f', 1);
    if (entry.weatherCode >= 0)
        yaml << "weather_code: " + QString::number(entry.weatherCode);

    if (!entry.location.isEmpty())
        yaml << "location: " + yamlEscape(entry.location);
    if (!std::isnan(entry.latitude) && !std::isnan(entry.longitude)) {
        yaml << "latitude: " + QString::number(entry.latitude, 'f', 5);
        yaml << "longitude: " + QString::number(entry.longitude, 'f', 5);
    }

    QStringList allTags = entry.tags;
    mergeTags(allTags, extractBodyHashtags(entry.body));
    if (!allTags.isEmpty()) {
        yaml << "tags:";
        for (const QString &tag : allTags)
            yaml << "  - " + yamlEscape(tag);
    }

    if (!entry.assets.isEmpty()) {
        yaml << "assets:";
        for (const QString &asset : entry.assets)
            yaml << "  - " + yamlEscape(asset);
    }

    yaml << "---";
    QString out = yaml.join('\n') + "\n\n" + entry.body;
    if (!out.endsWith('\n'))
        out += '\n';
    return out;
}

JournalEntry Storage::createEntry(const QString &journal, const QDateTime &dateTime,
                                  const QString &body, QString *error) const {
    const QString targetJournal = sanitizeJournalName(journal.isEmpty() ? QStringLiteral("Personal") : journal);
    if (!createJournal(targetJournal, error))
        return {};

    JournalEntry entry;
    entry.journal = targetJournal;
    entry.dateTime = dateTime.isValid() ? dateTime : QDateTime::currentDateTime();
    entry.entryNumber = nextEntryNumber(targetJournal, entry.dateTime.date());
    entry.filePath = entryFilePath(m_rootDir, targetJournal, entry.dateTime.date(), entry.entryNumber);
    entry.id = QDir(m_rootDir).relativeFilePath(entry.filePath);

    const MoonInfo moon = MoonPhase::calculate(entry.dateTime);
    entry.moonPhase = moon.phaseName;
    entry.moonEmoji = moon.emoji;
    entry.moonIllumination = moon.illumination;
    entry.body = body;
    entry.tags = extractBodyHashtags(body);
    entry.title = deriveTitle(entry);

    if (!saveEntry(entry, error))
        return {};
    return entry;
}

bool Storage::saveEntry(JournalEntry &entry, QString *error) const {
    if (entry.journal.isEmpty())
        entry.journal = QStringLiteral("Personal");
    if (!entry.dateTime.isValid())
        entry.dateTime = QDateTime::currentDateTime();

    const MoonInfo moon = MoonPhase::calculate(entry.dateTime);
    entry.moonPhase = moon.phaseName;
    entry.moonEmoji = moon.emoji;
    entry.moonIllumination = moon.illumination;
    mergeTags(entry.tags, extractBodyHashtags(entry.body));

    // Also keep inline Assets/... links discovered in the Markdown body synced into entry.assets.
    static const QRegularExpression saveAssetRefRe(R"re((Assets/[^\s\)\]"'>]+))re");
    auto assetIt = saveAssetRefRe.globalMatch(entry.body);
    while (assetIt.hasNext()) {
        const QString rel = assetIt.next().captured(1);
        if (!entry.assets.contains(rel))
            entry.assets.append(rel);
    }

    const QString oldPath = entry.filePath;
    const QFileInfo oldInfo(oldPath);
    const QDate targetDate = entry.dateTime.date();
    const QString expectedPrefix = targetDate.toString("yyyy-MM-dd-");

    bool needsRelocate = !entry.isSyncConflict && (oldPath.isEmpty() || !oldInfo.fileName().startsWith(expectedPrefix));
    if (!entry.isSyncConflict && !oldPath.isEmpty()) {
        const QString oldRel = QDir(m_rootDir).relativeFilePath(oldPath);
        if (oldRel.section('/', 0, 0) != entry.journal)
            needsRelocate = true;
    }

    if (needsRelocate) {
        entry.entryNumber = nextEntryNumber(entry.journal, targetDate);
        entry.filePath = entryFilePath(m_rootDir, entry.journal, targetDate, entry.entryNumber);

        // Move referenced assets if the entry relocated across month/journal directories.
        if (!oldPath.isEmpty() && !entry.assets.isEmpty()) {
            const QDir oldMonthDir = oldInfo.dir();
            const QString newAssetsDir = monthAssetsDir(m_rootDir, entry.journal, targetDate);
            if (oldMonthDir.absolutePath() != QFileInfo(entry.filePath).dir().absolutePath()) {
                QDir().mkpath(newAssetsDir);
                QStringList updatedAssets;
                for (const QString &rel : entry.assets) {
                    const QString src = QDir::cleanPath(oldMonthDir.filePath(rel));
                    if (QFileInfo::exists(src)) {
                        const QFileInfo assetFi(src);
                        const QString newName = uniqueAssetFileName(newAssetsDir, assetFi.completeBaseName(), assetFi.suffix());
                        const QString dst = newAssetsDir + "/" + newName;
                        if (QFile::rename(src, dst) || (QFile::copy(src, dst) && QFile::remove(src))) {
                            const QString newRel = "Assets/" + newName;
                            if (newRel != rel)
                                entry.body.replace(rel, newRel);
                            updatedAssets.append(newRel);
                        } else {
                            updatedAssets.append(rel);
                        }
                    } else {
                        updatedAssets.append(rel);
                    }
                }
                entry.assets = updatedAssets;
            }
        }
    }

    QDir().mkpath(QFileInfo(entry.filePath).absolutePath());
    const QByteArray payload = serializeEntry(entry).toUtf8();
    if (!writeAtomic(entry.filePath, payload, error))
        return false;

    if (!oldPath.isEmpty() && oldPath != entry.filePath && QFileInfo::exists(oldPath))
        QFile::remove(oldPath);

    entry.id = QDir(m_rootDir).relativeFilePath(entry.filePath);
    entry.thumbnailPath.clear();
    const QDir entryDir = QFileInfo(entry.filePath).dir();
    for (const QString &rel : entry.assets) {
        if (isImageExtension(rel)) {
            const QString abs = QDir::cleanPath(entryDir.filePath(rel));
            if (QFileInfo::exists(abs)) {
                entry.thumbnailPath = abs;
                break;
            }
        }
    }
    return true;
}

bool Storage::deleteEntry(const JournalEntry &entry, QString *error) const {
    if (entry.filePath.isEmpty())
        return false;
    if (!QFile::remove(entry.filePath)) {
        if (error) *error = QObject::tr("Could not remove entry file: %1").arg(entry.filePath);
        return false;
    }
    return true;
}

QString Storage::attachCompressedImage(JournalEntry &entry, const QString &sourcePath,
                                       int maxDimension, int jpegQuality, QString *error) const {
    QImageReader reader(sourcePath);
    reader.setAutoTransform(true);
    QImage image = reader.read();
    if (image.isNull()) {
        if (error) *error = QObject::tr("Could not read image: %1").arg(reader.errorString());
        return {};
    }
    return attachCompressedQImage(entry, image, QFileInfo(sourcePath).completeBaseName(), maxDimension, jpegQuality, error);
}

QString Storage::attachCompressedQImage(JournalEntry &entry, const QImage &inputImage, const QString &nameHint,
                                        int maxDimension, int jpegQuality, QString *error) const {
    if (inputImage.isNull()) {
        if (error) *error = QObject::tr("Clipboard image is empty or unreadable.");
        return {};
    }

    QImage image = inputImage;
    if (image.hasAlphaChannel()) {
        QImage rgb(image.size(), QImage::Format_RGB32);
        rgb.fill(Qt::white);
        QPainter p(&rgb);
        p.drawImage(0, 0, image);
        image = rgb;
    }

    if (maxDimension > 0 && (image.width() > maxDimension || image.height() > maxDimension)) {
        image = image.scaled(maxDimension, maxDimension, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }

    const QDate targetDate = entry.dateTime.isValid() ? entry.dateTime.date() : QDate::currentDate();
    const QString assetsDir = monthAssetsDir(m_rootDir, entry.journal, targetDate);
    if (!QDir().mkpath(assetsDir)) {
        if (error) *error = QObject::tr("Could not create Assets folder: %1").arg(assetsDir);
        return {};
    }

    const QString stamp = QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss");
    const QString base = stamp + "-" + sanitizeFileBase(nameHint);
    const QString fileName = uniqueAssetFileName(assetsDir, base, QStringLiteral("jpg"));
    const QString destPath = assetsDir + "/" + fileName;

    QSaveFile out(destPath);
    if (!out.open(QIODevice::WriteOnly)) {
        if (error) *error = out.errorString();
        return {};
    }
    if (!image.save(&out, "JPEG", std::clamp(jpegQuality, 30, 95))) {
        if (error) *error = QObject::tr("Failed to compress image.");
        return {};
    }
    if (!out.commit()) {
        if (error) *error = out.errorString();
        return {};
    }

    const QString rel = "Assets/" + fileName;
    if (!entry.assets.contains(rel))
        entry.assets.append(rel);
    if (entry.thumbnailPath.isEmpty())
        entry.thumbnailPath = destPath;
    return rel;
}

QString Storage::attachPdf(JournalEntry &entry, const QString &sourcePath, QString *error) const {
    if (!QFileInfo::exists(sourcePath)) {
        if (error) *error = QObject::tr("File does not exist: %1").arg(sourcePath);
        return {};
    }

    const QDate targetDate = entry.dateTime.isValid() ? entry.dateTime.date() : QDate::currentDate();
    const QString assetsDir = monthAssetsDir(m_rootDir, entry.journal, targetDate);
    if (!QDir().mkpath(assetsDir)) {
        if (error) *error = QObject::tr("Could not create Assets folder: %1").arg(assetsDir);
        return {};
    }

    const QString stamp = QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss");
    const QString base = stamp + "-" + sanitizeFileBase(QFileInfo(sourcePath).completeBaseName());
    const QString ext = QFileInfo(sourcePath).suffix().isEmpty() ? QStringLiteral("pdf") : QFileInfo(sourcePath).suffix().toLower();
    const QString fileName = uniqueAssetFileName(assetsDir, base, ext);
    const QString destPath = assetsDir + "/" + fileName;

    if (!QFile::copy(sourcePath, destPath)) {
        if (error) *error = QObject::tr("Could not copy file to %1").arg(destPath);
        return {};
    }

    const QString rel = "Assets/" + fileName;
    if (!entry.assets.contains(rel))
        entry.assets.append(rel);
    return rel;
}

bool Storage::removeAsset(JournalEntry &entry, const QString &relativeAssetPath,
                          bool deleteFile, QString *error) const {
    if (entry.filePath.isEmpty()) {
        if (error) *error = QObject::tr("Entry has no file path.");
        return false;
    }

    QString normalizedRel = QDir::fromNativeSeparators(relativeAssetPath.trimmed());
    if (normalizedRel.startsWith("./"))
        normalizedRel = normalizedRel.mid(2);
    normalizedRel = QDir::cleanPath(normalizedRel);

    if (!normalizedRel.startsWith("Assets/") || normalizedRel.contains("..")) {
        if (error) *error = QObject::tr("Invalid asset path: %1").arg(relativeAssetPath);
        return false;
    }

    const QDir entryDir = QFileInfo(entry.filePath).dir();
    const QString assetsDir = QDir::cleanPath(entryDir.filePath("Assets"));
    const QString absPath = QDir::cleanPath(entryDir.filePath(normalizedRel));
    if (!absPath.startsWith(assetsDir + "/")) {
        if (error) *error = QObject::tr("Invalid asset path: %1").arg(relativeAssetPath);
        return false;
    }

    // Remove matching references from entry.assets.
    QStringList remaining;
    for (const QString &a : entry.assets) {
        QString norm = QDir::fromNativeSeparators(a.trimmed());
        if (norm.startsWith("./"))
            norm = norm.mid(2);
        if (QDir::cleanPath(norm) != normalizedRel)
            remaining.append(a);
    }
    entry.assets = remaining;

    // Remove Markdown embeds/links referencing this asset (supports optional "./" prefix).
    const QString escapedRel = QRegularExpression::escape(normalizedRel);
    const QRegularExpression mdRefRe(
        QStringLiteral(R"re([ \t]*!?\[[^\]]*\]\((?:\./)?%1\)[ \t]*)re").arg(escapedRel));
    entry.body.replace(mdRefRe, QString());
    // Collapse runs of 3+ newlines left behind when removing a standalone image line.
    static const QRegularExpression extraBlankRe(QStringLiteral(R"re(\n{3,})re"));
    entry.body.replace(extraBlankRe, QStringLiteral("\n\n"));

    if (deleteFile && QFileInfo::exists(absPath)) {
        if (!QFile::remove(absPath)) {
            if (error) *error = QObject::tr("Could not delete asset file: %1").arg(absPath);
            return false;
        }
    }

    // Refresh thumbnail from remaining image assets.
    entry.thumbnailPath.clear();
    for (const QString &rel : entry.assets) {
        if (isImageExtension(rel)) {
            const QString candidate = QDir::cleanPath(entryDir.filePath(rel));
            if (QFileInfo::exists(candidate)) {
                entry.thumbnailPath = candidate;
                break;
            }
        }
    }
    return true;
}

bool Storage::hasSyncthingFolder() const {
    if (m_rootDir.isEmpty())
        return false;
    return QDir(m_rootDir + "/.stfolder").exists();
}

bool Storage::hasSyncthingIgnore() const {
    if (m_rootDir.isEmpty())
        return false;
    return QFileInfo::exists(m_rootDir + "/.stignore");
}

bool Storage::ensureSyncthingIgnore(QString *error) const {
    if (m_rootDir.isEmpty()) {
        if (error) *error = QObject::tr("Storage folder is not configured.");
        return false;
    }
    if (!QDir().mkpath(m_rootDir)) {
        if (error) *error = QObject::tr("Could not access storage folder: %1").arg(m_rootDir);
        return false;
    }

    const QString path = m_rootDir + "/.stignore";
    const QStringList recommendedRules{
        QStringLiteral("(?d).DS_Store"),
        QStringLiteral("(?d)Thumbs.db"),
        QStringLiteral("(?d)desktop.ini"),
        QStringLiteral("*.tmp"),
        QStringLiteral("*.part"),
        QStringLiteral(".myjournal_export_*.pdf"),
    };

    QString existing;
    QFile readFile(path);
    if (readFile.exists() && readFile.open(QIODevice::ReadOnly))
        existing = QString::fromUtf8(readFile.readAll());

    QStringList existingLines;
    for (const QString &line : existing.split('\n'))
        existingLines.append(line.trimmed());

    QStringList missing;
    for (const QString &rule : recommendedRules) {
        if (!existingLines.contains(rule))
            missing.append(rule);
    }

    if (existing.isEmpty()) {
        QString content = QStringLiteral("// VaultLog / MyJournal Syncthing ignore rules\n");
        content += recommendedRules.join('\n') + '\n';
        return writeAtomic(path, content.toUtf8(), error);
    }

    if (missing.isEmpty())
        return true;

    QString updated = existing;
    if (!updated.endsWith('\n'))
        updated += '\n';
    updated += QStringLiteral("\n// VaultLog / MyJournal Syncthing ignore rules\n");
    updated += missing.join('\n') + '\n';
    return writeAtomic(path, updated.toUtf8(), error);
}

bool Storage::promoteConflictToNewEntry(JournalEntry &entry, QString *error) const {
    if (!entry.isSyncConflict || entry.filePath.isEmpty())
        return false;

    const QString oldPath = entry.filePath;
    const QDate targetDate = entry.dateTime.isValid() ? entry.dateTime.date() : QDate::currentDate();
    entry.entryNumber = nextEntryNumber(entry.journal, targetDate);
    entry.filePath = entryFilePath(m_rootDir, entry.journal, targetDate, entry.entryNumber);
    entry.isSyncConflict = false;
    entry.conflictInfo.clear();

    if (!saveEntry(entry, error)) {
        entry.filePath = oldPath;
        entry.isSyncConflict = true;
        return false;
    }

    if (oldPath != entry.filePath && QFileInfo::exists(oldPath))
        QFile::remove(oldPath);
    return true;
}

StreakStats Storage::computeStreaks(const QList<JournalEntry> &entries, const QDate &today) {
    StreakStats stats;
    stats.totalEntries = entries.size();

    QSet<QDate> uniqueDates;
    for (const JournalEntry &e : entries) {
        if (e.dateTime.isValid())
            uniqueDates.insert(e.dateTime.date());
    }

    stats.activeDays = uniqueDates.size();
    stats.journaledToday = uniqueDates.contains(today);

    if (uniqueDates.isEmpty())
        return stats;

    QList<QDate> sorted = uniqueDates.values();
    std::sort(sorted.begin(), sorted.end());

    int longest = 1;
    int run = 1;
    for (int i = 1; i < sorted.size(); ++i) {
        if (sorted[i] == sorted[i - 1].addDays(1)) {
            ++run;
            longest = std::max(longest, run);
        } else {
            run = 1;
        }
    }
    stats.longestStreak = longest;

    QDate cursor = uniqueDates.contains(today) ? today
                 : uniqueDates.contains(today.addDays(-1)) ? today.addDays(-1)
                 : QDate();
    int current = 0;
    while (cursor.isValid() && uniqueDates.contains(cursor)) {
        ++current;
        cursor = cursor.addDays(-1);
    }
    stats.currentStreak = current;
    return stats;
}

QStringList Storage::extractBodyHashtags(const QString &body) {
    QStringList tags;
    QSet<QString> seen;
    static const QRegularExpression tagRe(R"re((?:^|\s)#([A-Za-z][A-Za-z0-9_-]{0,48}))re");
    auto it = tagRe.globalMatch(body);
    while (it.hasNext()) {
        const QString tag = it.next().captured(1);
        const QString lower = tag.toLower();
        if (!seen.contains(lower)) {
            seen.insert(lower);
            tags.append(tag);
        }
    }
    return tags;
}

QString Storage::deriveTitle(const JournalEntry &entry) {
    const QStringList lines = entry.body.split('\n');
    for (const QString &raw : lines) {
        QString line = raw.trimmed();
        if (line.isEmpty() || line.startsWith("!["))
            continue;
        if (line.startsWith('#') && line.contains(' ')) {
            line.remove(QRegularExpression("^#+\\s*"));
        }
        if (line.size() > 72)
            return line.left(69).trimmed() + "...";
        return line;
    }
    return entry.dateTime.isValid() ? entry.dateTime.toString("dddd, MMM d, yyyy") : QStringLiteral("Untitled Entry");
}

bool Storage::writeAtomic(const QString &path, const QByteArray &data, QString *error) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error) *error = file.errorString();
        return false;
    }
    if (file.write(data) != data.size()) {
        if (error) *error = file.errorString();
        return false;
    }
    if (!file.commit()) {
        if (error) *error = file.errorString();
        return false;
    }
    return true;
}

QString Storage::uniqueAssetFileName(const QString &assetsDir, const QString &baseName, const QString &ext) {
    QString candidate = QString("%1.%2").arg(baseName, ext);
    int counter = 2;
    while (QFileInfo::exists(assetsDir + "/" + candidate)) {
        candidate = QString("%1-%2.%3").arg(baseName).arg(counter++).arg(ext);
    }
    return candidate;
}
