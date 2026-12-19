cmake_minimum_required(VERSION 3.28...4.2)
project(Surakarta LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)  # no C++ modules here; the scan adds flags clang-tidy rejects

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Network Widgets Concurrent)
qt_standard_project_setup()  # moc and uic run on their own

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

# The game with a window: local play, online play, replay.
add_library(surakarta_gui STATIC
    choose.cpp choose.h choose.ui
    login.cpp login.h login.ui
    settings.cpp settings.h settings.ui
    mainwindow.cpp mainwindow.h mainwindow.ui
    surakartaboard.cpp surakartaboard.h
    surakartagame.cpp surakartagame.h
    surakartapiece.cpp surakartapiece.h)
target_link_libraries(surakarta_gui PUBLIC protocol Qt6::Widgets Qt6::Concurrent)
qt_add_executable(Surakarta WIN32 main.cpp)
target_link_libraries(Surakarta PRIVATE surakarta_gui)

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
