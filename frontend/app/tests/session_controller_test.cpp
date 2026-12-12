#include "race_catalog_fixture.hpp"
#include "../controllers/session_controller.hpp"
#include "../controllers/sheet_controller.hpp"
#include "../controllers/catalog_editor.hpp"
#include "../controllers/profile_controller.hpp"
#include "../controllers/room_tools.hpp"

#include <QClipboard>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickView>
#include <QScopeGuard>
#include <QScreen>
#include <QSignalSpy>
#include <QtQml/qqml.h>
#include <QtQml/QQmlExtensionPlugin>
#include <QTcpServer>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <mutex>
#include <vector>

using namespace golarion::play;

Q_IMPORT_QML_PLUGIN(GolarionSheetPlugin)

class SessionControllerTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void localProfileWindows();
    void deletesOnlyClosedProfiles();
    void restoresMembershipAfterRestart();
    void listsMultipleCampaigns();
    void reopensSavedCampaignOffline();
    void removesOnlySelectedHostedCampaign();
    void forgetsOnlySelectedMembership();
    void requiresExplicitConfirmationInCampaignList();
    void editsParticipantPermissionsOnSave();
    void sessionSheetTreeMenu();
    void editsLibraryAccess();
    void dragsSessionSheetEntries();
    void opensLiveSheetWindow();
    void smartTokenHealth();
    void guestSeesAssignedRoom();
    void synchronizedRoomAudio();
    void hostingWindowSize_data();
    void hostingWindowSize();
    void opensCatalogFromHome();
    void hostsAndRestoresPlayer_data();
    void hostsAndRestoresPlayer();
};

void SessionControllerTest::initTestCase()
{
    golarion::test::loadRaceFixtures();
    QQuickStyle::setStyle(QStringLiteral("Basic"));
    qmlRegisterType<RoomTools>("Golarion.App", 1, 0, "RoomTools");
    qmlRegisterUncreatableType<SessionController>("Golarion.App", 1, 0, "SessionController", "Provided by the test");
    qmlRegisterUncreatableType<SheetController>("Golarion.App", 1, 0, "SheetController", "Provided by the test");
}

void SessionControllerTest::deletesOnlyClosedProfiles()
{
    QTemporaryDir directory;
    bool trashAvailable = false;
    const auto trash = directory.filePath("trash");
    ProfileController current(directory.path(), [&](const QString &path) {
        return trashAvailable && QDir().rename(path, trash);
    });
    const auto personal = current.defaultId();
    QCOMPARE(current.select(personal), ProfileController::OpenResult::Opened);
    QVERIFY(!current.deleteProfile(personal));
    const auto id = current.createProfile("Da eliminare");
    QString folder;
    {
        ProfileController other(directory.path());
        QCOMPARE(other.select(id), ProfileController::OpenResult::Opened);
        folder = other.directory();
        other.setDisplayName("Prova");
        for (auto color : {"#111111","#222222","#333333","#444444","#555555","#666666","#333333"})
            other.rememberInkColor(color);
        QCOMPARE(other.recentInkColors(), (QStringList{"#333333","#666666","#555555","#444444","#222222"}));
        current.setDefault(id);
        QVERIFY(!other.deleteProfile(id));
        QVERIFY(!current.deleteProfile(id));
    }
    QVERIFY(!current.deleteProfile(id));
    QCOMPARE(current.defaultId(), id);
    QCOMPARE(current.profiles().size(), 2);
    trashAvailable = true;
    QVERIFY(current.deleteProfile(id));
    QVERIFY(!QFileInfo::exists(folder));
    QVERIFY(QFileInfo::exists(trash + "/settings.ini"));
    QCOMPARE(current.defaultId(), personal);
    QCOMPARE(current.profiles().size(), 1);
    QCOMPARE(current.select(id), ProfileController::OpenResult::Failed);
}

void SessionControllerTest::localProfileWindows()
{
    QTemporaryDir directory;
    ProfileController current(directory.path()), other(directory.path());
    using Result = ProfileController::OpenResult;
    const auto personal = current.defaultId();
    for (const QString name : {"campaigns", "sheets"}) {
        QVERIFY(QDir(directory.path()).mkdir(name));
        QFile save(directory.filePath(name + "/example.json"));
        QVERIFY(save.open(QIODevice::WriteOnly));
        QCOMPARE(save.write("{}"), 2);
    }
    QCOMPARE(current.select(personal), Result::Opened);
    QCOMPARE(current.directory(), directory.filePath("profiles/personal"));
    for (const QString name : {"campaigns", "sheets"}) {
        QVERIFY(QFileInfo::exists(directory.filePath(name)));
        QVERIFY(!QFileInfo::exists(QDir(current.directory()).filePath(name + "/example.json")));
    }
    QSignalSpy focus(&current, &ProfileController::activationRequested);
    QCOMPARE(other.select(personal), Result::AlreadyOpen);
    QTRY_COMPARE(focus.count(), 1);
    const auto id = current.createProfile("Giocatore");
    QVERIFY(!id.isEmpty());
    QVERIFY(current.createProfile(" giocatore ").isEmpty());
    QCOMPARE(other.select(id), Result::Opened);
    QVERIFY(!QFileInfo::exists(QDir(other.directory()).filePath("campaigns/example.json")));
    QVERIFY(!QFileInfo::exists(QDir(other.directory()).filePath("sheets/example.json")));
    QCOMPARE(other.displayName(), "Giocatore");
    other.setDisplayName("Alice");
    QVERIFY(QFileInfo::exists(other.settingsFile()));
    QVERIFY(other.directory() != current.directory());
    other.setDefault(id);
    QCOMPARE(current.defaultId(), id);
    QCOMPARE(current.select(id), Result::AlreadyOpen);
    QCOMPARE(current.name(), "Personale");
    const auto third = current.createProfile("Terzo");
    current.canLeave = [] { return false; };
    QCOMPARE(current.select(third), Result::Failed);
    QCOMPARE(current.name(), "Personale");
    current.canLeave = {};
    QCOMPARE(current.select(third), Result::Opened);
    QCOMPARE(current.displayName(), "Terzo");
    QCOMPARE(other.select(personal), Result::Opened);
    QCOMPARE(current.select(id), Result::Opened);
    QCOMPARE(current.displayName(), "Alice");

    SessionController session(directory.filePath("campaigns"));
    SheetController sheet;
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{"sessionController", QVariant::fromValue(&session)}, {"sheetController", QVariant::fromValue(&sheet)},
                                 {"profileController", QVariant::fromValue(&current)}});
    engine.loadFromModule("Golarion.App", "Main");
    QVERIFY(!engine.rootObjects().isEmpty());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QVERIFY(window && QTest::qWaitForWindowExposed(window));
    auto *button = window->findChild<QQuickItem *>("profileButton");
    auto *picker = window->findChild<QObject *>("profilePicker");
    QVERIFY(button && picker);
    const auto at = button->mapToScene(button->boundingRect().center()).toPoint();
    QTest::mouseClick(window, Qt::RightButton, {}, at);
    QTRY_VERIFY(picker->property("opened").toBool());
    QVERIFY(picker->property("separate").toBool());
    QMetaObject::invokeMethod(picker, "close");
    QTRY_VERIFY(!picker->property("visible").toBool());
    QTest::mouseClick(window, Qt::LeftButton, {}, at);
    QTRY_VERIFY(picker->property("opened").toBool());
    QVERIFY(!picker->property("separate").toBool());
    auto *field = picker->findChild<QObject *>("newProfileName");
    QVERIFY(field);
    field->setProperty("text", "Nuovo");
    QMetaObject::invokeMethod(field, "accepted");
    QTRY_COMPARE(button->property("text").toString(), "Profilo: Nuovo");
}

void SessionControllerTest::restoresMembershipAfterRestart()
{
    QTemporaryDir data;
    QVERIFY(data.isValid());
    const auto campaignDirectory = data.filePath(QStringLiteral("campaigns"));
    const auto archive = std::filesystem::u8path(data.filePath(QStringLiteral("host")).toUtf8().constData());
    constexpr auto name = "La Città Sommersa";
    std::mutex observedMutex;
    std::vector<UserId> observedUsers;
    const auto registerName = [&](SessionServer &host)
    {
        host.add_command("session.info", CommandRequirements{}, [&](const CommandContext &context, const nlohmann::json &)
        {
            const std::lock_guard lock(observedMutex);
            observedUsers.push_back(context.userId.value());
            return nlohmann::json{{"name", name}};
        });
    };

    {
        SessionServer host("host", {}, archive);
        registerName(host);
        const auto hostAddress = QStringLiteral("127.0.0.1:%1").arg(host.startHosting("127.0.0.1", 0));
        const auto code = QString::fromStdString(host.getSessionCode());
        std::atomic<bool> wrongThread = false;
        SessionController controller(campaignDirectory);
        connect(&controller, &SessionController::sheetListChanged, &controller, [&] {
            if (QThread::currentThread() != controller.thread()) wrongThread = true;
        }, Qt::DirectConnection);
        QVERIFY(controller.sheetList().isEmpty());
        QVERIFY(controller.campaigns().isEmpty());

        controller.enter(hostAddress, code == QStringLiteral("AAAAA") ? QStringLiteral("BBBBB") : QStringLiteral("AAAAA"), -1, QStringLiteral("Giulia"));
        QTRY_VERIFY_WITH_TIMEOUT(!controller.busy(), 5000);
        QVERIFY(!controller.errorMessage().isEmpty());
        QVERIFY(controller.activeName().isEmpty());
        QVERIFY(controller.campaigns().isEmpty());

        controller.enter(hostAddress, code.toLower(), -1, QStringLiteral("Giulia"));
        QTRY_COMPARE_WITH_TIMEOUT(controller.activeName(), QString::fromUtf8(name), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(controller.participants().size(), 2, 5000);
        const auto participants = controller.participants();
        QVERIFY(participants.front().toMap().value(QStringLiteral("isHost")).toBool());
        QCOMPARE(participants.front().toMap().value(QStringLiteral("displayName")).toString(), QStringLiteral("Host"));
        QVERIFY(!participants.front().toMap().value(QStringLiteral("isSelf")).toBool());
        QVERIFY(participants.back().toMap().value(QStringLiteral("isSelf")).toBool());
        QCOMPARE(participants.back().toMap().value(QStringLiteral("displayName")).toString(), QStringLiteral("Giulia"));
        QVERIFY2(controller.errorMessage().isEmpty(), qPrintable(controller.errorMessage()));
        QCOMPARE(controller.campaigns().size(), 1);
        QVERIFY(!controller.campaigns().front().toMap().contains(QStringLiteral("token")));
        QVERIFY(!controller.forgetJoinedCampaign(controller.campaigns().front().toMap().value(QStringLiteral("id")).toString()));
        QCOMPARE(controller.campaigns().size(), 1);
        QCOMPARE(QDir(campaignDirectory).entryList(QDir::Files).size(), 1);

        QTRY_VERIFY(controller.sheetList().contains("sheets"));
        QVERIFY(controller.sheetList().value("sheets").toList().isEmpty());
        UserId recipient;
        {
            const std::lock_guard lock(observedMutex);
            recipient = observedUsers.at(0);
        }
        QVERIFY(host.sendEvent(recipient, "library.list", {{"folders", {{{"id", "f"}, {"name", "Alleati"}}}},
            {"sheets", {{{"id", "s"}, {"name", "Merisiel"}, {"folderId", "f"}, {"access", "read"}}}}}));
        QTRY_COMPARE(controller.sheetList().value("sheets").toList().size(), 1);
        QCOMPARE(controller.sheetList().value("sheets").toList().front().toMap().value("folderId").toString(), QStringLiteral("f"));
        QCOMPARE(controller.sheetList().value("folders").toList().front().toMap().value("name").toString(), QStringLiteral("Alleati"));
        QVERIFY(!wrongThread);
        controller.disconnectSession();
        QCoreApplication::processEvents();
        QVERIFY(controller.sheetList().isEmpty());
        QVERIFY(controller.activeName().isEmpty());
        QVERIFY(controller.participants().isEmpty());
        QCOMPARE(controller.campaigns().size(), 1);
    }

    SessionServer reopenedHost("host", {}, archive);
    registerName(reopenedHost);
    const auto newAddress = QStringLiteral("127.0.0.1:%1").arg(reopenedHost.startHosting("127.0.0.1", 0));
    SessionController reopened(campaignDirectory);
    QCOMPARE(reopened.campaigns().size(), 1);
    reopened.enter(newAddress, QString::fromStdString(reopenedHost.getSessionCode()), 0, QStringLiteral("Giulia R."));
    QTRY_COMPARE_WITH_TIMEOUT(reopened.activeName(), QString::fromUtf8(name), 5000);
    QTRY_COMPARE_WITH_TIMEOUT(reopened.participants().size(), 2, 5000);
    QCOMPARE(reopened.participants().back().toMap().value(QStringLiteral("displayName")).toString(), QStringLiteral("Giulia R."));
    QCOMPARE(reopened.campaigns().size(), 1);
    QCOMPARE(reopened.campaigns().front().toMap().value(QStringLiteral("address")).toString(), newAddress);

    reopenedHost.stopHosting();
    QTRY_VERIFY_WITH_TIMEOUT(reopened.activeName().isEmpty(), 5000);
    QVERIFY(reopened.participants().isEmpty());
    QVERIFY(!reopened.errorMessage().isEmpty());
    QCOMPARE(reopened.campaigns().size(), 1);
    const std::lock_guard lock(observedMutex);
    QCOMPARE(observedUsers.size(), 2);
    QCOMPARE(observedUsers[0], observedUsers[1]);
}

void SessionControllerTest::listsMultipleCampaigns()
{
    QTemporaryDir data;
    QVERIFY(data.isValid());
    const auto archiveDirectory = std::filesystem::u8path(data.path().toStdString());
    SessionServer firstHost("host", {}, archiveDirectory / "first-host");
    SessionServer secondHost("host", {}, archiveDirectory / "second-host");
    const auto firstAddress = QStringLiteral("127.0.0.1:%1").arg(firstHost.startHosting("127.0.0.1", 0));
    const auto secondAddress = QStringLiteral("127.0.0.1:%1").arg(secondHost.startHosting("127.0.0.1", 0));
    const auto firstCode = QString::fromStdString(firstHost.getSessionCode());
    const auto secondCode = QString::fromStdString(secondHost.getSessionCode());
    SessionController controller(data.filePath(QStringLiteral("campaigns")));

    controller.enter(firstAddress, firstCode, -1, QStringLiteral("Giulia"));
    QTRY_VERIFY_WITH_TIMEOUT(!controller.busy(), 5000);
    QVERIFY2(controller.activeName().contains(firstAddress), qPrintable(controller.errorMessage()));
    controller.disconnectSession();

    controller.enter(secondAddress, secondCode, -1, QStringLiteral("Giulia"));
    QTRY_VERIFY_WITH_TIMEOUT(!controller.busy(), 5000);
    QVERIFY2(controller.activeName().contains(secondAddress), qPrintable(controller.errorMessage()));
    controller.disconnectSession();
    QCOMPARE(controller.campaigns().size(), 2);

    controller.enter(firstAddress, firstCode, -1, QStringLiteral("Giulia"));
    QTRY_VERIFY_WITH_TIMEOUT(!controller.busy(), 5000);
    QVERIFY2(controller.activeName().contains(firstAddress), qPrintable(controller.errorMessage()));
    QCOMPARE(controller.campaigns().size(), 2);
}

void SessionControllerTest::reopensSavedCampaignOffline()
{
    QTemporaryDir data;
    QVERIFY(data.isValid());
    const auto name = QStringLiteral("La città di vetro");
    {
        SessionController controller(data.path());
        QVERIFY(!controller.createHostedCampaign(QStringLiteral("   ")));
        QVERIFY(!controller.errorMessage().isEmpty());
        QVERIFY(controller.hostedCampaigns().isEmpty());
        QVERIFY(controller.createHostedCampaign(QStringLiteral("  ") + name + QStringLiteral("  ")));
        QCOMPARE(controller.hostedCampaigns().size(), 1);
        QCOMPARE(controller.hostedCampaigns().front().toMap().value(QStringLiteral("name")).toString(), name);
        QCOMPARE(controller.hostingPort(), 0);
        QVERIFY(controller.inviteCode().isEmpty());
    }

    SessionController reopened(data.path());
    QCOMPARE(reopened.hostedCampaigns().size(), 1);
    QCOMPARE(reopened.hostedCampaigns().front().toMap().value(QStringLiteral("name")).toString(), name);
    QVERIFY(reopened.campaigns().isEmpty());
    reopened.openHostedCampaign(0);
    QVERIFY(reopened.hostedCampaignOpen());
    QCOMPARE(reopened.inviteCode().size(), 5);
    QCOMPARE(reopened.activeName(), name);
    QCOMPARE(reopened.hostingPort(), 0);
    reopened.closeHostedCampaign();
    QVERIFY(!reopened.hostedCampaignOpen());
    QVERIFY(reopened.activeName().isEmpty());
    QCOMPARE(reopened.hostedCampaigns().size(), 1);
    QCOMPARE(reopened.hostedCampaigns().front().toMap().value(QStringLiteral("name")).toString(), name);
}

void SessionControllerTest::removesOnlySelectedHostedCampaign()
{
    QTemporaryDir data;
    QTemporaryDir trash;
    QVERIFY(data.isValid() && trash.isValid());
    bool acceptsMove = false;
    int attempts = 0;
    SessionController controller(data.path(), [&](const QString &path)
    {
        ++attempts;
        return acceptsMove && QDir().rename(path, trash.filePath(QFileInfo(path).fileName()));
    });
    const auto name = QStringLiteral("Città di vetro");
    QVERIFY(controller.createHostedCampaign(name));
    QVERIFY(controller.createHostedCampaign(name));
    const auto selected = controller.hostedCampaigns().at(1).toMap();
    const auto id = selected.value(QStringLiteral("id")).toString();
    const auto code = selected.value(QStringLiteral("code")).toString();
    const auto survivor = controller.hostedCampaigns().at(0).toMap().value(QStringLiteral("id")).toString();
    const auto path = data.filePath(id);
    QFile archive(QDir(path).filePath(QStringLiteral("identities.json")));
    QVERIFY(archive.open(QIODevice::WriteOnly));
    QCOMPARE(archive.write("identity archive"), 16);
    archive.close();

    QVERIFY(!controller.trashHostedCampaign(id, name.toLower(), code));
    QVERIFY(!controller.trashHostedCampaign(id, name, QStringLiteral("bad")));
    controller.openHostedCampaign(1);
    QVERIFY(controller.hostedCampaignOpen());
    QVERIFY(!controller.trashHostedCampaign(id, name, code));
    controller.closeHostedCampaign();

    for (const auto &lockPath : {path + QStringLiteral(".hosting.lock")})
    {
        QLockFile lock(lockPath);
        QVERIFY(lock.tryLock());
        QVERIFY(!controller.trashHostedCampaign(id, name, code));
    }
    QCOMPARE(attempts, 0);

    QVERIFY(!controller.trashHostedCampaign(id, name, code));
    QCOMPARE(attempts, 1);
    QCOMPARE(controller.hostedCampaigns().size(), 2);
    QVERIFY(archive.exists());

    acceptsMove = true;
    QVERIFY2(controller.trashHostedCampaign(id, name, code), qPrintable(controller.errorMessage()));
    QCOMPARE(attempts, 2);
    QVERIFY(!QFileInfo::exists(path));
    QVERIFY(QFileInfo::exists(trash.filePath(id + QStringLiteral("/campaign.json"))));
    QVERIFY(QFileInfo::exists(trash.filePath(id + QStringLiteral("/identities.json"))));
    QVERIFY(QFileInfo::exists(data.filePath(survivor + QStringLiteral("/campaign.json"))));
    SessionController reopened(data.path());
    QCOMPARE(reopened.hostedCampaigns().size(), 1);
    QCOMPARE(reopened.hostedCampaigns().front().toMap().value(QStringLiteral("id")).toString(), survivor);
}

void SessionControllerTest::forgetsOnlySelectedMembership()
{
    QTemporaryDir data;
    QVERIFY(data.isValid());
    const auto first = data.filePath(QStringLiteral("first.json"));
    const auto second = data.filePath(QStringLiteral("second.json"));
    const auto writeMembership = [](const QString &path, const QString &token)
    {
        QFile file(path);
        const auto bytes = QJsonDocument(QJsonObject{
            {QStringLiteral("name"), QStringLiteral("Campagna")},
            {QStringLiteral("address"), QStringLiteral("127.0.0.1:42500")},
            {QStringLiteral("code"), QStringLiteral("A7K2Q")},
            {QStringLiteral("token"), token}
        }).toJson();
        return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
    };
    QVERIFY(writeMembership(first, QStringLiteral("0123456789abcdef")));
    QVERIFY(writeMembership(second, QStringLiteral("fedcba9876543210")));
    SessionController controller(data.path());
    QCOMPARE(controller.campaigns().size(), 2);
    QVERIFY(!controller.forgetJoinedCampaign(QStringLiteral("../outside")));
    QVERIFY(writeMembership(second, QStringLiteral("0000000000000000")));
    QVERIFY(!controller.forgetJoinedCampaign(QStringLiteral("second")));
    QCOMPARE(controller.campaigns().size(), 2);
    QVERIFY(QFileInfo::exists(second));

    QVERIFY(controller.forgetJoinedCampaign(QStringLiteral("first")));
    QCOMPARE(controller.campaigns().size(), 1);
    QVERIFY(!QFileInfo::exists(first));
    SessionController reopened(data.path());
    QCOMPARE(reopened.campaigns().size(), 1);
    QCOMPARE(reopened.campaigns().front().toMap().value(QStringLiteral("id")).toString(), QStringLiteral("second"));
}

void SessionControllerTest::requiresExplicitConfirmationInCampaignList()
{
    QTemporaryDir data;
    QTemporaryDir trash;
    QVERIFY(data.isValid() && trash.isValid());
    QFile membership(data.filePath(QStringLiteral("joined.json")));
    QVERIFY(membership.open(QIODevice::WriteOnly));
    QVERIFY(membership.write(R"({"name":"Remota","address":"127.0.0.1:42500","code":"A7K2Q","token":"0123456789abcdef"})") > 0);
    membership.close();
    SessionController controller(data.path(), [&](const QString &path)
    {
        return QDir().rename(path, trash.filePath(QFileInfo(path).fileName()));
    });
    QVERIFY(controller.createHostedCampaign(QStringLiteral("La campagna")));
    QQuickView view;
    view.setInitialProperties({{QStringLiteral("controller"), QVariant::fromValue(&controller)}, {QStringLiteral("localName"), QStringLiteral("Marta")}});
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.resize(560, 440);
    view.setSource(QUrl(QStringLiteral("qrc:/qt/qml/Golarion/App/CampaignsPage.qml")));
    QVERIFY(view.rootObject());
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    const auto findItem = [&](const QString &name) -> QQuickItem *
    {
        auto items = view.contentItem()->childItems();
        while (!items.isEmpty())
        {
            auto *item = items.takeLast();
            if (item->objectName() == name) return item;
            items.append(item->childItems());
        }
        return nullptr;
    };
    auto *dialog = view.rootObject()->findChild<QObject *>(QStringLiteral("campaignRemovalDialog"));
    auto *hostedButton = findItem(QStringLiteral("trashHostedCampaignButton"));
    QVERIFY(dialog);
    QVERIFY(hostedButton);
    const auto click = [&](QQuickItem *button)
    {
        const auto center = QPointF(button->width() / 2, button->height() / 2);
        QTest::mouseClick(&view, Qt::LeftButton, Qt::NoModifier, button->mapToScene(center).toPoint());
    };

    click(hostedButton);
    QTRY_VERIFY(dialog->property("opened").toBool());
    auto *confirm = findItem(QStringLiteral("confirmCampaignRemoval"));
    auto *cancel = findItem(QStringLiteral("cancelCampaignRemoval"));
    auto *name = findItem(QStringLiteral("campaignNameConfirmation"));
    QVERIFY(confirm && cancel && name);
    QTRY_VERIFY(dialog->property("opened").toBool() && cancel->hasActiveFocus());
    QVERIFY(!confirm->isEnabled());
    name->setProperty("text", QStringLiteral("Nome diverso"));
    QVERIFY(!confirm->isEnabled());
    QVERIFY(!controller.hostedCampaignOpen());
    click(cancel);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QCOMPARE(controller.hostedCampaigns().size(), 1);

    click(hostedButton);
    QTRY_VERIFY(dialog->property("opened").toBool());
    auto *copyName = findItem(QStringLiteral("copyHostedCampaignName"));
    QVERIFY(copyName && copyName->isVisible());
    QGuiApplication::clipboard()->setText(QStringLiteral("Testo precedente"));
    click(copyName);
    QCOMPARE(QGuiApplication::clipboard()->text(), QStringLiteral("La campagna"));
    QVERIFY(name->hasActiveFocus());
    QVERIFY(name->property("text").toString().isEmpty() && !confirm->isEnabled());
    QTest::keyClick(&view, Qt::Key_V, Qt::ControlModifier);
    QTRY_VERIFY(confirm->isEnabled());
    click(confirm);
    QTRY_VERIFY(controller.hostedCampaigns().isEmpty() && !dialog->property("visible").toBool());

    auto *joinedButton = findItem(QStringLiteral("forgetJoinedCampaignButton"));
    QVERIFY(joinedButton);
    click(joinedButton);
    QTRY_VERIFY(dialog->property("opened").toBool() && cancel->hasActiveFocus());
    QVERIFY(!copyName->isVisible());
    QVERIFY(!name->isVisible() && confirm->isEnabled());
    QTest::keyClick(&view, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QVERIFY(membership.exists());
    click(joinedButton);
    QTRY_VERIFY(dialog->property("opened").toBool());
    click(confirm);
    QTRY_VERIFY(controller.campaigns().isEmpty());
    QVERIFY(!membership.exists());
}

void SessionControllerTest::editsParticipantPermissionsOnSave()
{
    QTemporaryDir data;
    QVERIFY(data.isValid());
    SessionController host(data.filePath(QStringLiteral("host")));
    SessionController delegate(data.filePath(QStringLiteral("delegate")));
    SessionController player(data.filePath(QStringLiteral("player")));
    SheetController sheet;
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("sessionController"), QVariant::fromValue(&host)},
        {QStringLiteral("sheetController"), QVariant::fromValue(&sheet)}});
    engine.loadFromModule("Golarion.App", "Main");
    QVERIFY(!engine.rootObjects().isEmpty());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().front());
    QVERIFY(window && QTest::qWaitForWindowExposed(window));
    auto *dialog = window->findChild<QObject *>(QStringLiteral("participantPermissionsDialog"));
    QVERIFY(dialog);

    QVERIFY(host.createHostedCampaign(QStringLiteral("Campagna")));
    host.openHostedCampaign(0);
    host.startHosting(0, QStringLiteral("Daniele"));
    QTRY_VERIFY(host.hostingPort() > 0);
    const auto address = QStringLiteral("127.0.0.1:%1").arg(host.hostingPort());
    delegate.enter(address, host.inviteCode(), -1, QStringLiteral("Marta"));
    player.enter(address, host.inviteCode(), -1, QStringLiteral("Giulia"));
    QTRY_COMPARE(host.participants().size(), 3);
    QTRY_COMPARE(delegate.participants().size(), 3);

    const auto allowedRows = [&]
    {
        QStringList names;
        for (const auto &row : delegate.participants())
        {
            const auto participant = row.toMap();
            if (participant.value(QStringLiteral("canEditPermissions")).toBool())
                names.append(participant.value(QStringLiteral("displayName")).toString());
        }
        return names;
    };
    QVERIFY(allowedRows().isEmpty());
    const auto findItem = [&](const QString &text, const QString &objectName = {}) -> QQuickItem *
    {
        auto items = window->contentItem()->childItems();
        while (!items.isEmpty())
        {
            auto *item = items.takeLast();
            if (item->isVisible() && item->property("text").toString() == text &&
                (objectName.isEmpty() || item->objectName() == objectName)) return item;
            items.append(item->childItems());
        }
        return nullptr;
    };
    const auto click = [&](QQuickItem *item)
    {
        QVERIFY(item);
        // An RPC reply can make controls visible before the next QML layout pass.
        QList<QQuickItem *> ancestors;
        for (auto *parent = item->parentItem(); parent; parent = parent->parentItem()) ancestors.prepend(parent);
        for (auto *parent : ancestors) parent->ensurePolished();
        QVERIFY(item->width() > 0 && item->height() > 0);
        const auto center = QPointF(item->width() / 2, item->height() / 2);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, item->mapToScene(center).toPoint());
    };
    const auto open = [&](int expectedMask)
    {
        click(findItem(QStringLiteral("Marta"), QStringLiteral("participantRow")));
        QTRY_VERIFY(dialog->property("opened").toBool());
        QTRY_COMPARE(dialog->property("loadedMask").toInt(), expectedMask);
    };
    QVERIFY(findItem(QStringLiteral("Daniele"), QStringLiteral("participantRow")));
    QVERIFY(!findItem(QStringLiteral("Daniele"), QStringLiteral("participantRow"))->isEnabled());
    const int playerMask = host.presetMask("player");
    open(playerMask);
    QVERIFY(findItem(QStringLiteral("Salva")));
    QVERIFY(!findItem(QStringLiteral("Salva"))->isEnabled());
    click(findItem(QStringLiteral("Gestire i permessi")));
    QTRY_COMPARE(dialog->property("draftMask").toInt(), playerMask | 32);
    click(findItem(QStringLiteral("Annulla")));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QVERIFY(allowedRows().isEmpty());

    open(playerMask);
    click(findItem(QStringLiteral("Importare immagini")));
    click(findItem(QStringLiteral("Gestire i permessi")));
    QTRY_COMPARE(dialog->property("draftMask").toInt(), playerMask | 96);
    click(findItem(QStringLiteral("Salva")));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_COMPARE(allowedRows(), QStringList{QStringLiteral("Giulia")});
    open(playerMask | 96);

    const auto campaignId = host.hostedCampaigns().front().toMap().value(QStringLiteral("id")).toString();
    const auto archive = data.filePath(QStringLiteral("host/%1/identity/permissions.json").arg(campaignId));
    const auto backup = archive + QStringLiteral(".backup");
    QVERIFY(QFile::rename(archive, backup));
    QVERIFY(QDir().mkdir(archive));
    click(findItem(QStringLiteral("Gestire la libreria")));
    click(findItem(QStringLiteral("Salva")));
    QTRY_VERIFY(!dialog->property("requestError").toString().isEmpty());
    QVERIFY(dialog->property("visible").toBool());
    QCOMPARE(dialog->property("draftMask").toInt(), playerMask | 104);
    QVERIFY(QDir().rmdir(archive));
    QVERIFY(QFile::rename(backup, archive));
    click(findItem(QStringLiteral("Salva")));
    QTRY_VERIFY(!dialog->property("visible").toBool());

    open(playerMask | 104);
    QTRY_VERIFY(delegate.canManageSheets());
    click(findItem(QStringLiteral("Gestire la libreria")));
    click(findItem(QStringLiteral("Salva")));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(!delegate.canManageSheets());
    open(playerMask | 96);
    host.stopHosting();
    QTRY_VERIFY(!dialog->property("visible").toBool());
}

void SessionControllerTest::sessionSheetTreeMenu()
{
    QTemporaryDir data;
    SessionController host(data.filePath("host")), player(data.filePath("player"));
    QVERIFY(host.createHostedCampaign("Campagna"));
    host.openHostedCampaign(0);
    host.startHosting(0, "Marta");
    QTRY_VERIFY(host.hostingPort() && host.canManageSheets() && host.sheetList().contains("folders"));
    QQuickView view;
    view.setInitialProperties({{"controller", QVariant::fromValue(&host)}});
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.resize(400, 240);
    view.setSource(QUrl("qrc:/qt/qml/Golarion/App/SessionSheetsPanel.qml"));
    QVERIFY(view.rootObject());
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    auto *menu = view.rootObject()->findChild<QObject *>("sheetCreationMenu");
    auto *sheetMenu = view.rootObject()->findChild<QObject *>("sheetActionsMenu");
    auto *heading = view.rootObject()->findChild<QQuickItem *>("sheetTreeRoot");
    auto *createFolder = view.rootObject()->findChild<QObject *>("createFolderAction");
    auto *dialog = view.rootObject()->findChild<QObject *>("sheetNameDialog");
    auto *name = view.rootObject()->findChild<QObject *>("sheetNameInput");
    QVERIFY(menu && sheetMenu && heading && createFolder && dialog && name);
    QTest::mouseClick(&view, Qt::RightButton, {}, {3, 3});
    QVERIFY(!menu->property("visible").toBool() && !sheetMenu->property("visible").toBool());
    const auto headingCenter = heading->mapToScene({heading->width() / 2, heading->height() / 2}).toPoint();
    QTest::mouseClick(&view, Qt::RightButton, {}, headingCenter);
    QTRY_VERIFY(menu->property("visible").toBool());
    QCOMPARE(menu->property("count").toInt(), 4); // Delete is hidden on the root.
    auto *importImage = view.rootObject()->findChild<QObject *>("importImageAction");
    QVERIFY(importImage && importImage->property("visible").toBool());
    auto *deleteFolder = view.rootObject()->findChild<QObject *>("deleteSessionFolderAction");
    QVERIFY(deleteFolder && !deleteFolder->property("visible").toBool());
    QVERIFY(!sheetMenu->property("visible").toBool());
    QVERIFY(view.rootObject()->property("destination").toString().isEmpty());
    auto *editAccess = view.rootObject()->findChild<QObject *>("editSheetAccessAction");
    QVERIFY(editAccess && !editAccess->property("visible").toBool());
    QVERIFY(QMetaObject::invokeMethod(createFolder, "click"));
    QTRY_VERIFY(dialog->property("visible").toBool());
    name->setProperty("text", QStringLiteral("Alleati"));
    QTest::keyClick(&view, Qt::Key_Return);
    QTRY_COMPARE(host.sheetList().value("folders").toList().size(), 1);
    const auto id = host.sheetList().value("folders").toList().first().toMap().value("id").toString();
    const auto folderRow = [&]() -> QQuickItem * {
        auto items = view.rootObject()->childItems();
        while (!items.isEmpty())
        {
            auto *item = items.takeLast();
            if (item->objectName() == "sessionTreeRow" && item->property("text").toString().endsWith("Alleati")) return item;
            items.append(item->childItems());
        }
        return nullptr;
    };
    QTRY_VERIFY(folderRow());
    QTest::mouseClick(&view, Qt::RightButton, {}, folderRow()->mapToScene({15, folderRow()->height() / 2}).toPoint());
    QTRY_VERIFY(menu->property("visible").toBool());
    QCOMPARE(view.rootObject()->property("destination").toString(), id);
    QVERIFY(!editAccess->property("visible").toBool());
    auto *create = view.rootObject()->findChild<QObject *>("createSheetAction");
    QVERIFY(create);
    QVERIFY(QMetaObject::invokeMethod(create, "click"));
    QTRY_VERIFY(dialog->property("visible").toBool());
    name->setProperty("text", QStringLiteral("Merisiel"));
    QTest::keyClick(&view, Qt::Key_Return);
    QTRY_COMPARE(host.sheetList().value("sheets").toList().size(), 1);
    QCOMPARE(host.sheetList().value("sheets").toList().first().toMap().value("folderId").toString(), id);
    const auto imagePath = data.filePath("Mappa.png");
    QImage map(1, 1, QImage::Format_RGB32);
    map.fill(Qt::black);
    QVERIFY(map.save(imagePath));
    host.importSessionImage(QUrl::fromLocalFile(data.filePath("missing.png")), id);
    QTRY_VERIFY(host.errorMessage().startsWith(QStringLiteral("Importazione non riuscita")));
    host.importSessionImage(QUrl::fromLocalFile(imagePath), id);
    QTRY_COMPARE(host.sheetList().value("images").toList().size(), 1);
    QCOMPARE(host.sheetList().value("images").toList().first().toMap().value("folderId").toString(), id);
    auto *removal = view.rootObject()->findChild<QObject *>("deleteEntryDialog");
    QVERIFY(removal);
    for (bool confirm : {false, true})
    {
        auto *folder = folderRow();
        QVERIFY(folder);
        folder->parentItem()->ensurePolished();
        QTest::mouseClick(&view, Qt::RightButton, {}, folder->mapToScene({15, folder->height() / 2}).toPoint());
        QTRY_VERIFY(deleteFolder->property("visible").toBool());
        QVERIFY(QMetaObject::invokeMethod(deleteFolder, "click"));
        QTRY_VERIFY(removal->property("visible").toBool());
        QVERIFY(QMetaObject::invokeMethod(removal, confirm ? "accept" : "reject"));
        if (!confirm) QCOMPARE(host.sheetList().value("sheets").toList().size(), 1);
    }
    QTRY_VERIFY(host.sheetList().value("folders").toList().isEmpty() && host.sheetList().value("sheets").toList().isEmpty());
    player.enter(QStringLiteral("127.0.0.1:%1").arg(host.hostingPort()), host.inviteCode(), -1, "Giulia");
    QTRY_VERIFY(player.sheetList().contains("folders"));
    QVERIFY(!player.canManageSheets());
    view.rootObject()->setProperty("controller", QVariant::fromValue(&player));
    QTest::mouseClick(&view, Qt::RightButton, {}, headingCenter);
    QVERIFY(!menu->property("visible").toBool() && !sheetMenu->property("visible").toBool());
    QVERIFY(!player.canImportImages() && !importImage->property("visible").toBool());
    player.moveSessionEntry(id, {});
    QVERIFY(player.errorMessage().contains("permesso"));
}

void SessionControllerTest::editsLibraryAccess()
{
    QTemporaryDir data;
    SessionController host(data.filePath("host")), player(data.filePath("player"));
    QVERIFY(host.createHostedCampaign("Campagna"));
    host.openHostedCampaign(0);
    host.startHosting(0, "Marta");
    QTRY_VERIFY(host.hostingPort() && host.canManageSheets());
    host.createSessionSheet("Merisiel", {});
    QTRY_COMPARE(host.sheetList().value("sheets").toList().size(), 1);
    const auto id = host.sheetList().value("sheets").toList().first().toMap().value("id").toString();
    player.enter(QStringLiteral("127.0.0.1:%1").arg(host.hostingPort()), host.inviteCode(), -1, "Giulia");
    QTRY_COMPARE(host.participants().size(), 2);
    QTRY_VERIFY(player.sheetList().contains("sheets"));
    QVERIFY(player.sheetList().value("sheets").toList().isEmpty());

    QQuickView view;
    view.setInitialProperties({{"controller", QVariant::fromValue(&host)}});
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.resize(480, 400);
    view.setSource(QUrl("qrc:/qt/qml/Golarion/App/SessionSheetsPanel.qml"));
    QVERIFY(view.rootObject());
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    auto *root = view.rootObject();
    auto *action = root->findChild<QObject *>("editSheetAccessAction");
    auto *sheetMenu = root->findChild<QObject *>("sheetActionsMenu");
    auto *folderMenu = root->findChild<QObject *>("sheetCreationMenu");
    auto *dialog = root->findChild<QObject *>("sheetAccessDialog");
    auto *target = root->findChild<QObject *>("sheetAccessPlayer");
    auto *choice = root->findChild<QObject *>("sheetAccessChoice");
    auto *apply = root->findChild<QObject *>("applySheetAccess");
    QVERIFY(action && sheetMenu && folderMenu && dialog && target && choice && apply);
    QString fileName = QStringLiteral("Merisiel");
    const auto rightClickFile = [&] {
        auto items = root->childItems();
        while (!items.isEmpty())
        {
            auto *item = items.takeLast();
            if (item->objectName() == "sessionTreeRow" && item->property("text").toString().endsWith(fileName))
            {
                item->parentItem()->ensurePolished();
                QTest::mouseClick(&view, Qt::RightButton, {}, item->mapToScene({20, item->height() / 2}).toPoint());
                return;
            }
            items.append(item->childItems());
        }
        QFAIL("Library file row missing");
    };
    const auto assign = [&](int index) {
        rightClickFile();
        const auto files = host.sheetList().value(fileName == "Merisiel" ? "sheets" : "images").toList();
        QCOMPARE(root->property("contextFileId").toString(), files.front().toMap().value("id").toString());
        QTRY_VERIFY(sheetMenu->property("visible").toBool());
        QCOMPARE(sheetMenu->property("count").toInt(), 2);
        QVERIFY(!folderMenu->property("visible").toBool());
        QTRY_VERIFY(action->property("visible").toBool());
        QVERIFY(QMetaObject::invokeMethod(action, "click"));
        QTRY_VERIFY(dialog->property("visible").toBool());
        QCOMPARE(target->property("count").toInt(), 1);
        QCOMPARE(choice->property("currentIndex").toInt(), -1);
        QVERIFY(!apply->property("enabled").toBool());
        QVERIFY(QMetaObject::invokeMethod(target, "activated", Q_ARG(int, 0)));
        QCOMPARE(target->property("displayText").toString(), QStringLiteral("Giulia"));
        QVERIFY(choice->setProperty("currentIndex", index));
        QVERIFY(apply->property("enabled").toBool());
        QVERIFY(QMetaObject::invokeMethod(apply, "click"));
        QTRY_VERIFY(!dialog->property("visible").toBool());
    };
    assign(0); // Read only.
    QTRY_COMPARE(player.sheetList().value("sheets").toList().size(), 1);
    QSignalSpy opened(&player, &SessionController::sessionSheetReady);
    player.openSessionSheet(id);
    QTRY_COMPARE(opened.count(), 1);
    const QPointer<SheetController> presenter = opened.first().at(1).value<SheetController *>();
    QVERIFY(presenter && !presenter->sessionWritable());
    root->setProperty("controller", QVariant::fromValue(&player));
    rightClickFile();
    QVERIFY(!action->property("visible").toBool());
    player.setSessionLibraryAccess(id, player.participants().last().toMap().value("userId").toString(), SessionController::LibraryAccessChoice::ReadWrite);
    QVERIFY(player.errorMessage().contains("permesso"));
    root->setProperty("controller", QVariant::fromValue(&host));
    assign(1); // Read and write.
    QTRY_VERIFY(presenter && presenter->sessionWritable());
    assign(2); // Revoke.
    QTRY_VERIFY(player.sheetList().value("sheets").toList().isEmpty());
    QTRY_VERIFY(!presenter);

    fileName = QStringLiteral("Mappa.png");
    const auto path = data.filePath(fileName);
    QImage map(1, 1, QImage::Format_RGB32);
    map.fill(Qt::black);
    QVERIFY(map.save(path));
    host.importSessionImage(QUrl::fromLocalFile(path), {});
    QTRY_COMPARE(host.sheetList().value("images").toList().size(), 1);
    assign(0);
    QTRY_COMPARE(player.sheetList().value("images").toList().size(), 1);
    assign(2);
    QTRY_VERIFY(player.sheetList().value("images").toList().isEmpty());
    rightClickFile();
    auto *deleteFile = root->findChild<QObject *>("deleteSessionFileAction");
    auto *removal = root->findChild<QObject *>("deleteEntryDialog");
    QVERIFY(deleteFile && removal);
    QTRY_VERIFY(deleteFile->property("visible").toBool());
    QVERIFY(QMetaObject::invokeMethod(deleteFile, "click"));
    QTRY_VERIFY(removal->property("visible").toBool());
    QCOMPARE(removal->property("title").toString(), QStringLiteral("Elimina immagine"));
    QVERIFY(QMetaObject::invokeMethod(removal, "accept"));
    QTRY_VERIFY(host.sheetList().value("images").toList().isEmpty());
    QVERIFY(host.errorMessage().isEmpty());
}

void SessionControllerTest::dragsSessionSheetEntries()
{
    QTemporaryDir data;
    SessionController host(data.path());
    QVERIFY(host.createHostedCampaign("Campagna"));
    host.openHostedCampaign(0);
    host.startHosting(0, "Marta");
    QTRY_VERIFY(host.canManageSheets());
    host.createSessionFolder("Alleati", {});
    host.createSessionFolder("Gruppo", {});
    host.createSessionSheet("Merisiel", {});
    QTRY_COMPARE(host.sheetList().value("folders").toList().size(), 2);
    QTRY_COMPARE(host.sheetList().value("sheets").toList().size(), 1);
    QQuickView view;
    view.setInitialProperties({{"controller", QVariant::fromValue(&host)}});
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.resize(440, 340);
    view.setSource(QUrl("qrc:/qt/qml/Golarion/App/SessionSheetsPanel.qml"));
    QVERIFY(view.rootObject());
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    const auto row = [&](const QString &name) -> QQuickItem * {
        auto items = view.rootObject()->childItems();
        while (!items.isEmpty())
        {
            auto *item = items.takeLast();
            if (item->objectName() == "sessionTreeRow" && item->property("text").toString().endsWith(name)) return item;
            items.append(item->childItems());
        }
        return nullptr;
    };
    const auto entry = [&](const char *list, const QString &name) -> QVariantMap {
        for (const auto &value : host.sheetList().value(list).toList())
            if (value.toMap().value("name").toString() == name) return value.toMap();
        return {};
    };
    const auto drag = [&](QQuickItem *from, QQuickItem *to, bool valid = true) {
        QVERIFY(from && to);
        from->parentItem()->ensurePolished(); // Repeater rows can change before the next layout frame.
        const auto start = from->mapToScene({70, from->height() / 2}).toPoint();
        const auto end = to->mapToScene({70, to->height() / 2}).toPoint();
        QTest::mousePress(&view, Qt::LeftButton, {}, start);
        QTest::mouseMove(&view, start + QPoint(24, 0));
        QTest::mouseMove(&view, start + QPoint(32, 0));
        QTRY_COMPARE(view.rootObject()->property("draggedRow").value<QQuickItem *>(), from);
        QTest::mouseMove(&view, end);
        QTRY_COMPARE(view.rootObject()->property("dropTarget").value<QQuickItem *>(), valid ? to : nullptr);
        QTest::mouseRelease(&view, Qt::LeftButton, {}, end);
        QTRY_VERIFY(!view.rootObject()->property("draggedRow").value<QQuickItem *>());
    };
    const auto allies = entry("folders", "Alleati").value("id").toString();
    const auto group = entry("folders", "Gruppo").value("id").toString();
    QSignalSpy opened(&host, &SessionController::sessionSheetReady);
    drag(row("Merisiel"), row("Gruppo"));
    QTRY_COMPARE(entry("sheets", "Merisiel").value("folderId").toString(), group);
    drag(row("Gruppo"), row("Alleati"));
    QTRY_COMPARE(entry("folders", "Gruppo").value("parentId").toString(), allies);
    QCOMPARE(entry("sheets", "Merisiel").value("folderId").toString(), group);
    drag(row("Alleati"), row("Gruppo"), false); // A descendant is not a destination.
    auto *root = view.rootObject()->findChild<QQuickItem *>("sheetTreeRoot");
    drag(row("Gruppo"), root);
    QTRY_VERIFY(entry("folders", "Gruppo").value("parentId").toString().isEmpty());
    QVERIFY(host.errorMessage().isEmpty());
    QVERIFY(entry("folders", "Alleati").value("parentId").toString().isEmpty());
    drag(row("Merisiel"), root);
    QTRY_VERIFY(entry("sheets", "Merisiel").value("folderId").toString().isEmpty());
    const auto path = data.filePath("Mappa.png");
    QImage map(1, 1, QImage::Format_RGB32);
    map.fill(Qt::black);
    QVERIFY(map.save(path));
    host.importSessionImage(QUrl::fromLocalFile(path), {});
    QTRY_VERIFY(row("Mappa.png"));
    drag(row("Mappa.png"), row("Gruppo"));
    QTRY_COMPARE(entry("images", "Mappa.png").value("folderId").toString(), group);
    drag(row("Mappa.png"), root);
    QTRY_VERIFY(entry("images", "Mappa.png").value("folderId").toString().isEmpty());
    QCOMPARE(opened.count(), 0);
}

void SessionControllerTest::opensCatalogFromHome()
{
    QTemporaryDir directory;
    QVERIFY(QDir().mkpath(directory.filePath("sources/feat-library")));
    QVERIFY(QDir().mkpath(directory.filePath("sources/race-library/races")));
    QFile race(directory.filePath("sources/race-library/races/reptoid.json"));
    QVERIFY(race.open(QIODevice::WriteOnly));
    race.write(R"({"id":"reptoid","name":"Rettiloide","description":"Testo italiano","sourceDescription":"First line.\nSecond line.\nThird line.\nFourth line.\nFifth line.","heritages":[{"name":"Retaggio","description":"Descrizione","sourceName":"Heritage","sourceDescription":"Description"}],"favoredClassDescriptions":[{"name":"Bardo","description":"Descrizione","sourceName":"Bard","sourceDescription":"Description"}]})");
    race.close();
    SessionController session(directory.filePath("sessions"));
    SheetController sheet;
    CatalogEditor catalog(directory.filePath("sources"), directory.filePath("runtime"));
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{"sessionController", QVariant::fromValue(&session)}, {"sheetController", QVariant::fromValue(&sheet)},
        {"catalogEditor", QVariant::fromValue(&catalog)}});
    engine.loadFromModule("Golarion.App", "Main");
    QVERIFY(!engine.rootObjects().isEmpty());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QVERIFY(window && QTest::qWaitForWindowExposed(window));
    const auto find = [&](const QString &name) -> QQuickItem * {
        auto items = window->contentItem()->childItems();
        while (!items.empty())
        {
            auto *item = items.takeLast();
            if (item->objectName() == name && item->isVisible()) return item;
            items.append(item->childItems());
        }
        return nullptr;
    };
    const auto click = [&](const char *name) {
        auto *button = find(name);
        QVERIFY2(button && button->isVisible() && button->isEnabled(), name);
        const auto center = button->mapToScene({button->width() / 2, button->height() / 2});
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, center.toPoint());
    };
    QVERIFY(QDir().mkpath(directory.filePath("sources/class-library/classes")));
    const QDir classes(QFINDTESTDATA("../../../core/sheet/resources/class-library/classes"));
    const auto definitions = classes.entryList({"*.json"}, QDir::Files);
    QCOMPARE(definitions.size(), 44);
    for (const auto &file : definitions)
        QVERIFY2(QFile::copy(classes.filePath(file), directory.filePath("sources/class-library/classes/" + file)), qPrintable(file));
    const auto optionSets = directory.filePath("sources/class-library/options");
    QVERIFY(QDir().mkpath(optionSets));
    for (const QString &file : {QStringLiteral("witch.hexes.json"), QStringLiteral("witch.majorHexes.json"), QStringLiteral("witch.grandHexes.json")})
        QVERIFY(QFile::copy(classes.filePath("../options/" + file), optionSets + "/" + file));
    const QDir spells(QFINDTESTDATA("../../../core/sheet/resources/spell-library"));
    for (const QString &file : {QStringLiteral("m/magicMissile.json"), QStringLiteral("i/invisibility.json"), QStringLiteral("f/fireball.json"), QStringLiteral("b/blasphemy.json")})
    {
        const auto target = directory.filePath("sources/spell-library/" + file);
        QVERIFY(QDir().mkpath(QFileInfo(target).absolutePath()));
        QVERIFY(QFile::copy(spells.filePath(file), target));
    }
    const QDir feats(QFINDTESTDATA("../../../core/sheet/resources/feat-library"));
    for (const QString &file : {QStringLiteral("c/cleave.json"), QStringLiteral("p/powerAttack.json"), QStringLiteral("p/powerAttackMythic.json"), QStringLiteral("t/toughness.json")})
    {
        const auto target = directory.filePath("sources/feat-library/" + file);
        QVERIFY(QDir().mkpath(QFileInfo(target).absolutePath()));
        QVERIFY(QFile::copy(feats.filePath(file), target));
    }
    click("openWiki");
    click("openWikiArchetypes");
    QTRY_VERIFY(find("wikiArchetypeSearch"));
    find("wikiArchetypeSearch")->setProperty("text", "Arciere");
    QTRY_VERIFY(find("wikiArchetype_fighter_archer"));
    click("wikiArchetype_fighter_archer");
    QTRY_VERIFY(find("wikiArchetypeTitle"));
    QCOMPARE(find("wikiArchetypeTitle")->property("text").toString(), "Arciere");
    click("wikiArchetypeEnglish");
    QCOMPARE(find("wikiArchetypeTitle")->property("text").toString(), "Archer");
    QVERIFY(find("wikiArchetypeFeature_bravery"));
    click("navigateBack");
    QCOMPARE(find("wikiArchetypeSearch")->property("text").toString(), "Arciere");
    click("navigateBack");
    click("openWikiFeats");
    QTRY_VERIFY(find("wikiFeatList"));
    QVERIFY(find("wikiFeatList")->property("count").toInt() > 3);
    find("wikiFeatSearch")->setProperty("text", "Incalzare");
    QTRY_VERIFY(find("wikiFeat_cleave"));
    click("wikiFeat_cleave");
    QTRY_VERIFY(find("wikiFeatFact1"));
    QVERIFY(find("wikiFeatFact1")->property("text").toString().contains(">Attacco Poderoso</a>"));
    click("wikiFeatEnglish");
    QVERIFY(find("wikiFeatFact1")->property("text").toString().contains(">Power Attack</a>"));
    auto *prerequisites = find("wikiFeatFact1");
    bool followedFeat = false;
    for (int x = 0; x < prerequisites->width(); ++x)
    {
        const auto y = prerequisites->height() / 2;
        QString link;
        QVERIFY(QMetaObject::invokeMethod(prerequisites, "linkAt", Q_RETURN_ARG(QString, link), Q_ARG(qreal, x), Q_ARG(qreal, y)));
        if (link != "feat:powerAttack") continue;
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, prerequisites->mapToScene({qreal(x), y}).toPoint());
        followedFeat = true;
        break;
    }
    QVERIFY(followedFeat);
    QTRY_COMPARE(find("wikiFeatTitle")->property("text").toString(), "Power Attack");
    click("navigateBack");
    QTRY_COMPARE(find("wikiFeatTitle")->property("text").toString(), "Cleave");
    click("navigateBack");
    find("wikiFeatSearch")->setProperty("text", "Attacco Poderoso");
    QTRY_VERIFY(find("wikiFeat_powerAttack"));
    click("wikiFeat_powerAttack");
    QTRY_VERIFY(find("wikiFeatFact1"));
    QVERIFY(find("wikiFeatFact1")->property("text").toString().contains("Forza 13"));
    click("wikiFeatEnglish");
    QCOMPARE(find("wikiFeatTitle")->property("text").toString(), "Power Attack");
    click("navigateBack");
    find("wikiFeatSearch")->setProperty("text", "Attacco Poderoso (mitico)");
    QTRY_VERIFY(find("wikiFeat_powerAttackMythic"));
    click("wikiFeat_powerAttackMythic");
    QTRY_VERIFY(find("wikiFeatFact1"));
    QVERIFY(find("wikiFeatFact1")->property("text").toString().contains(">Attacco Poderoso</a>"));
    click("wikiFeatEnglish");
    QCOMPARE(find("wikiFeatTitle")->property("text").toString(), "Power Attack, Mythic");
    QVERIFY(find("wikiFeatDescription")->property("text").toString().contains("critical hit"));
    click("navigateBack");
    find("wikiFeatSearch")->setProperty("text", "Robustezza");
    QTRY_VERIFY(find("wikiFeat_toughness"));
    click("wikiFeat_toughness");
    QTRY_VERIFY(find("wikiFeatDescription"));
    QVERIFY(find("wikiFeatDescription")->property("text").toString().contains("Dado Vita"));
    QVERIFY(!find("wikiFeatFact1"));
    click("navigateBack");
    click("navigateBack");
    click("openWikiSpells");
    QTRY_VERIFY(find("wikiSpellList"));
    QCOMPARE(find("wikiSpellList")->property("count").toInt(), 4);
    find("wikiSpellSearch")->setProperty("text", "Palla di Fuoco");
    QTRY_VERIFY(find("wikiSpell_fireball"));
    click("wikiSpell_fireball");
    QTRY_VERIFY(find("wikiSpellDescription"));
    QVERIFY(find("wikiSpellDescription")->property("text").toString().contains("10d6"));
    click("navigateBack");
    find("wikiSpellSearch")->setProperty("text", "Blasfemia");
    QTRY_VERIFY(find("wikiSpell_blasphemy"));
    click("wikiSpell_blasphemy");
    QTRY_VERIFY(find("wikiSpellDescription"));
    QVERIFY(find("wikiSpellDescription")->property("text").toString().contains("| DV |"));
    click("wikiSpellEnglish");
    QVERIFY(find("wikiSpellDescription")->property("text").toString().contains("| HD |"));
    click("navigateBack");
    find("wikiSpellSearch")->setProperty("text", "Dardo Incantato");
    QTRY_VERIFY(find("wikiSpell_magicMissile"));
    click("wikiSpell_magicMissile");
    QTRY_VERIFY(find("wikiSpellTitle"));
    QCOMPARE(find("wikiSpellTitle")->property("text").toString(), "Dardo Incantato");
    QVERIFY(find("wikiSpellDescription")->property("text").toString().contains("1d4+1"));
    QVERIFY(find("wikiSpellFact0")->property("text").toString().contains("Invocazione [forza]"));
    click("wikiSpellEnglish");
    QVERIFY(find("wikiSpellFact0")->property("text").toString().contains("Evocation [force]"));
    QCOMPARE(find("wikiSpellTitle")->property("text").toString(), "Magic Missile");
    QVERIFY(find("wikiSpellDescription")->property("text").toString().contains("force damage"));
    click("navigateBack");
    find("wikiSpellSearch")->setProperty("text", "invis");
    QTRY_COMPARE(find("wikiSpellList")->property("count").toInt(), 1);
    click("wikiSpell_invisibility");
    QTRY_VERIFY(find("wikiSpellDescription"));
    QVERIFY(find("wikiSpellDescription")->property("text").toString().contains("Furtività"));
    QVERIFY(find("wikiSpellFact2")->property("text").toString().contains("Inganno 2"));
    click("navigateBack");
    QCOMPARE(find("wikiSpellSearch")->property("text").toString(), "invis");
    click("navigateBack");
    click("openWikiClasses");
    QTRY_VERIFY(find("wikiClassList"));
    QCOMPARE(find("wikiClassList")->property("count").toInt(), 44);
    auto *classSearch = find("wikiClassSearch");
    QVERIFY(classSearch);
    classSearch->setProperty("text", "Guer");
    QTRY_VERIFY(find("wikiClass_fighter"));
    click("wikiClass_fighter");
    QTRY_VERIFY(find("wikiClassTitle"));
    QCOMPARE(find("wikiClassTitle")->property("text").toString(), "Guerriero");
    find("wikiClassArchetypeSearch")->setProperty("text", "Archer");
    QTRY_VERIFY(find("wikiClassArchetype_archer"));
    QVERIFY(QMetaObject::invokeMethod(find("wikiClassArchetype_archer"), "clicked"));
    QTRY_VERIFY(find("wikiArchetypeTitle"));
    QCOMPARE(find("wikiArchetypeTitle")->property("text").toString(), "Arciere");
    QVERIFY(QMetaObject::invokeMethod(find("wikiArchetypeFeature_bravery"), "clicked"));
    QTRY_VERIFY(find("wikiClassTitle"));
    QCOMPARE(find("wikiClassArchetypeSearch")->property("text").toString(), "Archer");
    QTRY_VERIFY(find("wikiFeature_bravery")->hasActiveFocus());
    auto *classViewport = find("wikiClassTitle")->parentItem();
    while (classViewport && !classViewport->property("contentY").isValid())
        classViewport = classViewport->parentItem();
    QVERIFY(classViewport);
    classViewport->setProperty("contentY", classViewport->property("originY"));

    auto *die = find("wikiClassDie");
    auto *summary = find("wikiClassSummary");
    auto *intro = find("wikiClassIntroduction");
    QVERIFY(die && summary && intro);
    QCOMPARE(die->property("source").toUrl().fileName(), QStringLiteral("die-d10.svg"));
    QTRY_COMPARE(die->property("status").toInt(), 1); // QQuickImage::Ready
    QVERIFY(find("wikiClassLevel1") && find("wikiClassLevel20"));
    const auto position = [](QQuickItem *item) { return item->mapToScene(QPointF()); };
    const auto initialSize = window->size();
    window->resize(1100, initialSize.height());
    QTRY_VERIFY(position(summary).x() >= position(intro).x() + intro->width());
    window->resize(660, initialSize.height());
    QTRY_VERIFY(position(summary).y() >= position(intro).y() + intro->height());
    window->resize(initialSize);
    click("wikiClassEnglish");
    QCOMPARE(find("wikiClassTitle")->property("text").toString(), "Fighter");
    auto *progression = find("wikiClassProgression");
    QVERIFY(progression);
    progression->setProperty("checked", true);
    QTRY_VERIFY(find("wikiProgressionRow20"));
    const auto followFeature = [&](const char *linkName, const char *targetName) {
        auto *link = find(linkName);
        auto *target = find(targetName);
        QVERIFY(link && target);
        auto *viewport = link->parentItem();
        while (viewport && !viewport->property("contentY").isValid()) viewport = viewport->parentItem();
        QVERIFY(viewport);
        viewport->setProperty("contentY", viewport->property("contentY").toReal() + link->mapToItem(viewport, QPointF()).y() - 24);
        QTest::qWait(30);
        click(linkName);
        QTRY_VERIFY2(target->hasActiveFocus(), linkName);
        const auto top = target->mapToItem(viewport, QPointF()).y();
        QVERIFY(top >= 0 && top < viewport->height());
    };
    followFeature("wikiFeatureLink_6_bravery", "wikiFeature_bravery");
    followFeature("wikiFeatureLink_6_bonusFeats", "wikiFeature_bonusFeats");
    followFeature("wikiFeatureLink_20_weaponMastery", "wikiFeature_weaponMastery");
    click("navigateBack");
    classSearch->setProperty("text", "Fattucchiere");
    QTRY_VERIFY(find("wikiClass_witch"));
    click("wikiClass_witch");
    QTRY_VERIFY(find("wikiFeatureBody_hex"));
    auto *hexBody = find("wikiFeatureBody_hex");
    QVERIFY(hexBody->property("text").toString().contains("Sceglie una <a href=\"option:witch.hexes\">fattura</a>"));
    QVERIFY(find("wikiFeatureBody_major-hex")->property("text").toString().contains("option:witch.majorHexes"));
    QVERIFY(find("wikiFeatureBody_grand-hex")->property("text").toString().contains("option:witch.grandHexes"));
    auto *hexViewport = hexBody->parentItem();
    while (hexViewport && !hexViewport->property("contentY").isValid()) hexViewport = hexViewport->parentItem();
    QVERIFY(hexViewport);
    hexViewport->setProperty("contentY", hexViewport->property("contentY").toReal() + hexBody->mapToItem(hexViewport, QPointF()).y() - 24);
    QTRY_VERIFY(hexBody->mapToItem(hexViewport, QPointF()).y() < hexViewport->height());
    bool clickedHex = false;
    for (int x = 0; x < hexBody->width(); ++x)
    {
        QString target;
        const qreal y = 8;
        QVERIFY(QMetaObject::invokeMethod(hexBody, "linkAt", Q_RETURN_ARG(QString, target), Q_ARG(qreal, x), Q_ARG(qreal, y)));
        if (target != "option:witch.hexes") continue;
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, hexBody->mapToScene({qreal(x), y}).toPoint());
        clickedHex = true;
        break;
    }
    QVERIFY(clickedHex);
    QTRY_VERIFY(find("wikiOptionSetList"));
    QCOMPARE(find("wikiOptionSetTitle")->property("text").toString(), "Fatture");
    QCOMPARE(find("wikiOptionSetList")->property("count").toInt(), 24);
    auto *optionSearch = find("wikiOptionSearch");
    QVERIFY(optionSearch);
    QCOMPARE(optionSearch->property("placeholderText").toString(), "Cerca una fattura…");
    auto *firstHex = find("wikiOptionToggle_option.9bce41bae630");
    QVERIFY(firstHex && !firstHex->property("checked").toBool());
    click("wikiOptionToggle_option.9bce41bae630");
    QVERIFY(firstHex->property("checked").toBool());
    optionSearch->setProperty("text", "calder");
    QTRY_COMPARE(find("wikiOptionSetList")->property("count").toInt(), 1);
    QTRY_VERIFY(find("wikiOptionToggle_option.48f30914c6b5"));
    click("wikiOptionToggle_option.48f30914c6b5");
    QVERIFY(find("wikiOptionToggle_option.48f30914c6b5")->property("checked").toBool());
    optionSearch->setProperty("text", "avvizz");
    QTRY_VERIFY(find("wikiOptionToggle_option.9bce41bae630"));
    QVERIFY(find("wikiOptionToggle_option.9bce41bae630")->property("checked").toBool());
    optionSearch->setProperty("text", "Polmone");
    QTRY_VERIFY(find("wikiOptionToggle_option.f7742137df43"));
    click("wikiOptionToggle_option.f7742137df43");
    auto *waterName = find("wikiOptionName_option.f7742137df43");
    auto *waterType = find("wikiOptionType_option.f7742137df43");
    QVERIFY(waterName && waterType);
    QVERIFY(waterName->property("font").value<QFont>().bold());
    const auto gap = position(waterType).x() - position(waterName).x() - waterName->width();
    QVERIFY(gap >= 0 && gap <= 10);
    auto *waterBody = find("wikiOptionBody_option.f7742137df43");
    QVERIFY(waterBody);
    const auto rule = waterBody->property("text").toString();
    QVERIFY(rule.startsWith("Per 1 minuto"));
    QVERIFY(rule.contains("mentre dorme"));
    QVERIFY(!rule.contains("Polmone Acquatico"));
    click("wikiOptionEnglish");
    QTRY_VERIFY(waterBody->property("text").toString().contains("water", Qt::CaseInsensitive));
    click("wikiOptionEnglish");
    QTRY_COMPARE(waterBody->property("text").toString(), rule);
    click("navigateBack");
    QTRY_VERIFY(find("wikiClassTitle"));
    QCOMPARE(find("wikiClassTitle")->property("text").toString(), "Fattucchiere");
    QVERIFY(QMetaObject::invokeMethod(find("wikiFeatureBody_grand-hex"), "linkActivated", Q_ARG(QString, QStringLiteral("option:witch.grandHexes"))));
    QTRY_VERIFY(find("wikiOptionSetList"));
    QCOMPARE(find("wikiOptionSetList")->property("count").toInt(), 48);
    const auto rows = find("wikiOptionSetList")->property("model").toList();
    QCOMPARE(rows.size(), 48);
    QCOMPARE(rows.at(0).toMap().value("heading").toString(), "Fatture superiori");
    QCOMPARE(rows.at(8).toMap().value("heading").toString(), "Fatture maggiori");
    QCOMPARE(rows.at(24).toMap().value("heading").toString(), "Fatture base");
    click("navigateBack");
    click("navigateBack");
    classSearch->setProperty("text", "Bard");
    QTRY_VERIFY(find("wikiClass_bard"));
    click("wikiClass_bard");
    QTRY_VERIFY(find("wikiMagicProgression"));
    find("wikiMagicProgression")->setProperty("checked", true);
    QTRY_VERIFY(find("wikiMagicCell_20_6"));
    QCOMPARE(find("wikiMagicCell_1_1")->property("text").toString(), "1");
    QCOMPARE(find("wikiMagicCell_20_6")->property("text").toString(), "5");
    find("wikiMagicTabs")->setProperty("currentIndex", 1);
    QTRY_VERIFY(find("wikiMagicCell_20_7"));
    QCOMPARE(find("wikiMagicCell_0_1")->property("text").toString(), "0");
    QCOMPARE(find("wikiMagicCell_1_1")->property("text").toString(), "4");
    click("navigateBack");
    classSearch->setProperty("text", "Chierico");
    QTRY_VERIFY(find("wikiClass_cleric"));
    click("wikiClass_cleric");
    QTRY_VERIFY(find("wikiMagicProgression"));
    find("wikiMagicProgression")->setProperty("checked", true);
    QTRY_VERIFY(find("wikiMagicCell_20_10"));
    QCOMPARE(find("wikiMagicCell_1_2")->property("text").toString(), "1+1");
    click("navigateBack");
    click("navigateBack");
    click("openWikiRaces");
    QTRY_VERIFY(find("wikiRaceList"));
    QCOMPARE(find("wikiRaceList")->property("count").toInt(), 1);
    auto *search = find("wikiRaceSearch");
    QVERIFY(search);
    search->setProperty("text", "ELFO");
    QTRY_VERIFY(find("wikiRaceEmpty"));
    search->setProperty("text", "RETT");
    QTRY_VERIFY(find("wikiRaceList"));
    click("wikiRace_reptoid");
    QTRY_VERIFY(find("wikiRaceTitle"));
    QCOMPARE(find("wikiRaceTitle")->property("text").toString(), "Rettiloide");
    auto *article = find("wikiRaceOriginal");
    QVERIFY(article);
    QVERIFY(!article->property("checked").toBool());
    auto *introduction = find("wikiRaceIntroduction");
    QVERIFY(introduction);
    QCOMPARE(introduction->property("body").toString(), "Testo italiano");
    QVERIFY(!find("wikiRaceIntroductionToggle"));
    click("wikiRaceOriginal");
    QTRY_VERIFY(article->property("checked").toBool());
    QVERIFY(introduction->property("body").toString().startsWith("First line."));
    QTRY_VERIFY(find("wikiRaceIntroductionToggle"));
    click("wikiRaceIntroductionToggle");
    QTRY_VERIFY(introduction->property("expanded").toBool());
    click("wikiRaceIntroductionToggle");
    QTRY_VERIFY(!introduction->property("expanded").toBool());
    click("wikiRaceOriginal");
    QTRY_VERIFY(!find("wikiRaceIntroductionToggle"));
    click("navigateBack");
    QCOMPARE(find("wikiRaceSearch")->property("text").toString(), "RETT");
    click("navigateBack");
    QTRY_VERIFY(find("openWikiRaces"));
    QVERIFY(race.remove());
    click("openWikiRaces");
    QTRY_VERIFY(find("wikiRaceEmpty"));
    QVERIFY(!find("wikiRaceSearch"));
    click("navigateBack");
    click("navigateBack");
    click("openCatalogEditor");
    QTRY_VERIFY(find("catalogFeatCategory"));
    click("catalogFeatCategory");
    QTRY_VERIFY(find("newCatalogFeat"));
    click("newCatalogFeat");
    auto *save = find("saveCatalogFeat");
    QVERIFY(save);
    QTRY_VERIFY(save->isVisible());
}

void SessionControllerTest::hostingWindowSize_data()
{
    QTest::addColumn<QWindow::Visibility>("mode");
    QTest::newRow("floating") << QWindow::Windowed;
    QTest::newRow("maximized") << QWindow::Maximized;
    QTest::newRow("fullscreen") << QWindow::FullScreen;
}

void SessionControllerTest::hostingWindowSize()
{
    QFETCH(QWindow::Visibility, mode);
    const auto previousId = QGuiApplication::desktopFileName();
    const auto restoreId = qScopeGuard([&] { QGuiApplication::setDesktopFileName(previousId); });
    QGuiApplication::setDesktopFileName(QStringLiteral("org.golarionhelper.GolarionHelper"));
    QTemporaryDir data;
    SessionController host(data.path());
    SheetController offline;
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{"sessionController", QVariant::fromValue(&host)}, {"sheetController", QVariant::fromValue(&offline)}});
    engine.loadFromModule("Golarion.App", "Main");
    QVERIFY(!engine.rootObjects().isEmpty());
    auto *window = qobject_cast<QWindow *>(engine.rootObjects().first());
    QVERIFY(window);
    const auto available = window->screen()->availableSize();
    if (available.width() * 0.9 <= window->width() || available.height() * 0.9 <= window->height())
        window->resize(available / 2); // Small offscreen displays need room to grow.
    QVERIFY(QTest::qWaitForWindowExposed(window));
    if (mode != QWindow::Windowed)
    {
        window->setVisibility(mode);
        QTRY_COMPARE(window->visibility(), mode);
        if (mode == QWindow::FullScreen)
            QTRY_COMPARE(window->size(), window->screen()->size());
    }
    const auto before = window->size();
    if (mode == QWindow::Maximized && QGuiApplication::platformName().startsWith("wayland")
        && before.width() < available.width() * 0.9 && before.height() < available.height() * 0.9)
        QSKIP("Compositor reports maximized without actually maximizing the window");
    QVERIFY(host.createHostedCampaign("Campagna"));
    host.openHostedCampaign(0);
    host.startHosting(0, "Marta");
    QTRY_VERIFY(host.hostingPort() > 0);
    if (mode == QWindow::Windowed)
    {
        QTRY_VERIFY(window->width() > before.width() && window->height() > before.height());
        QTRY_COMPARE(window->minimumSize(), QSize(360, 240));
    }
    else
    {
        QCOMPARE(window->visibility(), mode);
        QCOMPARE(window->size(), before);
    }
}

void SessionControllerTest::synchronizedRoomAudio()
{
    QTemporaryDir directory;
    const auto path = directory.filePath("rain.wav");
    QFile wav(path);
    QVERIFY(wav.open(QIODevice::WriteOnly));
    QByteArray data = QByteArray::fromHex("52494646a438000057415645666d74201000000001000100401f0000401f0000010008006461746180380000");
    data.append(QByteArray(14464, char(128))); // 1.808 seconds of 8-bit PCM.
    QCOMPARE(wav.write(data), data.size());
    wav.close();
    SessionController host(directory.filePath("host")), guest(directory.filePath("guest"));
    QVERIFY(host.createHostedCampaign("Audio"));
    host.openHostedCampaign(0);
    host.startHosting(0, "GM");
    QTRY_VERIFY(host.hostingPort() && host.canManageRooms());
    host.importSessionAudio(QUrl::fromLocalFile(path), {});
    QTRY_COMPARE(host.sheetList().value("audio").toList().size(), 1);
    auto id = host.sheetList().value("audio").toList().first().toMap().value("id").toString();

    QQuickView page;
    page.setInitialProperties({{"controller", QVariant::fromValue(&host)}, {"localName", "GM"}});
    page.setResizeMode(QQuickView::SizeRootObjectToView);
    page.resize(1100, 760);
    page.setSource(QUrl("qrc:/qt/qml/Golarion/App/SessionPage.qml"));
    QVERIFY(page.rootObject());
    page.show();
    const auto item = [&](const QString &name) -> QQuickItem * {
        auto items=page.rootObject()->childItems();
        while (!items.empty()) {auto *i=items.takeLast(); if(i->objectName()==name)return i; items.append(i->childItems());}
        return nullptr;
    };
    QVERIFY(QTest::qWaitForWindowExposed(&page));
    QTRY_VERIFY(host.canManageAudio() && item("sessionTreeRow") && item("sessionTreeRow")->width()>70);
    auto *row=item("sessionTreeRow");
    auto center=[](QQuickItem *i){return i->mapToScene(i->boundingRect().center()).toPoint();};
    QTest::mouseDClick(&page,Qt::LeftButton,{},center(row));
    QTRY_COMPARE(host.audioTrackIds().size(),1);
    auto track=host.audioTrackIds().first();
    auto state=[&](SessionController &c){return c.audioStates().value(track).toMap();};
    auto output=[&](SessionController &c){return state(c).value("output").value<QObject *>();};
    auto *play=item("roomAudioPlay"),*stop=item("roomAudioStop");
    QTRY_VERIFY(play && stop && play->isEnabled());
    QTRY_VERIFY(output(host)->property("position").toLongLong()>=200);
    const auto click = [&](QQuickItem *button) { QTest::mouseClick(&page, Qt::LeftButton, {}, button->mapToScene(button->boundingRect().center()).toPoint()); };
    QTRY_COMPARE(play->property("text").toString(), QStringLiteral("Ⅱ"));
    click(play);
    QTRY_VERIFY(state(host).value("paused").toBool());
    QTRY_COMPARE(play->property("text").toString(), QStringLiteral("▶"));
    guest.enter(QStringLiteral("127.0.0.1:%1").arg(host.hostingPort()), host.inviteCode(), -1, "Alice");
    QTRY_VERIFY(state(guest).value("paused").toBool());
    QTRY_VERIFY(output(guest)->property("position").toLongLong() >= 200);
    const auto pausedAt = output(guest)->property("position").toLongLong();
    QTest::qWait(150);
    QCOMPARE(output(guest)->property("position").toLongLong(), pausedAt);
    auto *timeline = item("roomAudioTimeline");
    QVERIFY(timeline && timeline->isEnabled());
    const auto point = [&](double ratio) { return timeline->mapToScene({timeline->width() * ratio, timeline->height() / 2}).toPoint(); };
    QTest::mousePress(&page, Qt::LeftButton, {}, point(0.3));
    QTest::mouseMove(&page, point(0.7));
    QCOMPARE(output(guest)->property("position").toLongLong(), pausedAt);
    QTest::mouseRelease(&page, Qt::LeftButton, {}, point(0.7));
    QTRY_VERIFY(output(guest)->property("position").toLongLong() > 1100);
    QVERIFY(state(guest).value("paused").toBool());
    click(play);
    QTRY_VERIFY(state(guest).value("playing").toBool());
    QTRY_VERIFY(output(guest)->property("position").toLongLong() > 1200);
    QTest::mouseClick(&page, Qt::LeftButton, {}, point(0.3));
    QTRY_VERIFY(output(guest)->property("position").toLongLong() < 850);
    QVERIFY(state(guest).value("playing").toBool());
    QVERIFY(guest.sheetList().value("audio").toList().isEmpty());
    output(guest)->setProperty("muted", true);
    QVERIFY(!output(host)->property("muted").toBool());
    output(guest)->setProperty("volume", 0.25f);
    QCOMPARE(output(host)->property("volume").toFloat(), 1.0f);
    QTRY_VERIFY(output(guest)->property("finished").toBool());
    QTRY_VERIFY(output(host)->property("finished").toBool());
    host.controlAudio(track, SessionController::AudioCommand::Play);
    QTRY_VERIFY(!output(guest)->property("finished").toBool());
    QTRY_VERIFY(output(guest)->property("position").toLongLong() > 0);
    QTRY_VERIFY(stop->isEnabled());
    QTest::mouseClick(&page, Qt::LeftButton, {}, stop->mapToScene(stop->boundingRect().center()).toPoint());
    QTRY_VERIFY(!state(guest).value("playing").toBool());
    QTRY_COMPARE(output(guest)->property("position").toLongLong(), 0);
    click(item("audioLoop"));
    QTRY_VERIFY(state(guest).value("loop").toBool());
    click(play);
    QTRY_VERIFY(output(guest)->property("position").toLongLong() > 1200);
    QTRY_VERIFY(output(guest)->property("position").toLongLong() < 800);
    QVERIFY(!output(guest)->property("finished").toBool());

    const auto dragTo = [&](QQuickItem *from, QPoint end) {
        const auto start = center(from);
        QTest::mousePress(&page, Qt::LeftButton, {}, start);
        QTest::mouseMove(&page, start + QPoint(24, 0));
        QTest::mouseMove(&page, start + QPoint(32, 0));
        QTest::mouseMove(&page, end);
        QTest::mouseRelease(&page, Qt::LeftButton, {}, end);
    };
    dragTo(row, center(item("audioAddZone")));
    QTRY_COMPARE(guest.audioTrackIds().size(), 2);
    QTRY_COMPARE(host.audioTrackIds(), guest.audioTrackIds());
    QQuickItem *handle = item("audioDragHandle");
    QVERIFY(handle);
    const auto before = host.audioTrackIds();
    const auto targetPosition = center(handle);
    dragTo(row, targetPosition);
    QTRY_VERIFY(host.audioTrackIds() != before);
    QCOMPARE(host.audioTrackIds().size(), 2);
    const auto after = host.audioTrackIds();
    QCOMPARE(static_cast<int>(before.contains(after[0])) + static_cast<int>(before.contains(after[1])), 1);
    QTRY_COMPARE(guest.audioTrackIds(), after);
    QTRY_VERIFY(item("audioDragHandle")->width() > 0);
    dragTo(item("audioDragHandle"), QPoint(80, 120));
    QTRY_COMPARE(guest.audioTrackIds().size(), 1);
    QCOMPARE(host.sheetList().value("audio").toList().size(), 1);
}

void SessionControllerTest::guestSeesAssignedRoom()
{
    QTemporaryDir data;
    SessionController host(data.filePath("host")), guest(data.filePath("guest"));
    SheetController sheet;
    QQmlApplicationEngine app;
    app.setInitialProperties({{"sessionController", QVariant::fromValue(&guest)}, {"sheetController", QVariant::fromValue(&sheet)}});
    app.loadFromModule("Golarion.App", "Main");
    QVERIFY(!app.rootObjects().isEmpty());
    auto *window = qobject_cast<QQuickWindow *>(app.rootObjects().front());
    QVERIFY(window && QTest::qWaitForWindowExposed(window));
    window->resize(window->screen()->availableSize() / 2);
    const auto before = window->size();
    QVERIFY(host.createHostedCampaign("Campagna"));
    host.openHostedCampaign(0);
    host.startHosting(0, "Marta");
    QTRY_VERIFY(host.hostingPort() > 0);
    guest.enter(QStringLiteral("127.0.0.1:%1").arg(host.hostingPort()), host.inviteCode(), -1, "Alice");
    QQuickItem *grid = nullptr;
    QTRY_VERIFY((grid = app.rootObjects().front()->findChild<QQuickItem *>("sessionRoomGrid")) && grid->isVisible());
    QTRY_COMPARE(grid->property("columns").toInt(), 16);
    QVERIFY(!grid->property("canExpand").toBool());
    QTRY_VERIFY(window->width() > before.width() && window->height() > before.height());
    auto *toggle = window->findChild<QQuickItem *>("roomListToggle");
    QVERIFY(toggle && !toggle->isVisible());
    QImage map(250, 125, QImage::Format_RGB32);
    map.fill(Qt::darkGreen);
    const auto path = data.filePath("map.png");
    QVERIFY(map.save(path));
    host.importSessionImage(QUrl::fromLocalFile(path), {});
    const auto libraryImages = [&] { return host.sheetList().value("images").toList(); };
    QTRY_COMPARE(libraryImages().size(), 1);
    const auto id = libraryImages().front().toMap().value("id").toString();
    QCOMPARE(libraryImages().front().toMap().value("pixelWidth").toUInt(), 250u);
    QCOMPARE(libraryImages().front().toMap().value("pixelHeight").toUInt(), 125u);
    host.placeRoomImage(id, 2, 1, 2.5, 1.25);
    QTRY_COMPARE(guest.currentRoom().value("images").toList().size(), 1);
    QVERIFY(guest.sheetList().value("images").toList().isEmpty());
    auto *repeater = grid->findChild<QObject *>("roomImages");
    auto *viewport = grid->findChild<QQuickItem *>("roomViewport");
    QVERIFY(repeater && viewport);
    QQuickItem *placed = nullptr;
    QTRY_VERIFY(QMetaObject::invokeMethod(repeater, "itemAt", Q_RETURN_ARG(QQuickItem *, placed), Q_ARG(int, 0)) &&
                placed && placed->width() > 0 && placed->property("status").toInt() == 1);
    const auto cell = viewport->property("cell").toDouble();
    QCOMPARE(placed->width(), 2.5 * cell);
    QCOMPARE(placed->height(), 1.25 * cell);
    QCOMPARE(placed->x(), 2 * cell);
    QCOMPARE(placed->y(), cell);
    const auto editor = host.participants().last().toMap().value("userId").toString();
    host.updateParticipantPermissions(editor, static_cast<int>((Permission::ManageRooms | Permission::EditMapLayer | Permission::NavigateRooms | Permission::MoveParticipants).toMask()), 0);
    QTRY_VERIFY(grid->property("canExpand").toBool());
    grid->setProperty("activeLayer", 0);
    QTRY_VERIFY(QMetaObject::invokeMethod(repeater, "itemAt", Q_RETURN_ARG(QQuickItem *, placed), Q_ARG(int, 0)) && placed && placed->width() > 0);
    const auto grab = placed->mapToScene(QPointF(cell / 2, cell / 2)).toPoint();
    const auto drop = grab + QPoint(qRound(cell), qRound(cell));
    auto *imageMenu = grid->findChild<QObject *>("roomImageMenu");
    auto *roomMenu = grid->findChild<QObject *>("roomExpansionMenu");
    QVERIFY(imageMenu && roomMenu);
    QTest::mouseClick(window, Qt::RightButton, {}, grab);
    QTRY_VERIFY(imageMenu->property("visible").toBool());
    QVERIFY(!roomMenu->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!imageMenu->property("visible").toBool());
    const auto emptyCell = placed->mapToScene(QPointF(-cell, cell / 2)).toPoint();
    QTest::mouseClick(window, Qt::RightButton, {}, emptyCell);
    QTRY_VERIFY(roomMenu->property("visible").toBool());
    QVERIFY(!imageMenu->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!roomMenu->property("visible").toBool());
    QTest::mousePress(window, Qt::LeftButton, {}, grab);
    QVERIFY(!grid->property("selectedPlacement").toString().isEmpty());
    QTest::mouseMove(window, drop);
    QTest::mouseRelease(window, Qt::LeftButton, {}, drop);
    const auto anchor = [&] { return host.currentRoom().value("images").toList().value(0).toMap(); };
    QTRY_COMPARE(anchor().value("x").toInt(), 3);
    QCOMPARE(anchor().value("y").toInt(), 2);
    QTRY_COMPARE(guest.currentRoom().value("images").toList().value(0).toMap().value("x").toDouble(), 3.);
    QTRY_VERIFY(QMetaObject::invokeMethod(repeater, "itemAt", Q_RETURN_ARG(QQuickItem *, placed), Q_ARG(int, 0)) &&
                placed && qAbs(placed->x() - 3 * viewport->property("cell").toDouble()) < 0.01);
    auto *grip = grid->findChild<QQuickItem *>("roomImageResizeGrip");
    QVERIFY(grip && grip->isVisible());
    QSignalSpy sizes(grid, SIGNAL(imageResizeRequested(QString,double,double)));
    const auto waitForFrame = [&] {
        QSignalSpy frame(window, &QQuickWindow::frameSwapped);
        window->update();
        QVERIFY(frame.wait());
    };
    const auto resizeImage = [&](Qt::KeyboardModifiers modifiers) {
        QTRY_COMPARE(grip->parentItem()->property("image").value<QVariantMap>().value("x"), anchor().value("x"));
        QTRY_VERIFY(grid->property("pendingEdits").value<QJSValue>().property(
            grid->property("selectedPlacement").toString()).isUndefined());
        QTRY_VERIFY(grip->childItems().front()->isEnabled());
        waitForFrame();
        const auto corner = grip->mapToScene(grip->boundingRect().center()).toPoint();
        const auto dest = corner + QPoint(qRound(cell * 0.4), qRound(cell * 0.2));
        QTest::mousePress(window, Qt::LeftButton, modifiers, corner);
        QVERIFY2(!grip->parentItem()->property("activeId").toString().isEmpty(),
                 qPrintable(QString("Resize press missed at %1,%2; now %3,%4; pending=%5; grabber=%6")
                     .arg(corner.x()).arg(corner.y()).arg(grip->mapToScene(grip->boundingRect().center()).x()).arg(grip->mapToScene(grip->boundingRect().center()).y())
                     .arg(grip->parentItem()->property("pending").value<QJSValue>().isObject())
                     .arg(window->mouseGrabberItem() ? QString::fromLatin1(window->mouseGrabberItem()->metaObject()->className()) + "/" +
                         window->mouseGrabberItem()->parentItem()->objectName() : QStringLiteral("none"))));
        QTest::mouseMove(window, dest);
        QTest::mouseRelease(window, Qt::LeftButton, modifiers, dest);
    };
    resizeImage(Qt::NoModifier);
    QCOMPARE(sizes.size(), 1);
    QTRY_COMPARE(anchor().value("width").toDouble(), 3.);
    QCOMPARE(anchor().value("height").toDouble(), 1.5);
    QTRY_VERIFY(!grip->parentItem()->property("pending").value<QJSValue>().isObject());
    resizeImage(Qt::AltModifier);
    QCOMPARE(sizes.size(), 2);
    const auto altWidth = sizes.back().at(1).toDouble();
    QVERIFY(altWidth > 3.3 && altWidth < 3.5);
    QTRY_COMPARE(anchor().value("width").toDouble(), altWidth);
    QTRY_COMPARE(guest.currentRoom().value("images").toList().value(0).toMap().value("width").toDouble(), altWidth);
    QTRY_COMPARE(grip->parentItem()->property("image").toMap().value("width"), anchor().value("width"));
    QTRY_VERIFY(grip->childItems().front()->isEnabled());
    waitForFrame();
    QTRY_VERIFY(QMetaObject::invokeMethod(repeater, "itemAt", Q_RETURN_ARG(QQuickItem *, placed), Q_ARG(int, 0)) && placed);
    const auto currentCell = viewport->property("cell").toDouble();
    const auto start = placed->mapToScene(QPointF(currentCell / 2, currentCell / 2)).toPoint();
    const auto end = start + QPoint(qRound(currentCell / 2), 0);
    QSignalSpy moves(grid, SIGNAL(imageMoveRequested(QString,double,double)));
    QTest::mousePress(window, Qt::LeftButton, {}, start);
    QVERIFY(!grid->property("selectedPlacement").toString().isEmpty());
    QTest::mouseMove(window, end);
    QTest::mouseRelease(window, Qt::LeftButton, Qt::AltModifier, end);
    QCOMPARE(moves.size(), 1);
    const auto freeX = moves.front().at(1).toDouble();
    QVERIFY(freeX > 3.4 && freeX < 3.6);
    QVERIFY(QMetaObject::invokeMethod(repeater, "itemAt", Q_RETURN_ARG(QQuickItem *, placed), Q_ARG(int, 0)) && placed);
    QVERIFY(qAbs(placed->x() - freeX * currentCell) < 0.01);
    QTRY_COMPARE(anchor().value("x").toDouble(), freeX);
    QTRY_COMPARE(guest.currentRoom().value("images").toList().value(0).toMap().value("x").toDouble(), freeX);
    resizeImage(Qt::NoModifier);
    QCOMPARE(sizes.size(), 3);
    const auto offGridWidth = sizes.back().at(1).toDouble();
    QVERIFY(offGridWidth > altWidth + 0.3 && offGridWidth < altWidth + 0.5);
    QTRY_COMPARE(anchor().value("width").toDouble(), offGridWidth);
    const double cornerHeight = anchor().value("height").toDouble();
    for (bool horizontal : {true, false}) {
        QTRY_VERIFY(!grip->parentItem()->property("pending").value<QJSValue>().isObject());
        grip = grid->findChild<QQuickItem *>(horizontal ? "roomImageWidthGrip" : "roomImageHeightGrip");
        QVERIFY(grip && grip->isVisible());
        const auto count = sizes.size();
        const auto previousWidth = anchor().value("width").toDouble();
        resizeImage(Qt::NoModifier);
        QCOMPARE(sizes.size(), count + 1);
        QTRY_COMPARE(anchor().value(horizontal ? "width" : "height").toDouble(), sizes.back().at(horizontal ? 1 : 2).toDouble());
        if (horizontal) {
            QVERIFY(anchor().value("width").toDouble() > previousWidth);
            QCOMPARE(anchor().value("height").toDouble(), cornerHeight);
        } else {
            QVERIFY(anchor().value("height").toDouble() > cornerHeight);
            QCOMPARE(anchor().value("width").toDouble(), previousWidth);
        }
    }
    auto *rotate = grid->findChild<QQuickItem *>("roomImageRotateGrip");
    auto *flip = grid->findChild<QQuickItem *>("roomImageFlipButton");
    QVERIFY(rotate && flip);
    const auto beforeRotation = anchor();
    QTRY_COMPARE(grip->parentItem()->property("image").toMap().value("height"), beforeRotation.value("height"));
    QTRY_VERIFY(rotate->isEnabled());
    waitForFrame();
    const auto pivot = [&] {
        QQuickItem *item = nullptr;
        QMetaObject::invokeMethod(repeater, "itemAt", Q_RETURN_ARG(QQuickItem *, item), Q_ARG(int, 0));
        return item ? item->mapToScene(item->boundingRect().center()) : QPointF{};
    };
    const auto center = pivot();
    for (const auto modifiers : {Qt::NoModifier, Qt::AltModifier}) {
        QTRY_VERIFY(rotate->isVisible() && rotate->isEnabled());
        const auto start = rotate->mapToScene(rotate->boundingRect().center()).toPoint();
        QTransform rotation;
        rotation.rotate(26);
        const auto end = (center + rotation.map(QPointF(start) - center)).toPoint();
        QTest::mousePress(window, Qt::LeftButton, modifiers, start);
        QTest::mouseMove(window, end);
        QVERIFY(QLineF(center, pivot()).length() < 0.01);
        QTest::mouseRelease(window, Qt::LeftButton, modifiers, end);
        if (modifiers == Qt::NoModifier) { QTRY_COMPARE(anchor().value("angle").toDouble(), 30.); }
        else { QTRY_VERIFY(anchor().value("angle").toDouble() > 53 && anchor().value("angle").toDouble() < 59); }
        QTRY_COMPARE(guest.currentRoom().value("images").toList().value(0).toMap().value("angle"), anchor().value("angle"));
        QVERIFY(QLineF(center, pivot()).length() < 0.01);
    }
    const auto angle = anchor().value("angle").toDouble();
    QTRY_VERIFY(flip->isEnabled());
    QTest::mouseClick(window, Qt::LeftButton, {}, flip->mapToScene(flip->boundingRect().center()).toPoint());
    QTRY_VERIFY(anchor().value("flipped").toBool());
    QCOMPARE(anchor().value("angle").toDouble(), 360. - angle);

    for (const auto *key : {"x", "y", "width", "height"}) QCOMPARE(anchor().value(key), beforeRotation.value(key));
    auto *raise = grid->findChild<QQuickItem *>("roomImageRaiseButton");
    auto *lower = grid->findChild<QQuickItem *>("roomImageLowerButton");
    QVERIFY(raise && lower && !raise->isEnabled() && !lower->isEnabled());
    const auto selected = grid->property("selectedPlacement").toString();
    host.placeRoomImage(id, 3, 1, 2.5, 1.25);
    QTRY_VERIFY(raise->isEnabled() && !lower->isEnabled());
    const auto other = host.currentRoom().value("images").toList().last().toMap().value("placementId").toString();
    QTest::mouseClick(window, Qt::LeftButton, {}, raise->mapToScene(raise->boundingRect().center()).toPoint());
    QTRY_COMPARE(host.currentRoom().value("images").toList().last().toMap().value("placementId").toString(), selected);
    QTRY_VERIFY(!raise->isEnabled() && lower->isEnabled());
    QTest::mouseClick(window, Qt::LeftButton, {}, lower->mapToScene(lower->boundingRect().center()).toPoint());
    QTRY_COMPARE(host.currentRoom().value("images").toList().first().toMap().value("placementId").toString(), selected);
    host.deleteRoomImage(other);
    QTRY_COMPARE(guest.currentRoom().value("images").toList().size(), 1);
    grid->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Delete);
    QTRY_VERIFY(host.currentRoom().value("images").toList().isEmpty());
    QCOMPARE(libraryImages().size(), 1);
    host.updateParticipantPermissions(editor, 0, static_cast<int>((Permission::ManageRooms | Permission::EditMapLayer | Permission::NavigateRooms | Permission::MoveParticipants).toMask()));
    QTRY_VERIFY(!guest.canManageRooms());
    host.createRoom("Cripta", 24, 12);
    QTRY_COMPARE(host.visibleRooms().size(), 2);
    host.movePartyToRoom("Cripta");
    QTRY_COMPARE(grid->property("columns").toInt(), 24);
    QCOMPARE(grid->property("rows").toInt(), 12);
    QCOMPARE(host.currentRoom().value("name").toString(), "home");
    QTRY_COMPARE(host.participants().size(), 2);
    host.updateParticipantPermissions(host.participants().last().toMap().value("userId").toString(), static_cast<int>((Permission::ManageRooms | Permission::EditMapLayer | Permission::NavigateRooms | Permission::MoveParticipants).toMask()), 0);
    QTRY_VERIFY(guest.canManageRooms());
    guest.createRoom("Cortile", 10, 10);
    QTRY_COMPARE(guest.visibleRooms().size(), 3);
    guest.movePartyToRoom("Cortile");
    QTRY_COMPARE(host.currentRoom().value("name").toString(), "Cortile");
    QCOMPARE(guest.currentRoom().value("name").toString(), "Cripta");
    const auto hostId = host.participants().first().toMap().value("userId").toString();
    const auto guestId = host.participants().last().toMap().value("userId").toString();
    QTRY_VERIFY(toggle->isVisible());
    QTest::mouseClick(window, Qt::LeftButton, {}, toggle->mapToScene(toggle->boundingRect().center()).toPoint());
    auto *names = toggle->findChild<QObject *>("connectedPlayerBadges");
    QVERIFY(names);
    QTRY_COMPARE(names->property("count").toInt(), 1);
    QQuickItem *name = nullptr;
    QTRY_VERIFY(QMetaObject::invokeMethod(names, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, name), Q_ARG(int, 0)) && name);
    QCOMPARE(name->property("userId").toString(), hostId);
    guest.movePlayerToRoom(guestId, "home", false);
    guest.movePlayerToRoom(hostId, "Cripta", false);
    QTRY_VERIFY(guest.playerPins().contains(hostId));
    QTRY_COMPARE(host.currentRoom().value("name").toString(), "Cripta");
    QCOMPARE(guest.currentRoom().value("name").toString(), "Cripta");
    QVERIFY(!guest.playerPins().contains(guestId));
    auto *cards = toggle->findChild<QObject *>("roomCards");
    QQuickItem *crypt = nullptr;
    QVERIFY(cards);
    QTRY_VERIFY(QMetaObject::invokeMethod(cards, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, crypt), Q_ARG(int, 1)) && crypt);
    QTRY_COMPARE(crypt->property("followers").toInt(), 0);
    QTRY_COMPARE(crypt->property("pinned").value<QJSValue>().property("length").toInt(), 1);
    host.moveSelfToRoom("Cortile");
    QTRY_COMPARE(guest.userRooms().value(hostId).toString(), "Cortile");
    QTRY_VERIFY(QMetaObject::invokeMethod(cards, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, crypt), Q_ARG(int, 1)) && crypt);
    QTRY_COMPARE(crypt->property("pinned").value<QJSValue>().property("length").toInt(), 0);
    QVERIFY(guest.playerPins().contains(hostId));
}

void SessionControllerTest::smartTokenHealth()
{
    QTemporaryDir data;
    SessionController host(data.filePath("host")), guest(data.filePath("guest"));
    QVERIFY(host.createHostedCampaign("Campagna"));
    host.openHostedCampaign(0);
    host.startHosting(0, "Marta");
    QTRY_VERIFY(host.hostingPort() && host.canManageSheets());
    host.createSessionSheet("Merisiel", {});
    QTRY_COMPARE(host.sheetList().value("sheets").toList().size(), 1);
    const auto id = host.sheetList().value("sheets").toList().first().toMap().value("id").toString();
    QDirIterator files(data.path(), {"sheet-" + id + ".json"}, QDir::Files, QDirIterator::Subdirectories);
    QVERIFY(files.hasNext());
    QFile file(files.next());
    QVERIFY(file.open(QIODevice::ReadWrite));
    auto doc = QJsonDocument::fromJson(file.readAll()).object();
    auto health = doc["hitPoints"].toObject();
    health["baseMax"] = 10;
    doc["hitPoints"] = health;
    QVERIFY(file.resize(0) && file.seek(0));
    QVERIFY(file.write(QJsonDocument(doc).toJson()) > 0);
    file.close();
    guest.enter(QStringLiteral("127.0.0.1:%1").arg(host.hostingPort()), host.inviteCode(), -1, "Alice");
    QTRY_COMPARE(host.participants().size(), 2);
    const auto user = host.participants().last().toMap().value("userId").toString();
    QSignalSpy opened(&guest, &SessionController::sessionSheetReady);
    host.placeRoomImage(id, 1, 1, 1, 1);
    QTRY_COMPARE(host.errorMessage(), QStringLiteral("La scheda non ha un’immagine token."));
    QVERIFY(host.currentRoom().value("images").toList().isEmpty());
    QSignalSpy hostOpened(&host, &SessionController::sessionSheetReady);
    host.openSessionSheet(id);
    QTRY_COMPARE(hostOpened.count(), 1);
    auto *editor = hostOpened.first().at(1).value<SheetController *>();
    QVERIFY(editor);
    QImage picture(32, 32, QImage::Format_ARGB32);
    picture.fill(Qt::darkBlue);
    const auto path = data.filePath("hero.png");
    QVERIFY(picture.save(path));
    editor->setIdentityImage(false, QUrl::fromLocalFile(path));
    QTRY_VERIFY(editor->portraitSource().startsWith("data:image/png;base64,"));
    QVERIFY(editor->tokenSource().isEmpty());
    editor->setIdentityImage(true, QUrl::fromLocalFile(path));
    QTRY_COMPARE(editor->tokenSource(), editor->portraitSource());
    editor->clearIdentityImage(false);
    QTRY_VERIFY(editor->portraitSource().isEmpty());
    host.placeRoomImage(id, 1, 1, 1, 1);
    QTRY_COMPARE(guest.currentRoom().value("images").toList().size(), 1);
    QVERIFY(guest.currentRoom().value("images").toList().first().toMap().value("sheetId").toString().isEmpty());
    host.setSessionLibraryAccess(id, user, SessionController::LibraryAccessChoice::ReadWrite);
    QTRY_VERIFY(guest.tokenSheets().contains(id) && host.tokenSheets().contains(id));
    QCOMPARE(opened.count(), 0);
    auto *presenter = guest.tokenSheets().value(id).value<SheetController *>();
    QVERIFY(presenter);
    const auto hostHealth = [&] { return host.tokenSheets().value(id).value<SheetController *>()->hitPoints().value("hitPoints").toMap(); };
    QCOMPARE(hostHealth().value("max").toInt(), 10);
    presenter->damage(3, true);
    QTRY_COMPARE(hostHealth().value("nonLethal").toInt(), 3);
    presenter->heal(2);
    QTRY_COMPARE(hostHealth().value("nonLethal").toInt(), 1);
    guest.openSessionSheet(id);
    QCOMPARE(opened.count(), 1);
    guest.closeSessionSheet(id);
    QCOMPARE(guest.tokenSheets().value(id).value<SheetController *>(), presenter);
    host.setSessionLibraryAccess(id, user, SessionController::LibraryAccessChoice::ReadOnly);
    QTRY_VERIFY(!guest.tokenSheets().contains(id));
    QTRY_VERIFY(guest.currentRoom().value("images").toList().first().toMap().value("sheetId").toString().isEmpty());
    const auto token = [](SessionController &controller, int index = 0) {
        return controller.currentRoom().value("images").toList().value(index).toMap().value("token").toMap();
    };
    const auto placement = host.currentRoom().value("images").toList().first().toMap().value("placementId").toString();
    using Edit = SessionController::TokenEdit;
    QTRY_COMPARE(token(guest).value("health").toMap().value("max").toInt(), 10);
    guest.updateToken(placement, Edit::Name, "Forbidden");
    QTRY_VERIFY(!guest.errorMessage().isEmpty());
    QVERIFY(token(host).value("name").toString() != "Forbidden");
    host.placeRoomImage(id, 2, 1, 1, 1);
    host.placeRoomImage(id, 3, 1, 1, 1);
    QTRY_COMPARE(guest.currentRoom().value("images").toList().size(), 3);
    host.updateToken(placement, Edit::Name, "Guardia del ponte");
    host.updateToken(placement, Edit::Linked, false);
    QTRY_VERIFY(!token(guest).value("linked").toBool());
    const int initial = token(guest).value("health").toMap().value("current").toInt();
    host.updateToken(placement, Edit::Damage, 3);
    QTRY_COMPARE(token(guest).value("health").toMap().value("current").toInt(), initial - 3);
    for (int i : {1, 2}) {
        QCOMPARE(token(guest, i).value("health").toMap().value("current").toInt(), initial);
        QCOMPARE(token(guest, i).value("name").toString(), QStringLiteral("Merisiel"));
    }
    host.setSessionLibraryAccess(id, user, SessionController::LibraryAccessChoice::Revoke);
    QTRY_VERIFY(!token(guest).contains("health"));
    QCOMPARE(token(guest).value("name").toString(), QStringLiteral("Guardia del ponte"));
    host.updateToken(placement, Edit::ShowName, false);
    QTRY_VERIFY(token(guest).value("name").toString().isEmpty());
    host.updateToken(placement, Edit::Linked, true);
    QTRY_COMPARE(token(host).value("health").toMap().value("current").toInt(), initial);
}

void SessionControllerTest::opensLiveSheetWindow()
{
    QTemporaryDir data;
    SessionController host(data.filePath("host"));
    SheetController offline;
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{"sessionController", QVariant::fromValue(&host)}, {"sheetController", QVariant::fromValue(&offline)}});
    engine.loadFromModule("Golarion.App", "Main");
    QVERIFY(!engine.rootObjects().isEmpty());
    QVERIFY(host.createHostedCampaign("Campagna"));
    host.openHostedCampaign(0);
    host.startHosting(0, "Marta");
    QTRY_VERIFY(host.hostingPort() && host.canManageSheets());
    host.createSessionSheet("Merisiel", {});
    QTRY_COMPARE(host.sheetList().value("sheets").toList().size(), 1);
    const auto id = host.sheetList().value("sheets").toList().first().toMap().value("id").toString();
    const auto windows = [] {
        QList<QWindow *> result;
        for (auto *w : QGuiApplication::allWindows()) if (w->objectName() == "sessionSheetWindow" && w->isVisible()) result.append(w);
        return result;
    };
    host.openSessionSheet(id);
    QTRY_COMPARE(windows().size(), 1);
    auto *w = windows().first();
    QCOMPARE(w->title(), "Merisiel");
    host.openSessionSheet(id);
    QCOMPARE(windows().size(), 1);
    auto *presenter = w->property("presenter").value<SheetController *>();
    QVERIFY(presenter && presenter->sessionWritable());
    presenter->setNotes("Nuova nota");
    QTRY_COMPARE(presenter->notes(), "Nuova nota");
    QVERIFY(offline.notes().isEmpty());
    const auto items = [&] { return presenter->inventory().value("items").toList(); };
    const auto coins = [&](const char *name) { return presenter->inventory().value("money").toMap().value("total").toMap().value(name).toInt(); };
    presenter->addCatalogItem("goldCoin");
    QTRY_COMPARE(items().size(), 1);
    const auto stack = items().first().toMap().value("id").toString();
    presenter->setItemQuantity(stack, 3);
    QTRY_COMPARE(coins("gold"), 3);
    presenter->splitCoinStack(stack, 1);
    QTRY_COMPARE(items().size(), 2);
    const auto firstId = items().first().toMap().value("id").toString();
    presenter->mergeCoinStacks(firstId == stack ? items().last().toMap().value("id").toString() : firstId, stack);
    QTRY_COMPARE(items().size(), 1);
    QCOMPARE(coins("gold"), 3);
    presenter->convertMoney(2, 1, 1, 10, "worn", "missing");
    QTRY_VERIFY(!presenter->errorMessage().isEmpty());
    presenter->convertMoney(2, 1, 1, 10, "worn", "worn");
    QTRY_COMPARE(coins("silver"), 10);
    QCOMPARE(coins("gold"), 2);
    presenter->addCustomItem({{"name", "Corazza di prova"}, {"weightGrams", 100}, {"volumeMilliliters", 50}, {"slot", 1}});
    QTRY_COMPARE(items().size(), 3);
    presenter->setRace("elf");
    QTRY_COMPARE(presenter->race().value("race").toMap().value("id").toString(), "elf");
    QVERIFY(!presenter->classCatalog().isEmpty());
    const QVariantMap gift{{"id", "gift"}, {"type", "spellGrant"}, {"casterLevelExpression", "5"}, {"activation", "possessed"}, {"spellId", "magicMissile"},
        {"usage", QVariantMap{{"type", "sharedPool"}, {"poolId", "charges"}, {"cost", 1}}}};
    presenter->addCustomItem({{"name", "Bacchetta di prova"}, {"weightGrams", 10}, {"volumeMilliliters", 1},
        {"usagePools", QVariantList{QVariantMap{{"id", "charges"}, {"capacity", 1}}}}, {"effects", QVariantList{gift}}});
    const auto grants = [&] { return presenter->grantedSpells().value("granted").toList(); };
    QTRY_VERIFY2(grants().size() == 1, qPrintable(presenter->errorMessage()));
    presenter->spellCommand(SheetController::ConsumeGranted, grants().first().toMap().value("id").toString(), {});
    const auto lastCast = [&] { return presenter->lastCast().value("lastCast").toMap(); };
    QTRY_VERIFY(lastCast().contains("maxTargets"));
    QVERIFY(lastCast().contains("effects"));
    QVERIFY(lastCast().value("metamagic").isNull());
    QCOMPARE(lastCast().value("casterLevel").toInt(), 5);
    QTRY_COMPARE(grants().first().toMap().value("remaining").toInt(), 0);
    QVERIFY(offline.lastCast().value("lastCast").toMap().isEmpty());
    w->close();
    QTRY_VERIFY(windows().isEmpty());
    host.openSessionSheet(id);
    QTRY_COMPARE(windows().size(), 1);
    QCOMPARE(windows().first()->property("presenter").value<SheetController *>()->notes(), "Nuova nota");
    host.stopHosting();
    QTRY_VERIFY(windows().isEmpty());
}

void SessionControllerTest::hostsAndRestoresPlayer_data()
{
    QTest::addColumn<bool>("legacyCampaign");
    QTest::newRow("new campaign") << false;
    QTest::newRow("legacy campaign without code") << true;
}

void SessionControllerTest::hostsAndRestoresPlayer()
{
    QFETCH(bool, legacyCampaign);
    using namespace std::chrono_literals;
    QTemporaryDir data;
    QVERIFY(data.isValid());
    const auto name = QStringLiteral("La città di vetro");
    SessionClient player;
    std::optional<ClientAdmission> joined;
    QString firstCode;
    {
        SessionController controller(data.path());
        QVERIFY(controller.createHostedCampaign(name));
        const QDir directory(data.path());
        const auto folders = directory.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        QCOMPARE(folders.size(), 1);
        QFile manifest(directory.filePath(folders.front() + QStringLiteral("/campaign.json")));
        QVERIFY(manifest.open(QIODevice::ReadOnly));
        auto record = QJsonDocument::fromJson(manifest.readAll()).object();
        manifest.close();
        firstCode = record.value(QStringLiteral("code")).toString();
        QCOMPARE(firstCode.size(), 5);
        if (legacyCampaign)
        {
            record.remove(QStringLiteral("code"));
            QVERIFY(manifest.open(QIODevice::WriteOnly | QIODevice::Truncate));
            const auto document = QJsonDocument(record).toJson();
            QCOMPARE(manifest.write(document), document.size());
            manifest.close();
        }
        controller.openHostedCampaign(0);
        if (legacyCampaign) {
            QVERIFY(controller.inviteCode().isEmpty());
            QVERIFY(!controller.errorMessage().isEmpty());
            return;
        }
        QCOMPARE(controller.inviteCode(), firstCode);
        QCOMPARE(firstCode.size(), 5);

        QTcpServer blocker;
        QVERIFY(blocker.listen(QHostAddress::AnyIPv4));
        controller.startHosting(blocker.serverPort(), QStringLiteral("Marta"));
        QVERIFY(controller.busy());
        QCOMPARE(controller.hostingPort(), 0);
        controller.closeHostedCampaign();
        QCOMPARE(controller.activeName(), name);
        QTRY_VERIFY_WITH_TIMEOUT(!controller.busy(), 5000);
        QVERIFY(!controller.errorMessage().isEmpty());
        QCOMPARE(controller.activeName(), name);
        blocker.close();

        QQuickView page;
        page.setInitialProperties({{"controller", QVariant::fromValue(&controller)}, {"localName", QStringLiteral("Marta")}});
        page.setResizeMode(QQuickView::SizeRootObjectToView);
        page.resize(1100, 760);
        page.setSource(QUrl("qrc:/qt/qml/Golarion/App/SessionPage.qml"));
        QVERIFY(page.rootObject());
        page.show();
        auto *grid = page.rootObject()->findChild<QQuickItem *>("sessionRoomGrid");
        QVERIFY(grid && !grid->isVisible());
        controller.startHosting(0, QStringLiteral("Marta"));
        QTRY_VERIFY_WITH_TIMEOUT(!controller.busy(), 5000);
        QVERIFY2(controller.hostingPort() > 0, qPrintable(controller.errorMessage()));
        QTRY_COMPARE(controller.currentRoom().value("name").toString(), QStringLiteral("home"));
        QTRY_VERIFY(grid->isVisible() && grid->width() > 0 && grid->height() > 0);
        QTRY_COMPARE(grid->property("columns").toInt(), 16);
        QCOMPARE(grid->property("rows").toInt(), 9);
        QTRY_VERIFY(grid->height() >= page.height() - 42);
        auto *board = grid->findChild<QQuickItem *>("roomViewport");
        QVERIFY(board);
        const auto room = controller.visibleRooms().value(0).toMap();
        QCOMPARE(room.value("name").toString(), QStringLiteral("home"));
        QCOMPARE(room.value("columns").toInt(), 16);
        QCOMPARE(room.value("rows").toInt(), 9);
        auto *toggle = page.contentItem()->findChild<QQuickItem *>("roomListToggle");
        auto *popup = toggle ? toggle->findChild<QObject *>("visibleRoomsPopup") : nullptr;
        QVERIFY(toggle && popup && !popup->property("visible").toBool());
        // The standalone page has no application header; give it a toolbar offset.
        page.rootObject()->setY(40);
        const auto togglePoint = toggle->mapToScene(toggle->boundingRect().center()).toPoint();
        QCOMPARE(toggle->mapToScene(QPointF()).y(), 40.0);
        QTest::mouseClick(&page, Qt::LeftButton, {}, togglePoint);
        QTRY_VERIFY(popup->property("opened").toBool());
        QCOMPARE(popup->property("width").toInt(), page.width());
        auto *dialog = toggle->findChild<QObject *>("createRoomDialog");
        auto *list = popup->findChild<QObject *>("roomCards");
        QVERIFY(dialog && list);
        auto *tile = qobject_cast<QQuickItem *>(list->property("footerItem").value<QObject *>());
        QVERIFY(tile);
        QTest::mouseClick(&page, Qt::LeftButton, {}, tile->mapToScene(tile->boundingRect().center()).toPoint());
        QTRY_VERIFY(dialog->property("opened").toBool());
        auto *nameField = dialog->findChild<QObject *>("newRoomName");
        auto *columns = dialog->findChild<QObject *>("newRoomColumns");
        auto *rows = dialog->findChild<QObject *>("newRoomRows");
        QVERIFY(nameField && columns && rows);
        QCOMPARE(columns->property("text").toString(), QStringLiteral("16"));
        QCOMPARE(rows->property("text").toString(), QStringLiteral("9"));
        nameField->setProperty("text", QStringLiteral("home"));
        QVERIFY(!dialog->property("valid").toBool());
        nameField->setProperty("text", QStringLiteral("Cripta"));
        columns->setProperty("text", QStringLiteral("24"));
        QVERIFY(dialog->property("valid").toBool());
        QVERIFY(QMetaObject::invokeMethod(dialog, "accept"));
        QTRY_COMPARE(controller.visibleRooms().size(), 2);
        QCOMPARE(controller.visibleRooms().last().toMap().value("columns").toInt(), 24);
        QCOMPARE(controller.currentRoom().value("name").toString(), QStringLiteral("home"));
        QQuickItem *card = nullptr;
        QTRY_VERIFY(QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, card), Q_ARG(int, 1)) && card);
        const auto roomBadge = [&](int index) -> QQuickItem * {
            QQuickItem *room = nullptr;
            QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, room), Q_ARG(int, index));
            return room ? room->findChild<QQuickItem *>("partyBadge") : nullptr;
        };
        QVERIFY(roomBadge(0) && roomBadge(0)->isVisible());
        QCOMPARE(roomBadge(0)->property("text").toString(), "Party · 0");
        {
            SessionController first(data.filePath("first")), second(data.filePath("second"));
            const auto address = QStringLiteral("127.0.0.1:%1").arg(controller.hostingPort());
            first.enter(address, firstCode, -1, "Alice");
            second.enter(address, firstCode, -1, "Bruno");
            QTRY_COMPARE(controller.participants().size(), 3);
            QTRY_VERIFY(roomBadge(0) && roomBadge(0)->property("text").toString() == "Party · 2");
            auto *badge = roomBadge(0);
            QTRY_VERIFY(QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, card), Q_ARG(int, 1)) && card);
            const auto start = badge->mapToScene(badge->boundingRect().center()).toPoint();
            const auto target = card->mapToScene(card->boundingRect().center()).toPoint();
            QTest::mousePress(&page, Qt::LeftButton, {}, start);
            QTest::mouseMove(&page, start + QPoint(14, 0));
            QTest::mouseMove(&page, (start + target) / 2);
            QTest::mouseMove(&page, target);
            QTest::mouseRelease(&page, Qt::LeftButton, {}, target);
            QTRY_COMPARE(first.currentRoom().value("name").toString(), QStringLiteral("Cripta"));
            QTRY_COMPARE(second.currentRoom().value("name").toString(), QStringLiteral("Cripta"));
            QTRY_VERIFY(roomBadge(1) && roomBadge(1)->isVisible() && roomBadge(1)->property("text").toString() == "Party · 2");
            QVERIFY(roomBadge(0) && !roomBadge(0)->isVisible());
            QCOMPARE(controller.currentRoom().value("name").toString(), QStringLiteral("home"));
            auto *names = popup->findChild<QObject *>("connectedPlayerBadges");
            QVERIFY(names);
            QQuickItem *name = nullptr;
            QTRY_VERIFY(QMetaObject::invokeMethod(names, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, name), Q_ARG(int, 0)) && name);
            const auto pinnedId = name->property("userId").toString();
            const bool alice = name->property("text").toString() == "Alice";
            auto dragName = [&](QPoint destination) {
                const auto from = name->mapToScene(name->boundingRect().center()).toPoint();
                QTest::mousePress(&page, Qt::LeftButton, {}, from);
                QTest::mouseMove(&page, from + QPoint(14, 0));
                QTest::mouseMove(&page, (from + destination) / 2);
                QTest::mouseMove(&page, destination);
                QTest::mouseRelease(&page, Qt::LeftButton, {}, destination);
            };
            dragName(target);
            QTRY_VERIFY(controller.playerPins().contains(pinnedId));
            controller.movePartyToRoom("home");
            QTRY_COMPARE((alice ? second : first).currentRoom().value("name").toString(), QStringLiteral("home"));
            QCOMPARE((alice ? first : second).currentRoom().value("name").toString(), QStringLiteral("Cripta"));
            QTRY_VERIFY(roomBadge(0) && roomBadge(0)->isVisible());
            dragName(roomBadge(0)->mapToScene(roomBadge(0)->boundingRect().center()).toPoint());
            QTRY_VERIFY(controller.playerPins().isEmpty());
            QTRY_COMPARE((alice ? first : second).currentRoom().value("name").toString(), QStringLiteral("home"));
            QTest::mouseClick(&page, Qt::LeftButton, {}, target);
            QTRY_COMPARE(controller.currentRoom().value("name").toString(), QStringLiteral("Cripta"));
            QCOMPARE(first.currentRoom().value("name").toString(), QStringLiteral("home"));
            QCOMPARE(second.currentRoom().value("name").toString(), QStringLiteral("home"));
        }
        QTRY_VERIFY(roomBadge(0) && roomBadge(0)->isVisible() && roomBadge(0)->property("text").toString() == "Party · 0");
        QTRY_VERIFY(QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, card), Q_ARG(int, 1)) && card);
        auto *options = card->findChild<QQuickItem *>("roomOptions");
        QVERIFY(options);
        QTest::mouseMove(&page, card->mapToScene(card->boundingRect().center()).toPoint());
        QTRY_VERIFY(options->isVisible());
        QTest::mouseClick(&page, Qt::LeftButton, {}, options->mapToScene(options->boundingRect().center()).toPoint());
        auto *actions = options->findChild<QObject *>("roomActionsMenu");
        QVERIFY(actions);
        QTRY_VERIFY(actions->property("opened").toBool());
        auto *remove = actions->findChild<QQuickItem *>("deleteRoomAction");
        QVERIFY(remove);
        QTest::mouseClick(&page, Qt::LeftButton, {}, remove->mapToScene(remove->boundingRect().center()).toPoint());
        QTRY_COMPARE(controller.visibleRooms().size(), 1);
        QCOMPARE(controller.visibleRooms().first().toMap().value("name").toString(), QStringLiteral("home"));
        const auto panelHeight = popup->property("height").toInt();
        QVERIFY(panelHeight > 0 && panelHeight < page.height());
        auto *close = popup->findChild<QQuickItem *>("roomGalleryClose");
        QVERIFY(close);
        const auto closePoint = close->mapToScene(close->boundingRect().center()).toPoint();
        QVERIFY(qAbs(closePoint.y() + close->height() / 2 - (40 + panelHeight)) <= 1);
        QTest::mouseClick(&page, Qt::LeftButton, {}, closePoint);
        QTRY_VERIFY(!popup->property("visible").toBool());
        page.rootObject()->setY(0);
        auto *rulerButton = grid->findChild<QQuickItem *>("roomRulerButton");
        auto *ruler = grid->findChild<QQuickItem *>("roomRuler");
        QVERIFY(rulerButton && ruler);
        const auto toggleRuler = [&] { QTest::mouseClick(&page, Qt::LeftButton, {}, rulerButton->mapToScene(rulerButton->boundingRect().center()).toPoint()); };
        toggleRuler();
        QTRY_VERIFY(ruler->isVisible());
        const auto measure = [&](int dx, int dy, bool turn = false) {
            const double cell = board->property("cell").toDouble();
            const QPointF start(board->property("originX").toDouble() + 2.5 * cell, board->property("originY").toDouble() + 2.5 * cell);
            const QPoint from = board->mapToScene(start).toPoint(), to = board->mapToScene(start + QPointF(dx * cell, dy * cell)).toPoint();
            QTest::mousePress(&page, Qt::LeftButton, {}, from);
            QTest::mouseMove(&page, to);
            QPoint end = to;
            if (turn) {
                QTest::mousePress(&page, Qt::RightButton, {}, to);
                QTest::mouseRelease(&page, Qt::RightButton, {}, to);
                end = board->mapToScene(start + QPointF((dx + 1) * cell, (dy - 1) * cell)).toPoint();
                QTest::mouseMove(&page, end);
            }
            const auto meters = ruler->property("meters").toDouble();
            QTest::mouseRelease(&page, Qt::LeftButton, {}, end);
            return meters;
        };
        QCOMPARE(measure(0, 0), 0.);
        QCOMPARE(measure(0, 2), 3.);
        QCOMPARE(measure(1, -1), 1.5);
        QCOMPARE(measure(-2, 2), 4.5);
        QCOMPARE(measure(4, 3), 7.5);
        QCOMPARE(measure(1, 1, true), 4.5);
        QVERIFY(!ruler->property("measured").toBool());
        QCOMPARE(board->property("pan").toPoint(), QPoint());
        const auto middleDrag = [&](QPoint offset) {
            const auto start = board->mapToScene({100, 100}).toPoint();
            QTest::mousePress(&page, Qt::MiddleButton, {}, start);
            QTest::mouseMove(&page, start + offset);
            QTest::mouseRelease(&page, Qt::MiddleButton, {}, start + offset);
        };
        const double rulerCell = board->property("cell").toDouble();
        const auto rulerStart = board->mapToScene({board->property("originX").toDouble() + 2.5 * rulerCell,
                                                  board->property("originY").toDouble() + 2.5 * rulerCell}).toPoint();
        const auto checkpoint = rulerStart + QPoint(qRound(rulerCell), qRound(rulerCell));
        const auto endpoint = checkpoint + QPoint(qRound(rulerCell), -qRound(rulerCell));
        const QPoint shift(18, 12);
        QTest::mousePress(&page, Qt::LeftButton, {}, rulerStart);
        QTest::mouseMove(&page, checkpoint);
        QTest::mouseClick(&page, Qt::RightButton, {}, checkpoint);
        QTest::mouseMove(&page, endpoint);
        QCOMPARE(ruler->property("meters").toDouble(), 4.5);
        QTest::mousePress(&page, Qt::MiddleButton, {}, endpoint);
        QTest::mouseMove(&page, endpoint + shift);
        QTest::mouseRelease(&page, Qt::MiddleButton, {}, endpoint + shift);
        QVERIFY(ruler->property("measured").toBool());
        QCOMPARE(ruler->property("meters").toDouble(), 4.5);
        const auto nextCell = endpoint + shift + QPoint(qRound(rulerCell), 0);
        QTest::mouseMove(&page, nextCell);
        QCOMPARE(ruler->property("meters").toDouble(), 6.);
        QTest::mouseRelease(&page, Qt::LeftButton, {}, nextCell);
        QVERIFY(!ruler->property("measured").toBool());
        QCOMPARE(board->property("pan").toPoint(), QPoint(18, 12));
        QVERIFY(ruler->isVisible());
        QTest::keyClick(&page, Qt::Key_R);
        QTRY_VERIFY(!ruler->isVisible());
        middleDrag({-18, -12});
        QCOMPARE(board->property("pan").toPoint(), QPoint());
        QTest::keyClick(&page, Qt::Key_R);
        QTRY_VERIFY(ruler->isVisible());
        auto *cone = grid->findChild<QQuickItem *>("roomConeButton");
        QVERIFY(cone);
        QTest::keyClick(&page, Qt::Key_C);
        QTRY_COMPARE(cone->property("angle").toInt(), 45);
        QVERIFY(!rulerButton->property("checked").toBool());
        QCOMPARE(measure(3, 0), 4.5);
        QVERIFY(!ruler->property("measured").toBool());
        QTest::mouseClick(&page, Qt::LeftButton, {}, cone->mapToScene(cone->boundingRect().center()).toPoint());
        QCOMPARE(cone->property("angle").toInt(), 90);
        QTest::keyClick(&page, Qt::Key_C);
        QTRY_COMPARE(cone->property("angle").toInt(), 360);
        QCOMPARE(cone->property("text").toString(), QStringLiteral("Cerchio"));
        QCOMPARE(measure(0, 2), 3.);
        QTest::mouseClick(&page, Qt::LeftButton, {}, cone->mapToScene(cone->boundingRect().center()).toPoint());
        QTRY_COMPARE(cone->property("angle").toInt(), 0);
        QVERIFY(!ruler->isVisible());
        auto *pencil = grid->findChild<QQuickItem *>("roomPencil");
        auto *textInput = grid->findChild<QQuickItem *>("roomTextInput");
        QVERIFY(pencil && pencil->isVisible() && textInput);
        const auto mark = board->mapToScene({board->width()/2, board->height()/2}).toPoint();
        auto *swatch = grid->findChild<QQuickItem *>("roomInkColor");
        auto *pick = grid->findChild<QQuickItem *>("roomPickColor");
        QVERIFY(swatch && pick);
        QTest::mouseClick(&page, Qt::LeftButton, {}, swatch->mapToScene(swatch->boundingRect().center()).toPoint());
        QTRY_VERIFY(pick->isVisible());
        QTest::mouseClick(&page, Qt::LeftButton, {}, pick->mapToScene(pick->boundingRect().center()).toPoint());
        const auto blank = board->mapToScene({board->property("originX").toDouble()+4.4*rulerCell,
                                              board->property("originY").toDouble()+3.4*rulerCell}).toPoint();
        QTest::mouseClick(&page, Qt::LeftButton, {}, blank);
        QTRY_COMPARE(swatch->property("background").value<QQuickItem *>()->property("color").value<QColor>(), QColor("#f8f8f5"));
        QTest::mouseClick(&page, Qt::LeftButton, {}, pencil->mapToScene(pencil->boundingRect().center()).toPoint());
        QTest::mousePress(&page, Qt::LeftButton, {}, mark);
        QTest::mouseMove(&page, mark + QPoint(10,12));
        QTest::mouseRelease(&page, Qt::LeftButton, {}, mark + QPoint(16,12));
        const auto annotations = [&] { return controller.currentRoom().value("annotations").toList(); };
        QTRY_COMPARE(annotations().size(), 1);
        QVERIFY(annotations().first().toMap().value("points").toList().first().toPointF().x() > 0);
        QTest::keyClick(&page, Qt::Key_T);
        QTest::mouseClick(&page, Qt::LeftButton, {}, mark);
        QTRY_VERIFY(textInput->hasActiveFocus());
        QTest::keyClick(&page, Qt::Key_T);
        QTest::keyClick(&page, Qt::Key_Return);
        QTRY_COMPARE(annotations().size(), 2);
        QCOMPARE(annotations().last().toMap().value("text").toString(), "t");
        auto *handle = grid->findChild<QQuickItem *>("roomTextResizeHandle");
        QVERIFY(handle);
        const auto anchor = [&] { return annotations().last().toMap().value("points").toList().first().toPointF(); };
        const auto before = anchor();
        const auto inside = mark + QPoint(1,2);
        QTest::mouseClick(&page, Qt::LeftButton, {}, inside);
        QTRY_VERIFY(handle->isVisible());
        QVERIFY(!textInput->isVisible());
        QTest::mousePress(&page, Qt::LeftButton, {}, inside);
        QTest::mouseMove(&page, inside + QPoint(24,16));
        const auto dragCorner = handle->mapToScene({});
        QTest::mouseRelease(&page, Qt::LeftButton, {}, inside + QPoint(24,16));
        QCOMPARE(handle->mapToScene({}), dragCorner);
        QTRY_VERIFY(anchor().x() > before.x() && anchor().y() > before.y());
        const auto corner = handle->mapToScene(handle->boundingRect().center()).toPoint();
        QTest::mousePress(&page, Qt::LeftButton, {}, corner);
        QTest::mouseMove(&page, corner + QPoint(18,18));
        QTest::mouseRelease(&page, Qt::LeftButton, {}, corner + QPoint(18,18));
        QTRY_VERIFY(annotations().last().toMap().value("size").toDouble() > 0.45);
        QCOMPARE(annotations().size(), 2);
        QTest::keyClick(&page, Qt::Key_T);
        QTRY_VERIFY(!grid->findChild<QQuickItem *>("roomTextTool")->property("checked").toBool());
        QTest::mouseClick(&page, Qt::LeftButton, {}, inside + QPoint(24,16));
        QTRY_VERIFY(handle->isVisible());
        QTest::mousePress(&page, Qt::LeftButton, {}, mark);
        QTest::mouseMove(&page, mark + QPoint(-30,20));
        QTest::mouseRelease(&page, Qt::LeftButton, {}, mark + QPoint(-30,20));
        const auto strokeAnchor = [&] { return annotations().first().toMap().value("points").toList().first().toPointF(); };
        QTRY_VERIFY(strokeAnchor().x() < before.x());
        const auto grip = handle->mapToScene(handle->boundingRect().center()).toPoint();
        QTest::mousePress(&page, Qt::LeftButton, {}, grip);
        QTest::mouseMove(&page, grip + QPoint(14,14));
        QTest::mouseRelease(&page, Qt::LeftButton, {}, grip + QPoint(14,14));
        QTRY_VERIFY(annotations().first().toMap().value("size").toDouble() > 0.065);
        const QPoint pos = board->mapToScene({200, 100}).toPoint();
        const QPoint delta(35, 18);
        QTest::mousePress(&page, Qt::LeftButton, {}, pos);
        QTest::mouseMove(&page, pos + delta);
        QTest::mouseRelease(&page, Qt::LeftButton, {}, pos + delta);
        QCOMPARE(board->property("pan").toPoint(), delta);
        const auto columnAtPointer = [&] {
            return (200.0 - board->property("originX").toDouble()) / board->property("cell").toDouble();
        };
        const double column = columnAtPointer();
        const auto initialZoom = board->property("zoom").toDouble();
        const auto scrollLayer = [&](int direction) {
            QWheelEvent event(pos, page.mapToGlobal(pos), {}, QPoint(0, 120 * direction), Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(&page, &event);
            return grid->property("activeLayer").toInt();
        };
        grid->setProperty("activeLayer", 0);
        QCOMPARE(scrollLayer(1), 1);
        QCOMPARE(scrollLayer(1), 2);
        QCOMPARE(scrollLayer(1), 2);
        QCOMPARE(scrollLayer(-1), 1);
        QCOMPARE(scrollLayer(-1), 0);
        QCOMPARE(scrollLayer(-1), 0);
        QCOMPARE(board->property("zoom").toDouble(), initialZoom);
        QWheelEvent wheel(pos, page.mapToGlobal(pos), {}, QPoint(0, 120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(&page, &wheel);
        QTRY_VERIFY(board->property("zoom").toDouble() > 1);
        QVERIFY(qAbs(columnAtPointer() - column) < 0.0001);
        QWheelEvent zoomOut(pos, page.mapToGlobal(pos), {}, QPoint(0, -2400), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(&page, &zoomOut);
        QVERIFY(board->property("zoom").toDouble() > 0);
        QVERIFY(board->property("zoom").toDouble() < 0.05);
        QVERIFY(qAbs(columnAtPointer() - column) < 0.0001);
        const auto initialWidth = grid->width();
        QTRY_VERIFY(grid->property("canExpand").toBool());
        controller.expandRoom(QStringLiteral("home"), QStringLiteral("left"), 4);
        QTRY_COMPARE(grid->property("columns").toInt(), 20);
        QCOMPARE(controller.currentRoom().value("left").toInt(), -4);
        QCOMPARE(grid->property("rows").toInt(), 9);
        page.resize(1600, 1000);
        QTRY_VERIFY(grid->width() > initialWidth && grid->height() >= page.height() - 42);
        QTRY_COMPARE(controller.participants().size(), 1);
        const auto localParticipant = controller.participants().front().toMap();
        QVERIFY(localParticipant.value(QStringLiteral("isHost")).toBool());
        QVERIFY(localParticipant.value(QStringLiteral("isSelf")).toBool());
        QCOMPARE(localParticipant.value(QStringLiteral("displayName")).toString(), QStringLiteral("Marta"));
        QVERIFY(!controller.inviteEndpoints().isEmpty());
        QVERIFY(controller.inviteEndpoints().front().endsWith(QStringLiteral(":%1").arg(controller.hostingPort())));
        QCOMPARE(controller.inviteCode(), firstCode);
        const SessionCode code(firstCode.toStdString());

        SessionController otherWindow(data.path());
        otherWindow.openHostedCampaign(0);
        otherWindow.startHosting(0, QStringLiteral("Marta"));
        QTRY_VERIFY_WITH_TIMEOUT(!otherWindow.busy(), 5000);
        QCOMPARE(otherWindow.hostingPort(), 0);
        QVERIFY(!otherWindow.errorMessage().isEmpty());

        auto join = player.joinSession("127.0.0.1", static_cast<std::uint16_t>(controller.hostingPort()), code);
        QCOMPARE(join.wait_for(5s), std::future_status::ready);
        joined = join.get();
        QVERIFY(joined->userToken);
        QTRY_COMPARE_WITH_TIMEOUT(controller.participants().size(), 2, 5000);
        const auto playerRow = controller.participants().back().toMap();
        QCOMPARE(playerRow.value(QStringLiteral("userId")).toString(), QString::fromStdString(joined->userId));
        QVERIFY(!playerRow.value(QStringLiteral("isHost")).toBool());
        QVERIFY(!playerRow.value(QStringLiteral("isSelf")).toBool());

        auto info = player.getSessionInfo();
        QCOMPARE(info.wait_for(5s), std::future_status::ready);
        QCOMPARE(QString::fromStdString(info.get().at("name").get<std::string>()), name);

        controller.stopHosting();
        QTRY_VERIFY_WITH_TIMEOUT(player.getClientState().state == ClientConnectionState::Disconnected, 5000);
        QCOMPARE(controller.hostingPort(), 0);
        QVERIFY(controller.participants().isEmpty());
        QVERIFY(controller.inviteCode().isEmpty());
        QVERIFY(!controller.hostedCampaignOpen());
        QCOMPARE(controller.hostedCampaigns().size(), 1);
        QCOMPARE(controller.hostedCampaigns().front().toMap().value(QStringLiteral("name")).toString(), name);
    }

    SessionController reopened(data.path());
    reopened.openHostedCampaign(0);
    QCOMPARE(reopened.inviteCode(), firstCode);
    reopened.startHosting(0, QStringLiteral("Marta"));
    QTRY_VERIFY_WITH_TIMEOUT(!reopened.busy(), 5000);
    QVERIFY2(reopened.hostingPort() > 0, qPrintable(reopened.errorMessage()));
    QCOMPARE(reopened.inviteCode(), firstCode);
    const SessionCode code(firstCode.toStdString());
    auto resume = player.resumeSession("127.0.0.1", static_cast<std::uint16_t>(reopened.hostingPort()), code, *joined->userToken);
    QCOMPARE(resume.wait_for(5s), std::future_status::ready);
    const auto restored = resume.get();
    QCOMPARE(restored.userId, joined->userId);
    QVERIFY(!restored.userToken);
    QTRY_COMPARE_WITH_TIMEOUT(reopened.participants().size(), 2, 5000);
    player.disconnectFromHost();
    QTRY_COMPARE_WITH_TIMEOUT(reopened.participants().size(), 1, 5000);
}

QTEST_MAIN(SessionControllerTest)
#include "session_controller_test.moc"
