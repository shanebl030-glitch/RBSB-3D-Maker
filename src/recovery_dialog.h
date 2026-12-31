#pragma once
#include "recovery_store.h"
class QWidget;

enum class RecoveryAction { Close, Restore, Discard };
struct RecoveryChoice { RecoveryAction action=RecoveryAction::Close; int row=-1; };
// Lists artwork and production copies. The caller performs the chosen action.
RecoveryChoice chooseRecovery(QWidget *parent,const QVector<RecoveryEntry> &entries,bool startup,const QString &warning);
bool confirmRecoveryDiscard(QWidget *parent);
void showNoRecovery(QWidget *parent,const QString &directory,const QString &warning);
