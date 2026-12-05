#include "personal_catalog.hpp"

#include <QDirListing>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QObject>
#include <QSaveFile>
#include <QSet>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <utility>

namespace catalog_editor
{
    CatalogLocation desktopCatalogLocation(const QDir &executable, const QString &bundled, const QString &dataDirectory)
    {
        // Only the build tree contains this marker. An installation on the developer's PC is personal too.
        QFile marker(executable.filePath(".golarion-catalog-source"));
        if (marker.open(QIODevice::ReadOnly))
        {
            const auto sources = QString::fromUtf8(marker.readAll()).trimmed();
            if (QDir::isAbsolutePath(sources) && QDir(sources).exists()) return {sources, bundled, std::nullopt};
        }
        return {bundled, bundled, dataDirectory.isEmpty() ? QString{} : QDir(dataDirectory).filePath("catalog/definitions")};
    }

    void writeCatalogFile(const QString &path, const QByteArray &bytes)
    {
        if (!QDir().mkpath(QFileInfo(path).absolutePath()))
            throw std::runtime_error(QObject::tr("Impossibile creare la cartella di %1.").arg(path).toStdString());
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
            throw std::runtime_error(QObject::tr("Impossibile scrivere %1. %2").arg(path, file.errorString()).toStdString());
    }

    namespace
    {
        void copyLibraries(const QDir &bundled, const QDir &destination)
        {
            QSet<QString> copied;
            for (const auto &type : catalogCategories())
            {
                if (copied.contains(type.library)) continue;
                copied.insert(type.library);
                const QDir library = libraryDirectory(type, bundled.path());
                const auto files = QDirListing(library.path(), {"*.json"}, QDirListing::IteratorFlag::FilesOnly | QDirListing::IteratorFlag::Recursive);
                for (const auto &file : files)
                {
                    const auto path = destination.filePath(bundled.relativeFilePath(file.filePath()));
                    const auto bytes = readFile(file.filePath());
                    QFile copy(path);
                    if (!QDir().mkpath(QFileInfo(path).absolutePath()) || !copy.open(QIODevice::WriteOnly)
                        || copy.write(bytes) != bytes.size() || !copy.flush())
                        throw std::runtime_error(QObject::tr("Impossibile preparare la copia personale di %1.").arg(file.fileName()).toStdString());
                }
            }
        }
    }

    CatalogSnapshot personalCatalogSnapshot(const QString &bundled, const QString &personal, std::optional<PersonalDefinition> proposed)
    {
        if (personal.isEmpty()) throw std::runtime_error(QObject::tr("La cartella dati personale non è disponibile.").toStdString());
        const QDir authority(personal);
        QMap<QString, PersonalDefinition> definitions;
        for (const auto &type : catalogCategories())
        {
            if (!authority.exists(type.library)) continue;
            for (const auto &path : definitionFiles(type, personal))
            {
                const auto id = QFileInfo(path).completeBaseName();
                if (definitionPath(type, personal, id) != path) throw std::invalid_argument("Invalid personal definition path");
                definitions.insert(authority.relativeFilePath(path), {&type, id, readFile(path)});
            }
        }
        if (proposed)
        {
            const auto path = definitionPath(*proposed->type, personal, proposed->id);
            definitions.insert(authority.relativeFilePath(path), std::move(*proposed));
        }
        if (definitions.isEmpty()) return {bundled, {}};

        auto temporary = std::make_shared<QTemporaryDir>();
        if (!temporary->isValid()) throw std::runtime_error(temporary->errorString().toStdString());
        const auto root = temporary->path();
        copyLibraries(QDir(bundled), QDir(root));

        // Install every proposed definition before resolving cross-references, including nested class option sets.
        for (auto it = definitions.cbegin(); it != definitions.cend(); ++it)
            writeCatalogFile(QDir(root).filePath(it.key()), it.value().bytes);
        bool indexedClasses = false;
        for (const auto &entry : std::as_const(definitions))
        {
            const auto document = nlohmann::json::parse(entry.bytes.toStdString());
            if (document.at(entry.type->idField) != entry.id.toStdString()) throw std::invalid_argument("Personal definition ID does not match its filename");
            const bool classLibrary = entry.type->kind == Kind::Class || entry.type->kind == Kind::Archetype || entry.type->kind == Kind::OptionSet;
            if (classLibrary && indexedClasses) continue;
            for (const auto &file : validatedIndexes(*entry.type, root, root, document, false))
                writeCatalogFile(file.path, file.bytes);
            if (classLibrary) indexedClasses = true;
        }
        return {root, std::move(temporary)};
    }
}
