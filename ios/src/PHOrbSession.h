#import <Foundation/Foundation.h>
#include "PHOrbModel.h"
#import "PHStageSession.h"
#import "PHFourSession.h"

typedef NS_ENUM(NSInteger, PHOrbSkillResult) {
    PHOrbSkillRejected, PHOrbSkillUnavailable, PHOrbSkillStarted,
    PHOrbSkillWindowClosed, // No native call or selection/charge write has occurred.
    PHOrbSkillAssistFallbackStarted // Clears overcharge; does not fulfill the body rule/group.
};

@protocol PHOrbEngine <NSObject>
- (BOOL)read:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason;
- (BOOL)readAutomation:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason;
// An explicit one-shot UI intent, never a saved setting or automatic mode.
// Revoking it stops holds; only the same owned gesture may still be released.
- (void)armMultiplayerOnce:(BOOL)armed;
// Explicit Auto click authorizes one 8P match; each gesture still needs a
// fresh arm. Nil revokes the match while preserving an owned release.
- (BOOL)armEightPlayerAuto:(const PHOrbSnapshot *)state;
// Runs on the native frame thread, with a fresh single-player/board/context
// check. Unavailable means the game refused this skill, so another rule may run.
- (PHOrbSkillResult)useSkill:(NSUInteger)slot expected:(const PHOrbSnapshot *)expected
    frame:(PHBattleFrame)frame reason:(NSString **)reason;
// Constraints on the game's current choice; never force an uncharged source.
// BodyOrAssist may return AssistFallbackStarted. It starts an assist, not a
// receipt for the requested body rule, its once flag or its rotation group.
- (PHOrbSkillResult)useSkill:(NSUInteger)slot request:(PHOrbSkillRequest)request expected:(const PHOrbSnapshot *)expected
    frame:(PHBattleFrame)frame reason:(NSString **)reason;
// Scoped to one original native drawFrame. Must always pair with finishInput,
// including exceptions. The real manager and its UIKit records are untouched.
- (BOOL)stageCell:(NSUInteger)cell down:(BOOL)down beginning:(BOOL)beginning
    expected:(const PHOrbSnapshot *)expected frame:(PHBattleFrame)frame reason:(NSString **)reason;
- (BOOL)finishInput:(NSString **)reason;
@optional
// Separate capability for a board in the explicitly started 4P match. A null
// arm revokes it; only fully decoded local conversion/HP recovery may start.
// afterSearchFailure is bound to the unchanged board handed back by its owner.
- (BOOL)readFourRecovery:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason;
- (BOOL)armFourRecovery:(const PHOrbSnapshot *)state afterSearchFailure:(BOOL)afterSearchFailure;
- (PHOrbSkillResult)useFourConversion:(NSUInteger)slot expected:(const PHOrbSnapshot *)expected
    frame:(PHBattleFrame)frame diagnostics:(NSDictionary **)diagnostics reason:(NSString **)reason;
- (PHOrbSkillResult)useFourHealing:(NSUInteger)slot expected:(const PHOrbSnapshot *)expected
    frame:(PHBattleFrame)frame diagnostics:(NSDictionary **)diagnostics reason:(NSString **)reason;
// Explicit smart-one-shot evidence only. It never opens a skill window.
- (BOOL)readSmartOnce:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason;
- (PHOrbSkillResult)useSkill:(NSUInteger)slot request:(PHOrbSkillRequest)request expected:(const PHOrbSnapshot *)expected
    frame:(PHBattleFrame)frame bodyChargeDeficit:(NSUInteger *)deficit reason:(NSString **)reason;
// Launch-only solo Auto debugging. Probe uses the same native source and
// condition checks as a cast, with no start or retained charge adjustment.
- (PHOrbSkillResult)soloSkillIgnoringCooldown:(NSUInteger)slot request:(PHOrbSkillRequest)request
    expected:(const PHOrbSnapshot *)expected frame:(PHBattleFrame)frame probe:(BOOL)probe
    diagnostics:(NSDictionary **)diagnostics reason:(NSString **)reason;
// Fresh, read-only binding for an explicitly declared opening body step.
// Returns a nonzero ordinary root skill only at native stage/cache zero, in
// the same single-player actor/window. The caller must still useSkill with
// that exact ID; neither this read nor optional battle diagnostics authorize a cast.
- (BOOL)readOpeningBodySkill:(NSUInteger)slot skill:(uint32_t *)skill
    expected:(const PHOrbSnapshot *)expected frame:(PHBattleFrame)frame reason:(NSString **)reason;
// Native readiness/source validation, without starting a skill. Started means
// ready here; unavailable is definite, rejected is unknown and must stop.
- (PHOrbSkillResult)fixedSkillReadiness:(NSUInteger)slot request:(PHOrbSkillRequest)request
    expected:(const PHOrbSnapshot *)expected frame:(PHBattleFrame)frame reason:(NSString **)reason;
// Lets the gesture enter this one spinner cell for a fishing route; -1 closes it.
- (void)allowSpinnerEntry:(NSInteger)cell;
// Bind the exact donor for a single solo exit attempt, including retries.
// Zero also revokes any stationary hold pending its first native tick.
- (void)allowHazardReturn:(uintptr_t)token;
// Observe an already-started 8P match while paused. This does not arm skills
// or input; it can retain a native receipt that completes after Stop.
- (BOOL)readEightProgress:(PHOrbSnapshot *)state expected:(const PHOrbSnapshot *)expected
    frame:(PHBattleFrame)frame reason:(NSString **)reason;
// Fresh action-specific capture, including during the same owned drag.
// An enabled policy requires this method; the optional observation is not used.
- (BOOL)readAssistRecovery:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason;
- (BOOL)readEnemyTurnBound:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame;
- (BOOL)readUnmatchableRecovery:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason;
// Required by single-player continuous enemy countermeasures, never borrowed
// from observeEnemyActions or the optional battle observation cache.
- (BOOL)readEnemyCombo:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason;
- (BOOL)readEnemyCombo:(PHOrbSnapshot *)state avoidingAttributeColors:(uint8_t)colors frame:(PHBattleFrame)frame reason:(NSString **)reason;
// Required by a full fixed-team plan. Fresh protected facts only, including
// during the current owned drag; optional observations grant no authority.
- (BOOL)readFixedPlan:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason;
// Stage one native enemy-target tap for the original drawFrame. Success is
// staging, not a target receipt; confirm the fresh selected slot next frame.
// Always pair with finishInput, just like a staged orb input.
- (BOOL)stageFixedPlanTarget:(NSUInteger)slot expected:(const PHOrbSnapshot *)expected
    frame:(PHBattleFrame)frame reason:(NSString **)reason;
// Enrich a stable snapshot with read-only diagnostics. Failure is optional
// data unavailability, never a new automation or gesture blocker.
- (void)observeBattle:(PHOrbSnapshot *)state;
// Bounded action definitions and current AI state, never next-turn authority.
// Stored outside PHOrbSnapshot so normal planning/input copies remain small.
- (NSDictionary *)observeEnemyActions:(const PHOrbSnapshot *)state;
- (NSDictionary *)observeDungeon:(const PHOrbSnapshot *)state waveIndex:(NSUInteger)index;
@end

@interface PHOrbSession : NSObject <PHStageBattleDriver, PHFourBattleDriver>
- (instancetype)initWithEngine:(id<PHOrbEngine>)engine;
// Temporary device comparison. Zero returns to automatic worker selection.
- (BOOL)configureSolverThreads:(NSNumber *)threads;
// Local switch, independent of the selected strategy and stored settings.
- (BOOL)configureIgnoreSkillCooldown:(NSNumber *)enabled;
// Publish only a successfully saved setting. A change invalidates old previews;
// an in-flight native gesture retains its captured options until it finishes.
- (BOOL)configureQuality:(NSString *)quality;
- (BOOL)configureSettings:(NSDictionary *)settings;
- (BOOL)configureProfiles:(NSDictionary *)library;
// Opening the orb UI requests bounded readiness reads only. This does not
// queue a solve, collect battle reports, arm a gesture or start Auto.
- (void)monitorReadiness;
// Stop UI-only readiness reads. A configured 8P auto-start keeps its own
// readiness monitoring after the Orb panel closes.
- (void)stopReadinessMonitoring;
- (void)queueRead;
// Enables only read-only recording; does not solve, cast skills, or drag.
- (void)queueDungeonCapture;
// Retained loaded floors and actual observations, without account identifiers.
- (NSDictionary *)dungeonReport;
// Explicit one-click read/solve/execute, without continuous skill rules.
// Multiplayer binds immediately to the current eligible local operation window.
- (void)queueOnce;
- (void)queueAutomatic;
- (void)queueExecute:(NSUInteger)generation;
- (void)queueStop:(NSString *)reason;
- (void)stopByUser;
// Interrupt pending work without replacing an already recorded stop/failure.
- (void)stopForLifecycle:(NSString *)reason;
- (void)beforeFrame:(PHBattleFrame)frame time:(NSTimeInterval)time;
- (void)finishNativeFrame;
- (void)afterFrame:(PHBattleFrame)frame time:(NSTimeInterval)time;
- (NSDictionary *)snapshot;
@end

FOUNDATION_EXPORT id<PHOrbEngine> PHCreateOrbEngine(void);
