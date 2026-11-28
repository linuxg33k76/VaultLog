#include "pdfexporter.h"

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
    doc.setDefaultStyleSheet(
        "body { font-family: sans-serif; font-size: 10.5pt; color: #1d2129; }"
        "h1.doc-title { font-size: 20pt; margin-bottom: 4pt; color: #111322; }"
        "p.doc-sub { font-size: 9.5pt; color: #5c6675; margin-bottom: 18pt; }"
        "div.entry-hdr { border-top: 1px solid #d5dbe5; padding-top: 12pt; margin-top: 14pt; }"
        "p.entry-date { font-size: 9pt; color: #4a5568; font-weight: bold; margin: 0; }"
        "h2.entry-title { font-size: 14pt; color: #111322; margin: 3pt 0 4pt 0; }"
        "p.entry-meta { font-size: 8.5pt; color: #647082; margin: 0 0 8pt 0; }"
        "p.entry-tags { font-size: 8.5pt; color: #2b82d9; margin: 4pt 0 8pt 0; }");

    QTextCursor cursor(&doc);

    // Document cover header
    const QString safeTitle = htmlEscape(documentTitle.isEmpty() ? QStringLiteral("MyJournal") : documentTitle);
    const QString dateSpan = QString("%1 — %2 (%3 entries)")
                                 .arg(entries.first().dateTime.toString("MMM d, yyyy"),
                                      entries.last().dateTime.toString("MMM d, yyyy"))
                                 .arg(entries.size());
    cursor.insertHtml(QString("<h1 class='doc-title'>%1</h1><p class='doc-sub'>%2</p>")
                          .arg(safeTitle, htmlEscape(dateSpan)));

    int imgCounter = 0;
    for (int idx = 0; idx < entries.size(); ++idx) {
        const JournalEntry &e = entries[idx];

        if (pageBreakPerEntry && idx > 0) {
            cursor.insertHtml("<div style='page-break-before: always;'></div>");
        }

        const QString dateLine = QString("%1  ·  %2")
                                     .arg(e.dateTime.toString("dddd, MMMM d, yyyy  HH:mm"), e.journal);

        QStringList metaParts;
        if (!e.moonPhase.isEmpty())
            metaParts << QString("%1 (%2%)").arg(e.moonPhase).arg(e.moonIllumination);
        if (!e.weather.isEmpty())
            metaParts << e.weather;
        if (!e.location.isEmpty())
            metaParts << e.location;

        QString headerHtml = QString("<div class='entry-hdr'><p class='entry-date'>%1</p><h2 class='entry-title'>%2</h2>")
                                 .arg(htmlEscape(dateLine), htmlEscape(e.title));
        if (!metaParts.isEmpty())
            headerHtml += QString("<p class='entry-meta'>%1</p>").arg(htmlEscape(metaParts.join("  ·  ")));
        if (!e.tags.isEmpty()) {
            QStringList hashTags;
            for (const QString &t : e.tags)
                hashTags << ("#" + t);
            headerHtml += QString("<p class='entry-tags'>%1</p>").arg(htmlEscape(hashTags.join("  ")));
        }
        headerHtml += "</div>";
        cursor.insertHtml(headerHtml);

        // Register entry image resources and render Markdown body into temporary doc.
        QString bodyMd = e.body;
        const QDir entryDir = QFileInfo(e.filePath).dir();
        static const QRegularExpression imgRe(R"re(!\[([^\]]*)\]\((Assets/[^\)]+)\))re");

        QTextDocument entryDoc;
        int offset = 0;
        QString rewrittenMd;
        auto it = imgRe.globalMatch(bodyMd);
        while (it.hasNext()) {
            const auto m = it.next();
            rewrittenMd += bodyMd.mid(offset, m.capturedStart() - offset);
            const QString rel = m.captured(2);
            const QString abs = QDir::cleanPath(entryDir.filePath(rel));
            QImageReader reader(abs);
            reader.setAutoTransform(true);
            QImage img = reader.read();
            if (!img.isNull()) {
                if (img.width() > 680)
                    img = img.scaledToWidth(680, Qt::SmoothTransformation);
                const QString resKey = QString("entryimg_%1.png").arg(++imgCounter);
                doc.addResource(QTextDocument::ImageResource, QUrl(resKey), img);
                rewrittenMd += QString("![%1](%2)").arg(m.captured(1), resKey);
            } else {
                rewrittenMd += m.captured(0);
            }
            offset = m.capturedEnd();
        }
        rewrittenMd += bodyMd.mid(offset);

        entryDoc.setMarkdown(rewrittenMd);
        QString entryHtml = entryDoc.toHtml();
        // Strip outer html/body wrapper when inserting into master cursor.
        const int bodyStart = entryHtml.indexOf("<body");
        const int bodyTagEnd = bodyStart >= 0 ? entryHtml.indexOf('>', bodyStart) : -1;
        const int bodyEnd = entryHtml.lastIndexOf("</body>");
        if (bodyTagEnd >= 0 && bodyEnd > bodyTagEnd)
            entryHtml = entryHtml.mid(bodyTagEnd + 1, bodyEnd - bodyTagEnd - 1);

        cursor.insertHtml(entryHtml + "<br/>");
    }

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
