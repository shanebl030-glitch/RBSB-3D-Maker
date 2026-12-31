#pragma once
#include "production.h"
#include "recovery_store.h"
class QWidget;
void openProductionEditor(QWidget *parent,const NativeProject &source,const ProductionSceneRenderer &renderer,
                          const QString &protectionRoot,const RecoveryEntry *recovered=nullptr);
int productionEditorTest(QWidget *parent,const NativeProject &source,const ProductionSceneRenderer &renderer,const QString &folder);
