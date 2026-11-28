QT += core gui qml quick quickcontrols2 testlib dbus network svg
CONFIG += c++17 testcase
TARGET = myjournal_tests
TEMPLATE = app

INCLUDEPATH += ../src

HEADERS += \
    ../src/backend.h \
    ../src/filepicker.h \
    ../src/journaltypes.h \
    ../src/moonphase.h \
    ../src/notifier.h \
    ../src/rclonesync.h \
    ../src/storage.h \
    ../src/theme.h \
    ../src/translator.h \
    ../src/weatherlocation.h

SOURCES += \
    myjournal_tests.cpp \
    ../src/backend.cpp \
    ../src/moonphase.cpp \
    ../src/notifier.cpp \
    ../src/rclonesync.cpp \
    ../src/storage.cpp \
    ../src/theme.cpp \
    ../src/translator.cpp \
    ../src/weatherlocation.cpp
