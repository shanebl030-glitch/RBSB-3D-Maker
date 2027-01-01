#pragma once
#include "production.h"
#include "recovery_store.h"
#include <atomic>
#include <thread>

ProtectionFormat productionProtection();

// Recovery copies and rolling backups for one Production Studio session.
// Automatic copies are encoded, validated and written on a worker thread, so
// a large production does not interrupt editing.
class ProductionRecovery final {
public:
    enum class Outcome { Clean, Written, Failed };
    explicit ProductionRecovery(const QString &root,const ProtectionFormat &format=productionProtection()):files(root,format){}
    ~ProductionRecovery(){finish();}
    const RecoveryStore &store()const{return files;}
    bool busy()const{return running;}
    // Protects the production unless it equals `saved`. `done` runs on the
    // thread of `context`, and never after clear() or a later start().
    bool start(const Production &production,const QByteArray &saved,const QString &source,const QString &name,
               QObject *context,std::function<void(Outcome,const QString &)> done);
    bool snapshot(const Production &production,const QString &source,const QString &name,QString &error);
    bool clear(QString &error);
    bool save(const QString &path,const Production &production,QString &error);
    bool read(const RecoveryEntry &entry,Production &production,std::unique_ptr<QLockFile> &claim,QString &error)const;
    bool remove(const RecoveryEntry &entry,std::unique_ptr<QLockFile> &claim,QString &error)const{return files.remove(entry,claim,error);}
    static int selfTest();
    // One process of a simultaneous save, started by a shared file: saves to
    // a new name and returns 0, or 3 when the save was refused.
    static int firstSaveTest(const QString &root,const QString &path,const QString &label,const QString &go);
private:
    RecoveryStore files;
    std::thread worker;
    std::atomic<bool> running{false},cancelled{false};
    quint64 generation=0;
    void finish(){cancelled=true;if(worker.joinable())worker.join();cancelled=false;running=false;++generation;}
};
