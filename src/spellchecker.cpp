#include "spellchecker.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>
#include <algorithm>
#include <hunspell/hunspell.hxx>

SpellChecker::SpellChecker(const QString &extraDictDir, QObject *parent)
    : QObject(parent),
      m_extraDictDir(extraDictDir) {
    rescanDictionaries();
    loadDictionary();
}

SpellChecker::~SpellChecker() = default;

void SpellChecker::setPersonalDictionaryPath(const QString &path) {
    if (path == m_personalDictPath)
        return;
    m_personalDictPath = path;
    loadPersonalDictionary();
    emit personalDictionaryChanged();
}

void SpellChecker::rescanDictionaries() {
    m_dicts.clear();
    QStringList searchDirs;
    if (!m_extraDictDir.isEmpty())
        searchDirs << m_extraDictDir;
    searchDirs << QDir::homePath() + "/.local/share/hunspell"
               << QStringLiteral("/usr/local/share/hunspell")
               << QStringLiteral("/usr/share/hunspell")
               << QStringLiteral("/usr/share/myspell")
               << QStringLiteral("/usr/share/myspell/dicts");

    QSet<QString> seenNames;
    for (const QString &dirPath : searchDirs) {
        QDir dir(dirPath);
        if (!dir.exists())
            continue;
        const QStringList dicFiles = dir.entryList({"*.dic"}, QDir::Files, QDir::Name);
        for (const QString &dic : dicFiles) {
            const QString base = QFileInfo(dic).completeBaseName();
            const QString affPath = dir.filePath(base + ".aff");
            if (QFileInfo::exists(affPath) && !seenNames.contains(base)) {
                seenNames.insert(base);
                m_dicts.append({base, affPath, dir.filePath(dic)});
            }
        }
    }
}

QStringList SpellChecker::availableDictionaries() const {
    QStringList names;
    for (const DictPair &d : m_dicts)
        names.append(d.name);
    return names;
}

bool SpellChecker::loadDictionary(const QString &name) {
    if (m_dicts.isEmpty()) {
        m_hunspell.reset();
        m_currentDict.clear();
        emit dictionaryChanged();
        return false;
    }

    int chosenIdx = -1;
    if (!name.isEmpty()) {
        for (int i = 0; i < m_dicts.size(); ++i) {
            if (m_dicts[i].name.compare(name, Qt::CaseInsensitive) == 0) {
                chosenIdx = i;
                break;
            }
        }
    }
    if (chosenIdx < 0) {
        for (const QString &pref : {QStringLiteral("en_US"), QStringLiteral("en-US"), QStringLiteral("en_GB")}) {
            for (int i = 0; i < m_dicts.size(); ++i) {
                if (m_dicts[i].name.compare(pref, Qt::CaseInsensitive) == 0) {
                    chosenIdx = i;
                    break;
                }
            }
            if (chosenIdx >= 0)
                break;
        }
    }
    if (chosenIdx < 0)
        chosenIdx = 0;

    const DictPair &pair = m_dicts[chosenIdx];
    m_hunspell = std::make_unique<Hunspell>(
        QFile::encodeName(pair.affPath).constData(),
        QFile::encodeName(pair.dicPath).constData());
    m_currentDict = pair.name;

    const std::string enc = m_hunspell->get_dict_encoding();
    m_utf8Dict = (QString::fromStdString(enc).compare("UTF-8", Qt::CaseInsensitive) == 0 || enc.empty());
    m_wordCache.clear();
    emit dictionaryChanged();
    return true;
}

bool SpellChecker::isCorrect(const QString &word) const {
    const QString trimmed = word.trimmed();
    if (trimmed.size() <= 1)
        return true;

    // Skip numbers, hex-like tokens, and short uppercase acronyms (e.g. PDF, API, USA).
    bool allDigitsOrUpper = true;
    bool hasDigit = false;
    for (const QChar &ch : trimmed) {
        if (ch.isDigit())
            hasDigit = true;
        if (!ch.isUpper() && !ch.isDigit())
            allDigitsOrUpper = false;
    }
    if (hasDigit || (allDigitsOrUpper && trimmed.size() <= 5))
        return true;

    const QString lower = trimmed.toLower();
    if (m_personalLookup.contains(trimmed) || m_personalLookup.contains(lower))
        return true;
    if (m_sessionIgnore.contains(trimmed) || m_sessionIgnore.contains(lower))
        return true;

    if (!m_hunspell)
        return true;

    const auto cached = m_wordCache.constFind(trimmed);
    if (cached != m_wordCache.constEnd())
        return cached.value();

    bool ok = m_hunspell->spell(encodeWord(trimmed).toStdString());
    if (!ok && trimmed.contains(QChar(0x2019))) {
        // Normalize smart apostrophes to ASCII apostrophe for contractions (don’t -> don't).
        QString ascii = trimmed;
        ascii.replace(QChar(0x2019), QLatin1Char('\''));
        ok = m_hunspell->spell(encodeWord(ascii).toStdString());
    }
    if (m_wordCache.size() > 8192)
        m_wordCache.clear();
    m_wordCache.insert(trimmed, ok);
    return ok;
}

QStringList SpellChecker::suggestions(const QString &word, int maxCount) const {
    if (!m_hunspell || word.trimmed().isEmpty())
        return {};

    QString normalized = word.trimmed();
    normalized.replace(QChar(0x2019), QLatin1Char('\''));
    const std::vector<std::string> raw = m_hunspell->suggest(encodeWord(normalized).toStdString());

    QStringList out;
    for (const std::string &s : raw) {
        const QString decoded = decodeWord(s);
        if (!decoded.isEmpty() && !out.contains(decoded))
            out.append(decoded);
        if (out.size() >= maxCount)
            break;
    }
    return out;
}

bool SpellChecker::addPersonalWord(const QString &word) {
    const QString clean = word.trimmed();
    if (clean.isEmpty())
        return false;
    if (m_personalLookup.contains(clean) || m_personalLookup.contains(clean.toLower()))
        return true;

    m_personalWordsList.append(clean);
    std::sort(m_personalWordsList.begin(), m_personalWordsList.end(),
              [](const QString &a, const QString &b) { return a.compare(b, Qt::CaseInsensitive) < 0; });
    m_personalLookup.insert(clean);
    m_personalLookup.insert(clean.toLower());
    const bool saved = savePersonalDictionary();
    m_wordCache.clear();
    emit personalDictionaryChanged();
    return saved;
}

bool SpellChecker::removePersonalWord(const QString &word) {
    const QString clean = word.trimmed();
    if (clean.isEmpty())
        return false;
    m_personalWordsList.removeAll(clean);
    m_personalLookup.clear();
    for (const QString &w : m_personalWordsList) {
        m_personalLookup.insert(w);
        m_personalLookup.insert(w.toLower());
    }
    const bool saved = savePersonalDictionary();
    m_wordCache.clear();
    emit personalDictionaryChanged();
    return saved;
}

void SpellChecker::clearPersonalDictionary() {
    m_personalWordsList.clear();
    m_personalLookup.clear();
    savePersonalDictionary();
    m_wordCache.clear();
    emit personalDictionaryChanged();
}

void SpellChecker::ignoreForSession(const QString &word) {
    const QString clean = word.trimmed();
    if (clean.isEmpty())
        return;
    m_sessionIgnore.insert(clean);
    m_sessionIgnore.insert(clean.toLower());
    m_wordCache.clear();
    emit personalDictionaryChanged();
}

void SpellChecker::downloadEnUsDictionary() {
    if (m_downloading)
        return;
    m_downloading = true;
    emit dictionaryChanged();

    const QString destDir = QDir::homePath() + "/.local/share/hunspell";
    QDir().mkpath(destDir);

    const QUrl affUrl("https://raw.githubusercontent.com/LibreOffice/dictionaries/master/en/en_US.aff");
    const QUrl dicUrl("https://raw.githubusercontent.com/LibreOffice/dictionaries/master/en/en_US.dic");

    QNetworkRequest affReq(affUrl);
    affReq.setHeader(QNetworkRequest::UserAgentHeader, "MyJournal/0.1");
    affReq.setTransferTimeout(15000);

    QNetworkReply *affReply = m_nam.get(affReq);
    connect(affReply, &QNetworkReply::finished, this, [this, affReply, dicUrl, destDir] {
        affReply->deleteLater();
        if (affReply->error() != QNetworkReply::NoError) {
            m_downloading = false;
            emit dictionaryChanged();
            emit downloadFinished(false, tr("Failed to download en_US.aff: %1").arg(affReply->errorString()));
            return;
        }
        const QByteArray affData = affReply->readAll();

        QNetworkRequest dicReq(dicUrl);
        dicReq.setHeader(QNetworkRequest::UserAgentHeader, "MyJournal/0.1");
        dicReq.setTransferTimeout(20000);
        QNetworkReply *dicReply = m_nam.get(dicReq);
        connect(dicReply, &QNetworkReply::finished, this, [this, dicReply, affData, destDir] {
            dicReply->deleteLater();
            m_downloading = false;
            if (dicReply->error() != QNetworkReply::NoError) {
                emit dictionaryChanged();
                emit downloadFinished(false, tr("Failed to download en_US.dic: %1").arg(dicReply->errorString()));
                return;
            }

            QSaveFile affOut(destDir + "/en_US.aff");
            QSaveFile dicOut(destDir + "/en_US.dic");
            if (!affOut.open(QIODevice::WriteOnly) || affOut.write(affData) != affData.size() || !affOut.commit()) {
                emit dictionaryChanged();
                emit downloadFinished(false, tr("Could not save en_US.aff to %1").arg(destDir));
                return;
            }
            const QByteArray dicData = dicReply->readAll();
            if (!dicOut.open(QIODevice::WriteOnly) || dicOut.write(dicData) != dicData.size() || !dicOut.commit()) {
                emit dictionaryChanged();
                emit downloadFinished(false, tr("Could not save en_US.dic to %1").arg(destDir));
                return;
            }

            rescanDictionaries();
            loadDictionary(QStringLiteral("en_US"));
            emit downloadFinished(true, tr("Downloaded en_US dictionary to %1").arg(destDir));
        });
    });
}

void SpellChecker::loadPersonalDictionary() {
    m_personalWordsList.clear();
    m_personalLookup.clear();
    if (m_personalDictPath.isEmpty())
        return;

    QFile file(m_personalDictPath);
    if (!file.open(QIODevice::ReadOnly))
        return;

    const QStringList lines = QString::fromUtf8(file.readAll()).split('\n', Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        const QString w = line.trimmed();
        if (!w.isEmpty() && !m_personalLookup.contains(w)) {
            m_personalWordsList.append(w);
            m_personalLookup.insert(w);
            m_personalLookup.insert(w.toLower());
        }
    }
    std::sort(m_personalWordsList.begin(), m_personalWordsList.end(),
              [](const QString &a, const QString &b) { return a.compare(b, Qt::CaseInsensitive) < 0; });
}

bool SpellChecker::savePersonalDictionary() const {
    if (m_personalDictPath.isEmpty())
        return false;
    QDir().mkpath(QFileInfo(m_personalDictPath).absolutePath());
    QSaveFile out(m_personalDictPath);
    if (!out.open(QIODevice::WriteOnly))
        return false;
    const QByteArray data = (m_personalWordsList.join('\n') + (m_personalWordsList.isEmpty() ? "" : "\n")).toUtf8();
    if (out.write(data) != data.size())
        return false;
    return out.commit();
}

QByteArray SpellChecker::encodeWord(const QString &word) const {
    return m_utf8Dict ? word.toUtf8() : word.toLatin1();
}

QString SpellChecker::decodeWord(const std::string &word) const {
    return m_utf8Dict ? QString::fromUtf8(word.data(), static_cast<int>(word.size()))
                      : QString::fromLatin1(word.data(), static_cast<int>(word.size()));
}
