#include "catalog_documents.hpp"

#include "class_catalog_index.hpp"
#include "golarion/catalog/definition_path.hpp"
#include "golarion/character/class_definition_manager.hpp"
#include "golarion/character/feat_definition_json.hpp"
#include "golarion/character/feat_definition_manager.hpp"
#include "golarion/character/race_definition_json.hpp"
#include "golarion/character/race_definition_manager.hpp"
#include "golarion/character/spell_definition_json.hpp"
#include "golarion/character/spell_definition_manager.hpp"
#include "golarion/equipment/item_definition_json.hpp"
#include "golarion/equipment/item_definition_manager.hpp"

#include <QFile>
#include <QObject>
#include <algorithm>
#include <array>
#include <stdexcept>

namespace catalog_editor
{
    namespace
    {
        using Json = nlohmann::json;
        constexpr Category feat{Kind::Feat, "feat", "feat-library", "", "id"};
        constexpr Category characterClass{Kind::Class, "class", "class-library", "classes", "type"};
        constexpr Category archetype{Kind::Archetype, "archetype", "class-library", "archetypes", "id"};
        constexpr Category optionSet{Kind::OptionSet, "optionSet", "class-library", "options", "id"};
        constexpr std::array categories{feat, characterClass, archetype, optionSet,
            Category{Kind::Race, "race", "race-library", "races", "id"},
            Category{Kind::Spell, "spell", "spell-library", "", "id"},
            Category{Kind::Item, "item", "item-library", "", "id"}};

        Json readJson(const QString &path) { return Json::parse(readFile(path).toStdString()); }
        PublicationFile indexFile(QString path, const Json &json) { return {std::move(path), QByteArray::fromStdString(json.dump())}; }

        Json featSummary(const QString &sources, const Json &document)
        {
            const auto definition = golarion::featDefinitionFromJson(document);
            if (definition.types.empty()) throw std::invalid_argument("A feat requires at least one type");
            const auto check = [&](const auto &requirements) {
                for (const auto &entry : requirements)
                    if (entry.feat && (entry.feat->id == definition.id ||
                        !QFileInfo::exists(definitionPath(feat, sources, QString::fromStdString(entry.feat->id)))))
                        throw std::invalid_argument("Invalid feat prerequisite: " + entry.feat->id);
            };
            check(definition.requirements);
            for (const auto &choice : definition.choices)
                for (const auto &option : choice.options) check(option.requirements);
            auto types = Json::array();
            for (const auto &value : document.at("types")) types.push_back(golarion::normalize(value.get<std::string>()));
            return {{"id", definition.id}, {"name", definition.name}, {"types", std::move(types)}};
        }

        Json summary(Kind kind, const QString &sources, const Json &document)
        {
            switch (kind)
            {
            case Kind::Feat: return featSummary(sources, document);
            case Kind::Race: {
                const auto race = golarion::raceDefinitionFromJson(document);
                return {{"id", race.id}, {"name", race.name}};
            }
            case Kind::Spell: {
                const auto spell = golarion::spellDefinitionFromJson(document);
                auto levels = Json::object();
                for (const auto &[type, level] : spell.spellLevelByClass)
                {
                    if (level > 9) throw std::invalid_argument("Class spell levels must be between 0 and 9");
                    levels[golarion::characterClassId(type)] = level;
                }
                return {{"id", spell.id}, {"name", spell.name}, {"levels", std::move(levels)}};
            }
            case Kind::Item: {
                const auto item = golarion::itemDefinitionFromJson(document);
                return {{"id", item.id}, {"name", item.name}};
            }
            default: throw std::logic_error("Expected an independently indexed definition");
            }
        }

        // Substitute the proposed file before resolving class bindings, nested option sets and archetype owners.
        struct ClassDocuments
        {
            Json classes, optionSets, archetypes;

            bool operator==(const ClassDocuments &) const = default;
            golarion::catalog::authoring::ClassCatalogIndex index() const
            {
                return golarion::catalog::authoring::classCatalogIndex(classes, optionSets, archetypes);
            }
        };

        ClassDocuments classDocuments(const QString &root, const Category &edited, const Json &document)
        {
            const auto id = QString::fromStdString(document.at(edited.idField).get<std::string>());
            const auto editedPath = definitionPath(edited, root, id);
            const auto readGroup = [&](const Category &type) {
                auto entries = Json::array();
                auto paths = definitionFiles(type, root);
                if (type.kind == edited.kind && !paths.contains(editedPath)) paths.append(editedPath);
                paths.sort();
                for (const auto &path : paths)
                {
                    auto entry = path == editedPath ? document : readJson(path);
                    const auto key = QString::fromStdString(entry.at(type.idField).get<std::string>());
                    if (definitionPath(type, root, key) != path) throw std::invalid_argument("Catalog filename does not match ID: " + key.toStdString());
                    entries.push_back(std::move(entry));
                }
                return entries;
            };
            return {readGroup(characterClass), readGroup(optionSet), readGroup(archetype)};
        }

        std::vector<PublicationFile> classIndexes(const Category &type, const QString &sources, const QString &runtime, const Json &document)
        {
            const auto official = classDocuments(sources, type, document);
            auto index = official.index();
            if (sources != runtime)
            {
                const auto staged = classDocuments(runtime, type, document);
                if (staged != official) index = staged.index();
            }
            const auto directory = libraryDirectory(characterClass, runtime);
            std::vector<PublicationFile> files;
            for (const auto &[id, meta] : index.metadata)
                files.push_back(indexFile(directory.filePath("meta/" + QString::fromStdString(id) + ".json"), meta));
            files.push_back(indexFile(directory.filePath("index.json"), index.classes));
            return files;
        }
    }

    const Category &category(const QString &key)
    {
        for (const auto &type : categories) if (key == QLatin1String(type.key)) return type;
        throw std::invalid_argument("Unknown catalog category");
    }

    std::span<const Category> catalogCategories() { return categories; }

    QDir libraryDirectory(const Category &type, const QString &root)
    {
        const QDir directory(QDir(root).filePath(type.library));
        if (!directory.exists()) throw std::runtime_error(QObject::tr("Catalogo ufficiale non disponibile in %1.").arg(directory.path()).toStdString());
        return directory;
    }

    QString definitionPath(const Category &type, const QString &root, const QString &id)
    {
        const auto key = id.toStdString();
        if (!*type.folder)
        {
            const auto path = golarion::catalog::definitionPath(type.library, key);
            return QDir(root).filePath(QString::fromStdString(path.generic_string()));
        }
        if (key.empty() || key.front() == '.' || key.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-") != key.npos)
            throw std::invalid_argument("Invalid catalog filename ID: " + key);
        return QDir(root).filePath(QString::fromLatin1(type.library) + "/" + type.folder + "/" + id + ".json");
    }

    QStringList definitionFiles(const Category &type, const QString &root)
    {
        const QDir directory = libraryDirectory(type, root);
        QStringList paths;
        const auto folders = *type.folder ? QStringList{QString::fromLatin1(type.folder)}
            : directory.entryList({"?"}, QDir::Dirs | QDir::NoDotAndDotDot);
        for (const auto &folder : folders)
        {
            const QDir definitions(directory.filePath(folder));
            for (const auto &file : definitions.entryList({"*.json"}, QDir::Files, QDir::Name))
                paths.append(definitions.filePath(file));
        }
        return paths;
    }

    QByteArray readFile(const QString &path)
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) throw std::runtime_error(QObject::tr("Impossibile leggere %1. %2").arg(path, file.errorString()).toStdString());
        auto bytes = file.readAll();
        if (file.error() != QFileDevice::NoError) throw std::runtime_error(file.errorString().toStdString());
        return bytes;
    }

    QVariantList archetypeFeatures(const QString &sources, const QString &owner)
    {
        const auto definition = readJson(definitionPath(characterClass, sources, owner));
        const auto &bindings = definition.at("bindings");
        auto sets = Json::array();
        std::set<std::string> needed;
        golarion::catalog::authoring::collectSets(bindings, [&](const std::string &key) {
            auto entry = readJson(definitionPath(optionSet, sources, QString::fromStdString(key)));
            sets.push_back(entry);
            return entry;
        }, needed);
        const auto resolved = golarion::classDefinitionsWithOptionsFromJson(Json::array({definition}),
            Json::array({Json{{"bindings", bindings}, {"optionSets", std::move(sets)}}}));
        QVariantList features;
        for (const auto &feature : resolved.at(0).features)
        {
            QVariantList progression;
            golarion::catalog::authoring::visitAcquisitions(feature.progression, [&](const auto &stage) {
                progression.append(QVariantMap{{"id", QString::fromStdString(stage.id)}, {"level", stage.level}});
            });
            features.append(QVariantMap{{"id", QString::fromStdString(feature.id)}, {"name", QString::fromStdString(feature.name)},
                {"progression", progression}});
        }
        return features;
    }

    std::vector<PublicationFile> validatedIndexes(const Category &type, const QString &sources, const QString &runtime, const Json &document, bool creating)
    {
        if (type.kind == Kind::Class || type.kind == Kind::OptionSet || type.kind == Kind::Archetype)
            return classIndexes(type, sources, runtime, document);
        const auto record = summary(type.kind, sources, document);
        const auto path = libraryDirectory(type, runtime).filePath("index.json");
        auto index = readJson(path);
        if (!index.is_array()) throw std::invalid_argument("Expected a catalog index array");
        const auto id = QString::fromStdString(record.at("id").get<std::string>());
        const auto match = std::ranges::find_if(index, [&](const Json &other) {
            return id.compare(QString::fromStdString(other.at("id").get<std::string>()), Qt::CaseInsensitive) == 0;
        });
        if (match == index.end()) index.push_back(record);
        else if (!creating && match->at("id") == record.at("id")) *match = record;
        else throw std::invalid_argument("Catalog ID already in use: " + id.toStdString());
        return {indexFile(path, index)};
    }

    void retainRunningDefinition(const Category &type, const QString &runtime, const Json &document)
    {
        const auto id = document.at(type.idField).get<std::string>();
        switch (type.kind)
        {
        case Kind::Feat: {
            auto &manager = golarion::FeatDefinitionManager::instance();
            if (manager.contains(id)) (void)manager.get(id);
            break;
        }
        case Kind::Race: {
            auto &manager = golarion::RaceDefinitionManager::instance();
            if (std::ranges::any_of(manager.listRaces(), [&](const auto &race) { return race.id == id; })) (void)manager.get(id);
            break;
        }
        case Kind::Spell: {
            auto &manager = golarion::SpellDefinitionManager::instance();
            if (manager.contains(id)) (void)manager.get(id);
            break;
        }
        case Kind::Item: {
            auto &manager = golarion::ItemDefinitionManager::instance();
            if (manager.contains(id)) (void)manager.get(id);
            break;
        }
        case Kind::Class:
            (void)golarion::ClassDefinitionManager::instance().get(golarion::characterClassFromId(id));
            break;
        case Kind::Archetype: {
            const auto &manager = golarion::ClassDefinitionManager::instance();
            auto owner = golarion::characterClassFromId(document.at("classType").get<std::string>());
            if (std::ranges::any_of(manager.listArchetypes(owner), [&](const auto &entry) { return entry.id == id; }))
                (void)manager.getArchetype(id);
            break;
        }
        case Kind::OptionSet: {
            const auto &manager = golarion::ClassDefinitionManager::instance();
            const auto directory = libraryDirectory(type, runtime);
            for (const auto &entry : manager.listClasses())
            {
                const auto name = QString::fromUtf8(golarion::characterClassId(entry.type));
                const auto sets = readJson(directory.filePath("meta/" + name + ".json")).at("optionSets");
                if (std::find(sets.begin(), sets.end(), id) != sets.end()) (void)manager.get(entry.type);
            }
            break;
        }
        }
    }
}
