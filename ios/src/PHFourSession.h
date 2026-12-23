#pragma once
#import <Foundation/Foundation.h>
#include "PHOrbModel.h"

typedef NS_ENUM(uint8_t, PHFourPage) {
    PHFourOther, PHFourTransition, PHFourLobby, PHFourOverview,
    PHFourQueueConfirm, PHFourMatching, PHFourDraft, PHFourWaiting, PHFourBattle
};
typedef NS_ENUM(uint8_t, PHFourWait) { PHFourWaitNone, PHFourWaitPlayers, PHFourWaitIntro };
typedef struct {
    uint32_t id;
    uint64_t signature;
    uint8_t boardColors, generatedColors, consumedColors, combos, attackColors;
    uint8_t generationSlots[6]; // Type 141/176 target counts before exclusions or locks on the actual board.
    uint16_t timeTenths, cooldown, attackPercent;
    uint32_t healFixed;
    uint16_t healPercent;
    bool known, partial, converts, recoveryCompatible;
} PHFourSkill;
typedef struct {
    uint32_t id;
    uint8_t colors, primaryColor;
    uint16_t awakenings[10];
    PHFourSkill skill;
    bool known, selectable;
    float x, y;
} PHFourCandidate;
typedef struct {
    uint8_t colors, colorCount, combo, length, exact, lengthColors, exactColors, ellColors, crossColors;
    uint8_t requiredColorCounts[64]; // Minimum distinct colours for each original leader clause mask.
    uint16_t awakenings[32];
    uint8_t awakeningCount;
    bool known;
    uint64_t signature;
} PHFourPreference;
typedef struct {
    PHBattleFrame frame;
    PHFourPage page;
    PHFourWait wait;
    // Diagnostic checkpoints only; never grant input or match authority.
    const char *readStage;
    int8_t readIndex;
    bool valid, stable, interactive, inputQuiet, blocked, timerActive, draftSourceKnown;
    bool eventSourceKnown, hostKnown, modalOwned, canRefresh, canStart, readyToStart;
    bool canFinishDraft, canAcceptDraft;
    uint8_t scene, requestedScene, seat, roundIndex;
    uint8_t nativeInputBlocked;
    uint16_t phase, category, dungeon, floor, draftPhase, draftStep, hostFlags, serial;
    int16_t globalOverlay, request;
    uint32_t menu, requestedMenu, variant, modalKind, leader, matchSeed, matchDungeon, implFlags;
    uint32_t offerIndex, participants[4], readyMembers[4][4];
    uint16_t localFlags;
    float refreshX, refreshY, startX, startY;
    uintptr_t impl, handler, window, data, modal, globalModal, input, floorList;
    uint64_t clock;
    double elapsed, durationLowerBound;
    uint32_t selected[4];
    PHFourCandidate candidates[5];
    PHFourCandidate held[4];
    PHFourCandidate leaderCard;
    PHFourPreference preference;
    bool autoConversionPreference; // Session setting for scoring only, never native authority.
    bool autoHealingPreference;
} PHFourState;
typedef NS_ENUM(uint8_t, PHFourAction) { PHFourOpen, PHFourFind, PHFourConfirm, PHFourPick, PHFourRefresh, PHFourStart,
    PHFourFinishDraft, PHFourAcceptDraft };

@protocol PHFourEngine <NSObject>
- (BOOL)read:(PHFourState *)state frame:(PHBattleFrame)frame reason:(NSString **)reason;
- (BOOL)perform:(PHFourAction)action candidate:(NSUInteger)index expected:(const PHFourState *)state reason:(NSString **)reason;
- (BOOL)continueInput:(PHBattleFrame)frame reason:(NSString **)reason;
- (BOOL)finishInput:(NSString **)reason;
- (BOOL)inputStaged;
- (BOOL)inputPending;
- (void)cancelInput;
@end

@protocol PHFourBattleDriver <NSObject>
- (BOOL)stageBusy;
- (BOOL)stageInputFault;
- (BOOL)readFourBattle:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason;
- (BOOL)fourRosterMatches:(const PHFourState *)draft battle:(const PHOrbSnapshot *)state;
- (BOOL)startFourBoard:(const PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason;
- (NSDictionary *)snapshot;
- (void)queueStop:(NSString *)reason;
@optional
// A failed start may wait only if it emitted no action and the same local
// match merely lost its ready window during the paired read.
- (BOOL)fourStartCanWait;
// A valid paired read with too little match time ends all further submissions.
- (BOOL)fourStartLimitedByClock:(double *)remaining fps:(uint8_t *)fps;
- (void)limitFourBoardWaitUntil:(NSTimeInterval)deadline;
- (BOOL)fourSkillRecoveryEnabled;
- (BOOL)fourHPRecoveryEnabled;
// Called before submitting a puzzle. 0: ready, 1: observing one owned skill,
// -1: stop. This method may only be reached by the explicit one-match flow.
- (NSInteger)prepareFourBoard:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason;
- (BOOL)fourPreparingBoard;
// Cancels only an unstarted puzzle (or retires an acknowledged release).
// The outer one-match owner alone may wait for native revival and rebind.
- (BOOL)suspendFourForRevival:(const PHOrbSnapshot *)state;
- (BOOL)fourBoardRecoveryRequested;
// Another native enemy action interrupted an unconsumed review request.
- (BOOL)resumeFourEnemyWait:(const PHOrbSnapshot *)state frame:(PHBattleFrame)frame time:(NSTimeInterval)time;
@end

// An explicit foreground intent, kept only in memory. Never persisted/rearmed.
@interface PHFourSession : NSObject
- (instancetype)initWithEngine:(id<PHFourEngine>)engine battle:(id<PHFourBattleDriver>)battle;
@property(nonatomic, readonly) BOOL active;
@property(nonatomic, readonly) BOOL inputStaged;
- (void)start:(PHBattleFrame)frame time:(NSTimeInterval)time;
- (void)stop:(NSString *)reason;
- (void)beforeFrame:(PHBattleFrame)frame time:(NSTimeInterval)time;
- (void)finishNativeFrame;
- (NSDictionary *)snapshot;
@end
FOUNDATION_EXPORT id<PHFourEngine> PHCreateFourEngine(void);
