// Build the same probe against each revision's own headers, solver and models.
// One JSON line per input. Only the solver call is inside the wall timer.
#include "../tests/orb_history_fixtures.h"
#include "../tests/orb_color_oracle.h"
#include "coral_b4_fixtures.h"
#include "coral_b5_fixtures.h"
#include "PHOrbMultiFishing.h"
#include <array>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <string>

// This corpus uses ordinary minimum matches, straight fours and pure columns.
// Fail closed if a new fixture needs an additional independent shape rule.
static unsigned Hits(const PHOrbBoard &board, const PHOrbGoalSet &goals, const PHOrbGoal &goal,
    const ColorOracleResult &counts, const std::vector<ColorOracleGroup> &groups) {
    if (goal.kind == PHOrbGoalCombo) return goals.comboFirstWave ? counts.firstCombos : counts.combos;
    if (goal.kind == PHOrbGoalColors)
        return ColorCount((goals.bonusFirstWave ? counts.firstColors : counts.colors) & goal.colors);
    if (goal.kind != PHOrbGoalMatch && goal.kind != PHOrbGoalPureColumn && goal.kind != PHOrbGoalFour)
        return PHOrbMaxCells + 1;
    unsigned hits = 0;
    for (const auto &group : groups) {
        if (!(goal.colors & (1u << group.color))) continue;
        if (goal.kind == PHOrbGoalMatch) {
            const bool firstOnly = goals.bonusFirstWave || (goals.firstWaveHearts && goal.colors == 32);
            if (group.first || !firstOnly) hits += group.cells.size() >= goal.length;
            continue;
        }
        if (!group.first) continue;
        const unsigned start = group.cells.front();
        const bool column = std::all_of(group.cells.begin(),group.cells.end(),[&](unsigned cell) {
            return cell % board.width == start % board.width;
        });
        if (goal.kind == PHOrbGoalPureColumn) hits += column && group.cells.size() == board.height;
        else hits += group.cells.size() == 4 &&
            (column || start / board.width == group.cells.back() / board.width);
    }
    return hits;
}

static bool CheckPhases(const PHOrbBoard &released, const PHOrbSolveOptions &options,
    const PHOrbEvaluation &value, unsigned &checked) {
    // All rotating fixtures use the six basic colours. G10/G12 have just
    // one source, so its independent release colours are the entire cycle.
    if (released.spinnerMask && released.spinnerColors != 63) return false;
    if (options.fishCell >= 0 && released.spinnerMask != (UINT64_C(1) << options.fishCell)) return false;
    const unsigned phases = released.spinnerMask ? 6 : 1;
    std::array<unsigned,PHOrbMaxGoals> minimum{};
    minimum.fill(PHOrbMaxCells);
    unsigned first = PHOrbMaxCells, total = PHOrbMaxCells, erased = PHOrbMaxCells;
    unsigned hearts = PHOrbMaxCells, heartGroups = PHOrbMaxCells, heartFours = PHOrbMaxCells;
    unsigned recoveryUnits = 0, poison = 0, attackShape = 0;
    double attack = 0;
    for (unsigned tick = 0; tick < phases; ++tick) {
        auto board = released;
        for (unsigned cell = 0; cell < board.width * board.height; ++cell) {
            if (!(board.spinnerMask & (UINT64_C(1) << cell))) continue;
            if (board.types[cell] >= 6 || (board.flags[cell] & PHOrbFlagLocked)) return false;
            board.types[cell] = uint8_t((board.types[cell] + tick) % 6);
        }
        board.spinnerMask = board.spinnerColors = 0;
        std::vector<ColorOracleGroup> groups;
        const auto counts = ColorOracle(board,&groups);
        unsigned firstHearts = 0, firstHeartGroups = 0, hazards = 0;
        for (const auto &group : groups) {
            if (group.first && group.color == 5) {
                firstHearts += unsigned(group.cells.size());
                ++firstHeartGroups;
            }
            if (group.color == PHOrbPoison || group.color == PHOrbMortalPoison) hazards += unsigned(group.cells.size());
        }
        const unsigned fours = Hits(board,options.goals,{PHOrbGoalFour,32,1,0},counts,groups);
        const unsigned units = (firstHearts + firstHeartGroups) * (counts.firstCombos + 3);
        PHOrbEvaluation phase{};
        if (!PHOrbEvaluateWithOptions(board,options,phase) || phase.firstWaveCombos != counts.firstCombos ||
            phase.combos != counts.combos || phase.erased != counts.erased || phase.poisonErased != hazards ||
            phase.firstWaveHeartOrbs != firstHearts || phase.heartMatches != firstHeartGroups ||
            phase.heartFours != fours || phase.heartRecoveryUnits != units ||
            phase.attackBaselineKnown != value.attackBaselineKnown) return false;
        for (unsigned g = 0; g < options.goals.count; ++g) {
            const unsigned hits = Hits(board,options.goals,options.goals.items[g],counts,groups);
            if (hits != phase.goalHits[g]) return false;
            minimum[g] = std::min(minimum[g],hits);
        }
        first = std::min(first,counts.firstCombos);
        total = std::min(total,counts.combos);
        erased = std::min(erased,counts.erased);
        hearts = std::min(hearts,firstHearts);
        heartGroups = std::min(heartGroups,firstHeartGroups);
        heartFours = std::min(heartFours,fours);
        recoveryUnits = tick ? std::min(recoveryUnits,units) : units;
        poison = std::max(poison,hazards);
        attack = tick ? std::min(attack,phase.attackBaseline) : phase.attackBaseline;
        attackShape = tick ? std::min(attackShape,unsigned(phase.attackShapeValue)) : phase.attackShapeValue;
        ++checked;
    }
    unsigned matched = 0;
    for (unsigned g = 0; g < options.goals.count; ++g) {
        if (value.goalHits[g] != minimum[g]) return false;
        matched += minimum[g] >= options.goals.items[g].count;
    }
    // The strict Coral fixed policy is already covered by the six separate fours.
    const bool met = matched == options.goals.count && first >= options.goals.minimumFirstWaveCombos;
    return matched == value.matchedGoals && value.goalsMet == met &&
        value.firstWaveCombos == first && value.combos == total && value.erased == erased &&
        value.firstWaveHeartOrbs == hearts && value.heartMatches == heartGroups && value.heartFours == heartFours &&
        value.heartRecoveryUnits == recoveryUnits && value.poisonErased == poison &&
        value.attackBaseline == attack && value.attackShapeValue == attackShape;
}

static bool ReplayOrdinary(const RecordedPuzzle &input, const PHOrbRoute &route,
    PHOrbBoard &released, PHOrbEvaluation &value) {
    const auto &options = input.options;
    PHOrbBoard replay{};
    unsigned touches = 0;
    uint32_t damage = 0;
    uint8_t contacts = 0;
    return !route.fishing && route.count <= options.steps + 1 && route.backtracks <= options.backtrackLimit &&
        ColorSpinnerIndependentReplay(input.board,route,released,&touches) &&
        PHOrbReplay(&input.board,&route,route.count - 1,&replay) &&
        PHOrbSameBoard(&released,&replay) &&
        PHOrbEvaluateRoute(input.board,route,options,value,damage,contacts) &&
        touches == contacts && contacts == route.thornContacts && damage == route.thornDamage &&
        (options.thorns.known || !contacts) && route.goalsMet == value.goalsMet && route.hazardsSafe == value.hazardsSafe &&
        route.goalCount == options.goals.count && route.matchedGoals == value.matchedGoals &&
        std::equal(route.goalHits,route.goalHits + route.goalCount,value.goalHits) &&
        route.firstWaveCombos == value.firstWaveCombos && route.combos == value.combos && route.erased == value.erased &&
        route.heartMatches == value.heartMatches && route.heartFours == value.heartFours &&
        route.poisonErased == value.poisonErased && route.mortalPoisonErased == value.mortalPoisonErased &&
        route.unmatchedBombs == value.unmatchedBombs;
}

static bool ReplayTakes(const RecordedPuzzle &input, const PHOrbMultiFishingResult &result,
    PHOrbBoard &released, PHOrbEvaluation &value) {
    const auto &route = result.route;
    if (route.count < 2 || route.count > input.options.steps + 1 || route.thornDamage || route.thornContacts ||
        !PHOrbReplayMultiFishing(input.board,route,route.count - 1,released) ||
        !PHOrbEvaluateMultiFishing(input.board,route,input.options,nullptr,value)) return false;
    const auto clock = PHOrbReserveMultiFishing(input.board,route,RecordedHeartTiming);
    const auto &reported = result.evaluation;
    return clock.valid && clock.fits && result.reservation.valid && result.reservation.fits &&
        clock.requiredFrames == result.reservation.requiredFrames &&
        clock.takeWaitFrames == result.reservation.takeWaitFrames && value.goalsMet == reported.goalsMet &&
        value.hazardsSafe == reported.hazardsSafe && value.firstWaveCombos == reported.firstWaveCombos &&
        value.heartRecoveryUnits == reported.heartRecoveryUnits && value.attackShapeValue == reported.attackShapeValue &&
        value.combos == reported.combos && std::equal(value.goalHits,value.goalHits + input.options.goals.count,reported.goalHits);
}

enum class Target { Goals, FirstEight, PhoneAttack };

// The same probe is built against each revision's own timing header.
template<typename Timing> static auto UsesDonorWindow(const Timing &timing, int) -> decltype(timing.allowDonorWindow) {
    return timing.allowDonorWindow;
}
template<typename Timing> static bool UsesDonorWindow(const Timing &, long) { return false; }

static bool MeetsTarget(Target target, const RecordedPuzzle &input, const PHOrbEvaluation &value,
    const PHOrbMultiFishingResult &takes) {
    if (input.options.fishCell >= 0) {
        if (takes.route.exchangeCount != 2 || takes.route.plan.take[5] != 2) return false;
        // Independent check for G10/G12. Only wood and light can be returned.
        const auto &first = takes.route.exchanges[0], &second = takes.route.exchanges[1];
        if (first.leave != 2 && first.leave != 3) return false;
        const unsigned window = first.leave == 2 ? 90 : 60;
        const unsigned gap = second.entry - first.exit;
        const bool directed = UsesDonorWindow(RecordedHeartTiming,0) && gap * 2 + 6 < window;
        return takes.reservation.takeWaitFrames == 157 + (directed ? window + 1 : 157);
    }
    if (target == Target::FirstEight) return value.firstWaveCombos >= 8 && value.attackBaselineKnown;
    if (target == Target::PhoneAttack) {
        PHOrbEvaluation reference{};
        uint32_t damage = 0;
        uint8_t contacts = 0;
        return PHOrbEvaluateRoute(input.board,RecordedSoloSpinnerRelease(),input.options,reference,damage,contacts) &&
            reference.goalsMet && reference.hazardsSafe && reference.attackBaselineKnown && value.attackBaselineKnown &&
            value.firstWaveCombos + input.options.attack.comboAdjustment >= 15 && value.attackShapeValue >= 6 &&
            PHOrbTeamTurnQuality(value,0) >= PHOrbTeamTurnQuality(reference,0);
    }
    return true;
}

template<typename T>
static void Numbers(const T *data, unsigned count) {
    std::cout << '[';
    for (unsigned i = 0; i < count; ++i) std::cout << (i ? "," : "") << unsigned(data[i]);
    std::cout << ']';
}

// Compare concrete inputs, including quality defaults supplied by each build.
// The G19 optional stopping policy belongs to the solver version under study.
static void WriteInput(const RecordedPuzzle &input) {
    const auto &board = input.board;
    const auto &options = input.options;
    const auto &policy = options.fixedBoard;
    const unsigned cells = board.width * board.height;
    std::cout << "{\"width\":" << unsigned(board.width) << ",\"height\":" << unsigned(board.height) << ",\"types\":";
    Numbers(board.types,cells);
    std::cout << ",\"flags\":";
    Numbers(board.flags,cells);
    std::cout << ",\"enhancement\":";
    Numbers(board.enhancement,cells);
    std::cout << ",\"thornPercent\":";
    Numbers(board.thornDamage,cells);
    std::cout << ",\"tapeMask\":" << board.tapeMask << ",\"fixedStart\":" << unsigned(board.fixedStart)
              << ",\"spinnerMask\":" << board.spinnerMask << ",\"spinnerColors\":" << board.spinnerColors
              << ",\"phases\":" << PHOrbSpinnerVariants(&board) << ",\"unmatchableColors\":" << board.unmatchableColors
              << ",\"minErase\":" << unsigned(board.minErase) << ",\"minMatch\":" << unsigned(board.minMatch)
              << ",\"budgetMS\":" << options.milliseconds << ",\"steps\":" << options.steps << ",\"beam\":" << options.beam
              << ",\"threads\":" << options.threads << ",\"diagonal\":" << options.diagonal << ",\"fishCell\":" << options.fishCell
              << ",\"recoveryPasses\":" << options.recoveryPasses << ",\"backtrackLimit\":" << options.backtrackLimit
              << ",\"retryFocus\":" << options.retryFocusGoal << ",\"thornComboPriority\":" << options.thornComboPriority
              << ",\"allowPoisonWithHeartFour\":" << options.allowPoisonWithHeartFour
              << ",\"allowThornsWithHeartMatch\":" << options.allowThornsWithHeartMatch
              << ",\"thornsKnown\":" << options.thorns.known << ",\"hp\":" << options.thorns.hp
              << ",\"maxHP\":" << options.thorns.maximumHP << ",\"pendingDamage\":" << options.thorns.pendingDamage
              << ",\"fixedMode\":" << unsigned(policy.mode) << ",\"firstColors\":" << unsigned(policy.firstColors)
              << ",\"requireHeartFour\":" << policy.requireHeartFour << ",\"requireSixColorFours\":" << policy.requireSixColorFours
              << ",\"preferFirstWaveCombos\":" << options.activity.preferFirstWaveCombos
              << ",\"roster\":\"" << options.attack.roster.signature << "\",\"comboBonus\":" << options.attack.comboAdjustment
              << ",\"attackFours\":";
    Numbers(options.attack.four,5);
    std::cout << ",\"attackColumns\":";
    Numbers(options.attack.column,5);
    if (options.fishCell >= 0) {
        const auto &timing = RecordedHeartTiming;
        std::cout << ",\"maxExchanges\":" << unsigned(PHOrbMultiFishingMaxExchanges)
                  << ",\"geometryExtra\":" << unsigned(PHOrbMultiFishingMaxGeometryExtra)
                  << ",\"remainingFrames\":" << timing.remainingFrames << ",\"framesPerMove\":" << timing.framesPerMove
                  << ",\"settleFramesPerWait\":" << timing.settleFramesPerWait
                  << ",\"inputAndCaptureFrames\":" << timing.inputAndCaptureFrames
                  << ",\"spinnerPeriodFrames\":" << timing.spinnerPeriodFrames
                  << ",\"minimumTakeCountdown\":" << timing.minimumTakeCountdown;
    }
    std::cout << ",\"comboFirstWave\":" << options.goals.comboFirstWave << ",\"bonusFirstWave\":" << options.goals.bonusFirstWave
              << ",\"firstWaveHearts\":" << options.goals.firstWaveHearts
              << ",\"minimumFirstWaveCombos\":" << unsigned(options.goals.minimumFirstWaveCombos) << ",\"goals\":[";
    for (unsigned g = 0; g < options.goals.count; ++g) {
        const auto &goal = options.goals.items[g];
        const uint8_t fields[] = {goal.kind,goal.colors,goal.count,goal.length};
        if (g) std::cout << ',';
        Numbers(fields,4);
    }
    std::cout << "]}";
}

static const char *Status(PHOrbSolveStatus status) {
    switch (status) {
        case PHOrbSolveStatus::Solved: return "solved";
        case PHOrbSolveStatus::GoalsUnmet: return "goals_unmet";
        case PHOrbSolveStatus::Unsafe: return "unsafe";
        case PHOrbSolveStatus::NoRoute: return "no_route";
        case PHOrbSolveStatus::InsufficientOrbs: return "insufficient_orbs";
        case PHOrbSolveStatus::IncompatibleGoals: return "incompatible_goals";
        case PHOrbSolveStatus::Invalid: return "invalid";
        case PHOrbSolveStatus::Cancelled: return "cancelled";
        case PHOrbSolveStatus::Failed: return "failed";
    }
    return "unknown";
}

// The 0.5.107 reference predates both the G19 stop policy and solution
// timestamps. Use each revision's available policy and report absent clocks.
template<typename Options> static auto EnableAttackStop(Options &options, int)
    -> decltype((void)options.stopStalledAttackAlternatives) {
    options.stopStalledAttackAlternatives = true;
}
template<typename Options> static void EnableAttackStop(Options &, long) {}

template<typename Route, typename Takes>
static auto SolutionTiming(const Route &route, const Takes &takes, bool multi, bool solved, int)
    -> decltype((void)route.lastImprovementMicros,(void)takes.firstSolutionMicros) {
    std::cout << ",\"solutionTimingAvailable\":true,\"firstSolutionMS\":";
    if (solved) std::cout << (multi ? takes.firstSolutionMicros : route.firstSolutionMicros) / 1000.0;
    else std::cout << "null";
    std::cout << ",\"lastImprovementMS\":";
    if (solved && !multi) std::cout << route.lastImprovementMicros / 1000.0;
    else std::cout << "null";
}
template<typename Route, typename Takes>
static void SolutionTiming(const Route &, const Takes &, bool, bool, long) {
    std::cout << ",\"solutionTimingAvailable\":false,\"firstSolutionMS\":null,\"lastImprovementMS\":null";
}

static void Probe(const std::string &id, const RecordedPuzzle &input, Target target = Target::Goals) {
    const auto &board = input.board;
    const auto &options = input.options;
    const bool multi = options.fishCell >= 0;
    std::atomic_bool cancel{false};
    PHOrbRoute route{};
    PHOrbMultiFishingResult takes{};
    const auto start = std::chrono::steady_clock::now();
    const auto status = multi ? PHOrbSolveMultiFishing(board,options,nullptr,RecordedHeartTiming,
        PHOrbMultiFishingMaxExchanges,cancel,takes,PHOrbMultiFishingMaxGeometryExtra) : PHOrbSolve(board,options,cancel,route);
    const double wall = std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now() - start).count();
    const unsigned count = multi ? takes.route.count : route.count;
    PHOrbBoard released{};
    PHOrbEvaluation value{};
    unsigned checked = 0;
    const bool replayed = count && (multi ? ReplayTakes(input,takes,released,value) : ReplayOrdinary(input,route,released,value));
    const bool verified = replayed && CheckPhases(released,options,value,checked);
    const auto expected = !value.hazardsSafe ? PHOrbSolveStatus::Unsafe :
        value.goalsMet ? PHOrbSolveStatus::Solved : PHOrbSolveStatus::GoalsUnmet;
    const bool valid = count ? verified && status == expected : status == PHOrbSolveStatus::NoRoute;
    const bool solved = valid && status == PHOrbSolveStatus::Solved;
    const bool accepted = solved && MeetsTarget(target,input,value,takes);
    std::cout << "{\"case\":\"" << id << "\",\"input\":";
    WriteInput(input);
    std::cout << ",\"status\":\"" << Status(status) << "\",\"valid\":" << valid << ",\"replayed\":" << replayed
              << ",\"phasesChecked\":" << checked << ",\"solved\":" << solved << ",\"accepted\":" << accepted
              << ",\"wallMS\":" << wall << ",\"elapsedMS\":" << (multi ? takes.elapsedMS : route.elapsedMS)
              << ",\"deadline\":" << (multi ? takes.deadlineReached : route.deadlineReached)
              << ",\"evaluated\":" << (multi ? takes.evaluated : route.evaluated) << ",\"path\":";
    Numbers(multi ? takes.route.cells : route.cells,std::min(count,unsigned(PHOrbMaxSteps + 1)));
    if (valid && count) {
        std::cout << ",\"steps\":" << count - 1 << ",\"goalsMet\":" << value.goalsMet << ",\"safe\":" << value.hazardsSafe
                  << ",\"matchedGoals\":" << unsigned(value.matchedGoals) << ",\"goalHits\":";
        Numbers(value.goalHits,options.goals.count);
        std::cout << ",\"firstWaveCombos\":" << unsigned(value.firstWaveCombos) << ",\"combos\":" << unsigned(value.combos)
                  << ",\"heartOrbs\":" << unsigned(value.firstWaveHeartOrbs) << ",\"heartRecoveryUnits\":" << value.heartRecoveryUnits
                  << ",\"heartGroups\":" << unsigned(value.heartMatches) << ",\"heartFours\":" << unsigned(value.heartFours)
                  << ",\"poisonErased\":" << unsigned(value.poisonErased)
                  << ",\"thornContacts\":" << unsigned(multi ? takes.route.thornContacts : route.thornContacts)
                  << ",\"thornDamage\":" << (multi ? takes.route.thornDamage : route.thornDamage);
        if (value.attackBaselineKnown) std::cout << ",\"attackBaseline\":" << value.attackBaseline;
        if (value.attackPreference) std::cout << ",\"attackShapeValue\":" << value.attackShapeValue;
        if (value.healingTarget) std::cout << ",\"healingEstimate\":" << value.healingEstimate;
        if (multi) {
            std::cout << ",\"takeWaitFrames\":" << takes.reservation.takeWaitFrames
                      << ",\"requiredFrames\":" << takes.reservation.requiredFrames << ",\"exchanges\":[";
            for (unsigned i = 0; i < takes.route.exchangeCount; ++i) {
                const auto &exchange = takes.route.exchanges[i];
                const uint8_t fields[] = {exchange.entry,exchange.exit,exchange.take,exchange.leave};
                if (i) std::cout << ',';
                Numbers(fields,4);
            }
            std::cout << ']';
        } else {
            std::cout << ",\"passes\":" << unsigned(route.searchPasses) << ",\"backtracks\":" << unsigned(route.backtracks)
                      << ",\"comboRescueCandidates\":" << route.comboDiversityCandidates
                      << ",\"spinnerRepairCandidates\":" << route.spinnerGuide.candidates;
        }
    }
    SolutionTiming(route,takes,multi,solved,0);
    std::cout << "}\n";
}

int main() {
    std::cout << std::boolalpha << std::setprecision(17);
    const char *variants[] = {"original","relabeled","rotated"};
    for (unsigned i = 0; i < std::size(variants); ++i)
        Probe(std::string("thorn-spinners/") + variants[i],{ReportedSpinnerVariant(FourSpinnerThornBoard(),i),ReportedColorOptions()});
    Probe("4P/total-8C",RecordedTotalCombo());
    Probe("4P/18-wood",RecordedFiveGroups(true),Target::FirstEight);
    Probe("4P/16-fire",RecordedFiveGroups(false),Target::FirstEight);
    Probe("7829/B1/light-column",RecordedLightColumn());
    for (const auto &record : RecordedHeartBoards)
        Probe("7843/B4/G" + std::to_string(record.generation),RecordedTwoHeartTakes(record));
    auto attack = RecordedSoloSpinnerAttack();
    EnableAttackStop(attack.options,0);
    Probe("7843/B5/G19",attack,Target::PhoneAttack);
    auto panel = CoralB15Panel();
    panel.options.retryFocusGoal = 5; // Recorded primary miss, verified in CoralB15PanelFourTests.
    panel.options.milliseconds = PHOrbSoloRetryMilliseconds;
    Probe("Coral/B15/retry",panel);
    for (unsigned budget : {800u,2000u}) {
        for (const auto &fixture : CoralB4Cases) {
            auto options = CoralB4Options();
            options.milliseconds = budget;
            Probe(std::string("Coral/B4/") + fixture.version + "/" + std::to_string(fixture.turn) + "/" +
                std::to_string(budget),{CoralB4Board(fixture),options});
        }
        for (const auto &fixture : CoralB5Cases) {
            auto options = CoralB5Options(fixture);
            options.milliseconds = budget;
            Probe(std::string("Coral/B5/") + fixture.version + "/" + std::to_string(budget),{CoralB5Board(fixture),options});
        }
    }
}
