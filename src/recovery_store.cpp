#include "recovery_store.h"
#include "practice.h"
#include <QCryptographicHash>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QThread>
#include <QUuid>
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {
constexpr qint64 MaxHeader=64ll*1024;
constexpr int BackupCount=3;
QString uuid(){return QUuid::createUuid().toString(QUuid::WithoutBraces);}
QString nativeName(const QString &path){const auto name=QFileInfo(path).completeBaseName();return name.isEmpty()?QString("Artwork"):name;}
QString stamp(){return QDateTime::currentDateTimeUtc().toString("yyyyMMdd-hhmmss-zzz");}
QString normalizedPath(const QString &path){
    QFileInfo info(path);
    const QString canonical=info.canonicalFilePath();
    if(!canonical.isEmpty())return canonical;
    const QString dir=QFileInfo(info.absolutePath()).canonicalFilePath();
    return QDir::cleanPath(dir.isEmpty()?info.absoluteFilePath():QDir(dir).filePath(info.fileName()));
}
QString pathKey(const QString &path){
    return QString::fromLatin1(QCryptographicHash::hash(normalizedPath(path).toUtf8(),QCryptographicHash::Sha256).toHex());
}
bool atomicBytes(const QString &path,const QByteArray &header,const QByteArray &data,QString &error){
    QSaveFile file(path);file.setDirectWriteFallback(false);
    if(!file.open(QIODevice::WriteOnly)){error=file.errorString();return false;}
    file.setPermissions(QFileDevice::ReadOwner|QFileDevice::WriteOwner);
    if(file.write(header)!=header.size()||file.write(data)!=data.size()){
        error=file.errorString();file.cancelWriting();return false;
    }
    if(!file.commit()){error=file.errorString();return false;}
    return true;
}
bool readSavedBytes(const QString &path,qint64 limit,QByteArray &data,QString &error){
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)){error=file.errorString();return false;}
    if(file.size()>limit){error="The previous saved file exceeds the project size limit.";return false;}
    data=file.read(limit+1);
    if(file.error()!=QFileDevice::NoError||data.size()>limit){error="Unable to read the previous saved file.";return false;}
    return true;
}
}
ProtectionFormat ProtectionFormat::artwork(){
    ProtectionFormat f;
    f.validate=[](const QByteArray &data,QString &error){NativeProject p;return decodeNativeProject(data,p,error);};
    return f;
}
RecoveryStore::RecoveryStore(QString location,ProtectionFormat type):format(std::move(type)){
    if(location.isEmpty()){
        const auto base=QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
        if(!base.isEmpty())location=QDir(base).filePath("rbsb-3d-maker");
    }
    if(!location.isEmpty())root=QDir::cleanPath(QFileInfo(location).absoluteFilePath());
}
std::unique_ptr<QLockFile> RecoveryStore::lock(const QString &path,bool *inUse){
    auto result=std::make_unique<QLockFile>(path+".lock");
    // Never expire a live application merely because it is open for hours.
    result->setStaleLockTime(0);
    if(!result->tryLock(0)){
        // Anything else means the lock file could not be created at all.
        if(inUse)*inUse=result->error()==QLockFile::LockFailedError;
        return {};
    }
    return result;
}
bool RecoveryStore::writeRecord(const QString &path,const QByteArray &data,const QString &source,const QString &name,bool backup,QString &error)const{
    if(data.size()>format.maxBytes){error="Project exceeds the recovery size limit.";return false;}
    QJsonObject fields{{"format","RBSB protection record"},{"version",1},
        {"source",source},{"name",name},{"utc",QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},{"backup",backup},
        {"sha256",QString::fromLatin1(QCryptographicHash::hash(data,QCryptographicHash::Sha256).toHex())}};
    if(!format.kind.isEmpty())fields["kind"]=format.kind;
    const auto header=QJsonDocument(fields).toJson(QJsonDocument::Compact)+"\n";
    if(header.size()>MaxHeader){error="Recovery metadata is too large.";return false;}
    return atomicBytes(path,header,data,error);
}
bool RecoveryStore::recordInfo(const QString &path,RecoveryEntry &entry,QString &error,QByteArray *data)const{
    QFileInfo info(path);
    if(!info.isFile()||info.isSymLink()){error="Protection file is missing or is not a regular file.";return false;}
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)){error=file.errorString();return false;}
    if(file.size()>format.maxBytes+MaxHeader){error="Protection file is too large.";return false;}
    const auto header=file.readLine(MaxHeader+1);
    const auto object=QJsonDocument::fromJson(header).object();
    if(header.size()>MaxHeader||!header.endsWith('\n')||object.value("format").toString()!="RBSB protection record"||
        object.value("version").toInt()!=1||!object.value("backup").isBool()||object.value("kind").toString()!=format.kind){
        error="Invalid protection record.";return false;
    }
    const auto hash=object.value("sha256").toString();
    if(!QRegularExpression("^[a-f0-9]{64}$").match(hash).hasMatch()){error="Invalid protection checksum.";return false;}
    entry={path,object.value("source").toString(),object.value("name").toString(),
        QDateTime::fromString(object.value("utc").toString(),Qt::ISODateWithMs),object.value("backup").toBool(),!format.kind.isEmpty()};
    if(!entry.time.isValid()||entry.name.isEmpty()||entry.backup!=(info.suffix()=="backup")){
        error="Invalid protection metadata.";return false;
    }
    if(data){
        *data=file.read(format.maxBytes+1);
        if(file.error()!=QFileDevice::NoError||data->size()>format.maxBytes||
           QString::fromLatin1(QCryptographicHash::hash(*data,QCryptographicHash::Sha256).toHex())!=hash){
            error="Protection record has failed its integrity check.";return false;
        }
    }
    return true;
}
bool RecoveryStore::snapshot(const NativeProject &project,const QString &source,const QString &name,QString &error){
    return snapshotBytes(encodeNativeProject(project),source,name,error);
}
bool RecoveryStore::snapshotBytes(const QByteArray &data,const QString &source,const QString &name,QString &error){
    return beginSession(error)&&writeSession(data,source,name,error);
}
bool RecoveryStore::beginSession(QString &error){
    error.clear();
    if(sessionLock)return true;
    if(!Practice::mayWrite(root+"/"+format.recoveryFolder,error))return false;
    if(root.isEmpty()||!QDir().mkpath(QDir(root).filePath(format.recoveryFolder))){error="Cannot create the local recovery folder.";return false;}
    const auto next=QDir(root).filePath(format.recoveryFolder+"/"+uuid()+".recovery");
    auto guard=lock(next);
    if(!guard){error="Cannot create the local recovery copy. The disk may be full or read-only.";return false;}
    sessionFile=next;sessionLock=std::move(guard);return true;
}
bool RecoveryStore::writeSession(const QByteArray &data,const QString &source,const QString &name,QString &error)const{
    error.clear();
    if(!sessionLock){error="No recovery session is open.";return false;}
    if(!format.validate(data,error))return false;
    format.at("copy");
    return writeRecord(sessionFile,data,source,name,false,error);
}
bool RecoveryStore::clear(QString &error){
    error.clear();bool ok=true;
    if(!sessionFile.isEmpty()&&QFileInfo::exists(sessionFile)&&!QFile::remove(sessionFile)){
        error="Could not remove the old recovery copy; it will remain available.";ok=false;
    }
    sessionFile.clear();sessionLock.reset();return ok;
}
bool RecoveryStore::owns(const RecoveryEntry &entry)const{
    if(root.isEmpty())return false;
    const QFileInfo info(entry.file);
    const auto base=QDir(root).filePath(entry.backup?format.backupFolder:format.recoveryFolder);
    if(info.isSymLink())return false;
    if(entry.backup){
        return QFileInfo(info.absolutePath()).absolutePath()==base&&
            QRegularExpression("^[a-f0-9]{64}$").match(QFileInfo(info.absolutePath()).fileName()).hasMatch()&&
            info.suffix()=="backup";
    }
    return info.absolutePath()==base&&info.suffix()=="recovery";
}
QVector<RecoveryEntry> RecoveryStore::entries(bool includeBackups,QString *error)const{
    QVector<RecoveryEntry> result;
    if(error)error->clear();
    if(root.isEmpty())return result;
    auto scan=[&](const QDir &dir,bool backup){
        for(const auto &info:dir.entryInfoList({backup?"*.backup":"*.recovery"},QDir::Files|QDir::NoSymLinks,QDir::Time)){
            const auto path=info.absoluteFilePath();
            if(path==sessionFile)continue;
            // A genuinely crashed session has no live lock holder. Hold the
            // lock while reading the header, then reacquire on recovery.
            std::unique_ptr<QLockFile> guard;
            if(!backup){guard=lock(path);if(!guard)continue;}
            QString failure;RecoveryEntry entry;
            if(recordInfo(path,entry,failure)&&owns(entry))result.append(entry);
            else if(error)*error="Some protection copies could not be read. They have not been removed.";
        }
    };
    scan(QDir(QDir(root).filePath(format.recoveryFolder)),false);
    if(includeBackups){
        const QDir dir(QDir(root).filePath(format.backupFolder));
        for(const auto &project:dir.entryInfoList(QDir::Dirs|QDir::NoDotAndDotDot|QDir::NoSymLinks))
            scan(QDir(project.absoluteFilePath()),true);
    }
    std::sort(result.begin(),result.end(),[](const auto &a,const auto &b){return a.time>b.time;});
    return result;
}
bool RecoveryStore::read(const RecoveryEntry &entry,NativeProject &project,std::unique_ptr<QLockFile> &claim,QString &error)const{
    QByteArray payload;
    if(readBytes(entry,payload,claim,error)&&decodeNativeProject(payload,project,error))return true;
    claim.reset();return false;
}
bool RecoveryStore::readBytes(const RecoveryEntry &entry,QByteArray &payload,std::unique_ptr<QLockFile> &claim,QString &error)const{
    claim.reset();error.clear();
    if(!owns(entry)||entry.file==sessionFile){error="This protection copy is not available.";return false;}
    if(!entry.backup){
        claim=lock(entry.file);
        if(!claim){error="This recovery copy is in use by another instance.";return false;}
    }
    RecoveryEntry checked;
    if(!recordInfo(entry.file,checked,error,&payload)||checked.backup!=entry.backup){
        claim.reset();return false;
    }
    return true;
}
bool RecoveryStore::remove(const RecoveryEntry &entry,std::unique_ptr<QLockFile> &claim,QString &error)const{
    error.clear();
    if(entry.backup||!owns(entry)||entry.file==sessionFile){error="Only inactive recovery copies can be discarded here.";return false;}
    if(!claim)claim=lock(entry.file);
    if(!claim||!claim->isLocked()){error="This recovery copy is in use.";return false;}
    if(!QFile::remove(entry.file)){error="Could not remove the recovery copy.";return false;}
    claim.reset();return true;
}
// Save under a new name without ever replacing a file that appears there
// meanwhile. This holds without our lock, so it also covers a backup folder
// that cannot be used, and two users, who have separate ones.
bool RecoveryStore::createFile(const QString &path,const QByteArray &data,QString &error)const{
    // Write through a link whose target does not exist yet, as QSaveFile does.
    const QFileInfo info(path);const QString target=info.isSymLink()?info.symLinkTarget():path;
    const auto to=QFile::encodeName(target);
    const auto taken=[&]{error="Another program or copy of the app has just created a file with this name. That file has not been changed. Save under a different name.";return false;};
    QFile file;
    do file.setFileName(target+"."+uuid().left(8));while(QFileInfo::exists(file.fileName()));
    if(!file.open(QIODevice::WriteOnly|QIODevice::NewOnly)){error=file.errorString();return false;}
    const auto from=QFile::encodeName(file.fileName());
    // Not QFile::remove(), which does nothing after a write error.
    const auto discard=[&]{::unlink(from.constData());return false;};
    const auto systemError=[&]{error=QString::fromLocal8Bit(std::strerror(errno));return discard();};
    if(file.write(data)!=data.size()||!file.flush()){error=file.errorString();return discard();}
    if(::fsync(file.handle())!=0)return systemError();
    file.close();format.at("commit");
    if(!reserveNames){
        if(beforeCreate)beforeCreate();
        if(::renameat2(AT_FDCWD,from.constData(),AT_FDCWD,to.constData(),RENAME_NOREPLACE)==0)return true;
        if(errno==EEXIST){discard();return taken();}
        if(errno!=EINVAL&&errno!=ENOSYS&&errno!=EOPNOTSUPP)return systemError();
    }
    // Some disks cannot do that in one step. Claim the name with an empty file,
    // which only one writer can create, then replace that empty file.
    const int claim=::open(to.constData(),O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0666);
    if(claim<0){if(errno!=EEXIST)return systemError();discard();return taken();}
    struct stat mine{},now{};const bool known=::fstat(claim,&mine)==0;::close(claim);
    if(reserveNames&&beforeCreate)beforeCreate();
    const bool ours=known&&::lstat(to.constData(),&now)==0&&now.st_dev==mine.st_dev&&now.st_ino==mine.st_ino&&now.st_size==0;
    if(!ours){discard();return taken();}
    if(::rename(from.constData(),to.constData())==0)return true;
    systemError();::unlink(to.constData());return false;
}
bool RecoveryStore::saveWithBackup(const QString &path,const NativeProject &project,QString &error){
    return saveBytesWithBackup(path,encodeNativeProject(project),[&](QString &why){return writeNativeProject(path,project,why);},error);
}
bool RecoveryStore::saveBytesWithBackup(const QString &path,const QByteArray &current,const std::function<bool(QString &)> &write,QString &error)const{
    error.clear();if(!Practice::mayWrite(path,error))return false;
    if(QFileInfo(path).suffix().compare(format.extension,Qt::CaseInsensitive)!=0){error="Save editable projects with the ."+format.extension+" extension.";return false;}
    if(!format.validate(current,error))return false;
    // Lock before looking for the file, so that two first saves to the same
    // new name cannot both find it missing and replace each other.
    const auto dir=QDir(root).filePath(format.backupFolder+"/"+pathKey(path));
    const bool folder=!root.isEmpty()&&QDir().mkpath(dir);bool inUse=false;
    const auto guard=folder?lock(QDir(dir).filePath("save"),&inUse):nullptr;
    if(inUse){error="This project is being saved by another instance. Try again.";return false;}
    // A new file has nothing to back up, so it does not need the folder.
    if(!QFileInfo::exists(path))return createFile(path,current,error);
    if(!folder){error="Cannot create a backup folder. Use Save As to save a new file.";return false;}
    if(!guard){
        error="The previous version cannot be backed up because the disk may be full or read-only. Your saved file has not been changed. Use Save As to save to another disk.";
        return false;
    }
    QByteArray previous;
    if(!readSavedBytes(path,format.maxBytes,previous,error)||!format.validate(previous,error)){
        error="Cannot safely back up the previous file: "+error+"\nUse Save As to save under a different name.";return false;
    }
    if(previous==current)return true;
    format.at("backup");
    const auto backup=QDir(dir).filePath(stamp()+"-"+uuid()+".backup");
    if(!writeRecord(backup,previous,QFileInfo(path).absoluteFilePath(),nativeName(path),true,error)){
        error="Previous version could not be backed up: "+error+"\nUse Save As to save a new file.";return false;
    }
    // Do not overwrite a file modified by another program since the backup.
    QByteArray latest;
    if(!readSavedBytes(path,format.maxBytes,latest,error)||latest!=previous){
        error="The previous file changed during saving. Your artwork is still unsaved; use Save As or try again.";return false;
    }
    format.at("commit");
    if(!write(error))return false;
    format.at("committed");
    // Prune only our own timestamped record names, after the native save
    // succeeded. Never delete the previous user project or unrelated files.
    const QRegularExpression ownName("^\\d{8}-\\d{6}-\\d{3}-[a-f0-9-]{36}\\.backup$");
    int kept=1; // the just-written record is always retained
    for(const auto &info:QDir(dir).entryInfoList({"*.backup"},QDir::Files|QDir::NoSymLinks,QDir::Name|QDir::Reversed)){
        if(info.absoluteFilePath()==backup||!ownName.match(info.fileName()).hasMatch())continue;
        if(++kept>BackupCount&&!QFile::remove(info.absoluteFilePath()))qWarning()<<"Could not prune old backup"<<info.fileName();
    }
    return true;
}
int RecoveryStore::selfTest(){
    auto fail=[](const QString &why){qCritical()<<"Recovery store QA failed:"<<why;return 1;};
    QTemporaryDir temp;if(!temp.isValid())return fail("temporary directory");
    const auto root=temp.filePath("protection");RecoveryStore other(root);
    auto text=[](NativeProject &project,const QString &value){
        project.text=value;
        project.geometry.runs={{0,int(value.size()),project.font.family(),100,project.font.bold(),project.font.italic()}};
    };
    NativeProject p;text(p,"RBSB original");QString error;
    const auto path=temp.filePath("artwork.rbsb3d");
    NativeProject got;std::unique_ptr<QLockFile> claim;
    if(!other.saveWithBackup(path,p,error))return fail(error);
    {
        RecoveryStore live(root);
        text(p,"Untitled recovery • unsaved");
        if(!live.snapshot(p,{},"Untitled",error)||!other.entries(false).isEmpty())return fail("live lock / untitled");
        text(p,"Latest recovery");p.geometry.depth=.6f;p.animation.mode=MotionMode::RotateY;
        if(!live.snapshot(p,path,"artwork",error)||other.entries(false).size()!=0)return fail("snapshot update");
        const auto kept=live.snapshotPath();
        auto invalid=p;invalid.geometry.depth=-1;
        if(live.snapshot(invalid,path,"artwork",error)||!QFileInfo::exists(kept))return fail("invalid snapshot replaced record");
        // Destructor releases the lock without deleting. Simulates loss of
        // the session; the process-kill integration test exercises real crash.
    }
    const auto crashed=other.entries(false);
    if(crashed.size()!=1||!other.read(crashed.front(),got,claim,error)||nativeProjectState(got)!=nativeProjectState(p))return fail("reopen recovery: "+error);
    if(!other.entries(false).isEmpty())return fail("claimed lock visible");
    if(!other.remove(crashed.front(),claim,error)||!other.entries(false).isEmpty())return fail("discard");
    if(!other.snapshot(p,path,"artwork",error)||!other.clear(error)||!other.entries(false).isEmpty())return fail("clean removal");
    QStringList expected;
    for(int i=0;i<5;++i){
        if(!readNativeProject(path,got,error))return fail(error);
        expected.prepend(got.text);text(p,QString("Saved version %1").arg(i));
        QThread::msleep(3);
        if(!other.saveWithBackup(path,p,error))return fail(error);
    }
    const auto backups=other.entries(true);
    if(backups.size()!=3)return fail("three version retention");
    QStringList actual;
    for(const auto &entry:backups){
        if(!entry.backup||entry.source!=path||!other.read(entry,got,claim,error))return fail("backup read "+error);
        actual.append(got.text);
    }
    for(const auto &name:expected.mid(0,3))if(!actual.contains(name))return fail("backup content");
    if(!other.saveWithBackup(path,p,error)||other.entries(true).size()!=3)return fail("unchanged save");
    // A second first save to the same new name, exactly while the first is
    // being written, must not slip in unprotected.
    {
        const auto fresh=temp.filePath("fresh.rbsb3d");auto one=p,two=p;text(one,"First writer");text(two,"Second writer");
        RecoveryStore rival(root);bool rivalSaved=true;QString why;
        other.beforeCreate=[&]{rivalSaved=rival.saveWithBackup(fresh,two,why);};
        if(!other.saveWithBackup(fresh,one,error))return fail("first writer: "+error);
        other.beforeCreate=nullptr;
        if(rivalSaved||!why.contains("another instance"))return fail("simultaneous first save was not refused");
        if(!rival.saveWithBackup(fresh,two,why)||!readNativeProject(fresh,got,error)||got.text!=two.text)return fail("second writer retry: "+why);
        QStringList kept;for(const auto &entry:other.entries(true))if(entry.source==fresh&&other.read(entry,got,claim,error))kept<<got.text;
        if(kept!=QStringList{one.text})return fail("first writer not backed up");
    }
    const auto brokenRoot=temp.filePath("not-a-directory");QFile broken(brokenRoot);
    if(!broken.open(QIODevice::WriteOnly)||broken.write("blocked")!=7)return fail("failure fixture");
    broken.close();RecoveryStore blocked(brokenRoot);auto changed=p;text(changed,"must not overwrite");
    // Without the backup folder there is no lock, and two users have separate
    // ones. A first save must still never replace a file that just appeared.
    for(const bool reserve:{false,true})for(const bool locked:{false,true}){
        const QString how=QString(reserve?"reserved name":"rename")+(locked?", first writer locked":", no lock");
        const QDir folder(temp.filePath(QString("new-%1-%2").arg(reserve).arg(locked)));if(!QDir().mkpath(folder.path()))return fail("fixture");
        const auto file=folder.filePath("new.rbsb3d");auto one=p,two=p;text(one,"First writer");text(two,"Second writer");
        RecoveryStore first(locked?root:brokenRoot),second(brokenRoot);first.reserveNames=second.reserveNames=reserve;
        bool secondSaved=false;QString why;first.beforeCreate=[&]{secondSaved=second.saveWithBackup(file,two,why);};
        const bool firstSaved=first.saveWithBackup(file,one,error);first.beforeCreate=nullptr;
        if(firstSaved==secondSaved)return fail("one new file, two writers, "+how+(firstSaved?": both reported success":": neither saved"));
        if((firstSaved?why:error).isEmpty()||!readNativeProject(file,got,error)||got.text!=(firstSaved?one:two).text)return fail("new file replaced, "+how);
        if(!first.saveWithBackup(folder.filePath("other.rbsb3d"),one,error))return fail("genuinely new file, "+how+": "+error);
        if(folder.entryList(QDir::Files|QDir::Hidden)!=QStringList{"new.rbsb3d","other.rbsb3d"})return fail("files left behind, "+how+": "+folder.entryList(QDir::Files|QDir::Hidden).join(", "));
        // Access rights and links behave as they did with QSaveFile.
        const auto plain=folder.filePath("plain");{QSaveFile s(plain);if(!s.open(QIODevice::WriteOnly)||!s.commit())return fail("fixture");}
        if(QFileInfo(plain).permissions()!=QFileInfo(file).permissions())return fail("permissions of a new file, "+how);
        const auto link=folder.filePath("link.rbsb3d"),target=folder.filePath("target.rbsb3d");
        if(!QFile::link(target,link)||!first.saveWithBackup(link,one,error)||!QFileInfo(link).isSymLink()||!readNativeProject(target,got,error))return fail("save through a link, "+how+": "+error);
        // Something else replaces a reserved name, or the folder disappears.
        const auto taken=folder.filePath("taken.rbsb3d");
        first.beforeCreate=[&]{QFile f(taken);if(f.open(QIODevice::WriteOnly))f.write("someone else's file");};
        const bool replaced=first.saveWithBackup(taken,one,error);first.beforeCreate=nullptr;
        {QFile f(taken);if(replaced||!f.open(QIODevice::ReadOnly)||f.readAll()!="someone else's file")return fail("another program's file replaced, "+how);}
        if(first.saveWithBackup(folder.filePath("missing/new.rbsb3d"),one,error)||error.isEmpty())return fail("missing folder, "+how);
    }
    if(blocked.saveWithBackup(path,changed,error)||!readNativeProject(path,got,error)||got.text!=p.text)return fail("backup failure protection");
    // Check corruption cannot replace the active project.
    QFile damaged(backups.front().file);
    if(!damaged.open(QIODevice::Append)||damaged.write("x")!=1)return fail("corrupt fixture");
    damaged.close();
    if(other.read(backups.front(),got,claim,error))return fail("checksum rejection");
    qInfo()<<"Recovery store QA passed: atomic snapshots, locks, native restoration, three backups, save failure, corruption.";
    return 0;
}
