#include "maptileprovider.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QStandardPaths>
#include <QUrl>

namespace {

class MapTileResponse : public QQuickImageResponse {
public:
    MapTileResponse(int z, int x, int y, const QString &cacheFile)
        : m_z(z), m_x(x), m_y(y), m_cacheFile(cacheFile) {
        if (QFileInfo::exists(m_cacheFile)) {
            QImage cached(m_cacheFile);
            if (!cached.isNull()) {
                m_image = cached;
                QMetaObject::invokeMethod(this, &QQuickImageResponse::finished, Qt::QueuedConnection);
                return;
            }
        }

        // Skip network fetch when running offscreen/headless so tests & screenshot runs stay instant.
        if (qEnvironmentVariable("QT_QPA_PLATFORM") == "offscreen") {
            m_image = MapTileProvider::fallbackGridTile(m_z, m_x, m_y);
            QMetaObject::invokeMethod(this, &QQuickImageResponse::finished, Qt::QueuedConnection);
            return;
        }

        const QUrl url(QString("https://tile.openstreetmap.org/%1/%2/%3.png").arg(m_z).arg(m_x).arg(m_y));
        QNetworkRequest req(url);
        req.setHeader(QNetworkRequest::UserAgentHeader, "MyJournal/0.1 (desktop journaling app)");
        req.setTransferTimeout(6000);

        m_nam = new QNetworkAccessManager(this);
        m_reply = m_nam->get(req);
        connect(m_reply, &QNetworkReply::finished, this, [this] {
            if (m_reply->error() == QNetworkReply::NoError) {
                const QByteArray bytes = m_reply->readAll();
                QImage loaded;
                if (loaded.loadFromData(bytes, "PNG")) {
                    m_image = loaded;
                    QDir().mkpath(QFileInfo(m_cacheFile).absolutePath());
                    QFile out(m_cacheFile);
                    if (out.open(QIODevice::WriteOnly))
                        out.write(bytes);
                }
            }
            if (m_image.isNull())
                m_image = MapTileProvider::fallbackGridTile(m_z, m_x, m_y);

            m_reply->deleteLater();
            m_reply = nullptr;
            emit finished();
        });
    }

    QQuickTextureFactory *textureFactory() const override {
        return QQuickTextureFactory::textureFactoryForImage(m_image);
    }

    void cancel() override {
        if (m_reply)
            m_reply->abort();
    }

private:
    int m_z = 0;
    int m_x = 0;
    int m_y = 0;
    QString m_cacheFile;
    QImage m_image;
    QNetworkAccessManager *m_nam = nullptr;
    QNetworkReply *m_reply = nullptr;
};

} // namespace

MapTileProvider::MapTileProvider(const QString &cacheDir) {
    if (!cacheDir.isEmpty()) {
        m_cacheDir = cacheDir;
    } else {
        const QString base = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
        m_cacheDir = (base.isEmpty() ? QDir::tempPath() : base) + "/myjournal_tiles";
    }
}

QQuickImageResponse *MapTileProvider::requestImageResponse(const QString &id, const QSize &) {
    const QStringList parts = id.split('/');
    if (parts.size() != 3) {
        class EmptyTileResponse : public QQuickImageResponse {
        public:
            EmptyTileResponse() {
                m_img = MapTileProvider::fallbackGridTile(0, 0, 0);
                QMetaObject::invokeMethod(this, &QQuickImageResponse::finished, Qt::QueuedConnection);
            }
            QQuickTextureFactory *textureFactory() const override {
                return QQuickTextureFactory::textureFactoryForImage(m_img);
            }
            QImage m_img;
        };
        return new EmptyTileResponse();
    }

    const int z = qBound(0, parts[0].toInt(), 18);
    const int n = 1 << z;
    const int x = ((parts[1].toInt() % n) + n) % n;
    const int y = qBound(0, parts[2].toInt(), n - 1);
    const QString cacheFile = QString("%1/%2/%3/%4.png").arg(m_cacheDir).arg(z).arg(x).arg(y);
    return new MapTileResponse(z, x, y, cacheFile);
}

QImage MapTileProvider::fallbackGridTile(int z, int x, int y) {
    QImage tile(256, 256, QImage::Format_RGB32);
    tile.fill(QColor("#181b24"));

    QPainter p(&tile);
    p.setPen(QPen(QColor("#232836"), 1));
    for (int g = 0; g <= 256; g += 64) {
        p.drawLine(g, 0, g, 256);
        p.drawLine(0, g, 256, g);
    }
    p.setPen(QColor("#343b4e"));
    p.setFont(QFont("sans-serif", 9));
    p.drawText(8, 20, QString("%1/%2/%3").arg(z).arg(x).arg(y));
    return tile;
}
