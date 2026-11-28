#include "journalhighlighter.h"

#include <QColor>
#include <QRegularExpression>
#include <QTextCharFormat>

namespace {

bool isWordAcceptable(const QString &word, const SpellChecker &checker) {
    if (checker.isCorrect(word))
        return true;
    if (word.contains('-')) {
        const QStringList parts = word.split('-', Qt::SkipEmptyParts);
        if (parts.size() > 1) {
            bool allOk = true;
            for (const QString &p : parts) {
                if (!checker.isCorrect(p)) {
                    allOk = false;
                    break;
                }
            }
            if (allOk)
                return true;
        }
    }
    return false;
}

} // namespace

JournalHighlighter::JournalHighlighter(SpellChecker *spellChecker, QTextDocument *parent)
    : QSyntaxHighlighter(parent),
      m_spellChecker(spellChecker) {}

void JournalHighlighter::setSpellEnabled(bool enabled) {
    if (m_spellEnabled == enabled)
        return;
    m_spellEnabled = enabled;
    rehighlight();
}

void JournalHighlighter::setGrammarEnabled(bool enabled) {
    if (m_grammarEnabled == enabled)
        return;
    m_grammarEnabled = enabled;
    rehighlight();
}

void JournalHighlighter::setIgnoredGrammarRules(const QSet<QString> &rules) {
    m_ignoredRules = rules;
    rehighlight();
}

QList<SpellIssue> JournalHighlighter::checkSpellingInLine(const QString &line, const SpellChecker &checker,
                                                          bool includeSuggestions) {
    QList<SpellIssue> issues;
    if (!checker.hasDictionary() || line.trimmed().isEmpty())
        return issues;

    const QList<QPair<int, int>> skip = GrammarChecker::markdownSkipSpans(line);
    static const QRegularExpression wordRe(R"re(\b([A-Za-z][A-Za-z'\x{2019}-]*[A-Za-z]|[A-Za-z]+)\b)re");
    auto it = wordRe.globalMatch(line);
    while (it.hasNext()) {
        const auto m = it.next();
        const int start = m.capturedStart(1);
        const int len = m.capturedLength(1);
        const QString word = m.captured(1);
        if (GrammarChecker::isInsideSkipSpan(start, len, skip))
            continue;
        if (!isWordAcceptable(word, checker)) {
            SpellIssue issue;
            issue.start = start;
            issue.length = len;
            issue.word = word;
            if (includeSuggestions)
                issue.suggestions = checker.suggestions(word, 5);
            issues.append(issue);
        }
    }
    return issues;
}

QList<SpellIssue> JournalHighlighter::checkSpellingInDocument(const QString &text, const SpellChecker &checker,
                                                              bool includeSuggestions) {
    QList<SpellIssue> all;
    if (!checker.hasDictionary())
        return all;

    const QStringList lines = text.split('\n');
    int offset = 0;
    bool inCodeFence = false;
    for (const QString &line : lines) {
        if (line.trimmed().startsWith("```")) {
            inCodeFence = !inCodeFence;
        } else if (!inCodeFence) {
            const QList<SpellIssue> lineIssues = checkSpellingInLine(line, checker, includeSuggestions);
            for (SpellIssue si : lineIssues) {
                si.start += offset;
                all.append(si);
            }
        }
        offset += line.size() + 1;
    }
    return all;
}

void JournalHighlighter::highlightBlock(const QString &text) {
    const bool prevInFence = (previousBlockState() == 1);
    if (text.trimmed().startsWith("```")) {
        setCurrentBlockState(prevInFence ? 0 : 1);
        return;
    }
    setCurrentBlockState(prevInFence ? 1 : 0);
    if (prevInFence)
        return;

    if (m_grammarEnabled) {
        QTextCharFormat grammarFmt;
        grammarFmt.setUnderlineStyle(QTextCharFormat::WaveUnderline);
        grammarFmt.setUnderlineColor(QColor("#f0a848"));

        const QList<GrammarIssue> gIssues = GrammarChecker::checkLine(text, m_ignoredRules);
        for (const GrammarIssue &gi : gIssues)
            setFormat(gi.start, gi.length, grammarFmt);
    }

    if (m_spellEnabled && m_spellChecker && m_spellChecker->hasDictionary()) {
        QTextCharFormat spellFmt;
        spellFmt.setUnderlineStyle(QTextCharFormat::SpellCheckUnderline);
        spellFmt.setUnderlineColor(QColor("#ff6b6b"));

        const QList<SpellIssue> sIssues = checkSpellingInLine(text, *m_spellChecker, false);
        for (const SpellIssue &si : sIssues)
            setFormat(si.start, si.length, spellFmt);
    }
}
