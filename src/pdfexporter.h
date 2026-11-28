#pragma once

#include "journaltypes.h"

#include <QDate>
#include <QList>
#include <QString>

class PdfExporter {
public:
    static QList<JournalEntry> filterEntries(const QList<JournalEntry> &allEntries,
                                             const QString &journalFilter,
                                             const QString &scopeMode,
                                             const QDate &fromDate,
                                             const QDate &toDate,
                                             const QString &startId,
                                             const QString &endId);

    static bool exportToPdf(const QList<JournalEntry> &entries,
                            const QString &outputPath,
                            const QString &documentTitle,
                            bool pageBreakPerEntry = false,
                            QString *error = nullptr);
};
