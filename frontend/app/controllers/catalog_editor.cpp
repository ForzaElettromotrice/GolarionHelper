#include "catalog_editor.hpp"

#include "../catalog/catalog_documents.hpp"
#include "golarion/character/character_sheet.hpp"
#include "golarion/character/spellcasting.hpp"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSaveFile>
#include <QtConcurrentRun>
#include <nlohmann/json.hpp>

#include <algorithm>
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
    : QObject(parent), sourceRoot_(std::move(sourceRoot)), runtimeRoot_(std::move(runtimeRoot))
{
    connect(&publication_, &QFutureWatcher<QVariantMap>::finished, this, [this] {
        const auto result = publication_.result();
        if (!result.contains("error")) recoveryIssue_ = result.value("warning").toString();
        Q_EMIT publicationFinished(result);
    });
    if (!QFileInfo::exists(journalPath(runtimeRoot_)) && !QFileInfo::exists(oldFeatJournal(runtimeRoot_))) return;
    try
    {
        QLockFile lock(QDir(sourceRoot_).filePath(".catalog-editor.lock"));
        if (!lock.tryLock(3000)) fail(tr("Il catalogo è occupato."));
        finishInterruptedSave(sourceRoot_, runtimeRoot_);
    }
    catch (const std::exception &error) { recoveryIssue_ = QString::fromUtf8(error.what()); }
}

CatalogEditor::~CatalogEditor()
{
    publication_.waitForFinished();
}

void CatalogEditor::publish(const QString &key, const QString &originalId, const QString &revision, const QString &document)
{
    if (publication_.isRunning()) return;
    publication_.setFuture(QtConcurrent::run([this, key, originalId, revision, document] {
        return saveDefinition(key, originalId, revision, document);
    }));
}

QVariantMap CatalogEditor::entries(const QString &key) const
{
    try
    {
        const auto &type = category(key);
        QVariantList entries;
        QStringList unreadable;
        for (const auto &path : definitionFiles(type, sourceRoot_))
        {
            try
            {
                const auto json = QJsonDocument::fromJson(readFile(path)).object();
                const auto id = json.value(type.idField).toString();
                if (definitionPath(type, sourceRoot_, id) != path) fail(tr("Il percorso non corrisponde all’identificativo."));
                const auto name = json.value("name").toString().trimmed();
                entries.push_back(QVariantMap{{"id", id}, {"name", name.isEmpty() ? id : name}});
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
        const auto bytes = readFile(definitionPath(type, sourceRoot_, id));
        auto draft = OrderedJson::parse(bytes.toStdString());
        if (draft.at(type.idField) != id.toStdString()) fail(tr("L’ID nel file non corrisponde al nome del file."));
        transferQuantities(draft, type.kind, IntegerTransfer::ToForm);
        return {{"document", QString::fromStdString(draft.dump())}, {"revision", revisionOf(bytes)}};
    }
    catch (const std::exception &error) { return failure(error); }
}

QVariantMap CatalogEditor::saveDefinition(const QString &key, const QString &originalId, const QString &revision, const QString &document) const
{
    try
    {
        const auto &type = category(key);
        libraryDirectory(type, sourceRoot_);
        const bool creating = originalId.isEmpty();
        if (creating && type.kind == Kind::Class) fail(tr("Scegli una delle classi predefinite."));
        QLockFile lock(QDir(sourceRoot_).filePath(".catalog-editor.lock"));
        if (!lock.tryLock(0)) fail(tr("Il catalogo è occupato o non è scrivibile. Verifica i permessi e riprova."));
        finishInterruptedSave(sourceRoot_, runtimeRoot_);
        auto draft = OrderedJson::parse(document.toStdString());
        transferQuantities(draft, type.kind, IntegerTransfer::ToCatalog);
        const Json json = draft;
        const auto id = label(json, type.idField);
        if (id.isEmpty() || id.trimmed() != id) fail(tr("Inserisci un identificativo senza spazi esterni."));
        if (type.kind != Kind::OptionSet && label(json, "name").trimmed().isEmpty())
            fail(tr("Inserisci il nome della voce."));
        if (!creating && id != originalId) fail(tr("L’identificativo di una voce esistente deve rimanere invariato."));
        const auto source = definitionPath(type, sourceRoot_, id);
        auto bytes = QByteArray::fromStdString(draft.dump(2)) + '\n';
        if (creating)
        {
            const auto existing = QFileInfo(source).dir().entryList(QDir::Files);
            if (existing.contains(QFileInfo(source).fileName(), Qt::CaseInsensitive) || QFileInfo::exists(definitionPath(type, runtimeRoot_, id)))
                fail(tr("Questo identificativo è già in uso. Apri la voce esistente oppure scegli un altro ID."));
        }
        else
        {
            const auto previous = readFile(source);
            if (revisionOf(previous) != revision) fail(tr("Il file è cambiato dopo l’apertura. Riapri la voce per caricare le modifiche."));
            if (Json::parse(previous.toStdString()) == json) bytes = previous;
        }

        std::vector<FileChange> changes;
        changes.push_back({source, bytes});
        addPublication(changes, type, sourceRoot_, runtimeRoot_, json, bytes, creating);
        retainRunningDefinition(type, runtimeRoot_, json);
        const auto nextRevision = revisionOf(bytes);
        const auto record = QByteArray::fromStdString(Json{{"category", type.key}, {"id", id.toStdString()}, {"revision", nextRevision.toStdString()}}.dump());
        const auto path = journalPath(runtimeRoot_);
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
    try { return {{"features", archetypeFeatures(sourceRoot_, owner)}}; }
    catch (const std::exception &error) { return failure(error); }
}

QVariantMap CatalogEditor::fieldOptions() const
{
    const auto indexOptions = [&](const QString &library, const char *key) {
        QVariantList result;
        const auto path = QDir(runtimeRoot_).filePath(library + "/index.json");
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
        modifiers.removeDuplicates();
        options.insert("resource", modifiers);
        options.insert("contributionResource", names(sheet.contributionResourceNames()));
        options.insert("target", names(sheet.expressionTargetNames()));
        return options;
    }
    catch (const std::exception &error) { return failure(error); }
}
