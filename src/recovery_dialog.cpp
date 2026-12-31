#include "recovery_dialog.h"
#include <QtWidgets>

RecoveryChoice chooseRecovery(QWidget *parent,const QVector<RecoveryEntry> &entries,bool startup,const QString &warning){
    QDialog dialog(parent);dialog.setObjectName("recoveryDialog");
    dialog.setWindowTitle(startup?"Recover unsaved work":"Recovery & backups");dialog.resize(670,410);
    auto *layout=new QVBoxLayout(&dialog);
    auto *intro=new QLabel(startup?"Unsaved work from an earlier session was found. Recover an editable copy or leave it for later.":"Restore an earlier recovery copy or saved version. Recovered work opens unsaved; the original is never overwritten.");
    intro->setWordWrap(true);layout->addWidget(intro);
    auto *list=new QListWidget;list->setObjectName("recoveryEntries");list->setAlternatingRowColors(true);
    for(const auto &entry:entries){
        const QString type=entry.production?"Production":"Artwork";
        auto *item=new QListWidgetItem(QString("%1 · %2 · %3\n%4 — %5").arg(type,entry.backup?"Saved version":"Unsaved recovery",entry.name,
            entry.time.toLocalTime().toString("yyyy-MM-dd hh:mm:ss"),entry.source.isEmpty()?"Untitled "+type.toLower():entry.source),list);
        item->setToolTip(entry.file);item->setSizeHint(QSize(0,54));
    }
    list->setCurrentRow(0);layout->addWidget(list,1);
    if(!warning.isEmpty()){auto *note=new QLabel(warning);note->setWordWrap(true);layout->addWidget(note);}
    auto *buttons=new QDialogButtonBox;
    auto *restore=buttons->addButton("Recover as unsaved",QDialogButtonBox::AcceptRole);restore->setObjectName("recoveryRestore");
    auto *discard=buttons->addButton("Discard recovery copy",QDialogButtonBox::DestructiveRole);discard->setObjectName("recoveryDiscard");
    auto *later=buttons->addButton(startup?"Later":"Close",QDialogButtonBox::RejectRole);later->setObjectName("recoveryLater");
    auto select=[&](int row){restore->setEnabled(row>=0);discard->setEnabled(row>=0&&!entries.at(row).backup);};
    QObject::connect(list,&QListWidget::currentRowChanged,&dialog,select);select(list->currentRow());
    QObject::connect(restore,&QPushButton::clicked,&dialog,[&]{dialog.done(10);});
    QObject::connect(discard,&QPushButton::clicked,&dialog,[&]{dialog.done(11);});
    QObject::connect(later,&QPushButton::clicked,&dialog,&QDialog::reject);
    layout->addWidget(buttons);
    const int result=dialog.exec(),row=list->currentRow();
    if(row<0||row>=entries.size()||(result!=10&&result!=11))return {};
    return {result==10?RecoveryAction::Restore:RecoveryAction::Discard,row};
}
bool confirmRecoveryDiscard(QWidget *parent){
    return QMessageBox::question(parent,"Discard recovery copy?","Permanently discard this unsaved recovery copy? Your saved work will not be affected.",
        QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes;
}
void showNoRecovery(QWidget *parent,const QString &directory,const QString &warning){
    QMessageBox::information(parent,"Recovery & backups",
        "No inactive recovery copies or saved-version backups are available.\n\nAutomatic recovery protects unsaved work every 30 seconds. Previous saved versions are kept locally (last three per project).\n\n"+directory+"\n"+warning);
}
