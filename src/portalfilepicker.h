#pragma once

#include "filepicker.h"

class PortalFilePicker : public FilePicker {
    Q_OBJECT
public:
    explicit PortalFilePicker(QObject *parent = nullptr);

    void openFile(const QString &title, const QStringList &mimeFilters, Callback cb) override;
    void openDirectory(const QString &title, Callback cb) override;
    void saveFile(const QString &title, const QString &suggestedName,
                  const QStringList &mimeFilters, Callback cb) override;

private slots:
    void onPortalResponse(uint response, const QVariantMap &results);

private:
    void invokeChooser(const QString &method, const QString &title, bool directory,
                       const QString &suggestedName, const QStringList &mimeFilters, Callback cb);

    Callback m_pending;
    QString m_activeRequestPath;
};
