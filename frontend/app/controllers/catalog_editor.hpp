#pragma once

#include "../catalog/personal_catalog.hpp"

#include <QFutureWatcher>
#include <QMutex>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariantMap>

class CatalogEditor final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool personal READ isPersonal CONSTANT)

public:
    CatalogEditor(QString sourceRoot, QString runtimeRoot, QObject *parent = nullptr);
    explicit CatalogEditor(catalog_editor::CatalogLocation location, QObject *parent = nullptr);
    ~CatalogEditor() override;

    bool isPersonal() const { return location_.personal.has_value(); }
    QString sheetDirectory() const { return initial_.root; }
    Q_INVOKABLE QVariantMap entries(const QString &category) const;
    Q_INVOKABLE QVariantMap openDefinition(const QString &category, const QString &id) const;
    Q_INVOKABLE QVariantMap importDefinition(const QUrl &file) const;
    Q_INVOKABLE QVariantMap exportDefinition(const QString &category, const QString &id, const QUrl &file) const;
    Q_INVOKABLE void exportCatalog(const QUrl &file);
    Q_INVOKABLE void publish(const QString &category, const QString &originalId, const QString &revision, const QString &document);
    QVariantMap saveDefinition(const QString &category, const QString &originalId, const QString &revision, const QString &document);
    Q_INVOKABLE QVariantMap fieldOptions() const;
    Q_INVOKABLE QVariantMap classFeatures(const QString &owner) const;

Q_SIGNALS:
    void catalogExported(const QVariantMap &result);
    void publicationFinished(const QVariantMap &result);

private:
    QString exportDestination(const QUrl &file) const;
    QMap<QString, QString> definitionRoots(const catalog_editor::Category &type) const;
    QString storedDefinition(const catalog_editor::Category &type, const QString &id) const;
    catalog_editor::CatalogSnapshot currentSnapshot() const;

    QFutureWatcher<QVariantMap> publication_;
    QFutureWatcher<QVariantMap> export_;
    catalog_editor::CatalogLocation location_;
    catalog_editor::CatalogSnapshot initial_;
    catalog_editor::CatalogSnapshot current_;
    mutable QMutex snapshotMutex_;
    QString recoveryIssue_;
};
