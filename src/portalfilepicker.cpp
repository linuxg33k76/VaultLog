// Portal file picking pattern follows Omacut (MIT, David Heinemeier Hansson).
#include "portalfilepicker.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusReply>
#include <QGuiApplication>
#include <QUrl>
#include <QUuid>
#include <QWindow>

namespace {

struct PortalFilterPattern {
    uint type; // 0 = glob, 1 = mime
    QString pattern;
};

struct PortalFilter {
    QString name;
    QList<PortalFilterPattern> patterns;
};

QDBusArgument &operator<<(QDBusArgument &arg, const PortalFilterPattern &p) {
    arg.beginStructure();
    arg << p.type << p.pattern;
    arg.endStructure();
    return arg;
}

const QDBusArgument &operator>>(const QDBusArgument &arg, PortalFilterPattern &p) {
    arg.beginStructure();
    arg >> p.type >> p.pattern;
    arg.endStructure();
    return arg;
}

QDBusArgument &operator<<(QDBusArgument &arg, const PortalFilter &f) {
    arg.beginStructure();
    arg << f.name << f.patterns;
    arg.endStructure();
    return arg;
}

const QDBusArgument &operator>>(const QDBusArgument &arg, PortalFilter &f) {
    arg.beginStructure();
    arg >> f.name >> f.patterns;
    arg.endStructure();
    return arg;
}

void registerPortalMetaTypes() {
    static bool registered = false;
    if (!registered) {
        qDBusRegisterMetaType<PortalFilterPattern>();
        qDBusRegisterMetaType<QList<PortalFilterPattern>>();
        qDBusRegisterMetaType<PortalFilter>();
        qDBusRegisterMetaType<QList<PortalFilter>>();
        registered = true;
    }
}

} // namespace

Q_DECLARE_METATYPE(PortalFilterPattern)
Q_DECLARE_METATYPE(PortalFilter)

PortalFilePicker::PortalFilePicker(QObject *parent) : FilePicker(parent) {
    registerPortalMetaTypes();
}

void PortalFilePicker::openFile(const QString &title, const QStringList &mimeFilters, Callback cb) {
    invokeChooser(QStringLiteral("OpenFile"), title, false, {}, mimeFilters, std::move(cb));
}

void PortalFilePicker::openDirectory(const QString &title, Callback cb) {
    invokeChooser(QStringLiteral("OpenFile"), title, true, {}, {}, std::move(cb));
}

void PortalFilePicker::saveFile(const QString &title, const QString &suggestedName,
                                const QStringList &mimeFilters, Callback cb) {
    invokeChooser(QStringLiteral("SaveFile"), title, false, suggestedName, mimeFilters, std::move(cb));
}

void PortalFilePicker::invokeChooser(const QString &method, const QString &title, bool directory,
                                   const QString &suggestedName, const QStringList &mimeFilters, Callback cb) {
    QDBusInterface portal(
        "org.freedesktop.portal.Desktop",
        "/org/freedesktop/portal/desktop",
        "org.freedesktop.portal.FileChooser",
        QDBusConnection::sessionBus());

    if (!portal.isValid()) {
        cb({}, tr("Desktop file portal is unavailable."));
        return;
    }

    const QString token = "myjournal_" + QUuid::createUuid().toString(QUuid::Id128);
    QString senderName = QDBusConnection::sessionBus().baseService();
    senderName.remove(0, 1);
    senderName.replace('.', '_');
    const QString expectedPath = QString("/org/freedesktop/portal/desktop/request/%1/%2").arg(senderName, token);

    if (!m_activeRequestPath.isEmpty()) {
        QDBusConnection::sessionBus().disconnect(
            "org.freedesktop.portal.Desktop", m_activeRequestPath,
            "org.freedesktop.portal.Request", "Response",
            this, SLOT(onPortalResponse(uint,QVariantMap)));
    }

    m_pending = std::move(cb);
    m_activeRequestPath = expectedPath;

    QDBusConnection::sessionBus().connect(
        "org.freedesktop.portal.Desktop", expectedPath,
        "org.freedesktop.portal.Request", "Response",
        this, SLOT(onPortalResponse(uint,QVariantMap)));

    QVariantMap options;
    options.insert("handle_token", token);
    options.insert("modal", true);
    if (directory)
        options.insert("directory", true);
    if (!suggestedName.isEmpty())
        options.insert("current_name", suggestedName);

    if (!mimeFilters.isEmpty()) {
        PortalFilter filter;
        filter.name = tr("Supported files");
        for (const QString &mime : mimeFilters)
            filter.patterns.append({1, mime});
        QList<PortalFilter> filters{filter};
        options.insert("filters", QVariant::fromValue(filters));
    }

    QString parentWindow;
    const auto windows = QGuiApplication::topLevelWindows();
    if (!windows.isEmpty() && windows.first()->winId() != 0)
        parentWindow = QString("x11:%1").arg(windows.first()->winId(), 0, 16);

    QDBusReply<QDBusObjectPath> reply = portal.call(method, parentWindow, title, options);
    if (!reply.isValid()) {
        auto callback = std::move(m_pending);
        m_pending = nullptr;
        m_activeRequestPath.clear();
        if (callback)
            callback({}, reply.error().message());
    }
}

void PortalFilePicker::onPortalResponse(uint response, const QVariantMap &results) {
    QDBusConnection::sessionBus().disconnect(
        "org.freedesktop.portal.Desktop", m_activeRequestPath,
        "org.freedesktop.portal.Request", "Response",
        this, SLOT(onPortalResponse(uint,QVariantMap)));
    m_activeRequestPath.clear();

    auto callback = std::move(m_pending);
    m_pending = nullptr;
    if (!callback)
        return;

    if (response != 0) {
        callback({}, {});
        return;
    }

    const QStringList uris = results.value("uris").toStringList();
    if (uris.isEmpty()) {
        callback({}, {});
        return;
    }

    const QUrl url(uris.first());
    callback(url.isLocalFile() ? url.toLocalFile() : uris.first(), {});
}
