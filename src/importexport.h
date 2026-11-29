#pragma once

#include "journaltypes.h"
#include "storage.h"

#include <QList>
#include <QString>
#include <QStringList>
#include <functional>

struct ImportExportResult {
    bool ok = false;
    int entryCount = 0;
    int assetCount = 0;
    QString summary;
    QString error;
};

using ImportExportProgress = std::function<void(int done, int total, const QString &stage)>;

class ImportExport {
public:
    static ImportExportResult importObsidianVault(const Storage &storage,
                                                  const QString &vaultDir,
                                                  const QString &targetJournal,
                                                  const ImportExportProgress &progress = {});

    static ImportExportResult importDayOne(const Storage &storage,
                                           const QString &sourcePath,
                                           const QString &targetJournal,
                                           const ImportExportProgress &progress = {});

    static ImportExportResult exportToDayOne(const QList<JournalEntry> &entries,
                                             const QString &outputZipPath,
                                             const ImportExportProgress &progress = {});
};
