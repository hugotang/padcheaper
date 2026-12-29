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
} // namespace

PHOrbRustComparison PHOrbCompareRustSimulation(const PHOrbBoard &released,
    const PHOrbSolveOptions &options, int independentCell) noexcept {
    if (!PHOrbBoardValid(&released)) return {"error", "invalid-board"};
    // This policy can clear blocked colors after the first native-order group.
    if (options.fixedBoard.unmatchableRecoveryColors) return {"skipped", "unmatchable-recovery"};
    try {
        const unsigned size = unsigned(released.width) * released.height;
        const auto context = MakeContext(released, {}, false);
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
                EvaluateStatic(layout, context, {nullptr, &cpp});
                const auto rust = ph_orb_simulate_phase_v1(input, independentCell, shared, independent);
                int wave = -1;
                if (const char *reason = RustPhaseMismatch(cpp, rust, size, wave)) {
                    report.status = "mismatch";
                    report.reason = reason;
                    report.sharedPhase = int(shared);
                    report.independentPhase = target ? int(independent) : -1;
                    report.wave = wave;
                    return report;
                }
                ++report.matchedPhases;
                report.waves += cpp.waves;
                if (cpp.waves) report.groups += cpp.groupEnds[cpp.waves - 1];
            }
        }
        return report;
    } catch (...) {
        return {"error", "reference-failed"};
    }
}
