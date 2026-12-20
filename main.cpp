// Surakarta: the game with a window (Qt Quick). The UI is Surakarta/Main.qml, driven by GameController.
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QtQml/QQmlExtensionPlugin>

Q_IMPORT_QML_PLUGIN(SurakartaPlugin)

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    QQuickStyle::setStyle("Fusion");
    QQmlApplicationEngine engine;
    engine.loadFromModule("Surakarta", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;
    return app.exec();
}
