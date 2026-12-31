#pragma once

#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <memory>

class Hunspell;

class SpellChecker : public QObject {
    Q_OBJECT
public:
    explicit SpellChecker(const QString &extraDictDir = {}, QObject *parent = nullptr);
    ~SpellChecker() override;

    void setPersonalDictionaryPath(const QString &path);
    QString personalDictionaryPath() const { return m_personalDictPath; }

    QStringList availableDictionaries() const;
    QString currentDictionary() const { return m_currentDict; }
    bool hasDictionary() const { return m_hunspell != nullptr; }
    bool downloading() const { return m_downloading; }

    bool loadDictionary(const QString &name = {});
    void rescanDictionaries();

    bool isCorrect(const QString &word) const;
    QStringList suggestions(const QString &word, int maxCount = 6) const;

    QStringList personalWords() const { return m_personalWordsList; }
    bool addPersonalWord(const QString &word);
    bool removePersonalWord(const QString &word);
    void clearPersonalDictionary();
    void ignoreForSession(const QString &word);

    void downloadEnUsDictionary();

signals:
    void dictionaryChanged();
    void personalDictionaryChanged();
    void downloadFinished(bool ok, const QString &message);

private:
    struct DictPair {
        QString name;
        QString affPath;
        QString dicPath;
    };

    void loadPersonalDictionary();
    bool savePersonalDictionary() const;
    QByteArray encodeWord(const QString &word) const;
    QString decodeWord(const std::string &word) const;

    QString m_extraDictDir;
    QList<DictPair> m_dicts;
    QString m_currentDict;
    std::unique_ptr<Hunspell> m_hunspell;
    bool m_utf8Dict = true;

    QString m_personalDictPath;
    QStringList m_personalWordsList;
    QSet<QString> m_personalLookup;
    mutable QHash<QString, bool> m_wordCache;
    QSet<QString> m_sessionIgnore;

    QNetworkAccessManager m_nam;
    bool m_downloading = false;
};
