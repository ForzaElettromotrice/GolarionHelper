#include "../controllers/catalog_editor.hpp"
#include "golarion/catalog/catalog_reader.hpp"
#include "golarion/character/class_definition_manager.hpp"
#include "golarion/character/race_definition_manager.hpp"
#include "golarion/character/spell_definition_manager.hpp"
#include "golarion/equipment/item_definition_manager.hpp"
#include "golarion/character/feats.hpp"
#include "golarion/character/feat_definition_manager.hpp"
#include "golarion/resource/resource_manager.hpp"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QProcess>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QTemporaryDir>
#include <QTest>
#include <nlohmann/json.hpp>

#include <memory>

namespace
{
    using Json = nlohmann::json;

    void write(const QString &path, const QByteArray &bytes)
    {
        QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QCOMPARE(file.write(bytes), bytes.size());
    }

    QByteArray read(const QString &path)
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) return {};
        return file.readAll();
    }

    QQuickItem *item(QQuickItem *parent, const QString &name)
    {
        if (parent->isVisible() && parent->objectName() == name) return parent;
        for (auto *child : parent->childItems())
            if (auto *found = item(child, name)) return found;
        return nullptr;
    }
}

class CatalogEditorTest final : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void authorAndReopen()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto sources = directory.filePath("sources");
        const auto runtime = directory.filePath("runtime");
        QVERIFY(QDir().mkpath(sources + "/feat-library"));
        write(runtime + "/feat-library/index.json", "[]");
        const auto source = sources + "/feat-library/t/testFeat.json";
        const auto copy = runtime + "/feat-library/t/testFeat.json";
        golarion::catalog::setDirectory(QDir(runtime).filesystemPath());
        CatalogEditor editor(sources, runtime);

        QQuickView view;
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.resize(900, 760);
        view.setInitialProperties({{"editor", QVariant::fromValue(&editor)}});
        view.setSource(QUrl("qrc:/catalog-editor-test/CatalogPage.qml"));
        QVERIFY2(view.status() == QQuickView::Ready, qPrintable(view.errors().isEmpty() ? QString{} : view.errors().first().toString()));
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        auto *page = view.rootObject();
        auto click = [&](const QString &name) {
            QTRY_VERIFY2(item(page, name), qPrintable(name));
            auto *control = item(page, name);
            QVERIFY(QMetaObject::invokeMethod(control, "click"));
        };
        auto type = [&](const QString &field, const QString &text) {
            QTRY_VERIFY2(item(page, "catalogField_" + field), qPrintable(field));
            auto *input = item(page, "catalogField_" + field);
            input->forceActiveFocus();
            QTest::keyClick(&view, Qt::Key_A, Qt::ControlModifier);
            for (const auto letter : text) QTest::keyClick(&view, letter.toLatin1());
        };
        click("catalogFeatCategory");
        click("newCatalogFeat");
        type("name", "Talento di prova");
        type("id", "testFeat");
        type("description", "Un talento di prova");
        click("catalogGroup_requirements");
        click("catalogAddEntry");
        type("description", "Livello 1");
        type("expression", "@level");
        QVERIFY(QMetaObject::invokeMethod(page, "goBack"));
        QVERIFY(QMetaObject::invokeMethod(page, "goBack"));
        click("catalogGroup_effects");
        click("catalogAddEntry");
        QTRY_VERIFY(item(view.contentItem(), "catalogPick_modifier"));
        QVERIFY(QMetaObject::invokeMethod(item(view.contentItem(), "catalogPick_modifier"), "click"));
        type("resource", "initiative");
        type("description", "Iniziativa");
        type("expression", "2");
        click("saveCatalogFeat");
        QTRY_VERIFY(!page->property("saving").toBool());
        QVERIFY2(QFile::exists(source), qPrintable(page->property("errorMessage").toString()));
        QCOMPARE(read(copy), read(source));
        const auto saved = Json::parse(read(source).toStdString());
        QCOMPARE(saved.at("name").get<std::string>(), "Talento di prova");
        QCOMPARE(saved.at("effects").at(0).at("resource").get<std::string>(), "initiative");
        QCOMPARE(saved.at("requirements").at(0).at("expression").get<std::string>(), "@level");
        QVERIFY(!golarion::FeatDefinitionManager::instance().contains("testFeat"));

        QProcess child;
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert("GOLARION_TEST_AUTHORED_CATALOG", runtime);
        child.setProcessEnvironment(env);
        child.start(QCoreApplication::applicationFilePath(), {"loadSavedCatalog"});
        QVERIFY(child.waitForFinished(15000));
        QVERIFY2(child.exitStatus() == QProcess::NormalExit && child.exitCode() == 0, child.readAllStandardOutput().constData());

        const auto opened = editor.openDefinition("feat", "testFeat");
        const auto revision = opened.value("revision").toString();
        QVERIFY(!revision.isEmpty());
        QVERIFY(editor.saveDefinition("feat", {}, {}, opened.value("document").toString()).contains("error"));
        auto invalid = saved;
        invalid["effects"][0]["type"] = "unknown";
        QVERIFY(editor.saveDefinition("feat", "testFeat", revision, QString::fromStdString(invalid.dump())).contains("error"));
        invalid = saved;
        invalid["id"] = "../outside";
        QVERIFY(editor.saveDefinition("feat", {}, {}, QString::fromStdString(invalid.dump())).contains("error"));
        QCOMPARE(read(copy), read(source));
        auto edited = saved;
        edited["name"] = "Talento rivisto";
        QVERIFY(!editor.saveDefinition("feat", "testFeat", revision, QString::fromStdString(edited.dump(2))).contains("error"));
        QVERIFY(editor.saveDefinition("feat", "testFeat", revision, opened.value("document").toString()).contains("error"));
        QVERIFY(Json::parse(read(source).toStdString()) == edited);
        QVERIFY(Json::parse(read(runtime + "/feat-library/index.json").toStdString()).at(0).at("name") == "Talento rivisto");
        QCOMPARE(editor.entries("feat").value("entries").toList().size(), 1);
    }

    void preservesNestedChoicesAndRecoversInterruptedPublication()
    {
        QTemporaryDir directory;
        const auto sources = directory.filePath("sources");
        const auto runtime = directory.filePath("runtime");
        golarion::catalog::setDirectory(QDir(runtime).filesystemPath());
        const auto relative = "/feat-library/n/nestedFeat.json";
        const auto index = runtime + "/feat-library/index.json";
        const auto pending = runtime + "/feat-library/.pending-feat-edit";
        const QByteArray original = R"({
  "id":"nestedFeat","name":"Scelta","description":"Descrizione","types":["combat","critical"],
  "repeatability":"differentChoices","choices":[{"id":"choice","prompt":"Scegli","selectionCount":1,
  "options":[{"id":"bonus","name":"Beneficio","effects":[{"id":"temp","type":"temporaryHitPoints",
  "expression":"2","durationRounds":9223372036854775807}]}]}]
})";
        write(sources + relative, original);
        write(index, "[]");
        const auto revision = QCryptographicHash::hash(original, QCryptographicHash::Sha256).toHex();
        write(pending, QByteArray::fromStdString(Json{{"id", "nestedFeat"}, {"revision", revision.toStdString()}}.dump()));
        CatalogEditor editor(sources, runtime);
        QVERIFY(!QFileInfo::exists(pending));
        QCOMPARE(read(runtime + relative), original);
        QCOMPARE(Json::parse(read(index).toStdString()).at(0).at("types").size(), 2u);
        const auto opened = editor.openDefinition("feat", "nestedFeat");
        auto draft = Json::parse(opened.value("document").toString().toStdString());
        QVERIFY(draft["choices"][0]["options"][0]["effects"][0]["durationRounds"].is_string());
        auto result = editor.saveDefinition("feat", "nestedFeat", opened.value("revision").toString(), opened.value("document").toString());
        QVERIFY2(!result.contains("error"), qPrintable(result.value("error").toString()));
        QCOMPARE(read(sources + relative), original);
        draft["description"] = "Una nuova descrizione";
        result = editor.saveDefinition("feat", "nestedFeat", opened.value("revision").toString(), QString::fromStdString(draft.dump(2)));
        QVERIFY2(!result.contains("error"), qPrintable(result.value("error").toString()));
        auto expected = Json::parse(original.toStdString());
        expected["description"] = "Una nuova descrizione";
        QVERIFY(Json::parse(read(sources + relative).toStdString()) == expected);
        QCOMPARE(read(sources + relative), read(runtime + relative));

        // A runtime destination that cannot be staged must not leak a new source or index entry.
        write(runtime + "/feat-library/b", "occupied");
        draft["id"] = "brokenDestination";
        const auto beforeIndex = read(index);
        QVERIFY(editor.saveDefinition("feat", {}, {}, QString::fromStdString(draft.dump())).contains("error"));
        QVERIFY(!QFileInfo::exists(sources + "/feat-library/b/brokenDestination.json"));
        QCOMPARE(read(index), beforeIndex);
        CatalogEditor reopened(sources, runtime);
        QVERIFY(!QFileInfo::exists(pending));
    }

    void publishCatalogFamilies()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto sources = directory.filePath("sources");
        const auto runtime = directory.filePath("runtime");
        for (const auto *library : {"feat-library", "race-library", "spell-library", "item-library", "class-library"})
        {
            QVERIFY(QDir().mkpath(QDir(sources).filePath(library)));
            write(QDir(runtime).filePath(QString::fromLatin1(library) + "/index.json"), "[]");
        }
        const auto classPath = "/class-library/classes/sorcerer.json";
        const QByteArray initial = R"({
            "type":"sorcerer","name":"Stregone","description":"Prima versione","hitDie":6,"skillRanksPerLevel":2,
            "classSkills":["skill.fly"],"progression":[],"features":[{"id":"bloodline","name":"Stirpe","description":"Stirpe",
            "progression":[{"id":"first","level":1}]}],"bindings":[]})";
        write(sources + classPath, initial);
        write(runtime + classPath, initial);
        write(runtime + "/class-library/index.json", R"([{"type":"sorcerer","name":"Stregone"}])");
        write(runtime + "/class-library/meta/sorcerer.json", R"({"archetypes":[],"optionSets":[]})");
        golarion::catalog::setDirectory(QDir(runtime).filesystemPath());
        CatalogEditor editor(sources, runtime);

        const auto create = [&](const char *kind, const Json &doc, const char *path) {
            const auto draft = QString::fromStdString(doc.dump());
            const auto saved = editor.saveDefinition(kind, {}, {}, draft);
            QVERIFY2(!saved.contains("error"), qPrintable(saved.value("error").toString()));
            QVERIFY(saved.contains("revision"));
            QCOMPARE(read(sources + path), read(runtime + path));
            QVERIFY(Json::parse(read(sources + path).toStdString()) == doc);
            QCOMPARE(editor.openDefinition(kind, QString::fromStdString(doc.at("id"))).value("revision"), saved.value("revision"));
            QVERIFY(editor.saveDefinition(kind, {}, {}, draft).contains("error"));
        };
        const auto empty = Json::array();
        const Json race{{"id","testRace"},{"name","Razza di prova"},{"qualities",empty},{"standardFeatures",empty},{"alternateFeatures",empty}};
        create("race", race, "/race-library/races/testRace.json");
        auto spell = Json::parse(read(QStringLiteral(GOLARION_TEST_CATALOG_SOURCES) + "/spell-library/f/fireball.json").toStdString());
        spell["id"] = "testSpell";
        create("spell", spell, "/spell-library/t/testSpell.json");
        const auto spellIndex = Json::parse(read(runtime + "/spell-library/index.json").toStdString());
        QVERIFY(spellIndex.at(0).at("levels").at("sorcerer") == 3);
        spell["id"] = "badLevel";
        spell["spellLevelByClass"]["SORCERER"] = 10;
        QVERIFY(editor.saveDefinition("spell", {}, {}, QString::fromStdString(spell.dump())).contains("error"));
        QVERIFY(!QFileInfo::exists(sources + "/spell-library/b/badLevel.json"));

        const Json equipment = Json::parse(R"({"id":"testItem","name":"Sacca","weightGrams":12,"volumeMilliliters":30,"tags":["bag"],
            "usagePools":[{"id":"charges","capacity":3}],"container":{"maximumContentsWeightGrams":9223372036854775807,
            "quantityLimits":[{"maximumQuantity":3,"selector":{"tags":["potion"]}}]},
            "effects":[{"id":"note","activation":"possessed","type":"reminder","message":"Promemoria"}]})");
        create("item", equipment, "/item-library/t/testItem.json");
        const auto openedItem = editor.openDefinition("item", "testItem");
        const auto itemDraft = Json::parse(openedItem.value("document").toString().toStdString());
        QVERIFY(itemDraft.at("container").at("maximumContentsWeightGrams") == "9223372036854775807");
        QVERIFY(!editor.saveDefinition("item", "testItem", openedItem.value("revision").toString(), openedItem.value("document").toString()).contains("error"));

        const Json set = Json::parse(R"({"id":"test.options","name":"Stirpi","description":"Stirpi disponibili","options":[
            {"id":"dragon","name":"Drago","description":"Drago","progression":[{"id":"claws","level":1}]}]})");
        create("optionSet", set, "/class-library/options/test.options.json");
        const Json archetype = Json::parse(R"({"id":"sorcerer.archetype.test","classType":"sorcerer","name":"Archetipo di prova",
            "description":"Un archetipo","affectedFeatures":[{"featureId":"bloodline","type":"alter"}]})");
        create("archetype", archetype, "/class-library/archetypes/sorcerer.archetype.test.json");

        QVERIFY(editor.saveDefinition("class", {}, {}, initial).contains("error"));
        const auto original = editor.openDefinition("class", "sorcerer");
        auto revised = Json::parse(initial.toStdString());
        revised["name"] = "Stregone rivisto";
        revised["bindings"].push_back(Json::parse(R"({"id":"selectBloodline","classType":"sorcerer","featureId":"bloodline",
            "acquisitionIds":["first"],"choice":{"id":"ancestry","prompt":"Scegli","selectionCount":1,"optionSet":"test.options"}})"));
        auto result = editor.saveDefinition("class", "sorcerer", original.value("revision").toString(), QString::fromStdString(revised.dump()));
        QVERIFY2(!result.contains("error"), qPrintable(result.value("error").toString()));
        const auto sourcesFeatures = editor.classFeatures("sorcerer").value("features").toList();
        QCOMPARE(sourcesFeatures.size(), 1);
        const auto stages = sourcesFeatures.first().toMap().value("progression").toList();
        QCOMPARE(stages.size(), 2);
        QVERIFY(stages.last().toMap().value("id").toString().endsWith(".claws"));
        auto invalidArchetype = archetype;
        invalidArchetype["id"] = "sorcerer.archetype.invalid";
        invalidArchetype["removedAcquisitionIds"] = {"missing"};
        QVERIFY(editor.saveDefinition("archetype", {}, {}, QString::fromStdString(invalidArchetype.dump())).contains("error"));
        const auto meta = Json::parse(read(runtime + "/class-library/meta/sorcerer.json").toStdString());
        QVERIFY(meta.at("optionSets") == Json::array({"test.options"}));
        QVERIFY(meta.at("archetypes").at(0).at("name") == archetype.at("name"));
        QCOMPARE(editor.entries("class").value("entries").toList().first().toMap().value("id").toString(), "sorcerer");
        revised["bindings"][0]["choice"]["optionSet"] = "missing";
        const auto before = read(sources + classPath);
        QVERIFY(editor.saveDefinition("class", "sorcerer", result.value("revision").toString(), QString::fromStdString(revised.dump())).contains("error"));
        QCOMPARE(read(sources + classPath), before);
        QCOMPARE(read(runtime + classPath), before);
        QVERIFY(editor.openDefinition("race", "../outside").contains("error"));
        QVERIFY(editor.entries("unknown").contains("error"));
        const auto &classes = golarion::ClassDefinitionManager::instance();
        QCOMPARE(classes.get(golarion::CharacterClassType::Sorcerer).name, "Stregone");
        QVERIFY(classes.listArchetypes(golarion::CharacterClassType::Sorcerer).empty());
        QVERIFY(!golarion::SpellDefinitionManager::instance().contains("testSpell"));
        QVERIFY(!golarion::ItemDefinitionManager::instance().contains("testItem"));
        QVERIFY(golarion::RaceDefinitionManager::instance().listRaces().empty());

        QProcess child;
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert("GOLARION_TEST_AUTHORED_FAMILIES", runtime);
        child.setProcessEnvironment(env);
        child.start(QCoreApplication::applicationFilePath(), {"loadSavedFamilies"});
        QVERIFY(child.waitForFinished(15000));
        QVERIFY2(child.exitStatus() == QProcess::NormalExit && child.exitCode() == 0, child.readAllStandardOutput().constData());
    }

    void loadSavedFamilies()
    {
        const auto path = qEnvironmentVariable("GOLARION_TEST_AUTHORED_FAMILIES");
        if (path.isEmpty()) QSKIP("Run in a fresh process with the published catalog");
        golarion::catalog::setDirectory(QDir(path).filesystemPath());
        const auto &classes = golarion::ClassDefinitionManager::instance();
        const auto &sorcerer = classes.get(golarion::CharacterClassType::Sorcerer);
        QCOMPARE(sorcerer.name, "Stregone rivisto");
        QCOMPARE(sorcerer.features.at(0).progression.at(0).choices.at(0).options.at(0).id, "dragon");
        QCOMPARE(classes.listArchetypes(sorcerer.type).at(0).id, "sorcerer.archetype.test");
        QCOMPARE(classes.getArchetype("sorcerer.archetype.test").classType, sorcerer.type);
        QCOMPARE(golarion::RaceDefinitionManager::instance().get("testRace").name, "Razza di prova");
        QCOMPARE(golarion::SpellDefinitionManager::instance().get("testSpell").spellLevelByClass.at(sorcerer.type), 3);
        QCOMPARE(golarion::ItemDefinitionManager::instance().get("testItem").usagePools.at(0).capacity, 3);
    }

    void browseOfficialCategories()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto sources = directory.filePath("sources");
        const auto runtime = directory.filePath("runtime");
        const QDir catalog(QStringLiteral(GOLARION_TEST_CATALOG_SOURCES));
        struct Sample { QString category, path, group; };
        const auto archetype = QDir(catalog.filePath("class-library/archetypes")).entryList({"sorcerer.*.json"}, QDir::Files).value(0);
        const QList<Sample> samples{
            {"Race", "race-library/races/reptoid.json", "standardFeatures"},
            {"Class", "class-library/classes/sorcerer.json", "progression"},
            {"Archetype", "class-library/archetypes/" + archetype, "affectedFeatures"},
            {"OptionSet", "class-library/options/sorcerer.bloodlines.json", "options"},
            {"Item", "item-library/d/dagger.json", "effects"},
            {"Spell", "spell-library/f/fireball.json", "spellLevelByBloodline"}};
        for (const auto &sample : samples)
        {
            auto bytes = read(catalog.filePath(sample.path));
            QVERIFY(!bytes.isEmpty());
            if (sample.category == "Spell")
            {
                auto spell = Json::parse(bytes.toStdString());
                spell["spellLevelByBloodline"] = nullptr;
                bytes = QByteArray::fromStdString(spell.dump());
            }
            write(QDir(sources).filePath(sample.path), bytes);
            write(QDir(runtime).filePath(sample.path), bytes);
        }
        write(runtime + "/spell-library/index.json", R"([{"id":"fireball","name":"Palla di Fuoco","levels":{"sorcerer":3,"wizard":3,"magus":3,"arcanist":3,"occultist":3,"bloodrager":3}}])");
        write(runtime + "/class-library/index.json", R"([{"type":"sorcerer","name":"Stregone"}])");
        const auto archetypeId = QFileInfo(archetype).completeBaseName().toStdString();
        write(runtime + "/class-library/meta/sorcerer.json", QByteArray::fromStdString(Json{
            {"optionSets", {"sorcerer.bloodlines"}}, {"archetypes", Json::array({{{"id", archetypeId}, {"name", "Archetipo"}}})}}.dump()));
        for (const auto *library : {"feat-library", "race-library", "item-library"})
            write(QDir(runtime).filePath(QString::fromLatin1(library) + "/index.json"), "[]");
        golarion::catalog::setDirectory(QDir(runtime).filesystemPath());
        CatalogEditor editor(sources, runtime);

        QQuickView view;
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.resize(900, 680);
        view.setInitialProperties({{"editor", QVariant::fromValue(&editor)}});
        view.setSource(QUrl("qrc:/catalog-editor-test/CatalogPage.qml"));
        QVERIFY(view.status() == QQuickView::Ready);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        auto *page = view.rootObject();
        auto click = [&](const QString &name) {
            QTRY_VERIFY2(item(view.contentItem(), name), qPrintable(name));
            QVERIFY(QMetaObject::invokeMethod(item(view.contentItem(), name), "click"));
        };
        auto back = [&] { QVERIFY(QMetaObject::invokeMethod(page, "goBack")); };
        for (const auto &sample : samples)
        {
            const auto id = QFileInfo(sample.path).completeBaseName();
            click("catalog" + sample.category + "Category");
            QCOMPARE(item(page, "newCatalog" + sample.category) != nullptr, sample.category != "Class");
            click("catalogEntry_" + id);
            auto *idField = item(page, sample.category == "Class" ? "catalogField_type" : "catalogField_id");
            QVERIFY(idField && idField->property("readOnly").toBool());
            click("catalogGroup_" + sample.group);
            if (sample.category == "Class")
            {
                click("catalogGroup_0");
                auto *bonus = item(page, "catalogField_baseAttackBonus");
                QVERIFY(bonus);
                bonus->forceActiveFocus();
                QTest::keyClick(&view, Qt::Key_A, Qt::ControlModifier);
                QTest::keyClick(&view, Qt::Key_1);
                click("saveCatalogClass");
                QTRY_VERIFY(!page->property("saving").toBool());
                QVERIFY2(page->property("errorMessage").toString().isEmpty(), qPrintable(page->property("errorMessage").toString()));
                const auto saved = Json::parse(read(QDir(sources).filePath(sample.path)).toStdString());
                QVERIFY(saved.at("progression").at(0).at("baseAttackBonus") == 1);
                back();
            }
            if (sample.category == "Archetype")
            {
                click("catalogGroup_0");
                auto *field = item(page, "catalogField_featureId");
                QVERIFY(field);
                const auto feature = field->property("text").toString();
                click("catalogChoose_featureId");
                auto *search = item(view.contentItem(), "catalogPickerSearch");
                QVERIFY(search && search->setProperty("text", feature));
                click("catalogPick_" + feature);
                back();
            }
            if (sample.category == "Item")
            {
                click("catalogGroup_0");
                auto *activation = item(page, "catalogField_activation");
                QVERIFY(activation);
                QCOMPARE(activation->property("currentValue").toString(), "possessed");
                back();
            }
            if (sample.category == "Spell")
            {
                click("catalogAddEntry");
                auto *search = item(view.contentItem(), "catalogPickerSearch");
                QVERIFY(search && search->setProperty("text", "DRACONIC"));
                click("catalogPick_DRACONIC");
                auto *level = item(page, "catalogField_DRACONIC");
                QVERIFY(level);
                level->forceActiveFocus();
                QTest::keyClick(&view, Qt::Key_A, Qt::ControlModifier);
                QTest::keyClick(&view, Qt::Key_3);
                click("saveCatalogSpell");
                QTRY_VERIFY(!page->property("saving").toBool());
                QVERIFY2(page->property("errorMessage").toString().isEmpty(), qPrintable(page->property("errorMessage").toString()));
                const auto saved = Json::parse(read(QDir(sources).filePath(sample.path)).toStdString());
                QVERIFY(saved.at("spellLevelByBloodline").at("DRACONIC") == 3);
            }
            back();
            back();
            back();
        }
    }

    void formCoversOfficialDefinitions()
    {
        QQmlEngine engine;
        QQmlComponent helper(&engine);
        helper.setData(R"(
            import QtQml
            import "CatalogSchema.js" as Schema
            QtObject {
                function inspect(kind, value, path) {
                    if (value === null) return
                    if (kind.startsWith("list.") || kind.startsWith("map.")) {
                        const item = kind.slice(kind.indexOf(".") + 1)
                        for (const key of Object.keys(value)) inspect(item, value[key], path + "/" + key)
                    } else if (Schema.isGroup(kind)) {
                        const fields = Schema.fields(kind, value)
                        for (const key of Object.keys(value)) {
                            if (key === "type" && Schema.isEffect(kind)) continue
                            const field = fields.find(entry => entry.key === key)
                            if (!field) throw new Error(path + "/" + key)
                            inspect(field.kind, value[key], path + "/" + key)
                        }
                    } else if (kind === "integer" && !Number.isInteger(value) || kind === "boolean" && typeof value !== "boolean" ||
                        kind !== "integer" && kind !== "boolean" && typeof value !== "string") {
                        throw new Error(path + ": wrong control " + kind)
                    } else if (Schema.enumValues[kind] && !Schema.enumValues[kind].split(" ").includes(value)) {
                        throw new Error(path + " = " + value)
                    }
                }
                function check(kind, text) {
                    try { inspect(kind, JSON.parse(text), ""); return "" }
                    catch (error) { return String(error) }
                }
            })", QUrl("qrc:/catalog-editor-test/coverage.qml"));
        std::unique_ptr<QObject> checker(helper.create());
        QVERIFY2(checker, qPrintable(helper.errorString()));
        const QDir catalog(QStringLiteral(GOLARION_TEST_CATALOG_SOURCES));
        const QMap<QString, QString> folders{{"feat", "feat-library"}, {"race", "race-library/races"},
            {"class", "class-library/classes"}, {"optionSet", "class-library/options"}, {"archetype", "class-library/archetypes"},
            {"spell", "spell-library"}, {"item", "item-library"}};
        for (auto it = folders.begin(); it != folders.end(); ++it)
        {
            int checked = 0;
            QDirIterator files(catalog.filePath(it.value()), {"*.json"}, QDir::Files, QDirIterator::Subdirectories);
            while (files.hasNext())
            {
                const auto path = files.next();
                QVariant missing;
                QVERIFY(QMetaObject::invokeMethod(checker.get(), "check", Q_RETURN_ARG(QVariant, missing),
                    Q_ARG(QVariant, it.key()), Q_ARG(QVariant, QString::fromUtf8(read(path)))));
                QVERIFY2(missing.toString().isEmpty(), qPrintable(path + " " + missing.toString()));
                ++checked;
            }
            QVERIFY(checked > 0);
        }
    }

    void loadSavedCatalog()
    {
        const auto path = qEnvironmentVariable("GOLARION_TEST_AUTHORED_CATALOG");
        if (path.isEmpty()) QSKIP("Run in a fresh process with the catalog saved by the editor");
        golarion::catalog::setDirectory(QDir(path).filesystemPath());
        golarion::ResourceManager resources;
        resources.registerEnhanceableResource("initiative");
        resources.registerTarget("level", [] { return 1; });
        golarion::Feats feats(resources);
        feats.setLevel(1);
        feats.selectFeat("base.feat.level1", "testFeat");
        QCOMPARE(resources.modifierTotal("initiative"), 2);
    }
};

QTEST_MAIN(CatalogEditorTest)
#include "catalog_editor_test.moc"
