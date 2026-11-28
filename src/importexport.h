#pragma once

#include "journaltypes.h"
#include "storage.h"

#include <QList>
#include <QString>
#include <QStringList>

struct ImportExportResult {
    bool ok = false;
    int entryCount = 0;
    int assetCount = 0;
    QString summary;
    QString error;
};

class ImportExport {
public:
    static ImportExportResult importObsidianVault(const Storage &storage,
                                                  const QString &vaultDir,
                                                  const QString &targetJournal);

    static ImportExportResult importDayOne(const Storage &storage,
                                           const QString &sourcePath,
                                           const QString &targetJournal);

    static ImportExportResult exportToDayOne(const QList<JournalEntry> &entries,
                                             const QString &outputZipPath);
};
