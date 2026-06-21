QT += core gui network widgets

CONFIG += c++17

TARGET = DataLoader
TEMPLATE = app

SOURCES += \
    main.cpp \
    mainwindow.cpp

HEADERS += \
    MessageProtocol.h \
    mainwindow.h

FORMS += \
    mainwindow.ui