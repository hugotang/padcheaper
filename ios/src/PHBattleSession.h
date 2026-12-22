#import <Foundation/Foundation.h>
#include "PHBattleModel.h"

@protocol PHBattleEngine <NSObject>
- (BOOL)readState:(PHBattleState *)state frame:(PHBattleFrame)frame reason:(NSString **)reason;
- (BOOL)validateTarget:(uint16_t)target state:(const PHBattleState *)state reason:(NSString **)reason;
- (BOOL)validateLoadout:(const PHBattleLoadout *)loadout state:(const PHBattleState *)state reason:(NSString **)reason;
- (PHBattleMutationResult)applyLoadout:(const PHBattleLoadout *)loadout state:(const PHBattleState *)expected
    slot:(NSUInteger)slot member:(PHBattleMember *)member reason:(NSString **)reason;
- (PHBattleMutationResult)restoreLoadout:(const PHBattleMember *)original state:(const PHBattleState *)expected
    slot:(NSUInteger)slot reason:(NSString **)reason;
// A fresh single-player wave-zero intro permits one synchronous team
// transaction, native SB calculation and current HP initialization.
- (PHBattleMutationResult)applyEntryLoadouts:(const PHBattleLoadout *)loadouts mask:(uint8_t)mask
    state:(const PHBattleState *)expected members:(PHBattleMember *)members initialBoost:(uint16_t *)boost
    reason:(NSString **)reason;
// Retained for callers of the older engine API; always rejects without writes.
- (PHBattleMutationResult)rebindEntryMembers:(uint8_t)mask state:(const PHBattleState *)expected
    members:(PHBattleMember *)members reason:(NSString **)reason;
// The engine rechecks live identity, source, form, phase, fingerprints and
// consistency immediately before any mutation, and owns immediate rollback.
- (PHBattleMutationResult)changeState:(const PHBattleState *)expected slot:(NSUInteger)slot
    form:(uint16_t)form catalog:(uint32_t)catalog presentation:(const PHBattleMember *)presentation
    reason:(NSString **)reason;
@end

typedef NS_ENUM(NSInteger, PHBattleEntryTeamStatus) {
    PHBattleEntryTeamWaiting, PHBattleEntryTeamReady, PHBattleEntryTeamRejected
};

// Entry coordinator bridge. Stage preparation changes only the in-memory
// recipe for one named entry; the existing native transaction owns writes.
@protocol PHBattleEntryTeamDriver <NSObject>
- (BOOL)canPrepareStageLoadouts:(const PHBattleLoadout *)loadouts mask:(uint8_t)mask
    entryMode:(uint16_t)mode frame:(PHBattleFrame)frame reason:(NSString **)reason;
- (BOOL)prepareStageLoadouts:(const PHBattleLoadout *)loadouts mask:(uint8_t)mask
    dungeon:(uint16_t)dungeon floor:(uint16_t)floor entryMode:(uint16_t)mode frame:(PHBattleFrame)frame reason:(NSString **)reason;
- (void)clearStageLoadouts:(BOOL)pendingEntry;
- (BOOL)canUseAutomaticLoadouts:(const PHBattleLoadout *)loadouts mask:(uint8_t)mask
    frame:(PHBattleFrame)frame reason:(NSString **)reason;
- (PHBattleEntryTeamStatus)entryTeamStatus:(const PHBattleLoadout *)loadouts mask:(uint8_t)mask
    identity:(const PHBattleIdentity *)identity reason:(NSString **)reason;
@end

@interface PHBattleSession : NSObject <PHBattleEntryTeamDriver>
- (instancetype)initWithEngine:(id<PHBattleEngine>)engine;
// Only called by the verified game's drawFrame on the main thread.
- (void)onFrame:(PHBattleFrame)frame atTime:(NSTimeInterval)time;
// UI actions only enqueue work. No engine calls or native writes occur here.
- (void)queueApplySlot:(NSUInteger)slot targetText:(NSString *)text;
- (void)queueLoadouts:(const PHBattleLoadout *)loadouts mask:(uint8_t)mask;
- (void)configureAutomaticLoadouts:(const PHBattleLoadout *)loadouts mask:(uint8_t)mask;
- (void)queueRestoreSlot:(NSUInteger)slot;
- (void)queueRestore;
- (NSDictionary *)snapshot;
@end

FOUNDATION_EXPORT id<PHBattleEngine> PHCreateBattleEngine(void);
FOUNDATION_EXPORT NSDictionary * _Nullable PHReadNativeCatalogDelta(
    const uint8_t * _Nullable bundledMask,
    size_t bundledMaskBytes,
    NSArray<NSNumber *> * _Nullable refreshNumbers);
