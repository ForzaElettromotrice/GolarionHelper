#include "controllers/catalog_editor.hpp"
#include "controllers/session_controller.hpp"
#include "controllers/sheet_controller.hpp"
#include "golarion/catalog/catalog_reader.hpp"

#include <QDir>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QStandardPaths>
#include <QtQml/QQmlExtensionPlugin>

Q_IMPORT_QML_PLUGIN(GolarionSheetPlugin)

int main(int argc, char *argv[])
{
    QGuiApplication application(argc, argv);
    application.setApplicationName(QStringLiteral("GolarionHelper"));
    QGuiApplication::setDesktopFileName(QStringLiteral("org.golarionhelper.GolarionHelper"));
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    const QDir executableDirectory(QCoreApplication::applicationDirPath());
    auto catalogPath = executableDirectory.filePath(QStringLiteral("catalogs"));
#ifndef Q_OS_WIN
    if (!QDir(catalogPath).exists())
        catalogPath = executableDirectory.filePath(QStringLiteral(GOLARION_INSTALLED_CATALOGS));
#endif

    const auto dataDirectory = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    CatalogEditor catalogEditor(catalog_editor::desktopCatalogLocation(executableDirectory, catalogPath, dataDirectory));
    golarion::catalog::setDirectory(QDir(catalogEditor.sheetDirectory()).filesystemPath());
    // Capture the existing campaign location before setting the profile's settings scope.
    application.setOrganizationName(QStringLiteral("GolarionHelper"));
    SessionController sessionController(dataDirectory.isEmpty() ? QString{} : QDir(dataDirectory).filePath(QStringLiteral("campaigns")));
    SheetController sheetController(nullptr, dataDirectory.isEmpty() ? QString{} : QDir(dataDirectory).filePath(QStringLiteral("sheets")));
    QQmlApplicationEngine engine;
    engine.setInitialProperties({
        {QStringLiteral("sessionController"), QVariant::fromValue(&sessionController)},
        {QStringLiteral("sheetController"), QVariant::fromValue(&sheetController)},
        {QStringLiteral("catalogEditor"), QVariant::fromValue(&catalogEditor)}
    });
    engine.loadFromModule("Golarion.App", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;
    sheetController.preloadCatalogs();

    return application.exec();
}
