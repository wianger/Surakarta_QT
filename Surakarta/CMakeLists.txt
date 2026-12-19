# The QML module "Surakarta": GameController drives Main.qml, Board.qml and StartPanel.qml.
# The folder is named after the module, as Qt's QML tools (qmllint, qmlls) expect.
qt_add_library(surakarta_app STATIC)
qt_add_qml_module(surakarta_app
    URI Surakarta
    VERSION 1.0
    OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/qml/Surakarta  # build/Surakarta is the program
    QML_FILES Main.qml Board.qml StartPanel.qml
    SOURCES gamecontroller.cpp gamecontroller.h)
target_include_directories(surakarta_app PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(surakarta_app PUBLIC protocol Qt6::Quick Qt6::Concurrent)
