#include "catalog_editor.hpp"

#include "../catalog/catalog_documents.hpp"
#include "golarion/character/character_sheet.hpp"
#include "golarion/character/spellcasting.hpp"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSaveFile>
#include <QtConcurrentRun>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <filesystem>
#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>

using namespace catalog_editor;

namespace
{
    using Json = nlohmann::json;

    void fail(const QString &message)
    {
        throw std::runtime_error(message.toStdString());
    }

    QVariantMap failure(const std::exception &error)
    {
        return {{"error", QString::fromUtf8(error.what())}};
    }

    // QML represents numbers as doubles. Transfer the codec's 64-bit quantities as text when needed.
    using OrderedJson = nlohmann::ordered_json;
    enum class IntegerTransfer { ToForm, ToCatalog };

    void transferInteger(OrderedJson &object, const char *key, IntegerTransfer direction)
    {
        if (!object.contains(key)) return;
        auto &value = object.at(key);
        if (direction == IntegerTransfer::ToForm && value.is_number_integer() && value > 9007199254740991LL)
            value = value.dump();
        else if (direction == IntegerTransfer::ToCatalog && value.is_string())
        {
            bool valid = false;
            const auto number = QString::fromStdString(value.get<std::string>()).toLongLong(&valid);
            if (!valid || number < 0) fail(QObject::tr("Inserisci un intero positivo o zero per %1.").arg(key));
            value = number;
        }
    }

    void transferDurations(OrderedJson &node, IntegerTransfer direction)
    {
        if (!node.is_structured()) return;
        if (node.contains("durationRounds") && node.value("type", OrderedJson{}) == "temporaryHitPoints")
            transferInteger(node, "durationRounds", direction);
        for (auto &child : node) transferDurations(child, direction);
    }

    void transferQuantities(OrderedJson &document, Kind kind, IntegerTransfer direction)
    {
        transferDurations(document, direction);
        if (kind != Kind::Item) return;
        transferInteger(document, "weightGrams", direction);
        transferInteger(document, "volumeMilliliters", direction);
        if (!document.contains("container")) return;
        auto &container = document.at("container");
        transferInteger(container, "maximumContentsWeightGrams", direction);
        transferInteger(container, "maximumContentsVolumeMilliliters", direction);
        if (container.contains("quantityLimits"))
            for (auto &limit : container.at("quantityLimits")) transferInteger(limit, "maximumQuantity", direction);
    }

    QString revisionOf(const QByteArray &bytes)
    {
        return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
    }

    QVariantMap formDocument(OrderedJson draft, const Category &type, const QString &id)
    {
        if (draft.at(type.idField) != id.toStdString()) fail(QObject::tr("L’ID nel file non corrisponde al nome del file."));
        if (type.kind == Kind::Class || type.kind == Kind::Archetype)
        {
            const auto key = type.kind == Kind::Class ? "features" : "addedFeatures";
            if (draft.contains(key))
                for (auto &feature : draft.at(key))
                    if (feature.contains("parameters"))
                        for (auto &parameter : feature.at("parameters"))
                            if (parameter == "effectiveLevel")
                                parameter = {{"id", "effectiveLevel"}, {"name", "Livello effettivo"}, {"baseExpression", "@classLevel"}, {"minimum", 0}};
        }
        transferQuantities(draft, type.kind, IntegerTransfer::ToForm);
        return {{"document", QString::fromStdString(draft.dump())}};
    }

    QString localFile(const QUrl &file)
    {
        if (!file.isLocalFile() || !QDir::isAbsolutePath(file.toLocalFile())) fail(QObject::tr("Scegli un file sul dispositivo."));
        return file.toLocalFile();
    }

    bool insideDirectory(const QString &path, const QString &root)
    {
        if (root.isEmpty()) return false;
        const QDir directory(std::filesystem::weakly_canonical(QDir(root).filesystemPath()));
        const QFileInfo target(std::filesystem::weakly_canonical(QFileInfo(path).filesystemFilePath()));
        const auto relative = directory.relativeFilePath(target.filePath());
        return !QDir::isAbsolutePath(relative) && relative != ".." && !relative.startsWith("../");
    }

    // Stage definitions and metadata before publishing the runtime index last.
    struct FileChange
    {
        QString path;
        QByteArray next;
        std::optional<QByteArray> previous;
        std::unique_ptr<QSaveFile> staged;
    };

    void writeFiles(std::vector<FileChange> &changes)
    {
        for (auto &change : changes)
        {
            if (QFileInfo::exists(change.path)) change.previous = readFile(change.path);
            if (change.previous == change.next) continue;
            if (!QDir().mkpath(QFileInfo(change.path).absolutePath())) fail(QObject::tr("Impossibile creare la cartella di %1.").arg(change.path));
            change.staged = std::make_unique<QSaveFile>(change.path);
            if (!change.staged->open(QIODevice::WriteOnly) || change.staged->write(change.next) != change.next.size())
                fail(QObject::tr("Impossibile scrivere %1. %2").arg(change.path, change.staged->errorString()));
        }
        for (auto current = changes.begin(); current != changes.end(); ++current)
        {
            if (!current->staged || current->staged->commit()) continue;
            for (auto undo = current; undo != changes.begin();)
            {
                --undo;
                if (!undo->staged) continue;
                if (undo->previous)
                {
                    QSaveFile restore(undo->path);
                    if (restore.open(QIODevice::WriteOnly) && restore.write(*undo->previous) == undo->previous->size() && restore.commit()) continue;
                }
                else if (QFile::remove(undo->path)) continue;
                // Keep the new source if rollback cannot complete. Startup can replay its publication.
                fail(QObject::tr("Salvataggio interrotto su %1. Il catalogo sarà ripristinato al prossimo avvio.").arg(undo->path));
            }
            fail(QObject::tr("Salvataggio annullato. %1").arg(current->staged->errorString()));
        }
    }

    QString label(const Json &object, const char *key)
    {
        return QString::fromStdString(object.at(key).get<std::string>());
    }

    QString journalPath(const QString &runtime) { return QDir(runtime).filePath(".pending-catalog-edit"); }
    QString oldFeatJournal(const QString &runtime) { return QDir(runtime).filePath("feat-library/.pending-feat-edit"); }

    void addPublication(std::vector<FileChange> &changes, const Category &type, const QString &sources, const QString &runtime, const Json &json, const QByteArray &bytes, bool creating)
    {
        changes.push_back({definitionPath(type, runtime, label(json, type.idField)), bytes});
        for (auto &file : validatedIndexes(type, sources, runtime, json, creating))
            changes.push_back({std::move(file.path), std::move(file.bytes)});
    }

    // Called under the checkout-wide authoring lock. A committed source decides publication.
    void finishInterruptedSave(const QString &sources, const QString &runtime)
    {
        for (const auto &journal : {oldFeatJournal(runtime), journalPath(runtime)})
        {
            if (!QFileInfo::exists(journal)) continue;
            const auto pending = Json::parse(readFile(journal).toStdString());
            const auto &type = category(QString::fromStdString(pending.value("category", std::string("feat"))));
            const auto id = label(pending, "id");
            const auto source = definitionPath(type, sources, id);
            if (QFileInfo::exists(source))
            {
                const auto bytes = readFile(source);
                if (revisionOf(bytes) == label(pending, "revision"))
                {
                    const auto json = Json::parse(bytes.toStdString());
                    if (label(json, type.idField) != id) fail(QObject::tr("Identificativo non valido nel salvataggio interrotto."));
                    std::vector<FileChange> changes;
                    addPublication(changes, type, sources, runtime, json, bytes, false);
                    writeFiles(changes);
                }
            }
            if (!QFile::remove(journal)) fail(QObject::tr("Impossibile chiudere il salvataggio interrotto."));
        }
    }
}

CatalogEditor::CatalogEditor(QString sourceRoot, QString runtimeRoot, QObject *parent)
    : CatalogEditor(CatalogLocation{std::move(sourceRoot), std::move(runtimeRoot), std::nullopt}, parent)
{
}

CatalogEditor::CatalogEditor(CatalogLocation location, QObject *parent)
    : QObject(parent), location_(std::move(location)), initial_{location_.runtime, {}}, current_(initial_)
{
    connect(&export_, &QFutureWatcher<QVariantMap>::finished, this, [this] { Q_EMIT catalogExported(export_.result()); });
    connect(&publication_, &QFutureWatcher<QVariantMap>::finished, this, [this] {
        const auto result = publication_.result();
        if (!result.contains("error")) recoveryIssue_ = result.value("warning").toString();
        Q_EMIT publicationFinished(result);
    });
    try
    {
        if (isPersonal())
        {
            const auto &personal = *location_.personal;
            if (personal.isEmpty()) fail(tr("La cartella dati personale non è disponibile."));
            if (!QDir(personal).exists()) return;
            QLockFile lock(QDir(personal).filePath(".catalog-editor.lock"));
            if (!lock.tryLock(3000)) fail(tr("Il catalogo personale è occupato. Riapri l’app al termine del salvataggio."));
            initial_ = personalCatalogSnapshot(location_.runtime, personal);
            current_ = initial_;
            return;
        }
        if (!QFileInfo::exists(journalPath(location_.runtime)) && !QFileInfo::exists(oldFeatJournal(location_.runtime))) return;
        QLockFile lock(QDir(location_.sources).filePath(".catalog-editor.lock"));
        if (!lock.tryLock(3000)) fail(tr("Il catalogo è occupato."));
        finishInterruptedSave(location_.sources, location_.runtime);
    }
    catch (const std::exception &error)
    {
        recoveryIssue_ = isPersonal() ? tr("Le schede usano il catalogo incluso. Impossibile caricare le voci personali. %1").arg(QString::fromUtf8(error.what()))
            : QString::fromUtf8(error.what());
    }
}

CatalogSnapshot CatalogEditor::currentSnapshot() const
{
    const QMutexLocker lock(&snapshotMutex_);
    return current_;
}

QString CatalogEditor::storedDefinition(const Category &type, const QString &id) const
{
    if (isPersonal() && !location_.personal->isEmpty())
    {
        const auto personal = definitionPath(type, *location_.personal, id);
        if (QFileInfo::exists(personal)) return personal;
    }
    return definitionPath(type, location_.sources, id);
}

CatalogEditor::~CatalogEditor()
{
    publication_.waitForFinished();
    export_.waitForFinished();
}

void CatalogEditor::publish(const QString &key, const QString &originalId, const QString &revision, const QString &document)
{
    if (publication_.isRunning()) return;
    publication_.setFuture(QtConcurrent::run([this, key, originalId, revision, document] {
        return saveDefinition(key, originalId, revision, document);
    }));
}

QMap<QString, QString> CatalogEditor::definitionRoots(const Category &type) const
{
    QMap<QString, QString> roots;
    const auto collect = [&](const QString &root) {
        const QDir directory(root);
        for (const auto &path : definitionFiles(type, root)) roots.insert(directory.relativeFilePath(path), root);
    };
    collect(location_.sources);
    if (isPersonal() && !location_.personal->isEmpty() && QDir(*location_.personal).exists(type.library))
        collect(*location_.personal);
    return roots;
}

QVariantMap CatalogEditor::entries(const QString &key) const
{
    try
    {
        const bool archetypeArticles = key == "wikiArchetype";
        const auto &type = category(archetypeArticles ? QStringLiteral("class") : key);
        QVariantList entries;
        QStringList unreadable;
        const auto roots = definitionRoots(type);
        for (auto it = roots.cbegin(); it != roots.cend(); ++it)
        {
            const auto path = QDir(it.value()).filePath(it.key());
            try
            {
                const auto json = QJsonDocument::fromJson(readFile(path)).object();
                const auto id = json.value(type.idField).toString();
                if (definitionPath(type, it.value(), id) != path) fail(tr("Il percorso non corrisponde all’identificativo."));
                const auto name = json.value("name").toString().trimmed();
                if (archetypeArticles)
                {
                    const auto articles = json.value("wikiArticle").toObject().value("archetypes").toArray();
                    for (const auto &value : articles)
                    {
                        const auto article = value.toObject();
                        entries.push_back(QVariantMap{{"id", article.value("id").toString()}, {"name", article.value("name").toString()},
                            {"sourceName", article.value("sourceName").toString()}, {"classId", id}, {"className", name}});
                    }
                    continue;
                }
                QVariantMap entry{{"id", id}, {"name", name.isEmpty() ? id : name}};
                if (json.value("wikiArticle").isObject()) entry.insert("hasWikiArticle", true);
                entries.push_back(entry);
            }
            catch (const std::exception &) { unreadable << QFileInfo(path).fileName(); }
        }
        std::ranges::sort(entries, [](const QVariant &left, const QVariant &right) {
            return QString::localeAwareCompare(left.toMap().value("name").toString(), right.toMap().value("name").toString()) < 0;
        });
        QStringList warnings;
        if (!recoveryIssue_.isEmpty()) warnings << recoveryIssue_;
        if (!unreadable.isEmpty()) warnings << tr("Definizioni da verificare: %1").arg(unreadable.join(", "));
        return {{"entries", entries}, {"warning", warnings.join('\n')}};
    }
    catch (const std::exception &error) { return failure(error); }
}

QVariantMap CatalogEditor::openDefinition(const QString &key, const QString &id) const
{
    try
    {
        const auto &type = category(key);
        const auto bytes = readFile(storedDefinition(type, id));
        auto result = formDocument(OrderedJson::parse(bytes.toStdString()), type, id);
        result.insert("revision", revisionOf(bytes));
        return result;
    }
    catch (const std::exception &error) { return failure(error); }
}

QVariantMap CatalogEditor::importDefinition(const QUrl &file) const
{
    try
    {
        auto entry = OrderedJson::parse(readFile(localFile(file)).toStdString());
        if (!entry.is_object() || entry.value("format", std::string{}) != "golarion.catalog-entry" || entry.at("version") != 1)
            fail(tr("Scegli una voce JSON esportata dal catalogo."));
        const auto &type = category(QString::fromStdString(entry.at("category").get<std::string>()));
        auto &definition = entry.at("definition");
        const auto id = QString::fromStdString(definition.at(type.idField).get<std::string>());
        const auto destination = storedDefinition(type, id);
        const bool existing = QFileInfo::exists(destination);
        if (!existing && type.kind == Kind::Class) fail(tr("Puoi importare solo una classe predefinita."));
        auto result = formDocument(std::move(definition), type, id);
        result.insert("category", type.key);
        result.insert("originalId", existing ? id : QString{});
        if (existing)
        {
            const auto bytes = readFile(destination);
            const auto previous = Json::parse(bytes.toStdString());
            if (label(previous, type.idField) != id) fail(tr("Esiste già una voce con un identificativo che differisce solo per maiuscole e minuscole."));
            result.insert("existingName", QString::fromStdString(previous.value("name", id.toStdString())));
            result.insert("revision", revisionOf(bytes));
        }
        return result;
    }
    catch (const std::exception &error) { return failure(error); }
}

QString CatalogEditor::exportDestination(const QUrl &file) const
{
    const auto destination = localFile(file);
    if (insideDirectory(destination, location_.sources) || insideDirectory(destination, location_.runtime)
        || (isPersonal() && insideDirectory(destination, *location_.personal)))
        fail(tr("Scegli una destinazione esterna alle cartelle del catalogo."));
    return destination;
}

void CatalogEditor::exportCatalog(const QUrl &file)
{
    if (export_.isRunning()) return;
    export_.setFuture(QtConcurrent::run([this, file]() -> QVariantMap {
        try
        {
            QSaveFile output(exportDestination(file));
            if (!output.open(QIODevice::WriteOnly)) fail(output.errorString());
            const auto append = [&](const QByteArray &bytes) {
                if (output.write(bytes) != bytes.size()) fail(output.errorString());
            };
            const auto authority = location_.personal.value_or(location_.sources);
            QLockFile lock(QDir(authority).filePath(".catalog-editor.lock"));
            if ((isPersonal() && (authority.isEmpty() || !QDir().mkpath(authority))) || !lock.tryLock(3000))
                fail(tr("Il catalogo è occupato o non è accessibile."));
            append(R"({"format":"golarion.catalog","version":1,"categories":{)");
            bool firstCategory = true;
            int count = 0;
            for (const auto &type : catalogCategories())
            {
                if (!firstCategory) append(",");
                firstCategory = false;
                append(QByteArray("\"") + type.key + "\":[");
                const auto roots = definitionRoots(type);
                for (auto it = roots.cbegin(); it != roots.cend(); ++it)
                {
                    const auto path = QDir(it.value()).filePath(it.key());
                    const auto bytes = readFile(path);
                    const auto entry = OrderedJson::parse(bytes.toStdString());
                    const auto id = QString::fromStdString(entry.at(type.idField).get<std::string>());
                    if (definitionPath(type, it.value(), id) != path) fail(tr("Identificativo non valido in %1.").arg(path));
                    if (it != roots.cbegin()) append(",");
                    append(QByteArray::fromStdString(entry.dump()));
                    ++count;
                }
                append("]");
            }
            append("}}\n");
            if (!output.commit()) fail(output.errorString());
            return {{"count", count}};
        }
        catch (const std::exception &error) { return failure(error); }
    }));
}

QVariantMap CatalogEditor::exportDefinition(const QString &key, const QString &id, const QUrl &file) const
{
    try
    {
        const auto &type = category(key);
        const auto destination = exportDestination(file);
        const auto definition = OrderedJson::parse(readFile(storedDefinition(type, id)).toStdString());
        if (definition.at(type.idField) != id.toStdString()) fail(tr("L’ID nel file non corrisponde al nome del file."));
        const OrderedJson entry{{"format", "golarion.catalog-entry"}, {"version", 1}, {"category", type.key}, {"definition", definition}};
        writeCatalogFile(destination, QByteArray::fromStdString(entry.dump(2)) + '\n');
        return {};
    }
    catch (const std::exception &error) { return failure(error); }
}

QVariantMap CatalogEditor::saveDefinition(const QString &key, const QString &originalId, const QString &revision, const QString &document)
{
    try
    {
        const auto &type = category(key);
        libraryDirectory(type, location_.sources);
        const bool creating = originalId.isEmpty();
        if (creating && type.kind == Kind::Class) fail(tr("Scegli una delle classi predefinite."));
        const auto authority = location_.personal.value_or(location_.sources);
        if (isPersonal() && (authority.isEmpty() || !QDir().mkpath(authority)))
            fail(tr("Impossibile creare la cartella del catalogo personale."));
        QLockFile lock(QDir(authority).filePath(".catalog-editor.lock"));
        if (!lock.tryLock(0)) fail(tr("Il catalogo è occupato o non è scrivibile. Verifica i permessi e riprova."));
        if (!isPersonal()) finishInterruptedSave(location_.sources, location_.runtime);
        auto draft = OrderedJson::parse(document.toStdString());
        transferQuantities(draft, type.kind, IntegerTransfer::ToCatalog);
        const Json json = draft;
        const auto id = label(json, type.idField);
        if (id.isEmpty() || id.trimmed() != id) fail(tr("Inserisci un identificativo senza spazi esterni."));
        if (type.kind != Kind::OptionSet && label(json, "name").trimmed().isEmpty())
            fail(tr("Inserisci il nome della voce."));
        if (!creating && id != originalId) fail(tr("L’identificativo di una voce esistente deve rimanere invariato."));
        const auto source = storedDefinition(type, id);
        auto bytes = QByteArray::fromStdString(draft.dump(2)) + '\n';
        if (creating)
        {
            QStringList roots{authority, location_.sources, location_.runtime};
            roots.removeDuplicates();
            for (const auto &root : roots)
            {
                const QFileInfo candidate(definitionPath(type, root, id));
                if (candidate.dir().entryList(QDir::Files).contains(candidate.fileName(), Qt::CaseInsensitive))
                    fail(tr("Questo identificativo è già in uso. Apri la voce esistente oppure scegli un altro ID."));
            }
        }
        else
        {
            const auto previous = readFile(source);
            if (revisionOf(previous) != revision) fail(tr("Il file è cambiato dopo l’apertura. Riapri la voce per caricare le modifiche."));
            const auto previousDefinition = Json::parse(previous.toStdString());
            if (label(previousDefinition, type.idField) != id) fail(tr("L’ID nel file non corrisponde al nome del file."));
            if (previousDefinition == json) bytes = previous;
        }

        const auto nextRevision = revisionOf(bytes);
        if (isPersonal())
        {
            if (!creating && revision == nextRevision) return {{"revision", nextRevision}};
            auto next = personalCatalogSnapshot(location_.runtime, authority, PersonalDefinition{&type, id, bytes});
            writeCatalogFile(definitionPath(type, authority, id), bytes);
            const QMutexLocker guard(&snapshotMutex_);
            std::swap(current_, next);
            return {{"revision", nextRevision}};
        }

        std::vector<FileChange> changes;
        changes.push_back({source, bytes});
        addPublication(changes, type, location_.sources, location_.runtime, json, bytes, creating);
        retainRunningDefinition(type, location_.runtime, json);
        const auto record = QByteArray::fromStdString(Json{{"category", type.key}, {"id", id.toStdString()}, {"revision", nextRevision.toStdString()}}.dump());
        const auto path = journalPath(location_.runtime);
        QSaveFile journal(path);
        if (!journal.open(QIODevice::WriteOnly) || journal.write(record) != record.size() || !journal.commit())
            fail(tr("Impossibile iniziare il salvataggio nel catalogo dell’app."));
        writeFiles(changes);
        QVariantMap result{{"revision", nextRevision}};
        if (!QFile::remove(path)) result.insert("warning", tr("La pubblicazione verrà verificata al prossimo avvio."));
        return result;
    }
    catch (const std::exception &error) { return failure(error); }
}

QVariantMap CatalogEditor::classFeatures(const QString &owner) const
{
    try
    {
        const auto snapshot = currentSnapshot();
        return {{"features", archetypeFeatures(isPersonal() ? snapshot.root : location_.sources, owner)}};
    }
    catch (const std::exception &error) { return failure(error); }
}

QVariantMap CatalogEditor::fieldOptions() const
{
    const auto snapshot = currentSnapshot();
    const auto indexOptions = [&](const QString &library, const char *key) {
        QVariantList result;
        const auto path = QDir(snapshot.root).filePath(library + "/index.json");
        if (QFileInfo::exists(path))
            for (const auto &entry : Json::parse(readFile(path).toStdString()))
                result.append(QVariantMap{{"id", label(entry, key)}, {"label", label(entry, "name")}});
        return result;
    };
    try
    {
        QVariantMap options;
        auto classes = indexOptions("class-library", "type");
        classes.append(QVariantMap{{"id", "adept"}, {"label", tr("Adepto")}});
        options.insert("classId", classes);
        options.insert("spellId", indexOptions("spell-library", "id"));
        options.insert("featId", indexOptions("feat-library", "id"));
        options.insert("itemId", indexOptions("item-library", "id"));
        QVariantList optionSets;
        for (const auto &value : entries("optionSet").value("entries").toList())
        {
            const auto entry = value.toMap();
            optionSets.append(QVariantMap{{"id", entry.value("id")}, {"label", entry.value("name")}});
        }
        options.insert("optionSetId", optionSets);
        QVariantList skills;
        for (int i = 0; i <= static_cast<int>(golarion::SkillType::Fly); ++i)
        {
            const auto skill = static_cast<golarion::SkillType>(i);
            skills.append(QVariantMap{{"id", QString::fromUtf8(golarion::resourceName(skill))},
                {"label", QString::fromUtf8(golarion::displayName(skill))}});
        }
        options.insert("skill", skills);

        const golarion::CharacterSheet sheet;
        const auto names = [](const auto &resources) {
            QStringList result;
            for (const auto &name : resources) result << QString::fromStdString(name);
            return result;
        };
        auto modifiers = names(sheet.modifierResourceNames());
        modifiers << QString::fromStdString(golarion::AllConcentrationResource) << QString::fromStdString(golarion::AllSpellPenetrationResource);
        auto targets = names(sheet.expressionTargetNames());
        QVariantMap parameterLabels;
        for (const bool archetypes : {false, true})
        {
            const QDir directory(QDir(snapshot.root).filePath(archetypes ? "class-library/archetypes" : "class-library/classes"));
            for (const auto &file : directory.entryList({"*.json"}, QDir::Files | QDir::NoSymLinks))
            {
                const auto bytes = readFile(directory.filePath(file));
                if (!bytes.contains("parameters")) continue;
                const auto document = Json::parse(bytes.toStdString());
                for (const auto &feature : document.value(archetypes ? "addedFeatures" : "features", Json::array()))
                {
                    const auto parameters = feature.value("parameters", Json::array());
                    for (const auto &parameter : parameters)
                    {
                        const auto owner = document.at(archetypes ? "classType" : "type").get<std::string>();
                        const auto id = parameter == "effectiveLevel" ? std::string("effectiveLevel") : parameter.at("id").get<std::string>();
                        const auto name = parameter == "effectiveLevel" ? tr("Livello effettivo") : label(parameter, "name");
                        const auto endpoint = QString::fromStdString(golarion::featureParameterResource(owner, feature.at("id").get<std::string>(), id));
                        parameterLabels.insert(endpoint, tr("%1 · %2 · %3").arg(label(document, "name"), label(feature, "name"), name));
                        modifiers << endpoint;
                        targets << endpoint;
                    }
                }
            }
        }
        options.insert("featureParameterLabels", parameterLabels);
        modifiers.removeDuplicates();
        options.insert("resource", modifiers);
        options.insert("contributionResource", names(sheet.contributionResourceNames()));
        targets.removeDuplicates();
        options.insert("target", targets);
        return options;
    }
    catch (const std::exception &error) { return failure(error); }
}
