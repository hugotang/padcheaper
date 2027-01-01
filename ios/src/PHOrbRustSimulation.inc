// Included only in the opt-in iOS solver and its macOS comparison harness.
namespace {
PHOrbRustBoard RustBoard(const PHOrbBoard &board) {
    PHOrbRustBoard input{};
    input.width = board.width;
    input.height = board.height;
    input.minErase = board.minErase;
    input.minMatch = board.minMatch;
    input.unmatchableColors = board.unmatchableColors;
    input.spinnerMask = board.spinnerMask;
    input.spinnerColors = board.spinnerColors;
    for (unsigned i = 0; i < unsigned(board.width) * board.height; ++i) {
        input.types[i] = board.types[i];
        if (board.flags[i] & PHOrbFlagLocked) input.lockedMask |= Bits(1) << i;
    }
    return input;
}

const char *RustInventoryMismatch(const PHOrbInventoryColor &cpp, const PHOrbInventoryColor &rust) {
    if (cpp.minimum != rust.minimum) return "minimum";
    if (cpp.maximum != rust.maximum) return "maximum";
    if (cpp.shapeOrbs != rust.shapeOrbs) return "shape-orbs";
    if (cpp.groups != rust.groups) return "groups";
    if (cpp.orbs != rust.orbs) return "orbs";
    return nullptr;
}

PHOrbRustInventoryComparison CompareRustInventory(const PHOrbBoard &board, const PHOrbGoalSet &goals,
    decltype(&ph_orb_inventory_v1) inspect) noexcept {
    if (!PHOrbBoardValid(&board)) return {"error", "invalid-board"};
    if (!PHOrbGoalsValid(&goals)) return {"error", "invalid-goals"};

    // Retain the complete starting inventory even if the first comparison fails.
    // Every group must contain a valid run and meet the connected-size minimum.
    PHOrbRustInventoryComparison report{"mismatch"};
    const unsigned groupMinimum = std::max({3u, unsigned(board.minErase), unsigned(board.minMatch)});
    for (unsigned color = 0; color < PHOrbBasicTypes; ++color) {
        unsigned minimum = 0, maximum = 0;
        PHOrbColorCountRange(&board, color, &minimum, &maximum);
        const auto demand = PHOrbFixedGroupDemand(&goals, color, board.height, groupMinimum);
        report.colors[color] = {minimum, maximum, demand.shapeOrbs, demand.groups, demand.orbs};
    }

    PHOrbRustInventoryGoals input{};
    input.count = goals.count;
    input.bonusFirstWave = goals.bonusFirstWave;
    std::copy_n(goals.items, goals.count, input.items);
    const auto rust = inspect(RustBoard(board), input);
    if (rust.sharedPhases != PHOrbSpinnerVariants(&board)) {
        report.reason = rust.sharedPhases ? "phase-count" : "rust-rejected";
        return report;
    }
    for (unsigned color = 0; color < PHOrbBasicTypes; ++color) {
        if (const char *reason = RustInventoryMismatch(report.colors[color], rust.colors[color])) {
            report.reason = reason;
            report.color = int(color);
            return report;
        }
    }
    std::copy_n(rust.colors, PHOrbBasicTypes, report.colors);
    report.status = "match";
    report.usedRust = true;
    return report;
}

PHOrbRustFishingComparison CompareRustFishingTiming(uint16_t table, const PHOrbRoute &route,
    const PHOrbTimedFishingTiming &timing, decltype(&ph_orb_fishing_timing_v1) reserve,
    decltype(&ph_orb_hazard_fishing_timing_v1) reserveHazards = ph_orb_hazard_fishing_timing_v1) noexcept {
    if (!route.fishing || !route.fishingExchangeCount || route.count < 3 ||
        !timing.allowDonorWindow || !timing.minimumTakeCountdown) return {"error", "unsupported-timing"};
    const bool hazards = route.hazardTakeColors[0] != 0;
    if (!hazards && route.hazardTakeColors[1]) return {"error", "invalid-reservation"};
    const auto cpp = hazards ? PHOrbHazardFishingReservation(table,route,timing) :
        PHOrbFishingRouteReservation(table,route.count - 1,route.fishingExchanges,route.fishingExchangeCount,timing);
    if (!cpp.valid) return {"error", "invalid-reservation"};
    PHOrbRustFishingTiming input{timing.remainingFrames,timing.framesPerMove,timing.settleFramesPerWait,
        timing.inputAndCaptureFrames,timing.spinnerPeriodFrames,timing.minimumTakeCountdown,table,
        uint8_t(route.count - 1),route.fishingExchangeCount,{}};
    std::copy_n(route.fishingExchanges,input.exchangeCount,input.exchanges);
    const auto rust = hazards ? reserveHazards(input,route.hazardTakeColors[0],route.hazardTakeColors[1]) : reserve(input);
    PHOrbRustFishingComparison report{"mismatch"};
    auto &value = report.reservation;
    value = {{},cpp.moveFrames,cpp.takeWaitFrames,cpp.settleFrames,cpp.requiredFrames,uint32_t(cpp.fits)};
    std::copy_n(cpp.waitFramesByTake,input.exchangeCount,value.waits);
    if (!rust.requiredFrames) report.reason = "rust-rejected";
    else if (value.moveFrames != rust.moveFrames) report.reason = "moves";
    else if (value.settleFrames != rust.settleFrames) report.reason = "settle";
    else if (value.takeWaitFrames != rust.takeWaitFrames) report.reason = "wait-total";
    else if (value.requiredFrames != rust.requiredFrames) report.reason = "required";
    else if (value.fits != rust.fits) report.reason = "fits";
    else {
        for (unsigned i = 0; i < PHOrbRouteMaxFishingExchanges; ++i) if (value.waits[i] != rust.waits[i]) {
            report.reason = "take-wait";
            report.exchange = int(i);
            return report;
        }
        value = rust;
        report.status = "match";
        report.usedRust = true;
    }
    return report;
}

const char *RustPhaseMismatch(const PHOrbRustPhase &cpp, const PHOrbRustPhase &rust,
                              unsigned size, int &wave) {
    wave = -1;
    if (!rust.sharedPhases || !rust.independentPhases) return "rust-rejected";
    if (cpp.sharedPhases != rust.sharedPhases || cpp.independentPhases != rust.independentPhases)
        return "phase-count";
    if (!std::equal(cpp.layouts[0], cpp.layouts[0] + size, rust.layouts[0])) return "spinner-colors";
    // Only the reference supplies bounds when the experimental output differs.
    unsigned first = 0;
    for (unsigned i = 0; i < cpp.waves; ++i) {
        wave = int(i);
        if (i >= rust.waves) return "wave-count";
        const unsigned end = cpp.groupEnds[i];
        if (end != rust.groupEnds[i]) return "group-count";
        if (!std::equal(cpp.groups + first, cpp.groups + end, rust.groups + first)) return "group-cells";
        if (!std::equal(cpp.layouts[i + 1], cpp.layouts[i + 1] + size, rust.layouts[i + 1])) return "gravity";
        first = end;
    }
    if (cpp.waves != rust.waves) {
        wave = cpp.waves;
        return "wave-count";
    }
    return nullptr;
}

const char *RustSummaryMismatch(const Score &cpp, const PHOrbPhaseStats &rust, int &wave) {
    const auto &value = cpp.result;
    wave = 0;
    if (value.firstWaveColors != rust.colors.firstWaveColors) return "first-wave-colors";
    // A general recovery goal can credit a newly unblocked column on a
    // later wave. A blocked color always has zero first-wave columns.
    for (unsigned c = 0; c < PHOrbBasicTypes; ++c) {
        const unsigned firstColumns = (value.recoveredColors & (1u << c)) ? 0 : value.goalHits[c];
        if (rust.colors.pureColumnGroups[c] != firstColumns) return "pure-column-groups";
    }
    if (value.firstWaveCombos != rust.firstWaveCombos) return "first-wave-combos";
    if (value.firstWaveFours != rust.firstWaveFours) return "first-wave-fours";
    if (value.firstWaveFourColors != rust.firstWaveFourColors) return "first-wave-four-colors";
    if (value.firstWaveHeartOrbs != rust.firstWaveHeartOrbs) return "first-wave-heart-orbs";
    if (value.heartMatches != rust.heartMatches) return "heart-matches";
    if (value.heartFours != rust.heartFours) return "heart-fours";
    if (value.heartRecoveryUnits != rust.heartRecoveryUnits) return "heart-recovery-units";
    if (!std::equal(std::begin(rust.largestGroups), std::end(rust.largestGroups), value.largestGroups))
        return "largest-groups";
    wave = -1; // Totals cover the complete sequence of removals.
    if ((cpp.matchedColors & 63u) != rust.colors.allWaveColors) return "all-wave-colors";
    if (value.combos != rust.allWaveCombos) return "all-wave-combos";
    if (value.cascadeWaves != rust.cascadeWaves) return "cascade-waves";
    return nullptr;
}

const char *RustShapeMismatch(const PHOrbPhaseShapes &cpp, const PHOrbPhaseShapes &rust) {
    if (!std::equal(std::begin(cpp.lGroups), std::end(cpp.lGroups), rust.lGroups)) return "l-groups";
    if (!std::equal(std::begin(cpp.crossGroups), std::end(cpp.crossGroups), rust.crossGroups)) return "cross-groups";
    if (!std::equal(std::begin(cpp.rowGroups), std::end(cpp.rowGroups), rust.rowGroups)) return "row-groups";
    if (!std::equal(std::begin(cpp.squareGroups), std::end(cpp.squareGroups), rust.squareGroups)) return "square-groups";
    return nullptr;
}

const char *RustRecoveryMismatch(const PHOrbEvaluation &cpp, const PHOrbPhaseRecovery &rust, int &wave) {
    wave = 0;
    if (cpp.unmatchableRecovered != rust.unmatchableRecovered) return "unmatchable-recovered";
    wave = -1;
    if (cpp.recoveredColors != rust.recoveredColors) return "recovered-colors";
    if (cpp.recoveryHeartFours != rust.recoveryHeartFours) return "recovery-heart-fours";
    return nullptr;
}

PHOrbRustComparison CompareRustPhases(const PHOrbBoard &released, const PHOrbSolveOptions &options,
    int independentCell, decltype(&ph_orb_simulate_phase_v5) simulate) noexcept {
    if (!PHOrbBoardValid(&released)) return {"error", "invalid-board"};
    const uint8_t providers = options.fixedBoard.unmatchableRecoveryColors;
    if (!FixedBoardOptionsValid(released, options) || (providers && independentCell >= 0))
        return {"skipped", "unsupported-fixed-board"};
    try {
        const unsigned size = unsigned(released.width) * released.height;
        // Only the recovery policy affects removal. Keep activity and bonus
        // scoring neutral so the reference counts every existing-orb wave.
        PHOrbSolveOptions reference;
        reference.goals = PHOrbPureColumnGoals();
        reference.fixedBoard = options.fixedBoard;
        const auto context = MakeContextFromOptions(released, reference, false, false);
        if (independentCell < -1 || independentCell >= int(size)) return {"error", "invalid-spinner"};
        const Bits target = independentCell < 0 ? 0 : Bits(1) << independentCell;
        if (target && !(context.dynamicSpinners & target)) return {"error", "invalid-spinner"};
        const unsigned sharedPhases = (context.dynamicSpinners & ~target) ? context.variants : 1;
        const unsigned independentPhases = target ? context.variants : 1;
        const auto input = RustBoard(released);
        PHOrbRustComparison report{"match"};
        for (unsigned shared = 0; shared < sharedPhases; ++shared) {
            for (unsigned independent = 0; independent < independentPhases; ++independent) {
                PHOrbRustPhase cpp{};
                cpp.sharedPhases = uint8_t(sharedPhases);
                cpp.independentPhases = uint8_t(independentPhases);
                Cells layout{};
                for (unsigned i = 0; i < size; ++i) {
                    const unsigned phase = int(i) == independentCell ? independent : shared;
                    layout[i] = (context.dynamicSpinners & (Bits(1) << i)) ?
                        context.spinnerStates[phase][i] : released.types[i];
                }
                std::copy_n(layout.begin(), size, cpp.layouts[0]);
                const auto score = EvaluateStatic(layout, context, {nullptr, &cpp});
                const auto rust = simulate(input, independentCell, shared, independent, providers);
                int wave = -1;
                const char *reason = RustPhaseMismatch(cpp, rust.phase, size, wave);
                if (!reason) reason = RustRecoveryMismatch(score.result, rust.recovery, wave);
                if (!reason) reason = RustSummaryMismatch(score, rust.summary, wave);
                if (!reason) {
                    wave = 0;
                    reason = RustShapeMismatch(FirstWaveShapes(score.result, layout, cpp.groups, context), rust.shapes);
                }
                if (reason) {
                    report.status = "mismatch";
                    report.reason = reason;
                    report.sharedPhase = int(shared);
                    report.independentPhase = target ? int(independent) : -1;
                    report.wave = wave;
                    return report;
                }
                report.summaries.values[report.matchedPhases] = {rust.summary, rust.shapes, rust.recovery};
                ++report.matchedPhases;
                report.waves += cpp.waves;
                if (cpp.waves) report.groups += cpp.groupEnds[cpp.waves - 1];
            }
        }
        report.summaries.sharedCount = sharedPhases;
        report.summaries.independentCount = independentPhases;
        return report;
    } catch (...) {
        return {"error", "reference-failed"};
    }
}
} // namespace

PHOrbRustInventoryComparison PHOrbCompareRustInventory(const PHOrbBoard &board,
    const PHOrbGoalSet &goals) noexcept {
    return CompareRustInventory(board, goals, ph_orb_inventory_v1);
}

PHOrbRustFishingComparison PHOrbCompareRustFishingTiming(uint16_t table, const PHOrbRoute &route,
    const PHOrbTimedFishingTiming &timing) noexcept {
    return CompareRustFishingTiming(table,route,timing,ph_orb_fishing_timing_v1);
}

PHOrbRustComparison PHOrbCompareRustSimulation(const PHOrbBoard &released,
    const PHOrbSolveOptions &options, int independentCell) noexcept {
    return CompareRustPhases(released, options, independentCell, ph_orb_simulate_phase_v5);
}
