QT += core gui qml quick quickcontrols2 dbus network svg

CONFIG += c++17 release
TARGET = myjournal
TEMPLATE = app

HEADERS += \
    src/backend.h \
    src/filepicker.h \
    src/journaltypes.h \
    src/moonphase.h \
    src/notifier.h \
    src/portalfilepicker.h \
    src/rclonesync.h \
    src/storage.h \
    src/theme.h \
    src/translator.h \
    src/weatherlocation.h

SOURCES += \
    src/backend.cpp \
    src/main.cpp \
    src/moonphase.cpp \
    src/notifier.cpp \
    src/portalfilepicker.cpp \
    src/rclonesync.cpp \
    src/storage.cpp \
    src/theme.cpp \
    src/translator.cpp \
    src/weatherlocation.cpp

RESOURCES += src/resources.qrc
