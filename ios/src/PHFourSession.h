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
    uint8_t colors;
    uint16_t awakenings[10];
    bool known, selectable;
    float x, y;
} PHFourCandidate;
typedef struct {
    uint8_t colors, colorCount, combo, length, exact;
    uint16_t awakenings[32];
    uint8_t awakeningCount;
    bool known;
} PHFourPreference;
typedef struct {
    PHBattleFrame frame;
    PHFourPage page;
    PHFourWait wait;
    bool valid, stable, interactive, inputQuiet, blocked, timerActive, draftSourceKnown;
    bool eventSourceKnown, hostKnown, modalOwned;
    uint8_t scene, requestedScene, seat, roundIndex;
    uint8_t nativeInputBlocked;
    uint16_t phase, category, dungeon, floor, draftPhase, draftStep, hostFlags, serial;
    int16_t globalOverlay, request;
    uint32_t menu, requestedMenu, variant, modalKind, leader, matchSeed, matchDungeon, implFlags;
    uintptr_t impl, handler, window, data, modal, globalModal, input, floorList;
    uint64_t clock;
    double elapsed, durationLowerBound;
    uint32_t selected[4];
    PHFourCandidate candidates[5];
    PHFourCandidate leaderCard;
    PHFourPreference preference;
} PHFourState;
typedef NS_ENUM(uint8_t, PHFourAction) { PHFourOpen, PHFourFind, PHFourConfirm, PHFourPick };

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
