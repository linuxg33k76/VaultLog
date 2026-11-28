#pragma once

#include <QQuickAsyncImageProvider>
#include <QString>

class MapTileProvider : public QQuickAsyncImageProvider {
public:
    explicit MapTileProvider(const QString &cacheDir = {});

    QQuickImageResponse *requestImageResponse(const QString &id, const QSize &requestedSize) override;

    static QImage fallbackGridTile(int z, int x, int y);

private:
    QString m_cacheDir;
};
