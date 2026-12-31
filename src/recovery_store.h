#pragma once
#include "project_io.h"
#include <QDateTime>
#include <QLockFile>
#include <QVector>
#include <memory>

struct RecoveryEntry {
    QString file, source, name;
    QDateTime time;
    bool backup=false;
};

// All protection files live in a user-local directory, separate from the
// actual artwork. Each record is an atomic header + native project payload.
class RecoveryStore final {
public:
    explicit RecoveryStore(QString root={});
    QString directory() const { return root; }
    QString snapshotPath() const { return sessionFile; }
    bool snapshot(const NativeProject &project,const QString &source,const QString &name,QString &error);
    bool clear(QString &error);
    QVector<RecoveryEntry> entries(bool includeBackups,QString *error=nullptr) const;
    bool read(const RecoveryEntry &entry,NativeProject &project,std::unique_ptr<QLockFile> &claim,QString &error) const;
    bool remove(const RecoveryEntry &entry,std::unique_ptr<QLockFile> &claim,QString &error) const;
    bool saveWithBackup(const QString &path,const NativeProject &project,QString &error);
    static int selfTest();
private:
    QString root,sessionFile;
    std::unique_ptr<QLockFile> sessionLock;
    static bool writeRecord(const QString &path,const QByteArray &data,const QString &source,const QString &name,bool backup,QString &error);
    static bool recordInfo(const QString &path,RecoveryEntry &entry,QString &error,QByteArray *data=nullptr);
    static std::unique_ptr<QLockFile> lock(const QString &path);
    bool owns(const RecoveryEntry &entry) const;
};
