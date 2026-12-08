#include "controllers/catalog_editor.hpp"
#include "controllers/profile_controller.hpp"
#include "controllers/session_controller.hpp"
#include "controllers/sheet_controller.hpp"
#include "golarion/catalog/catalog_reader.hpp"

#include <QDir>
#include <QCommandLineParser>
#include <QQuickWindow>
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
    application.setOrganizationName(QStringLiteral("GolarionHelper"));
    QCommandLineParser arguments;
    arguments.addHelpOption();
    arguments.addOption({"profile", "Open a local profile by ID.", "id"});
    arguments.process(application);
    ProfileController profiles(dataDirectory);
    QObject::connect(&profiles, &ProfileController::error, [](const QString &message) { qWarning().noquote() << message; });
    const auto selected = profiles.select(arguments.isSet("profile") ? arguments.value("profile") : profiles.defaultId());
    if (selected != ProfileController::OpenResult::Opened) return selected == ProfileController::OpenResult::AlreadyOpen ? 0 : 1;
    CatalogEditor catalogEditor(catalog_editor::desktopCatalogLocation(executableDirectory, catalogPath, dataDirectory));
    golarion::catalog::setDirectory(QDir(catalogEditor.sheetDirectory()).filesystemPath());
    const auto makeSession = [&] { return std::make_unique<SessionController>(QDir(profiles.directory()).filePath("campaigns")); };
    const auto makeSheet = [&] { return std::make_unique<SheetController>(nullptr, QDir(profiles.directory()).filePath("sheets"), profiles.settingsFile()); };
    auto session = makeSession();
    auto sheet = makeSheet();
    QQmlApplicationEngine engine;
    engine.setInitialProperties({
        {QStringLiteral("profileController"), QVariant::fromValue(&profiles)},
        {QStringLiteral("sessionController"), QVariant::fromValue(session.get())},
        {QStringLiteral("sheetController"), QVariant::fromValue(sheet.get())},
        {QStringLiteral("catalogEditor"), QVariant::fromValue(&catalogEditor)}
    });
    engine.loadFromModule("Golarion.App", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().front());
    profiles.canLeave = [&] {
        if (session->busy() || sheet->opening()) { Q_EMIT profiles.error(QObject::tr("Attendi il completamento dell’operazione.")); return false; }
        if (!sheet->flushSaves()) { Q_EMIT profiles.error(sheet->errorMessage()); return false; }
        return true;
    };
    QObject::connect(&profiles, &ProfileController::profileChanged, window, [&] {
        auto nextSession = makeSession();
        auto nextSheet = makeSheet();
        window->setProperty("sessionController", QVariant::fromValue(nextSession.get()));
        window->setProperty("sheetController", QVariant::fromValue(nextSheet.get()));
        session = std::move(nextSession);
        sheet = std::move(nextSheet);
        sheet->preloadCatalogs();
    });
    QObject::connect(&profiles, &ProfileController::activationRequested, window, [window] {
        if (window->visibility() == QWindow::Minimized) window->showNormal();
        window->raise();
        window->requestActivate();
    });
    sheet->preloadCatalogs();

    return application.exec();
}
