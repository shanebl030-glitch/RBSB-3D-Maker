#pragma once
#include "production.h"
class QWidget;
void openProductionEditor(QWidget *parent,const NativeProject &source,const ProductionSceneRenderer &renderer);
int productionEditorTest(QWidget *parent,const NativeProject &source,const ProductionSceneRenderer &renderer,const QString &folder);
