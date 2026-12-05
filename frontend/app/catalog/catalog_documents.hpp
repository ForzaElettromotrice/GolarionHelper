#pragma once

#include <QByteArray>
#include <QDir>
#include <QStringList>
#include <QVariantList>
#include <nlohmann/json_fwd.hpp>
#include <span>
#include <vector>

namespace catalog_editor
{
    enum class Kind { Feat, Race, Class, Archetype, OptionSet, Spell, Item };

    struct Category
    {
        Kind kind;
        const char *key;
        const char *library;
        const char *folder;
        const char *idField;
    };

    struct PublicationFile
    {
        QString path;
        QByteArray bytes;
    };

    const Category &category(const QString &key);
    std::span<const Category> catalogCategories();
    QDir libraryDirectory(const Category &type, const QString &root);
    QString definitionPath(const Category &type, const QString &root, const QString &id);
    QStringList definitionFiles(const Category &type, const QString &root);
    QByteArray readFile(const QString &path);
    QVariantList archetypeFeatures(const QString &sources, const QString &owner);
    std::vector<PublicationFile> validatedIndexes(const Category &type, const QString &sources, const QString &runtime, const nlohmann::json &document, bool creating);
    void retainRunningDefinition(const Category &type, const QString &runtime, const nlohmann::json &document);
}
