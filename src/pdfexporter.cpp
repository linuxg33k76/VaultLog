#include "pdfexporter.h"
#include "markdownpreview.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QMarginsF>
#include <QPageLayout>
#include <QPageSize>
#include <QPdfWriter>
#include <QRegularExpression>
#include <QTemporaryFile>
#include <QTextCursor>
#include <QTextDocument>
#include <QUrl>
#include <algorithm>

namespace {

QString htmlEscape(const QString &s) {
    return s.toHtmlEscaped();
}

} // namespace

QList<JournalEntry> PdfExporter::filterEntries(const QList<JournalEntry> &allEntries,
                                             const QString &journalFilter,
                                             const QString &scopeMode,
                                             const QDate &fromDate,
                                             const QDate &toDate,
                                             const QString &startId,
                                             const QString &endId) {
    QList<JournalEntry> scoped;
    for (const JournalEntry &e : allEntries) {
        if (!journalFilter.isEmpty() && e.journal != journalFilter)
            continue;
        scoped.append(e);
    }

    // Sort chronologically (oldest -> newest) for book-like printing & stable file-range ordering.
    std::sort(scoped.begin(), scoped.end(), [](const JournalEntry &a, const JournalEntry &b) {
        if (a.dateTime != b.dateTime)
            return a.dateTime < b.dateTime;
        return a.id < b.id;
    });

    if (scopeMode == "date_range") {
        QList<JournalEntry> result;
        for (const JournalEntry &e : scoped) {
            const QDate d = e.dateTime.date();
            if (fromDate.isValid() && d < fromDate)
                continue;
            if (toDate.isValid() && d > toDate)
                continue;
            result.append(e);
        }
        return result;
    }

    if (scopeMode == "file_range") {
        if (startId.isEmpty() && endId.isEmpty())
            return scoped;

        int iStart = 0;
        int iEnd = scoped.size() - 1;
        for (int i = 0; i < scoped.size(); ++i) {
            if (!startId.isEmpty() && scoped[i].id == startId)
                iStart = i;
            if (!endId.isEmpty() && scoped[i].id == endId)
                iEnd = i;
        }
        if (iStart > iEnd)
            std::swap(iStart, iEnd);

        QList<JournalEntry> result;
        for (int i = std::max(0, iStart); i <= std::min(static_cast<int>(scoped.size()) - 1, iEnd); ++i)
            result.append(scoped[i]);
        return result;
    }

    return scoped;
}

bool PdfExporter::exportToPdf(const QList<JournalEntry> &entries,
                            const QString &outputPath,
                            const QString &documentTitle,
                            bool pageBreakPerEntry,
                            QString *error) {
    if (entries.isEmpty()) {
        if (error) *error = QObject::tr("No entries match the selected PDF export range.");
        return false;
    }
    if (outputPath.trimmed().isEmpty()) {
        if (error) *error = QObject::tr("Output PDF path is empty.");
        return false;
    }

    const QFileInfo outInfo(outputPath);
    QDir().mkpath(outInfo.absolutePath());

    QTemporaryFile tempPdf(outInfo.absolutePath() + "/.myjournal_export_XXXXXX.pdf");
    tempPdf.setAutoRemove(false);
    if (!tempPdf.open()) {
        if (error) *error = tempPdf.errorString();
        return false;
    }
    const QString tempPath = tempPdf.fileName();
    tempPdf.close();

    QPdfWriter writer(tempPath);
    writer.setPageSize(QPageSize(QPageSize::Letter));
    writer.setPageMargins(QMarginsF(16, 16, 16, 16), QPageLayout::Millimeter);
    writer.setResolution(150);
    writer.setTitle(documentTitle.isEmpty() ? QStringLiteral("MyJournal Export") : documentTitle);
    writer.setCreator(QStringLiteral("MyJournal"));

    QTextDocument doc;
    MarkdownPreviewTheme printTheme;
    printTheme.foreground = QColor("#1d2129");
    printTheme.muted = QColor("#5c6675");
    printTheme.accent = QColor("#2b82d9");
    printTheme.surfaceElevated = QColor("#f4f6f9");
    printTheme.border = QColor("#d5dbe5");
    printTheme.usePointUnits = true;

    const QString safeTitle = htmlEscape(documentTitle.isEmpty() ? QStringLiteral("MyJournal") : documentTitle);
    const QString entryCountLabel = entries.size() == 1
                                        ? QObject::tr("1 entry")
                                        : QObject::tr("%1 entries").arg(entries.size());
    const QString dateSpan = QString("%1 — %2 (%3)")
                                 .arg(entries.first().dateTime.toString("MMM d, yyyy"),
                                      entries.last().dateTime.toString("MMM d, yyyy"),
                                      entryCountLabel);

    QString html;
    html += "<!DOCTYPE html><html><head><meta charset=\"utf-8\"/><style>"
            "body { font-family: sans-serif; font-size: 10.5pt; color: #1d2129; }"
            "h1.doc-title { font-size: 20pt; margin: 0 0 4pt 0; color: #111322; }"
            "p.doc-sub { font-size: 9.5pt; color: #5c6675; margin: 0 0 16pt 0; }"
            "div.entry-hdr { border-top: 1px solid #d5dbe5; padding-top: 12pt; margin-top: 10pt; }"
            "p.entry-date { font-size: 9pt; color: #4a5568; font-weight: bold; margin: 0 0 2pt 0; }"
            "h2.entry-title { font-size: 14pt; color: #111322; margin: 2pt 0 4pt 0; }"
            "p.entry-meta { font-size: 8.5pt; color: #647082; margin: 0 0 3pt 0; }"
            "p.entry-tags { font-size: 8.5pt; color: #2b82d9; margin: 2pt 0 0 0; }"
            "p.entry-gap { margin: 0; font-size: 8pt; line-height: 100%; }"
            "div.entry-body { margin-top: 0; margin-bottom: 14pt; }"
            "</style></head><body>";

    html += QString("<h1 class='doc-title'>%1</h1><p class='doc-sub'>%2</p><hr style='color:#d5dbe5;'/>")
                .arg(safeTitle, htmlEscape(dateSpan));

    for (int idx = 0; idx < entries.size(); ++idx) {
        const JournalEntry &e = entries[idx];

        if (pageBreakPerEntry && idx > 0)
            html += QStringLiteral("<div style='page-break-before: always;'></div>");
        else if (idx > 0)
            html += QStringLiteral("<hr style='color:#d5dbe5;'/><p class='entry-gap'>&nbsp;</p>");

        const QString dateLine = QString("%1  ·  %2")
                                     .arg(e.dateTime.toString("dddd, MMMM d, yyyy  HH:mm"), e.journal);

        QStringList metaParts;
        if (!e.moonPhase.isEmpty())
            metaParts << QString("%1 (%2%)").arg(e.moonPhase).arg(e.moonIllumination);
        if (!e.weather.isEmpty())
            metaParts << e.weather;
        if (!e.location.isEmpty())
            metaParts << e.location;

        html += QString("<div class='entry-hdr'><p class='entry-date'>%1</p><h2 class='entry-title'>%2</h2>")
                    .arg(htmlEscape(dateLine), htmlEscape(e.title));
        if (!metaParts.isEmpty())
            html += QString("<p class='entry-meta'>%1</p>").arg(htmlEscape(metaParts.join("  ·  ")));
        if (!e.tags.isEmpty()) {
            QStringList hashTags;
            for (const QString &t : e.tags)
                hashTags << ("#" + t);
            html += QString("<p class='entry-tags'>%1</p>").arg(htmlEscape(hashTags.join("  ")));
        }
        // Explicit newline gap separating entry information from the entry body.
        html += QStringLiteral("</div><p class='entry-gap'>&nbsp;</p>");

        const QString entryDirPath = e.filePath.isEmpty() ? QString() : QFileInfo(e.filePath).dir().absolutePath();
        const QString bodyHtml = MarkdownPreview::toHtml(e.body, entryDirPath, 540, printTheme);
        html += QString("<div class='entry-body'>%1</div>").arg(bodyHtml);
    }

    html += QStringLiteral("</body></html>");
    doc.setHtml(html);

    doc.print(&writer);

    if (QFileInfo::exists(outputPath) && !QFile::remove(outputPath)) {
        QFile::remove(tempPath);
        if (error) *error = QObject::tr("Could not overwrite %1").arg(outputPath);
        return false;
    }
    if (!QFile::rename(tempPath, outputPath)) {
        QFile::remove(tempPath);
        if (error) *error = QObject::tr("Could not save PDF to %1").arg(outputPath);
        return false;
    }

    return true;
}
