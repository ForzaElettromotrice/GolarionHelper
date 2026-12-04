#pragma once

#include <QFutureWatcher>
#include <QObject>
#include <QString>
#include <QVariantMap>

class CatalogEditor final : public QObject
{
    Q_OBJECT

public:
    CatalogEditor(QString sourceRoot, QString runtimeRoot, QObject *parent = nullptr);
    ~CatalogEditor() override;

    Q_INVOKABLE QVariantMap entries(const QString &category) const;
    Q_INVOKABLE QVariantMap openDefinition(const QString &category, const QString &id) const;
    Q_INVOKABLE void publish(const QString &category, const QString &originalId, const QString &revision, const QString &document);
    QVariantMap saveDefinition(const QString &category, const QString &originalId, const QString &revision, const QString &document) const;
    Q_INVOKABLE QVariantMap fieldOptions() const;
    Q_INVOKABLE QVariantMap classFeatures(const QString &owner) const;

Q_SIGNALS:
    void publicationFinished(const QVariantMap &result);

private:
    QFutureWatcher<QVariantMap> publication_;
    QString sourceRoot_;
    QString runtimeRoot_;
    QString recoveryIssue_;
};
