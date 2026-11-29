#include "markdownpreview.h"

#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QRegularExpression>
#include <QUrl>

namespace {

QString resolveUrlForTarget(const QString &rawTarget, const QString &entryDirPath) {
    QString target = rawTarget.trimmed();
    if (target.startsWith('<') && target.endsWith('>') && target.size() >= 2)
        target = target.mid(1, target.size() - 2).trimmed();

    if (target.isEmpty())
        return {};

    // Already an explicit scheme (http:, https:, file:, mailto:, qrc:, data:)
    static const QRegularExpression schemeRe("^[a-zA-Z][a-zA-Z0-9+.-]*:");
    if (schemeRe.match(target).hasMatch())
        return target;

    if (!entryDirPath.isEmpty()) {
        QString cleanedRel = target;
        if (cleanedRel.startsWith("./"))
            cleanedRel = cleanedRel.mid(2);
        const QString abs = QDir::cleanPath(QDir(entryDirPath).filePath(cleanedRel));
        if (QFileInfo::exists(abs))
            return QUrl::fromLocalFile(abs).toString();
        // Also try percent-decoded local path
        const QString decoded = QUrl::fromPercentEncoding(cleanedRel.toUtf8());
        const QString absDecoded = QDir::cleanPath(QDir(entryDirPath).filePath(decoded));
        if (QFileInfo::exists(absDecoded))
            return QUrl::fromLocalFile(absDecoded).toString();
        return QUrl::fromLocalFile(abs).toString();
    }

    return target;
}

QString resolveLocalImagePath(const QString &rawTarget, const QString &entryDirPath) {
    QString target = rawTarget.trimmed();
    if (target.startsWith('<') && target.endsWith('>') && target.size() >= 2)
        target = target.mid(1, target.size() - 2).trimmed();

    if (target.startsWith("file://"))
        return QUrl(target).toLocalFile();

    static const QRegularExpression schemeRe("^[a-zA-Z][a-zA-Z0-9+.-]*:");
    if (schemeRe.match(target).hasMatch())
        return {};

    if (!entryDirPath.isEmpty()) {
        QString cleanedRel = target;
        if (cleanedRel.startsWith("./"))
            cleanedRel = cleanedRel.mid(2);
        const QString abs = QDir::cleanPath(QDir(entryDirPath).filePath(cleanedRel));
        if (QFileInfo::exists(abs))
            return abs;
        const QString decoded = QUrl::fromPercentEncoding(cleanedRel.toUtf8());
        const QString absDecoded = QDir::cleanPath(QDir(entryDirPath).filePath(decoded));
        if (QFileInfo::exists(absDecoded))
            return absDecoded;
        return abs;
    }

    return target;
}

QString buildImageTag(const QString &alt, const QString &rawTarget,
                      const QString &entryDirPath, int maxImageWidth) {
    const QString url = resolveUrlForTarget(rawTarget, entryDirPath);
    const QString localPath = resolveLocalImagePath(rawTarget, entryDirPath);

    QSize sz;
    if (!localPath.isEmpty() && QFileInfo::exists(localPath)) {
        QImageReader reader(localPath);
        reader.setAutoTransform(true);
        sz = reader.size();
    }

    QString attrs = QString("src=\"%1\" alt=\"%2\"")
                        .arg(url.toHtmlEscaped(), alt.toHtmlEscaped());
    if (sz.isValid() && sz.width() > 0 && sz.height() > 0) {
        int w = sz.width();
        int h = sz.height();
        if (maxImageWidth > 0 && w > maxImageWidth) {
            h = qMax(1, (h * maxImageWidth) / w);
            w = maxImageWidth;
        }
        attrs += QString(" width=\"%1\" height=\"%2\"").arg(w).arg(h);
    } else if (maxImageWidth > 0) {
        attrs += QString(" width=\"%1\"").arg(maxImageWidth);
    }

    return QString("<img %1/>").arg(attrs);
}

QString highlightHashtagsInHtmlText(const QString &escapedText, const QColor &accent) {
    static const QRegularExpression tagRe(R"re((^|[\s(])(#[A-Za-z0-9_/-]+))re");
    QString out;
    int offset = 0;
    auto it = tagRe.globalMatch(escapedText);
    while (it.hasNext()) {
        const auto m = it.next();
        out += escapedText.mid(offset, m.capturedStart(2) - offset);
        out += QString("<span style=\"color:%1; font-weight:600;\">%2</span>")
                   .arg(accent.name(), m.captured(2));
        offset = m.capturedEnd(2);
    }
    out += escapedText.mid(offset);
    return out;
}

QString formatPlainSegment(const QString &raw, const MarkdownPreviewTheme &theme) {
    // Allow inline <u>...</u> while escaping all other HTML characters cleanly.
    static const QRegularExpression uTagRe(R"re(<(/?)u>)re", QRegularExpression::CaseInsensitiveOption);
    QString out;
    int offset = 0;
    auto it = uTagRe.globalMatch(raw);
    while (it.hasNext()) {
        const auto m = it.next();
        const QString chunk = raw.mid(offset, m.capturedStart() - offset).toHtmlEscaped();
        out += highlightHashtagsInHtmlText(chunk, theme.accent);
        out += m.captured(1).isEmpty() ? QStringLiteral("<u>") : QStringLiteral("</u>");
        offset = m.capturedEnd();
    }
    out += highlightHashtagsInHtmlText(raw.mid(offset).toHtmlEscaped(), theme.accent);
    return out;
}

QString renderInlineMarkdown(const QString &text,
                             const QString &entryDirPath,
                             int maxImageWidth,
                             const MarkdownPreviewTheme &theme);

QString formatStyledText(const QString &text,
                         const QString &entryDirPath,
                         int maxImageWidth,
                         const MarkdownPreviewTheme &theme) {
    // Handle ***bolditalic***, **bold**, __bold__, ~~strike~~, *italic*, _italic_
    static const QRegularExpression styleRe(
        R"re(\*\*\*([^\n*]+?)\*\*\*|\*\*([^\n]+?)\*\*|__([^\n]+?)__|~~([^\n]+?)~~|\*([^\s*][^\n]*?[^\s*]|[^\s*])\*|(?<![A-Za-z0-9_])_([^\s_][^\n]*?[^\s_]|[^\s_])_(?![A-Za-z0-9_]))re");

    QString out;
    int offset = 0;
    auto it = styleRe.globalMatch(text);
    while (it.hasNext()) {
        const auto m = it.next();
        out += formatPlainSegment(text.mid(offset, m.capturedStart() - offset), theme);
        if (!m.captured(1).isEmpty()) {
            out += "<b><i>" + formatStyledText(m.captured(1), entryDirPath, maxImageWidth, theme) + "</i></b>";
        } else if (!m.captured(2).isEmpty()) {
            out += "<b>" + formatStyledText(m.captured(2), entryDirPath, maxImageWidth, theme) + "</b>";
        } else if (!m.captured(3).isEmpty()) {
            out += "<b>" + formatStyledText(m.captured(3), entryDirPath, maxImageWidth, theme) + "</b>";
        } else if (!m.captured(4).isEmpty()) {
            out += QString("<span style=\"text-decoration:line-through; color:%1;\">%2</span>")
                       .arg(theme.muted.name(),
                            formatStyledText(m.captured(4), entryDirPath, maxImageWidth, theme));
        } else if (!m.captured(5).isEmpty()) {
            out += "<i>" + formatStyledText(m.captured(5), entryDirPath, maxImageWidth, theme) + "</i>";
        } else if (!m.captured(6).isEmpty()) {
            out += "<i>" + formatStyledText(m.captured(6), entryDirPath, maxImageWidth, theme) + "</i>";
        }
        offset = m.capturedEnd();
    }
    out += formatPlainSegment(text.mid(offset), theme);
    return out;
}

QString renderInlineMarkdown(const QString &text,
                             const QString &entryDirPath,
                             int maxImageWidth,
                             const MarkdownPreviewTheme &theme) {
    // First-pass inline tokens that protect their interiors: code spans, images, links.
    static const QRegularExpression tokenRe(
        R"re(`([^`\n]+)`|!\[([^\]]*)\]\(([^)\n]+)\)|\[([^\]]+)\]\(([^)\n]+)\))re");

    QString out;
    int offset = 0;
    auto it = tokenRe.globalMatch(text);
    while (it.hasNext()) {
        const auto m = it.next();
        out += formatStyledText(text.mid(offset, m.capturedStart() - offset),
                                entryDirPath, maxImageWidth, theme);
        if (!m.captured(1).isNull() && m.captured(0).startsWith('`')) {
            out += QString("<code style=\"font-family:monospace; background-color:%1; color:%2; padding:1px 4px;\">&nbsp;%3&nbsp;</code>")
                       .arg(theme.surfaceElevated.name(),
                            theme.foreground.name(),
                            m.captured(1).toHtmlEscaped());
        } else if (m.captured(0).startsWith("![")) {
            out += buildImageTag(m.captured(2), m.captured(3), entryDirPath, maxImageWidth);
        } else {
            const QString label = formatStyledText(m.captured(4), entryDirPath, maxImageWidth, theme);
            const QString href = resolveUrlForTarget(m.captured(5), entryDirPath);
            out += QString("<a href=\"%1\" style=\"color:%2; text-decoration:underline;\">%3</a>")
                       .arg(href.toHtmlEscaped(), theme.accent.name(), label);
        }
        offset = m.capturedEnd();
    }
    out += formatStyledText(text.mid(offset), entryDirPath, maxImageWidth, theme);
    return out;
}

bool isHorizontalRule(const QString &trimmed) {
    static const QRegularExpression hrRe("^([-*_])(?:\\s*\\1){2,}$");
    return hrRe.match(trimmed).hasMatch();
}

} // namespace

QString MarkdownPreview::toHtml(const QString &markdown,
                                 const QString &entryDirPath,
                                 int maxImageWidth,
                                 const MarkdownPreviewTheme &theme) {
    QString normalized = markdown;
    normalized.replace("\r\n", "\n");
    normalized.replace('\r', '\n');
    const QStringList lines = normalized.split('\n');

    const QString unit = theme.usePointUnits ? QStringLiteral("pt") : QStringLiteral("px");
    const int baseSize = theme.usePointUnits ? 11 : 14;
    const int codeSize = theme.usePointUnits ? 9 : 12;

    QString html;
    html += QString("<div style=\"color:%1; font-size:%2%3;\">")
                .arg(theme.foreground.name())
                .arg(baseSize)
                .arg(unit);

    bool inCodeBlock = false;
    QStringList codeLines;
    QStringList paragraphLines;
    QStringList quoteLines;
    enum class ListKind { None, Unordered, Ordered };
    ListKind listKind = ListKind::None;
    bool hasRenderedBlock = false;

    auto flushParagraph = [&]() {
        if (paragraphLines.isEmpty())
            return;
        QStringList rendered;
        for (const QString &line : paragraphLines)
            rendered << renderInlineMarkdown(line, entryDirPath, maxImageWidth, theme);
        html += QString("<p style=\"margin-top:0px; margin-bottom:10px;\">%1</p>")
                    .arg(rendered.join(QStringLiteral("<br/>")));
        paragraphLines.clear();
        hasRenderedBlock = true;
    };

    auto flushQuote = [&]() {
        if (quoteLines.isEmpty())
            return;
        QStringList rendered;
        for (const QString &ql : quoteLines)
            rendered << renderInlineMarkdown(ql, entryDirPath, maxImageWidth, theme);
        html += QString(
            "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"8\" "
            "style=\"margin-top:4px; margin-bottom:12px;\">"
            "<tr>"
            "<td width=\"3\" bgcolor=\"%1\"></td>"
            "<td bgcolor=\"%2\" style=\"color:%3;\"><i>%4</i></td>"
            "</tr>"
            "</table>")
            .arg(theme.accent.name(),
                 theme.surfaceElevated.name(),
                 theme.foreground.name(),
                 rendered.join(QStringLiteral("<br/>")));
        quoteLines.clear();
        hasRenderedBlock = true;
    };

    auto closeList = [&]() {
        if (listKind == ListKind::Unordered)
            html += QStringLiteral("</ul>");
        else if (listKind == ListKind::Ordered)
            html += QStringLiteral("</ol>");
        if (listKind != ListKind::None) {
            listKind = ListKind::None;
            hasRenderedBlock = true;
        }
    };

    auto flushAllOpenBlocks = [&]() {
        flushParagraph();
        flushQuote();
        closeList();
    };

    static const QRegularExpression fenceRe("^\\s*(```+|~~~+)");
    static const QRegularExpression headingRe("^\\s*(#{1,6})\\s+(.+?)\\s*#*$");
    static const QRegularExpression quoteRe("^\\s*>\\s?(.*)$");
    static const QRegularExpression checkListRe("^\\s*[-*+]\\s+\\[([ xX])\\]\\s+(.*)$");
    static const QRegularExpression ulRe("^\\s*[-*+]\\s+(.*)$");
    static const QRegularExpression olRe("^\\s*\\d+\\.\\s+(.*)$");

    for (const QString &line : lines) {
        const QString trimmed = line.trimmed();

        if (inCodeBlock) {
            if (fenceRe.match(line).hasMatch()) {
                const QString codeText = codeLines.join('\n').toHtmlEscaped();
                html += QString(
                    "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"10\" "
                    "style=\"margin-top:4px; margin-bottom:12px;\">"
                    "<tr><td bgcolor=\"%1\"><pre style=\"margin:0; font-family:monospace; font-size:%2%3; color:%4;\">%5</pre></td></tr>"
                    "</table>")
                    .arg(theme.surfaceElevated.name())
                    .arg(codeSize)
                    .arg(unit, theme.foreground.name(), codeText);
                codeLines.clear();
                inCodeBlock = false;
                hasRenderedBlock = true;
            } else {
                codeLines.append(line);
            }
            continue;
        }

        if (fenceRe.match(line).hasMatch()) {
            flushAllOpenBlocks();
            inCodeBlock = true;
            codeLines.clear();
            continue;
        }

        if (trimmed.isEmpty()) {
            flushAllOpenBlocks();
            continue;
        }

        // Heading sections
        const auto hm = headingRe.match(line);
        if (hm.hasMatch()) {
            flushAllOpenBlocks();
            const int level = qBound(1, static_cast<int>(hm.captured(1).size()), 4);
            const QString inner = renderInlineMarkdown(hm.captured(2), entryDirPath, maxImageWidth, theme);

            if (hasRenderedBlock) {
                // Explicit vertical line return spacer before subsequent heading sections
                html += QString("<p style=\"margin-top:0; margin-bottom:0; font-size:%1%2;\">&nbsp;</p>")
                            .arg(theme.usePointUnits ? 6 : 8)
                            .arg(unit);
            }

            int fontSz = theme.usePointUnits ? 12 : 15;
            int marginTop = 10;
            if (level == 1) {
                fontSz = theme.usePointUnits ? 16 : 21;
                marginTop = hasRenderedBlock ? 12 : 2;
            } else if (level == 2) {
                fontSz = theme.usePointUnits ? 14 : 18;
                marginTop = hasRenderedBlock ? 10 : 2;
            } else if (level == 3) {
                fontSz = theme.usePointUnits ? 12 : 15;
                marginTop = hasRenderedBlock ? 8 : 2;
            }

            html += QString("<h%1 style=\"margin-top:%2px; margin-bottom:8px; font-size:%3%4; font-weight:bold; color:%5;\">%6</h%1>")
                        .arg(level)
                        .arg(marginTop)
                        .arg(fontSz)
                        .arg(unit, theme.foreground.name(), inner);
            hasRenderedBlock = true;
            continue;
        }

        // Horizontal rule
        if (isHorizontalRule(trimmed)) {
            flushAllOpenBlocks();
            html += QString("<hr style=\"margin-top:12px; margin-bottom:12px; color:%1;\"/>")
                        .arg(theme.border.name());
            hasRenderedBlock = true;
            continue;
        }

        // Blockquote
        const auto qm = quoteRe.match(line);
        if (qm.hasMatch()) {
            flushParagraph();
            closeList();
            quoteLines.append(qm.captured(1));
            continue;
        } else {
            flushQuote();
        }

        // Task checklist items (- [ ] / - [x])
        const auto cm = checkListRe.match(line);
        if (cm.hasMatch()) {
            flushParagraph();
            if (listKind != ListKind::Unordered) {
                closeList();
                html += QStringLiteral("<ul style=\"margin-top:4px; margin-bottom:10px; list-style-type:none; -qt-list-indent:0;\">");
                listKind = ListKind::Unordered;
            }
            const bool checked = cm.captured(1).compare("x", Qt::CaseInsensitive) == 0;
            const QString marker = checked
                ? QString("<span style=\"color:%1; font-weight:bold;\">&#9745;</span>").arg(theme.accent.name())
                : QString("<span style=\"color:%1;\">&#9744;</span>").arg(theme.muted.name());
            QString body = renderInlineMarkdown(cm.captured(2), entryDirPath, maxImageWidth, theme);
            if (checked)
                body = QString("<span style=\"color:%1; text-decoration:line-through;\">%2</span>").arg(theme.muted.name(), body);
            html += QString("<li style=\"margin-bottom:4px;\">%1 &nbsp;%2</li>").arg(marker, body);
            hasRenderedBlock = true;
            continue;
        }

        // Unordered list items
        const auto um = ulRe.match(line);
        if (um.hasMatch()) {
            flushParagraph();
            if (listKind != ListKind::Unordered) {
                closeList();
                html += QStringLiteral("<ul style=\"margin-top:4px; margin-bottom:10px;\">");
                listKind = ListKind::Unordered;
            }
            html += QString("<li style=\"margin-bottom:4px;\">%1</li>")
                        .arg(renderInlineMarkdown(um.captured(1), entryDirPath, maxImageWidth, theme));
            hasRenderedBlock = true;
            continue;
        }

        // Ordered list items
        const auto om = olRe.match(line);
        if (om.hasMatch()) {
            flushParagraph();
            if (listKind != ListKind::Ordered) {
                closeList();
                html += QStringLiteral("<ol style=\"margin-top:4px; margin-bottom:10px;\">");
                listKind = ListKind::Ordered;
            }
            html += QString("<li style=\"margin-bottom:4px;\">%1</li>")
                        .arg(renderInlineMarkdown(om.captured(1), entryDirPath, maxImageWidth, theme));
            hasRenderedBlock = true;
            continue;
        }

        // Regular paragraph line (keeps inline images and inline text together cleanly)
        closeList();
        paragraphLines.append(line);
    }

    if (inCodeBlock && !codeLines.isEmpty()) {
        const QString codeText = codeLines.join('\n').toHtmlEscaped();
        html += QString(
            "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"10\" "
            "style=\"margin-top:4px; margin-bottom:12px;\">"
            "<tr><td bgcolor=\"%1\"><pre style=\"margin:0; font-family:monospace; font-size:%2%3; color:%4;\">%5</pre></td></tr>"
            "</table>")
            .arg(theme.surfaceElevated.name())
            .arg(codeSize)
            .arg(unit, theme.foreground.name(), codeText);
        hasRenderedBlock = true;
    }

    flushAllOpenBlocks();
    html += QStringLiteral("</div>");
    return html;
}
