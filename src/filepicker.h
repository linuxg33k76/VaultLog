#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <functional>

class FilePicker : public QObject {
    Q_OBJECT
public:
    explicit FilePicker(QObject *parent = nullptr) : QObject(parent) {}
    ~FilePicker() override = default;

    using Callback = std::function<void(const QString &path, const QString &error)>;

    virtual void openFile(const QString &title, const QStringList &mimeFilters, Callback cb) = 0;
    virtual void openDirectory(const QString &title, Callback cb) = 0;
    virtual void saveFile(const QString &title, const QString &suggestedName,
                          const QStringList &mimeFilters, Callback cb) = 0;
};
