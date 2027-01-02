#import "PHOrbSession.h"
#import <CoreFoundation/CoreFoundation.h>
#include "PHFourPolicy.h"
#include "PHOrbFourRecovery.h"
#import "PHOrbPlanning.h"
#import "PHOrbRules.h"
#import "PHOrbProfiles.h"
#import "PHOrbEight.h"
#import "PHOrbSkillWindow.h"
#import "PHStageTeams.h"
#include "PHOrbSolver.h"
#include "PHOrbPhaseDiagnostics.h"
#ifdef PH_ORB_RUST_SHADOW
#include "PHOrbRustSimulation.h"
#endif
#include "PHOrbMultiFishing.h"
#include "PHOrbFishingTiming.h"
#include "PHOrbMonochromeTemplate.h"
#include "PHOrbSearchAttempt.h"
#include "PHOrbAttackQuality.h"
#include "PHOrbSessionState.h"
#include "PHTargetGenerated.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <iterator>
#include <memory>
#include <vector>
#import "PHOrbDungeonReport.h"
#include <chrono>

namespace {
void SetFourPuzzlePriorities(NSMutableDictionary *plan,const PHOrbActivityObjective &activity) {
    NSMutableArray *order=[@[@"release-hazards",@"all-required-goals",@"avoid-extra-damage"] mutableCopy];
    NSMutableString *reason=[@"保留本層必要條件" mutableCopy];
    if (activity.preferHeartFour || activity.preferHeartThree) {
        [order addObject:activity.preferHeartFour ? @"first-wave-heart-four" : @"first-wave-heart-three"];
        [reason appendString:activity.preferHeartFour ? @"，低血量優先首消四心" : @"，低血量優先首消盤上三心"];
    }
    if (activity.preferHeartRecovery) {
        [order addObject:@"first-wave-heart-recovery"];
        [reason appendString:@"，低血量優先首消心珠群與 Combo 的相對回復量"];
    }
    if (activity.preferLongMatchAttack) {
        [order addObjectsFromArray:@[@"long-match-attack-quality",@"first-wave-combo"]];
        [reason appendString:@"，再比較長連珠隊員輸出與額外首消 Combo"];
    } else {
        [order addObjectsFromArray:@[@"first-wave-combo",@"optional-attack-quality"]];
        [reason appendString:@"，再比較首消 Combo 與隊員輸出"];
    }
    [order addObject:@"route"];
    [reason appendString:@"。關卡特殊得分尚未估算。"];
    plan[@"goalPriorityOrder"]=[order copy];
    plan[@"teamTurnReason"]=[reason copy];
}
using PHOrbTiming::StepSeconds;
using PHOrbTiming::StepDuration;
using PHOrbTiming::TimeMargin;
using PHOrbTiming::ArmDelay;
using PHOrbTiming::MultiplayerSearchRoom;
constexpr double PreviewLifetime = 45, ExecutionLimit = 4;
constexpr double AutomationSettle = 0.20, SkillTimeout = 30, TurnTimeout = 90;
constexpr double SkillWindowTimeout = 3;
bool ResolvingOrbs(uint32_t phase) { return phase >= 3 && phase <= 6; }
NSString *BattleEndMessage(const PHOrbSnapshot &state) {
    return state.phase >= 28 && state.phase <= 31 ? @"Dungeon Clear，Auto 已停止" : @"本場已進入結算，Auto 已停止";
}
bool AcceptedSkillTiming(NSArray *rules) {
    for (NSDictionary *rule in rules) if ([rule[@"enabled"] boolValue] && [rule[@"intervalMode"] isEqual:@"accepted"]) return true;
    return false;
}
bool SkillBoolean(id value) {
    return [value isKindOfClass:NSNumber.class] && CFGetTypeID((__bridge CFTypeRef)value) == CFBooleanGetTypeID();
}
bool CleanCooldownRefusal(PHOrbSkillResult result, NSDictionary *debug) {
    if (result == PHOrbSkillStarted || result == PHOrbSkillAssistFallbackStarted) return false;
    NSNumber *started = debug[@"nativeStartCalled"], *charge = debug[@"restored"], *selection = debug[@"selectionRestored"];
    return SkillBoolean(started) && !started.boolValue && SkillBoolean(charge) && charge.boolValue &&
        SkillBoolean(selection) && selection.boolValue;
}
NSDictionary *SkillTimingProfile(NSDictionary *profile) {
    if (!profile.count) return @{};
    return @{@"id":profile[@"id"], @"team":profile[@"team"], @"dungeon":profile[@"dungeon"], @"floor":profile[@"floor"],
        @"formation":profile[@"formation"] ?: @{}, @"opening":profile[@"opening"] ?: @[]};
}
bool PersistentSkillWindow(const PHOrbAutomationState &state) {
    return (state.windowBlocksKnown && (state.windowBlocks & PHOrbSkillWindowPersistent)) ||
        (state.playerEffects & PHOrbPlayerSkillSeal);
}
bool SamePosition(const PHOrbSnapshot &a, const PHOrbSnapshot &b) {
    return PHOrbSameTurn(&a, &b) && PHOrbSameLeaders(&a, &b) && a.moves == b.moves && PHOrbSamePlanBoard(&a.board, &b.board);
}
// Fishing takes one colour out of a spinner cell mid-gesture (see PHOrbRoute).
// Spinners keep cycling during a drag, so the step into the cell waits until
// that colour shows with frames left. The orb is already moving by then, so the
// legacy single-take route reserves a full cycle. An explicit route may use
// its donor order, never the preview's spinner phase.
constexpr unsigned FishMinCountdown = PHOrbFishingMinimumCountdown, FishMinPeriod = 10;
double FishWaitSeconds(const PHOrbSnapshot &state) {
    return state.fps >= 15 && state.fps <= 120 ?
        double(PHOrbSpinnerVariants(&state.board)) * state.spinnerPeriodFrames / state.fps : 30;
}
PHOrbTimedFishingTiming MultiFishingTiming(const PHOrbSnapshot &state);
PHOrbTimedFishingReservation RouteFishingReservation(const PHOrbSnapshot &state, const PHOrbRoute &route) {
    if (route.hazardTakeColors[0])
        return PHOrbHazardFishingReservation(state.board.spinnerColors,route,MultiFishingTiming(state));
    return PHOrbFishingRouteReservation(state.board.spinnerColors,route.count - 1,
        route.fishingExchanges,route.fishingExchangeCount,MultiFishingTiming(state));
}
double RouteFishingWaitSeconds(const PHOrbSnapshot &state, const PHOrbRoute &route) {
    if (!route.fishing) return 0;
    if (!route.fishingExchangeCount) return FishWaitSeconds(state);
    const auto reserved = RouteFishingReservation(state,route);
    return reserved.valid && state.fps ? double(reserved.takeWaitFrames) / state.fps : 0;
}
double TimeAvailable(const PHOrbSnapshot &state) {
    const double move = state.fps ? double(PHOrbAvailableMoveFrames(&state)) / state.fps : 0;
    if (PHBattleIsSinglePlayer(state.identity.entryMode, state.identity.multiplayer)) return move;
    if (state.multiplayer.kind == PHOrbMultiplayerThreeSolo)
        return PHOrbMultiplayerWindow(&state) ? move : 0;
    return PHOrbMultiplayerWindow(&state) ? std::min(move, state.multiplayer.remainingSeconds) : 0;
}
double RouteExecutionLimit(const PHOrbSnapshot &state, const PHOrbRoute &route, unsigned fixedMS = 0) {
    const double settle = route.fishingExchangeCount && state.fps ?
        (route.fishingExchangeCount + 1) * std::max(2.0,std::ceil(0.20 * state.fps)) / state.fps : 0;
    const double limit = ExecutionLimit + RouteFishingWaitSeconds(state,route) + settle;
    return fixedMS ? std::min(limit,double(fixedMS) / 1000) : limit;
}
PHOrbTimedFishingTiming MultiFishingTiming(const PHOrbSnapshot &state) {
    PHOrbTimedFishingTiming timing;
    // Online co-op uses both move and local-turn clocks, including holds.
    // Native continuation retains only the move timer after peer-clock retirement.
    timing.remainingFrames = PHOrbAvailableMoveFrames(&state);
    if (!PHBattleIsSinglePlayer(state.identity.entryMode,state.identity.multiplayer)) {
        if (!PHOrbMultiplayerWindow(&state)) timing.remainingFrames = 0;
        else if (state.multiplayer.kind != PHOrbMultiplayerThreeSolo) timing.remainingFrames = std::min(timing.remainingFrames,
            unsigned(std::floor(state.multiplayer.remainingSeconds * state.fps)));
    }
    timing.framesPerMove = unsigned(std::ceil(StepSeconds * state.fps));
    // Wait for a displaced token to settle before applying the color bound.
    timing.settleFramesPerWait = std::max(2u,unsigned(std::ceil(0.20 * state.fps)));
    timing.inputAndCaptureFrames = std::max(2u,unsigned(std::ceil(TimeMargin * state.fps)));
    timing.spinnerPeriodFrames = state.spinnerPeriodFrames;
    timing.minimumTakeCountdown = FishMinCountdown;
    timing.allowDonorWindow = state.multiplayer.kind == PHOrbMultiplayerNone &&
        PHBattleIsSinglePlayer(state.identity.entryMode,state.identity.multiplayer);
    return timing;
}
PHOrbMasterTiming MasterTimingForState(const PHOrbSnapshot &state) {
    PHOrbMasterTiming result{};
    const auto &clock=state.masterClock;
    if (!clock.known || clock.finalized || state.fps<15 || state.fps>120) return result;
    result.known=true; result.limitFrames=clock.limitFrames; result.elapsedFrames=clock.elapsedFrames;
    result.framesPerMove=uint16_t(std::ceil(StepSeconds*state.fps));
    result.releaseFrames=uint16_t(std::ceil(TimeMargin*state.fps));
    result.settleFrames=uint16_t(std::max(2.0,std::ceil(.20*state.fps)));
    if (state.spinnerCountdownKnown && state.spinnerPeriodFrames>=FishMinPeriod &&
        state.spinnerCountdown<=state.spinnerPeriodFrames) {
        const unsigned single=PHOrbSpinnerVariants(&state.board)*unsigned(state.spinnerPeriodFrames);
        const unsigned multi=PHOrbFishingWaitUpperFrames(state.board.spinnerColors,MultiFishingTiming(state));
        if (single<=UINT16_MAX) result.singleWaitFrames=uint16_t(single);
        if (multi<=UINT16_MAX) result.multiWaitFrames=uint16_t(multi);
    }
    return result;
}
NSString *FishingSourceEligibilityReason(const PHOrbSnapshot &state, bool boundManualOnce, bool automatic) {
    if (state.multiplayerDisabled || !state.present || !state.valid) return @"state-unavailable";
    if (!PHBattleIsSinglePlayer(state.identity.entryMode,state.identity.multiplayer)) {
        const bool continuation = state.multiplayer.kind == PHOrbMultiplayerThreeSolo;
        if (state.multiplayer.kind != PHOrbMultiplayerThree && !continuation) return @"mode-not-supported";
        if (automatic || !boundManualOnce) return continuation ? @"continuation-manual-once-required" :
            @"three-player-manual-once-required";
        // Selector 2 retires the peer decision clock. Its existing native
        // continuation window and move timer still gate this fresh once.
        if (!PHOrbMultiplayerWindow(&state)) return @"local-window-closed";
    }
    if (!PHOrbBoardValid(&state.board)) return @"invalid-board";
    if (PHOrbSpinnerVariants(&state.board) < 2) return @"no-cycling-spinner";
    if (state.board.spinnerColors & ~63u) return @"unsupported-color-table";
    if (!state.spinnerCountdownKnown || state.spinnerCountdown > state.spinnerPeriodFrames ||
        state.spinnerPeriodFrames < FishMinPeriod || state.fps < 15 || state.fps > 120) return @"timing-unavailable";
    if (!state.orbMotionKnown) return @"motion-unavailable";
    return @"eligible";
}
NSString *FishingEligibilityReason(const PHOrbSnapshot &state, bool boundManualOnce, bool automatic, unsigned requiredTakes = 0) {
    NSString *reason = FishingSourceEligibilityReason(state,boundManualOnce,automatic);
    if (![reason isEqual:@"eligible"]) return reason;
    // The explicit exchange list uses a bounded wait plus settling even for
    // one take. The original single-entry route reserves a whole cycle.
    if (requiredTakes) {
        if (requiredTakes > PHOrbMultiFishingMaxExchanges) return @"exchange-limit";
        if (requiredTakes > PHOrbFishingExchangeLimit(state.board.spinnerColors,MultiFishingTiming(state),PHOrbMaxSteps))
            return @"insufficient-time";
    } else if (TimeAvailable(state) <= FishWaitSeconds(state) + TimeMargin + 2 * StepDuration(state)) return @"insufficient-time";
    return @"eligible";
}
// Fewer than a group cannot be matched on the first removal. Ordinary
// swaps and basic-color exchanges preserve this count on a basic spinner.
unsigned RequiredBombReturns(const PHOrbBoard &board) {
    const unsigned bombs = unsigned(std::count(board.types,board.types + board.width * board.height,PHOrbBomb));
    return bombs < std::max(3u,unsigned(board.minMatch)) || (board.unmatchableColors & (1u << PHOrbBomb)) ? bombs : 0;
}
NSString *HazardFishingEligibilityReason(const PHOrbSnapshot &state, unsigned requiredHearts, unsigned steps) {
    NSString *source = FishingSourceEligibilityReason(state,false,false);
    if (![source isEqual:@"eligible"]) return source;
    if (!state.ordinary || state.spinnerReadStatus != PHOrbSpinnerReady) return @"spinner-not-ready";
    const auto &board = state.board;
    if (!(board.spinnerMask & ~board.tapeMask)) return @"taped-spinner";
    if ((board.minErase && board.minErase != 3) || board.minMatch > 5) return @"unsupported-match-rule";
    unsigned donors = 0, bombs = 0;
    bool canStart = false;
    for (unsigned i = 0; i < board.width * board.height; ++i) {
        if (board.flags[i] & (PHOrbFlagLocked | PHOrbFlagThorn)) return @"locked-or-thorn-token";
        if (PHOrbCanReturnHazard(&board,i)) {
            ++donors;
            bombs += board.types[i] == PHOrbBomb;
        }
        canStart |= (board.spinnerColors & (1u << board.types[i])) && PHOrbCanStartAt(&board,i);
    }
    if (!donors) return @"no-returnable-hazard";
    if (!canStart) return @"no-eligible-start";
    const unsigned requiredBombs = RequiredBombReturns(board);
    const unsigned takes = std::max({1u,requiredBombs,requiredHearts});
    if (takes > PHOrbRouteMaxHazardReturns || takes > donors || bombs < requiredBombs) return @"insufficient-donors";
    if (requiredHearts && !(board.spinnerColors & (1u << 5))) return @"missing-spinner-color";
    const auto timing = MultiFishingTiming(state);
    const auto table = board.spinnerColors;
    const unsigned wait = (takes - requiredHearts) * PHOrbHazardEntryWaitFrames(table,table,timing) +
        requiredHearts * PHOrbHazardEntryWaitFrames(table,1u << 5,timing) + takes * (timing.spinnerPeriodFrames + 1);
    if (steps < 2 * takes || !PHOrbFishingBudget(2 * takes,takes,wait,timing).fits) return @"insufficient-time";
    return @"eligible";
}
NSString *MultiFishingEligibilityReason(const PHOrbSnapshot &state, bool boundManualOnce, bool automatic,
    bool allowThornFishing, unsigned requiredTakes = 0) {
    NSString *reason = FishingEligibilityReason(state,boundManualOnce,automatic,requiredTakes);
    // A solo exchange may fit a shorter clock than the single-entry solver.
    // Keep the existing zero-exchange layout search if it already qualified.
    if (!requiredTakes && state.multiplayer.kind == PHOrbMultiplayerNone && [reason isEqual:@"insufficient-time"])
        reason = FishingEligibilityReason(state,boundManualOnce,automatic,1);
    if (![reason isEqual:@"eligible"]) return reason;
    for (unsigned i = 0; i < state.board.width * state.board.height; ++i)
        if ((state.board.flags[i] & PHOrbFlagLocked) || ((state.board.flags[i] & PHOrbFlagThorn) &&
            (!allowThornFishing || !PHBattleIsSinglePlayer(state.identity.entryMode,state.identity.multiplayer))))
            return @"locked-or-thorn-token";
    return @"eligible";
}
NSString *SingleFishingSource(const PHOrbBoard &board, bool allowThornFishing, int &cell) {
    unsigned dynamic = 0, source = 0;
    bool thorns = false;
    for (unsigned i = 0; i < unsigned(board.width) * board.height; ++i) {
        thorns |= (board.flags[i] & PHOrbFlagThorn) != 0;
        if ((board.spinnerMask & (UINT64_C(1) << i)) && !(board.flags[i] & PHOrbFlagLocked)) {
            ++dynamic; source = i;
        }
    }
    if (dynamic != 1) return @"requires-one-unlocked-spinner";
    if (board.tapeMask & (UINT64_C(1) << source)) return @"taped-spinner";
    if (thorns) return allowThornFishing ? @"thorn-use-multi-planner" : @"thorn-token";
    cell = int(source);
    return @"eligible";
}
// Upper bound for admitting a conditional goal. Both solvers choose colors
// from the complete goal set, then prove actual donors and release phases.
unsigned FishingTakeLimit(const PHOrbSnapshot &state, const PHOrbSolveOptions &options,
    bool automatic, bool boundSmartOnce, bool needsAssist, unsigned color) {
    const auto &board = state.board;
    if ((!automatic && !boundSmartOnce) || state.multiplayer.kind != PHOrbMultiplayerNone ||
        !PHBattleIsSinglePlayer(state.identity.entryMode,state.identity.multiplayer) ||
        color >= PHOrbBasicTypes || !(board.spinnerMask & ~board.tapeMask) || !(board.spinnerColors & (1u << color)) ||
        (board.unmatchableColors & (1u << color)) || options.fixedBoard.unmatchableRecoveryColors) return 0;

    const bool multi = (!board.minErase || board.minErase == 3) && board.minMatch <= 5 &&
        [MultiFishingEligibilityReason(state,boundSmartOnce,automatic,options.allowThornFishing,1) isEqual:@"eligible"];
    int source = -1;
    const bool single = !needsAssist && [FishingEligibilityReason(state,boundSmartOnce,automatic) isEqual:@"eligible"] &&
        [SingleFishingSource(board,options.allowThornFishing,source) isEqual:@"eligible"];
    if (!multi && !single) return 0;

    // A single entry may finish on the spinner and donate the held orb.
    // Explicit exchanges always exit and need a separate donor for each exit.
    const auto timing = MultiFishingTiming(state);
    std::array<unsigned,PHOrbMaxCells> returnWaits{};
    unsigned donors = 0;
    bool canStart = false, canHoldTarget = false;
    for (unsigned i = 0; i < unsigned(board.width) * board.height; ++i) {
        if ((board.spinnerMask | board.tapeMask) & (UINT64_C(1) << i)) continue;
        if ((board.flags[i] & PHOrbFlagLocked) || !(board.spinnerColors & (1u << board.types[i]))) continue;
        if (board.types[i] != color) {
            returnWaits[donors++] = i + 1 == board.fixedStart ? UINT_MAX :
                PHOrbFishingReturnWaitFrames(board.spinnerColors,board.types[i],color,1,timing);
        }
        if (PHOrbCanStartAt(&board,i)) {
            canStart = true;
            canHoldTarget |= board.types[i] == color;
        }
    }
    if (!canStart || !donors) return 0;
    if (!multi) return 1;
    // For n needed hearts at least n-1 separate donors must turn into a
    // heart. Keep the cheapest possible returns and leave the last one free.
    std::sort(returnWaits.begin(),returnWaits.begin() + donors);
    if (!canHoldTarget) --donors;
    const unsigned limit = std::min({donors,options.steps / 2,PHOrbMultiFishingMaxExchanges});
    unsigned wait = PHOrbFishingWaitUpperFrames(board.spinnerColors,timing), affordable = 0;
    for (unsigned n = 1; n <= limit; ++n) {
        if (n > 1) wait += returnWaits[n - 2];
        if (!PHOrbFishingBudget(2 * n,n,wait,timing).fits) break;
        affordable = n;
    }
    return std::max(affordable,unsigned(single));
}
bool HasRouteTime(const PHOrbSnapshot &state, const PHOrbRoute &route, double delay = 0) {
    if (route.count < 2) return false;
    if (route.fishingExchangeCount) {
        const auto reserved = RouteFishingReservation(state,route);
        if (!reserved.valid || !reserved.fits) return false;
        const double required = double(reserved.requiredFrames) / state.fps;
        if (required > RouteExecutionLimit(state,route)) return false;
        return PHBattleIsSinglePlayer(state.identity.entryMode,state.identity.multiplayer) ||
            state.multiplayer.kind == PHOrbMultiplayerThreeSolo || required + delay <= state.multiplayer.remainingSeconds;
    }
    const double wait = RouteFishingWaitSeconds(state,route);
    const double required = (route.count - 1) * StepDuration(state) + wait + TimeMargin;
    if (required > std::min(TimeAvailable(state), RouteExecutionLimit(state,route))) return false;
    return PHBattleIsSinglePlayer(state.identity.entryMode, state.identity.multiplayer) ||
        state.multiplayer.kind == PHOrbMultiplayerThreeSolo ||
        required + delay <= state.multiplayer.remainingSeconds;
}
int FishingExchangeAt(const PHOrbRoute &route, unsigned step, bool exit) {
    for (unsigned i = 0; i < route.fishingExchangeCount; ++i)
        if ((exit ? route.fishingExchanges[i].exit : route.fishingExchanges[i].entry) == step) return int(i);
    return -1;
}
bool FishingTimingUnchanged(const PHOrbSnapshot &current, const PHOrbSnapshot &origin) {
    return current.orbMotionKnown && current.spinnerCountdownKnown &&
        current.fps >= 15 && current.fps <= 120 && current.spinnerPeriodFrames >= FishMinPeriod &&
        current.spinnerCountdown <= current.spinnerPeriodFrames &&
        current.spinnerPeriodFrames == origin.spinnerPeriodFrames && current.fps == origin.fps &&
        current.board.spinnerMask == origin.board.spinnerMask && current.board.spinnerColors == origin.board.spinnerColors;
}
// The only out-of-table board accepted during a drag is the exact raw
// donor just deposited on this exit. Project copies for metadata and phase
// comparison only. No projected color is ever submitted as a native read.
bool SameFishingBoard(const PHOrbSnapshot &current, const PHOrbBoard &expected,
    const PHOrbRoute &route, unsigned step, uintptr_t held) {
    const unsigned fish = route.fishCell;
    if (fish >= PHOrbMaxCells || step >= route.count) return false;
    if (route.hazardTakeColors[0] && step && current.firstSwapPending) return false;
    if (!route.hazardTakeColors[0] || expected.types[fish] < PHOrbJammer)
        return PHOrbSameFishingPlanBoard(&current.board,&expected,fish,held);
    const int index = FishingExchangeAt(route,step,true);
    if (index < 0 || expected.types[fish] != route.fishingExchanges[index].leave ||
        !current.ordinary || current.firstSwapPending || !current.orbMotionKnown || !current.spinnerCountdownKnown ||
        current.multiplayer.kind != PHOrbMultiplayerNone || !PHBattleIsSinglePlayer(current.identity.entryMode,current.identity.multiplayer) ||
        !held || current.dragged != held || current.board.tokens[route.cells[step]] != held ||
        !expected.tokens[fish] || expected.tokens[fish] == held || current.board.tokens[fish] != expected.tokens[fish]) return false;
    PHOrbBoard projected{};
    if (!PHOrbProjectHazardReturn(&expected,fish,&projected)) return false;
    if (current.board.types[fish] == expected.types[fish]) {
        PHOrbBoard observed{};
        return current.spinnerReadStatus == PHOrbSpinnerBadPhase &&
            (current.orbMotion[fish] == 3 || current.orbMotion[fish] == 0) &&
            PHOrbProjectHazardReturn(&current.board,fish,&observed) &&
            PHOrbSameFishingPlanBoard(&observed,&projected,fish,held);
    }
    return current.spinnerReadStatus == PHOrbSpinnerReady && !current.orbMotion[fish] &&
        current.board.types[fish] == projected.types[fish] &&
        PHOrbSameFishingPlanBoard(&current.board,&projected,fish,held);
}
bool SameFishingPosition(const PHOrbSnapshot &current, const PHOrbSnapshot &expected,
    const PHOrbRoute &route, unsigned step) {
    if (!route.fishingExchangeCount) return SamePosition(current,expected);
    if (!PHOrbSameTurn(&current,&expected) || !PHOrbSameLeaders(&current,&expected) ||
        current.moves != expected.moves) return false;
    const unsigned fish = route.fishCell;
    // A raw donor may skip a tick while moving. Once settled it must
    // convert on the first tick, without restarting its wait on a wrap.
    if (route.hazardTakeColors[0] && expected.board.types[fish] >= PHOrbJammer) {
        const bool tick = current.spinnerCountdown > expected.spinnerCountdown;
        const bool converted = current.board.types[fish] < PHOrbBasicTypes;
        if (converted && !tick) return false;
        if (!expected.orbMotion[fish] && (current.orbMotion[fish] || (tick && !converted))) return false;
    }
    return SameFishingBoard(current,expected.board,route,step,current.dragged);
}
bool MultiFishingReadyToEnter(const PHOrbSnapshot &state, const PHOrbRoute &route, unsigned step) {
    const int index = FishingExchangeAt(route,step,false);
    if (index < 0) return false;
    const unsigned color = state.board.types[route.fishCell];
    const unsigned colors = route.hazardTakeColors[0] ? route.hazardTakeColors[index] :
        1u << route.fishingExchanges[index].take;
    return state.orbMotionKnown && state.orbMotion[route.fishCell] == 0 && state.spinnerCountdownKnown &&
        state.spinnerCountdown >= FishMinCountdown && color < PHOrbBasicTypes &&
        (state.board.spinnerColors & colors & (1u << color));
}

bool RemainingFishingThornBudget(const PHOrbSnapshot &state, const PHOrbRoute &route, unsigned confirmed) {
    if (!route.fishing || !route.allowThornFishing) return true;
    if (!PHBattleIsSinglePlayer(state.identity.entryMode,state.identity.multiplayer)) return false;
    uint32_t damage = 0; uint8_t contacts = 0;
    if (!PHOrbRemainingThornBudget(&state.board,&route,confirmed,&state.thorns,&damage,&contacts)) return false;
    // Past contacts can still be pending at the final hold. Never re-add
    // their planned cost, and never use the upcoming heart match as HP.
    const auto &t = state.thorns;
    return !route.thornContacts || (t.known && t.hp > 0 && t.hp <= t.maximumHP &&
        t.maximumHP <= INT32_MAX && t.pendingDamage < t.hp);
}
bool MultiFishingReadyToRelease(const PHOrbSnapshot &state) {
    if (!state.orbMotionKnown) return false;
    for (unsigned i = 0; i < state.board.width * state.board.height; ++i)
        if (state.board.tokens[i] != state.dragged && state.orbMotion[i] != 0) return false;
    return true;
}
struct FishingTimeCheck {
    unsigned requiredFrames, pendingTakes;
    bool observedWait, fits;
    unsigned nextWaitFrames = 0;
};
FishingTimeCheck RemainingFishingTime(const PHOrbSnapshot &state, const PHOrbRoute &route, unsigned confirmed,
    double executionRemaining, bool readyForNextStep, unsigned donorExitFrames) {
    if (!route.fishing || confirmed >= route.count || !state.orbMotionKnown || !state.spinnerCountdownKnown ||
        state.fps < 15 || state.fps > 120 || state.spinnerPeriodFrames < FishMinPeriod ||
        state.spinnerCountdown > state.spinnerPeriodFrames) return {};
    const auto timing = MultiFishingTiming(state);
    const auto reserve = [&](unsigned waitFrames, unsigned pending, bool observedWait) -> FishingTimeCheck {
        const unsigned frames = (route.count - 1 - confirmed) * timing.framesPerMove + waitFrames;
        // Keep the wall and peer clocks in seconds, including the fractional
        // release margin. The native counter must cover whole frames.
        const double required = (frames + TimeMargin * state.fps) / state.fps;
        const unsigned nativeFrames = frames + timing.inputAndCaptureFrames;
        const bool strict = route.fishingExchangeCount && timing.allowDonorWindow;
        return {nativeFrames,pending,observedWait,(!strict || nativeFrames < timing.remainingFrames) &&
            required <= std::min(TimeAvailable(state),executionRemaining)};
    };
    if (!route.fishingExchangeCount) {
        bool takePending = false;
        for (unsigned step = confirmed + 1; step < route.count; ++step) takePending |= route.cells[step] == route.fishCell;
        const bool nextIsTake = takePending && route.cells[confirmed + 1] == route.fishCell;
        unsigned wait = takePending ? PHOrbSpinnerVariants(&state.board) * state.spinnerPeriodFrames : 0;
        if (nextIsTake) {
            if (state.orbMotion[route.fishCell]) wait += timing.settleFramesPerWait;
            else if (state.board.types[route.fishCell] == route.fishColor && state.spinnerCountdown >= FishMinCountdown) wait = 0;
            else {
                unsigned ticks = 1, variants = PHOrbSpinnerVariants(&state.board);
                for (; ticks <= variants; ++ticks)
                    if (PHOrbSpinnerType(&state.board,route.fishCell,ticks) == route.fishColor) break;
                if (ticks > variants) return {};
                wait = state.spinnerCountdown + 1 + (ticks - 1) * state.spinnerPeriodFrames;
            }
        }
        return reserve(wait,unsigned(takePending),nextIsTake && !state.orbMotion[route.fishCell]);
    }
    if (route.hazardTakeColors[0]) {
        const auto reserved = PHOrbHazardFishingReservation(state.board.spinnerColors,route,timing);
        if (!reserved.valid) return {};
        const unsigned fish = route.fishCell, tick = timing.spinnerPeriodFrames + 1;
        const unsigned settle = timing.settleFramesPerWait;
        const bool raw = state.board.types[fish] >= PHOrbJammer;
        unsigned total = 0, pending = 0, nextWait = 0;
        bool observed = false;
        for (unsigned i = 0; i < route.fishingExchangeCount; ++i) {
            const auto &change = route.fishingExchanges[i];
            if (confirmed > change.exit || (confirmed == change.exit && !raw)) continue;
            unsigned wait = tick + settle;
            if (confirmed < change.entry) {
                unsigned entry = reserved.waitFramesByTake[i] - tick;
                if (!raw && readyForNextStep && confirmed + 1 == change.entry && !state.orbMotion[fish]) {
                    entry = UINT32_MAX;
                    for (unsigned colors = route.hazardTakeColors[i]; colors; colors &= colors - 1)
                        entry = std::min(entry,PHOrbFishingObservedWaitFrames(state.board.spinnerColors,
                            state.board.types[fish],unsigned(__builtin_ctz(colors)),state.spinnerCountdown,timing));
                    if (entry == UINT32_MAX) return {};
                    observed = true;
                }
                wait += entry;
            } else if (confirmed == change.exit) {
                if (state.board.types[fish] != change.leave || donorExitFrames < timing.remainingFrames) return {};
                const unsigned spent = donorExitFrames - timing.remainingFrames;
                if (state.orbMotion[fish] == 3 && spent < settle) wait -= spent;
                else if (!state.orbMotion[fish] && spent + state.spinnerCountdown < settle + tick) {
                    wait = state.spinnerCountdown + 1;
                    observed = true;
                } else return {};
            }
            if (!pending) nextWait = wait;
            total += wait;
            ++pending;
        }
        if (raw || confirmed + 1 != route.count || !MultiFishingReadyToRelease(state)) total += settle;
        auto check = reserve(total,pending,observed);
        check.nextWaitFrames = nextWait;
        return check;
    }
    uint32_t plannedWaits[PHOrbRouteMaxFishingExchanges]{};
    if (!PHOrbFishingRouteWaits(state.board.spinnerColors,route.count - 1,route.fishingExchanges,
            route.fishingExchangeCount,timing,plannedWaits)) return {};
    unsigned first = 0;
    while (first < route.fishingExchangeCount && route.fishingExchanges[first].entry <= confirmed) ++first;
    const unsigned pending = route.fishingExchangeCount - first;
    unsigned nextWait = 0;
    bool observedWait = false, settledAtEntry = false;
    if (pending) {
        const auto &next = route.fishingExchanges[first];
        const auto upper = PHOrbFishingWaitUpperFrames(state.board.spinnerColors,timing);
        const auto motion = state.orbMotion[route.fishCell];
        const auto color = state.board.types[route.fishCell];
        const bool ready = next.entry == confirmed + 1 && readyForNextStep;
        nextWait = plannedWaits[first];
        // Until the exit is acknowledged the spinner can still hold the
        // dragged orb. Never sample that orb as the next donor.
        const bool returning = first && nextWait < upper && route.fishingExchanges[first-1].exit <= confirmed;
        if (returning && motion && (motion != 3 || color != route.fishingExchanges[first-1].leave)) return {};
        if (returning && (motion || !ready)) {
            // Do not restart the settling or travel allowance on each poll.
            // A late handoff needs room for all phases until a fresh entry read.
            const auto moves = next.entry - route.fishingExchanges[first-1].exit;
            const unsigned allowance = timing.settleFramesPerWait + (motion ? 0 : moves * timing.framesPerMove);
            if (donorExitFrames < timing.remainingFrames || donorExitFrames - timing.remainingFrames >= allowance)
                nextWait = upper;
        }
        // A settled observation during travel refines the wait, but only
        // an entry-ready sample earns back the settling allowance.
        settledAtEntry = ready && !motion;
        observedWait = settledAtEntry || (returning && !motion && nextWait < upper);
        if (observedWait) {
            nextWait = PHOrbFishingObservedWaitFrames(state.board.spinnerColors,color,next.take,
                state.spinnerCountdown,timing,ready ? 0 : next.entry - confirmed);
            if (nextWait == UINT32_MAX) return {};
        }
    }
    const unsigned settleWaits = confirmed + 1 == route.count && MultiFishingReadyToRelease(state) ? 0 :
        pending + 1 - unsigned(settledAtEntry);
    unsigned wait = nextWait + settleWaits * timing.settleFramesPerWait;
    for (unsigned i = first + 1; i < route.fishingExchangeCount; ++i) wait += plannedWaits[i];
    auto check = reserve(wait,pending,observedWait);
    check.nextWaitFrames = nextWait;
    return check;
}
PHOrbSolveOptions OptionsForQuality(NSString *quality) {
    return PHOrbOptionsForQuality([quality isEqual:@"fast"] ? PHOrbSearchQuality::Fast :
        [quality isEqual:@"thorough"] ? PHOrbSearchQuality::Thorough : PHOrbSearchQuality::Balanced);
}
#include "PHOrbDiagnosticPresentation.inc"

bool EffectMasksKnown(const PHOrbSnapshot &state) {
    return state.valid && state.present && !state.multiplayerDisabled && state.automation.valid && state.automation.enemiesKnown;
}

NSDictionary *FixedEffectTrace(const PHOrbSnapshot &state, NSString *stage, NSString *scope) {
    const bool known=EffectMasksKnown(state);
    const auto &effects=state.automation;
    const auto &fixed=state.fixedPlan;
    const bool enemiesKnown=state.valid && state.present && fixed.valid && fixed.count<=8;
    NSMutableArray *enemies=[NSMutableArray array];
    for (unsigned i=0;enemiesKnown && i<fixed.count;++i) {
        const auto &enemy=fixed.enemies[i];
        const bool maximumKnown=enemy.hpKnown && !(enemy.flags&0x100u) && enemy.maximumHP;
        [enemies addObject:@{@"slot":@(i+1),@"identityKnown":@(enemy.identityKnown),
            @"catalogID":enemy.identityKnown ? @(enemy.catalogID) : (id)NSNull.null,
            @"part":@((enemy.flags&0x100u)!=0),@"hpKnown":@(enemy.hpKnown),
            @"hp":enemy.hpKnown ? @(enemy.hp) : (id)NSNull.null,
            @"maximumHPKnown":@(maximumKnown),@"maximumHP":maximumKnown ? @(enemy.maximumHP) : (id)NSNull.null,
            @"attributeAbsorbKnown":@(enemy.attributeAbsorbKnown),
            @"attributeAbsorbColors":enemy.attributeAbsorbKnown ? @(enemy.attributeAbsorbColors) : (id)NSNull.null,
            @"attributeAbsorbTurns":enemy.attributeAbsorbKnown ? @(enemy.attributeAbsorbTurns) : (id)NSNull.null,
            @"alive":enemy.hpKnown ? @(enemy.hp>0) : (id)NSNull.null}];
    }
    const bool targetKnown=enemiesKnown && fixed.targetKnown;
    return @{@"scope":scope,@"floor":@(state.wave+1),@"stage":stage ?: @"",@"effectsKnown":@(known),
        @"enemiesKnown":@(enemiesKnown),@"enemies":[enemies copy],@"targetKnown":@(targetKnown),
        @"targetSlot":targetKnown ? @(fixed.target<0 ? 0 : fixed.target+1) : (id)NSNull.null,
        @"targetSlotSemantics":@"one-based; 0 means no explicit target",
        @"enemyEffects":known ? @(effects.enemyEffects) : (id)NSNull.null,
        @"playerBypass":known ? @(effects.playerBypass) : (id)NSNull.null,
        @"uncoveredEffects":known ? @(effects.enemyEffects & ~effects.playerBypass & 15u) : (id)NSNull.null};
}

NSString *const HazardEvaluationScope = @"all-allowed-takes-target-independent-other-shared-phases";
NSString *const HazardReleaseScope = @"observed-takes-target-independent-other-shared-phases";

NSDictionary *FishingEvaluationTrace(const PHOrbEvaluation &value, const PHOrbGoalSet &goals, bool independent,
                                     NSString *takeScope = nil) {
    NSMutableDictionary *trace = [EvaluationTrace(value,goals) mutableCopy];
    if (independent) trace[@"scope"] = takeScope ?: @"target-independent-other-shared-phases";
    return trace;
}

void ApplyPlannedGoalScope(NSDictionary *plan, PHOrbGoalSet &goals) {
    goals.minimumFirstWaveCombos = [plan[@"minimumFirstWaveCombos"] unsignedIntValue];
    goals.comboFirstWave = !goals.minimumFirstWaveCombos && [plan[@"enemyComboFirstWave"] boolValue];
    goals.bonusFirstWave = [plan[@"enemyComboBonusFirstWave"] boolValue];
    goals.firstWaveHearts = [plan[@"teamTurnNeedsFirstHearts"] boolValue];
}

// A relaxed tier can fulfil the full leader by coincidence. Check its actual
// replay against the original predicates and this generation's bonus proof.
NSDictionary *OriginalLeaderProof(const PHOrbAssistRecoveryState &leader, NSDictionary *comboPlan,
                                  PHOrbGoalSet &goals) {
    NSMutableDictionary *result = [NSMutableDictionary dictionary];
    if (!leader.valid || !leader.leaderGoalsKnown || leader.leaderGoalsPartial || leader.leaderGoalOverflow ||
        !leader.leaderSignature || !PHOrbGoalsValid(&leader.leaderGoals)) {
        result[@"reason"] = @"leader-evidence-unavailable";
        return [result copy];
    }
    result[@"originalGoals"] = PHOrbGoalsJSON(&leader.leaderGoals);
    result[@"totalComboTarget"] = @(leader.leaderMinimumTotalCombo);
    if (leader.leaderAttackUnavailable || leader.leaderShieldUnavailable) {
        result[@"originalLeaderMet"] = @NO;
        result[@"reason"] = @"activation-unavailable";
        return [result copy];
    }
    goals = leader.leaderGoals;
    if (leader.leaderMinimumTotalCombo) {
        if (comboPlan[@"totalComboRequired"]) {
            result[@"requiredFirstWaveCombos"] = comboPlan[@"totalComboRequired"];
            result[@"totalComboBonusSources"] = comboPlan[@"totalComboBonusSources"];
            result[@"totalComboDebit"] = comboPlan[@"totalComboDebit"];
        }
        if (![comboPlan[@"available"] boolValue] || !PHOrbReadGoals(comboPlan[@"goals"], &goals)) {
            result[@"reason"] = comboPlan[@"totalComboBlocker"] ?: @"original-goals-unavailable";
            if ([result[@"reason"] isEqual:@"total-combo-limit"]) result[@"originalLeaderMet"] = @NO;
            return [result copy];
        }
        ApplyPlannedGoalScope(comboPlan, goals);
    }
    return [result copy];
}

NSDictionary *FourLeaderOutcome(NSDictionary *proof, const PHOrbGoalSet &goals,
                                const PHOrbBoard &replay, NSString *tier, const PHOrbEvaluation &selected) {
    NSMutableDictionary *result = [proof mutableCopy];
    result[@"originalLeaderMet"] = proof[@"originalLeaderMet"] ?: NSNull.null;
    result[@"tier"] = tier;
    result[@"tierGoalsMet"] = @(selected.goalsMet);
    result[@"firstWaveCombos"] = @(selected.firstWaveCombos);
    if (proof[@"reason"]) return [result copy];
    PHOrbEvaluation evaluation{};
    if (PHOrbEvaluate(replay, goals, evaluation)) result[@"originalLeaderMet"] = @(evaluation.goalsMet);
    else result[@"reason"] = @"original-evaluation-unavailable";
    return [result copy];
}

NSMutableDictionary *SearchAttemptTrace(const PHOrbSolveOptions &options, PHOrbSolveStatus status,
                                       const PHOrbRoute &route, std::chrono::steady_clock::time_point jobStart,
                                       std::chrono::steady_clock::time_point attemptStart) {
    const auto wallElapsedMS = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - attemptStart).count();
    const auto offset = std::chrono::duration_cast<std::chrono::microseconds>(attemptStart - jobStart).count();
    const bool statisticsAvailable = PHOrbHasSearchCandidate(status, route);
    const bool solved = statisticsAvailable && status == PHOrbSolveStatus::Solved && route.goalsMet && route.hazardsSafe;
    NSMutableDictionary *trace = [@{@"goals":PHOrbGoalsJSON(&options.goals), @"status":SolveStatusName(status),
        @"minimumFirstWaveCombos":@(options.goals.minimumFirstWaveCombos), @"comboFirstWaveRequired":@(options.goals.comboFirstWave),
        @"budgetMS":@(options.milliseconds), @"elapsedMS":@(route.elapsedMS), @"wallElapsedMS":@(wallElapsedMS),
        @"startedAfterMS":@(offset / 1000.0),
        @"firstSolutionMS":solved ? @(route.firstSolutionMicros / 1000.0) : (id)NSNull.null,
        @"lastImprovementMS":solved ? @(route.lastImprovementMicros / 1000.0) : (id)NSNull.null,
        @"statisticsAvailable":@(statisticsAvailable), @"deadlineKnown":@(statisticsAvailable),
        @"evaluationBreakdownKnown":@(statisticsAvailable),
        @"stopAtFirstSolution":@(options.stopAtFirstSolution),
        @"deadline":@(route.deadlineReached), @"evaluated":@(route.evaluated),
        @"firstWaveCombos":@(route.firstWaveCombos), @"comboDiversityPasses":@(route.comboDiversityPasses),
        @"comboDiversityCandidates":@(route.comboDiversityCandidates), @"comboDiversityRounds":@(route.comboDiversityRounds),
        @"evaluationCalls":@(route.evaluationCalls), @"evaluationCacheHits":@(route.evaluationCacheHits),
        @"fishingRequested":@(options.fishCell >= 0), @"fishing":@(route.fishing),
        @"diagonal":@(options.diagonal), @"allowCascadeShapes":@(options.allowCascadeShapes),
        @"cascadeRefillPossible":@(options.cascadeRefillPossible),
        @"searchPasses":@(route.searchPasses), @"backtracks":@(route.backtracks),
        @"squareRecoveryPasses":@(route.squareRecoveryPasses),
        @"cascadeRecoveryPasses":@(route.cascadeRecoveryPasses),
        @"heartThreeGuidePasses":@(route.heartThreeGuidePasses),
        @"heartFourGuidePasses":@(route.heartFourGuidePasses),
        @"heartRecoveryGuidePasses":@(route.heartRecoveryGuidePasses),
        @"attackAlternativePasses":@(route.attackAlternativePasses),
        @"attackAlternativeCandidates":@(route.attackAlternativeCandidates),
        @"attackAlternativeImprovements":@(route.attackAlternativeImprovements),
        @"attackAlternativeMS":@(route.attackAlternativeMicros / 1000.0),
        @"stopStalledAttackAlternatives":@(options.stopStalledAttackAlternatives),
        @"attackAlternativesStoppedEarly":@(route.attackAlternativesStoppedEarly),
        @"sixFourRepairPasses":@(route.sixFourRepairPasses),
        @"sixFourRepairCandidates":@(route.sixFourRepairCandidates),
        @"sixFourGuidePasses":@(route.sixFourGuidePasses),
        @"sixFourGuideCandidates":@(route.sixFourGuideCandidates),
        @"beamSelection":BeamSelectionTrace(route.beamSelection),
        @"beamExpansion":BeamExpansionTrace(route),
        @"fiveGroupGuide":FiveGroupTrace(route.fiveGroupGuide),
        @"exploredDepth":@(route.exploredDepth), @"stepLimit":@(options.steps), @"beam":@(options.beam)} mutableCopy];
    if (options.fishCell >= 0) {
        trace[@"fishCell"] = @(options.fishCell); trace[@"fishColor"] = @(options.fishColor);
    }
    if (statisticsAvailable) {
        NSMutableArray *hits = [NSMutableArray array];
        for (unsigned g = 0; g < options.goals.count; ++g) [hits addObject:@(route.goalHits[g])];
        trace[@"path"] = RouteCells(route); trace[@"goalHits"] = hits;
        trace[@"goalsMet"] = @(route.goalsMet); trace[@"matchedGoals"] = @(route.matchedGoals);
        trace[@"goalCount"] = @(route.goalCount); trace[@"hazardsSafe"] = @(route.hazardsSafe);
        const auto &guide = route.spinnerGuide;
        if (guide.lineRepair || guide.thornStarts)
            trace[@"spinnerGuide"] = @{@"lineRepair":@(guide.lineRepair), @"thornStarts":@(guide.thornStarts),
                @"dropColorMask":@(guide.dropColorMask), @"candidates":@(guide.candidates), @"solved":@(guide.solved)};
    }
    return trace;
}

NSDictionary *FishingPlanTrace(const PHOrbFishingPlan &plan, int cell) {
    if (!plan.valid) return @{};
    NSMutableArray *colors = [NSMutableArray array];
    for (unsigned i = 0; i < plan.count; ++i) {
        const auto &candidate = plan.candidates[i]; const auto &issue = candidate.inventory;
        NSString *reason = @"selected";
        if (issue.kind != PHOrbInventoryKind::None) reason = @"inventory";
        else if (i >= plan.selectedCount) reason = @"color-limit";
        [colors addObject:@{@"color":@(candidate.color), @"selected":@(i < plan.selectedCount),
            @"reason":reason, @"comboUpper":@(candidate.comboUpper),
            @"firstWaveComboUpper":@(candidate.firstWaveComboUpper),
            @"inventoryKind":@(unsigned(issue.kind)), @"goal":@(issue.goal), @"colorShortage":@(issue.color),
            @"required":@(issue.required), @"available":@(issue.available), @"variants":@(issue.variants)}];
    }
    return @{@"fishCell":@(cell), @"scope":@"one-exchange-all-phases", @"selectedCount":@(plan.selectedCount), @"colors":colors};
}
NSArray *FishingExchangesTrace(const PHOrbRoute &route) {
    NSMutableArray *exchanges = [NSMutableArray array];
    for (unsigned i = 0; i < route.fishingExchangeCount; ++i) {
        const auto &change = route.fishingExchanges[i];
        NSMutableDictionary *entry = [@{@"entry":@(change.entry), @"exit":@(change.exit),
            @"take":@(change.take), @"leave":@(change.leave)} mutableCopy];
        if (route.hazardTakeColors[0] && i < PHOrbRouteMaxHazardReturns) entry[@"takeColors"] = @(route.hazardTakeColors[i]);
        [exchanges addObject:entry];
    }
    return exchanges;
}

NSDictionary *HazardFishingTimingTrace(uint16_t table, const PHOrbRoute &route, const PHOrbTimedFishingTiming &timing) {
    const auto budget = PHOrbHazardFishingReservation(table,route,timing);
    const unsigned takes = budget.valid ? route.fishingExchangeCount : 0;
    const unsigned conversion = timing.spinnerPeriodFrames + 1;
    uint32_t entryWaits[PHOrbRouteMaxHazardReturns]{};
    for (unsigned i = 0; i < takes; ++i) entryWaits[i] = budget.waitFramesByTake[i] - conversion;
    return @{@"model":@"hazard-entry-and-native-conversion", @"minimumTakeCountdown":@(timing.minimumTakeCountdown),
        @"availableFrames":@(timing.remainingFrames), @"reservationKnown":@(budget.valid), @"fits":@(budget.fits),
        @"entryWaitFramesByTake":FishingWaitsTrace(entryWaits,takes), @"conversionWaitFrames":@(conversion),
        @"waitFramesByTake":FishingWaitsTrace(budget.waitFramesByTake,takes), @"takeWaitFrames":@(budget.takeWaitFrames),
        @"moveFrames":@(budget.moveFrames), @"settleFrames":@(budget.settleFrames),
        @"inputAndCaptureFrames":@(timing.inputAndCaptureFrames), @"requiredFrames":@(budget.requiredFrames)};
}

// Rust v5 and the per-color detail table describe the representative takes.
// The route evaluator separately verifies every product of the allowed masks.
NSDictionary *HazardTakeTrace(const PHOrbRoute &route) {
    unsigned count = 1;
    NSMutableArray *representative = [NSMutableArray array];
    for (unsigned i = 0; i < route.fishingExchangeCount; ++i) {
        count *= unsigned(__builtin_popcount(route.hazardTakeColors[i]));
        [representative addObject:@(route.fishingExchanges[i].take)];
    }
    return @{@"takeScope":@"representative-takes", @"representativeTakes":[representative copy], @"takeCombinationCount":@(count)};
}

PHOrbRoute ExecutableMultiFishing(const PHOrbMultiFishingResult &result) {
    PHOrbRoute route{}; const auto &path = result.route; const auto &value = result.evaluation;
    route.count = path.count; std::copy(path.cells,path.cells + path.count,route.cells);
    route.diagonal = path.diagonal; route.fishing = path.exchangeCount != 0;
    route.fishCell = path.fishCell; route.fishColor = path.exchangeCount ? path.exchanges[0].take : 0;
    route.fishingExchangeCount = path.exchangeCount;
    for (unsigned i = 0; i < path.exchangeCount; ++i) {
        const auto &change = path.exchanges[i];
        route.fishingExchanges[i] = {change.entry,change.exit,change.take,change.leave};
    }
    route.combos = value.combos; route.erased = value.erased; route.firstWaveCombos = value.firstWaveCombos;
    std::copy(std::begin(value.goalHits),std::end(value.goalHits),route.goalHits);
    route.goalCount = path.plan.goals.count; route.matchedGoals = value.matchedGoals;
    route.goalsMet = value.goalsMet; route.hazardsSafe = value.hazardsSafe;
    route.poisonErased = value.poisonErased; route.mortalPoisonErased = value.mortalPoisonErased;
    route.unmatchedBombs = value.unmatchedBombs; route.heartFours = value.heartFours;
    route.heartMatches = value.heartMatches;
    route.allowThornFishing = path.allowThornFishing;
    route.thornDamage = path.thornDamage; route.thornContacts = path.thornContacts;
    route.evaluated = result.evaluated; route.elapsedMS = result.elapsedMS;
    route.firstSolutionMicros = route.lastImprovementMicros = result.firstSolutionMicros;
    route.evaluationCalls = result.evaluationCalls; route.evaluationCacheHits = result.evaluationCacheHits;
    route.searchPasses = result.plansSearched; route.exploredDepth = result.exploredDepth;
    route.deadlineReached = result.deadlineReached;
    return route;
}
NSDictionary *AssistAllocationTrace(const PHOrbAssistRecoveryState &recovery, unsigned predictedTurns) {
    const unsigned target = std::min(unsigned(recovery.turns),predictedTurns);
    return @{@"predictedTurns":@(predictedTurns), @"targetLTurns":@(target),
        @"naturalTickCredit":@(recovery.turns - target)};
}

NSDictionary *MultiFishingAttemptDetails(const PHOrbMultiFishingResult &result, int cell,
    const PHOrbBoard &board, const PHOrbTimedFishingTiming &timing, unsigned stepLimit) {
    NSMutableArray *take = [NSMutableArray array], *leave = [NSMutableArray array];
    for (unsigned c = 0; c < PHOrbBasicTypes; ++c) {
        [take addObject:@(result.route.plan.take[c])]; [leave addObject:@(result.route.plan.leave[c])];
    }
    const auto &inventory = result.inventory;
    const bool minimumFound = inventory.valid && inventory.count &&
        inventory.minimumExchanges <= PHOrbMultiFishingMaxExchanges;
    const bool minimumKnown = minimumFound && inventory.enumerationComplete && !inventory.goalLimit &&
        !inventory.stateLimitReached && !inventory.deadlineReached;
    PHOrbTimedFishingReservation minimumTime{};
    bool anyPlanTimeFits = false;
    // The selected route may be empty. Keep the minimum inventory choices
    // across alternative assist L providers, independent of the winning path.
    NSMutableArray *takeOptions = [NSMutableArray array];
    for (unsigned i = 0; minimumFound && i < inventory.count; ++i) {
        const auto &plan = inventory.plans[i];
        const auto cost = PHOrbFishingBudget(2 * plan.exchangeCount,plan.exchangeCount,plan.minimumWaitFrames,timing);
        anyPlanTimeFits |= cost.fits;
        if (plan.exchangeCount != inventory.minimumExchanges || plan.geometryExtraExchanges) continue;
        if (cost.valid && (!minimumTime.valid || cost.requiredFrames < minimumTime.requiredFrames)) minimumTime = cost;
        if (!plan.exchangeCount) continue;
        NSMutableArray *counts = [NSMutableArray array];
        for (unsigned count : plan.take) [counts addObject:@(count)];
        if (![takeOptions containsObject:counts]) [takeOptions addObject:[counts copy]];
    }
    return @{@"multiFishing":@YES, @"fishCell":@(cell), @"scope":@"target-independent-other-shared-phases",
        @"exchangeCount":@(result.route.exchangeCount), @"take":take, @"leave":leave,
        @"exactGeometryBound":@(result.exactGeometryBound),
        @"separatorMinimumExchanges":@(result.separatorMinimumExchanges),
        @"shapeDiversity":@(result.shapeDiversity),
        @"fourTakeGuideCandidates":@(result.fourTakeGuideCandidates), @"fourTakeGuideChecks":@(result.fourTakeGuideChecks),
        @"columnGuideCandidates":@(result.columnGuideCandidates), @"columnGuideChecks":@(result.columnGuideChecks),
        @"columnGuideProjections":@(result.columnGuideProjections), @"columnGuideDeadlineReached":@(result.columnGuideDeadlineReached),
        @"shapeRuleGoal":inventory.impossibleShape < PHOrbMaxGoals ? @(inventory.impossibleShape) : (id)NSNull.null,
        @"separatorPlansRejected":@(result.separatorPlansRejected),
        @"minimumExchangesLowerBound":@(result.minimumExchangesLowerBound),
        @"timeReservationKnown":@(result.reservation.valid),
        @"geometryExtraExchanges":@(result.route.plan.geometryExtraExchanges),
        @"inventoryValid":@(result.inventory.valid), @"inventoryComplete":@(result.inventory.enumerationComplete),
        @"inventoryCompleteScope":@"baseline-net-inventory", @"inventoryCountsScope":@"baseline-plus-geometry",
        @"inventoryGoalLimit":@(result.inventory.goalLimit),
        @"inventoryStates":@(result.inventory.visitedStates), @"inventoryStateLimit":@(result.inventory.stateLimitReached),
        @"inventoryDeadline":@(result.inventory.deadlineReached), @"inventoryPlans":@(result.inventory.feasiblePlans),
        @"selectedPlans":@(result.inventory.count), @"planSelectionTruncated":@(result.inventory.selectionTruncated),
        @"minimumExchanges":minimumFound ? @(inventory.minimumExchanges) : (id)NSNull.null, @"minimumFound":@(minimumFound),
        @"minimumKnown":@(minimumKnown), @"minimumScope":@"restricted-net-inventory",
        @"minimumTakeOptions":[takeOptions copy],
        @"minimumTimeScope":@"retained-inventory-best-order",
        @"anyPlanTimeFits":@(anyPlanTimeFits),
        @"maximumStepsAtMinimum":minimumTime.valid ? @(PHOrbFishingStepLimitForWait(inventory.minimumExchanges,
            minimumTime.takeWaitFrames,timing,stepLimit)) : (id)NSNull.null,
        @"plansSearched":@(result.plansSearched), @"planSlicesExpired":@(result.planSlicesExpired),
        @"plansBudgetSkipped":@(result.plansBudgetSkipped),
        @"plansTimeRejected":@(result.plansTimeRejected), @"searchBudgetExhausted":@(result.searchBudgetExhausted),
        @"geometryRequestedExtra":@(inventory.geometryRequestedExtra),
        @"geometryVisitedStates":@(inventory.geometryVisitedStates),
        @"geometryFeasiblePlans":@(inventory.geometryFeasiblePlans), @"geometrySelectedPlans":@(inventory.geometrySelectedPlans),
        @"geometrySeparatorPlans":@(inventory.geometrySeparatorPlans),
        @"geometrySelectionTruncated":@(inventory.geometrySelectionTruncated),
        @"geometryStateLimitReached":@(inventory.geometryStateLimitReached),
        @"geometryDeadlineReached":@(inventory.geometryDeadlineReached),
        @"geometrySlotLimitReached":@(inventory.geometrySlotLimitReached),
        @"geometryPlansSearched":@(result.geometryPlansSearched),
        @"geometryPlansTimeRejected":@(result.geometryPlansTimeRejected),
        @"geometryPlanSlicesExpired":@(result.geometryPlanSlicesExpired),
        @"geometryPlansBudgetSkipped":@(result.geometryPlansBudgetSkipped),
        @"requiredFrames":@(result.reservation.requiredFrames),
        @"takeWaitFrames":@(result.reservation.takeWaitFrames),
        @"moveFrames":@(result.reservation.moveFrames),
        @"settleFrames":@(result.reservation.settleFrames),
        @"waitModel":FishingWaitModel(timing),
        @"waitFramesByTake":FishingWaitsTrace(result.reservation.waitFramesByTake,result.route.exchangeCount),
        @"minimumTakeCountdown":@(timing.minimumTakeCountdown),
        @"availableFrames":@(timing.remainingFrames),
        @"waitPerTakeFrames":@(PHOrbFishingWaitUpperFrames(board.spinnerColors,timing)),
        @"minimumRequiredFrames":minimumTime.valid ? @(minimumTime.requiredFrames) : (id)NSNull.null,
        @"minimumTimeFits":@(minimumTime.valid && minimumTime.fits)};
}

}

// Ordinary rules and fixed plans have separate cursors. Keep uncertain starts
// across changes of strategy or switch until a receipt or the next orb turn.
// A normal-to-normal transition retains its existing scheduling rules.
struct SoloSkillReceipts {
    uint8_t pending = 0, debugPending = 0;
    uint8_t blockedSlots(bool debug) const {
        return debug ? pending : debugPending;
    }
    bool blocks(NSUInteger slot, bool debug) const {
        return blockedSlots(debug) & (1u << slot);
    }
    void reserve(NSUInteger slot, bool debug) {
        pending |= 1u << slot;
        if (debug) debugPending |= 1u << slot;
    }
    void confirm(NSUInteger slot) {
        pending &= ~(1u << slot);
        debugPending &= ~(1u << slot);
    }
};

// 8P Auto state, grouped by lifetime. Each group is reset only by assigning
// {} (see -resetEightPlan, -resetEightTurn and the new-match branch of
// -startEightAutomatic:), so new fields are reset without touching call sites.
struct EightPlanState {
    NSArray *sequence = nil;     // ordered slots (1-based) to cast before solving
    NSUInteger cursor = 0;       // next rescue branch to evaluate on this board
    NSUInteger step = 0;         // confirmed casts within sequence
    bool guidePrepared = false;  // floor guide decision already made for this board
    bool guide = false;          // sequence came from the floor guide (not rescue)
};
struct EightTurnState {
    uint8_t attemptedSlots = 0;        // slots already cast this native turn
    // A preferred reserve search failed on this turn's board: output and
    // rescue keep the whole budget and the reserve turn is not retried.
    bool preparationDeclined = false;
};
struct EightPreparationState {
    NSDictionary *plan = nil, *trace = nil;
    bool active = false;    // the current search is the reserve (three-orb) route
    bool used = false;      // the single per-match reserve turn was committed
    bool awaiting = false;  // waiting for the next native turn to confirm it
    bool priority = false;  // pre-empted output on this board (preferBeforeOutput)
    unsigned searchMS = 0;  // budget reserved for the reserve search
};

@implementation PHOrbSession {
    id<PHOrbEngine> _engine;
    dispatch_queue_t _worker;
    unsigned _solverThreads, _solveFrameSamples;
    NSTimeInterval _solveLastFrame, _solveMaxFrameGap;
    std::shared_ptr<std::atomic_bool> _cancel;
    PHBattleFrame _frame;
    PHOrbSnapshot _live, _stable, _preview, _expected, _decisionState, _traceOrigin;
    PHOrbSnapshot _fishStepOrigin;
    PHOrbRoute _route;
    PHOrbSessionPhase _phase;
    NSString *_message, *_quality, *_goalMode;
    bool _thornComboPriority, _allowThornsWithHeartMatch, _allowThornFishing, _allowPoisonWithHeartFour, _diagonal, _assistRecoveryL, _ignoreComboAbsorb, _waitRequiredSkill;
    bool _allowCascadeShapes;
    bool _ignoreSkillCooldown;
    NSString *_cascadeShapeReason;
    NSUInteger _minimumTotalCombo;
    bool _assistAwaitingResult;
    double _assistCheckedAt, _enemyComboCheckedAt, _unmatchableCheckedAt;
    PHOrbSnapshot _assistReleased;
    NSDictionary *_assistTrace, *_unmatchableTrace;
    NSArray *_manualGoals;
    NSArray *_skillRules, *_historyRules, *_decisionRules;
    NSMutableArray *_automationLog;
    NSMutableArray<NSString *> *_ruleDecisions;
    NSMutableDictionary<NSNumber *, NSString *> *_unavailableReasons;
    NSMutableDictionary<NSNumber *, NSDictionary *> *_skillAttemptContexts;
    NSMutableArray<NSDictionary *> *_decisionContexts;
    NSMutableArray<NSDictionary *> *_skillUseHistory;
    NSMutableDictionary<NSNumber *, NSDictionary *> *_lastConfirmedSkillUses;
    NSDictionary *_requiredSkillStop;
    PHBattleIdentity _skillEvidenceIdentity;
    bool _skillEvidenceBound;
    NSUInteger _skillEvidenceBattle, _skillEvidenceTimingEpoch;
    NSDictionary *_goalPlan, *_recovery;
    NSDictionary *_profileLibrary, *_activeProfile;
    bool _stageSkillsOnly, _stageLightQuick;
    uint8_t _stageAvoidColors;
    NSUInteger _stageAbsorbRule;
    PHOrbSnapshot _stageAbsorbRefusal;
    uint16_t _requiredCooldownRules, _requiredWaitRules;
    PHOrbSnapshot _requiredCooldownRefusal;
    NSDictionary *_requiredWaitTrace;
    bool _stageTracksStop;
    PHBattleIdentity _stageStopIdentity;
    NSString *_stageStopReason;
    NSDictionary *_stageResumeProfile;
    PHOrbSnapshot _stageResumeOrigin;
    bool _stageResumeSkillsOnly;
    NSDictionary *_openingProfile, *_openingCooldownDebug;
    NSDictionary *_fixedProfile, *_fixedStage, *_fixedPending, *_fixedLastStop, *_fixedPreflight, *_fixedCooldownDebug;
    NSDictionary *_fixedOnceStep;
    PHOrbSnapshot _fixedOnceOrigin;
    PHOrbSolveOptions _fixedOnceOptions;
    NSString *_fixedOnceQuality;
    double _fixedOnceCheckedAt;
    bool _fixedOnceActive;
    NSString *_fixedVariant;
    NSMutableArray<NSDictionary *> *_fixedLoops;
    PHOrbSnapshot _fixedOrigin, _fixedTeam, _fixedBefore;
    NSUInteger _fixedWave, _fixedStageIndex, _fixedAction, _fixedPuzzles, _fixedLoopCursor, _fixedSlot;
    uint32_t _fixedPuzzleSkills;
    uint32_t _fixedOnce, _fixedGestureMS;
    bool _fixedConsumed, _fixedAcknowledged, _fixedPendingLoop, _fixedPartsGone, _fixedStall;
    NSMutableArray<NSDictionary *> *_openingLog;
    NSUInteger _openingStep;
    uint32_t _openingBoundSkill;
    uint8_t _temporaryMask;
    bool _openingInFlight, _openingAcknowledged, _openingStarted, _openingPuzzlePending, _openingManual;
    PHOrbSnapshot _openingBefore;
    NSDictionary *_searchTrace, *_lastFailedSearch, *_lastFishingSuccess, *_lastAssistRecoverySuccess, *_lastUnmatchableRecoverySuccess;
    NSDictionary *_lastSpinnerSuccess, *_lastSpinnerFailure, *_slowestSpinnerFailure;
    NSMutableArray<NSDictionary *> *_spinnerHistory;
    NSDictionary *_lastReadIssue;
    NSString *_liveReadReason;
    double _lastReadUptime;
    PHOrbSnapshot _observationState;
    NSDictionary *_enemyActionObservation;
    double _observationAt, _observationUptime, _observationDurationMS;
    PHBattleIdentity _dungeonIdentity;
    bool _dungeonBound, _dungeonCaptureRequested;
    double _dungeonCaptureAt;
    NSUInteger _dungeonCursor, _dungeonRefreshCursor, _dungeonDropped;
    NSArray *_dungeonFloors, *_dungeonMetadata;
    NSMutableDictionary *_dungeonPages, *_dungeonDefinitionSets;
    NSDictionary *_dungeonLastStop;
    NSMutableArray *_dungeonSamples;
    NSDictionary *_dungeonSampleKey;
    NSString *_dungeonTableSHA, *_dungeonStatus;
    NSMutableArray<NSDictionary *> *_onceReadinessHistory;
    NSDictionary *_onceReadinessKey;
    NSUInteger _boardTransitionFrames;
    NSMutableArray<NSDictionary *> *_executionHistory;
    bool _recordingExecution;
    PHOrbSolveOptions _solveOptions;
    unsigned _soloSupplementMS;
    NSUInteger _generation, _completed, _cancelled, _sentFrames, _confirmed;
    NSUInteger _target;
    uintptr_t _ownedOrb;
    double _now, _lastRead, _requestedAt, _stableAt, _previewAt, _startedAt, _stepAt, _sentAt, _frameAt, _executionElapsed;
    double _skillWindowWaitAt;
    bool _hasLive, _hasStable, _readQueued, _staged, _releaseStaged, _releaseComplete;
    bool _inputFault, _awaitingStart, _startSent, _oneShot, _oneShotBound, _smartOnceActive, _fourPuzzle;
    bool _uiReadiness, _countdownReadiness, _onceWatchRequested, _watchNextBoard;
    PHOrbSnapshot _oneShotOrigin;
    bool _fourStartWait,_fourRecoveryPending,_fourRecoveryAcknowledged,_fourPreparationDone;
    double _fourStartRemaining;
    uint8_t _fourStartFPS;
    bool _fourRecoveryRequested,_fourRouteRecovery,_fourRouteRecoveryAllowed;
    bool _fourRecoveryHealing;
    PHOrbSnapshot _fourReviewBoard;
    NSDictionary *_fourRecoveryFailure,*_fourRetryFallback;
    double _fourRetryBudgetLeft;
    PHOrbSnapshot _fourRecoveryBefore,_fourPrepared;
    unsigned _fourRecoverySlot;
    NSUInteger _fourRecoveryAttemptID;
    double _fourRecoveryAt,_fourSolveDeadline;
    NSDictionary *_fourRecoveryTrace,*_fourEnemyWait;
    bool _fourWaiting,_fourInputSent,_fourReviewAfterWait,_fourResubmitting,_fourWaitBeforePlan;
    bool _fourSawEnemyAnimation,_fourSawEnemyFinishing;
    uint8_t _fourEnemyDueMask;
    double _fourBoardAt,_fourBoardDeadline,_fourEnemyWaitAt;
    PHOrbSnapshot _fourBoardOrigin;
    NSMutableArray<NSDictionary *> *_fourBoardEvents;
    PHOrbAutoRunState _auto;
    PHOrbSnapshot _skillBefore;
    PHOrbSnapshot _unmatchableSkillRefusal;
    NSUInteger _unmatchableRefusalRule;
    bool _unmatchableRecoveryRequired;
    NSUInteger _skillRule, _decisionTurn, _recoveryTurn;
    NSUInteger _observedTurn, _decisionObservedTurn;
    NSUInteger _ruleLastUseTurns[PHOrbMaxSkillRules], _groupLastUseTurns[PHOrbMaxSkillGroups];
    NSDictionary *_historyTimingProfile;
    uint16_t _usedRules, _unavailableRules, _confirmedRules;
    uint16_t _assistFallbackRules, _confirmedAssistFallbackRules;
    uint8_t _usedSlots, _usedGroups, _confirmedGroups, _groupNext[PHOrbMaxSkillGroups];
    SoloSkillReceipts _soloReceipts;
    NSMutableSet<NSDictionary *> *_onceRules;
    PHBattleIdentity _historyIdentity;
    bool _historyBound, _historyResolve, _historyPuzzleStarted;
    bool _skillAcknowledged, _watchPlayerState;
    bool _eightTeamBound, _eightSkillPending, _eightSkillStarted, _eightBoardSubmitted;
    bool _eightSkillAcknowledged, _eightSkillSettled, _eightResuming, _eightDiscardSequence, _eightPausedResolve;
    PHOrbSnapshot _eightHistory, _eightSubmission, _eightSkillBefore, _eightSkillAfter, _eightLastObserved;
    NSDictionary *_eightHistoryProfile, *_eightLastStop;
    NSUInteger _eightResumes;
    PHOrbEightAutoStartState _eightAutoStart; // survives Stop and settings reloads
    bool _fishEntered;
    unsigned _donorExitFrames;
    NSUInteger _eightSlot;
    // Grouped by lifetime: assigning {} resets every field, including ones
    // added later, so a reset site cannot silently miss new state.
    EightPlanState _eightPlan;       // current board's skill plan
    EightTurnState _eightTurn;       // one native turn
    EightPreparationState _eightPrep; // one match (single reserve turn)
    std::array<uint8_t,100> _eightFloorSkillMask;
    std::array<bool,100> _eightFloorSubmitted;
    NSDictionary *_eightFirstPuzzle, *_eightFirstBlocked, *_eightLastBlocked;
}
- (instancetype)initWithEngine:(id<PHOrbEngine>)engine {
    if ((self = [super init])) {
        _eightFloorSkillMask = {}; _eightFloorSubmitted = {};
        _engine = engine;
        _worker = dispatch_queue_create("jp.padcheaper.orbs.solver", DISPATCH_QUEUE_SERIAL);
        _phase = PHOrbSessionPhase::Idle; _message = @"自己的操作階段可轉一次；單人與 8 人支援本場 Auto";
        _quality = @"balanced"; _goalMode = @"combo"; _manualGoals = @[]; _goalPlan = @{};
        _skillRules = @[]; _automationLog = [NSMutableArray array]; _onceRules = [NSMutableSet set];
        _recovery = PHOrbDefaultRecovery();
        _ruleDecisions = [NSMutableArray array]; _unavailableReasons = [NSMutableDictionary dictionary]; _decisionRules = @[];
        _skillAttemptContexts = [NSMutableDictionary dictionary];
        _skillUseHistory = [NSMutableArray array];
        _lastConfirmedSkillUses = [NSMutableDictionary dictionary];
        _requiredSkillStop = @{};
        _decisionContexts = [NSMutableArray array];
        _profileLibrary = PHOrbDefaultProfiles(); _activeProfile = @{};
        _openingLog = [NSMutableArray array];
        _searchTrace = @{}; _lastFailedSearch = @{}; _lastFishingSuccess = @{};
        _lastSpinnerSuccess = @{}; _lastSpinnerFailure = @{}; _spinnerHistory = [NSMutableArray array];
        _slowestSpinnerFailure = @{};
        _lastAssistRecoverySuccess = @{}; _lastUnmatchableRecoverySuccess = @{};
        _executionHistory = [NSMutableArray array];
        _assistTrace = @{}; _unmatchableTrace = @{};
        _lastReadIssue = @{};
        _liveReadReason = @""; _onceReadinessHistory = [NSMutableArray array];
    }
    return self;
}
- (BOOL)canSetIgnoreSkillCooldown {
    return ![self stageBusy] && PHOrbSoloSkillMode(_live) &&
        [_engine respondsToSelector:@selector(soloSkillIgnoringCooldown:request:expected:frame:probe:diagnostics:reason:)];
}
- (BOOL)configureIgnoreSkillCooldown:(NSNumber *)enabled {
    if (!SkillBoolean(enabled) || ![self canSetIgnoreSkillCooldown]) return NO;
    _ignoreSkillCooldown = enabled.boolValue;
    return YES;
}
// Only the solo Auto driver calls this. A manual handoff may already have
// consumed an opening step, so its native cooldown remains evidence to skip it.
- (PHOrbSkillResult)performSoloSkill:(NSUInteger)slot request:(PHOrbSkillRequest)request
    expected:(const PHOrbSnapshot *)expected probe:(BOOL)probe bodyChargeDeficit:(NSUInteger *)deficit
    diagnostics:(NSDictionary **)diagnostics reason:(NSString **)reason {
    if (deficit) *deficit = 0;
    if (diagnostics) *diagnostics = nil;
    if (probe && _soloReceipts.blocks(slot, _ignoreSkillCooldown)) {
        if (reason) *reason = @"本回合此位置的技能尚未確認，已停止固定計畫以免重播";
        return PHOrbSkillRejected;
    }
    if (_ignoreSkillCooldown && !(_phase == PHOrbSessionPhase::OpeningArming && _openingManual)) {
        if (!_auto.active() || _auto.eight() || !_auto.bound || !expected || !PHOrbSoloSkillMode(*expected) ||
            !PHBattleSameIdentity(&_auto.origin.identity, &expected->identity)) {
            if (reason) *reason = @"單人 Auto 戰鬥身分未確認，無法忽略技能 CD";
            return PHOrbSkillRejected;
        }
        NSDictionary *debug = nil;
        const auto result = [_engine soloSkillIgnoringCooldown:slot request:request expected:expected frame:_frame
            probe:probe diagnostics:&debug reason:reason];
        if (_activeProfile[@"fixedPlan"]) {
            _fixedCooldownDebug = [debug copy];
            // A failed readiness check can leave a temporary charge write
            // unverified even though it never intended to start a skill.
            if (probe && result == PHOrbSkillRejected && !CleanCooldownRefusal(result, debug)) {
                _fixedConsumed = true;
                _soloReceipts.reserve(slot, true);
            }
        }
        if (diagnostics) *diagnostics = [debug copy];
        return result;
    }
    if (probe) return [_engine fixedSkillReadiness:slot request:request expected:expected frame:_frame reason:reason];
    if (deficit && [_engine respondsToSelector:@selector(useSkill:request:expected:frame:bodyChargeDeficit:reason:)])
        return [_engine useSkill:slot request:request expected:expected frame:_frame bodyChargeDeficit:deficit reason:reason];
    return [_engine useSkill:slot request:request expected:expected frame:_frame reason:reason];
}
#include "PHOrbDungeonSession.inc"
#include "PHOrbUnmatchableSession.inc"
#include "PHOrbFixedSession.inc"
- (void)refreshBattleObservation:(BOOL)read active:(BOOL)active time:(NSTimeInterval)time {
    if (!read || !_frame.ready || !_frame.enabled || _live.identity.player != _frame.player ||
        _live.identity.epoch != _frame.epoch || !ObservationWindow(_live) || active || _oneShot ||
        (_live.automation.valid && _live.automation.busy)) {
        _observationState = {};
        _enemyActionObservation = nil;
        _observationState.observation.status = _live.multiplayer.kind != PHOrbMultiplayerNone ? PHOrbObservationMultiplayer :
            read ? PHOrbObservationTransition : PHOrbObservationUnavailable;
        _observationUptime = _observationDurationMS = 0;
        return;
    }
    if (![_engine respondsToSelector:@selector(observeBattle:)]) return;
    if (_observationState.observation.status == PHOrbObservationReady && !ObservationContextMatches(_observationState, _live)) {
        _observationState = {};
        _enemyActionObservation = nil;
        _observationState.observation.status = PHOrbObservationChanged;
        _observationUptime = _observationDurationMS = 0;
    }
    // Invalidating evidence must not reset the attempt clock. Rapid board,
    // skill or read-window changes cannot turn diagnostics into frame polling.
    if (_observationAt > 0 && time >= _observationAt && time - _observationAt < 0.75) return;
    [self captureDungeonPage:&_live time:time];
    const double started = NSProcessInfo.processInfo.systemUptime;
    PHOrbSnapshot captured = _live;
    [_engine observeBattle:&captured];
    _enemyActionObservation = nil;
    if (captured.observation.status == PHOrbObservationReady && [_engine respondsToSelector:@selector(observeEnemyActions:)])
        _enemyActionObservation = [_engine observeEnemyActions:&captured];
    _observationDurationMS = std::max(0.0, NSProcessInfo.processInfo.systemUptime - started) * 1000;
    _observationState = captured;
    _observationAt = time; _observationUptime = NSProcessInfo.processInfo.systemUptime;
    [self retainDungeonSample:&captured];
}
- (BOOL)executing {
    return PHOrbSessionExecuting(_phase);
}
// Derive active reads from their owners. A cancelled hold still needs the
// release frame, but no terminal path has to remember to clear a second flag.
- (BOOL)hasBoardRequest {
    return _auto.active() || _oneShot || [self executing] || _readQueued ||
        _phase == PHOrbSessionPhase::Solving || _phase == PHOrbSessionPhase::Preview;
}
- (BOOL)needsSkillTurnRead {
    return _historyBound && (AcceptedSkillTiming(_historyRules) || _soloReceipts.blockedSlots(_ignoreSkillCooldown));
}
- (BOOL)observingBattleProgress {
    if (_live.multiplayerDisabled) return YES; // The native latch needs a confirmed scene exit.
    if (_hasLive && (!_live.present || PHOrbBattleEnded(&_live))) return NO;
    if (_eightSkillPending || _eightBoardSubmitted || _eightTurn.attemptedSlots) {
        if (!_hasLive || PHOrbSameEightMatch(&_eightHistory, &_live)) return YES;
    }
    if (_hasLive && _live.multiplayer.kind != PHOrbMultiplayerNone) return NO;
    return _openingInFlight || _openingPuzzlePending || _stageResumeProfile || _fixedOnceStep ||
        (_historyBound && (_historyRules.count || _historyResolve || _soloReceipts.blockedSlots(_ignoreSkillCooldown)));
}
- (void)cancelWorker {
    ++_generation;
    if (_cancel) _cancel->store(true, std::memory_order_relaxed);
    _cancel.reset();
}
// A fishing route opens its one spinner cell to native input; -1 closes it.
- (void)openSpinnerCell:(NSInteger)cell {
    if ([_engine respondsToSelector:@selector(allowSpinnerEntry:)]) [_engine allowSpinnerEntry:cell];
}
- (void)clearRoute {
    _watchNextBoard = false;
    _route = {};
    _confirmed = _target = 0; _fishEntered = false; _donorExitFrames = 0;
    [self openSpinnerCell:-1];
    _startSent = _awaitingStart = false;
    _executionElapsed = 0;
    _recordingExecution = false;
}
// The previous profile stays visible after Stop. Only a current Auto run
// or a once explicitly following its fixed step can bind the next board.
- (BOOL)usesFixedOrActivityPlan {
    return _fixedOnceActive || (_auto.active() && (_activeProfile[@"fixedPlan"] || _activeProfile[@"activity"]));
}
// Shield turns waiting on a required skill keep their assembled goals. A
// fixed contract, recovery allocation or enemy damage bound needs its own
// evaluator and cannot be exchanged through this ordinary solo planner.
- (NSString *)hazardFishingEligibility:(const PHOrbSnapshot *)state requiredHearts:(unsigned)hearts steps:(unsigned)steps {
    if (_auto.eight() || _fourPuzzle || state->multiplayer.kind != PHOrbMultiplayerNone || state->identity.sourceMode ||
        !PHBattleIsSinglePlayer(state->identity.entryMode,state->identity.multiplayer)) return @"ordinary-solo-only";
    if ([self usesFixedOrActivityPlan] || _stageLightQuick || _stageAvoidColors || _stageSkillsOnly)
        return @"fixed-or-activity-contract";
    if (_preview.unmatchableRecovery.valid || [_goalPlan[@"unmatchableRecoveryActive"] boolValue])
        return @"unmatchable-recovery-ordinary-only";
    if ((_auto.active() && _assistRecoveryL && _preview.assistRecovery.turns) ||
        [_goalPlan[@"assistRecoveryActive"] boolValue] || [_goalPlan[@"assistRecoveryCandidates"] count] ||
        [_goalPlan[@"teamTurnRecovery"] boolValue]) return @"assist-multi-plan-required";
    if (_preview.enemyTurn.known || (_requiredWaitRules && ![_goalPlan[@"teamTurnTier"] isEqual:@"shield"]))
        return @"enemy-turn-bound";
    if (![_engine respondsToSelector:@selector(allowSpinnerEntry:)] || ![_engine respondsToSelector:@selector(allowHazardReturn:)])
        return @"hazard-return-unavailable";
    return HazardFishingEligibilityReason(*state,hearts,steps);
}

#include "PHOrbSkillEvidence.inc"
#include "PHOrbRequiredCooldownSession.inc"
#include "PHOrbSessionDiagnostics.inc"
#include "PHOrbAssistSession.inc"
#include "PHOrbEnemyComboSession.inc"
#include "PHOrbEightSession.inc"
#include "PHOrbFourSession.inc"
#include "PHOrbAutoLifecycle.inc"
#include "PHOrbAutomationSession.inc"
- (BOOL)configureSolverThreads:(NSNumber *)threads {
    if ([self stageBusy] || ![threads isKindOfClass:NSNumber.class] || ![PHOrbSolverThreadChoices() containsObject:threads]) return NO;
    if (threads.unsignedIntValue == _solverThreads) return YES;
    _solverThreads = threads.unsignedIntValue;
    if (_phase == PHOrbSessionPhase::Preview) {
        [self cancelWorker];
        [self clearRoute];
        _hasStable = false;
        [self setIdleNotice:@"求路執行緒上限已變更，請重新讀盤"];
    }
    return YES;
}
- (BOOL)configureQuality:(NSString *)quality {
    if (!quality) return NO;
    return [self configureSettings:@{@"quality":quality, @"mode":_goalMode, @"goals":_manualGoals, @"rules":_skillRules,
        @"recovery":_recovery, @"thornComboPriority":@(_thornComboPriority),
        @"allowThornsWithHeartMatch":@(_allowThornsWithHeartMatch), @"allowThornFishing":@(_allowThornFishing),
        @"allowPoisonWithHeartFour":@(_allowPoisonWithHeartFour), @"diagonal":@(_diagonal), @"allowCascadeShapes":@(_allowCascadeShapes),
        @"assistRecoveryL":@(_assistRecoveryL), @"ignoreComboAbsorb":@(_ignoreComboAbsorb),
        @"waitRequiredSkill":@(_waitRequiredSkill), @"minimumTotalCombo":@(_minimumTotalCombo)}];
}
- (BOOL)configureSettings:(NSDictionary *)settings {
    NSDictionary *canonical = PHOrbCanonicalSettings(settings);
    if (!canonical || _auto.active() || _oneShot || _fourRecoveryPending || _fourRecoveryRequested || [self executing] || _inputFault) return NO;
    if ([_quality isEqual:canonical[@"quality"]] && [_goalMode isEqual:canonical[@"mode"]] &&
        [_manualGoals isEqual:canonical[@"goals"]] && [_skillRules isEqual:canonical[@"rules"]] &&
        [_recovery isEqual:canonical[@"recovery"]] && _thornComboPriority == [canonical[@"thornComboPriority"] boolValue] &&
        _allowThornsWithHeartMatch == [canonical[@"allowThornsWithHeartMatch"] boolValue] &&
        _allowThornFishing == [canonical[@"allowThornFishing"] boolValue] &&
        _allowPoisonWithHeartFour == [canonical[@"allowPoisonWithHeartFour"] boolValue] &&
        _allowCascadeShapes == [canonical[@"allowCascadeShapes"] boolValue] &&
        _diagonal == [canonical[@"diagonal"] boolValue] && _assistRecoveryL == [canonical[@"assistRecoveryL"] boolValue] &&
        _ignoreComboAbsorb == [canonical[@"ignoreComboAbsorb"] boolValue] &&
        _waitRequiredSkill == [canonical[@"waitRequiredSkill"] boolValue] &&
        _minimumTotalCombo == [canonical[@"minimumTotalCombo"] unsignedIntegerValue]) return YES;
    [self cancelWorker];
    [self loadSettings:canonical];
    _readQueued = _hasStable = false;
    [self setIdleNotice:@"求路設定已變更，請重新讀盤"];
    return YES;
}
- (void)loadSettings:(NSDictionary *)settings {
    _quality = [settings[@"quality"] copy]; _goalMode = [settings[@"mode"] copy];
    _manualGoals = settings[@"goals"]; _goalPlan = @{}; [self clearRoute];
    _solveOptions = OptionsForQuality(_quality);
    _thornComboPriority = [settings[@"thornComboPriority"] boolValue];
    _solveOptions.thornComboPriority = _thornComboPriority;
    _allowThornsWithHeartMatch = [settings[@"allowThornsWithHeartMatch"] boolValue];
    _solveOptions.allowThornsWithHeartMatch = _allowThornsWithHeartMatch;
    _allowThornFishing = [settings[@"allowThornFishing"] boolValue];
    _solveOptions.allowThornFishing = _allowThornFishing;
    _allowPoisonWithHeartFour = [settings[@"allowPoisonWithHeartFour"] boolValue];
    _solveOptions.allowPoisonWithHeartFour = _allowPoisonWithHeartFour;
    _diagonal = [settings[@"diagonal"] boolValue];
    _solveOptions.diagonal = _diagonal;
    _allowCascadeShapes = [settings[@"allowCascadeShapes"] boolValue];
    _cascadeShapeReason = _allowCascadeShapes ? @"awaiting-board" : @"disabled";
    _assistRecoveryL = [settings[@"assistRecoveryL"] boolValue];
    _ignoreComboAbsorb = [settings[@"ignoreComboAbsorb"] boolValue];
    _waitRequiredSkill = [settings[@"waitRequiredSkill"] boolValue];
    _minimumTotalCombo = [settings[@"minimumTotalCombo"] unsignedIntegerValue];
    _skillRules = settings[@"rules"];
    _recovery = settings[@"recovery"];
    // Keep the last run's decisions with their captured rules. Idle runtime
    // reloads can restore common settings after an automatically chosen
    // profile stops; they must not erase the reason the run stopped.
    _recoveryTurn = 0;
    [self refreshPlayerStateWatch];
}
// Derived from the loaded rules only. 8-player Auto clears it for its own run;
// every solo start recomputes it so that clearing never outlives the match.
- (void)refreshPlayerStateWatch {
    _watchPlayerState = [_recovery[@"hpAtMost"] unsignedIntegerValue] > 0;
    for (NSDictionary *rule in _skillRules) if ([rule[@"enabled"] boolValue])
        _watchPlayerState |= [rule[@"hpAtMost"] unsignedIntegerValue] > 0 || [rule[@"required"] boolValue] ||
            (rule[@"status"] && ![rule[@"status"] isEqual:@"none"]);
}
- (BOOL)configureProfiles:(NSDictionary *)library {
    if (!PHOrbProfilesValid(library) || _auto.active() || _oneShot || _fourRecoveryPending || _fourRecoveryRequested || [self executing] || _inputFault) return NO;
    if ([_profileLibrary isEqual:library]) return YES;
    NSData *data = [NSJSONSerialization dataWithJSONObject:library options:0 error:NULL];
    NSDictionary *saved = data ? [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL] : nil;
    if (!saved) return NO;
    [self cancelWorker]; _profileLibrary = saved; _activeProfile = @{};
    // Countdown auto-start needs board reads even while the orb page is closed.
    _countdownReadiness = [saved[@"eightAutoStart"] boolValue];
    if (!_countdownReadiness) _eightAutoStart.observe(_live, false);
    [self clearRoute]; _readQueued = _hasStable = false;
    [self setIdleNotice:@"策略已儲存；按開始時核對隊伍與關卡"];
    return YES;
}
- (void)setIdleNotice:(NSString *)notice {
    if (_phase == PHOrbSessionPhase::Stopped && [self stageStopReasonForEntry:&_live.identity]) return;
    _phase = PHOrbSessionPhase::Idle; _message = notice;
}
- (void)monitorReadiness {
    _uiReadiness = true;
}
- (void)stopReadinessMonitoring {
    _uiReadiness = false;
    // Closing the last UI may precede the native release acknowledgment.
    _onceWatchRequested = _watchNextBoard = false;
}
- (void)queueRead {
    if (_auto.active() || _oneShot || _fourRecoveryPending || _fourRecoveryRequested || [self executing] || _inputFault || _openingInFlight) return;
    [self cancelWorker];
    [_engine armMultiplayerOnce:NO];
    // A direct read is an explicit request to observe the next local board.
    // The UI close path clears it before the native release is acknowledged.
    _onceWatchRequested = true;
    _readQueued = true; _hasStable = false; _requestedAt = _now;
    [self clearRoute]; _goalPlan = @{}; _phase = PHOrbSessionPhase::Reading; _message = @"等待盤面穩定…";
}
- (void)queueOnce {
    if (_auto.active() || _oneShot || _fourRecoveryPending || _fourRecoveryRequested || [self executing] || _inputFault || _openingInFlight || !_frame.ready || !_frame.enabled) return;
    // Bind at the tap, using a fresh read even when the UI status is old.
    // An ineligible multiplayer tap must never wait for another player's turn.
    PHOrbSnapshot current{}; NSString *reason = nil;
    const BOOL follows = [_profileLibrary[@"onceFollowsTemplate"] boolValue];
    const BOOL smart = [_profileLibrary[@"onceSmartPlanning"] boolValue];
    const BOOL read = smart ? [self readSmartOnceState:&current frame:_frame reason:&reason] :
        follows ? [_engine readAutomation:&current frame:_frame reason:&reason] : [_engine read:&current frame:_frame reason:&reason];
    _hasLive = read; _live = current;
    _liveReadReason = [reason copy] ?: @""; _lastReadUptime = NSProcessInfo.processInfo.systemUptime;
    if (!read || !current.valid || !current.present || current.multiplayerDisabled) {
        [self queueStop:reason ?: @"目前盤面無法確認，未排入轉一次"]; return;
    }
    const bool multiplayer = !PHBattleIsSinglePlayer(current.identity.entryMode, current.identity.multiplayer);
    if (smart && !PHOrbSmartPlanningMode(&current)) {
        [self queueStop:@"智慧單次支援一般單人與 3／4 人；8 人請使用嚴格設定"]; return;
    }
    // Skill seals/limits can close the skill window while ordinary dragging
    // remains legal. Smart once uses no skills and needs the board window.
    if (smart && (!PHOrbCanPreview(&current) || !current.automation.valid || current.automation.busy ||
        !current.automation.statusKnown || (current.multiplayer.kind!=PHOrbMultiplayerFour &&
        (!current.automation.hpKnown || !current.automation.hp || current.automation.hp > current.automation.maximumHP)))) {
        [self queueStop:@"智慧攻守：目前隊伍、HP 或操作窗口未能確認，未開始轉珠"]; return;
    }
    if (follows) {
        if (multiplayer || current.multiplayer.kind != PHOrbMultiplayerNone || current.identity.sourceMode != 0 || !_fixedOnceStep) {
            [self queueStop:@"跟隨模板：沒有本場單人固定攻略已確認的待轉步驟。可切換至「嚴格設定」。"]; return;
        }
        _fixedOnceActive = true;
        if (![self checkFixedOnce:&current beforeTouch:YES]) return;
        NSDictionary *profile = PHOrbResolveProfile(_profileLibrary,&current)[@"profile"];
        if (![profile isEqual:_fixedProfile]) { _fixedOnceStep = nil; [self queueStop:@"跟隨模板：目前策略與停下的固定攻略不符，未轉珠"]; return; }
    }
    if (multiplayer && !PHOrbCanPreview(&current)) {
        [self queueStop:reason ?: @"尚未輪到自己或盤面未穩定；請在自己的操作窗口再按轉一次"]; return;
    }
    if (multiplayer && TimeAvailable(current) <= ArmDelay + TimeMargin + StepDuration(current)) {
        [self queueStop:@"多人剩餘時間不足，未排入轉一次"]; return;
    }
    if (multiplayer && !smart && [_goalMode isEqual:@"leaders"]) {
        NSDictionary *plan = PHOrbPlanForLeaders(&current);
        if (![plan[@"available"] boolValue]) { [self queueStop:plan[@"message"]]; return; }
    }
    [self queueRead];
    _oneShot = _oneShotBound = true; _oneShotOrigin = current; _fixedOnceActive = follows; _smartOnceActive = smart; _fourPuzzle=false;
    _fourSolveDeadline=0;
    [_engine armMultiplayerOnce:multiplayer];
    _message = multiplayer ? [NSString stringWithFormat:@"%@：只執行本機這一盤，求路完成後轉一次", MultiplayerModeName(current.multiplayer.kind)] :
        follows ? [NSString stringWithFormat:@"跟隨模板：B%lu · %@，只轉這一盤",(unsigned long)_fixedWave+1,_fixedStage[@"id"]] :
        smart ? @"智慧攻守：依當回合隊伍規劃，只轉這一盤" : @"轉一次：等待盤面穩定，求路成功後執行";
}
- (BOOL)readSmartOnceState:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    if ([_engine respondsToSelector:@selector(readSmartOnce:frame:reason:)])
        return [_engine readSmartOnce:state frame:frame reason:reason];
    // Legacy/mock engines may retain their solo reader. Never infer multiplayer
    // support from a reader that deliberately omits its team evidence.
    return [_engine readAutomation:state frame:frame reason:reason] && state->multiplayer.kind==PHOrbMultiplayerNone;
}
- (BOOL)validateSmartOnce:(const PHOrbSnapshot *)state beforeTouch:(BOOL)beforeTouch {
    if (!_smartOnceActive) return YES;
    if (!_oneShot || !_oneShotBound || !PHOrbSmartPlanningMode(state) ||
        (state->multiplayer.kind!=PHOrbMultiplayerNone && !PHOrbMultiplayerWindow(state)) ||
        !PHOrbSameTurn(&_oneShotOrigin,state) || !state->automation.valid || state->automation.busy || state->boardTransition ||
        !PHOrbSameLeaders(&_oneShotOrigin,state) || !PHOrbSameSkillState(&_oneShotOrigin.automation,&state->automation) ||
        !PHOrbSamePlayerState(&_oneShotOrigin,state) ||
        (beforeTouch && (!PHOrbCanPreview(state) || !PHOrbSameAutomation(&_oneShotOrigin,state)))) {
        [self queueStop:@"智慧攻守：回合、隊伍、HP 或技能狀態已改變，請重新按轉一次"]; return NO;
    }
    return YES;
}
- (void)queueExecute:(NSUInteger)generation {
    if (_phase != PHOrbSessionPhase::Preview || generation != _generation || !_frame.enabled || _inputFault || !_route.goalsMet || !_route.hazardsSafe) return;
    if (!PHBattleIsSinglePlayer(_preview.identity.entryMode, _preview.identity.multiplayer) &&
        !(_auto.eight() && PHOrbSameEightMatch(&_auto.origin,&_preview)) &&
        (!_oneShot || !_oneShotBound || !PHOrbSameTurn(&_oneShotOrigin, &_preview))) {
        [self queueStop:@"多人預覽不能直接執行；請在自己的操作窗口按轉一次重新讀盤"]; return;
    }
    if (_now - _previewAt > PreviewLifetime || !_hasLive || !PHOrbCanPreview(&_live) || !SamePosition(_live, _preview)) {
        [self queueStop:@"盤面或回合已改變，請重新讀盤"];
        return;
    }
    if (_solveOptions.allowCascadeShapes && !_solveOptions.cascadeRefillPossible && !PHOrbSameNoSkyfall(&_preview,&_live)) {
        [self queueStop:@"無天降來源已改變，請重新讀盤確認盤內掉落形狀"]; return;
    }
    if (!HasRouteTime(_live, _route, ArmDelay)) {
        _message = @"操作時間不足，請重新讀盤取得較短路徑";
        if (_oneShot || _auto.active()) [self queueStop:_message];
        return;
    }
    if (_route.fishing && !FishingTimingUnchanged(_live,_preview)) {
        [self queueStop:@"連續撈珠的轉轉色表或時間資料已改變，請重新讀盤"]; return;
    }
    if (_route.fishing) {
        NSString *eligibility = _route.hazardTakeColors[0] ?
            [self hazardFishingEligibility:&_live requiredHearts:[_goalPlan[@"recoveryInventory"][@"requiredTakes"] unsignedIntValue]
                steps:_solveOptions.steps] :
            FishingEligibilityReason(_live,_oneShot && _oneShotBound && PHOrbSameTurn(&_oneShotOrigin,&_live),
                _auto.active(),_route.fishingExchangeCount);
        if (![eligibility isEqual:@"eligible"]) {
            [self queueStop:@"撈珠的模式、操作窗口或剩餘時間已改變，請重新讀盤"]; return;
        }
    }
    if (_smartOnceActive && ![self validateSmartOnce:&_live beforeTouch:YES]) return;
    if ((_smartOnceActive || [_goalPlan[@"leaderSource"] isEqual:@"current-team"]) && ![self validateAssistRecovery:&_live]) return;
    if (![self hasThornBudget:&_live]) {
        [self queueStop:@"荊棘路徑的 HP 或待結算傷害已改變，請重新求路"]; return;
    }
    if (_auto.eight()) {
        if (!PHOrbSameEightTeam(&_live.eight,&_preview.eight) || !PHOrbSameEnemyCombo(&_live.enemyCombo,&_preview.enemyCombo)) {
            [self queueStop:@"8 人求路後技能或吸收狀態已改變，已停止"]; return;
        }
        [_engine armMultiplayerOnce:YES]; // Fresh lease for this board only.
    }
    _expected = _preview; _target = _confirmed = 0; _ownedOrb = 0; _fishEntered = false; _donorExitFrames = 0;
    [self openSpinnerCell:_route.fishing ? NSInteger(_route.fishCell) : -1];
    _awaitingStart = true; _startSent = false; _phase = PHOrbSessionPhase::Arming; _requestedAt = _now;
    _message = _auto.active() ? [NSString stringWithFormat:@"連續第 %lu 回合 · 準備轉珠；點浮動「停止」可中斷", (unsigned long)_auto.turn] :
        @"準備執行一次；點浮動「停止」即可中斷";
}
- (BOOL)hasThornBudget:(const PHOrbSnapshot *)state {
    if (!_route.thornContacts) return YES;
    PHOrbSolveOptions options = _solveOptions; options.thorns = state->thorns;
    if (!PHOrbReadGoals(_goalPlan[@"goals"], &options.goals)) return NO;
    ApplyPlannedGoalScope(_goalPlan, options.goals);
    PHOrbEvaluation evaluation{}; uint32_t damage = 0; uint8_t contacts = 0;
    return PHOrbEvaluateRoute(state->board, _route, options, evaluation, damage, contacts) &&
        evaluation.goalsMet && evaluation.hazardsSafe && contacts == _route.thornContacts;
}
- (void)beginSolve {
    // Verified team fallback calls beginSolveWithTeamFallback directly. A new
    // puzzle starts here, including after a skill changes the board.
    _soloSupplementMS = PHOrbSoloRetryMilliseconds;
    [self beginSolveWithTeamFallback:nil];
}
- (NSString *)nextTeamTurnTier {
    NSString *tier = _goalPlan[@"teamTurnTier"];
    const auto &leader = _preview.assistRecovery;
    if (![_goalPlan[@"teamTurnLeaderRequired"] boolValue] || [tier isEqual:@"shield"]) return nil;
    const BOOL shield = leader.leaderShieldKnown && !leader.leaderShieldUnavailable;
    const BOOL distinctAttack = !shield || leader.leaderMinimumTotalCombo != leader.leaderShieldMinimumCombo ||
        ![PHOrbGoalsJSON(&leader.leaderGoals) isEqual:PHOrbGoalsJSON(&leader.leaderShieldGoals)];
    const BOOL recipeAddsGoals = [_goalPlan[@"teamTurnGoalLimit"] boolValue] ||
        _minimumTotalCombo > leader.leaderMinimumTotalCombo || [_goalPlan[@"teamTurnRecipeAddsGoals"] boolValue];
    const BOOL separateAttack = leader.leaderAttackGoalsKnown && (shield || leader.leaderShieldUnavailable) &&
        (leader.leaderShieldUnavailable || leader.leaderGoalOverflow || leader.leaderMinimumTotalCombo!=leader.leaderAttackMinimumCombo ||
        ![[NSSet setWithArray:PHOrbGoalsJSON(&leader.leaderGoals)] isEqualToSet:[NSSet setWithArray:PHOrbGoalsJSON(&leader.leaderAttackGoals)]]);
    if ([tier isEqual:@"recipe"] && leader.leaderAttackFloorKnown && !leader.leaderAttackUnavailable && !leader.leaderShieldUnavailable &&
        (leader.leaderGoals.count || leader.leaderMinimumTotalCombo) && recipeAddsGoals)
        return @"leader-attack";
    if (separateAttack && _preview.multiplayer.kind==PHOrbMultiplayerNone && ![tier isEqual:@"unshielded-attack"]) return @"unshielded-attack";
    if (shield && (distinctAttack || [tier isEqual:@"unshielded-attack"] || ([tier isEqual:@"recipe"] && recipeAddsGoals))) return @"shield";
    return nil;
}
- (BOOL)tryNextTeamTurnPlan:(NSString *)status goals:(NSArray *)goals {
    if ([self tryNextFourPlan:status goals:goals]) return YES;
    if ((!_auto.active() && !_smartOnceActive) || _auto.eight() || _fixedOnceActive || _requiredWaitRules ||
        _preview.multiplayer.kind==PHOrbMultiplayerFour ||
        (!_smartOnceActive && (_activeProfile[@"fixedPlan"] || _activeProfile[@"activity"])) ||
        !PHOrbCanPreview(&_live) || !PHOrbSameAutomation(&_preview,&_live)) return NO;
    NSString *next = [self nextTeamTurnTier];
    if (!next) return NO;
    NSDictionary *fallback = @{};
    PHOrbGoalSet failedGoals{};
    if (_preview.multiplayer.kind == PHOrbMultiplayerNone && [_searchTrace[@"generation"] isEqual:@(_generation)] &&
        PHOrbReadGoals(goals,&failedGoals)) {
        ApplyPlannedGoalScope(_goalPlan,failedGoals);
        fallback = TeamTurnFallbackTrace(_searchTrace,_goalPlan[@"teamTurnTier"] ?: @"recipe",status,_preview.board,failedGoals);
    }
    [self beginSolveWithTeamFallback:@{@"tier":next, @"status":status, @"goals":goals ?: @[],
        @"fallback":fallback, @"threat":_goalPlan[@"teamTurnThreat"] ?: @{},
        @"signature":@(_preview.assistRecovery.leaderSignature)}];
    return YES;
}
- (void)beginSolveWithTeamFallback:(NSDictionary *)failedAttack {
    const bool deferredFourFallback=!failedAttack && _fourPuzzle && _fourRetryFallback;
    if (deferredFourFallback) {
        failedAttack=_fourRetryFallback; _fourRetryFallback=nil;
    }
    if (_auto.active() || _smartOnceActive) [self cancelWorker]; // Each retry has its own UI/worker generation.
    // Progress belongs to the candidate below, not the previously executed
    // route. Clear it even when planning or the new search fails.
    [self clearRoute];
    _readQueued = false; _preview = _live;
    if (_smartOnceActive && ![self validateSmartOnce:&_preview beforeTouch:YES]) return;
    if (_fixedOnceActive && ![self checkFixedOnce:&_preview beforeTouch:YES]) return;
    const bool fixedBoard = _fixedOnceActive || (_auto.active() && _activeProfile[@"fixedPlan"]);
    const bool smartFour = _smartOnceActive && _preview.multiplayer.kind == PHOrbMultiplayerFour;
    const bool assistForBoard = !_smartOnceActive && (fixedBoard ? [_fixedStage[@"board"][@"assistRecoveryL"] boolValue] : _assistRecoveryL);
    const bool healingForBoard = (_auto.active() || _fixedOnceActive || _smartOnceActive) && !_auto.eight() &&
        (_smartOnceActive || !_activeProfile[@"activity"]) && PHOrbSmartPlanningMode(&_preview) &&
        (_preview.multiplayer.kind==PHOrbMultiplayerNone || _smartOnceActive);
    _preview.assistRecovery = {};
    _goalPlan = (smartFour && (_fourPuzzle || ![_goalMode isEqual:@"manual"])) ?
        @{@"available":@YES,@"goals":@[],@"message":@"4P 本機固定隊長",@"warning":@"",@"leaders":@[]} :
        [_goalMode isEqual:@"leaders"] ? PHOrbPlanForLeaders(&_preview) :
        @{@"available":@YES, @"goals":[_goalMode isEqual:@"manual"] ? _manualGoals : @[],
          @"message":PHOrbGoalsDescription([_goalMode isEqual:@"manual"] ? _manualGoals : @[]), @"warning":@"", @"leaders":@[]};
    const bool missingLeaders = !fixedBoard && !_auto.eight() && [_goalPlan[@"leaderSource"] isEqual:@"unindexed"];
    if (missingLeaders && !_auto.active() && !_smartOnceActive && !_preview.automation.valid) {
        // A strict preview/once normally has only the board. Bind fresh team
        // evidence to that same board without opting into smart turn retries.
        PHOrbSnapshot fresh{};
        if ([_engine readAutomation:&fresh frame:_frame reason:nil] && fresh.automation.valid &&
            PHOrbCanPreview(&fresh) && SamePosition(fresh,_preview)) {
            _live = fresh;
            _preview = fresh;
            _preview.assistRecovery = {};
        }
    }
    _preview.enemyTurn = {};
    _preview.unmatchableRecovery = {};
    _unmatchableTrace = @{};
    if (!_auto.eight()) _preview.enemyCombo = {};
    NSString *quality = _fixedOnceActive ? _fixedOnceQuality : _quality;
    PHOrbSolveOptions options = OptionsForQuality(quality);
    options.threads = _solverThreads;
    options.fixedBoard.forbiddenMatchColors = _stageAvoidColors;
    options.thorns = _preview.thorns;
    options.thornComboPriority = _fixedOnceActive ? _fixedOnceOptions.thornComboPriority : _thornComboPriority;
    options.allowThornsWithHeartMatch = _fixedOnceActive ? _fixedOnceOptions.allowThornsWithHeartMatch : _allowThornsWithHeartMatch;
    options.allowThornFishing = (_fixedOnceActive ? _fixedOnceOptions.allowThornFishing : _allowThornFishing) && PHBattleIsSinglePlayer(_preview.identity.entryMode,_preview.identity.multiplayer);
    options.allowPoisonWithHeartFour = _fixedOnceActive ? _fixedOnceOptions.allowPoisonWithHeartFour : _allowPoisonWithHeartFour;
    options.diagonal = _fixedOnceActive ? _fixedOnceOptions.diagonal : _diagonal;
    // Capture the effective budget even for one-shot searches. Automation HP
    // may be unavailable, and live HP after leaving the dungeon is unrelated.
    if (!PHBattleIsSinglePlayer(_preview.identity.entryMode,_preview.identity.multiplayer)) options.thorns = {};
    _solveOptions = options;
    _traceOrigin = _preview;
    _cascadeShapeReason = _allowCascadeShapes ? @"planning" : @"disabled";
    _searchTrace = @{@"schema":@2, @"generation":@(_generation), @"status":@"planning", @"solverStarted":@NO,
        @"goalMode":_fourPuzzle ? @"four-player-team" : _goalMode, @"leadersValid":@(_preview.leadersValid),
        @"leaderNumbers":@[@(_preview.leaderNumbers[0]), @(_preview.leaderNumbers[1])],
        @"leaderContext":LeaderTrace(_preview),
        @"scope":_auto.active() ? @"continuous" : _oneShot ? @"once" : @"preview",
        @"multiplayer":MultiplayerTrace(_preview),
        @"turn":@(_auto.active() ? _auto.turn : 0), @"observedTurn":@(_observedTurn), @"wave":@(_preview.wave),
        @"dungeon":@(_preview.identity.dungeon), @"floor":@(_preview.identity.floor),
        @"board":BoardTrace(_preview.board), @"quality":quality,
        @"timing":MoveTimingTrace(_preview),
        @"playerState":@{@"hpKnown":@(_preview.automation.valid && _preview.automation.hpKnown),
            @"hp":_preview.automation.valid && _preview.automation.hpKnown ? @(_preview.automation.hp) : NSNull.null,
            @"maximumHP":_preview.automation.valid && _preview.automation.hpKnown ? @(_preview.automation.maximumHP) : NSNull.null,
            @"statusKnown":@(_preview.automation.valid && _preview.automation.statusKnown),
            @"effects":_preview.automation.valid && _preview.automation.statusKnown ? @(_preview.automation.playerEffects) : NSNull.null,
            @"postPlayerHPKnown":@NO, @"survivalKnown":@NO},
        @"fixedPlan":fixedBoard ? [self fixedProgressTrace] : @{}, @"onceFollowsTemplate":@(_fixedOnceActive), @"onceSmartPlanning":@(_smartOnceActive),
        @"thornComboPriority":@(options.thornComboPriority),
        @"allowThornsWithHeartMatch":@(options.allowThornsWithHeartMatch), @"allowThornFishing":@(options.allowThornFishing), @"thorns":ThornBudgetTrace(options),
        @"allowPoisonWithHeartFour":@(options.allowPoisonWithHeartFour), @"diagonal":@(options.diagonal),
        @"ignoreComboAbsorb":@(_ignoreComboAbsorb)};
    _skillWindowWaitAt = 0;
    if (smartFour && (_fourPuzzle || [self fourFallbackEnabled]) && !_fourSolveDeadline) {
        const double room=MultiplayerSearchRoom(_preview,_fourPuzzle);
        const double saved=deferredFourFallback ? _fourRetryBudgetLeft : 1.0;
        const double seconds=std::max(0.0,std::min({1.0,saved,double(options.milliseconds)/1000,room}));
        _fourSolveDeadline=NSProcessInfo.processInfo.systemUptime+seconds;
    }
    // Capture before temporary base-goal selection so HP recovery and enemy
    // Combo proofs are computed from the actual recovery-turn goals.
    if ((_auto.active() || _fixedOnceActive) && !_auto.eight() && assistForBoard) {
        if (![self captureAssistRecovery:&_preview]) {
            NSMutableDictionary *plan = [_goalPlan mutableCopy];
            plan[@"available"] = @NO; plan[@"message"] = _message;
            plan[@"assistRecoveryMessage"] = _message; plan[@"assistRecoveryBlocker"] = @"state-unavailable";
            _goalPlan = [plan copy];
            [self recordPlanningStatus:@"assist-unavailable" reason:_message]; return;
        }
    } else if (healingForBoard || (missingLeaders && _preview.automation.valid)) {
        // Auto's optional estimate keeps its old fallback. Explicit smart
        // once requires live team evidence instead of silently acting strict.
        const BOOL captured = [self readAssistRecovery:&_preview reason:nil];
        if (_smartOnceActive && (!captured || !_preview.assistRecovery.leaderSignature)) {
            NSMutableDictionary *plan = [_goalPlan mutableCopy]; plan[@"available"] = @NO;
            plan[@"message"] = @"智慧攻守：隊長、有效覺醒或回血來源無法確認"; _goalPlan = [plan copy];
            [self recordPlanningStatus:@"team-evidence-unavailable" reason:@"智慧攻守：隊長、有效覺醒或回血來源無法確認"];
            [self queueStop:@"智慧攻守：隊長、有效覺醒或回血來源無法確認，未轉珠"]; return;
        }
    }
    if (missingLeaders && _preview.assistRecovery.valid) _goalPlan = PHOrbPlanForLeaders(&_preview);
    if (_smartOnceActive && ([_goalMode isEqual:@"manual"] || _minimumTotalCombo)) {
        NSMutableDictionary *plan=[_goalPlan mutableCopy];
        plan[@"teamTurnPreserveRequiredGoals"]=@YES;
        _goalPlan=[plan copy];
    }
    if (fixedBoard) {
        if (![self prepareUnmatchableRecovery:&_preview]) {
            _goalPlan=@{@"available":@NO,@"goals":@[],@"message":_message ?: @"不可消回復資料未確認"};
            [self recordPlanningStatus:@"unmatchable-recovery-unavailable" reason:_message]; return;
        }
        _goalPlan = [self fixedBoardPlan:&options];
    } else if (_auto.eight()) {
        _goalPlan = [self planEightBoard:&_preview options:&options];
    }
    if (healingForBoard && !fixedBoard) {
        if (smartFour && !failedAttack && [self fourFallbackEnabled]) {
            const auto &e=_preview.assistRecovery;
            const auto issue=PHOrbInspectInventory(_preview.board,e.leaderGoals).kind;
            const bool shortage=issue==PHOrbInventoryKind::ShapeOrbs || issue==PHOrbInventoryKind::GoalCapacity ||
                issue==PHOrbInventoryKind::MatchRule || issue==PHOrbInventoryKind::ShapeMatchRule;
            // Native total-Combo bonuses/debits are applied by the separate
            // planner below; raw counts alone cannot refute those bonuses.
            if (e.leaderGoalsKnown && (e.leaderAttackUnavailable || e.leaderShieldUnavailable || shortage)) {
                const bool attack=e.leaderAttackGoalsKnown && !e.leaderAttackUnavailable &&
                    PHOrbInspectInventory(_preview.board,e.leaderAttackGoals).kind==PHOrbInventoryKind::None;
                failedAttack=@{@"tier":attack ? @"four-attack" : @"four-combo",@"status":
                    (e.leaderAttackUnavailable || e.leaderShieldUnavailable) ? @"activation-unavailable" : @"inventory-shortage",
                    @"goals":PHOrbGoalsJSON(&e.leaderGoals),@"signature":@(e.leaderSignature)};
            }
        }
        if (_requiredWaitRules && ![self validateRequiredCooldown:&_preview]) return;
        if (failedAttack) {
            if (!_preview.assistRecovery.valid || !_preview.assistRecovery.leaderSignature ||
                _preview.assistRecovery.leaderSignature != [failedAttack[@"signature"] unsignedLongLongValue]) {
                NSString *reason = @"重新求路時隊長發動來源已改變，已停止";
                [self recordPlanningStatus:@"leader-source-changed" reason:reason];
                [self queueStop:reason]; return;
            }
            NSMutableDictionary *plan = [_goalPlan mutableCopy];
            plan[@"teamTurnTier"] = failedAttack[@"tier"];
            plan[@"teamTurnAttackStatus"] = failedAttack[@"status"];
            plan[@"teamTurnAttackGoals"] = failedAttack[@"goals"];
            if ([failedAttack[@"fallback"] count]) plan[@"teamTurnFallback"] = failedAttack[@"fallback"];
            if ([failedAttack[@"tier"] isEqual:@"unshielded-attack"]) {
                const bool known=[_engine respondsToSelector:@selector(readEnemyTurnBound:frame:)] &&
                    [_engine readEnemyTurnBound:&_preview frame:_frame] && _preview.enemyTurn.known;
                const auto &b=_preview.enemyTurn;
                plan[@"teamTurnThreat"]=@{@"known":@(known),@"enemies":@(b.enemies),
                    @"damageUpper":known ? @(b.damageUpper) : (id)NSNull.null,
                    @"pendingDamage":known ? @(b.pendingDamage) : (id)NSNull.null,
                    @"oneHeartHealLower":@(b.oneHeartHealLower),@"hp":@(_preview.automation.hp)};
                if (!known || !PHOrbCanTakeEnemyTurn(&_preview,true)) {
                    plan[@"teamTurnTier"]=@"shield";
                    plan[@"teamTurnAttackStatus"]=known ? @"lethal-bound" : @"unknown-enemy-turn";
                    _preview.enemyTurn={};
                }
            } else if (failedAttack[@"threat"]) plan[@"teamTurnThreat"]=failedAttack[@"threat"];
            _goalPlan = [plan copy];
        }
        if (!_smartOnceActive && _preview.board.unmatchableColors &&
            ![self prepareGeneralUnmatchableRecovery:&_preview required:_unmatchableRecoveryRequired] && _unmatchableRecoveryRequired) {
            NSMutableDictionary *plan=[_goalPlan mutableCopy]; plan[@"available"]=@NO; plan[@"message"]=_message;
            _goalPlan=[plan copy];
            [self recordPlanningStatus:@"unmatchable-recovery-unavailable" reason:_message]; return;
        }
        if (_requiredWaitRules && _preview.unmatchableRecovery.valid) _unmatchableRecoveryRequired=true;
        if (_requiredWaitRules) [self planRequiredCooldown];
        else _goalPlan=PHOrbPlanForTeamTurn(_goalPlan,&_preview,
            (assistForBoard && _preview.assistRecovery.turns) || _preview.unmatchableRecovery.valid);
        if (_preview.unmatchableRecovery.valid) {
            const unsigned colors=[_unmatchableTrace[@"eligibleColors"] unsignedIntValue];
            _goalPlan=PHOrbPlanForUnmatchableTurn(_goalPlan,&_preview,colors);
            options.fixedBoard.unmatchableRecoveryColors=uint8_t(colors);
            options.fixedBoard.generalUnmatchableRecovery=true;
        }
        if ([_goalPlan[@"teamTurnActive"] boolValue] && !_requiredWaitRules) {
            options.attack.minimal=[_goalPlan[@"teamTurnRecovery"] boolValue];
            options.attack.roster=_preview.assistRecovery.attackRoster;
            if (_preview.assistRecovery.attackAwakeningsKnown) for (unsigned c=0;c<5;++c) {
                options.attack.four[c]=_preview.assistRecovery.attackFour[c];
                options.attack.column[c]=_preview.assistRecovery.attackColumn[c];
            }
        }
    }
    if (healingForBoard && fixedBoard)
        _goalPlan=PHOrbPlanForTeamTurn(_goalPlan,&_preview,YES);
    if ((_auto.active() || _fixedOnceActive) && !_auto.eight() && assistForBoard && !_activeProfile[@"activity"])
        _goalPlan = PHOrbPlanForAssistRecoveryTurn(_goalPlan,&_preview);
    if (!fixedBoard && !_auto.eight() && _preview.multiplayer.kind!=PHOrbMultiplayerFour)
        _goalPlan = PHOrbPlanForRecoveryTurn(_goalPlan,_recovery,&_preview,_auto.active() || _smartOnceActive);
    if (!_auto.eight() && _preview.multiplayer.kind == PHOrbMultiplayerEight) {
        // A manual one-shot retains the user's goals and never spends skills.
        // Match 8P Auto's conservative first-removal accounting.
        options.activity.firstWaveOnly = true;
        NSMutableDictionary *plan = [_goalPlan mutableCopy]; plan[@"enemyComboFirstWave"] = @YES;
        _goalPlan = [plan copy];
    }
    if ([_goalPlan[@"teamTurnTier"] isEqual:@"four-combo"])
        options.activity.firstWaveOnly=options.activity.comboPriority=options.activity.comboBeforeAttack=true;
    if (!_auto.eight()) _preview.enemyCombo = {}; // Only this planning pass may provide fresh Combo evidence.
    const bool leaderMinimum = [_goalPlan[@"teamTurnTier"] isEqual:@"shield"] || [_goalPlan[@"teamTurnTier"] isEqual:@"leader-attack"] ||
        [_goalPlan[@"teamTurnTier"] isEqual:@"unshielded-attack"];
    // Auto can relax its offensive total on a fallback. Manual smart once
    // retains the configured minimum alongside native leader/enemy minima.
    const NSUInteger totalCombo = MAX(((leaderMinimum && ![_goalPlan[@"teamTurnPreserveRequiredGoals"] boolValue]) || _fourPuzzle) ? NSUInteger(0) : _minimumTotalCombo,
        [_goalPlan[@"teamTurnLeaderMinimumCombo"] unsignedIntegerValue]);
    if ((_auto.active() || _fixedOnceActive) && !_auto.eight() && (!fixedBoard || [self fixedAttackBoard]) &&
        !_goalPlan[@"skillCooldownBlockedGoal"]) {
        const bool ignore = _ignoreComboAbsorb && !fixedBoard &&
            !_activeProfile[@"activity"] && _preview.multiplayer.kind == PHOrbMultiplayerNone &&
            _preview.identity.sourceMode == 0 && PHBattleIsSinglePlayer(_preview.identity.entryMode,_preview.identity.multiplayer);
        if ((ignore || _requiredWaitRules) && !_stageAvoidColors) {
            // A separate total-Combo target, if present, still captures and
            // revalidates its own bonus/debit evidence below.
            _goalPlan = PHOrbPlanIgnoringEnemyCombo(_goalPlan);
            if (_requiredWaitRules) {
                NSMutableDictionary *plan=[_goalPlan mutableCopy];
                plan[@"enemyCounterMessage"]=@"必要技能冷卻中，本回合依減傷回血目標耐久，不要求突破敵方 Combo 吸收。";
                _goalPlan=[plan copy];
            }
        } else if (![self captureEnemyCombo:&_preview avoidingAttributeColors:_stageAvoidColors]) {
            NSMutableDictionary *plan = [_goalPlan mutableCopy];
            plan[@"available"] = @NO; plan[@"message"] = _message;
            plan[@"enemyCounterMessage"] = _message; plan[@"enemyCounterBlocker"] = @"state-unavailable";
            if (totalCombo) {
                plan[@"totalComboTarget"] = @(totalCombo); plan[@"totalComboMessage"] = _message;
                plan[@"totalComboBlocker"] = @"total-combo-state-unavailable";
            }
            _goalPlan = [plan copy];
            [self recordPlanningStatus:@"enemy-counter-unavailable" reason:_message]; return;
        } else {
            _goalPlan = PHOrbPlanWithEnemyCombo(_goalPlan, &_preview, YES);
        }
    }
    if (totalCombo && !_fixedOnceActive && [_goalPlan[@"available"] boolValue]) {
        const bool supported = !_auto.eight() && ![self usesFixedOrActivityPlan] &&
            PHOrbSmartPlanningMode(&_preview) && (_preview.multiplayer.kind==PHOrbMultiplayerNone || _smartOnceActive);
        if (supported && !_preview.enemyCombo.valid && ![self captureEnemyCombo:&_preview]) {
            NSMutableDictionary *plan = [_goalPlan mutableCopy]; plan[@"available"] = @NO;
            plan[@"message"] = _message; plan[@"totalComboTarget"] = @(totalCombo);
            plan[@"totalComboMessage"] = _message;
            plan[@"totalComboBlocker"] = @"total-combo-state-unavailable"; _goalPlan = [plan copy];
            [self recordPlanningStatus:@"total-combo-unavailable" reason:_message]; return;
        }
        _goalPlan = PHOrbPlanWithTotalCombo(_goalPlan,supported ? &_preview : nullptr,totalCombo);
    }
    const bool boundFishingOnce = _oneShot && _oneShotBound && PHOrbSameTurn(&_oneShotOrigin,&_preview);
    if ([_goalPlan[@"recoveryActive"] boolValue] && [_goalPlan[@"available"] boolValue]) {
        unsigned takeLimit = healingForBoard ? FishingTakeLimit(_preview,options,_auto.active(),
            _smartOnceActive && boundFishingOnce,assistForBoard && _preview.assistRecovery.turns,5) : 0;
        // A hazard can be the only donor. Missing hearts require the full
        // heart-only entry wait as well as the native conversion at each exit.
        if (healingForBoard && (_auto.active() || (_smartOnceActive && boundFishingOnce))) {
            for (unsigned n = PHOrbRouteMaxHazardReturns; n > takeLimit; --n) {
                if ([[self hazardFishingEligibility:&_preview requiredHearts:n steps:options.steps] isEqual:@"eligible"]) {
                    takeLimit = n;
                    break;
                }
            }
        }
        _goalPlan = PHOrbPlanWithRecoveryInventory(_goalPlan,&_preview,takeLimit);
    }
    if ((_auto.active() || _fixedOnceActive) && !_auto.eight() && assistForBoard) {
        _goalPlan = PHOrbPlanWithAssistRecovery(_goalPlan, YES, &_preview, YES);
        NSDictionary *previous = [_assistTrace[@"status"] isEqual:@"observed-clear"] ?
            [_assistTrace dictionaryWithValuesForKeys:@[@"status", @"beforeTurns", @"observedTurns", @"turn",
                @"actualConfirmed", @"lOnlyAmountConfirmed"]] : nil;
        NSMutableDictionary *trace = [[self assistRecoveryTrace:&_preview.assistRecovery status:
            [_goalPlan[@"available"] boolValue] ? @"planned" : @"blocked"] mutableCopy];
        trace[@"baseGoals"] = _goalPlan[@"assistRecoveryBaseGoals"] ?: _goalPlan[@"goals"] ?: @[];
        trace[@"inventory"] = _goalPlan[@"assistRecoveryInventory"] ?: @[];
        trace[@"blocker"] = _goalPlan[@"assistRecoveryBlocker"] ?: @"";
        trace[@"reason"] = _goalPlan[@"assistRecoveryMessage"] ?: @"";
        trace[@"targetLTurns"] = _goalPlan[@"assistRecoveryTargetTurns"] ?: @0;
        trace[@"naturalTickCredit"] = _goalPlan[@"assistRecoveryNaturalTick"] ?: @0;
        trace[@"leaderReduced"] = @([_goalPlan[@"assistRecoveryLeaderReduced"] boolValue]);
        trace[@"leaderRequired"] = @([_goalPlan[@"assistRecoveryLeaderRequired"] boolValue]);
        trace[@"originalGoals"] = _goalPlan[@"assistRecoveryOriginalGoals"] ?: @[];
        trace[@"heartGoal"] = _goalPlan[@"assistRecoveryHeart"] ?: @"unchanged";
        if (_goalPlan[@"assistRecoveryHP"]) {
            trace[@"hp"] = _goalPlan[@"assistRecoveryHP"];
            trace[@"maximumHP"] = _goalPlan[@"assistRecoveryMaximumHP"];
        }
        if (previous) trace[@"previousOutcome"] = previous;
        _assistTrace = [trace copy];
    } else _assistTrace = @{};
    _goalPlan=PHOrbPlanWithHealingPreference(_goalPlan,&_preview,healingForBoard && _preview.multiplayer.kind!=PHOrbMultiplayerFour &&
        options.fixedBoard.mode!=PHOrbFixedBoardMode::OneCombo && options.fixedBoard.mode!=PHOrbFixedBoardMode::LOnly &&
        (!options.fixedBoard.unmatchableRecoveryColors || options.fixedBoard.generalUnmatchableRecovery));
    if ([_goalPlan[@"healingPreferenceActive"] boolValue])
        options.healing={[_goalPlan[@"healingNormalRCV"] doubleValue],[_goalPlan[@"healingFourRCV"] doubleValue],
            [_goalPlan[@"healingTarget"] unsignedIntValue]};
    // A blocked recipe still needs its leader evidence to try the attack-only route.
    else if (!_smartOnceActive && !assistForBoard && ![_goalPlan[@"teamTurnActive"] boolValue] &&
        ![_goalPlan[@"teamTurnLeaderRequired"] boolValue]) _preview.assistRecovery={};
    if (!_fourPuzzle && [_goalMode isEqual:@"manual"] && _preview.automation.valid &&
        (_preview.automation.members[0].temporaryTurns || _preview.automation.members[5].temporaryTurns)) {
        NSMutableDictionary *plan = [_goalPlan mutableCopy];
        NSString *warning = @"隊長／助人正在暫時變身；保留指定盤面目標，這些目標不代表目前隊長的倍率或減傷已發動。";
        plan[@"warning"] = [plan[@"warning"] length] ? [plan[@"warning"] stringByAppendingFormat:@"\n%@", warning] : warning;
        _goalPlan = [plan copy];
    }
    _recoveryTurn = _auto.active() ? _auto.turn : 0;
    // Fixed-inventory recovery shortages may be filled by real exchanges.
    // All other mechanism and goal blockers retain their stop behavior.
    const unsigned requiredHeartTakes = [_goalPlan[@"recoveryInventory"][@"requiredTakes"] unsignedIntValue];
    const bool assistFishingOnly = (_auto.active() || _fixedOnceActive) && !_auto.eight() && assistForBoard &&
        [_goalPlan[@"assistRecoveryBlocker"] isEqual:@"insufficient-inventory"] &&
        [MultiFishingEligibilityReason(_preview,boundFishingOnce,_auto.active(),options.allowThornFishing,requiredHeartTakes) isEqual:@"eligible"];
    const bool goalsAvailable=([_goalPlan[@"available"] boolValue] || assistFishingOnly) &&
        PHOrbReadGoals(assistFishingOnly ? _goalPlan[@"assistRecoveryBaseGoals"] : _goalPlan[@"goals"], &options.goals);
    if (_fourPuzzle && [_goalPlan[@"teamTurnActive"] boolValue]) {
        options.activity.preferFirstWaveCombos=true;
        const unsigned hearts=PHOrbFourPreferredHeartCount(_preview);
        options.activity.preferHeartRecovery=PHOrbFourOrdinaryHeartRecoveryPreferred(_preview,goalsAvailable ? &options.goals : nullptr);
        options.activity.preferHeartFour=hearts==4 && !options.activity.preferHeartRecovery;
        options.activity.preferHeartThree=hearts==3;
        NSMutableDictionary *plan=[_goalPlan mutableCopy];
        plan[@"fourHeartFourPreference"]=@(options.activity.preferHeartFour);
        plan[@"fourHeartThreePreference"]=@(options.activity.preferHeartThree);
        plan[@"fourHeartRecoveryPreference"]=@(options.activity.preferHeartRecovery);
        plan[@"fourHeartFourProviders"]=@(_preview.assistRecovery.heartFourProviders&31);
        plan[@"teamTurnHPDependent"]=@(hearts!=0 || options.activity.preferHeartRecovery);
        SetFourPuzzlePriorities(plan,options.activity);
        _goalPlan=[plan copy];
    }
    if (!goalsAvailable) {
        NSString *assist = _goalPlan[@"assistRecoveryBlocker"], *combo = _goalPlan[@"totalComboBlocker"], *enemy = _goalPlan[@"enemyCounterBlocker"];
        NSString *reason = _goalPlan[@"message"] ?: @"求路目標無法解析";
        if (_preview.board.spinnerMask) [self recordPlanningStatus:@"planning-blocked" reason:reason];
        if ([combo isEqual:@"total-combo-limit"] && [self tryNextFourPlan:combo goals:_goalPlan[@"goals"]]) return;
        const BOOL shapeBlocked = [_goalPlan[@"teamTurnGoalLimit"] boolValue] ||
            requiredHeartTakes > [_goalPlan[@"recoveryInventory"][@"takeLimit"] unsignedIntValue] ||
            [assist isEqual:@"leader-shield-unavailable"] || [assist isEqual:@"row-column-conflict"] ||
            [assist isEqual:@"insufficient-inventory"] || [assist isEqual:@"goal-limit"] ||
            [combo isEqual:@"total-combo-limit"] || [combo isEqual:@"total-combo-goal-limit"] ||
            [enemy isEqual:@"combo-limit"] || [enemy isEqual:@"goal-limit"];
        if (shapeBlocked && [self tryNextTeamTurnPlan:@"planning-blocked" goals:_goalPlan[@"goals"]]) return;
        _phase = PHOrbSessionPhase::Blocked; _message = reason;
        if (!_preview.board.spinnerMask) [self recordPlanningStatus:@"planning-blocked" reason:_message];
        if (_auto.eight()) [self rememberEightBlock:_goalPlan];
        if (_auto.active() || _oneShot) [self queueStop:_message];
        return;
    }
    const double available = TimeAvailable(_live);
    ApplyPlannedGoalScope(_goalPlan, options.goals);
    const bool recordFourLeader = _fourPuzzle && [_goalPlan[@"teamTurnActive"] boolValue];
    const bool recordLeader = recordFourLeader || _preview.board.spinnerMask;
    const unsigned leaderCombo = recordLeader && _preview.assistRecovery.valid ? _preview.assistRecovery.leaderMinimumTotalCombo : 0;
    NSDictionary *leaderComboPlan = nil;
    if (options.attack.roster.known || leaderCombo) {
        PHOrbSnapshot bonus=_preview;
        const BOOL known=bonus.enemyCombo.valid ||
            ((options.attack.roster.known || recordFourLeader) && [_engine respondsToSelector:@selector(readEnemyCombo:frame:reason:)] &&
                [_engine readEnemyCombo:&bonus frame:_frame reason:nil]);
        // A fallback without an attack roster still has a leader. Its optional
        // diagnostic read stays local and cannot arm or block a gesture.
        if (leaderCombo) {
            leaderComboPlan = PHOrbPlanWithTotalCombo(@{@"available":@YES,
                @"goals":PHOrbGoalsJSON(&_preview.assistRecovery.leaderGoals)}, known ? &bonus : nullptr, leaderCombo);
        }
        if (!known || !bonus.enemyCombo.valid || !bonus.enemyCombo.bonus.valid) options.attack.roster={};
        else if (options.attack.roster.known) {
            _preview.enemyCombo=bonus.enemyCombo; _enemyComboCheckedAt=_now;
            const auto &c=bonus.enemyCombo;
            const bool active=(int16_t)(uint16_t(c.adjustmentTurns<<6))>0;
            const unsigned debit=(active && c.adjustment<0 ? unsigned(-int(c.adjustment)) : 0)+
                ((int16_t)(uint16_t(c.subtractTurns<<6))>0 ? c.subtract : 0);
            // Score all allocations against the same guarantees. A second L
            // in the first candidate may earn a bonus the fallback lacks.
            auto guaranteed = options.goals;
            if ([_goalPlan[@"assistRecoveryActive"] boolValue])
                PHOrbReadGoals(_goalPlan[@"assistRecoveryBaseGoals"], &guaranteed);
            const unsigned proven=options.goals.bonusFirstWave ? PHOrbGuaranteedComboBonuses(&c.bonus,&guaranteed,
                _preview.board.width,_preview.board.height,nullptr) : 0;
            options.attack.comboAdjustment=int(proven)+(active && c.adjustment>0 ? c.adjustment : 0)-int(debit);
        }
    }
    PHOrbGoalSet originalLeaderGoals{};
    NSDictionary *leaderProof = recordLeader ?
        OriginalLeaderProof(_preview.assistRecovery,leaderComboPlan,originalLeaderGoals) : nil;
    options.attack.masterTiming=MasterTimingForState(_preview);
    if (_fourPuzzle && [_goalPlan[@"teamTurnActive"] boolValue]) {
        options.activity.preferLongMatchAttack=!options.activity.comboBeforeAttack &&
            PHOrbLongMatchAttackPreferred(_preview.board,options.goals,options.attack.roster);
        NSMutableDictionary *plan=[_goalPlan mutableCopy];
        plan[@"fourLongMatchAttackPreference"]=@(options.activity.preferLongMatchAttack);
        if (options.activity.preferLongMatchAttack) SetFourPuzzlePriorities(plan,options.activity);
        _goalPlan=[plan copy];
    }
    // Only the exact built-in Stage light recipe opts into this search. Fresh
    // enemy planning above retains all absorption/bonus/debit requirements.
    bool lightOnly = options.goals.count >= 1 && options.goals.count <= 2;
    unsigned lightGoals = 0;
    for (unsigned i=0;i<options.goals.count;++i) {
        const auto &goal=options.goals.items[i];
        if (goal.kind==PHOrbGoalL && goal.colors==8 && goal.count==1) ++lightGoals;
        else if (goal.kind!=PHOrbGoalCombo || goal.count!=1) lightOnly=false;
    }
    bool thorns=false;
    for (unsigned i=0;i<unsigned(_preview.board.width)*_preview.board.height;++i)
        thorns |= (_preview.board.flags[i]&PHOrbFlagThorn)!=0;
    options.stopAtFirstSolution = _stageLightQuick && _auto.active() && !_auto.eight() &&
        _preview.enemyCombo.valid && ![_goalPlan[@"enemyComboIgnored"] boolValue] &&
        lightOnly && lightGoals==1 && options.goals.minimumFirstWaveCombos<=1 && !_preview.board.spinnerMask && !thorns;
    if (options.fixedBoard.unmatchableRecoveryColors && options.goals.bonusFirstWave) {
        _solveOptions=options;
        if ([self tryNextTeamTurnPlan:@"unmatchable-recovery-bonus-unsupported" goals:_goalPlan[@"goals"]]) return;
        [self queueStop:@"不可消回復的後續連鎖尚未支援本盤所需的首批 Combo 加算條件，未開始轉珠"];
        NSMutableDictionary *plan=[_goalPlan mutableCopy]; plan[@"available"]=@NO; plan[@"message"]=_message; _goalPlan=[plan copy];
        [self recordPlanningStatus:@"unmatchable-recovery-bonus-unsupported" reason:_message]; return;
    }
    const bool multiplayer = !PHBattleIsSinglePlayer(_live.identity.entryMode, _live.identity.multiplayer);
    // The saved preference never authorizes later-wave recovery, conditional
    // bonus credit or a fixed/activity/multiplayer puzzle contract.
    options.allowCascadeShapes = _allowCascadeShapes;
    _cascadeShapeReason = !_allowCascadeShapes ? @"disabled" :
        multiplayer || _preview.multiplayer.kind != PHOrbMultiplayerNone ? @"single-player-only" :
        fixedBoard || _stageAvoidColors || _requiredWaitRules ? @"fixed-or-enemy-contract" :
        _preview.assistRecovery.turns || _preview.unmatchableRecovery.valid ||
            [_goalPlan[@"teamTurnRecovery"] boolValue] || [_goalPlan[@"recoveryActive"] boolValue] ? @"first-wave-recovery" :
        @(PHOrbCascadeShapesEligibilityReason(_preview.board,options));
    options.allowCascadeShapes = [_cascadeShapeReason isEqual:@"eligible"];
    options.cascadeRefillPossible = options.allowCascadeShapes && !PHOrbNoSkyfallConfirmed(&_preview);
    double remaining = available;
    if (multiplayer) {
        if (!PHOrbCanPreview(&_live) || available <= TimeMargin + StepDuration(_live)) {
            NSString *reason = @"多人本機操作窗口已關閉或時間不足，未開始求路";
            [self recordPlanningStatus:@"window-closed" reason:reason]; [self queueStop:reason]; return;
        }
        if (_live.multiplayer.kind != PHOrbMultiplayerThreeSolo) {
            const double searchRoom = MultiplayerSearchRoom(_live,_fourPuzzle);
            if (searchRoom < PHOrbTiming::MinimumSearchSeconds) {
                NSString *reason = @"多人本機操作時間不足，未開始求路";
                [self recordPlanningStatus:@"window-closed" reason:reason]; [self queueStop:reason]; return;
            }
            options.milliseconds = std::min(options.milliseconds, unsigned(std::min(1.0, searchRoom) * 1000));
            remaining = std::min(available, _live.multiplayer.remainingSeconds - ArmDelay - double(options.milliseconds) / 1000);
        }
        // Until multiplayer HP derivation is validated, no damaging thorn contact.
        options.thorns = {};
    } else if ((_auto.active() || _oneShot) && _live.firstSwapPending && _live.firstSwapModifierTenths > 0 &&
               available < TimeMargin + StepDuration(_live)) {
        // An exhausted first-swap budget must not inherit the fallback for
        // an untimed manual preview.
        NSString *reason = @"首步扣時後不足以完成一步及安全放手，未開始求路";
        [self recordPlanningStatus:@"window-closed" reason:reason]; [self queueStop:reason]; return;
    }
    // Quantize to native frames as well as the hard execution deadline. A
    // longer thorough route must remain feasible even at a lower frame rate.
    const unsigned fixedMS = fixedBoard ? [_fixedStage[@"board"][@"maxGestureMS"] unsignedIntValue] : 0;
    _fixedGestureMS=fixedMS;
    const double budget = std::min(remaining > 0 ? remaining : multiplayer ? 0 : ExecutionLimit,
        fixedMS ? std::min(ExecutionLimit,double(fixedMS)/1000) : ExecutionLimit);
    options.steps = budget > TimeMargin ? std::max(1u, std::min(options.steps,
        unsigned((budget - TimeMargin) / StepDuration(_live)))) : 1;
    if (_auto.eight() && !_eightPrep.active) {
        _eightPrep.searchMS = 0;
        if (!_eightPrep.used && !_eightTurn.preparationDeclined && _live.wave < _eightFloorSubmitted.size() && !_eightFloorSubmitted[_live.wave] &&
            [PHOrbEightPreparationDecision(_activeProfile[@"activity"],&_live,_eightTurn.attemptedSlots)[@"available"] boolValue]) {
            // Both searches on this unchanged board share its original budget.
            _eightPrep.searchMS = std::min(150u,options.milliseconds / 3);
            options.milliseconds -= _eightPrep.searchMS;
        }
    }
    if (smartFour && (_fourPuzzle || [self fourFallbackEnabled])) {
        const double now=NSProcessInfo.processInfo.systemUptime;
        const double left=_fourSolveDeadline-now;
        if (left<.03) {
            NSString *reason = @"4P 本盤求路時間已用完，未追加重試";
            if (_preview.board.spinnerMask) [self recordPlanningStatus:@"window-closed" reason:reason];
            [self queueStop:reason]; return;
        }
        unsigned budgetMS=std::min(options.milliseconds,unsigned(left*1000));
        // Reserve part of this SAME deadline for the weaker achievable tier.
        if (![_goalPlan[@"teamTurnTier"] isEqual:@"four-combo"]) budgetMS=std::max(1u,budgetMS/2);
        options.milliseconds=budgetMS;
    }
    const PHOrbBoard board = _preview.board;
    const bool solo = PHBattleIsSinglePlayer(_preview.identity.entryMode, _preview.identity.multiplayer) &&
        !_auto.eight() && !_preview.multiplayerDisabled;
    const bool panelOnce = _oneShot && !_fourPuzzle && !fixedBoard && [_goalMode isEqual:@"manual"];
    NSDictionary *const goalPlan = _goalPlan;
    NSArray<NSDictionary *> *const assistCandidates = goalPlan[@"assistRecoveryCandidates"] ?: @[];
    const bool multiNeedsRecovery = solo && (_auto.active() || _fixedOnceActive) && assistForBoard && _preview.assistRecovery.turns;
    const bool sharedSolo = solo && _auto.active() && _preview.multiplayer.kind == PHOrbMultiplayerNone &&
        !fixedBoard && !_activeProfile[@"activity"] && !_stageLightQuick && !_stageAvoidColors && !_requiredWaitRules &&
        !multiNeedsRecovery && !assistFishingOnly && !assistCandidates.count && !_preview.unmatchableRecovery.valid &&
        ![goalPlan[@"teamTurnRecovery"] boolValue];
    options.stopStalledAttackAlternatives = sharedSolo && ![goalPlan[@"recoveryActive"] boolValue];
    _solveOptions = options;
    // This exact first-wave geometry cannot fit within the existing exchange
    // cap. Detect it before ordinary/single/multi searches; no timing estimate
    // or native permission follows from this necessary lower bound.
    if (solo && !multiNeedsRecovery && !assistCandidates.count) {
        auto inspected = options;
        for (unsigned i = 0; i < board.width * board.height; ++i)
            if (board.spinnerMask & (UINT64_C(1) << i)) { inspected.fishCell = int(i); break; }
        const auto shape = PHOrbInspectMonochromeTemplate(board,inspected);
        if (shape.eligible && shape.minimumExchanges > PHOrbMultiFishingMaxExchanges) {
            NSString *message = MonochromeGeometryFailureMessage(options.goals,shape.minimumExchanges);
            [self recordPlanningStatus:@"no-route" reason:message];
            NSMutableDictionary *trace = [_searchTrace mutableCopy];
            trace[@"monochromeTemplate"] = @{@"eligible":@YES, @"applied":@YES,
                @"reason":@(shape.reason), @"method":@"exact-first-wave-geometry-lower-bound",
                @"minimumExchangesLowerBound":@(shape.minimumExchanges),
                @"maximumExchanges":@(PHOrbMultiFishingMaxExchanges), @"lowerBoundOnly":@YES,
                @"timeFeasibilityEvaluated":@NO, @"routeFound":@NO};
            trace[@"fishingNotAttemptedReason"] = @(shape.reason);
            trace[@"ordinarySearchSkipped"] = @(shape.reason);
            trace[@"soloRetrySkipped"] = @(shape.reason);
            trace[@"candidateAttempts"] = @[]; trace[@"multiFishingAttempts"] = @[];
            trace[@"multiFishingCoverage"] = @{@"started":@NO, @"reason":@(shape.reason)};
            trace[@"selectedAttemptIndex"] = @(-1); trace[@"selectedStatus"] = @"none";
            trace[@"path"] = @[]; trace[@"statisticsAvailable"] = @NO;
            _searchTrace = [trace copy]; [self rememberFailedSearch];
            if ([self tryNextTeamTurnPlan:@"exact-four-separator-bound" goals:_goalPlan[@"goals"]]) return;
            _phase = PHOrbSessionPhase::Stopped; _message = message;
            if (_auto.active() || _oneShot) [self queueStop:message];
            return;
        }
    }
    [self recordPlanningStatus:@"searching" reason:nil];
    _cancel = std::make_shared<std::atomic_bool>(false);
    const auto cancel = _cancel;
    const PHOrbAssistRecoveryState multiRecovery = _preview.assistRecovery;
    PHOrbSolveOptions multiBaseOptions = options;
    multiBaseOptions.stopStalledAttackAlternatives = false;
    bool multiGoalsValid = true;
    if (multiNeedsRecovery) {
        multiGoalsValid = PHOrbReadGoals(_goalPlan[@"assistRecoveryBaseGoals"], &multiBaseOptions.goals);
        ApplyPlannedGoalScope(_goalPlan, multiBaseOptions.goals);
    }
    NSString *const singleClock = options.fixedBoard.unmatchableRecoveryColors ? @"unmatchable-recovery-ordinary-only" :
        FishingEligibilityReason(_preview,boundFishingOnce,_auto.active());
    NSString *const multiEligibility = options.fixedBoard.unmatchableRecoveryColors ? singleClock : multiGoalsValid ?
        MultiFishingEligibilityReason(_preview,boundFishingOnce,_auto.active(),options.allowThornFishing,requiredHeartTakes) : @"invalid-goals";
    const bool multiEligible = [multiEligibility isEqual:@"eligible"];
    NSString *const hazardEligibility = [self hazardFishingEligibility:&_preview requiredHearts:requiredHeartTakes steps:options.steps];
    const bool hazardEligible = [hazardEligibility isEqual:@"eligible"];
    const unsigned requiredBombs = hazardEligible ? RequiredBombReturns(board) : 0;
    NSString *const fishingEligibility = hazardEligible ? hazardEligibility :
        multiEligible || requiredHeartTakes > 1 ? multiEligibility : singleClock;
    PHOrbTimedFishingTiming multiTiming = MultiFishingTiming(_preview);
    if (fixedMS) multiTiming.remainingFrames = std::min(multiTiming.remainingFrames,unsigned(double(fixedMS)*_preview.fps/1000));
    if (!solo) multiTiming.remainingFrames = std::min(multiTiming.remainingFrames,
        unsigned(std::floor(std::max(0.0,remaining) * _preview.fps)));
    // One-take fallback uses one unlocked source. Its color must be in the
    // actual table. Co-op additionally requires this explicitly bound once.
    int fishCell = -1; unsigned fishSteps = 0;
    NSString *singleEligibility = singleClock;
    if ([singleEligibility isEqual:@"eligible"] && requiredHeartTakes > 1) singleEligibility = @"multiple-exchanges-required";
    if ([singleEligibility isEqual:@"eligible"] && (multiNeedsRecovery || assistCandidates.count)) singleEligibility = @"assist-multi-plan-required";
    if ([singleEligibility isEqual:@"eligible"]) {
        singleEligibility = SingleFishingSource(board,options.allowThornFishing,fishCell);
        const double wait = FishWaitSeconds(_preview);
        const double moving = std::min(TimeAvailable(_preview), fixedMS ? double(fixedMS)/1000 : ExecutionLimit + wait) - wait - TimeMargin;
        if (moving > 0) fishSteps = std::min(options.steps, unsigned(moving / StepDuration(_preview)));
        if (fishCell >= 0 && fishSteps < 2) {
            singleEligibility = @"insufficient-move-time";
            fishCell = -1;
        }
    }
    NSString *const singleFishingEligibility = singleEligibility;
    const bool hasMultiCell = multiEligible && (board.spinnerMask & ~board.tapeMask);
    const bool reserveFallback = sharedSolo && (hasMultiCell || fishCell >= 0 || hazardEligible) && [self nextTeamTurnTier] != nil;
    const PHOrbSoloSearchBudget soloBudget{options.milliseconds, _soloSupplementMS, reserveFallback};
    const unsigned ordinaryStageMS = requiredBombs ? 0u : !solo && (multiEligible || fishCell >= 0) ?
        std::max(1u,options.milliseconds / 2) : options.milliseconds;
    const NSUInteger generation = _generation;
    __weak PHOrbSession *weakSelf = self;
    _phase = PHOrbSessionPhase::Solving; _message = @"正在求路…";
    _solveFrameSamples = 0;
    _solveLastFrame = _solveMaxFrameGap = 0;
    const NSProcessInfoThermalState thermalStart = NSProcessInfo.processInfo.thermalState;
    dispatch_async(_worker, ^{
      @autoreleasepool {
        PHOrbRoute route{};
        PHOrbSolveOptions selectedOptions = options;
        PHOrbSolveStatus result = PHOrbSolveStatus::NoRoute;
        NSDictionary *selectedAssist = @{};
        NSMutableArray<NSMutableDictionary *> *attempts = [NSMutableArray array];
        NSMutableArray *attackDirections = [NSMutableArray array];
        NSInteger selectedAttemptIndex = -1;
        NSString *soloRetrySkipped = solo ? @"not-required" : @"not-single-player";
        NSString *singleNotAttempted = [singleFishingEligibility isEqual:@"eligible"] ?
            @"ordinary-route-satisfied" : singleFishingEligibility;
        PHOrbFishingPlan fishingPlan;
        PHOrbMultiFishingResult multiResult;
        bool selectedMulti = false;
        NSMutableArray *multiAttempts = [NSMutableArray array];
        NSDictionary *multiCoverage = @{@"started":@NO,@"reason":multiEligible ? @"ordinary-route-satisfied" : multiEligibility};
        const auto start = std::chrono::steady_clock::now();
        const auto elapsedMS = [&]() -> uint64_t {
            return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
        };
        const auto retryBudget = [&](unsigned previous, unsigned pending) {
            return sharedSolo ? soloBudget.retryMS(elapsedMS(), previous, pending) : PHOrbSoloRetryMilliseconds;
        };
        const auto solveAttempt = [&](const PHOrbSolveOptions &trial, PHOrbRoute &candidate, NSDictionary *details,
                                      const PHOrbRoute *attackPrefix = nullptr) {
            const auto attemptStart = std::chrono::steady_clock::now();
            const auto status = attackPrefix ? PHOrbSolveFixedAttackSuffix(board,trial,*attackPrefix,*cancel,candidate) :
                PHOrbSolve(board,trial,*cancel,candidate);
            NSMutableDictionary *attempt = SearchAttemptTrace(trial, status, candidate, start, attemptStart);
            AppendAttackDirections(attackDirections, candidate, attempts.count);
            [attempt addEntriesFromDictionary:details]; [attempts addObject:attempt];
            return status;
        };
        const NSUInteger choices = (assistFishingOnly || requiredHeartTakes || requiredBombs) ? 0 : std::max(NSUInteger(1), assistCandidates.count);
        const auto solvedRoute = [&] {
            return result == PHOrbSolveStatus::Solved && route.goalsMet && route.hazardsSafe;
        };
        const auto fullRecovery = [&] {
            return !multiNeedsRecovery || [selectedAssist[@"predictedTurns"] unsignedIntValue] >= multiRecovery.turns;
        };
        // Compare replays within a tier. A valid ordinary fallback stays in
        // hand until all eligible spinner entries have tried full recovery.
        const bool compareAllocations = choices > 1 && options.attack.minimal;
        PHOrbEvaluation bestAllocation{};
        for (NSUInteger choice = 0; choice < choices; ++choice) {
            const auto spent = elapsedMS();
            if (cancel->load(std::memory_order_relaxed) || (assistCandidates.count && spent >= options.milliseconds)) break;
            PHOrbSolveOptions trial = options;
            // Leave part of this one native-window deadline for real takes.
            // An ordinary timeout must not consume the entire fishing stage.
            trial.milliseconds = ordinaryStageMS;
            NSDictionary *details = @{};
            if (assistCandidates.count) {
                const unsigned predicted = [assistCandidates[choice][@"predictedTurns"] unsignedIntValue];
                if (predicted < multiRecovery.turns && solvedRoute() && fullRecovery()) break;
                if (!PHOrbReadGoals(assistCandidates[choice][@"goals"], &trial.goals)) continue;
                ApplyPlannedGoalScope(goalPlan, trial.goals);
                details = AssistAllocationTrace(multiRecovery,predicted);
                trial.milliseconds = unsigned(options.milliseconds - spent) / unsigned(choices - choice);
            }
            if (!trial.milliseconds) break;
            PHOrbRoute candidate{};
            const auto status = solveAttempt(trial, candidate, details);
            const bool solved = status == PHOrbSolveStatus::Solved && candidate.goalsMet && candidate.hazardsSafe;
            if (compareAllocations && solved) {
                PHOrbEvaluation value{}; uint32_t damage = 0; uint8_t contacts = 0;
                if (!PHOrbEvaluateRoute(board, candidate, trial, value, damage, contacts) ||
                    !value.goalsMet || !value.hazardsSafe || damage != candidate.thornDamage || contacts != candidate.thornContacts) continue;
                if (bestAllocation.goalsMet) {
                    const auto rank = [](const PHOrbEvaluation &v, const PHOrbRoute &r) {
                        return std::make_tuple(PHOrbTeamTurnQuality(v, r.thornDamage), -int(r.count), v.combos);
                    };
                    if (rank(value, candidate) <= rank(bestAllocation, route)) continue;
                }
                bestAllocation = value;
            }
            if (selectedAttemptIndex < 0 || !PHOrbHasSearchCandidate(result,route) ||
                PHOrbPreferSearchCandidate(status,candidate,result,route,&trial.goals,&selectedOptions.goals)) {
                route = candidate; result = status; selectedOptions = trial;
                selectedAttemptIndex = NSInteger(attempts.count) - 1;
                if (solved && assistCandidates.count) selectedAssist = assistCandidates[choice];
            }
            if (solved && !compareAllocations) break;
        }
        // A longer solo budget helps only if the failed candidate was cut off.
        // A completed deterministic search would otherwise repeat the same
        // candidates. NoRoute/Failed have no retained deadline statistics.
        const auto retryDecision = PHOrbDecideSoloRetry(solo, assistCandidates.count != 0,
            cancel->load(std::memory_order_relaxed), options.milliseconds, result, route);
        if (requiredBombs) soloRetrySkipped = @"bomb-return-required";
        else if (retryDecision == PHOrbSoloRetryDecision::SearchCompleted)
            soloRetrySkipped = @"search-completed-without-deadline";
        else if (retryDecision == PHOrbSoloRetryDecision::Ineligible && solo)
            soloRetrySkipped = assistCandidates.count ? @"assist-shared-budget" :
                cancel->load(std::memory_order_relaxed) ? @"cancelled" :
                options.milliseconds >= PHOrbSoloRetryMilliseconds ? @"initial-budget-already-extended" :
                result == PHOrbSolveStatus::Solved ? @"ordinary-route-satisfied" : @"no-retryable-candidate";
        // Check actual colour inventory before reserving an exchange slice.
        // A failed precheck can leave room for a longer ordinary search.
        const auto rankColors = [&] {
            auto trial = options; trial.fishCell = fishCell;
            return PHOrbPlanFishing(board, trial);
        };
        const bool rankedForRetry = sharedSolo && fishCell >= 0 && retryDecision == PHOrbSoloRetryDecision::Retry;
        uint64_t earlyRankingMS = 0;
        if (rankedForRetry) {
            const auto beforeRanking = elapsedMS();
            fishingPlan = rankColors();
            earlyRankingMS = elapsedMS() - beforeRanking;
        }
        const unsigned ordinaryRetryMS = retryDecision == PHOrbSoloRetryDecision::Retry ?
            retryBudget(options.milliseconds, fishingPlan.selectedCount + unsigned(hasMultiCell) + unsigned(hazardEligible)) : 0;
        if (retryDecision == PHOrbSoloRetryDecision::Retry && !ordinaryRetryMS)
            soloRetrySkipped = @"shared-budget-insufficient-for-longer-retry";
        if (ordinaryRetryMS && !cancel->load(std::memory_order_relaxed)) {
            soloRetrySkipped = @"retry-performed";
            PHOrbSolveOptions trial = selectedOptions; trial.milliseconds = ordinaryRetryMS;
            PHOrbRoute candidate{};
            if (panelOnce) trial.retryFocusGoal = PHOrbScarceFourRetryFocus(board,trial.goals,route);
            NSDictionary *details = trial.retryFocusGoal < trial.goals.count ?
                @{@"soloRetry":@YES, @"focusFourColors":@(trial.goals.items[trial.retryFocusGoal].colors)} : @{@"soloRetry":@YES};
            const auto status = solveAttempt(trial, candidate, details);
            if (PHOrbPreferSearchCandidate(status,candidate,result,route,&trial.goals,&selectedOptions.goals)) {
                route = candidate; result = status; selectedOptions = trial;
                selectedAttemptIndex = NSInteger(attempts.count) - 1;
            }
        }
        const auto beforeHazardMS = elapsedMS();
        const auto ordinaryMS = beforeHazardMS - earlyRankingMS;
        const bool incompatibleBase = result == PHOrbSolveStatus::IncompatibleGoals && !multiNeedsRecovery && !assistCandidates.count;
        // Basic-color donors cannot change a first-removal bomb shortage.
        // Otherwise retain a safe ordinary route unless a return actually
        // improves its worst-case hazard outcome at equal or better quality.
        const bool ordinarySolved = solvedRoute();
        NSString *hazardReason = hazardEligible ? @"incompatible-match-rule" : hazardEligibility;
        unsigned hazardBudgetMS = 0;
        if (hazardEligible && !incompatibleBase && !cancel->load(std::memory_order_relaxed)) {
            PHOrbEvaluation baseline{};
            uint32_t damage = 0; uint8_t contacts = 0;
            const bool baselineValid = !ordinarySolved || (PHOrbEvaluateRoute(board,route,selectedOptions,baseline,damage,contacts) &&
                baseline.goalsMet && baseline.hazardsSafe && damage == route.thornDamage && contacts == route.thornContacts);
            if (ordinarySolved && baselineValid) {
                attempts[NSUInteger(selectedAttemptIndex)][@"remainingHazards"] = @(baseline.remainingHazards);
                attempts[NSUInteger(selectedAttemptIndex)][@"poisonErased"] = @(baseline.poisonErased);
            }
            if (!baselineValid) hazardReason = @"baseline-replay-failed";
            else if (ordinarySolved && !baseline.remainingHazards && !baseline.poisonErased) hazardReason = @"ordinary-route-satisfied";
            else {
                const unsigned pending = (requiredBombs || ordinarySolved) ? 0 : unsigned(hasMultiCell) +
                    (rankedForRetry ? fishingPlan.selectedCount : unsigned(fishCell >= 0));
                const auto hazardStartMS = elapsedMS();
                hazardBudgetMS = ordinarySolved ? std::min(40u,options.milliseconds) : options.milliseconds;
                if (sharedSolo) hazardBudgetMS = std::min(hazardBudgetMS,soloBudget.initialMS(hazardStartMS,pending));
                const uint64_t deadlineMS = hazardStartMS + hazardBudgetMS;
                hazardReason = @"shared-search-budget-exhausted";
                bool timedOut = false;
                // All entrances, donor choices and certified take colors share one deadline.
                for (uint64_t cells = board.spinnerMask & ~board.tapeMask; cells; cells &= cells - 1) {
                    const auto spent = elapsedMS();
                    if (cancel->load(std::memory_order_relaxed)) return;
                    if (spent >= deadlineMS) {
                        hazardReason = @"shared-search-budget-exhausted";
                        break;
                    }
                    auto trial = options;
                    trial.fishCell = __builtin_ctzll(cells);
                    trial.milliseconds = std::max(1u,unsigned(deadlineMS - spent) / unsigned(__builtin_popcountll(cells)));
                    trial.stopStalledAttackAlternatives = false;
                    trial.attack.masterTiming.known = false;
                    trial.allowThornFishing = false;
                    PHOrbRoute candidate{};
                    const auto now = std::chrono::steady_clock::now();
                    const auto status = PHOrbSolveHazardFishing(board,trial,multiTiming,*cancel,candidate,ordinarySolved ? &baseline : nullptr);
                    trial.fishColor = candidate.fishColor;
                    NSMutableDictionary *attempt = SearchAttemptTrace(trial,status,candidate,start,now);
                    attempt[@"hazardFishing"] = @YES;
                    attempt[@"scope"] = HazardEvaluationScope;
                    attempt[@"passBudgetMS"] = @(hazardBudgetMS);
                    attempt[@"improveOrdinary"] = @(ordinarySolved);
                    attempt[@"exchanges"] = FishingExchangesTrace(candidate);
                    const bool deadlineKnown = status == PHOrbSolveStatus::Solved || status == PHOrbSolveStatus::NoRoute;
                    attempt[@"deadlineKnown"] = @(deadlineKnown);
                    attempt[@"evaluationBreakdownKnown"] = @(deadlineKnown || status == PHOrbSolveStatus::IncompatibleGoals);
                    if (!candidate.fishingExchangeCount) [attempt removeObjectForKey:@"fishColor"];
                    [attempt addEntriesFromDictionary:HazardFishingTimingTrace(board.spinnerColors,candidate,multiTiming)];
                    [attempts addObject:attempt];
                    const bool solved = status == PHOrbSolveStatus::Solved && candidate.goalsMet && candidate.hazardsSafe;
                    if (solved || selectedAttemptIndex < 0) {
                        route = candidate; result = status; selectedOptions = trial;
                        selectedAttemptIndex = NSInteger(attempts.count) - 1;
                    }
                    timedOut |= candidate.deadlineReached;
                    hazardReason = solved ? @"solved" : timedOut ? @"deadline" :
                        ordinarySolved ? @"no-improvement" : SolveStatusName(status);
                    if (solved) break;
                }
            }
        }
        const auto hazardMS = hazardEligible ? elapsedMS() - beforeHazardMS : 0;
        // Combo can need an off-shape colour. Reuse the inventory if a
        // timed-out ordinary search already required it for budgeting.
        if (requiredBombs) singleNotAttempted = @"bomb-return-required";
        else if (route.hazardTakeColors[0]) singleNotAttempted = @"hazard-route-satisfied";
        else if (incompatibleBase && fishCell >= 0) singleNotAttempted = @"incompatible-match-rule";
        if (!requiredBombs && fishCell >= 0 && !incompatibleBase && !cancel->load(std::memory_order_relaxed) && !solvedRoute()) {
            if (!rankedForRetry) fishingPlan = rankColors();
            singleNotAttempted = fishingPlan.selectedCount ? @"shared-search-budget-exhausted" : @"no-feasible-color";
        }
        for (unsigned choice = 0; choice < fishingPlan.selectedCount; ++choice) {
            if (cancel->load(std::memory_order_relaxed) || solvedRoute()) break;
            PHOrbSolveOptions trial = options;
            trial.fishCell = fishCell; trial.fishColor = fishingPlan.candidates[choice].color; trial.steps = fishSteps;
            trial.stopStalledAttackAlternatives = false;
            const unsigned pending = fishingPlan.selectedCount - choice - 1 + unsigned(sharedSolo ? hasMultiCell : multiEligible);
            if (sharedSolo) {
                trial.milliseconds = soloBudget.initialMS(elapsedMS(), pending);
            } else if (!solo) {
                const auto spent = elapsedMS();
                if (spent >= options.milliseconds) break;
                trial.milliseconds = unsigned(options.milliseconds - spent) / (1 + pending);
            }
            if (!trial.milliseconds) break;
            PHOrbSearchWithSoloRetry(trial, solo, assistCandidates.count != 0, *cancel,
                [&](const PHOrbSolveOptions &fishOptions, PHOrbRoute &candidate, bool retry) {
                    singleNotAttempted = @"";
                    const auto status = solveAttempt(fishOptions, candidate, retry ? @{@"soloRetry":@YES} : @{});
                    if (PHOrbPreferSearchCandidate(status, candidate, result, route, &fishOptions.goals, &selectedOptions.goals)) {
                        route = candidate; result = status; selectedOptions = fishOptions;
                        selectedAttemptIndex = NSInteger(attempts.count) - 1;
                    }
                    return status;
                }, [&] {
                    const unsigned extended = retryBudget(trial.milliseconds, pending);
                    if (!extended) attempts.lastObject[@"soloRetrySkipped"] = @"shared-budget-insufficient-for-longer-retry";
                    return extended;
                });
        }
        const auto beforeMultiMS = elapsedMS();
        if (requiredBombs) multiCoverage = @{@"started":@NO,@"reason":@"bomb-return-required"};
        else if (route.hazardTakeColors[0]) multiCoverage = @{@"started":@NO,@"reason":@"hazard-route-satisfied"};
        else if (multiEligible) multiCoverage = @{@"started":@NO,@"reason":
            cancel->load(std::memory_order_relaxed) ? @"cancelled" :
            incompatibleBase ? @"incompatible-match-rule" :
            route.fishing ? @"single-take-route-satisfied" : @"ordinary-route-satisfied"};
        // All multi-take target cells, inventory plans and final checks share
        // one fallback budget. Never grant one whole budget per color/cell.
        if (!requiredBombs && multiEligible && !incompatibleBase && !cancel->load(std::memory_order_relaxed) &&
            !(solvedRoute() && fullRecovery())) {
            std::vector<unsigned> cells;
            for (unsigned i = 0; i < board.width * board.height; ++i)
                if ((board.spinnerMask & (UINT64_C(1) << i)) && !(board.tapeMask & (UINT64_C(1) << i))) cells.push_back(i);
            const auto multiStarted = std::chrono::steady_clock::now();
            NSString *endReason = cells.empty() ? @"no-eligible-cell" : @"all-attempted";
            const unsigned initialPassMS = sharedSolo ? soloBudget.initialMS(elapsedMS(), 0) : options.milliseconds;
            unsigned passBudgetMS = initialPassMS;
            NSUInteger passAttempts = 0;
            NSString *retrySkipped = @"";
            std::vector<bool> retryGeometry(cells.size(),false);
            if (!passBudgetMS && !cells.empty()) endReason = @"shared-search-budget-exhausted";
            for (unsigned pass = 0; passBudgetMS && pass < 2; ++pass) {
                const auto passStarted = std::chrono::steady_clock::now();
                const auto multiDeadline = (solo ? passStarted : start) + std::chrono::milliseconds(passBudgetMS);
                bool timeLimited = false;
                passAttempts = 0; endReason = cells.empty() ? @"no-eligible-cell" : @"all-attempted";
                for (size_t index = 0; index < cells.size(); ++index) {
                    const auto now = std::chrono::steady_clock::now();
                    if (cancel->load(std::memory_order_relaxed) || now >= multiDeadline) {
                        endReason = cancel->load(std::memory_order_relaxed) ? @"cancelled" : @"deadline";
                        timeLimited |= now >= multiDeadline; break;
                    }
                    auto trial = multiBaseOptions; trial.fishCell = int(cells[index]);
                    const auto remainingMS = std::chrono::duration_cast<std::chrono::milliseconds>(multiDeadline - now).count();
                    trial.milliseconds = unsigned(remainingMS / (cells.size() - index));
                    if (!trial.milliseconds) { endReason = @"insufficient-slice"; timeLimited = true; break; }
                    PHOrbMultiFishingResult candidate;
                    // Required takes keep their full baseline retry share.
                    // With no missing colors, retain interrupted layout plans
                    // instead of retrying only zero-take ordinary movement.
                    const unsigned geometryExtra = (!pass || retryGeometry[index]) ? PHOrbMultiFishingMaxGeometryExtra : 0u;
                    const bool requireFullAssist = multiNeedsRecovery && solvedRoute();
                    const auto status = PHOrbSolveMultiFishing(board,trial,multiNeedsRecovery ? &multiRecovery : nullptr,
                        multiTiming,PHOrbMultiFishingMaxExchanges,*cancel,candidate,geometryExtra,requireFullAssist);
                    if (!pass) retryGeometry[index] = PHOrbRetryFishingGeometry(candidate.inventory.minimumExchanges,
                        candidate.geometryPlanSlicesExpired,candidate.geometryPlansBudgetSkipped,candidate.inventory.geometryDeadlineReached);
                    const auto candidateRoute = ExecutableMultiFishing(candidate);
                    auto described = trial; described.goals = candidate.route.count ? candidate.route.plan.goals : trial.goals;
                    described.fishColor = candidateRoute.fishColor;
                    NSMutableDictionary *attempt = SearchAttemptTrace(described,status,candidateRoute,start,now);
                    attempt[@"passBudgetMS"] = @(passBudgetMS);
                    [attempt addEntriesFromDictionary:MultiFishingAttemptDetails(candidate,trial.fishCell,board,multiTiming,trial.steps)];
                    if (multiNeedsRecovery) {
                        attempt[@"requireFullAssist"] = @(requireFullAssist);
                        if (candidate.route.count) [attempt addEntriesFromDictionary:
                            AssistAllocationTrace(multiRecovery,candidate.route.plan.predictedTurns)];
                    }
                    attempt[@"exchanges"] = FishingExchangesTrace(candidateRoute);
                    // Multi-take planning requests an inventory, not the default
                    // single-take colour zero. Name a colour only after a real
                    // exchange has been retained in the returned candidate.
                    if (!candidateRoute.fishingExchangeCount) [attempt removeObjectForKey:@"fishColor"];
                    // The multi-take result retains counts even when no route
                    // survived. Invalid/failed calls do not promise a breakdown.
                    attempt[@"evaluationBreakdownKnown"] = @(status != PHOrbSolveStatus::Invalid &&
                        status != PHOrbSolveStatus::Failed);
                    if (pass) {
                        attempt[@"soloRetry"] = @YES;
                        attempt[@"retryGeometry"] = @(geometryExtra != 0);
                    }
                    timeLimited |= candidate.searchBudgetExhausted || candidate.deadlineReached || candidate.columnGuideDeadlineReached ||
                        candidate.planSlicesExpired || candidate.plansBudgetSkipped || candidate.inventory.deadlineReached;
                    [attempts addObject:attempt]; [multiAttempts addObject:attempt]; ++passAttempts;
                    const bool solved = status == PHOrbSolveStatus::Solved && candidate.evaluation.goalsMet && candidate.evaluation.hazardsSafe;
                    // A mandatory shortage can bypass both ordinary movement
                    // and single entry. Retain the best replayable failure for
                    // the next tier without crediting an assist or a release.
                    if (solved || (requiredHeartTakes && PHOrbPreferSearchCandidate(status,candidateRoute,result,route,
                            &described.goals,&selectedOptions.goals))) {
                        multiResult = candidate; selectedMulti = true; route = candidateRoute; result = status;
                        selectedOptions = described; selectedAttemptIndex = NSInteger(attempts.count) - 1;
                        if (!solved) continue;
                        if (multiNeedsRecovery) {
                            const auto &plan = candidate.route.plan;
                            const auto shared = PHOrbSharedRecoveryL(&board,&multiBaseOptions.goals,&multiRecovery);
                            NSMutableDictionary *choice = PHOrbAssistRecoveryChoice(&plan.goals,&shared,&multiRecovery,
                                plan.predictedTurns,plan.providers);
                            choice[@"multiFishing"] = @YES;
                            selectedAssist = [choice copy];
                        }
                        if (fullRecovery()) { endReason = @"solved"; break; }
                    }
                }
                if (pass || !PHOrbShouldRetryMultiFishing(solo, cancel->load(std::memory_order_relaxed), passBudgetMS,
                        [endReason isEqual:@"solved"], timeLimited)) break;
                const unsigned extended = retryBudget(passBudgetMS, 0);
                if (!extended) { retrySkipped = @"shared-budget-insufficient-for-longer-retry"; break; }
                passBudgetMS = extended;
            }
            NSMutableArray *eligibleCells = [NSMutableArray array], *unsearchedCells = [NSMutableArray array];
            for (size_t index = 0; index < cells.size(); ++index) {
                [eligibleCells addObject:@(cells[index])];
                if (index >= passAttempts) [unsearchedCells addObject:@(cells[index])];
            }
            const auto wallMS = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - multiStarted).count();
            multiCoverage = @{@"started":@(multiAttempts.count != 0),@"eligibleCells":eligibleCells,@"attemptedCells":@(passAttempts),
                @"unsearchedCells":unsearchedCells,@"endReason":endReason,@"budgetMS":@(initialPassMS),
                @"soloRetry":[multiAttempts.lastObject objectForKey:@"soloRetry"] ?: @NO,@"soloRetrySkipped":retrySkipped,
                @"finalPassBudgetMS":@(passBudgetMS),@"wallElapsedMS":@(wallMS)};
        }
        // A feasible fixed attack is a baseline, not the end of optimization.
        // Only ordinary solo solutions enter this optional stage; all existing
        // timing, thorn, source and native execution gates remain authoritative.
        NSMutableDictionary *attackQuality = [@{@"started":@NO,@"selected":@NO,
            @"reason":@"not-eligible",@"attempts":@0} mutableCopy];
        const auto qualityStart = std::chrono::steady_clock::now();
        const uint64_t beforeQualityMS = std::chrono::duration_cast<std::chrono::milliseconds>(qualityStart-start).count();
        const unsigned qualityBudget = PHOrbAttackQualityBudget(solo,multiNeedsRecovery || assistCandidates.count,
            cancel->load(std::memory_order_relaxed),options,result,route,uint64_t(beforeQualityMS));
        if (!qualityBudget && solo && options.fixedBoard.mode==PHOrbFixedBoardMode::FourAttack &&
            result==PHOrbSolveStatus::Solved && !route.fishing && !selectedMulti)
            attackQuality[@"reason"]=cancel->load(std::memory_order_relaxed) ? @"cancelled" :
                multiNeedsRecovery || assistCandidates.count ? @"recovery-plan" :
                beforeQualityMS>=PHOrbSoloRetryMilliseconds ? @"shared-search-budget-exhausted" : @"not-eligible";
        if (qualityBudget && !selectedMulti) {
            PHOrbEvaluation retained{}; uint32_t damage=0; uint8_t contacts=0;
            PHOrbGoalSet stronger{};
            const unsigned upper=unsigned(board.width)*board.height/4;
            const bool baselineValid=PHOrbEvaluateRoute(board,route,selectedOptions,retained,damage,contacts) &&
                retained.goalsMet && retained.hazardsSafe && retained.fixedBoardSatisfied &&
                damage==route.thornDamage && contacts==route.thornContacts;
            const bool canImprove=baselineValid && PHOrbAttackQualityGoals(options.goals,retained.firstWaveFours,upper,stronger);
            attackQuality[@"reason"]=!baselineValid ? @"baseline-replay-failed" : @"four-bound-or-goal-capacity";
            attackQuality[@"baselineFirstWaveFours"]=@(retained.firstWaveFours);
            attackQuality[@"selectedFirstWaveFours"]=@(retained.firstWaveFours);
            attackQuality[@"baselineFirstWaveCombos"]=@(retained.firstWaveCombos);
            attackQuality[@"selectedFirstWaveCombos"]=@(retained.firstWaveCombos);
            if (canImprove) {
                attackQuality[@"started"]=@YES; attackQuality[@"budgetMS"]=@(qualityBudget);
                attackQuality[@"reason"]=@"no-improvement";
                const auto qualityDeadline=qualityStart+std::chrono::milliseconds(qualityBudget);
                PHOrbFishingPlan qualityPlan;
                const auto planSingleTake = [&](const PHOrbGoalSet &goals) {
                    if (fishCell<0) return;
                    singleNotAttempted=@"quality-budget-exhausted";
                    if (cancel->load(std::memory_order_relaxed) || std::chrono::steady_clock::now()>=qualityDeadline) return;
                    auto request=options; request.goals=goals; request.fishCell=fishCell;
                    qualityPlan=PHOrbPlanFishing(board,request);
                    attackQuality[@"singleFishingPlan"]=FishingPlanTrace(qualityPlan,fishCell);
                    if (!qualityPlan.selectedCount) singleNotAttempted=@"no-quality-color";
                };
                planSingleTake(stronger);
                std::vector<unsigned> qualityCells;
                if (multiEligible) for (unsigned i=0;i<board.width*board.height;++i)
                    if ((board.spinnerMask&(UINT64_C(1)<<i)) && !(board.tapeMask&(UINT64_C(1)<<i))) qualityCells.push_back(i);
                attackQuality[@"ordinary"]=@NO;
                unsigned attempted=0, multiQualityAttempts=0;
                for (unsigned choice=0;choice<=qualityPlan.selectedCount+qualityCells.size();++choice) {
                    const bool ordinary=choice==0;
                    const unsigned fishingChoices=qualityPlan.selectedCount+unsigned(qualityCells.size());
                    const auto now=std::chrono::steady_clock::now();
                    if (cancel->load(std::memory_order_relaxed) || now>=qualityDeadline) {
                        attackQuality[@"reason"]=cancel->load(std::memory_order_relaxed) ? @"cancelled" : @"deadline"; break;
                    }
                    auto trial=options;
                    if (!PHOrbAttackQualityGoals(options.goals,retained.firstWaveFours,upper,trial.goals)) break;
                    const unsigned remainingMS=unsigned(std::chrono::duration_cast<std::chrono::milliseconds>(qualityDeadline-now).count());
                    trial.milliseconds=ordinary ? (fishingChoices ? remainingMS-remainingMS/3 : remainingMS) :
                        remainingMS/(fishingChoices-choice+1);
                    if (!trial.milliseconds) { attackQuality[@"reason"]=@"insufficient-slice"; break; }
                    const bool multi=choice>qualityPlan.selectedCount;
                    PHOrbRoute candidate{}; PHOrbMultiFishingResult multiCandidate;
                    PHOrbSolveStatus status;
                    NSMutableDictionary *attempt;
                    if (ordinary) {
                        PHOrbRoute prefix=route;
                        const unsigned prefixSteps=fishingChoices ? PHOrbAttackPrefixSteps(route.count-1,trial.steps) : 0;
                        prefix.count=uint8_t(prefixSteps+1);
                        attackQuality[@"ordinary"]=@YES;
                        status=solveAttempt(trial,candidate,@{@"attackQuality":@YES,@"ordinaryQuality":@YES,
                            @"prefixSteps":@(prefixSteps)},prefixSteps ? &prefix : nullptr);
                        attempt=attempts.lastObject;
                    } else if (!multi) {
                        trial.fishCell=fishCell; trial.fishColor=qualityPlan.candidates[choice-1].color; trial.steps=fishSteps;
                        singleNotAttempted=@"";
                        status=solveAttempt(trial,candidate,@{@"attackQuality":@YES});
                        attempt=attempts.lastObject;
                    } else {
                        ++multiQualityAttempts;
                        trial.fishCell=int(qualityCells[choice-1-qualityPlan.selectedCount]);
                        status=PHOrbSolveMultiFishing(board,trial,nullptr,multiTiming,PHOrbMultiFishingMaxExchanges,
                            *cancel,multiCandidate,PHOrbMultiFishingMaxGeometryExtra);
                        candidate=ExecutableMultiFishing(multiCandidate);
                        auto described=trial; described.fishColor=candidate.fishColor;
                        attempt=SearchAttemptTrace(described,status,candidate,start,now);
                        [attempt addEntriesFromDictionary:MultiFishingAttemptDetails(multiCandidate,trial.fishCell,board,multiTiming,trial.steps)];
                        attempt[@"exchanges"]=FishingExchangesTrace(candidate); attempt[@"attackQuality"]=@YES;
                        if (!candidate.fishingExchangeCount) [attempt removeObjectForKey:@"fishColor"];
                        attempt[@"evaluationBreakdownKnown"]=@(status!=PHOrbSolveStatus::Invalid && status!=PHOrbSolveStatus::Failed);
                        [attempts addObject:attempt]; [multiAttempts addObject:attempt];
                    }
                    ++attempted;
                    attempt[@"qualityAccepted"]=@NO;
                    auto original=trial; original.goals=options.goals;
                    PHOrbEvaluation checked{}; uint32_t checkedDamage=0; uint8_t checkedContacts=0;
                    bool valid=false;
                    const bool strongerSolved=status==PHOrbSolveStatus::Solved && candidate.goalsMet;
                    const bool ordinaryPartial=ordinary && status==PHOrbSolveStatus::GoalsUnmet && PHOrbHasSearchCandidate(status,candidate);
                    if ((strongerSolved || ordinaryPartial) && candidate.hazardsSafe) {
                        if (multi) {
                            multiCandidate.route.plan.goals=original.goals;
                            valid=PHOrbEvaluateMultiFishing(board,multiCandidate.route,original,nullptr,checked);
                        } else valid=PHOrbEvaluateRoute(board,candidate,original,checked,checkedDamage,checkedContacts) &&
                            checkedDamage==candidate.thornDamage && checkedContacts==candidate.thornContacts;
                    }
                    if (valid) {
                        attempt[@"originalFirstWaveFours"]=@(checked.firstWaveFours);
                        attempt[@"originalEvaluation"]=FishingEvaluationTrace(checked,original.goals,multi);
                    }
                    if (cancel->load(std::memory_order_relaxed) || !valid || candidate.thornDamage>route.thornDamage) continue;
                    const bool extraCombo=ordinary && PHOrbPreferExtraCombo(board,route,retained,candidate,checked);
                    if (!extraCombo && !(strongerSolved && PHOrbPreferAttackQuality(checked,retained))) continue;
                    // Attempt diagnostics retain the temporary search target;
                    // execution and final replay use the original full contract.
                    if (multi) {
                        multiCandidate.evaluation=checked; candidate=ExecutableMultiFishing(multiCandidate);
                        multiResult=multiCandidate;
                    } else PHOrbApplyAttackQualityEvaluation(candidate,checked,original.goals);
                    route=candidate; selectedOptions=original; selectedMulti=multi;
                    selectedAttemptIndex=NSInteger(attempts.count)-1; retained=checked;
                    attempt[@"qualityAccepted"]=@YES;
                    attempt[@"qualityAcceptedAfterMS"]=@(std::chrono::duration<double,std::milli>(
                        std::chrono::steady_clock::now()-start).count());
                    attackQuality[@"selected"]=@YES; attackQuality[@"reason"]=@"improved";
                    attackQuality[@"selectedFirstWaveFours"]=@(retained.firstWaveFours);
                    attackQuality[@"selectedFirstWaveCombos"]=@(retained.firstWaveCombos);
                    attackQuality[@"improvement"]=extraCombo ? @"retained-groups-extra-combo" : @"more-first-wave-fours";
                    if (ordinary && PHOrbAttackQualityGoals(options.goals,retained.firstWaveFours,upper,stronger))
                        planSingleTake(stronger);
                }
                attackQuality[@"attempts"]=@(attempted);
                attackQuality[@"multiAttempts"]=@(multiQualityAttempts);
                if (cancel->load(std::memory_order_relaxed)) attackQuality[@"reason"]=@"cancelled";
                else if (std::chrono::steady_clock::now()>=qualityDeadline) attackQuality[@"reason"]=@"deadline";
                attackQuality[@"endReason"]=attackQuality[@"reason"];
                if ([attackQuality[@"selected"] boolValue]) attackQuality[@"reason"]=@"improved";
                if (multiQualityAttempts) multiCoverage=@{@"started":@YES,@"attackQuality":@YES,
                    @"attemptedCells":@(multiQualityAttempts),@"budgetMS":@(qualityBudget),
                    @"sharedWithSingleTake":@YES,@"soloRetry":@NO,@"endReason":attackQuality[@"endReason"]};
                else if (multiEligible) multiCoverage=@{@"started":@NO,@"attackQuality":@YES,@"attemptedCells":@0,
                    @"reason":attackQuality[@"endReason"]};
                attackQuality[@"wallElapsedMS"]=@(std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now()-qualityStart).count());
            }
        }
        const auto searchElapsed = elapsedMS();
        // Retain the original configured/shared budget for existing callers.
        // The selected attempt separately records its actual slice/retry budget.
        selectedOptions.milliseconds = options.milliseconds;
        const PHOrbSolveOptions checkedOptions = selectedOptions;
        NSDictionary *selectedAttempt = selectedAttemptIndex >= 0 ? attempts[NSUInteger(selectedAttemptIndex)] : @{};
        uint64_t totalEvaluated = 0, totalEvaluationCalls = 0, totalEvaluationCacheHits = 0;
        unsigned totalSearchPasses = 0, totalBacktracks = 0, maximumExploredDepth = 0;
        unsigned ordinarySearchPasses = 0, ordinaryBacktracks = 0, fishingRetries = 0;
        bool anyAttemptDeadlineReached = false, anyFishingAttempt = false;
        bool totalStatisticsComplete = attempts.count != 0;
        NSNumber *firstSolutionMS = nil, *lastImprovementMS = nil;
        uint64_t retryMS = 0;
        double attackAlternativeMS = 0;
        uint64_t attackAlternativeCandidates = 0;
        unsigned attackAlternativePasses = 0, attackAlternativeImprovements = 0;
        bool stoppedEarly = false;
        for (NSDictionary *attempt in attempts) {
            if ([attempt[@"firstSolutionMS"] isKindOfClass:NSNumber.class]) {
                const double offset = [attempt[@"startedAfterMS"] doubleValue];
                if (!firstSolutionMS) firstSolutionMS = @(offset + [attempt[@"firstSolutionMS"] doubleValue]);
                if (attempt == selectedAttempt) lastImprovementMS = @(offset + [attempt[@"lastImprovementMS"] doubleValue]);
            }
            if ([attempt[@"qualityAccepted"] boolValue]) lastImprovementMS = attempt[@"qualityAcceptedAfterMS"];
            if ([attempt[@"soloRetry"] boolValue]) retryMS += [attempt[@"wallElapsedMS"] unsignedLongLongValue];
            attackAlternativeMS += [attempt[@"attackAlternativeMS"] doubleValue];
            attackAlternativePasses += [attempt[@"attackAlternativePasses"] unsignedIntValue];
            attackAlternativeCandidates += [attempt[@"attackAlternativeCandidates"] unsignedLongLongValue];
            attackAlternativeImprovements += [attempt[@"attackAlternativeImprovements"] unsignedIntValue];
            stoppedEarly |= [attempt[@"attackAlternativesStoppedEarly"] boolValue];
            totalEvaluated += [attempt[@"evaluated"] unsignedLongLongValue];
            totalEvaluationCalls += [attempt[@"evaluationCalls"] unsignedLongLongValue];
            totalEvaluationCacheHits += [attempt[@"evaluationCacheHits"] unsignedLongLongValue];
            totalSearchPasses += [attempt[@"searchPasses"] unsignedIntValue];
            totalBacktracks += [attempt[@"backtracks"] unsignedIntValue];
            maximumExploredDepth = std::max(maximumExploredDepth, [attempt[@"exploredDepth"] unsignedIntValue]);
            anyAttemptDeadlineReached |= [attempt[@"deadline"] boolValue];
            if ([attempt[@"fishingRequested"] boolValue]) {
                anyFishingAttempt = true;
                // A multi-take retry can search several cells within a shared budget.
                if ([attempt[@"soloRetry"] boolValue]) ++fishingRetries;
            } else {
                ordinarySearchPasses += [attempt[@"searchPasses"] unsignedIntValue];
                ordinaryBacktracks += [attempt[@"backtracks"] unsignedIntValue];
            }
            totalStatisticsComplete &= [attempt[@"statisticsAvailable"] boolValue] && [attempt[@"evaluationBreakdownKnown"] boolValue];
        }
        // Retries and optional attack directions are subsets of the five
        // stages. Pair attack time with counts from the same attempts.
        const unsigned supplementAfterMS = soloBudget.carryMS(searchElapsed);
        NSDictionary *stageTiming = @{@"ordinaryMS":@(ordinaryMS), @"hazardFishingMS":@(hazardMS),
            @"singleFishingMS":@(beforeMultiMS - ordinaryMS - hazardMS),
            @"multiFishingMS":@(beforeQualityMS - beforeMultiMS), @"attackRefinementMS":@(searchElapsed - beforeQualityMS),
            @"retryMS":@(retryMS), @"attackAlternativeMS":@(attackAlternativeMS), @"attackAlternativesStoppedEarly":@(stoppedEarly),
            @"attackDirections":[attackDirections copy],
            @"attackAlternativePasses":totalStatisticsComplete ? @(attackAlternativePasses) : (id)NSNull.null,
            @"attackAlternativeCandidates":totalStatisticsComplete ? @(attackAlternativeCandidates) : (id)NSNull.null,
            @"attackAlternativeImprovements":totalStatisticsComplete ? @(attackAlternativeImprovements) : (id)NSNull.null,
            @"firstSolutionMS":firstSolutionMS ?: (id)NSNull.null, @"lastImprovementMS":lastImprovementMS ?: (id)NSNull.null,
            @"soloBudgetShared":@(sharedSolo), @"tierBudgetMS":sharedSolo ? @(soloBudget.remainingMS(0)) : (id)NSNull.null,
            @"fallbackReservedMS":@(soloBudget.fallbackMS()),
            @"supplementBeforeMS":sharedSolo ? @(soloBudget.supplementMS) : (id)NSNull.null,
            @"supplementAfterMS":sharedSolo ? @(supplementAfterMS) : (id)NSNull.null};
        // Evaluate the selected prediction on the worker, before a failed
        // recipe can hand off to another tier. No native reads or input here.
        if (cancel->load(std::memory_order_relaxed)) return;
        PHOrbBoard predicted{};
        const bool replayed = PHOrbHasSearchCandidate(result,route) &&
            PHOrbReplay(&board,&route,route.count - 1,&predicted);
        PHOrbEvaluation evaluation{};
        uint32_t thornDamage = 0; uint8_t thornContacts = 0;
        auto multiCheckOptions = multiBaseOptions; multiCheckOptions.fishCell = route.fishCell;
        const bool evaluationValid = replayed && (selectedMulti ?
            PHOrbEvaluateMultiFishing(board,multiResult.route,multiCheckOptions,multiNeedsRecovery ? &multiRecovery : nullptr,evaluation) :
            PHOrbEvaluateRoute(board,route,checkedOptions,evaluation,thornDamage,thornContacts));
        // A zero-exchange multi candidate still uses independent-source phases.
        if (selectedMulti && evaluationValid)
            evaluation.hazardsSafe &= PHOrbRemainingThornBudget(&board,&route,0,&checkedOptions.thorns,&thornDamage,&thornContacts);
        // Replay verifies the actual entry colors, donors and the full goals
        // in every phase. A diagnostic partial route can still fall short.
        const bool selectedHazard = route.hazardTakeColors[0] != 0;
        const unsigned takes = route.fishingExchangeCount ? route.fishingExchangeCount : unsigned(route.fishing);
        // Only a heart-only mask guarantees an extra heart on every take.
        const unsigned guaranteedTakes = selectedHazard ? unsigned(std::count(std::begin(route.hazardTakeColors),
            std::end(route.hazardTakeColors),1u << 5)) : takes;
        const bool verifiedReplay = evaluationValid && (result != PHOrbSolveStatus::Solved || guaranteedTakes >= requiredHeartTakes) &&
            route.thornDamage == thornDamage && route.thornContacts == thornContacts &&
            route.heartFours == evaluation.heartFours && route.heartMatches == evaluation.heartMatches &&
            evaluation.goalsMet == route.goalsMet && evaluation.combos == route.combos &&
            evaluation.firstWaveCombos == route.firstWaveCombos && evaluation.hazardsSafe == route.hazardsSafe &&
            evaluation.poisonErased == route.poisonErased && evaluation.mortalPoisonErased == route.mortalPoisonErased &&
            evaluation.unmatchedBombs == route.unmatchedBombs && evaluation.erased == route.erased &&
            evaluation.matchedGoals == route.matchedGoals && route.goalCount == checkedOptions.goals.count &&
            std::equal(std::begin(evaluation.goalHits),std::end(evaluation.goalHits),route.goalHits);
        const bool independent = selectedMulti || selectedHazard;
        const int independentSpinner = independent ? int(route.fishCell) : -1;
        const PHOrbPhaseSummaries *summaries = nullptr;
#ifdef PH_ORB_RUST_SHADOW
        const auto comparisonStart = std::chrono::steady_clock::now();
        const auto rust = verifiedReplay ? PHOrbCompareRustSimulation(predicted,checkedOptions,independentSpinner) :
            PHOrbRustComparison{"skipped", "unverified-replay"};
        const auto comparisonMicros = std::chrono::duration<double,std::micro>(
            std::chrono::steady_clock::now() - comparisonStart).count();
        summaries = &rust.summaries;
        NSDictionary *rustFishingTiming = verifiedReplay && independent && route.fishingExchangeCount && multiTiming.allowDonorWindow ?
            RustFishingTimingTrace(board.spinnerColors,route,multiTiming,@(generation)) : nil;
#endif
        NSDictionary *phases = verifiedReplay ? ColorPhaseTrace(predicted,checkedOptions,
            independentSpinner,leaderProof,originalLeaderGoals,summaries) : nil;
        NSDictionary *takeTrace = verifiedReplay && selectedHazard ? HazardTakeTrace(route) : nil;
        if (takeTrace) {
            NSMutableDictionary *detail = [phases mutableCopy];
            [detail addEntriesFromDictionary:takeTrace];
            detail[@"source"] = @"predicted-board-representative-takes";
            detail[@"scope"] = @"representative-takes-target-independent-other-shared-phases";
            phases = [detail copy];
        }
#ifdef PH_ORB_RUST_SHADOW
        // Keep the bounded phase table on this worker. Time includes the C++
        // reference and Rust comparison, outside the selected search budget.
        NSString *source = phases[@"summarySource"];
        NSDictionary *rustSimulation = @{@"generation":@(generation), @"abiVersion":@5, @"status":@(rust.status), @"reason":@(rust.reason),
            @"matchedPhases":@(rust.matchedPhases), @"waves":@(rust.waves), @"groups":@(rust.groups),
            @"sharedPhase":@(rust.sharedPhase), @"independentPhase":@(rust.independentPhase), @"wave":@(rust.wave),
            @"comparisonMicros":std::strcmp(rust.status,"skipped") ? @(comparisonMicros) : (id)NSNull.null,
            @"summarySource":source ?: (id)NSNull.null, @"usedPhases":[source isEqual:@"rust"] ? phases[@"phaseCount"] : @0};
        if (takeTrace) {
            NSMutableDictionary *report = [rustSimulation mutableCopy];
            [report addEntriesFromDictionary:takeTrace];
            report[@"scope"] = phases[@"scope"];
            rustSimulation = [report copy];
        }
#endif
        NSDictionary *fourLeaderOutcome = verifiedReplay && recordFourLeader ?
            FourLeaderOutcome(leaderProof,originalLeaderGoals,predicted,goalPlan[@"teamTurnTier"],evaluation) : nil;
        dispatch_async(dispatch_get_main_queue(), ^{
            PHOrbSession *session = weakSelf;
            if (!session || generation != session->_generation || session->_phase != PHOrbSessionPhase::Solving ||
                cancel->load(std::memory_order_relaxed)) return;
            if (sharedSolo) session->_soloSupplementMS = supplementAfterMS;
            NSMutableDictionary *trace = [session->_searchTrace mutableCopy];
            trace[@"stageTiming"] = stageTiming;
#ifdef PH_ORB_RUST_SHADOW
            trace[@"rustSimulation"] = rustSimulation;
            trace[@"rustFishingTiming"] = rustFishingTiming;
#endif
            // Frame callbacks cover the complete queued job, including retries.
            // A short solve may finish before two frames can be sampled.
            trace[@"solveWindow"] = @{@"machine":@(PHOrbSolverMachine()), @"requestedThreads":@(options.threads),
                @"frameSamples":@(session->_solveFrameSamples),
                @"maxFrameGapMS":session->_solveFrameSamples >= 2 ? @(session->_solveMaxFrameGap * 1000) : (id)NSNull.null,
                @"thermalStart":@(thermalStart), @"thermalEnd":@(NSProcessInfo.processInfo.thermalState)};
            trace[@"candidateAttempts"] = [attempts copy];
            trace[@"attackQuality"] = [attackQuality copy];
            trace[@"selectedAttemptIndex"] = @(selectedAttemptIndex);
            trace[@"selectedStatus"] = selectedAttempt[@"status"] ?: @"none";
            trace[@"soloRetrySkipped"] = soloRetrySkipped;
            trace[@"fishingEligibilityReason"] = fishingEligibility;
            trace[@"singleFishingEligibilityReason"] = singleFishingEligibility;
            trace[@"multiFishingEligibilityReason"] = multiEligibility;
            trace[@"hazardFishingEligibilityReason"] = hazardEligibility;
            trace[@"hazardFishingSelected"] = @(selectedHazard);
            trace[@"hazardFishingReason"] = hazardReason;
            trace[@"hazardFishingBudgetMS"] = @(hazardBudgetMS);
            if (requiredBombs) {
                trace[@"ordinarySearchSkipped"] = @"bomb-return-required";
                trace[@"requiredBombReturns"] = @(requiredBombs);
            }
            trace[@"singleFishingNotAttemptedReason"] = singleNotAttempted;
            trace[@"multiplayerSearchBudgetShared"] = @(!solo);
            trace[@"ordinaryStageBudgetMS"] = @(ordinaryStageMS);
            trace[@"fishingReservedBudgetMS"] = @(requiredBombs ? hazardBudgetMS : !solo ? options.milliseconds - ordinaryStageMS : 0);
            trace[@"fishingNotAttemptedReason"] = anyFishingAttempt ? @"" : requiredBombs ? hazardReason :
                incompatibleBase ? @"incompatible-match-rule" :
                ![fishingEligibility isEqual:@"eligible"] ? fishingEligibility :
                [attackQuality[@"started"] boolValue] ? attackQuality[@"reason"] :
                result == PHOrbSolveStatus::Solved ? @"ordinary-route-satisfied" :
                [multiCoverage[@"endReason"] isEqual:@"shared-search-budget-exhausted"] ||
                [singleNotAttempted isEqual:@"shared-search-budget-exhausted"] ? @"shared-search-budget-exhausted" :
                ![multiEligibility isEqual:@"eligible"] ? multiEligibility :
                !solo ? @"shared-search-budget-or-no-feasible-plan" : @"no-feasible-plan";
            const bool explainSearchFailure = result == PHOrbSolveStatus::NoRoute || result == PHOrbSolveStatus::GoalsUnmet ||
                result == PHOrbSolveStatus::Unsafe || result == PHOrbSolveStatus::InsufficientOrbs;
            NSString *fishingNotAttemptedMessage = @"";
            if (!anyFishingAttempt && explainSearchFailure) {
                fishingNotAttemptedMessage = requiredBombs ? @"共用搜尋時間已用完，未能開始交還爆彈的搜尋。" :
                    FishingNotAttemptedMessage(board,fishingEligibility,singleFishingEligibility,multiEligibility,multiCoverage);
            }
            trace[@"fishingNotAttemptedMessage"] = fishingNotAttemptedMessage;
            NSString *thornSearchRestrictionMessage = explainSearchFailure ? ThornSearchRestrictionMessage(board,options) : @"";
            trace[@"thornSearchRestrictionMessage"] = thornSearchRestrictionMessage;
            trace[@"colorRecoveryEligibilityReason"] = @(PHOrbColorRecoveryEligibilityReason(board,options));
            trace[@"colorRecoveryConfiguredPasses"] = @(options.recoveryPasses);
            trace[@"colorRecoveryOrdinarySearchPasses"] = @(ordinarySearchPasses);
            trace[@"colorRecoveryOrdinaryBacktracks"] = @(ordinaryBacktracks);
            trace[@"colorRecoveryStatisticsScope"] = @"ordinary-attempt-totals-not-recovery-only";
            trace[@"fishingRetries"] = @(fishingRetries);
            trace[@"fishingPlan"] = FishingPlanTrace(fishingPlan, fishCell);
            trace[@"multiFishingAttempts"] = [multiAttempts copy];
            trace[@"multiFishingCoverage"] = multiCoverage;
            trace[@"multiFishingSelected"] = @(selectedMulti);
            trace[@"geometryExtraExchanges"] = selectedMulti ? selectedAttempt[@"geometryExtraExchanges"] ?: @0 : @0;
            trace[@"statisticsScope"] = @"selected-attempt";
            trace[@"initialBudgetMS"] = @(options.milliseconds);
            trace[@"selectedBudgetMS"] = selectedAttempt[@"budgetMS"] ?: @0;
            trace[@"selectedWallElapsedMS"] = selectedAttempt[@"wallElapsedMS"] ?: @0;
            trace[@"statisticsAvailable"] = selectedAttempt[@"statisticsAvailable"] ?: @NO;
            trace[@"evaluationBreakdownKnown"] = selectedAttempt[@"evaluationBreakdownKnown"] ?: @NO;
            trace[@"deadlineKnown"] = selectedAttempt[@"deadlineKnown"] ?: @NO;
            trace[@"stepLimit"] = selectedAttempt[@"stepLimit"] ?: @(checkedOptions.steps);
            trace[@"beam"] = selectedAttempt[@"beam"] ?: @(checkedOptions.beam);
            trace[@"totalEvaluated"] = @(totalEvaluated);
            trace[@"totalEvaluationCalls"] = @(totalEvaluationCalls);
            trace[@"totalEvaluationCacheHits"] = @(totalEvaluationCacheHits);
            trace[@"totalSearchPasses"] = @(totalSearchPasses); trace[@"totalBacktracks"] = @(totalBacktracks);
            trace[@"maximumExploredDepth"] = @(maximumExploredDepth);
            trace[@"anyAttemptDeadlineReached"] = @(anyAttemptDeadlineReached);
            trace[@"totalStatisticsComplete"] = @(totalStatisticsComplete);
            trace[@"goals"] = PHOrbGoalsJSON(&checkedOptions.goals);
            trace[@"goalCount"] = @(checkedOptions.goals.count);
#ifdef PH_ORB_RUST_SHADOW
            // Search may add the required L through an exchange or choose
            // a different provider. Retain the start board with the final goals.
            NSDictionary *inventory = trace[@"rustInventory"];
            if (![inventory[@"goals"] isEqual:trace[@"goals"]] ||
                [inventory[@"bonusFirstWave"] boolValue] != checkedOptions.goals.bonusFirstWave)
                trace[@"rustInventory"] = RustInventoryTrace(board,checkedOptions.goals,trace[@"generation"]);
#endif
            trace[@"totalElapsedMS"] = @(searchElapsed);
            session->_solveOptions = checkedOptions;
            if (selectedAssist.count && verifiedReplay && result == PHOrbSolveStatus::Solved) {
                NSMutableDictionary *plan = [session->_goalPlan mutableCopy];
                plan[@"available"] = @YES; plan[@"assistRecoveryBlocker"] = @"";
                plan[@"goals"] = selectedAssist[@"goals"]; plan[@"assistRecoveryChoice"] = selectedAssist;
                plan[@"assistRecoveryTargetTurns"] = selectedAttempt[@"targetLTurns"];
                plan[@"assistRecoveryNaturalTick"] = selectedAttempt[@"naturalTickCredit"];
                plan[@"message"] = PHOrbGoalsDescription(plan[@"goals"]);
                plan[@"assistRecoveryMessage"] = [selectedAttempt[@"naturalTickCredit"] boolValue] ?
                    @"採用回復 L 加正常回合扣減 1，下一穩定回合須實讀為 0" :
                    @"已規劃足量回復 L，下一穩定回合須實讀為 0";
                session->_goalPlan = [plan copy];
                NSMutableDictionary *decision = [session->_assistTrace mutableCopy];
                decision[@"choice"] = selectedAssist; decision[@"actualConfirmed"] = @NO;
                decision[@"targetLTurns"] = plan[@"assistRecoveryTargetTurns"];
                decision[@"naturalTickCredit"] = plan[@"assistRecoveryNaturalTick"];
                decision[@"status"] = @"planned"; decision[@"blocker"] = @"";
                decision[@"reason"] = plan[@"assistRecoveryMessage"];
                session->_assistTrace = [decision copy]; trace[@"assistRecovery"] = session->_assistTrace;
            }
            trace[@"path"] = RouteCells(route); trace[@"elapsedMS"] = @(route.elapsedMS);
            // Retained failed candidates need their own fishing coordinates too,
            // before a team-tier retry can replace this searchTrace.
            trace[@"fishing"] = @(route.fishing); trace[@"fishCell"] = @(route.fishCell); trace[@"fishColor"] = @(route.fishColor);
            if (selectedAttempt[@"hazardFishing"] && !route.fishingExchangeCount) {
                trace[@"fishCell"] = selectedAttempt[@"fishCell"];
                [trace removeObjectForKey:@"fishColor"];
            }
            trace[@"fishingExchanges"] = FishingExchangesTrace(route);
            trace[@"evaluated"] = @(route.evaluated); trace[@"deadline"] = @(route.deadlineReached);
            trace[@"evaluationCalls"] = @(route.evaluationCalls); trace[@"evaluationCacheHits"] = @(route.evaluationCacheHits);
            trace[@"searchPasses"] = @(route.searchPasses); trace[@"backtracks"] = @(route.backtracks);
            trace[@"beamSelection"] = BeamSelectionTrace(route.beamSelection);
            trace[@"beamExpansion"] = selectedAttempt[@"beamExpansion"] ?: @{@"known":@NO};
            trace[@"fiveGroupGuide"] = selectedAttempt[@"fiveGroupGuide"] ?: @{};
            if (selectedAttempt[@"spinnerGuide"]) trace[@"spinnerGuide"] = selectedAttempt[@"spinnerGuide"];
            trace[@"squareRecoveryPasses"] = @(route.squareRecoveryPasses);
            trace[@"cascadeRecoveryPasses"] = @(route.cascadeRecoveryPasses);
            trace[@"heartThreeGuidePasses"] = @(route.heartThreeGuidePasses);
            trace[@"heartFourGuidePasses"] = @(route.heartFourGuidePasses);
            trace[@"heartRecoveryGuidePasses"] = @(route.heartRecoveryGuidePasses);
            trace[@"attackAlternativePasses"] = @(route.attackAlternativePasses);
            trace[@"attackAlternativeCandidates"] = @(route.attackAlternativeCandidates);
            trace[@"attackAlternativeImprovements"] = @(route.attackAlternativeImprovements);
            trace[@"sixFourRepairPasses"] = @(route.sixFourRepairPasses);
            trace[@"sixFourRepairCandidates"] = @(route.sixFourRepairCandidates);
            trace[@"sixFourGuidePasses"] = @(route.sixFourGuidePasses);
            trace[@"sixFourGuideCandidates"] = @(route.sixFourGuideCandidates);
            trace[@"exploredDepth"] = @(route.exploredDepth);
            trace[@"status"] = SolveStatusName(result);
            NSString *failureMessage = MultiFishingFailureMessage(SolveFailureMessage(result, board,
                checkedOptions, session->_goalPlan, assistCandidates.count != 0, fishingPlan),board,multiBaseOptions.goals,multiAttempts);
            if (requiredBombs && result == PHOrbSolveStatus::NoRoute) {
                failureMessage = [NSString stringWithFormat:@"本盤須把 %u 顆爆彈交還轉轉，可用 %u 幀。",requiredBombs,multiTiming.remainingFrames];
                if (anyFishingAttempt) {
                    const bool limited = [hazardReason isEqual:@"deadline"] || [hazardReason isEqual:@"shared-search-budget-exhausted"];
                    failureMessage = [failureMessage stringByAppendingString:limited ? @"搜尋達到時限，尚未找到安全路徑。" :
                        @"搜尋未找到能等到換色並滿足全部目標的路徑。"];
                }
            }
            NSDictionary *closest = nil;
            if (explainSearchFailure && (attempts.count > 1 || (requiredHeartTakes && attempts.count))) {
                closest = PHOrbClosestFailedAttempt(attempts, PHOrbGoalsJSON(&multiBaseOptions.goals));
                if (closest) { trace[@"closestFailedAttempt"] = closest; failureMessage = [failureMessage stringByAppendingFormat:@"\n%@",closest[@"message"]]; }
            }
            if (fishingNotAttemptedMessage.length) failureMessage = [failureMessage stringByAppendingFormat:@"\n%@",fishingNotAttemptedMessage];
            if (thornSearchRestrictionMessage.length) failureMessage = [failureMessage stringByAppendingFormat:@"\n%@",thornSearchRestrictionMessage];
            if (result != PHOrbSolveStatus::Solved) trace[@"reason"] = failureMessage;
            if (verifiedReplay) {
                trace[@"predictedBoard"] = BoardTrace(predicted);
                trace[@"colorPhases"] = phases;
                trace[@"evaluation"] = FishingEvaluationTrace(evaluation,checkedOptions.goals,independent,
                    selectedHazard ? HazardEvaluationScope : nil);
                if (independent) trace[@"evaluationScope"] = trace[@"evaluation"][@"scope"];
                if (takeTrace) {
                    const unsigned variants = PHOrbSpinnerVariants(&board);
                    const unsigned shared = (board.spinnerMask & ~(UINT64_C(1) << route.fishCell)) ? variants : 1;
                    trace[@"predictedBoardSource"] = @"representative-takes";
                    trace[@"takeCombinationCount"] = takeTrace[@"takeCombinationCount"];
                    trace[@"cppVerifiedPhaseCount"] = @(variants * shared * [takeTrace[@"takeCombinationCount"] unsignedIntValue]);
                    trace[@"fishingTiming"] = HazardFishingTimingTrace(board.spinnerColors,route,multiTiming);
                }
                if (board.spinnerMask) trace[@"spinnerLeaderProof"] = leaderProof;
                if (fourLeaderOutcome) trace[@"fourLeaderOutcome"] = fourLeaderOutcome;
            }
            session->_searchTrace = [trace copy];
            [session rememberFailedSearch];
            // Rebuild from the saved recipe so enemy absorption, total Combo
            // (including its bonus sources), low HP and hazards are all checked
            // again for the shield goals. No new skill turn is started here.
            if ((explainSearchFailure || result == PHOrbSolveStatus::IncompatibleGoals) &&
                [session tryNextTeamTurnPlan:SolveStatusName(result) goals:PHOrbGoalsJSON(&checkedOptions.goals)]) return;
            // A failed preferred preparation is not an output failure: output
            // was never searched on this board, so fall back instead of stopping.
            const bool priorityPreparation = session->_eightPrep.active && session->_eightPrep.priority;
            if (session->_auto.eight() && result != PHOrbSolveStatus::Solved && result != PHOrbSolveStatus::Cancelled && !priorityPreparation)
                [session rememberEightBlock:@{@"message":@"本次求路未取得完整輸出路徑",@"search":session->_searchTrace}];
            if (session->_auto.eight() && (result == PHOrbSolveStatus::InsufficientOrbs ||
                result == PHOrbSolveStatus::GoalsUnmet || result == PHOrbSolveStatus::NoRoute ||
                (priorityPreparation && result != PHOrbSolveStatus::Solved && result != PHOrbSolveStatus::Cancelled)) &&
                [session recoverEightSolve]) return;
            if ((result != PHOrbSolveStatus::Solved && result != PHOrbSolveStatus::GoalsUnmet && result != PHOrbSolveStatus::Unsafe) || route.count < 2) {
                if (explainSearchFailure) [session retainFixedOnceStep];
                session->_phase = PHOrbSessionPhase::Stopped;
                session->_message = [session stageAbsorbFailure:failureMessage];
                if (session->_auto.active() || session->_oneShot) [session queueStop:session->_message];
                return;
            }
            if (!verifiedReplay) {
                trace[@"status"] = @"replay-failed"; trace[@"reason"] = @"路徑重播校驗失敗，已停止";
                session->_searchTrace = [trace copy]; [session rememberFailedSearch];
                [session queueStop:@"路徑重播校驗失敗，已停止"]; session->_phase = PHOrbSessionPhase::Fault;
                return;
            }
            if (session->_preview.enemyTurn.known && !PHOrbCanTakeEnemyTurn(&session->_preview,evaluation.heartMatches>0)) {
                if (board.spinnerMask) {
                    trace[@"status"] = @"insufficient-release-hp";
                    trace[@"reason"] = @"這條路徑的首批回血不足以承受敵傷上限";
                    session->_searchTrace = [trace copy]; [session rememberFailedSearch];
                }
                if ([session tryNextTeamTurnPlan:@"insufficient-release-hp" goals:PHOrbGoalsJSON(&checkedOptions.goals)]) return;
                [session queueStop:@"這條路徑的首批回血不足以承受敵傷上限"]; return;
            }
            trace[@"fixedConstraints"] = FixedConstraintTrace(evaluation,checkedOptions.fixedBoard,board,trace[@"evaluation"][@"scope"]);
            session->_route = route; session->_phase = PHOrbSessionPhase::Preview; session->_previewAt = session->_now;
            session->_searchTrace = [trace copy];
            if (board.spinnerMask && result == PHOrbSolveStatus::Solved) [session recordSpinnerSummary:session->_searchTrace];
            NSString *summary = [NSString stringWithFormat:@"預計 %u Combo（不含天降／加算）· %u 步 · 約 %.1f 秒",
                route.combos, route.count - 1, (route.count - 1) * StepDuration(session->_preview)];
            if (session->_auto.eight()) summary = [NSString stringWithFormat:
                @"首消 %u Combo＋已核對隊長加算 %@ · %u 步 · 約 %.1f 秒",
                evaluation.firstWaveCombos,session->_goalPlan[@"leaderAddedCombos"] ?: @0,
                route.count - 1,(route.count - 1) * StepDuration(session->_preview)];
            else if (checkedOptions.activity.firstWaveOnly || checkedOptions.goals.comboFirstWave) summary = [NSString stringWithFormat:
                @"首消 %u Combo（不含加算）· %u 步 · 約 %.1f 秒",evaluation.firstWaveCombos,
                route.count - 1,(route.count - 1) * StepDuration(session->_preview)];
            else if (checkedOptions.goals.minimumFirstWaveCombos)
                summary = [summary stringByAppendingFormat:@"\n首消 %u Combo（要求至少 %u）",
                    evaluation.firstWaveCombos,checkedOptions.goals.minimumFirstWaveCombos];
            if (session->_eightPrep.active) summary = [session->_eightPrep.plan[@"scoreTurn"] boolValue] ?
                [NSString stringWithFormat:@"等待回合：首消 %u Combo · %u 步；下回合核對技能後轉色輸出",
                    evaluation.firstWaveCombos,route.count - 1] :
                [NSString stringWithFormat:@"準備回合：只消一組三珠 · %u 步；下回合核對技能後輸出",route.count - 1];
            if (checkedOptions.fishCell >= 0 && (!route.goalsMet || !route.hazardsSafe)) summary = [summary stringByAppendingFormat:
                @"\n本次撈%@珠搜尋未取得完整且安全的路徑，未開始轉珠。",
                @[@"火",@"水",@"木",@"光",@"闇",@"心"][checkedOptions.fishColor]];
            else if (selectedHazard) {
                NSArray *names = @[@"邪魔",@"毒",@"猛毒",@"爆彈"];
                NSMutableArray *moves = [NSMutableArray array];
                for (unsigned i = 0; i < route.fishingExchangeCount; ++i) {
                    NSString *hazard = names[route.fishingExchanges[i].leave - PHOrbJammer];
                    [moves addObject:[NSString stringWithFormat:@"撈%@，交還%@",PHOrbColorTitle(route.hazardTakeColors[i]),hazard]];
                }
                summary = [summary stringByAppendingFormat:@"\n%@。每次等轉轉換色後再繼續，取色與換色共預留 %.1f 秒。",
                    [moves componentsJoinedByString:@" → "],RouteFishingWaitSeconds(session->_preview,route)];
            } else if (route.fishingExchangeCount) {
                NSMutableArray *takes = [NSMutableArray array];
                for (unsigned i = 0; i < route.fishingExchangeCount; ++i)
                    [takes addObject:@[@"火",@"水",@"木",@"光",@"闇",@"心"][route.fishingExchanges[i].take]];
                summary = [summary stringByAppendingFormat:@"\n連續撈珠 %u 次：%@；每次等指定色並確認交換，預留等待共 %.1f 秒。",
                    route.fishingExchangeCount,[takes componentsJoinedByString:@" → "],RouteFishingWaitSeconds(session->_preview,route)];
            } else if (route.fishing) summary = [summary stringByAppendingFormat:
                @"\n路徑會從轉轉格撈出%@珠：走到旁邊後等該色出現才進入，最多多等 %.1f 秒。",
                @[@"火",@"水",@"木",@"光",@"闇",@"心"][route.fishColor], FishWaitSeconds(session->_preview)];
            else if (board.spinnerMask && std::all_of(board.flags, board.flags + board.width * board.height,
                [](uint32_t flags) { return (flags & PHOrbFlagLocked) != 0; }))
                summary = [summary stringByAppendingString:@"\n全盤珠子已鎖定，路徑可穿過轉轉格；封條仍不可穿越。"];
            else if (board.spinnerMask) summary = [summary stringByAppendingFormat:
                @"\n路徑避開轉轉；Combo 與目標按全部 %u 種可能色序的最低結果顯示。", PHOrbSpinnerVariants(&board)];
            if (board.tapeMask) summary = [summary stringByAppendingString:@"\n已繞開封條。"];
            if (route.thornContacts) summary = [summary stringByAppendingFormat:
                @"\n荊棘碰觸 %u 次 · 傷害上限 %u · 首批%@ %u 組；未把回血與抗性計入可承受傷害。",
                route.thornContacts, route.thornDamage, options.allowThornsWithHeartMatch ? @"心珠消除" : @"心四連",
                options.allowThornsWithHeartMatch ? route.heartMatches : route.heartFours];
            if (options.allowPoisonWithHeartFour && route.poisonErased && route.heartFours)
                summary = [summary stringByAppendingFormat:@"\n首消心四連已達成；按隊伍設定允許消毒／猛毒，合計最多 %u 顆。", route.poisonErased];
            if (checkedOptions.allowCascadeShapes && checkedOptions.cascadeRefillPossible)
                summary = [summary stringByAppendingString:@"\n盤內堆疊依既有珠預測；未預測新天降，新珠可能接上或改變形狀。"];
            if (evaluation.masterAwakenings) {
                if (evaluation.masterActive) summary=[summary stringByAppendingFormat:
                    @"\n達人多色：預測 %u 攻擊色，%u 個有效覺醒；含等待與放手預留 %.2f／%.2f 秒%@。",
                    evaluation.masterColors,evaluation.masterAwakenings,
                    double(evaluation.masterRequiredFrames)/session->_preview.fps,
                    double(evaluation.masterLimitFrames)/session->_preview.fps,
                    evaluation.masterFollowUpBasisPoints ? [NSString stringWithFormat:@"，五色追加比例 %u%%（非傷害保證）",
                        evaluation.masterFollowUpBasisPoints/100] : @""];
                else summary=[summary stringByAppendingString:evaluation.masterTimingKnown ?
                    @"\n達人多色：本路徑未符合攻擊色或時間條件，未計入加成。" :
                    @"\n達人多色：操作時間證據不足，未計入加成。"];
            }
            summary = [summary stringByAppendingFormat:@"\n求路耗時 %u ms（全部候選）\n選中候選 %u ms／預算 %u ms · %@ · 步數上限 %u",
                unsigned(searchElapsed), route.elapsedMS, [selectedAttempt[@"budgetMS"] unsignedIntValue],
                route.deadlineReached ? @"候選已到時間上限" : @"候選未到時間上限",
                [selectedAttempt[@"stepLimit"] unsignedIntValue]];
            if (fishingRetries) summary = [summary stringByAppendingFormat:
                @"\n撈珠搜尋逾時後共重試 %u 次，按各次搜尋紀錄計算。", fishingRetries];
            if (!route.goalsMet) {
                NSArray<NSDictionary *> *goals = PHOrbGoalsJSON(&checkedOptions.goals);
                NSMutableArray<NSString *> *missing = [NSMutableArray array];
                if (checkedOptions.activity.preparation) [missing addObject:
                    @"未找到只消一組三珠、無後續連鎖且保留轉色珠量足夠的路徑"];
                if (evaluation.firstWaveCombos < checkedOptions.goals.minimumFirstWaveCombos) [missing addObject:
                    [NSString stringWithFormat:@"未達成首消門檻（%u／%u Combo）",
                        evaluation.firstWaveCombos,checkedOptions.goals.minimumFirstWaveCombos]];
                NSString *fixedMissing=FixedConstraintFailureMessage(trace[@"fixedConstraints"]);
                if (fixedMissing.length) [missing addObject:fixedMissing];
                NSString *phaseMissing = trace[@"colorPhases"][@"missingInAnyFailedPhaseNames"];
                if (phaseMissing.length) [missing addObject:[NSString stringWithFormat:@"未達標候選的顏色缺口：%@",phaseMissing]];
                for (unsigned g = 0; g < checkedOptions.goals.count; ++g) if (route.goalHits[g] < checkedOptions.goals.items[g].count)
                    [missing addObject:[NSString stringWithFormat:@"未達成：%@（%u／%u）",
                        PHOrbGoalDescriptionForScope(goals[g],checkedOptions.allowCascadeShapes), route.goalHits[g], checkedOptions.goals.items[g].count]];
                summary = [NSString stringWithFormat:@"%@\n%@", [missing componentsJoinedByString:@"\n"], summary];
            }
            session->_message = !route.hazardsSafe ? [NSString stringWithFormat:
                @"未找到符合妨礙處理條件的路徑：毒／猛毒消除最多 %u 顆（猛毒最多 %u 顆）、首批未消爆彈最多 %u 顆%@。未開放執行；可先用技能改盤。\n%@",
                route.poisonErased, route.mortalPoisonErased, route.unmatchedBombs,
                route.thornContacts && !PHOrbThornRecoverySatisfied(evaluation,options) ?
                    (options.allowThornsWithHeartMatch ? @"、荊棘路徑缺少首消有效心珠組" : @"、荊棘路徑未消出心四連") : @"", summary] : !route.goalsMet ? [NSString stringWithFormat:@"%@\n%@",
                GoalsUnmetHeadline(evaluation,checkedOptions.goals,checkedOptions.fixedBoard.forbiddenMatchColors), summary] : route.goalCount ?
                [NSString stringWithFormat:@"%@ %u／%u 項\n%@",
                    checkedOptions.allowCascadeShapes && checkedOptions.cascadeRefillPossible ? @"既有珠模擬預計達成" : @"盤面目標已達成",
                    route.matchedGoals, route.goalCount, summary] : summary;
            if (!route.hazardsSafe)
                session->_message = [PoisonFailureContext(evaluation, options) stringByAppendingString:session->_message];
            if (!route.goalsMet || !route.hazardsSafe) {
                [session retainFixedOnceStep];
                if (session->_stageAvoidColors) session->_message = [session stageAbsorbFailure:session->_message];
                // Keep this replayed candidate's exact unmet goals and hazard
                // evidence when the later multi-take fallback also fails.
                // The no-candidate path may still replace an initial shortage.
                if (multiAttempts.count) session->_message = [session->_message stringByAppendingFormat:@"\n%@",
                    MultiFishingFailureMessage(@"",board,multiBaseOptions.goals,multiAttempts)];
                if (closest) session->_message = [NSString stringWithFormat:@"%@\n%@%@",closest[@"message"],
                    [closest[@"index"] integerValue] == selectedAttemptIndex ? @"" : @"目前顯示的路徑：",session->_message];
                if (fishingNotAttemptedMessage.length) session->_message = [session->_message stringByAppendingFormat:@"\n%@",fishingNotAttemptedMessage];
                if (thornSearchRestrictionMessage.length) session->_message = [session->_message stringByAppendingFormat:@"\n%@",thornSearchRestrictionMessage];
                trace[@"reason"] = session->_message; session->_searchTrace = [trace copy];
                [session rememberFailedSearch];
            }
            if ((session->_auto.active() || session->_oneShot) && (!route.goalsMet || !route.hazardsSafe)) [session queueStop:session->_message];
        });
      }
    });
}
- (void)finishNativeFrame {
    NSString *reason = nil;
    if (![_engine finishInput:&reason]) {
        _inputFault = true;
        [self queueStop:reason ?: @"輸入恢復失敗，已停止"];
        _phase = PHOrbSessionPhase::Fault; _ownedOrb = 0; _staged = false;
    }
}
// Before-frame and after-frame reads can both be the first observation of
// the native tick. Only call after validating the pending exit and tokens.
- (BOOL)observeHazardReturn:(const PHOrbSnapshot *)state {
    const unsigned fish = _route.fishCell;
    const auto timing = MultiFishingTiming(*state);
    // A rollover alone cannot prove the first tick if a frame was missed or
    // the move clock reset. Check the exit sample before retiring the wait.
    const unsigned window = timing.settleFramesPerWait + timing.spinnerPeriodFrames + 1;
    if (!timing.remainingFrames || timing.remainingFrames > _donorExitFrames ||
        _donorExitFrames - timing.remainingFrames > window) {
        _executionElapsed = std::max(0.0,_now - _startedAt);
        [self recordFishingTimeFailure:FishingTimeCheck{} state:state limit:RouteExecutionLimit(_preview,_route,_fixedGestureMS)];
        [self queueStop:@"妨礙珠交回後的操作時計異常或已超過換色時限，已停止"];
        return NO;
    }
    if (state->board.types[fish] >= PHOrbBasicTypes) return YES;
    [_engine allowHazardReturn:0];
    _donorExitFrames = 0;
    _expected = *state;
    if (!_recordingExecution || !_executionHistory.count) return YES;
    NSMutableDictionary *record = [_executionHistory.lastObject mutableCopy];
    NSMutableArray *entries = [record[@"fishEntries"] mutableCopy];
    NSMutableDictionary *entry = [entries.lastObject mutableCopy];
    if (![entry[@"exitConfirmed"] boolValue]) return YES;
    entry[@"convertedColor"] = @(state->board.types[fish]);
    entry[@"convertedCountdown"] = @(state->spinnerCountdown);
    entry[@"convertedAvailableFrames"] = @(timing.remainingFrames);
    entry[@"convertedElapsedMS"] = @(unsigned(std::max(0.0,_now - _startedAt) * 1000));
    entries[entries.count - 1] = entry;
    record[@"fishEntries"] = entries;
    _executionHistory[_executionHistory.count - 1] = [record copy];
    return YES;
}
- (BOOL)readFrameAutomation:(PHOrbSnapshot *)state reason:(NSString **)reason {
    if ([_engine readAutomation:state frame:_frame reason:reason]) return YES;
    if (!_route.hazardTakeColors[0] || !_ownedOrb ||
        (_phase != PHOrbSessionPhase::Running && _phase != PHOrbSessionPhase::Releasing)) return NO;
    // A retiring team can leave the same drag awaiting cleanup. Revoke
    // the spinner and the intent before a raw read can supply any evidence.
    if (_phase != PHOrbSessionPhase::Releasing || _releaseComplete) {
        NSString *failure = reason ? *reason : nil;
        [self queueStop:failure ?: @"交還妨礙珠時無法確認隊伍，已停止並放開"];
    }
    PHOrbSnapshot raw{};
    if (![_engine read:&raw frame:_frame reason:nil] || !raw.present || !raw.valid || raw.multiplayerDisabled ||
        raw.multiplayer.kind != PHOrbMultiplayerNone || !PHOrbSameTurn(&_expected,&raw)) return NO;
    const bool released = _releaseStaged && !raw.dragged;
    if (!released && (raw.phase != 2 || raw.boardTransition || raw.dragged != _ownedOrb)) return NO;
    *state = raw;
    return YES;
}
- (void)beforeFrame:(PHBattleFrame)frame time:(NSTimeInterval)time {
    [self finishNativeFrame]; // Also retries an earlier restoration failure.
    _frame = frame; _now = _frameAt = time;
    if (_phase == PHOrbSessionPhase::Solving && std::isfinite(time) && time > _solveLastFrame) {
        if (_solveFrameSamples) _solveMaxFrameGap = std::max(_solveMaxFrameGap, time - _solveLastFrame);
        _solveLastFrame = time;
        ++_solveFrameSamples;
    }
    _staged = _releaseStaged = false;
    if (_fixedOnceStep && (!frame.ready || !frame.enabled || frame.epoch != _fixedOnceOrigin.identity.epoch ||
        frame.player != _fixedOnceOrigin.identity.player)) _fixedOnceStep = nil;
    if (_oneShot && (!frame.ready || !frame.enabled)) [self queueStop:@"功能狀態已改變，已取消轉一次"];
    if (_auto.active() && ![self executing]) {
        [self beforeAutomationFrame:frame time:time]; return;
    }
    if (_inputFault || ![self executing]) return;
    NSString *reason = nil;
    PHOrbSnapshot current{};
    const bool currentLeaders = [_goalPlan[@"leaderSource"] isEqual:@"current-team"];
    BOOL read = _smartOnceActive ? [self readSmartOnceState:&current frame:frame reason:&reason] :
        (_auto.active() || _fixedOnceActive || _minimumTotalCombo || currentLeaders || _openingInFlight || _openingPuzzlePending ||
        [self needsSkillTurnRead]) ?
        [self readFrameAutomation:&current reason:&reason] : [_engine read:&current frame:frame reason:&reason];
    if ([self handleFourWait:&current read:read]) return;
    if (read && PHOrbBattleEnded(&current)) {
        _hasLive = true; _live = current;
        if (!_route.hazardTakeColors[0] || _phase != PHOrbSessionPhase::Releasing || _releaseComplete)
            [self queueStop:BattleEndMessage(current)];
        // The private manager is already removed; native result handling owns
        // any former drag. Do not send a release into this terminal scene.
        _ownedOrb = 0; _phase = PHOrbSessionPhase::Stopped; _recordingExecution = false;
        return;
    }
    if (!read || !current.valid || current.multiplayerDisabled ||
        !PHOrbSameTurn(&_expected, &current) || current.phase != 2) {
        // The private manager has already been removed. Never inject stale
        // cleanup into a new scene/multiplayer; native input now owns release.
        if (_phase != PHOrbSessionPhase::Releasing || _releaseComplete)
            [self queueStop:@"回合、場景或可操作狀態已改變，已停止"];
        _ownedOrb = 0; _phase = PHOrbSessionPhase::Stopped; _recordingExecution = false;
        return;
    }
    const bool multiplayer = !PHBattleIsSinglePlayer(current.identity.entryMode, current.identity.multiplayer);
    if (multiplayer && !PHOrbMultiplayerWindow(&current)) {
        [self queueStop:reason ?: @"多人已交接、同步、結算或計時結束，已停止輸入"];
        _ownedOrb = 0; _phase = PHOrbSessionPhase::Stopped; _recordingExecution = false;
        return;
    }
    _live = current; _hasLive = true;
    if (_solveOptions.allowCascadeShapes && !_solveOptions.cascadeRefillPossible && (_phase != PHOrbSessionPhase::Releasing || _releaseComplete) &&
        !PHOrbSameNoSkyfall(&_preview,&current)) {
        [self queueStop:@"盤內掉落形狀所需的無天降來源已改變，已停止並放開"];
        if (_phase != PHOrbSessionPhase::Releasing) return;
    }
    if (_smartOnceActive && (_phase == PHOrbSessionPhase::Arming || _phase == PHOrbSessionPhase::Running ||
        (_phase == PHOrbSessionPhase::Releasing && _releaseComplete)) &&
        ![self validateSmartOnce:&current beforeTouch:_phase == PHOrbSessionPhase::Arming] && _phase != PHOrbSessionPhase::Releasing) return;
    if (_fixedOnceActive && (_phase != PHOrbSessionPhase::Releasing || _releaseComplete) &&
        ![self checkFixedOnce:&current beforeTouch:_phase == PHOrbSessionPhase::Arming] && _phase != PHOrbSessionPhase::Releasing) return;
    if (_auto.active()) {
        const BOOL observed = [self observeAutomation:&current read:read reason:reason];
        // A pre-touch closure can return to rule waiting without starting a
        // gesture. A busy window must not turn that deferral into a stop.
        if (observed && ![self executing]) return;
        if (observed && current.automation.busy) [self queueStop:@"轉珠前技能或動畫狀態已改變，已停止"];
        // Fall through to the existing owned-orb release path when needed.
    }
    if (!_auto.eight() && ((_phase == PHOrbSessionPhase::Arming) || (_phase == PHOrbSessionPhase::Running)) &&
        (((_auto.active() || _smartOnceActive || currentLeaders) && ![self validateAssistRecovery:&current]) ||
         (_auto.active() && ![self validateUnmatchableRecovery:&current]) ||
         ((_auto.active() || _smartOnceActive || _minimumTotalCombo || currentLeaders) && ![self validateEnemyCombo:&current]))) {
        // A failure revokes holds, while retaining the existing owned release.
        if (_phase != PHOrbSessionPhase::Releasing) return;
    }
    if (_auto.eight() && ((_phase == PHOrbSessionPhase::Arming) || (_phase == PHOrbSessionPhase::Running)) &&
        (!PHOrbSameEightTeam(&_preview.eight,&current.eight) || !PHOrbSameEnemyCombo(&_preview.enemyCombo,&current.enemyCombo))) {
        [self queueStop:@"8 人輸入前固定隊伍或吸收狀態已改變，已停止"];
    }
    if (_phase == PHOrbSessionPhase::Arming) {
        if (!frame.enabled || !PHOrbCanPreview(&current) || !SamePosition(current, _preview)) {
            [self queueStop:@"執行前盤面或開關已改變，請重新讀盤"]; return;
        }
        if (![self hasThornBudget:&current]) {
            [self queueStop:@"執行前荊棘傷害預算已不符合，已停止"]; return;
        }
        if (_route.fishing && !FishingTimingUnchanged(current,_preview)) {
            [self queueStop:@"連續撈珠的轉轉色表或時間資料已改變，未開始轉珠"]; return;
        }
        // A preparation delay cannot keep an expired gesture armed. Check
        // remaining route time on every frame, including the peer-clock cost
        // of the still-pending delay; continuation uses its native move clock.
        if (time - _requestedAt > 2 || !HasRouteTime(current, _route, std::max(0.0,ArmDelay - (time - _requestedAt)))) {
            [self queueStop:time - _requestedAt > 2 ? @"開始轉珠等候超過 2 秒，已停止" :
                @"剩餘操作時間不足以完成路徑及必要等待，未開始轉珠"]; return;
        }
        if (time - _requestedAt < ArmDelay) return;
        if (_fixedOnceActive || (_auto.active() && _activeProfile[@"fixedPlan"])) {
            const unsigned ms=[_fixedStage[@"board"][@"maxGestureMS"] unsignedIntValue];
            const auto reserved = _route.fishingExchangeCount ? RouteFishingReservation(current,_route) : PHOrbTimedFishingReservation{};
            const double needed = _route.fishingExchangeCount ? (reserved.valid ? double(reserved.requiredFrames)/current.fps : 1e9) :
                (_route.count-1)*StepDuration(current)+RouteFishingWaitSeconds(current,_route)+TimeMargin;
            if (ms && needed>double(ms)/1000) { [self queueStop:@"固定計畫路徑超過此步操作時間，未開始拖珠"]; return; }
            if (!_fixedOnceActive) _fixedConsumed=true;
        }
        _phase = PHOrbSessionPhase::Running; _startedAt = _stepAt = _sentAt = time;
        _expected = current;
    }
    if (_phase == PHOrbSessionPhase::Running) {
        _executionElapsed = std::max(0.0, time - _startedAt);
        const double executionLimit = RouteExecutionLimit(_preview,_route,_fixedGestureMS);
        const bool readyForStep = _target == _confirmed && time - _stepAt >= StepSeconds;
        NSString *stopReason = !frame.enabled ? @"總開關或前景狀態已改變，已停止" :
            !PHInputIsQuiet(&current.input) ? @"偵測到手動操作，已停止並放開" :
            !current.ordinary ? @"盤面操作限制已改變，已停止" :
            _route.fishing && multiplayer && ((current.multiplayer.kind != PHOrbMultiplayerThree &&
                current.multiplayer.kind != PHOrbMultiplayerThreeSolo) || _auto.active() ||
                !_oneShot || !_oneShotBound || !PHOrbSameTurn(&_oneShotOrigin,&current)) ? @"本次 3 人／單人續玩手動撈珠授權已改變，已停止" :
            _route.fishing && !FishingTimingUnchanged(current,_preview) ? @"轉轉色表、速度或讀取狀態已改變，已停止撈珠" : nil;
        if (!stopReason && _route.fishing && !_awaitingStart) {
            const auto check = RemainingFishingTime(current,_route,unsigned(_confirmed),executionLimit - _executionElapsed,
                readyForStep,_donorExitFrames);
            if (!check.fits) {
                [self recordFishingTimeFailure:check state:&current limit:executionLimit];
                stopReason = @"剩餘時間不足以完成後續取色與路徑，已停止並放開";
            }
        }
        if (!stopReason) stopReason = multiplayer && TimeAvailable(current) <= TimeMargin ? @"多人剩餘時間不足，已停止並放開" :
            time < _startedAt ? @"執行時鐘異常，已停止" :
            time - _startedAt > executionLimit ? [NSString stringWithFormat:@"轉珠執行超過 %.1f 秒上限（已確認 %lu／%u 步），已停止",
                executionLimit, (unsigned long)_confirmed, _route.count ? _route.count - 1 : 0] :
            !current.dragged && !_awaitingStart ? @"遊戲已結束拖珠，已停止" : nil;
        if (stopReason) {
            [self queueStop:stopReason];
        } else if (!_awaitingStart && current.dragged != _ownedOrb) {
            [self queueStop:@"拖珠已由遊戲接管，已停止"]; _ownedOrb = 0; _phase = PHOrbSessionPhase::Stopped; _recordingExecution = false; return;
        } else if (!SameFishingPosition(current,_expected,_route,unsigned(_confirmed))) {
            [self queueStop:@"盤面與已確認步驟不同，已停止"];
        } else if (!_awaitingStart && !RemainingFishingThornBudget(current,_route,unsigned(_confirmed))) {
            [self queueStop:@"撈珠期間 HP 或待結算傷害已不夠完成剩餘路徑，已停止並放開"];
        } else if (_route.hazardTakeColors[0] && _donorExitFrames) {
            if ([self observeHazardReturn:&current] && _donorExitFrames) _message = @"妨礙珠已交回轉轉，等待原生換色…";
        }
        if (_phase == PHOrbSessionPhase::Running && !_awaitingStart && readyForStep &&
            !(_route.hazardTakeColors[0] && _donorExitFrames)) {
            if (_route.fishingExchangeCount && _confirmed + 1 == _route.count && !MultiFishingReadyToRelease(current)) {
                _message = @"路徑完成，等待珠子穩定後核對放手…";
            } else if (_confirmed + 1 == _route.count) {
                // Re-evaluate the actual board at the release boundary. Do
                // not reuse a solver score or credit the dragged orb twice.
                PHOrbEvaluation evaluation{};
                const bool valid = _route.fishingExchangeCount ?
                    PHOrbEvaluateMultiFishingBoard(current.board,_route.fishCell,_solveOptions,evaluation) :
                    PHOrbEvaluateWithOptions(current.board,_solveOptions,evaluation);
                if (valid) PHOrbApplyMasterRelease(evaluation,current.masterClock,current.fps,
                    _executionElapsed,unsigned(std::ceil(TimeMargin*current.fps)));
                [self recordExecution:@"release-check" state:&current evaluation:valid ?
                    FishingEvaluationTrace(evaluation,_solveOptions.goals,_route.fishingExchangeCount != 0,
                        _route.hazardTakeColors[0] ? HazardReleaseScope : nil) : @{@"valid":@NO}];
                const bool survives=!_preview.enemyTurn.known || PHOrbCanTakeEnemyTurn(&current,evaluation.heartMatches>0);
                if (!valid || !evaluation.goalsMet || !evaluation.hazardsSafe || !survives ||
                    (_route.thornContacts && !PHOrbThornRecoverySatisfied(evaluation,_solveOptions))) {
                    NSString *failure = !valid ? @"放手前無法核對實際盤面" :
                        !survives ? @"放手前的 HP 與實際心消無法承受敵傷上限" : !evaluation.goalsMet ? @"放手前實際盤面未達成全部目標" :
                        !evaluation.hazardsSafe ? @"放手前實際盤面未通過毒／爆彈處理條件" :
                        _solveOptions.allowThornsWithHeartMatch ? @"放手前荊棘路徑缺少首消有效心珠組" : @"放手前荊棘路徑缺少首消心四連";
                    [self queueStop:[self stageAbsorbFailure:[failure stringByAppendingString:@"；已停止並放開"]]];
                } else {
                    if (_auto.eight() && _eightPrep.active) {
                        // Consume the one-turn allowance when release is committed,
                        // even if Stop interrupts receipt of the native release.
                        _eightPrep.used = _eightPrep.awaiting = true;
                        NSMutableDictionary *trace = [_eightPrep.trace mutableCopy];
                        trace[@"status"] = @"release-committed"; trace[@"releaseEvaluation"] = EvaluationTrace(evaluation,_solveOptions.goals);
                        _eightPrep.trace = [trace copy];
                    }
                    _phase = PHOrbSessionPhase::Releasing; _releaseComplete = true; _message = @"路徑完成，正在放開…";
                }
            } else if (_route.fishingExchangeCount && _route.cells[_confirmed + 1] == _route.fishCell &&
                !MultiFishingReadyToEnter(current,_route,unsigned(_confirmed + 1))) {
                _message = @"等待轉轉穩定並轉出下一次需要的顏色…";
            } else if (!_route.fishingExchangeCount && _route.fishing && !_fishEntered && _route.cells[_confirmed + 1] == _route.fishCell &&
                !(current.orbMotionKnown && current.orbMotion[_route.fishCell] == 0 &&
                  current.spinnerCountdownKnown && current.spinnerCountdown >= FishMinCountdown &&
                  current.board.types[_route.fishCell] == _route.fishColor)) {
                _message = @"等待轉轉轉出路徑需要的顏色…"; // Keep holding the orb next to the cell.
            } else {
                const bool entering = _route.fishing && _route.cells[_confirmed + 1] == _route.fishCell;
                if (entering && _route.hazardTakeColors[0]) {
                    const int index = FishingExchangeAt(_route,unsigned(_confirmed + 1),false);
                    const uint8_t color = current.board.types[_route.fishCell];
                    _route.fishingExchanges[index].take = color;
                    if (!index) _route.fishColor = color;
                }
                if (entering && _recordingExecution && _executionHistory.count) {
                    // Device evidence: how long the hold took and how many frames were left.
                    NSMutableDictionary *record = [_executionHistory.lastObject mutableCopy];
                    if (_route.hazardTakeColors[0]) {
                        record[@"fishColor"] = @(_route.fishColor);
                        record[@"fishingExchanges"] = FishingExchangesTrace(_route);
                    }
                    record[@"fishEntry"] = @{@"step":@(_confirmed + 1), @"cell":@(_route.fishCell),
                        @"color":@(current.board.types[_route.fishCell]), @"countdown":@(current.spinnerCountdown),
                        @"elapsedMS":@(unsigned(_executionElapsed * 1000)),
                        @"sinceLastStepMS":@(unsigned(std::max(0.0, time - _stepAt) * 1000))};
                    if (_route.fishingExchangeCount) {
                        NSMutableArray *entries = [record[@"fishEntries"] mutableCopy] ?: [NSMutableArray array];
                        NSMutableDictionary *entry = [record[@"fishEntry"] mutableCopy];
                        entry[@"exchange"] = @(FishingExchangeAt(_route,unsigned(_confirmed + 1),false));
                        entry[@"spinnerBoard"] = BoardTrace(current.board); entry[@"confirmed"] = @NO;
                        entry[@"remainingFrames"] = @(current.remainingFrames);
                        entry[@"availableFrames"] = @(MultiFishingTiming(current).remainingFrames);
                        entry[@"multiplayerClockKnown"] = @(current.multiplayer.clockKnown);
                        entry[@"multiplayerRemainingSeconds"] = @(current.multiplayer.remainingSeconds);
                        entry[@"sourceMotionKnown"] = @(current.orbMotionKnown);
                        entry[@"sourceMotion"] = @(current.orbMotion[_route.fishCell]);
                        [entries addObject:entry]; record[@"fishEntries"] = entries;
                    }
                    _executionHistory[_executionHistory.count - 1] = [record copy];
                }
                _fishEntered |= entering;
                _target = _confirmed + 1; _stepAt = _sentAt = time;
            }
        }
    }
    if (_phase == PHOrbSessionPhase::Releasing) {
        // Stop can arrive after began but before the native acknowledgement.
        // Only the captured starting token with unchanged board/turn is ours.
        if (!_ownedOrb && _awaitingStart && _startSent && _route.count &&
            current.dragged == _preview.board.tokens[_route.cells[0]] &&
            PHInputIsQuiet(&current.input) && SamePosition(current, _preview))
            _ownedOrb = current.dragged;
        if (!current.dragged || !_ownedOrb || current.dragged != _ownedOrb) {
            if (_releaseComplete) [self queueStop:@"遊戲已接管放開，已停止"];
            _ownedOrb = 0; _phase = PHOrbSessionPhase::Stopped; _recordingExecution = false;
            return;
        }
        if (_releaseComplete && _stageAvoidColors && [self validateEnemyCombo:&current] && !SamePosition(current,_expected))
            [self queueStop:[self stageAbsorbFailure:@"放手前避色盤面已改變，取消本次光 L"]];
        const bool soloFishing = _route.fishing && !multiplayer;
        if (_releaseComplete && !_stageAvoidColors && (_requiredWaitRules || _solveOptions.attack.roster.known || currentLeaders ||
            (soloFishing && _preview.enemyCombo.valid) || [_goalPlan[@"recoveryInventory"][@"requiredTakes"] unsignedIntValue]))
            [self validateEnemyCombo:&current];
        if (_releaseComplete && soloFishing) {
            // An ignored release retries here without re-entering Running.
            // Recheck the held token and both clocks against the last accepted board.
            _executionElapsed = std::max(0.0,time - _startedAt);
            const double limit = RouteExecutionLimit(_preview,_route,_fixedGestureMS);
            const auto check = RemainingFishingTime(current,_route,unsigned(_confirmed),limit - _executionElapsed,false,_donorExitFrames);
            const auto fish = _route.fishCell;
            const bool changedHeld = current.board.tokens[fish] == _ownedOrb && current.board.types[fish] != _expected.board.types[fish];
            if (!frame.enabled || !PHInputIsQuiet(&current.input)) {
                [self queueStop:@"放手前功能狀態或手動輸入已改變，已停止"];
            } else if ((_route.hazardTakeColors[0] && _donorExitFrames) || !current.ordinary || changedHeld ||
                !FishingTimingUnchanged(current,_preview) || (_route.fishingExchangeCount && !MultiFishingReadyToRelease(current)) ||
                !SameFishingPosition(current,_expected,_route,unsigned(_confirmed)) ||
                !RemainingFishingThornBudget(current,_route,unsigned(_confirmed))) {
                [self queueStop:@"放手前轉轉換色或盤面狀態已改變，已停止"];
            } else if (time < _startedAt || !check.fits) {
                [self recordFishingTimeFailure:check state:&current limit:limit];
                [self queueStop:@"撈珠後的放手時間已不足，已停止"];
            }
        }
        if (_releaseComplete && _fixedOnceActive && !SameFishingPosition(current,_expected,_route,unsigned(_confirmed)))
            [self queueStop:@"跟隨模板：放手前盤面已改變，取消本次轉珠"];
        if (_releaseComplete && (_preview.assistRecovery.valid || _preview.unmatchableRecovery.valid)) {
            if ([self validateAssistRecovery:&current] && [self validateUnmatchableRecovery:&current] &&
                !SameFishingPosition(current,_expected,_route,unsigned(_confirmed)))
                [self queueStop:@"放手前隊伍規劃的盤面已改變，取消本次路徑"];
        }
        if (_releaseComplete && _solveOptions.attack.roster.known &&
            std::any_of(std::begin(_solveOptions.attack.roster.members),std::end(_solveOptions.attack.roster.members),
                [](const PHOrbAttackMember &member) { return member.masterRainbow!=0; })) {
            PHOrbEvaluation value{};
            const bool valid=_route.fishingExchangeCount ?
                PHOrbEvaluateMultiFishingBoard(current.board,_route.fishCell,_solveOptions,value) :
                PHOrbEvaluateWithOptions(current.board,_solveOptions,value);
            if (valid) {
                _executionElapsed=std::max(0.0,time-_startedAt);
                PHOrbApplyMasterRelease(value,current.masterClock,current.fps,_executionElapsed,
                    unsigned(std::ceil(TimeMargin*current.fps)));
                [self recordExecution:@"release-check" state:&current evaluation:
                    FishingEvaluationTrace(value,_solveOptions.goals,_route.fishingExchangeCount!=0,
                        _route.hazardTakeColors[0] ? HazardReleaseScope : nil)];
            }
        }
        current.verifyFixedRelease = _releaseComplete && _fixedOnceActive;
        current.verifyTeamRelease = _releaseComplete && (_preview.assistRecovery.valid || _preview.unmatchableRecovery.valid);
        current.verifyCascadeShapes = _releaseComplete && _solveOptions.allowCascadeShapes && !_solveOptions.cascadeRefillPossible;
        const bool guardedRelease = _releaseComplete && (_stageAvoidColors || current.verifyFixedRelease || current.verifyTeamRelease ||
            current.verifyCascadeShapes || soloFishing);
        if (!guardedRelease) current.enemyCombo.avoidAttributeColors = 0;
        _expected = current;
        // Use the dragged orb's actual cell when a partial move was rejected.
        NSUInteger cell = 0;
        const NSUInteger cells = current.board.width * current.board.height;
        for (; cell < cells; ++cell) if (current.board.tokens[cell] == _ownedOrb) break;
        _staged = cell < cells && current.present && !current.boardTransition &&
            [_engine stageCell:cell down:NO beginning:NO expected:&current frame:frame reason:&reason];
        _releaseStaged = _staged;
        if (!_staged && guardedRelease) { [self queueStop:[self stageAbsorbFailure:reason ?: @"放手前狀態已改變，取消本次路徑"]]; return; }
        if (!_staged) {
            _ownedOrb = 0;
            if (_releaseComplete || !_route.hazardTakeColors[0]) [self queueStop:reason ?: @"已停止輸入，等待遊戲結束拖珠"];
            _phase = PHOrbSessionPhase::Stopped; _recordingExecution = false;
        }
        return;
    }
    if (_phase != PHOrbSessionPhase::Running) return;
    // Tall phone layouts defer selection from began to the following held
    // frame. Send began once, then retain the private input bank while waiting.
    // Every native frame still needs a hold, including between route cells.
    if (_route.fishingExchangeCount) {
        PHOrbBoard predicted{};
        if (!_awaitingStart && _target != _confirmed &&
            !PHOrbReplayFishingStep(&current.board,&_route,unsigned(_target),&predicted)) {
            [self queueStop:@"輸入前取色或供珠與計畫不符，已停止並放開"]; return;
        }
        if (_route.hazardTakeColors[0] && _target != _confirmed && FishingExchangeAt(_route,unsigned(_target),true) >= 0) {
            const auto donor = current.board.tokens[_route.cells[_target]];
            if (!donor || donor == _ownedOrb || current.board.tokens[_route.fishCell] != _ownedOrb) {
                [self queueStop:@"轉轉出口的持珠或妨礙珠已改變，已停止"]; return;
            }
            // The native preflight consumes one grant, including on a retry.
            [_engine allowHazardReturn:donor];
        }
        _fishStepOrigin = current;
    }
    if (_fixedOnceActive && _awaitingStart && !_startSent) { _fixedOnceStep = nil; _fixedConsumed = true; }
    current.verifyCascadeShapes = _solveOptions.allowCascadeShapes && !_solveOptions.cascadeRefillPossible;
    _staged = [_engine stageCell:_route.cells[_target] down:YES beginning:(_awaitingStart && !_startSent)
        expected:&current frame:frame reason:&reason];
    if (!_staged) [self queueStop:[self stageAbsorbFailure:reason ?: @"輸入前校驗失敗，已停止"]];
    else {
        if (_awaitingStart && !_startSent) _fixedOnceStep = nil;
        if (_fourPuzzle && !_fourInputSent) {
            _fourInputSent=true; [self recordFourBoard:@"first-input" state:&current reason:nil];
        }
        _startSent = true; ++_sentFrames;
    }
}
- (void)afterFrame:(PHBattleFrame)frame time:(NSTimeInterval)time {
    _frame = frame; _now = time;
    if (_fourRecoveryPending || _fourRecoveryRequested) return; // PHFourSession owns skill receipts and settling.
    if (_dungeonBound && frame.player &&
        (frame.player != _dungeonIdentity.player || frame.epoch != _dungeonIdentity.epoch)) {
        _dungeonCaptureRequested = _dungeonBound = false; _dungeonFloors = nil; _dungeonPages = nil; _dungeonSamples = nil;
        _dungeonDefinitionSets = nil; _dungeonSampleKey = nil; _dungeonMetadata = nil; _dungeonLastStop = nil;
        _dungeonTableSHA = nil; _dungeonStatus = @"not-requested"; _dungeonIdentity = {};
        _dungeonCursor = _dungeonRefreshCursor = _dungeonDropped = 0;
    }
    if (_inputFault) return;
    const BOOL active = [self executing];
    const bool requested = [self hasBoardRequest];
    if (!requested && (!frame.ready || !frame.enabled)) return;
    const bool monitoring = requested || _watchNextBoard;
    // Retain in-battle timing and outstanding native receipts independently
    // of the UI. Neither passive consumer requests full diagnostic sampling.
    const bool progress = !monitoring && [self observingBattleProgress];
    const bool readinessOnly = !monitoring && !_dungeonCaptureRequested && !progress;
    if (readinessOnly && !_uiReadiness && !_countdownReadiness) return;
    double interval = readinessOnly ? 0.25 : 0.10;
    if (_dungeonCaptureRequested && !monitoring && !progress && !_live.present && !_uiReadiness && !_countdownReadiness)
        interval = 0.75;
    if (!active && !_auto.active() && !_oneShot && time >= _lastRead &&
        time - _lastRead < interval) return;
    _lastRead = time;
    PHOrbSnapshot current{}; NSString *reason = nil;
    const bool eightProgress = !_auto.active() && !_oneShot && !active && !_readQueued &&
        ((_phase == PHOrbSessionPhase::Stopped) || (_phase == PHOrbSessionPhase::Idle)) &&
        _eightSkillPending && _eightSkillStarted && (!_eightSkillAcknowledged || !_eightSkillSettled) &&
        [_engine respondsToSelector:@selector(readEightProgress:expected:frame:reason:)];
    const bool currentLeaders = !_auto.active() && [_goalPlan[@"leaderSource"] isEqual:@"current-team"];
    BOOL read = _smartOnceActive ? [self readSmartOnceState:&current frame:frame reason:&reason] :
        eightProgress ? [_engine readEightProgress:&current expected:&_eightHistory frame:frame reason:&reason] :
        (_auto.active() || _fixedOnceActive || _smartOnceActive || ((_minimumTotalCombo || currentLeaders) && (active || _readQueued || _oneShot ||
            _phase == PHOrbSessionPhase::Solving || _phase == PHOrbSessionPhase::Preview)) ||
        _openingInFlight || _openingPuzzlePending || _stageResumeProfile ||
        [self needsSkillTurnRead]) ?
        [self readFrameAutomation:&current reason:&reason] : [_engine read:&current frame:frame reason:&reason];
    if (!_auto.active() && read && PHOrbSameEightMatch(&_eightHistory,&current)) {
        [self rememberEightSkill:&current];
        if (ResolvingOrbs(current.phase) || current.multiplayer.resolvePending) {
            if (_eightBoardSubmitted) _auto.sawResolve = true;
            else _eightPausedResolve = true;
        }
    }
    _hasLive = read; _live = current;
    _liveReadReason = [reason copy] ?: @""; _lastReadUptime = NSProcessInfo.processInfo.systemUptime;
    if ([self handleFourWait:&current read:read]) return;
    if (monitoring || _dungeonCaptureRequested) [self refreshBattleObservation:read active:active time:time];
    if (_watchNextBoard && read && (!current.present || PHOrbBattleEnded(&current) ||
        !PHBattleSameIdentity(&_preview.identity, &current.identity))) _watchNextBoard = false;
    if (_fixedOnceStep && !_auto.active() && !active && read && (!current.present || current.phase != 2 || current.dragged ||
        !SamePosition(current,_fixedOnceOrigin) || (current.automation.valid &&
        current.automation.skillUses != _fixedOnceOrigin.automation.skillUses))) _fixedOnceStep = nil;
    if (!read) {
        [self recordReadIssue:&current reason:reason ?: @"戰鬥資料未通過讀取校驗" multiplayer:YES];
    }
    if ([self tryCountdownAutomatic:&current read:read active:active]) return;
    if (readinessOnly) {
        if (_historyBound || _skillUseHistory.count) [self observeRuleHistory:&current read:read];
        return;
    }
    if (_oneShot) {
        const bool multiplayer = _oneShotOrigin.multiplayer.kind != PHOrbMultiplayerNone;
        const bool fourReleased=_fourPuzzle && _releaseStaged && PHFourReleased(_oneShotOrigin,current);
        if (!read || !current.valid || !current.present || current.multiplayerDisabled || !_oneShotBound ||
            (!fourReleased && (!PHBattleSameIdentity(&_oneShotOrigin.identity, &current.identity) || current.wave != _oneShotOrigin.wave ||
            !PHOrbSameMultiplayerTurn(&_oneShotOrigin.multiplayer, &current.multiplayer)))) {
            [self queueStop:!read ? (reason ?: @"讀盤失敗，已取消轉一次") :
                @"場景、本機席位或回合已改變，已取消轉一次"];
        } else if (multiplayer && !active &&
            (!PHOrbCanPreview(&current) || !SamePosition(current, _oneShotOrigin) || TimeAvailable(current) <= TimeMargin)) {
            [self queueStop:!PHOrbCanPreview(&current) ? (reason ?: @"多人操作窗口已關閉") :
                @"求路前後盤面或剩餘時間已改變，請重新按轉一次"];
        } else if (multiplayer && active && !_releaseStaged && !PHOrbMultiplayerWindow(&current)) {
            [self queueStop:reason ?: @"多人操作窗口已關閉，已停止本次輸入"];
        } else if (_fixedOnceActive && !active && (_now < _fixedOnceCheckedAt || _now - _fixedOnceCheckedAt >= 0.25)) {
            if (![self checkFixedOnce:&current beforeTouch:YES]) return;
            _live = current;
        }
        if (_smartOnceActive && !active && ![self validateSmartOnce:&current beforeTouch:YES]) return;
    }
    if (!_auto.active()) [self observeRuleHistory:&current read:read];
    if (!_auto.active() && _openingInFlight && _openingStarted && read && current.valid && current.automation.valid && !current.multiplayerDisabled &&
        PHBattleSameIdentity(&_openingBefore.identity, &current.identity)) {
        if (current.automation.skillUses == _openingBefore.automation.skillUses + 1) _openingAcknowledged = true;
        if (!_openingAcknowledged && !current.boardTransition && current.phase == 2 && current.settled && !current.automation.busy && !current.dragged) {
            _openingStarted = false;
            NSMutableDictionary *record = [_openingLog.lastObject mutableCopy]; record[@"status"] = @"unconfirmed";
            _openingLog[_openingLog.count - 1] = [record copy];
        }
        [self finishOpeningIfConfirmed:&current];
    }
    if (_auto.active() && ![self observeAutomation:&current read:read reason:reason]) return;
    if (active && _staged) {
        if (!read || !current.valid || current.multiplayerDisabled ||
            (_route.hazardTakeColors[0] && (!current.present || PHOrbBattleEnded(&current))) ||
            (!PHOrbSameTurn(&_expected, &current) && !(_auto.eight() && _releaseStaged && !current.dragged &&
                PHOrbSameEightMatch(&_auto.origin,&current)) &&
                !(_fourPuzzle && _releaseStaged && PHFourReleased(_expected,current)))) {
            if (_phase != PHOrbSessionPhase::Releasing || _releaseComplete)
                [self queueStop:@"原生執行後場景已改變，已停止"];
            _ownedOrb = 0; _phase = PHOrbSessionPhase::Stopped; _recordingExecution = false; return;
        }
        if (_releaseStaged) {
            if (current.dragged == 0) {
                if (_fourPuzzle) [self recordFourBoard:_releaseComplete ? @"released" : @"cancelled-release" state:&current reason:nil];
                [self recordExecution:_releaseComplete ? @"released" : @"cancelled-released" state:&current evaluation:nil];
                if (_recordingExecution) {
                    NSMutableDictionary *record = [_executionHistory.lastObject mutableCopy]; record[@"releaseConfirmed"] = @YES;
                    [self storeExecutionOutcome:record]; _recordingExecution = false;
                    if (_releaseComplete && _route.fishing) _lastFishingSuccess = [record copy];
                }
                _ownedOrb = 0;
                // The native frame has acknowledged this release. A Stop tap
                // before the next frame must not resurrect its staged intent.
                _staged = _releaseStaged = false;
                [_engine armMultiplayerOnce:NO];
                [self openSpinnerCell:-1];
                _phase = _releaseComplete ? PHOrbSessionPhase::Complete : PHOrbSessionPhase::Stopped;
                if (_releaseComplete) {
                    // PHFourSession checks for the next board using its own battle reader.
                    _watchNextBoard = !_auto.active() && !_fourPuzzle && (_uiReadiness || _onceWatchRequested);
                    _onceWatchRequested = false;
                    _oneShot = _oneShotBound = _fixedOnceActive = _smartOnceActive = _fourPuzzle = false;
                    ++_completed; _message = current.multiplayer.kind != PHOrbMultiplayerNone ?
                        @"本次路徑已執行並放開；下一盤可操作時可再按轉一次" :
                        @"本次路徑已執行並放開；下一回合請重新讀盤";
                    if (_auto.active()) {
                        if ([_goalPlan[@"assistRecoveryActive"] boolValue]) {
                            _assistReleased = _preview; _assistAwaitingResult = true;
                            NSMutableDictionary *trace = [_assistTrace mutableCopy];
                            trace[@"status"] = @"awaiting-next-turn"; trace[@"actualConfirmed"] = @NO;
                            _assistTrace = [trace copy];
                        }
                        ++_auto.moves; _auto.sawResolve = ResolvingOrbs(current.phase) ||
                            (_auto.eight() && current.multiplayer.resolvePending); _hasStable = false;
                        if (_auto.eight()) {
                            if (_preview.wave < _eightFloorSubmitted.size()) _eightFloorSubmitted[_preview.wave] = true;
                            if (!_eightFirstPuzzle && _preview.wave == 0) _eightFirstPuzzle = [_executionHistory.lastObject copy];
                            _eightSubmission = _expected;
                            _eightSubmission.moves = std::max(current.moves,_expected.moves);
                            _eightBoardSubmitted = true;
                        }
                        _phase = PHOrbSessionPhase::TurnWaiting; _auto.phaseAt = time;
                        if (_activeProfile[@"fixedPlan"]) _fixedConsumed = true;
                        _message = @"本回合已放開，等待消除、敵人行動與下一回合…";
                    }
                }
            } else if (time - _startedAt > RouteExecutionLimit(_preview,_route) + 0.5) {
                _ownedOrb = 0; [self queueStop:@"已停止輸入；遊戲尚未確認放開，請手動檢查"]; _phase = PHOrbSessionPhase::Stopped;
            }
            return;
        }
        if (_phase == PHOrbSessionPhase::Releasing) {
            // Cancellation during native began may still produce an owned
            // token. Capture it for release without replacing the stop reason.
            if (!_ownedOrb && _awaitingStart && _startSent && _route.count &&
                current.dragged == _preview.board.tokens[_route.cells[0]] &&
                PHInputIsQuiet(&current.input) && SamePosition(current, _preview))
                _ownedOrb = current.dragged;
            _expected = current;
            return;
        }
        // A native swap and the clock debit can arrive in the same frame.
        // For an owned token still in its window, verify that swap before
        // stopping below. No further hold or swap is submitted in this frame.
        const bool clockExpired = _route.fishing && TimeAvailable(current) <= TimeMargin;
        if (_route.fishing && (current.phase != 2 ||
            (current.multiplayer.kind != PHOrbMultiplayerNone && !PHOrbMultiplayerWindow(&current)) ||
            (clockExpired && (_awaitingStart || !_ownedOrb || current.dragged != _ownedOrb)))) {
            if (!_ownedOrb && _awaitingStart && current.dragged == _preview.board.tokens[_route.cells[0]] &&
                PHInputIsQuiet(&current.input) && SamePosition(current,_preview)) _ownedOrb = current.dragged;
            [self queueStop:@"原生交換後撈珠操作窗口或剩餘時間已不足，已停止"];
            return;
        }
        // The game may replace a leader inside the original native frame.
        // Check the captured plan before an accepted swap updates _expected.
        if (!PHOrbSameLeaders(&_preview, &current)) {
            if (_awaitingStart && current.dragged == _preview.board.tokens[_route.cells[0]])
                _ownedOrb = current.dragged;
            [self queueStop:@"隊長或助人已改變，已停止；請重新讀盤"];
            return;
        }
        if (_awaitingStart) {
            const bool multiplayer = current.multiplayer.kind != PHOrbMultiplayerNone;
            if (current.dragged == _preview.board.tokens[_route.cells[0]] && SamePosition(current, _preview) &&
                (!multiplayer || PHInputIsQuiet(&current.input))) {
                _ownedOrb = current.dragged; _awaitingStart = false; _expected = current; _stepAt = _frameAt;
                if (_fourPuzzle) [self recordFourBoard:@"first-input-acknowledged" state:&current reason:nil];
                [self beginExecutionRecord:&current];
                _message = @"正在執行；點浮動「停止」即可中斷";
            } else if (current.dragged || time - _startedAt > 0.20) {
                _ownedOrb = current.dragged == _preview.board.tokens[_route.cells[0]] &&
                    (!multiplayer || PHInputIsQuiet(&current.input)) ? current.dragged : 0;
                [self queueStop:@"遊戲未接受起點，已停止"];
            }
            return;
        }
        if (clockExpired) _executionElapsed = std::max(0.0,time - _startedAt);
        PHOrbBoard expectedBoard{};
        const bool advancedTarget = _target != _confirmed;
        const bool replayed = _route.fishingExchangeCount ?
            (advancedTarget ? PHOrbReplayFishingStep(&_fishStepOrigin.board,&_route,unsigned(_target),&expectedBoard) :
                (expectedBoard = _fishStepOrigin.board,true)) :
            PHOrbReplay(&_preview.board, &_route, unsigned(_target), &expectedBoard);
        const bool hazard = _route.hazardTakeColors[0] != 0;
        if (hazard && (!current.ordinary || !FishingTimingUnchanged(current,_preview))) {
            [self queueStop:@"交換後轉轉狀態或操作條件已改變，已停止"]; return;
        }
        const bool boardMatches = !_route.fishingExchangeCount ? PHOrbSamePlanBoard(&current.board,&expectedBoard) :
            advancedTarget ? SameFishingBoard(current,expectedBoard,_route,unsigned(_target),_ownedOrb) :
            SameFishingPosition(current,_fishStepOrigin,_route,unsigned(_confirmed));
        const int exitIndex = advancedTarget ? FishingExchangeAt(_route,unsigned(_target),true) : -1;
        // The native displaced token is still moving after this input and
        // cannot tick yet. Confirm the donor before allowing independent phase.
        const bool donorMatches = exitIndex < 0 ||
            current.board.types[_route.fishCell] == _route.fishingExchanges[exitIndex].leave;
        if (replayed && donorMatches && current.dragged == _ownedOrb && current.phase == 2 && boardMatches &&
            current.moves == _preview.moves + _target) {
            // Pace from the frame that submitted this target. Restarting at
            // its afterFrame acknowledgement adds native render/read time to
            // every step and can turn two 30-fps frames into three. A delayed
            // acknowledgement still requires a later frame before advancing;
            // _target == _confirmed above prevents skipping unconfirmed swaps.
            const bool advanced = _confirmed != _target;
            if (!advanced && hazard && _donorExitFrames && ![self observeHazardReturn:&current]) return;
            _confirmed = _target; _expected = current;
            if (exitIndex >= 0) _donorExitFrames = MultiFishingTiming(current).remainingFrames;
            if (advanced && _route.fishingExchangeCount && _recordingExecution && _executionHistory.count) {
                const int entryIndex = FishingExchangeAt(_route,unsigned(_confirmed),false);
                NSMutableDictionary *record = [_executionHistory.lastObject mutableCopy];
                NSMutableArray *entries = [record[@"fishEntries"] mutableCopy];
                if (entries.count && (entryIndex >= 0 || exitIndex >= 0)) {
                    NSMutableDictionary *entry = [entries.lastObject mutableCopy];
                    entry[exitIndex >= 0 ? @"exitConfirmed" : @"confirmed"] = @YES;
                    // Keep the preview phase table as representative evidence.
                    // Rebuild the execution prediction from acknowledged takes.
                    if (hazard && entryIndex >= 0) {
                        PHOrbBoard prediction{};
                        if (PHOrbReplay(&_preview.board,&_route,_route.count - 1,&prediction)) {
                            record[@"predictedBoard"] = BoardTrace(prediction);
                            record[@"predictedBoardSource"] = entryIndex + 1 == _route.fishingExchangeCount ?
                                @"observed-takes" : @"observed-and-representative-takes";
                        }
                    }
                    entry[exitIndex >= 0 ? @"exitBoard" : @"entryBoard"] = BoardTrace(current.board);
                    entry[exitIndex >= 0 ? @"exitMotion" : @"entryMotion"] = @(current.orbMotion[_route.fishCell]);
                    if (exitIndex >= 0) {
                        entry[@"exitAvailableFrames"] = @(_donorExitFrames);
                        entry[@"exitCountdown"] = @(current.spinnerCountdown);
                    }
                    entry[exitIndex >= 0 ? @"exitElapsedMS" : @"entryElapsedMS"] = @(unsigned(std::max(0.0,time - _startedAt) * 1000));
                    entries[entries.count - 1] = entry; record[@"fishEntries"] = entries;
                    _executionHistory[_executionHistory.count - 1] = [record copy];
                }
            }
            if (advanced) [self recordExecution:@"dragging" state:&current evaluation:nil];
        } else {
            const bool unchanged = current.dragged == _ownedOrb && SameFishingPosition(current,_expected,_route,unsigned(_confirmed));
            // Only a still-unacknowledged swap can retry the same target.
            if (!unchanged || (hazard && !advancedTarget) || time - _sentAt > 0.20) {
                [self queueStop:unchanged ? @"等待遊戲確認換珠超過 0.20 秒，已停止並放開" : @"原生交換結果與路徑不符，已停止"];
                return;
            }
        }
        if (clockExpired) {
            const double limit = RouteExecutionLimit(_preview,_route,_fixedGestureMS);
            const auto check = RemainingFishingTime(current,_route,unsigned(_confirmed),limit - _executionElapsed,false,_donorExitFrames);
            [self recordFishingTimeFailure:check state:&current limit:limit];
            [self queueStop:@"原生交換後撈珠操作窗口或剩餘時間已不足，已停止"];
        }
        return;
    }
    if ((_phase == PHOrbSessionPhase::Preview) || (_phase == PHOrbSessionPhase::Solving)) {
        if (!read || !PHOrbCanPreview(&current) || !SamePosition(current, _preview) ||
            ((_phase == PHOrbSessionPhase::Preview) && time - _previewAt > PreviewLifetime)) {
            [self queueStop:(!read || !PHOrbCanPreview(&current)) ? (reason ?: @"盤面已無法讀取，請重新讀盤") :
                @"盤面、回合或預覽有效期已改變，請重新讀盤"];
        } else if (_solveOptions.allowCascadeShapes && !_solveOptions.cascadeRefillPossible && !PHOrbSameNoSkyfall(&_preview,&current)) {
            [self queueStop:@"無天降來源已改變，請重新讀盤確認盤內掉落形狀"];
        } else if ((_smartOnceActive || currentLeaders) && (_now < _assistCheckedAt || _now - _assistCheckedAt >= 0.25) &&
            ![self validateAssistRecovery:&current]) {
            return;
        } else if (!_auto.active() && (_minimumTotalCombo || _smartOnceActive || currentLeaders) && _preview.enemyCombo.valid &&
            (_now < _enemyComboCheckedAt || _now - _enemyComboCheckedAt >= 0.25) && ![self validateEnemyCombo:&current]) {
            return;
        }
    }
    if (_readQueued) {
        if (!read || !PHOrbCanPreview(&current)) {
            _hasStable = false; _message = reason ?: @"盤面未通過讀取校驗";
            if (time - _requestedAt > 2) {
                _readQueued = false; _phase = PHOrbSessionPhase::Blocked;
                if (_oneShot) [self queueStop:_message];
            }
        } else if (!_hasStable || !SamePosition(current, _stable)) {
            _stable = current; _stableAt = time; _hasStable = true;
        } else if (time - _stableAt >= 0.15) [self beginSolve];
    }
    if ((_auto.active() || _oneShot) && (_phase == PHOrbSessionPhase::Preview)) {
        if (!HasRouteTime(_live, _route, ArmDelay)) [self queueStop:@"自動路徑超出操作時間，已停止"];
        else [self queueExecute:_generation];
    }
    [self advanceAutomation];
}

@end
