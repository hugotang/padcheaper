#pragma once
#import <Foundation/Foundation.h>
#include "PHOrbModel.h"
#import "PHBattleSession.h"

enum { PHStageMaxFloors = 256, PHStageMaxDungeons = 1024 };
enum { PHStageMaxDrops = 32 };
typedef struct {
    uint32_t instance;
    uint16_t catalog;
    uint8_t flags;
    bool locked;
} PHStageDrop;
typedef struct {
    bool known, openReady, dialog;
    uint16_t count, serial;
    uint32_t eligible, selected, sold;
    uint32_t keptEvolution, keptStackable;
    PHStageDrop drops[PHStageMaxDrops];
} PHStageSale;
typedef struct {
    bool known, rankSkipVisible, rankSkipDone;
    bool revealReady, revealStarted, detailReady;
    uint16_t returnPhase, dropCount, dropIndex, catalog;
    uint32_t instance;
    uintptr_t actor;
    uint8_t detailPhase;
    bool revealHoldReady;
} PHStagePresentation;
typedef struct {
    uint16_t id, action;
    bool cleared, available, playable;
    int32_t stamina;
    // Optional UTF-8 label for the Special picker; never grants input authority.
    char name[128];
} PHStageFloor;
typedef struct {
    uint16_t id, action, unclearedFloors;
    bool eligible;
} PHStageDungeon;
typedef struct {
    PHBattleFrame frame;
    bool valid, stable, interactive, blocked, inputQuiet, floorsKnown;
    uint8_t scene, requestedScene;
    uintptr_t impl, window, handler;
    uint32_t menu, requestedMenu;
    uint16_t phase, result, category, dungeon, floor, deck, stamina, maxStamina, floorCount;
    uint16_t plannedEntryMode, entrySource;
    uint16_t resultDungeon, resultFloor;
    uint8_t resultEntryHash[32];
    uint32_t helper, selectedHelperPlayer, selectedHelper;
    int32_t entryStamina;
    uint8_t deckBytes[96];
    PHStageFloor floors[PHStageMaxFloors];
    bool dungeonsKnown;
    uint16_t dungeonCount, listFilter;
    PHStageDungeon dungeons[PHStageMaxDungeons];
    // Battle-scene acknowledgements use their own entry and page identity;
    // menu phase81 is not active while Dungeon Clear still shows TIPS.
    PHBattleIdentity battleIdentity;
    uint32_t battlePhase;
    uint16_t clearWindowSerial;
    uint8_t battleResult;
    bool battleKnown, clearTips;
    PHStageSale sale;
    PHStagePresentation presentation;
    bool stageRouteKnown;
    uint16_t stageGroup, stageIndex;
} PHStageState;
typedef NS_ENUM(NSInteger, PHStageAction) {
    PHStageSelectFloor, PHStageSelectHelper, PHStageEnter, PHStageResult,
    PHStageSelectDungeon, PHStageReturnDungeons, PHStageClearTips,
    PHStageSaleOpen, PHStageSaleSelect, PHStageSaleConfirm,
    PHStageRankSkip, PHStageMonsterReveal, PHStageMonsterDismiss,
    PHStageRewardHold, PHStageMonsterHold, PHStageSelectChosenFloor,
    PHStageRepeatFloor, PHStageRepeatDungeon
};
typedef NS_ENUM(NSInteger, PHStageActionResult) {
    PHStageActionRejected, PHStageActionDeferred, PHStageActionSent
};

@protocol PHStageEngine <NSObject>
- (BOOL)read:(PHStageState *)state frame:(PHBattleFrame)frame reason:(NSString **)reason;
// Opt-in sale basket capture. Ordinary progression never scans BOX for sale.
- (BOOL)readSale:(PHStageState *)state reason:(NSString **)reason;
// A Sent result is one input lease, not a receipt. Hold actions are bounded to
// one counting subpage or acquisition actor; other actions are taps. Deferred
// may scroll the existing native list; neither result authorizes resending an entry tap.
- (PHStageActionResult)perform:(PHStageAction)action floor:(uint16_t)floor
    expected:(const PHStageState *)state reason:(NSString **)reason;
// Check real user input every frame, including frames between observations;
// continue or release a pending lease only into its still-bound page/actor.
- (BOOL)continueInput:(PHBattleFrame)frame reason:(NSString **)reason;
- (BOOL)finishInput:(NSString **)reason;
- (BOOL)inputStaged;
- (void)cancelInput;
@end

// Small injectable boundary: the outer run never casts or solves itself.
@protocol PHStageBattleDriver <NSObject>
- (BOOL)stageBusy;
- (BOOL)stageAutomatic;
- (BOOL)stageInputFault;
- (NSString *)stageStopReasonForEntry:(const PHBattleIdentity *)entry;
- (BOOL)readStageBattle:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason;
- (BOOL)startStageBattle:(const PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason;
- (BOOL)startStageBattle:(const PHOrbSnapshot *)state frame:(PHBattleFrame)frame
    selectedProfile:(NSDictionary *)profile reason:(NSString **)reason;
- (BOOL)startStageBattle:(const PHOrbSnapshot *)state frame:(PHBattleFrame)frame
    profile:(NSDictionary *)profile skillsOnly:(BOOL)skillsOnly reason:(NSString **)reason;
- (BOOL)canResumeStageBattle:(const PHOrbSnapshot *)state frame:(PHBattleFrame)frame
    profile:(NSDictionary *)profile skillsOnly:(BOOL)skillsOnly reason:(NSString **)reason;
- (BOOL)resumeStageBattle:(const PHOrbSnapshot *)state frame:(PHBattleFrame)frame
    profile:(NSDictionary *)profile skillsOnly:(BOOL)skillsOnly reason:(NSString **)reason;
- (void)queueStop:(NSString *)reason;
@end

@interface PHStageSession : NSObject
- (instancetype)initWithEngine:(id<PHStageEngine>)engine battle:(id<PHStageBattleDriver>)battle
    teams:(id<PHBattleEntryTeamDriver>)teams;
@property(nonatomic, readonly) BOOL active;
@property(nonatomic, readonly) BOOL inputStaged;
- (void)configure:(NSDictionary *)config;
- (void)start:(PHBattleFrame)frame time:(NSTimeInterval)time;
// A panel choice is bound to a freshly observed Special subfloor list. nil
// retains the ordinary first-uncleared behavior; choices are never persisted.
// mode=repeat requires an explicit floor and a finite repeatCount (1..100).
- (void)start:(PHBattleFrame)frame time:(NSTimeInterval)time selection:(NSDictionary *)selection;
// Explicit Auto/Start only. YES means a stopped battle request was handled,
// including a refusal; callers must not fall through to a different strategy.
- (BOOL)resume:(PHBattleFrame)frame time:(NSTimeInterval)time;
- (void)stop:(NSString *)reason;
- (void)beforeFrame:(PHBattleFrame)frame time:(NSTimeInterval)time;
- (void)finishNativeFrame;
// Read-only, uncached inspection for the progression panel. Never prepares a
// team, captures a sale basket, sends input or changes the current run.
- (NSDictionary *)preview:(PHBattleFrame)frame;
- (NSDictionary *)preview:(PHBattleFrame)frame selection:(NSDictionary *)selection;
- (NSDictionary *)snapshot;
@end

FOUNDATION_EXPORT id<PHStageEngine> PHCreateStageEngine(void);
