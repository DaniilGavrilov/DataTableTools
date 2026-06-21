QT += core gui network sql

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

CONFIG += c++17

TARGET = DBWriter
TEMPLATE = app

SOURCES += \
    main.cpp \
    MainWindow.cpp \
    DatabaseManager.cpp \
    TableRegistry.cpp \
    CsvProcessor.cpp \
    server.cpp

HEADERS += \
    MainWindow.h \
    MessageProtocol.h \
    DatabaseManager.h \
    TableRegistry.h \
    CsvProcessor.h \
    server.h

FORMS += \
    mainwindow.ui
