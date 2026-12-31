#include "grammarchecker.h"

#include <QRegularExpression>
#include <algorithm>

namespace {

bool startsWithVowelSound(const QString &rawWord) {
    const QString w = rawWord.toLower();
    if (w.isEmpty())
        return false;

    static const QStringList consonantSoundPrefixes = {
        "uni", "use", "usu", "ukulele", "euro", "eul", "eup", "one", "once", "ouija", "utensil", "uranium"
    };
    for (const QString &prefix : consonantSoundPrefixes) {
        if (w.startsWith(prefix))
            return false;
    }

    static const QStringList silentHWords = {
        "hour", "hours", "hourly", "honor", "honors", "honorable", "honour",
        "honest", "honestly", "honesty", "heir", "heirs", "heiress", "herb", "herbal"
    };
    if (silentHWords.contains(w))
        return true;

    const QChar first = w.at(0);
    return first == 'a' || first == 'e' || first == 'i' || first == 'o' || first == 'u';
}

bool isKnownAbbreviationBeforeDot(const QString &line, int dotIdx) {
    const QString prefix = line.left(dotIdx).toLower();
    static const QStringList abbrevs = {"mr", "mrs", "ms", "dr", "prof", "sr", "jr", "vs", "etc", "e.g", "i.e", "st"};
    for (const QString &ab : abbrevs) {
        if (prefix.endsWith(ab)) {
            const int before = prefix.size() - ab.size() - 1;
            if (before < 0 || !prefix.at(before).isLetter())
                return true;
        }
    }
    return false;
}

QString preserveInitialCase(const QString &sample, const QString &replacement) {
    if (!sample.isEmpty() && sample.at(0).isUpper() && !replacement.isEmpty()) {
        return replacement.at(0).toUpper() + replacement.mid(1);
    }
    return replacement;
}

} // namespace

QList<QPair<int, int>> GrammarChecker::markdownSkipSpans(const QString &line) {
    QList<QPair<int, int>> spans;

    auto addMatches = [&](const QRegularExpression &re, int group = 0) {
        auto it = re.globalMatch(line);
        while (it.hasNext()) {
            const auto m = it.next();
            if (m.capturedLength(group) > 0)
                spans.append({m.capturedStart(group), m.capturedLength(group)});
        }
    };

    // Inline code `...`
    static const QRegularExpression codeSpanRe(R"re(`[^`]+`)re");
    addMatches(codeSpanRe);
    // Markdown link/image targets ](target)
    static const QRegularExpression mdLinkRe(R"re(!?\[[^\]]*\]\(([^\)]+)\))re");
    addMatches(mdLinkRe, 1);
    // URLs
    static const QRegularExpression urlRe(R"re(https?://\S+)re");
    addMatches(urlRe);
    // Hashtags
    static const QRegularExpression hashTagRe(R"re((?:^|\s)(#[A-Za-z][A-Za-z0-9_-]*))re");
    addMatches(hashTagRe, 1);

    return spans;
}

bool GrammarChecker::isInsideSkipSpan(int pos, int len, const QList<QPair<int, int>> &spans) {
    const int end = pos + len;
    for (const auto &s : spans) {
        const int sEnd = s.first + s.second;
        if (pos < sEnd && end > s.first)
            return true;
    }
    return false;
}

QList<GrammarIssue> GrammarChecker::checkLine(const QString &line, const QSet<QString> &ignoredRules) {
    QList<GrammarIssue> issues;
    if (line.trimmed().isEmpty())
        return issues;

    const QList<QPair<int, int>> skip = markdownSkipSpans(line);

    auto addIssue = [&](int start, int length, const QString &ruleId,
                        const QString &message, const QString &replacement) {
        if (ignoredRules.contains(ruleId) || isInsideSkipSpan(start, length, skip))
            return;
        for (const GrammarIssue &existing : issues) {
            if (start < existing.start + existing.length && start + length > existing.start)
                return;
        }
        issues.append({start, length, ruleId, message, replacement, line.mid(start, length)});
    };

    // 1. Repeated consecutive words ("the the", "is is")
    {
        static const QRegularExpression repRe(R"re(\b([A-Za-z]+)\s+\1\b)re",
                                              QRegularExpression::CaseInsensitiveOption);
        auto it = repRe.globalMatch(line);
        while (it.hasNext()) {
            const auto m = it.next();
            const QString firstWord = m.captured(1);
            if (firstWord.compare("had", Qt::CaseInsensitive) == 0 ||
                firstWord.compare("that", Qt::CaseInsensitive) == 0)
                continue;
            addIssue(m.capturedStart(), m.capturedLength(),
                     QStringLiteral("repeated-word"),
                     QObject::tr("Repeated word \"%1\"").arg(firstWord),
                     firstWord);
        }
    }

    // 2. Modal + "of" ("could of" -> "could have")
    {
        static const QRegularExpression ofRe(R"re(\b(could|would|should|must|might)\s+of\b)re",
                                             QRegularExpression::CaseInsensitiveOption);
        auto it = ofRe.globalMatch(line);
        while (it.hasNext()) {
            const auto m = it.next();
            addIssue(m.capturedStart(), m.capturedLength(),
                     QStringLiteral("modal-of"),
                     QObject::tr("Use \"%1 have\" instead of \"%2\"").arg(m.captured(1), m.captured(0)),
                     m.captured(1) + QStringLiteral(" have"));
        }
    }

    // 3. Common confusable: "alot" -> "a lot"
    {
        static const QRegularExpression alotRe(R"re(\balot\b)re", QRegularExpression::CaseInsensitiveOption);
        auto it = alotRe.globalMatch(line);
        while (it.hasNext()) {
            const auto m = it.next();
            addIssue(m.capturedStart(), m.capturedLength(),
                     QStringLiteral("alot"),
                     QObject::tr("Did you mean \"a lot\"?"),
                     preserveInitialCase(m.captured(0), QStringLiteral("a lot")));
        }
    }

    // 4. Standalone lowercase "i" / "i'm" / "i've" / "i'll" / "i'd"
    {
        static const QRegularExpression lowerIRe(R"re((?:^|[\s(\["'])\b(i)(?:'(m|ve|ll|d))?\b)re");
        auto it = lowerIRe.globalMatch(line);
        while (it.hasNext()) {
            const auto m = it.next();
            const int iStart = m.capturedStart(1);
            const int fullLen = m.capturedLength(1) + (m.captured(2).isEmpty() ? 0 : 1 + m.capturedLength(2));
            const QString suffix = m.captured(2).isEmpty() ? QString() : ("'" + m.captured(2));
            addIssue(iStart, fullLen,
                     QStringLiteral("capitalize-i"),
                     QObject::tr("Capitalize the pronoun \"I\""),
                     QStringLiteral("I") + suffix);
        }
    }

    // 5. Article agreement: "a" vs "an"
    {
        static const QRegularExpression artRe(R"re(\b(a|an)\s+([A-Za-z]{2,})\b)re",
                                              QRegularExpression::CaseInsensitiveOption);
        auto it = artRe.globalMatch(line);
        while (it.hasNext()) {
            const auto m = it.next();
            const QString art = m.captured(1);
            const QString nextWord = m.captured(2);
            // Skip all-caps acronyms ("a FBI agent" vs "an FBI agent" depends on letter pronunciation).
            bool allUpper = true;
            for (const QChar &c : nextWord) {
                if (!c.isUpper()) { allUpper = false; break; }
            }
            if (allUpper)
                continue;

            const bool vowelSound = startsWithVowelSound(nextWord);
            if (art.compare("a", Qt::CaseInsensitive) == 0 && vowelSound) {
                addIssue(m.capturedStart(1), m.capturedLength(1),
                         QStringLiteral("article-a-an"),
                         QObject::tr("Use \"an\" before \"%1\"").arg(nextWord),
                         preserveInitialCase(art, QStringLiteral("an")));
            } else if (art.compare("an", Qt::CaseInsensitive) == 0 && !vowelSound) {
                addIssue(m.capturedStart(1), m.capturedLength(1),
                         QStringLiteral("article-a-an"),
                         QObject::tr("Use \"a\" before \"%1\"").arg(nextWord),
                         preserveInitialCase(art, QStringLiteral("a")));
            }
        }
    }

    // 6. Sentence capitalization after punctuation (. ! ?) and at paragraph start
    {
        // Strip leading markdown prefixes (# , > , - , * , 1. , - [ ] ) before checking start-of-line cap.
        static const QRegularExpression mdLeadRe(R"re(^\s*(?:#{1,6}\s+|>\s+|[-*+]\s+(?:\[[ xX]\]\s+)?|\d+\.\s+)?)re");
        const auto leadMatch = mdLeadRe.match(line);
        const int contentStart = leadMatch.capturedEnd();
        if (contentStart < line.size() && line.at(contentStart).isLower()) {
            // Only flag if line starts a sentence with a word >= 2 chars (or followed by space) and isn't a URL.
            static const QRegularExpression firstWordRe(R"re(^([a-z][A-Za-z']*))re");
            const auto fw = firstWordRe.match(line.mid(contentStart));
            if (fw.hasMatch() && !line.mid(contentStart).startsWith("http")) {
                const QString w = fw.captured(1);
                addIssue(contentStart, 1,
                         QStringLiteral("sentence-cap"),
                         QObject::tr("Capitalize the start of the sentence"),
                         w.at(0).toUpper());
            }
        }

        static const QRegularExpression afterPunctRe(R"re(([.!?])\s+([a-z]))re");
        auto it = afterPunctRe.globalMatch(line);
        while (it.hasNext()) {
            const auto m = it.next();
            if (m.captured(1) == "." && isKnownAbbreviationBeforeDot(line, m.capturedStart(1)))
                continue;
            // Avoid ellipsis "..."
            if (m.captured(1) == "." && m.capturedStart(1) >= 2 && line.mid(m.capturedStart(1) - 2, 3) == "...")
                continue;
            const int letterIdx = m.capturedStart(2);
            addIssue(letterIdx, 1,
                     QStringLiteral("sentence-cap"),
                     QObject::tr("Capitalize the first word of the sentence"),
                     m.captured(2).toUpper());
        }
    }

    // 7. Extra spaces between words
    {
        static const QRegularExpression dblSpaceRe(R"re(\S( {2,})\S)re");
        auto it = dblSpaceRe.globalMatch(line);
        while (it.hasNext()) {
            const auto m = it.next();
            addIssue(m.capturedStart(1), m.capturedLength(1),
                     QStringLiteral("double-space"),
                     QObject::tr("Multiple spaces between words"),
                     QStringLiteral(" "));
        }
    }

    // 8. Space before punctuation ("word ," or "word .")
    {
        static const QRegularExpression spacePunctRe(R"re(\w(\s+[,.;:!?])(?:\s|$))re");
        auto it = spacePunctRe.globalMatch(line);
        while (it.hasNext()) {
            const auto m = it.next();
            const QString trimmed = m.captured(1).trimmed();
            addIssue(m.capturedStart(1), m.capturedLength(1),
                     QStringLiteral("space-before-punct"),
                     QObject::tr("Remove extra space before \"%1\"").arg(trimmed),
                     trimmed);
        }
    }

    std::sort(issues.begin(), issues.end(), [](const GrammarIssue &a, const GrammarIssue &b) {
        return a.start < b.start;
    });
    return issues;
}

QList<GrammarIssue> GrammarChecker::checkDocument(const QString &text, const QSet<QString> &ignoredRules) {
    QList<GrammarIssue> all;
    const QStringList lines = text.split('\n');
    int offset = 0;
    bool inCodeFence = false;

    for (const QString &line : lines) {
        if (line.trimmed().startsWith("```")) {
            inCodeFence = !inCodeFence;
        } else if (!inCodeFence) {
            const QList<GrammarIssue> lineIssues = checkLine(line, ignoredRules);
            for (GrammarIssue gi : lineIssues) {
                gi.start += offset;
                all.append(gi);
            }
        }
        offset += line.size() + 1;
    }
    return all;
}
