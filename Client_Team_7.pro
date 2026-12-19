# The client for the course's automatic tests: no window, started as "Client_Team_7 ip port color".
QT = core network
CONFIG += c++17 console
CONFIG -= app_bundle
TARGET = Client_Team_7

SOURCES += \
    ../NetworkLibrary/networkdata.cpp \
    ../NetworkLibrary/networksocket.cpp \
    client_main.cpp \
    gamerecord.cpp \
    networklog.cpp \
    surakartaagent.cpp \
    surakartaclient.cpp \
    surakartacore.cpp

HEADERS += \
    ../NetworkLibrary/networkdata.h \
    ../NetworkLibrary/networksocket.h \
    GlobalRandomGenerator.h \
    gamerecord.h \
    networklog.h \
    surakartaagent.h \
    surakartaclient.h \
    surakartacommon.h \
    surakartacore.h
