#pragma once

#include "journaltypes.h"

#include <QDate>
#include <QList>
#include <QString>
#include <QStringList>

class Storage {
public:
    explicit Storage(const QString &rootDir = {});

    QString rootDir() const { return m_rootDir; }
    void setRootDir(const QString &rootDir);

    QStringList listJournals() const;
    bool createJournal(const QString &name, QString *error = nullptr) const;
    bool createJournal(const QString &name, const QString &icon, QString *error = nullptr) const;
    bool renameJournal(const QString &oldName, const QString &newName, QString *error = nullptr) const;
    QString journalIcon(const QString &journal) const;
    bool setJournalIcon(const QString &journal, const QString &icon, QString *error = nullptr) const;
    bool ensureDefaultJournal() const;

    QList<JournalEntry> loadAllEntries(const QString &journalFilter = {}) const;
    JournalEntry loadEntryFromFile(const QString &filePath, const QString &journalName = {}) const;

    JournalEntry createEntry(const QString &journal, const QDateTime &dateTime = QDateTime::currentDateTime(),
                             const QString &body = {}, QString *error = nullptr) const;
    bool saveEntry(JournalEntry &entry, QString *error = nullptr) const;
    bool deleteEntry(const JournalEntry &entry, QString *error = nullptr) const;

    // Compresses an image (max dimension + JPEG quality) into <Journal>/<YYYY>/<MM>/Assets/
    // and returns the relative asset path (e.g. "Assets/20261128-120000-photo.jpg").
    QString attachCompressedImage(JournalEntry &entry, const QString &sourcePath,
                                  int maxDimension = 1920, int jpegQuality = 82,
                                  QString *error = nullptr) const;
    QString attachCompressedQImage(JournalEntry &entry, const QImage &image,
                                   const QString &nameHint = QStringLiteral("pasted-image"),
                                   int maxDimension = 1920, int jpegQuality = 82,
                                   QString *error = nullptr) const;

    // Copies a PDF into <Journal>/<YYYY>/<MM>/Assets/ and returns "Assets/<name>.pdf".
    QString attachPdf(JournalEntry &entry, const QString &sourcePath, QString *error = nullptr) const;

    // Removes an asset reference from the entry (frontmatter + Markdown body), refreshes thumbnail,
    // and deletes the file from <Journal>/<YYYY>/<MM>/Assets/ when deleteFile is true.
    bool removeAsset(JournalEntry &entry, const QString &relativeAssetPath,
                     bool deleteFile = true, QString *error = nullptr) const;

    // Syncthing helpers
    bool hasSyncthingFolder() const;
    bool hasSyncthingIgnore() const;
    bool ensureSyncthingIgnore(QString *error = nullptr) const;
    bool promoteConflictToNewEntry(JournalEntry &entry, QString *error = nullptr) const;

    static StreakStats computeStreaks(const QList<JournalEntry> &entries, const QDate &today = QDate::currentDate());
    static QStringList extractBodyHashtags(const QString &body);
    static QString deriveTitle(const JournalEntry &entry);
    static QString monthAssetsDir(const QString &rootDir, const QString &journal, const QDate &date);
    static QString entryFilePath(const QString &rootDir, const QString &journal, const QDate &date, int entryNumber);
    static QString sanitizeJournalName(const QString &name);

    static QString serializeEntry(const JournalEntry &entry);
    static JournalEntry parseMarkdown(const QString &content, const QString &filePath = {},
                                      const QString &journalName = {});

private:
    int nextEntryNumber(const QString &journal, const QDate &date) const;
    static bool writeAtomic(const QString &path, const QByteArray &data, QString *error);
    static QString uniqueAssetFileName(const QString &assetsDir, const QString &baseName, const QString &ext);

    QString m_rootDir;
};
