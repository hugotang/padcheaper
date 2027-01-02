#import <Foundation/Foundation.h>
#include "PHOrbModel.h"

FOUNDATION_EXPORT NSArray<NSNumber *> *PHOrbSolverThreadChoices(void);
FOUNDATION_EXPORT NSArray<NSString *> *PHOrbGoalKinds(void);
FOUNDATION_EXPORT NSString *PHOrbGoalTitle(NSString *kind);
FOUNDATION_EXPORT NSString *PHOrbColorTitle(NSUInteger mask);
FOUNDATION_EXPORT BOOL PHOrbReadGoals(id value, PHOrbGoalSet *goals);
FOUNDATION_EXPORT NSArray<NSDictionary *> *PHOrbGoalsJSON(const PHOrbGoalSet *goals);
FOUNDATION_EXPORT NSString *PHOrbGoalDescription(NSDictionary *goal);
FOUNDATION_EXPORT NSString *PHOrbGoalDescriptionForScope(NSDictionary *goal, BOOL cascadeShapes);
FOUNDATION_EXPORT NSDictionary *PHOrbClosestFailedAttempt(NSArray<NSDictionary *> *attempts, NSArray *baseGoals);
FOUNDATION_EXPORT NSString *PHOrbGoalsDescription(NSArray *goals);
FOUNDATION_EXPORT NSDictionary *PHOrbDefaultRecovery(void);
FOUNDATION_EXPORT BOOL PHOrbRecoveryValid(id settings);
FOUNDATION_EXPORT NSString *PHOrbRecoveryDescription(NSDictionary *settings);
// Adds a conditional heart goal for Auto or an explicitly selected smart
// one-shot. Strict previews retain base goals without acquiring HP reads.
// Base goals are retained for later editing; no healing is simulated here.
FOUNDATION_EXPORT NSDictionary *PHOrbPlanWithRecovery(NSDictionary *plan, NSDictionary *settings,
                                                      const PHOrbSnapshot *state, BOOL automatic);
// Session assembles the conditional goal before Combo proof, then checks
// supply under the final column rules before allocating assist L providers.
FOUNDATION_EXPORT NSDictionary *PHOrbPlanForRecoveryTurn(NSDictionary *plan, NSDictionary *settings,
    const PHOrbSnapshot *state, BOOL automatic);
FOUNDATION_EXPORT NSDictionary *PHOrbPlanWithRecoveryInventory(NSDictionary *plan,
    const PHOrbSnapshot *state, unsigned heartTakeLimit);
FOUNDATION_EXPORT NSDictionary *PHOrbPlanWithHealingPreference(NSDictionary *plan,
    const PHOrbSnapshot *state, BOOL enabled);
FOUNDATION_EXPORT NSDictionary *PHOrbPlanForTeamTurn(NSDictionary *plan, const PHOrbSnapshot *state, BOOL recovery);
FOUNDATION_EXPORT NSDictionary *PHOrbPlanForSkillCooldown(NSDictionary *plan, const PHOrbSnapshot *state);
FOUNDATION_EXPORT unsigned PHOrbEligibleUnmatchableRecoveryColors(const PHOrbSnapshot *state);
FOUNDATION_EXPORT NSDictionary *PHOrbPlanForUnmatchableTurn(NSDictionary *plan, const PHOrbSnapshot *state, unsigned colors);
// Shared solo recovery turn. A complete current leader proof permits reducing
// ordinary output goals; fixed plans mark assistRecoveryKeepGoals. HP healing
// also applies without a leader proof. Call before enemy/total Combo planning.
FOUNDATION_EXPORT NSDictionary *PHOrbPlanForAssistRecoveryTurn(NSDictionary *plan,
    const PHOrbSnapshot *state);
// Preserve all base/heart goals. Prefer full first-wave L recovery, keeping
// a verified end-of-turn decrement as a fallback within the same search.
FOUNDATION_EXPORT NSDictionary *PHOrbPlanWithAssistRecovery(NSDictionary *plan, BOOL enabled,
    const PHOrbSnapshot *state, BOOL automatic);
FOUNDATION_EXPORT NSMutableDictionary *PHOrbAssistRecoveryChoice(const PHOrbGoalSet *goals,
    const PHOrbSharedL *shared, const PHOrbAssistRecoveryState *recovery, unsigned predictedTurns, unsigned providers);
FOUNDATION_EXPORT NSDictionary *PHOrbPlanWithEnemyCombo(NSDictionary *plan,
    const PHOrbSnapshot *state, BOOL automatic);
// Caller limits the opt-out to ordinary single-player Auto; saved goals stay intact.
FOUNDATION_EXPORT NSDictionary *PHOrbPlanIgnoringEnemyCombo(NSDictionary *plan);
// Explicit total threshold, including only currently proven bonuses/debits.
// Independent of the enemy-absorption opt-out; saved actual-Combo goals remain.
FOUNDATION_EXPORT NSDictionary *PHOrbPlanWithTotalCombo(NSDictionary *plan,
    const PHOrbSnapshot *state, NSUInteger minimum);
// Board objectives only, never a claim that the complete leader skill fired.
FOUNDATION_EXPORT NSDictionary *PHOrbPlanForLeaders(const PHOrbSnapshot *state);
FOUNDATION_EXPORT NSDictionary *PHOrbPlanForLeaderCatalog(const PHOrbSnapshot *state, NSDictionary *catalog);
