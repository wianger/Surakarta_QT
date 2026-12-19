# The referee server: no window, started as "Server_Team_7 port".
QT = core network
CONFIG += c++17 console
CONFIG -= app_bundle
TARGET = Server_Team_7

SOURCES += \
    ../NetworkLibrary/networkdata.cpp \
    ../NetworkLibrary/networkserver.cpp \
    gamerecord.cpp \
    networklog.cpp \
    server_main.cpp \
    surakartacore.cpp \
    surakartaserver.cpp

HEADERS += \
    ../NetworkLibrary/networkdata.h \
    ../NetworkLibrary/networkserver.h \
    gamerecord.h \
    networklog.h \
    surakartacommon.h \
    surakartacore.h \
    surakartaserver.h
