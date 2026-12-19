cmake_minimum_required(VERSION 3.28...4.2)
project(Surakarta LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)  # no C++ modules here; the scan adds flags clang-tidy rejects

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Network Concurrent Quick QuickControls2)
qt_standard_project_setup(REQUIRES 6.5)  # moc runs on its own; QML modules under /qt/qml

if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra)
endif()

# The game: board, rules, game state and AI, in plain C++.
add_library(surakarta_core STATIC
    surakartacore.cpp surakartacore.h
    surakartaagent.cpp surakartaagent.h
    GlobalRandomGenerator.h)
target_include_directories(surakarta_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# The course's network library, as it was handed out.
add_library(network STATIC
    NetworkLibrary/networkdata.cpp NetworkLibrary/networkdata.h
    NetworkLibrary/networkserver.cpp NetworkLibrary/networkserver.h
    NetworkLibrary/networksocket.cpp NetworkLibrary/networksocket.h)
target_link_libraries(network PUBLIC Qt6::Core Qt6::Network)

# What every program that plays online needs: protocol text, the record file and the log, and
# the client's side of the protocol (OnlineSession).
add_library(protocol STATIC
    surakartacommon.h
    gamerecord.cpp gamerecord.h
    networklog.cpp networklog.h
    onlinesession.cpp onlinesession.h)
target_link_libraries(protocol PUBLIC surakarta_core network)

# The game with a window (Qt Quick): local play, online play, replay. GameController drives the
# QML in qml/; the library is shared with the tests.
qt_add_library(surakarta_app STATIC)
qt_add_qml_module(surakarta_app
    URI Surakarta
    VERSION 1.0
    QML_FILES qml/Main.qml qml/Board.qml qml/StartPanel.qml
    SOURCES gamecontroller.cpp gamecontroller.h)
target_link_libraries(surakarta_app PUBLIC protocol Qt6::Quick Qt6::Concurrent)
qt_add_executable(Surakarta WIN32 main.cpp)
target_link_libraries(Surakarta PRIVATE surakarta_app surakarta_appplugin Qt6::QuickControls2)

# The course's test programs: no window. "Server_Team_7 port", "Client_Team_7 ip port color".
add_library(server_lib STATIC surakartaserver.cpp surakartaserver.h)
target_link_libraries(server_lib PUBLIC protocol)
qt_add_executable(Server_Team_7 server_main.cpp)
target_link_libraries(Server_Team_7 PRIVATE server_lib)

qt_add_executable(Client_Team_7 client_main.cpp)
target_link_libraries(Client_Team_7 PRIVATE protocol)

include(CTest)  # BUILD_TESTING, on by default; run with ctest --test-dir build
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
