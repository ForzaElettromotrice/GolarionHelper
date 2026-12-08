#pragma once

#include <QObject>
#include <QVariantList>
#include <functional>
#include <memory>

class ProfileController final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString name READ name NOTIFY profileChanged)
    Q_PROPERTY(QString displayName READ displayName WRITE setDisplayName NOTIFY displayNameChanged)
public:
    explicit ProfileController(QString root, std::function<bool(const QString &)> moveToTrash = {});
    ~ProfileController() override;
    QString defaultId() const;
    QString directory() const;
    QString settingsFile() const;
    QString name() const;
    QString displayName() const;
    void setDisplayName(const QString &name);
    Q_INVOKABLE QVariantList profiles() const;
    Q_INVOKABLE QString createProfile(const QString &name);
    Q_INVOKABLE bool deleteProfile(const QString &id);
    Q_INVOKABLE void setDefault(const QString &id);
    Q_INVOKABLE void openProfile(const QString &id, bool separate);
    enum class OpenResult { Opened, AlreadyOpen, Failed };
    OpenResult select(const QString &id);
    std::function<bool()> canLeave;
Q_SIGNALS:
    void switching();
    void profileChanged();
    void displayNameChanged();
    void activationRequested();
    void error(const QString &message);
private:
    struct Instance;
    QString root_, registry_, id_;
    std::function<bool(const QString &)> moveToTrash_;
    std::unique_ptr<Instance> instance_;
    QString label(const QString &id) const;
};
