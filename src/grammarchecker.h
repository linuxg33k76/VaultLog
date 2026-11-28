#pragma once

#include <QList>
#include <QPair>
#include <QSet>
#include <QString>

struct GrammarIssue {
    int start = 0;
    int length = 0;
    QString ruleId;
    QString message;
    QString replacement;
    QString matchedText;
};

class GrammarChecker {
public:
    static QList<QPair<int, int>> markdownSkipSpans(const QString &line);
    static bool isInsideSkipSpan(int pos, int len, const QList<QPair<int, int>> &spans);

    static QList<GrammarIssue> checkLine(const QString &line, const QSet<QString> &ignoredRules = {});
    static QList<GrammarIssue> checkDocument(const QString &text, const QSet<QString> &ignoredRules = {});
};
