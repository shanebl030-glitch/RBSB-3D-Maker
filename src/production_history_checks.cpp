#include "production_recovery_checks.h"
#include "production_check_tools.h"
#include "textures.h"
#include <malloc.h>
#include <unistd.h>

using namespace StudioChecks;

namespace {
QPushButton *named(QDialog *d,const QString &text){for(auto *b:d->findChildren<QPushButton*>())if(b->text()==text)return b;return nullptr;}
int clicks(QPushButton *b){int n=0;while(b->isEnabled()&&n<1000){b->click();++n;}return n;}
qint64 imageBytes(const Production &p){
    QSet<const void*> seen;qint64 sum=0;
    productionAssets(p,[&](const void *key,qint64 size){if(!seen.contains(key)){seen.insert(key);sum+=size;}});return sum;
}
SurfaceTexture picture(int side,int number){
    QImage im(side,side,QImage::Format_RGB32);im.fill(QColor::fromHsv(number*37%360,200,200));
    SurfaceTexture t;QString error;check(makeSurfaceTexture(im,QString("picture %1").arg(number),t,error),error);t.enabled=true;return t;
}
// Memory the application uses. The C library may keep freed memory for reuse,
// so the process size alone does not show what was released.
double usedMiB(){const auto m=mallinfo2();return double(m.uordblks+m.hblkhd)/1048576;}
double residentMiB(){
    malloc_trim(0);
    QFile f("/proc/self/statm");if(!f.open(QIODevice::ReadOnly))return 0;
    return double(f.readAll().split(' ').value(1).toLongLong())*double(sysconf(_SC_PAGESIZE))/1048576;
}
struct Limit{const qint64 normal=productionHistoryLimit;~Limit(){productionHistoryLimit=normal;}};
}

bool checkProductionHistory(const ProductionRecoveryHooks &hooks,const QString &folder){
    problem.clear();if(!QDir().mkpath(folder))return false;
    qApp->setAttribute(Qt::AA_DontUseNativeDialogs,true);const Limit restore;
    const auto at=[&](const QString &n){return QDir(folder).absoluteFilePath(n);};
    const auto small=at("history-small.rbsbshow"),large=at("history-large.rbsbshow");QString error;
    NativeProject art;setProductionText(art,"RBSB");const auto plain=newProduction(art);
    // Five layers with one image each.
    auto five=plain;const auto first=plain.scenes[0].layers[0];five.scenes[0].layers.clear();
    for(int i=0;i<5;++i){auto l=first;l.name=QString("Image %1").arg(i+1);l.art.look.textures[0]=picture(64,i);five.scenes[0].layers.append(l);}
    Production loaded;if(!decodeProduction(encodeProduction(five),loaded,error)||!saveProduction(small,five,error))return false;
    const qint64 one=imageBytes(loaded)/5;
    QStringList artworks;
    for(int i=0;i<3;++i){auto a=art;a.look.textures[0]=picture(64,10+i);artworks+=at(QString("history-%1.rbsb3d").arg(i));if(!writeNativeProject(artworks.last(),a,error))return false;}
    answers(hooks.openStudio,{[&](QDialog *d){
        copyTimer(d)->stop();auto *undo=named(d,"Undo"),*redo=named(d,"Redo");
        auto *layers=d->findChild<QListWidget*>("productionLayers");
        const auto open=[&](const QString &path){QVector<Step> s;if(d->windowTitle().endsWith("*"))s+=answer(QMessageBox::Discard);s+=file(path);return answers([&]{press(d,"productionOpen");},s);};
        const auto removeTop=[&](int n){for(int i=0;i<n;++i){layers->setCurrentRow(0);press(d,"deleteLayer");}};
        // Each removed image is now used only by Undo. The limit holds right
        // after the change that crosses it, not at the next change.
        if(!open(small))return false;
        qint64 three=0;
        for(int i=0;i<3;++i)for(const auto &l:loaded.scenes[0].layers)if(layers->item(i)->text().contains(l.name)){auto only=plain;only.scenes[0].layers={l};three+=imageBytes(only);}
        productionHistoryLimit=three;
        removeTop(3);if(!check(clicks(undo)==3,"steps that fit exactly were dropped"))return false;
        productionHistoryLimit=three-1;if(!open(small))return false;
        removeTop(3);int n=clicks(undo);if(!check(n==2&&layers->count()==4,QString("removing images: %1 steps, %2 layers").arg(n).arg(layers->count())))return false;
        n=clicks(redo);if(!check(n==2&&layers->count()==2,QString("redo after removing: %1").arg(n)))return false;
        // A held arrow adds one step and holds no more images.
        layers->setCurrentRow(0);wait(1100);for(int i=1;i<=20;++i)setX(d,i);
        n=clicks(undo);if(!check(n==3,QString("grouped change: %1 steps").arg(n))||!check(clicks(redo)==3,"redo of a grouped change"))return false;
        // Added images move to Redo when undone.
        productionHistoryLimit=2*one+one/2;
        if(!open(small))return false;
        const auto add=[&]{for(const auto &a:artworks)if(!answers([&]{named(d,"+ Artwork")->click();},{file(a)}))return false;return true;};
        if(!add()||!check(layers->count()==8,"artwork was not added"))return false;
        n=clicks(undo);if(!check(n==3&&layers->count()==5,QString("undo of added images: %1").arg(n)))return false;
        n=clicks(redo);if(!check(n==2&&layers->count()==7,QString("redo of added images: %1 steps, %2 layers").arg(n).arg(layers->count())))return false;
        // The last action can always be reversed, whatever its size.
        productionHistoryLimit=1;if(!open(small))return false;
        removeTop(3);if(!check(clicks(undo)==1&&layers->count()==3&&clicks(redo)==1&&layers->count()==2,"the nearest step must stay"))return false;
        qInfo()<<"Production history passed: limit at the boundary after changes, Undo and Redo, grouped changes, nearest step kept.";

        // Full-size images and the real limit: two scenes of 24 images each.
        productionHistoryLimit=restore.normal;
        {
            auto p=plain;int number=0;
            for(int s=0;s<2;++s){auto scene=newProductionScene(art,QString("Images %1").arg(s+1));scene.durationMs=1000;scene.layers.clear();
                for(int k=0;k<8;++k){auto l=first;for(int t=0;t<3;++t)l.art.look.textures[size_t(t)]=picture(2048,number++);scene.layers.append(l);}
                p.scenes.append(scene);}
            if(!saveProduction(large,p,error)){check(false,error);return false;}
        }
        if(!open(large))return false;
        // No event loop from here, so that drawing does not change the memory.
        auto *scenes=d->findChild<QListWidget*>("productionScenes");const double before=usedMiB(),beforeProcess=residentMiB();
        scenes->setCurrentRow(1);press(d,"deleteScene");const double oneGone=usedMiB(),oneGoneProcess=residentMiB();
        scenes->setCurrentRow(1);press(d,"deleteScene");const double twoGone=usedMiB(),twoGoneProcess=residentMiB();
        undo->click();const double undone=usedMiB(),undoneProcess=residentMiB();const bool more=undo->isEnabled();
        qInfo().noquote()<<QString("Production history memory: opened %1 MiB, one scene removed %2, both removed %3, undone %4; process size %5, %6, %7, %8").arg(before,0,'f',0).arg(oneGone,0,'f',0).arg(twoGone,0,'f',0).arg(undone,0,'f',0)
            .arg(beforeProcess,0,'f',0).arg(oneGoneProcess,0,'f',0).arg(twoGoneProcess,0,'f',0).arg(undoneProcess,0,'f',0);
        check(scenes->count()==2,QString("%1 scenes after Undo").arg(scenes->count()));
        check(oneGone>before-50,"the first removal still fits and must be kept");
        check(twoGone<before-300,QString("memory of the dropped step was not released: %1 MiB").arg(before-twoGone,0,'f',0));
        check(twoGoneProcess<beforeProcess-300,"released memory was not returned");
        check(!more,"a step beyond the limit was kept");
        close(d,QMessageBox::Discard);return problem.isEmpty();
    }});
    for(const auto &f:QStringList{small,large}+artworks)QFile::remove(f);
    if(!report("Production history"))return false;
    qInfo()<<"Production history passed: full-size images are released at the real limit.";return true;
}
