#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QUrl>

#include "game_model.hpp"

int main(int argc, char* argv[]) {
  QGuiApplication app(argc, argv);

  QQmlApplicationEngine engine;
  GameModel model;
  engine.rootContext()->setContextProperty(QStringLiteral("gameModel"), &model);

  QString qml_path = QDir(QCoreApplication::applicationDirPath())
                         .filePath(QStringLiteral("qml/Main.qml"));
#ifdef TEMPLE_TRAP_SOURCE_DIR
  if (!QFile::exists(qml_path)) {
    qml_path = QDir(QStringLiteral(TEMPLE_TRAP_SOURCE_DIR))
                   .filePath(QStringLiteral("qml/Main.qml"));
  }
#endif

  engine.load(QUrl::fromLocalFile(qml_path));
  if (engine.rootObjects().isEmpty()) {
    return -1;
  }

  return app.exec();
}
