#pragma once
#include "project_io.h"
#include <QDateTime>
#include <QLockFile>
#include <QVector>
#include <functional>
#include <memory>

struct RecoveryEntry {
    QString file, source, name;
    QDateTime time;
    bool backup=false;
    bool production=false;
};

// What a store protects. Each document type has its own folders, so a version
// of the app that knows only artwork never sees (or misreads) productions.
struct ProtectionFormat {
    QString recoveryFolder="recovery",backupFolder="backups",extension="rbsb3d",kind;
    qint64 maxBytes=48ll*1024*1024;
    std::function<bool(const QByteArray &,QString &)> validate;
    // For checks that stop a save part-way: "start", "backup" and "commit"
    // come before those steps, "committed" follows the last. Runs on the
    // thread that saves.
    std::function<void(const char *)> stage;
    void at(const char *name)const{if(stage)stage(name);}
    static ProtectionFormat artwork();
};

// All protection files live in a user-local directory, separate from the
// actual artwork. Each record is an atomic header + native project payload.
class RecoveryStore final {
public:
    explicit RecoveryStore(QString root={},ProtectionFormat format=ProtectionFormat::artwork());
    QString directory() const { return root; }
    void stage(const char *name) const { format.at(name); }
    QString snapshotPath() const { return sessionFile; }
    bool snapshot(const NativeProject &project,const QString &source,const QString &name,QString &error);
    bool clear(QString &error);
    QVector<RecoveryEntry> entries(bool includeBackups,QString *error=nullptr) const;
    bool read(const RecoveryEntry &entry,NativeProject &project,std::unique_ptr<QLockFile> &claim,QString &error) const;
    bool remove(const RecoveryEntry &entry,std::unique_ptr<QLockFile> &claim,QString &error) const;
    bool saveWithBackup(const QString &path,const NativeProject &project,QString &error);
    // Automatic copies may be written on a worker thread. beginSession() and
    // clear() change the session, so the owning thread calls them while no
    // worker runs. writeSession() changes no member: the owner may list,
    // read and remove other records at the same time. The same holds for
    // saveBytesWithBackup().
    bool beginSession(QString &error);
    bool writeSession(const QByteArray &data,const QString &source,const QString &name,QString &error) const;
    // The same operations on encoded documents, for any protected type.
    bool snapshotBytes(const QByteArray &data,const QString &source,const QString &name,QString &error);
    bool readBytes(const RecoveryEntry &entry,QByteArray &data,std::unique_ptr<QLockFile> &claim,QString &error) const;
    bool saveBytesWithBackup(const QString &path,const QByteArray &data,const std::function<bool(QString &)> &write,QString &error) const;
    static int selfTest();
private:
    ProtectionFormat format;
    QString root,sessionFile;
    std::unique_ptr<QLockFile> sessionLock;
    // For selfTest(): runs once a new file is written but not yet in place,
    // and selects the method for disks without an atomic no-replace rename.
    std::function<void()> beforeCreate;
    bool reserveNames=false;
    bool createFile(const QString &path,const QByteArray &data,QString &error) const;
    // `data` must already have passed format.validate().
    bool writeRecord(const QString &path,const QByteArray &data,const QString &source,const QString &name,bool backup,QString &error) const;
    bool recordInfo(const QString &path,RecoveryEntry &entry,QString &error,QByteArray *data=nullptr) const;
    static std::unique_ptr<QLockFile> lock(const QString &path,bool *inUse=nullptr);
    bool owns(const RecoveryEntry &entry) const;
};
