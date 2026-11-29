QT += core gui qml quick quickcontrols2 testlib dbus network svg
CONFIG += c++17 testcase link_pkgconfig
PKGCONFIG += hunspell
TARGET = myjournal_tests
TEMPLATE = app

INCLUDEPATH += ../src

HEADERS += \
    ../src/backend.h \
    ../src/filepicker.h \
    ../src/grammarchecker.h \
    ../src/importexport.h \
    ../src/journalhighlighter.h \
    ../src/journaltypes.h \
    ../src/maptileprovider.h \
    ../src/markdownpreview.h \
    ../src/moonphase.h \
    ../src/notifier.h \
    ../src/pdfexporter.h \
    ../src/rclonesync.h \
    ../src/spellchecker.h \
    ../src/storage.h \
    ../src/theme.h \
    ../src/translator.h \
    ../src/weatherlocation.h

SOURCES += \
    myjournal_tests.cpp \
    ../src/backend.cpp \
    ../src/grammarchecker.cpp \
    ../src/importexport.cpp \
    ../src/journalhighlighter.cpp \
    ../src/maptileprovider.cpp \
    ../src/markdownpreview.cpp \
    ../src/moonphase.cpp \
    ../src/notifier.cpp \
    ../src/pdfexporter.cpp \
    ../src/rclonesync.cpp \
    ../src/spellchecker.cpp \
    ../src/storage.cpp \
    ../src/theme.cpp \
    ../src/translator.cpp \
    ../src/weatherlocation.cpp
