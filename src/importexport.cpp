#include "importexport.h"
#include "moonphase.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QUuid>

namespace {

bool runCommand(const QString &exe, const QStringList &args, const QString &workingDir, QString *errOut) {
    QProcess proc;
    if (!workingDir.isEmpty())
        proc.setWorkingDirectory(workingDir);
    proc.start(exe, args);
    if (!proc.waitForFinished(120000)) {
        proc.kill();
        if (errOut) *errOut = QObject::tr("Command timed out: %1").arg(exe);
        return false;
    }
    if (proc.exitCode() != 0 || proc.exitStatus() != QProcess::NormalExit) {
        if (errOut) *errOut = QString::fromUtf8(proc.readAllStandardError()).trimmed();
        return false;
    }
    return true;
}

bool extractZip(const QString &zipPath, const QString &destDir, QString *error) {
    const QString unzip = QStandardPaths::findExecutable("unzip");
    if (!unzip.isEmpty()) {
        if (runCommand(unzip, {"-q", "-o", zipPath, "-d", destDir}, {}, error))
            return true;
    }
    const QString bsdtar = QStandardPaths::findExecutable("bsdtar");
    if (!bsdtar.isEmpty()) {
        if (runCommand(bsdtar, {"-xf", zipPath, "-C", destDir}, {}, error))
            return true;
    }
    if (error && error->isEmpty())
        *error = QObject::tr("Neither unzip nor bsdtar is available to extract %1").arg(zipPath);
    return false;
}

bool createZip(const QString &sourceDir, const QString &outputZip, QString *error) {
    const QFileInfo outInfo(outputZip);
    QDir().mkpath(outInfo.absolutePath());
    if (QFileInfo::exists(outputZip))
        QFile::remove(outputZip);

    const QString zipExe = QStandardPaths::findExecutable("zip");
    if (!zipExe.isEmpty()) {
        if (runCommand(zipExe, {"-r", "-q", outInfo.absoluteFilePath(), "."}, sourceDir, error))
            return true;
    }
    const QString bsdtar = QStandardPaths::findExecutable("bsdtar");
    if (!bsdtar.isEmpty()) {
        if (runCommand(bsdtar, {"-a", "-cf", outInfo.absoluteFilePath(), "."}, sourceDir, error))
            return true;
    }
    if (error && error->isEmpty())
        *error = QObject::tr("Neither zip nor bsdtar is available to create %1").arg(outputZip);
    return false;
}

QString fileMd5Hex(const QString &filePath) {
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    QCryptographicHash hash(QCryptographicHash::Md5);
    while (!f.atEnd())
        hash.addData(f.read(65536));
    return QString::fromLatin1(hash.result().toHex());
}

bool isImagePath(const QString &path) {
    const QString ext = QFileInfo(path).suffix().toLower();
    return ext == "jpg" || ext == "jpeg" || ext == "png" || ext == "webp" || ext == "gif" || ext == "heic";
}

QString resolveVaultAsset(const QString &rawLink, const QDir &noteDir, const QDir &vaultRoot,
                          const QHash<QString, QString> &byRelPath,
                          const QHash<QString, QString> &byFileName) {
    QString clean = rawLink.trimmed();
    const int pipe = clean.indexOf('|');
    if (pipe >= 0)
        clean = clean.left(pipe).trimmed();
    const int hash = clean.indexOf('#');
    if (hash >= 0)
        clean = clean.left(hash).trimmed();
    if (clean.isEmpty() || clean.startsWith("http://") || clean.startsWith("https://"))
        return {};

    const QString fromNote = QDir::cleanPath(noteDir.filePath(clean));
    if (QFileInfo::exists(fromNote) && QFileInfo(fromNote).isFile())
        return fromNote;

    const QString fromRoot = QDir::cleanPath(vaultRoot.filePath(clean));
    if (QFileInfo::exists(fromRoot) && QFileInfo(fromRoot).isFile())
        return fromRoot;

    if (byRelPath.contains(clean.toLower()))
        return byRelPath.value(clean.toLower());

    const QString base = QFileInfo(clean).fileName().toLower();
    if (byFileName.contains(base))
        return byFileName.value(base);

    return {};
}

QString findDayOneAssetFile(const QString &dirPath, const QString &md5, const QString &identifier,
                            const QString &extHint) {
    QDir dir(dirPath);
    if (!dir.exists())
        return {};

    QStringList candidates;
    if (!md5.isEmpty() && !extHint.isEmpty())
        candidates << (md5 + "." + extHint);
    if (!identifier.isEmpty() && !extHint.isEmpty())
        candidates << (identifier + "." + extHint);

    for (const QString &c : candidates) {
        if (QFileInfo::exists(dir.filePath(c)))
            return dir.filePath(c);
    }

    QDirIterator it(dirPath, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString f = it.next();
        const QString base = QFileInfo(f).completeBaseName();
        if ((!md5.isEmpty() && base.compare(md5, Qt::CaseInsensitive) == 0) ||
            (!identifier.isEmpty() && base.compare(identifier, Qt::CaseInsensitive) == 0)) {
            return f;
        }
    }
    return {};
}

bool shouldNotifyProgress(int done, int total) {
    if (total <= 0)
        return true;
    if (done <= 1 || done >= total)
        return true;
    const int step = total > 200 ? 10 : (total > 40 ? 5 : 1);
    return (done % step) == 0;
}

void reportProgress(const ImportExportProgress &progress, int done, int total, const QString &stage) {
    if (progress && shouldNotifyProgress(done, total))
        progress(done, total, stage);
}

} // namespace

ImportExportResult ImportExport::importObsidianVault(const Storage &storage,
                                                     const QString &vaultDir,
                                                     const QString &targetJournal,
                                                     const ImportExportProgress &progress) {
    ImportExportResult result;
    const QDir root(vaultDir);
    if (!root.exists()) {
        result.error = QObject::tr("Obsidian vault folder does not exist: %1").arg(vaultDir);
        return result;
    }

    const QString journal = Storage::sanitizeJournalName(targetJournal.isEmpty() ? QStringLiteral("Obsidian") : targetJournal);
    QString err;
    if (!storage.createJournal(journal, &err)) {
        result.error = err;
        return result;
    }

    // Index all non-markdown files across the vault so ![[wikilinks]] resolve regardless of attachment folder.
    QStringList markdownFiles;
    QHash<QString, QString> byRelPath;
    QHash<QString, QString> byFileName;

    reportProgress(progress, 0, 0, QObject::tr("Working... Scanning Obsidian vault..."));

    QDirIterator it(vaultDir, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString abs = it.next();
        const QString rel = root.relativeFilePath(abs);
        if (rel.startsWith(".obsidian/") || rel.startsWith(".git/") || rel.startsWith(".trash/"))
            continue;
        if (QFileInfo(abs).suffix().toLower() == "md") {
            markdownFiles.append(abs);
        } else {
            byRelPath.insert(rel.toLower(), abs);
            const QString fn = QFileInfo(abs).fileName().toLower();
            if (!byFileName.contains(fn))
                byFileName.insert(fn, abs);
        }
    }

    if (markdownFiles.isEmpty()) {
        result.error = QObject::tr("No Markdown files found in %1").arg(vaultDir);
        return result;
    }

    const int totalNotes = markdownFiles.size();
    int processedNotes = 0;
    for (const QString &mdPath : markdownFiles) {
        ++processedNotes;
        reportProgress(progress, processedNotes, totalNotes,
                       QObject::tr("Working... Importing Obsidian notes (%1 / %2)")
                           .arg(processedNotes).arg(totalNotes));
        QFile f(mdPath);
        if (!f.open(QIODevice::ReadOnly))
            continue;
        const QString raw = QString::fromUtf8(f.readAll());

        // Parse with Storage::parseMarkdown first, clearing filePath so Storage treats it as new.
        JournalEntry entry = Storage::parseMarkdown(raw, mdPath, journal);
        entry.filePath.clear();
        entry.id.clear();
        entry.journal = journal;
        entry.assets.clear();
        entry.thumbnailPath.clear();

        // Fallback date from filename YYYY-MM-DD if YAML lacked `date:`
        if (!raw.startsWith("---\n") || !raw.contains("\ndate:")) {
            static const QRegularExpression fnDateRe("^(\\d{4})-(\\d{2})-(\\d{2})");
            const auto dm = fnDateRe.match(QFileInfo(mdPath).completeBaseName());
            if (dm.hasMatch()) {
                const QDate d(dm.captured(1).toInt(), dm.captured(2).toInt(), dm.captured(3).toInt());
                if (d.isValid())
                    entry.dateTime = QDateTime(d, QTime(12, 0));
            }
        }

        if (entry.title.isEmpty() || entry.title == "Untitled Entry")
            entry.title = QFileInfo(mdPath).completeBaseName();

        const QDir noteDir = QFileInfo(mdPath).dir();

        // 1) Convert Obsidian ![[embed]] syntax
        QString body = entry.body;
        static const QRegularExpression wikiEmbedRe(R"re(!\[\[([^\]]+)\]\])re");
        QString rebuilt;
        int offset = 0;
        auto wm = wikiEmbedRe.globalMatch(body);
        while (wm.hasNext()) {
            const auto m = wm.next();
            rebuilt += body.mid(offset, m.capturedStart() - offset);
            const QString assetPath = resolveVaultAsset(m.captured(1), noteDir, root, byRelPath, byFileName);
            if (!assetPath.isEmpty()) {
                if (isImagePath(assetPath)) {
                    const QString rel = storage.attachCompressedImage(entry, assetPath);
                    if (!rel.isEmpty()) {
                        rebuilt += QString("![%1](%2)").arg(QFileInfo(assetPath).completeBaseName(), rel);
                        ++result.assetCount;
                    } else {
                        rebuilt += m.captured(0);
                    }
                } else if (QFileInfo(assetPath).suffix().toLower() == "pdf") {
                    const QString rel = storage.attachPdf(entry, assetPath);
                    if (!rel.isEmpty()) {
                        rebuilt += QString("[%1](%2)").arg(QFileInfo(assetPath).fileName(), rel);
                        ++result.assetCount;
                    } else {
                        rebuilt += m.captured(0);
                    }
                } else {
                    rebuilt += m.captured(0);
                }
            } else {
                rebuilt += m.captured(0);
            }
            offset = m.capturedEnd();
        }
        rebuilt += body.mid(offset);
        body = rebuilt;

        // 2) Convert standard Markdown local links ![alt](path) or [text](path.pdf)
        static const QRegularExpression mdLinkRe(R"re((!?)\[([^\]]*)\]\(([^\)]+)\))re");
        rebuilt.clear();
        offset = 0;
        auto lm = mdLinkRe.globalMatch(body);
        while (lm.hasNext()) {
            const auto m = lm.next();
            rebuilt += body.mid(offset, m.capturedStart() - offset);
            const QString bang = m.captured(1);
            const QString label = m.captured(2);
            const QString target = m.captured(3);
            const QString assetPath = resolveVaultAsset(target, noteDir, root, byRelPath, byFileName);
            if (!assetPath.isEmpty() && (!bang.isEmpty() || QFileInfo(assetPath).suffix().toLower() == "pdf")) {
                if (isImagePath(assetPath)) {
                    const QString rel = storage.attachCompressedImage(entry, assetPath);
                    if (!rel.isEmpty()) {
                        rebuilt += QString("![%1](%2)").arg(label, rel);
                        ++result.assetCount;
                    } else {
                        rebuilt += m.captured(0);
                    }
                } else if (QFileInfo(assetPath).suffix().toLower() == "pdf") {
                    const QString rel = storage.attachPdf(entry, assetPath);
                    if (!rel.isEmpty()) {
                        rebuilt += QString("[%1](%2)").arg(label.isEmpty() ? QFileInfo(assetPath).fileName() : label, rel);
                        ++result.assetCount;
                    } else {
                        rebuilt += m.captured(0);
                    }
                } else {
                    rebuilt += m.captured(0);
                }
            } else {
                rebuilt += m.captured(0);
            }
            offset = m.capturedEnd();
        }
        rebuilt += body.mid(offset);
        entry.body = rebuilt;

        if (storage.saveEntry(entry))
            ++result.entryCount;
    }

    result.ok = result.entryCount > 0;
    result.summary = QObject::tr("Imported %1 Obsidian notes and %2 assets into \"%3\".")
                         .arg(result.entryCount).arg(result.assetCount).arg(journal);
    return result;
}

ImportExportResult ImportExport::importDayOne(const Storage &storage,
                                              const QString &sourcePath,
                                              const QString &targetJournal,
                                              const ImportExportProgress &progress) {
    ImportExportResult result;
    const QFileInfo srcInfo(sourcePath);
    if (!srcInfo.exists()) {
        result.error = QObject::tr("DayOne import source does not exist: %1").arg(sourcePath);
        return result;
    }

    QTemporaryDir tempDir;
    QString jsonPath;
    QString baseDir;

    if (srcInfo.isFile() && srcInfo.suffix().toLower() == "zip") {
        reportProgress(progress, 0, 0, QObject::tr("Working... Extracting DayOne archive..."));
        QString err;
        if (!extractZip(sourcePath, tempDir.path(), &err)) {
            result.error = err;
            return result;
        }
        baseDir = tempDir.path();
    } else if (srcInfo.isFile() && srcInfo.suffix().toLower() == "json") {
        jsonPath = sourcePath;
        baseDir = srcInfo.absolutePath();
    } else if (srcInfo.isDir()) {
        baseDir = sourcePath;
    } else {
        result.error = QObject::tr("Select a DayOne .zip archive, folder, or Journal.json file.");
        return result;
    }

    QStringList jsonFiles;
    if (!jsonPath.isEmpty()) {
        jsonFiles << jsonPath;
    } else {
        QDirIterator it(baseDir, {"*.json"}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext())
            jsonFiles << it.next();
    }

    if (jsonFiles.isEmpty()) {
        result.error = QObject::tr("No DayOne JSON journal found in %1").arg(sourcePath);
        return result;
    }

    const QString defaultJournal = Storage::sanitizeJournalName(
        targetJournal.isEmpty() ? QStringLiteral("DayOne") : targetJournal);
    QString err;
    if (!storage.createJournal(defaultJournal, &err)) {
        result.error = err;
        return result;
    }

    for (const QString &jf : jsonFiles) {
        QFile file(jf);
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        const QJsonArray entriesArr = doc.object().value("entries").toArray();
        if (entriesArr.isEmpty())
            continue;

        const QString jsonParentDir = QFileInfo(jf).absolutePath();
        const QString photosDir = QDir(jsonParentDir).exists("photos") ? (jsonParentDir + "/photos") : (baseDir + "/photos");
        const QString pdfsDir = QDir(jsonParentDir).exists("pdfs") ? (jsonParentDir + "/pdfs") : (baseDir + "/pdfs");

        const int totalEntries = entriesArr.size();
        int processedEntries = 0;
        for (const QJsonValue &val : entriesArr) {
            ++processedEntries;
            reportProgress(progress, processedEntries, totalEntries,
                           QObject::tr("Working... Importing DayOne entries (%1 / %2)")
                               .arg(processedEntries).arg(totalEntries));
            const QJsonObject obj = val.toObject();
            JournalEntry entry;
            entry.journal = defaultJournal;
            entry.dateTime = QDateTime::fromString(obj.value("creationDate").toString(), Qt::ISODate).toLocalTime();
            if (!entry.dateTime.isValid())
                entry.dateTime = QDateTime::currentDateTime();

            QString text = obj.value("text").toString();
            // DayOne escapes certain markdown characters like \. or \-
            text.replace("\\.", ".");
            text.replace("\\-", "-");
            text.replace("\\!", "!");
            entry.body = text;

            // Tags
            for (const QJsonValue &tv : obj.value("tags").toArray()) {
                const QString tag = tv.toString().trimmed();
                if (!tag.isEmpty() && !entry.tags.contains(tag))
                    entry.tags.append(tag);
            }

            // Location
            if (obj.contains("location")) {
                const QJsonObject loc = obj.value("location").toObject();
                QStringList locParts;
                if (!loc.value("placeName").toString().isEmpty())
                    locParts << loc.value("placeName").toString();
                if (!loc.value("localityName").toString().isEmpty())
                    locParts << loc.value("localityName").toString();
                if (!loc.value("administrativeArea").toString().isEmpty())
                    locParts << loc.value("administrativeArea").toString();
                else if (!loc.value("country").toString().isEmpty())
                    locParts << loc.value("country").toString();
                locParts.removeDuplicates();
                entry.location = locParts.join(", ");
                if (loc.contains("latitude"))
                    entry.latitude = loc.value("latitude").toDouble();
                if (loc.contains("longitude"))
                    entry.longitude = loc.value("longitude").toDouble();
            }

            // Weather
            if (obj.contains("weather")) {
                const QJsonObject w = obj.value("weather").toObject();
                const QString cond = w.value("conditionsDescription").toString();
                if (w.contains("temperatureCelsius")) {
                    entry.temperatureC = w.value("temperatureCelsius").toDouble();
                    entry.weather = cond.isEmpty()
                                        ? QString("%1°C").arg(QString::number(entry.temperatureC, 'f', 1))
                                        : QString("%1, %2°C").arg(cond, QString::number(entry.temperatureC, 'f', 1));
                } else {
                    entry.weather = cond;
                }
                if (w.contains("weatherCode"))
                    entry.weatherCode = w.value("weatherCode").toInt(-1);
            }

            // Photos -> compress into Assets/ and rewrite dayone-moment:// links
            for (const QJsonValue &pv : obj.value("photos").toArray()) {
                const QJsonObject po = pv.toObject();
                const QString identifier = po.value("identifier").toString();
                const QString md5 = po.value("md5").toString();
                const QString type = po.value("type").toString("jpeg");
                const QString photoPath = findDayOneAssetFile(photosDir, md5, identifier, type);
                if (!photoPath.isEmpty()) {
                    const QString rel = storage.attachCompressedImage(entry, photoPath);
                    if (!rel.isEmpty()) {
                        ++result.assetCount;
                        const QString momentUrl = "dayone-moment://" + identifier;
                        if (entry.body.contains(momentUrl))
                            entry.body.replace(momentUrl, rel);
                        else
                            entry.body += QString("\n![](%1)\n").arg(rel);
                    }
                }
            }

            // PDFs -> copy into Assets/ and rewrite links
            for (const QJsonValue &pdfVal : obj.value("pdfAttachments").toArray()) {
                const QJsonObject po = pdfVal.toObject();
                const QString identifier = po.value("identifier").toString();
                const QString md5 = po.value("md5").toString();
                const QString pdfPath = findDayOneAssetFile(pdfsDir, md5, identifier, QStringLiteral("pdf"));
                if (!pdfPath.isEmpty()) {
                    const QString rel = storage.attachPdf(entry, pdfPath);
                    if (!rel.isEmpty()) {
                        ++result.assetCount;
                        const QString momentUrl = "dayone-moment://pdfAttachment/" + identifier;
                        if (entry.body.contains(momentUrl))
                            entry.body.replace(momentUrl, rel);
                        else
                            entry.body += QString("\n[%1](%2)\n").arg(QFileInfo(pdfPath).fileName(), rel);
                    }
                }
            }

            entry.title = Storage::deriveTitle(entry);
            if (storage.saveEntry(entry))
                ++result.entryCount;
        }
    }

    result.ok = result.entryCount > 0;
    if (!result.ok && result.error.isEmpty())
        result.error = QObject::tr("No entries were imported from %1").arg(sourcePath);
    result.summary = QObject::tr("Imported %1 DayOne entries and %2 assets into \"%3\".")
                         .arg(result.entryCount).arg(result.assetCount).arg(defaultJournal);
    return result;
}

ImportExportResult ImportExport::exportToDayOne(const QList<JournalEntry> &entries,
                                                const QString &outputZipPath,
                                                const ImportExportProgress &progress) {
    ImportExportResult result;
    if (entries.isEmpty()) {
        result.error = QObject::tr("No entries available to export.");
        return result;
    }

    QTemporaryDir staging;
    if (!staging.isValid()) {
        result.error = QObject::tr("Could not create temporary staging directory.");
        return result;
    }

    QDir stageDir(staging.path());
    stageDir.mkpath("photos");
    stageDir.mkpath("pdfs");

    QJsonArray jsonEntries;
    const int totalEntries = entries.size();
    int processedEntries = 0;
    for (const JournalEntry &e : entries) {
        ++processedEntries;
        reportProgress(progress, processedEntries, totalEntries,
                       QObject::tr("Working... Exporting DayOne archive (%1 / %2)")
                           .arg(processedEntries).arg(totalEntries));
        QJsonObject obj;
        const QString entryUuid = QUuid::createUuid().toString(QUuid::Id128).toUpper();
        const QDateTime utc = e.dateTime.toUTC();
        obj.insert("uuid", entryUuid);
        obj.insert("creationDate", utc.toString("yyyy-MM-ddTHH:mm:ssZ"));
        obj.insert("modifiedDate", utc.toString("yyyy-MM-ddTHH:mm:ssZ"));
        obj.insert("timeZone", QString::fromUtf8(e.dateTime.timeZone().id()));

        QString text = e.body;
        if (!e.title.isEmpty() && !text.startsWith("#"))
            text = "# " + e.title + "\n\n" + text;

        QJsonArray photosArr;
        QJsonArray pdfsArr;
        const QDir entryDir = QFileInfo(e.filePath).dir();

        int photoOrder = 0;
        for (const QString &rel : e.assets) {
            const QString abs = QDir::cleanPath(entryDir.filePath(rel));
            if (!QFileInfo::exists(abs))
                continue;

            const QString ext = QFileInfo(abs).suffix().toLower();
            const QString md5 = fileMd5Hex(abs);
            const QString assetUuid = QUuid::createUuid().toString(QUuid::Id128).toUpper();

            if (ext == "pdf") {
                const QString dst = stageDir.filePath("pdfs/" + md5 + ".pdf");
                if (!QFileInfo::exists(dst))
                    QFile::copy(abs, dst);

                QJsonObject pdfObj;
                pdfObj.insert("identifier", assetUuid);
                pdfObj.insert("md5", md5);
                pdfObj.insert("type", QStringLiteral("pdf"));
                pdfObj.insert("fileName", QFileInfo(abs).fileName());
                pdfsArr.append(pdfObj);

                text.replace(rel, "dayone-moment://pdfAttachment/" + assetUuid);
                ++result.assetCount;
            } else if (isImagePath(abs)) {
                const QString dayOneExt = (ext == "jpg") ? QStringLiteral("jpeg") : ext;
                const QString dst = stageDir.filePath("photos/" + md5 + "." + dayOneExt);
                if (!QFileInfo::exists(dst))
                    QFile::copy(abs, dst);

                QJsonObject photoObj;
                photoObj.insert("identifier", assetUuid);
                photoObj.insert("md5", md5);
                photoObj.insert("type", dayOneExt);
                photoObj.insert("orderInEntry", photoOrder++);
                photosArr.append(photoObj);

                text.replace(rel, "dayone-moment://" + assetUuid);
                ++result.assetCount;
            }
        }

        obj.insert("text", text);

        if (!e.tags.isEmpty()) {
            QJsonArray tagsArr;
            for (const QString &t : e.tags)
                tagsArr.append(t);
            obj.insert("tags", tagsArr);
        }

        if (!e.location.isEmpty() || (!std::isnan(e.latitude) && !std::isnan(e.longitude))) {
            QJsonObject locObj;
            if (!e.location.isEmpty())
                locObj.insert("placeName", e.location);
            if (!std::isnan(e.latitude) && !std::isnan(e.longitude)) {
                locObj.insert("latitude", e.latitude);
                locObj.insert("longitude", e.longitude);
            }
            obj.insert("location", locObj);
        }

        if (!e.weather.isEmpty() || !std::isnan(e.temperatureC)) {
            QJsonObject wObj;
            if (!e.weather.isEmpty())
                wObj.insert("conditionsDescription", e.weather);
            if (!std::isnan(e.temperatureC))
                wObj.insert("temperatureCelsius", e.temperatureC);
            if (e.weatherCode >= 0)
                wObj.insert("weatherCode", e.weatherCode);
            obj.insert("weather", wObj);
        }

        if (!photosArr.isEmpty())
            obj.insert("photos", photosArr);
        if (!pdfsArr.isEmpty())
            obj.insert("pdfAttachments", pdfsArr);

        jsonEntries.append(obj);
        ++result.entryCount;
    }

    QJsonObject root;
    QJsonObject meta;
    meta.insert("version", QStringLiteral("1.0"));
    root.insert("metadata", meta);
    root.insert("entries", jsonEntries);

    QSaveFile jsonOut(stageDir.filePath("Journal.json"));
    if (!jsonOut.open(QIODevice::WriteOnly)) {
        result.error = jsonOut.errorString();
        return result;
    }
    jsonOut.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!jsonOut.commit()) {
        result.error = jsonOut.errorString();
        return result;
    }

    QString zipErr;
    if (!createZip(staging.path(), outputZipPath, &zipErr)) {
        result.error = zipErr;
        return result;
    }

    result.ok = true;
    result.summary = QObject::tr("Exported %1 entries and %2 assets to %3")
                         .arg(result.entryCount).arg(result.assetCount).arg(QFileInfo(outputZipPath).fileName());
    return result;
}
