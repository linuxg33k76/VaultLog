// MyJournal — cross-platform Markdown journaling app with Omarchy theming.

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QUrl>

#include "backend.h"
#include "maptileprovider.h"
#include "portalfilepicker.h"
#include "theme.h"
#include "translator.h"

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    app.setApplicationName("myjournal");
    app.setApplicationDisplayName("MyJournal");
    app.setApplicationVersion("0.1.0");
    app.setDesktopFileName("myjournal");
    app.setWindowIcon(QIcon::fromTheme("myjournal"));

    QQuickStyle::setStyle("Material");

    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    PortalFilePicker filePicker;
    Backend backend(&theme, &filePicker);

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("maptile"), new MapTileProvider());
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    return app.exec();
}
