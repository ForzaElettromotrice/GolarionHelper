#pragma once

#include "catalog_documents.hpp"

#include <QTemporaryDir>
#include <memory>
#include <optional>

namespace catalog_editor
{
    struct CatalogLocation
    {
        QString sources;
        QString runtime;
        std::optional<QString> personal;
    };

    CatalogLocation desktopCatalogLocation(const QDir &executable, const QString &bundled, const QString &dataDirectory);

    struct CatalogSnapshot
    {
        QString root;
        std::shared_ptr<QTemporaryDir> storage;
    };

    struct PersonalDefinition
    {
        const Category *type;
        QString id;
        QByteArray bytes;
    };

    CatalogSnapshot personalCatalogSnapshot(const QString &bundled, const QString &personal, std::optional<PersonalDefinition> proposed = {});
    void writeCatalogFile(const QString &path, const QByteArray &bytes);
}
