#pragma once

#include "grammarchecker.h"
#include "spellchecker.h"

#include <QList>
#include <QSet>
#include <QString>
#include <QSyntaxHighlighter>

struct SpellIssue {
    int start = 0;
    int length = 0;
    QString word;
    QStringList suggestions;
};

class JournalHighlighter : public QSyntaxHighlighter {
    Q_OBJECT
public:
    explicit JournalHighlighter(SpellChecker *spellChecker, QTextDocument *parent = nullptr);

    void setSpellEnabled(bool enabled);
    void setGrammarEnabled(bool enabled);
    void setIgnoredGrammarRules(const QSet<QString> &rules);

    static QList<SpellIssue> checkSpellingInLine(const QString &line, const SpellChecker &checker,
                                                 bool includeSuggestions = false);
    static QList<SpellIssue> checkSpellingInDocument(const QString &text, const SpellChecker &checker,
                                                     bool includeSuggestions = false);

protected:
    void highlightBlock(const QString &text) override;

private:
    SpellChecker *m_spellChecker = nullptr;
    bool m_spellEnabled = true;
    bool m_grammarEnabled = true;
    QSet<QString> m_ignoredRules;
};
