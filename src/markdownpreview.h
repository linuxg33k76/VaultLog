#pragma once

#include <QColor>
#include <QString>

class QTextDocument;

struct MarkdownPreviewTheme {
    QColor foreground = QColor("#eaeef5");
    QColor muted = QColor("#8c96a8");
    QColor accent = QColor("#f5c542");
    QColor surfaceElevated = QColor("#252834");
    QColor border = QColor("#2c3140");
    bool usePointUnits = false;
};

class MarkdownPreview {
public:
    static QString toHtml(const QString &markdown,
                          const QString &entryDirPath,
                          int maxImageWidth,
                          const MarkdownPreviewTheme &theme = {});

    static QString documentToMarkdown(const QTextDocument *doc,
                                      const QString &entryDirPath = {});
};
