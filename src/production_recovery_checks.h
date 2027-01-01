#pragma once
#include <QString>
#include <functional>

// Interface checks for Production Studio protection. They drive the real
// windows and buttons; the callbacks open them as the main window does.
struct ProductionRecoveryHooks {
    QString root;
    std::function<void()> openStudio;
    std::function<void(bool startup)> showRecovery;
};
bool checkProductionRecovery(const ProductionRecoveryHooks &hooks,const QString &folder);
bool checkLargeProductionRecovery(const ProductionRecoveryHooks &hooks,const QString &folder);
bool checkProductionSpeed(const ProductionRecoveryHooks &hooks,const QString &folder);
// Every overlap of a background save with editing, other saves, recovery
// copies, closing and failures.
bool checkProductionSaving(const ProductionRecoveryHooks &hooks,const QString &folder);
// The memory limit of Undo and Redo, with small images and a small limit, then
// with full-size images and the real limit.
bool checkProductionHistory(const ProductionRecoveryHooks &hooks,const QString &folder);
// The Production Studio window: every function by mouse and keyboard, the
// position while editing, scene pictures and the layout.
bool checkStudioWorkspace(const ProductionRecoveryHooks &hooks,const QString &folder);
// Commands started while a production plays: each must concern the layer or
// scene it was started for, however the playback goes on.
bool checkStudioPlaybackCommands(const ProductionRecoveryHooks &hooks,const QString &folder);
// The Keyframes panel: every action by mouse and keyboard, the same result as
// the Timeline window, Undo, the largest animation and the layout. The second
// covers transitions, playback and changes behind a window or a drag.
bool checkStudioKeyframes(const ProductionRecoveryHooks &hooks,const QString &folder);
bool checkStudioKeyframesMoving(const ProductionRecoveryHooks &hooks,const QString &folder);
bool runInterruptedSave(const ProductionRecoveryHooks &hooks,const QString &folder);
bool checkAfterInterruptedSave(const ProductionRecoveryHooks &hooks,const QString &folder);
// The fixture edits, waits for an automatic copy, writes `ready` and then
// stays open until it is killed. The second check recovers that work.
bool runProductionCrashFixture(const ProductionRecoveryHooks &hooks,const QString &ready);
bool checkProductionAfterCrash(const ProductionRecoveryHooks &hooks,const QString &folder);
// Saving and copying while the protection folder cannot take more data.
bool checkProductionDiskFull(const ProductionRecoveryHooks &hooks,const QString &project);
