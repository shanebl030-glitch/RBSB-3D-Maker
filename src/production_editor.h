#pragma once
#include "production.h"
#include "recovery_store.h"
class QDialog;
class QWidget;
struct LessonSurface;
void openProductionEditor(QWidget *parent,const NativeProject &source,const ProductionSceneRenderer &renderer,
                          const QString &protectionRoot,const RecoveryEntry *recovered=nullptr,const QString &graphics={},
                          // Opens the Learning Centre; and in the practice window, where a lesson takes over.
                          const std::function<void(QWidget*)> &learn={},const std::function<void(const LessonSurface&)> &lesson={});
int productionEditorTest(QWidget *parent,const NativeProject &source,const ProductionSceneRenderer &renderer,const QString &folder);
