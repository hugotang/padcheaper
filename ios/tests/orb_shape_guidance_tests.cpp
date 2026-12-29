// Private score-contract tests. This translation unit owns the solver source;
// link only PHInputModel/PHBattleModel/PHOrbModel, never another Solver object.
// These tests inspect guidance and cache invariants, not an independent match
// oracle or a proof that beam search will find an arbitrary valid route.
#include <atomic>
#include <chrono>
#include <thread>

// Configure only between solves. The pool synchronizes dispatch and waits
// for all helpers before the caller reads the recorded cancellation time.
struct BeamTestClock : std::chrono::steady_clock {
    struct Cancellation {
        const std::thread::id caller = std::this_thread::get_id();
        std::atomic_uint helperPolls{0};
        std::atomic_bool requested{false};
        time_point requestedAt{};
    };
    static inline Cancellation *cancellation = nullptr;
    static inline std::atomic_uint tick{0};
    static inline unsigned freezeAtMS = 0;
    static time_point now() noexcept {
        // The 64th helper deadline check occurs during parallel expansion,
        // even if a separately scheduled timer would have missed the solve.
        if (cancellation && std::this_thread::get_id() != cancellation->caller &&
            cancellation->helperPolls.fetch_add(1, std::memory_order_relaxed) == 63) {
            cancellation->requestedAt = std::chrono::steady_clock::now();
            cancellation->requested.store(true, std::memory_order_relaxed);
        }
        if (!freezeAtMS) return std::chrono::steady_clock::now();
        // Soft cutoff fixtures advance one millisecond per read, then freeze.
        const unsigned value = tick.fetch_add(1, std::memory_order_relaxed);
        return time_point{} + std::chrono::milliseconds(value < freezeAtMS ? value : freezeAtMS);
    }
};
#define PH_ORB_SOLVER_TEST_CLOCK BeamTestClock
#include "../src/PHOrbSolver.cpp"
#undef PH_ORB_SOLVER_TEST_CLOCK
#include "orb_seeded_board.h"
#include <cstdio>

static unsigned failures = 0;
static void Check(bool ok, const char *message) {
    if (!ok) { std::fprintf(stderr, "FAIL: %s\n", message); ++failures; }
}

template<typename T, size_t N> static bool SameArray(const T (&a)[N], const T (&b)[N]) {
    return std::equal(std::begin(a), std::end(a), std::begin(b));
}

// Compare fields, not object representations: neither padding nor compiler
// layout is part of the score contract.
static bool SameEvaluation(const PHOrbEvaluation &a, const PHOrbEvaluation &b) {
    return a.combos == b.combos && a.erased == b.erased && SameArray(a.goalHits, b.goalHits) &&
        a.matchedGoals == b.matchedGoals && a.firstWaveCombos == b.firstWaveCombos &&
        a.firstWaveHeartOrbs==b.firstWaveHeartOrbs && a.heartRecoveryUnits==b.heartRecoveryUnits &&
        a.firstWaveColors == b.firstWaveColors && a.firstWaveFours == b.firstWaveFours &&
        a.firstWaveFourColors == b.firstWaveFourColors && a.attackFourColors == b.attackFourColors &&
        a.recoveredColors == b.recoveredColors &&
        a.recoveryHeartFours == b.recoveryHeartFours && a.unmatchableRecovered == b.unmatchableRecovered &&
        a.resolvedFours == b.resolvedFours && a.fixedBoardSatisfied == b.fixedBoardSatisfied &&
        SameArray(a.rowGroups, b.rowGroups) && SameArray(a.squareGroups, b.squareGroups) && SameArray(a.linkGroups, b.linkGroups) &&
        SameArray(a.largestGroups, b.largestGroups) && a.activityValue == b.activityValue &&
        SameArray(a.retainedAfterConversion, b.retainedAfterConversion) && a.preparationReady == b.preparationReady &&
        a.poisonErased == b.poisonErased && a.unmatchedBombs == b.unmatchedBombs && a.heartFours == b.heartFours && a.heartMatches == b.heartMatches &&
        a.goalsMet == b.goalsMet && a.hazardsSafe == b.hazardsSafe && a.mortalPoisonErased == b.mortalPoisonErased &&
        a.healingEstimate==b.healingEstimate && a.healingProgress==b.healingProgress && a.healingTarget==b.healingTarget &&
        a.attackShapeValue==b.attackShapeValue && a.attackBaseline==b.attackBaseline && a.attackBaselineKnown==b.attackBaselineKnown &&
        a.attackUntimedBaseline==b.attackUntimedBaseline && a.masterAttackBaseline==b.masterAttackBaseline &&
        a.masterColors==b.masterColors && a.masterAwakenings==b.masterAwakenings && a.masterActive==b.masterActive &&
        a.masterTimingKnown==b.masterTimingKnown && a.masterRequiredFrames==b.masterRequiredFrames &&
        a.masterLimitFrames==b.masterLimitFrames && a.masterFollowUpBasisPoints==b.masterFollowUpBasisPoints &&
        a.attackPreference==b.attackPreference && a.minimalRoute==b.minimalRoute;
}

static bool SameScore(const Score &a, const Score &b) {
    return SameEvaluation(a.result, b.result) && a.progress == b.progress && a.potential == b.potential &&
        a.jointPenalty == b.jointPenalty && a.fixedProgress == b.fixedProgress && a.goalProgress == b.goalProgress && a.layouts == b.layouts &&
        a.colorProgress == b.colorProgress && a.colorGuidedProgress == b.colorGuidedProgress &&
        a.matchedColors == b.matchedColors && a.missingColors == b.missingColors && a.weakestColor == b.weakestColor &&
        a.missing == b.missing && a.focus == b.focus && a.dropProgress == b.dropProgress &&
        a.repair.holes == b.repair.holes && a.repair.donors == b.repair.donors &&
        a.comboCapacity == b.comboCapacity && a.settledCluster == b.settledCluster;
}

static PHOrbGoalSet Goal(unsigned kind, unsigned colors = 1, unsigned count = 1) {
    PHOrbGoalSet goals{}; goals.count = 1;
    goals.items[0] = {uint8_t(kind), uint8_t(colors), uint8_t(count), 0}; return goals;
}

static Cells BoardCells(const PHOrbBoard &board) {
    Cells cells{};
    std::copy(board.types, board.types + board.width * board.height, cells.begin()); return cells;
}

static PHOrbBoard ShapeFixture(unsigned kind) {
    PHOrbBoard board{}; board.width = 6; board.height = 5;
    for (unsigned i = 0; i < 30; ++i) {
        board.types[i] = uint8_t(1 + (i % 6 + 2 * (i / 6)) % 4); board.tokens[i] = i + 1;
    }
    const std::vector<unsigned> cells = kind == PHOrbGoalL ? std::vector<unsigned>{0,6,12,13,14} :
        kind == PHOrbGoalT ? std::vector<unsigned>{0,1,2,7,13} : std::vector<unsigned>{0,1,2,6,7,8,12,13,14};
    for (unsigned cell : cells) board.types[cell] = 0;
    for (unsigned cell : {24u,25u,26u,27u}) board.types[cell] = 5;
    return board;
}

static void FourHeartGroupGuidanceTests() {
    // Released board 11 in 8831d8f0. Two touching horizontal heart runs
    // give one group of eight, including a visually complete line of four.
    const uint8_t cells[]{4,2,3,3,3,0, 0,1,1,1,3,0, 5,5,5,2,3,0, 5,5,5,5,5,1, 2,4,4,4,4,4};
    PHOrbBoard board{}; board.width=6; board.height=5; board.minErase=3;
    std::copy_n(cells,30,board.types);
    auto context=MakeContext(board,Goal(PHOrbGoalCombo,0,4));
    context.activity.preferHeartFour=true; context.guideHeartMatch=true;
    auto score=EvaluateStatic(BoardCells(board),context);
    Check(!score.result.heartFours && score.result.firstWaveCombos==5 && score.heartDistance==1,
        "a complete line embedded in the recorded eight-heart group still needs a separation move");
    // Set an isolated four on otherwise nonmatching colours, keeping eight donors.
    for (unsigned i=0;i<30;++i) board.types[i]=uint8_t((i+i/6)%5);
    for (unsigned i:{0u,1u,2u,3u,12u,16u,24u,28u}) board.types[i]=5;
    score=EvaluateStatic(BoardCells(board),context);
    Check((score.result.firstWaveFourColors&32) && !score.heartDistance,
        "an isolated first-wave four with spare hearts receives the completed guide distance");
    // Board 13 released two triples, each two columns away from a spare heart.
    const uint8_t last[]{4,2,3,2,5,0, 1,1,1,1,5,4, 4,0,5,1,5,3, 2,0,5,1,1,1, 3,0,5,3,0,2};
    std::copy_n(last,30,board.types); context.diagonal=true;
    score=EvaluateStatic(BoardCells(board),context);
    Check(score.result.heartMatches==2 && score.result.firstWaveCombos==4 && score.heartDistance==2,
        "two recorded triples cannot extend into an exact four with a single adjacent donor swap");
    std::swap(board.types[14],board.types[15]);
    score=EvaluateStatic(BoardCells(board),context);
    Check(!(score.result.firstWaveFourColors&32) && score.heartDistance==1,
        "moving a spare heart within diagonal reach improves the four-heart guide before the fourth heart joins");
}

static Context Alternate(const Context &primary, unsigned variant) {
    auto alternate = primary;
    alternate.alternateShapeHints = true; alternate.stableHints = false;
    alternate.shapeHoleWeight = variant == 0 ? 2 : 4;
    alternate.shapeDistanceWeight = variant == 0 ? 2 : 1;
    return alternate;
}

static void AllMetScores() {
    for (unsigned kind : {unsigned(PHOrbGoalL), unsigned(PHOrbGoalT), unsigned(PHOrbGoalSquare)}) {
        for (unsigned conjunction = 0; conjunction < 3; ++conjunction) {
            auto goals = Goal(kind);
            if (conjunction) {
                goals.items[goals.count++] = {PHOrbGoalColors,33,2,0};
                goals.items[goals.count++] = {PHOrbGoalCombo,0,2,0};
            }
            if (conjunction == 2) goals.items[goals.count++] = {PHOrbGoalFour,32,1,0};
            for (unsigned hazard = 0; hazard < 4; ++hazard) for (bool allowPoison : {false, true}) {
                auto board = ShapeFixture(kind);
                if (hazard == 1 || hazard == 2)
                    for (unsigned cell : {18u,19u,20u}) board.types[cell] = uint8_t(hazard == 1 ? PHOrbPoison : PHOrbMortalPoison);
                if (hazard == 3) board.types[23] = PHOrbBomb;
                const auto cells = BoardCells(board);
                const auto primary = MakeContext(board, goals, true, allowPoison);
                const auto expected = Evaluate(cells, primary);
                Check(expected.result.goalsMet, "hand-constructed L/T/square and color/combo conjunctions satisfy all goals");
                Check(expected.result.hazardsSafe == (!hazard || (hazard < 3 && allowPoison)),
                    "all goals met is separate from poison, mortal poison and unmatched-bomb safety");
                for (unsigned variant = 0; variant < 4; ++variant) {
                    auto policy = Alternate(primary, variant);
                    if (variant >= 2) {
                        policy.squareUniqueSupply = variant == 2;
                        policy.shapeHoleWeight = variant == 2 ? 4 : 8;
                        policy.shapeDistanceWeight = variant == 2 ? 2 : 1;
                        policy.borderRepairWeight = variant == 2 ? 1 : 0;
                    }
                    const auto actual = Evaluate(cells, policy);
                    Check(SameScore(expected, actual),
                        "all-met scores including focus/layouts are identical under ordinary and square recovery policies");
                }
            }
        }
        // A heart triple can satisfy Colors but cannot authorize poison.
        auto board = ShapeFixture(kind); board.types[27] = 1;
        for (unsigned cell : {18u,19u,20u}) board.types[cell] = PHOrbPoison;
        auto goals = Goal(kind); goals.items[goals.count++] = {PHOrbGoalColors,33,2,0};
        const auto primary = MakeContext(board, goals, true, true);
        const auto expected = Evaluate(BoardCells(board), primary);
        Check(expected.result.goalsMet && !expected.result.hazardsSafe && !expected.result.heartFours,
            "a goal-complete board without a heart four remains unsafe under poison opt-in");
        Check(SameScore(expected, Evaluate(BoardCells(board), Alternate(primary, 0))),
            "unsafe all-met scores also retain canonical progress and focus");
    }
}

static PHOrbBoard PartialSquare() {
    auto board = ShapeFixture(PHOrbGoalSquare);
    // Eight cells of the square stay in place; the ninth is distant. No
    // alternate square or deterministic cascade can contain these nine reds.
    std::swap(board.types[14], board.types[23]);
    return board;
}

static void PartialAndCacheScores() {
    const auto board = PartialSquare(); const auto cells = BoardCells(board);
    const auto primary = MakeContext(board, Goal(PHOrbGoalSquare));
    const auto expected = Evaluate(cells, primary);
    Check(!expected.result.goalsMet && expected.result.goalHits[0] == 0,
        "the separated ninth red supplies an unmet but inventory-sufficient square");
    for (unsigned variant = 0; variant < 2; ++variant) {
        const auto alternate = Alternate(primary, variant);
        const auto guided = Evaluate(cells, alternate);
        Check(SameEvaluation(expected.result, guided.result) && expected.progress != guided.progress,
            "alternate weights change partial guidance while preserving every exact evaluation field");
        Node frontier; frontier.cells = cells; frontier.score = guided;
        Node retained = frontier; retained.score = Evaluate(retained.cells, primary);
        Check(SameScore(retained.score, expected) && SameScore(frontier.score, guided) &&
            !SameScore(retained.score, frontier.score),
            "canonical scoring on a candidate copy preserves the separate guided frontier value");

        EvaluationCache cache(true);
        cache.nextPass();
        Check(SameScore(cache.score(cells, primary), expected), "cache initially scores the primary policy");
        Check(SameScore(cache.score(cells, primary), expected) && cache.hits == 1,
            "a repeated color layout reuses only the current pass's score");
        cache.nextPass();
        Check(SameScore(cache.score(cells, alternate), guided) && cache.calls == 2,
            "the first saved-frontier score in a new pass cannot inherit primary guidance");

        // An equal-color swap leaves evaluator input unchanged. Search can
        // reuse this score only after the new pass's first layer was scored.
        auto sameColor = cells; std::swap(sameColor[0], sameColor[1]);
        Check(sameColor == cells && SameScore(cache.score(sameColor, alternate), guided),
            "same-color reuse within the alternate pass retains guided rather than canonical scores");
        Check(SameScore(Evaluate(sameColor, primary), expected),
            "canonical candidate normalization does not overwrite the alternate cache entry");
        Check(SameScore(cache.score(sameColor, alternate), guided),
            "a later same-color cache hit remains in the alternate scoring scale");
        cache.nextPass();
        Check(SameScore(cache.score(cells, primary), expected),
            "returning to primary guidance starts with another fresh score");
    }
}

static void RankingAndThornSafety() {
    const auto goals = Goal(PHOrbGoalSquare);
    auto complete = ShapeFixture(PHOrbGoalSquare), partial = PartialSquare();
    const auto primary = MakeContext(complete, goals);
    Node best; best.cells = BoardCells(complete); best.score = Evaluate(best.cells, primary);
    Node missing; missing.cells = BoardCells(partial);
    missing.score = Evaluate(missing.cells, Alternate(primary, 0));
    Check(best.score.result.goalsMet && best.score.result.hazardsSafe && !missing.score.result.goalsMet &&
        !Better(missing, best, false, false, {}) && Better(best, missing, false, false, {}),
        "an unmet guided candidate cannot displace a safe all-met primary candidate");
    for (unsigned cell : {18u,19u,20u}) complete.types[cell] = PHOrbPoison;
    Node unsafe; unsafe.cells = BoardCells(complete);
    unsafe.score = Evaluate(unsafe.cells, Alternate(primary, 1));
    Check(unsafe.score.result.goalsMet && !unsafe.score.result.hazardsSafe &&
        !Better(unsafe, best, false, false, {}) && !Better(unsafe, missing, false, false, {}),
        "an unsafe completed shape loses to both safe complete and safe incomplete candidates");

    for (bool hearts : {false, true}) {
        auto board = ShapeFixture(PHOrbGoalSquare);
        if (!hearts) board.types[27] = 1;
        board.flags[29] = PHOrbFlagThorn; board.thornDamage[29] = 4;
        PHOrbRoute route{}; route.count = 2; route.cells[0] = 28; route.cells[1] = 29;
        PHOrbSolveOptions options; options.goals = goals; options.thorns = {100,1000,0,true};
        PHOrbEvaluation released{}; uint32_t damage = 0; uint8_t contacts = 0;
        Check(PHOrbEvaluateRoute(board, route, options, released, damage, contacts) &&
            released.goalsMet && released.hazardsSafe == hearts && contacts == 1 && damage == 40,
            "release validation still requires a heart four after a survivable thorn contact");
        const auto context = MakeContext(board, goals);
        const auto canonical = Evaluate(BoardCells(board), context);
        Check(SameScore(canonical, Evaluate(BoardCells(board), Alternate(context, 0))),
            "shape-weight normalization leaves the exact fields used by thorn validation unchanged");
    }
}

static void ColorScoresUnaffected() {
    const uint8_t types[] = {4,3,4,1,0,1, 0,5,2,5,5,3, 2,3,3,3,2,0,
                             5,1,0,5,0,0, 1,0,0,4,2,1};
    auto board = ShapeFixture(PHOrbGoalL);
    std::copy(std::begin(types), std::end(types), board.types);
    for (bool combo : {false, true}) for (bool colorGuidance : {false, true}) {
        auto goals = Goal(PHOrbGoalColors, 31, 5);
        if (combo) goals.items[goals.count++] = {PHOrbGoalCombo,0,6,0};
        auto primary = MakeContext(board, goals); primary.colorGuidance = colorGuidance;
        primary.colorFocus = 4;
        Check(!primary.shapeGoals && primary.colorRecovery,
            "pure colors with optional combo goals do not enter the ordinary shape branch");
        const auto expected = Evaluate(BoardCells(board), primary);
        for (unsigned variant = 0; variant < 2; ++variant)
            Check(SameScore(expected, Evaluate(BoardCells(board), Alternate(primary, variant))),
                "shape-only weights cannot change primary or recovery color scores");
    }
}

static void FishingTransitionKeys() {
    PHOrbBoard board{}; board.width = 6; board.height = 5;
    board.spinnerMask = UINT64_C(1) << 7; board.spinnerColors = 3;
    for (unsigned i = 0; i < 30; ++i) board.tokens[i] = i + 1;
    PHOrbRoute unused{}; unused.count = 5; unused.diagonal = true;
    const uint8_t path[] = {0,6,1,2,8}; std::copy(std::begin(path), std::end(path), unused.cells);
    auto used = unused; used.cells[2] = 7; used.fishing = true; used.fishCell = 7; used.fishColor = 0;
    PHOrbBoard left{}, right{};
    Check(PHOrbReplay(&board, &unused, 4, &left) && PHOrbReplay(&board, &used, 4, &right),
        "two legal equal-length routes can reach the same color layout before and after taking a spinner");
    Node fresh, spent;
    fresh.cells = BoardCells(left); spent.cells = BoardCells(right);
    fresh.length = spent.length = 5; spent.fished = true;
    std::copy(unused.cells, unused.cells + unused.count, fresh.path.begin());
    std::copy(used.cells, used.cells + used.count, spent.path.begin());
    const auto context = MakeContext(board, Goal(PHOrbGoalCombo,0,1), true, false, true, {}, 7, 0);
    Check(fresh.cells == spent.cells && fresh.path[0] == spent.path[0] &&
        fresh.path[3] == spent.path[3] && fresh.path[4] == spent.path[4] &&
        Hash(fresh,30) != Hash(spent,30) && LayoutKey(fresh,context) != LayoutKey(spent,context),
        "visited and layout diversity keys preserve whether the single spinner entry is still available");
    unused.fishing = true; unused.fishCell = 7; unused.fishColor = 0;
    unused.cells[unused.count++] = 7; used.cells[used.count++] = 7;
    Check(PHOrbReplay(&board, &unused, 5, &left) && !PHOrbReplay(&board, &used, 5, &right),
        "the identical next hop is legal only for the history that has not used its spinner entry");
}

#include "orb_route_simplification_tests.inc"
#include "orb_fishing_model_tests.inc"
#include "orb_fishing_budget_tests.inc"
#include "orb_color_spinner_guidance_tests.inc"
#include "orb_thorn_color_guidance_tests.inc"
#include "orb_recovery_guidance_tests.inc"
#include "orb_beam_bucket_tests.inc"
#include "orb_score_policy_tests.inc"

static void FixedBoardScoreTests() {
    auto context = MakeContext(ShapeFixture(PHOrbGoalT),{},false,false,false,{},-1,0,
        {PHOrbFixedBoardMode::FourAttack,0,false});
    Node fours, combos;
    fours.score.result.hazardsSafe = combos.score.result.hazardsSafe = true;
    fours.score.result.goalsMet = combos.score.result.goalsMet = true;
    fours.score.result.firstWaveFours = 3; fours.score.result.combos = 6; fours.length = 8;
    combos.score.result.firstWaveFours = 2; combos.score.result.combos = 8; combos.length = 4;
    Check(Better(fours,combos,false,false,{},true,context.fixedBoard),
        "fixed attack ranks another exact four ahead of more Combo and a shorter route");
    Check(Better(combos,fours,false,false,{},true),
        "default route ordering keeps existing Combo priority without a fixed policy");
    EvaluationCache cache(true);
    const auto cells = BoardCells(ShapeFixture(PHOrbGoalT));
    const auto first = cache.score(cells,context);
    context.fixedBoard = {PHOrbFixedBoardMode::SixColorStall,63,false};
    cache.nextPass(); // Stage/plan policy changes never share retained scores.
    const auto second = cache.score(cells,context);
    Check(!first.result.fixedBoardSatisfied || !second.result.fixedBoardSatisfied ||
        SameEvaluation(second.result,Evaluate(cells,context).result),
        "policy changes invalidate the per-pass cache before comparing a released board");
}

static void FixedFirstColorGuidanceTests() {
    // The B2 stopped candidate has six colours after a deterministic cascade,
    // but its first removal lacks fire. Spinner phases must not hide that gap.
    PHOrbBoard board{}; board.width=7; board.height=6;
    const uint8_t types[]={4,2,5,3,0,2,1, 2,2,2,2,0,3,2,
        3,4,5,2,1,3,2, 3,4,5,1,1,1,5, 3,4,5,1,1,5,3, 1,2,5,2,0,1,3};
    std::copy(std::begin(types),std::end(types),board.types);
    for (unsigned i=0;i<42;++i) board.tokens[i]=i+1;
    board.spinnerMask=UINT64_C(1)<<31; board.spinnerColors=63;
    auto goals=Goal(PHOrbGoalColors,63,6);
    goals.items[goals.count++]={PHOrbGoalFour,32,1,0};
    const PHOrbFixedBoardPolicy fixed{PHOrbFixedBoardMode::FourAttack,63,true};
    const auto baseline=MakeContext(board,goals,true,false,false,{},-1,0,fixed);
    Check(!baseline.colorRecovery && !baseline.colorGuidance && baseline.fixedColorGuidance,
        "fixed first-colour hints do not broaden ordinary shape recovery or replace the primary beam");
    auto recovery=baseline; recovery.colorGuidance=true;
    const auto cells=BoardCells(board);
    const auto exact=Evaluate(cells,baseline), guided=Evaluate(cells,recovery);
    Check(exact.result.goalHits[0]==6 && exact.result.goalHits[1]==1 &&
        exact.result.firstWaveColors==62 && !exact.result.fixedBoardSatisfied && !exact.result.goalsMet,
        "captured B2 candidate meets generic goals but still fails the first-removal fire requirement");
    Check(SameEvaluation(exact.result,guided.result) && guided.missingColors==1 &&
        guided.weakestColor==0 && guided.colorProgress[0]<4096,
        "fixed recovery repairs cascade-only fire without changing any exact goal or release decision");
    for (unsigned c=1;c<6;++c) Check(guided.colorProgress[c]==4096,
        "fixed recovery preserves the five colours already guaranteed in the first removal");
    for (unsigned phase=0;phase<6;++phase) {
        auto one=board; one.types[31]=PHOrbSpinnerType(&board,31,phase); one.spinnerMask=0;
        auto context=MakeContext(one,goals,true,false,false,{},-1,0,fixed);
        context.colorGuidance=true;
        const auto score=Evaluate(BoardCells(one),context);
        Check(score.missingColors==(63u & ~score.result.firstWaveColors),
            "each spinner phase guides missing first-removal colours before their conservative intersection");
    }
    auto ordinary=MakeContext(board,goals); ordinary.colorGuidance=true;
    const auto normal=Evaluate(cells,ordinary);
    Check(!ordinary.fixedColorGuidance && !normal.missingColors && normal.result.goalsMet &&
        normal.result.goalHits[0]==6 && normal.result.goalHits[1]==1,
        "ordinary six-colour and shape goals continue to credit their existing deterministic cascades");
    auto subset=goals; subset.items[0].count=5;
    Check(!MakeContext(board,subset,true,false,false,{},-1,0,fixed).fixedColorGuidance,
        "a subset clause is not reinterpreted as six mandatory colours by fixed recovery");
    auto thorn=board; thorn.flags[4]=PHOrbFlagThorn;
    Check(!MakeContext(thorn,goals,true,false,false,{},-1,0,fixed).fixedColorGuidance &&
        !MakeContext(board,goals,true,false,false,{},31,0,fixed).fixedColorGuidance,
        "new fixed guidance does not expand thorn movement or fishing policies");
}

static void FixedFourQualityPolicyTests() {
    PHOrbBoard board{}; board.width=7; board.height=6;
    const uint8_t types[]={2,0,3,4,1,1,2, 2,4,4,4,4,2,3, 2,4,5,3,3,3,4,
        2,1,5,5,0,2,2, 0,1,5,3,1,3,2, 2,1,5,0,0,0,2};
    std::copy(std::begin(types),std::end(types),board.types);
    for (unsigned i=0;i<42;++i) board.tokens[i]=i+1;
    board.spinnerMask=UINT64_C(1)<<32; board.spinnerColors=63;
    auto goals=Goal(PHOrbGoalColors,63,6); goals.items[goals.count++]={PHOrbGoalFour,32,1,0};
    const PHOrbFixedBoardPolicy fixed{PHOrbFixedBoardMode::FourAttack,63,true};
    auto context=MakeContext(board,goals,true,false,false,{},-1,0,fixed);
    const auto cells=BoardCells(board);
    const auto original=Evaluate(cells,context);
    Check(original.result.goalsMet && original.result.firstWaveFours==3 && FixedFourUpperBound(cells,context)==7,
        "the B5 accepted candidate has three guaranteed fours below its seven-group phase inventory ceiling");
    PHOrbGoalSet quality{}; unsigned focus=PHOrbMaxGoals;
    Check(FixedFourQualityGoal(context,3,7,quality,focus) && focus==2 && quality.count==3 &&
        quality.items[focus].kind==PHOrbGoalFour && quality.items[focus].colors==63 && quality.items[focus].count==4 &&
        quality.items[1].colors==32 && quality.items[1].count==1 && PHOrbGoalsValid(&quality),
        "attack exploration adds a stronger all-color four clause while preserving six colors and heart four");
    const auto target=MakeContext(board,quality,true,false,false,{},-1,0,fixed);
    const auto exploring=Evaluate(cells,target), restored=Evaluate(cells,context);
    Check(!exploring.result.goalsMet && SameEvaluation(original.result,restored.result),
        "a temporary quality goal cannot turn the previously feasible route into a rejected released candidate");
    Node retained, rejected;
    retained.score=original; retained.length=2;
    rejected=retained; rejected.score.result.goalsMet=false; rejected.score.result.firstWaveFours=7;
    Check(!Better(rejected,retained,false,false,{},true,fixed),
        "more fours cannot replace the retained route when any original release condition fails");
    rejected=retained; rejected.score.result.hazardsSafe=false; rejected.score.result.firstWaveFours=7;
    Check(!Better(rejected,retained,false,false,{},true,fixed),
        "more fours cannot replace a safe retained route with a rejected hazard policy");
    PHOrbBoard stronger{}; stronger.width=7; stronger.height=6;
    for (unsigned y=0;y<6;++y) for (unsigned x=0;x<7;++x) {
        stronger.types[y*7+x]=uint8_t(x<4 ? y : (y+x-3)%6); stronger.tokens[y*7+x]=y*7+x+1;
    }
    Node improved=retained;
    improved.cells=BoardCells(stronger); improved.length=PHOrbMaxSteps+1;
    improved.score=Evaluate(improved.cells,MakeContext(stronger,goals,true,false,false,{},-1,0,fixed));
    Check(improved.score.result.goalsMet && improved.score.result.firstWaveColors==63 &&
        improved.score.result.firstWaveFours==6 && improved.score.result.heartFours==1 &&
        Better(improved,retained,false,false,{},true,fixed),
        "a real six-four layout with all original requirements can replace the shorter B5 three-four candidate");
    auto duplicate=context; duplicate.goals.items[duplicate.goals.count++]={PHOrbGoalFour,63,2,0};
    Check(FixedFourQualityGoal(duplicate,3,7,quality,focus) && quality.count==3 && focus==2 &&
        quality.items[2].count==4 && PHOrbGoalsValid(&quality),
        "an existing all-color four clause is strengthened rather than duplicated");
    auto full=context;
    full.goals.items[full.goals.count++]={PHOrbGoalCombo,0,1,0};
    full.goals.items[full.goals.count++]={PHOrbGoalFour,1,1,0};
    full.goals.items[full.goals.count++]={PHOrbGoalFour,2,1,0};
    full.goals.items[full.goals.count++]={PHOrbGoalFour,4,1,0};
    Check(PHOrbGoalsValid(&full.goals) && !FixedFourQualityGoal(full,3,7,quality,focus),
        "a full goal set never overflows or discards an original condition to add quality guidance");
    full.goals.items[5]={PHOrbGoalFour,63,1,0};
    Check(FixedFourQualityGoal(full,3,7,quality,focus) && focus==5 && quality.count==PHOrbMaxGoals &&
        quality.items[5].count==4 && PHOrbGoalsValid(&quality),
        "a full goal set can still strengthen its existing all-color four clause safely");
    Check(!FixedFourQualityGoal(context,7,7,quality,focus),
        "quality exploration ends at the optimistic group ceiling without claiming a damage estimate");
    context.fixedBoard.mode=PHOrbFixedBoardMode::SixColorStall;
    Check(!FixedFourQualityGoal(context,0,7,quality,focus),
        "attack quality exploration cannot introduce four matches into a stall stage");
    context=MakeContext(board,goals,true,false,false,{},32,0,fixed);
    Check(FixedFourUpperBound(cells,context)==10,
        "one-take inventory changes retain a conservative cell-count ceiling");
    auto locked=board; locked.flags[32]=PHOrbFlagLocked;
    const auto lockedContext=MakeContext(locked,goals,true,false,false,{},-1,0,fixed);
    auto staticBoard=locked; staticBoard.spinnerMask=0; staticBoard.spinnerColors=0;
    Check(PHOrbBoardValid(&locked) && PHOrbBoardValid(&staticBoard) &&
        FixedFourUpperBound(cells,lockedContext)==FixedFourUpperBound(cells,
        MakeContext(staticBoard,goals,true,false,false,{},-1,0,fixed)),
        "a locked spinner contributes its fixed color to attack capacity");
    auto unmatchable=board; unmatchable.unmatchableColors=63;
    Check(FixedFourUpperBound(cells,MakeContext(unmatchable,goals,true,false,false,{},-1,0,fixed))==0,
        "unmatchable basic colors never inflate attack quality capacity");
    auto unsupported=board; unsupported.minMatch=5;
    context=MakeContext(unsupported,goals,true,false,false,{},-1,0,fixed);
    Check(FixedFourUpperBound(cells,context)==0,"a minimum removal above four has no four-group capacity");
}

#include "orb_six_four_repair_tests.inc"
#include "orb_healing_policy_tests.inc"
#include "orb_attack_policy_tests.inc"

static void ParallelCancellationTest() {
    const auto board = Board(7, 6, 99);
    PHOrbSolveOptions options{};
    options.steps = 48; options.beam = 512; options.diagonal = true;
    options.milliseconds = 2500; options.threads = 4;
    PHOrbRoute route{};
    route.count = 1; // A cancelled solve must also clear stale output.
    BeamTestClock::Cancellation probe;
    BeamTestClock::cancellation = &probe;
    const auto status = PHOrbSolve(board, options, probe.requested, route);
    const auto returned = std::chrono::steady_clock::now();
    BeamTestClock::cancellation = nullptr;

    const bool requested = probe.requested.load();
    const double latencyMS = requested ? std::chrono::duration<double, std::milli>(returned - probe.requestedAt).count() : -1;
    std::printf("Parallel cancellation: helperPolls=%u status=%u count=%u latencyMS=%.3f\n",
                probe.helperPolls.load(), unsigned(status), unsigned(route.count), latencyMS);
    Check(requested, "a helper requested cancellation during parallel expansion");
    Check(status == PHOrbSolveStatus::Cancelled, "mid-flight cancellation returns Cancelled");
    Check(route.count == 0, "mid-flight cancellation publishes no route");
    Check(latencyMS >= 0 && latencyMS < 500, "parallel solve returns within 500 ms of cancellation");
}

static void ParallelBeamCheckpointTests() {
    Check(AutomaticWorkerLimit(6, "iPhone18,1") == 6 && AutomaticWorkerLimit(12, "iPhone18,1") == 6 &&
          AutomaticWorkerLimit(3, "iPhone18,1") == 3 && AutomaticWorkerLimit(0, "iPhone18,1") == 1 &&
          AutomaticWorkerLimit(6, "iPhone11,2") == 2 && AutomaticWorkerLimit(1, "iPhone11,2") == 1 &&
          AutomaticWorkerLimit(8, "iPad16,3") == 4 &&
          AutomaticWorkerLimit(6, "iPhone18,3") == 4 && AutomaticWorkerLimit(6, nullptr) == 4,
          "automatic worker caps match iPhone XS and iPhone 17 Pro policies and respect available CPUs");
    const auto board = ShapeFixture(PHOrbGoalL);
    PHOrbSolveOptions options{};
    options.steps = 2;
    options.beam = 64;
    options.threads = 6;
    options.goals = Goal(PHOrbGoalL);
    std::atomic_bool cancel{false};
    const auto solveUntil = [&](const PHOrbSolveOptions &trial, unsigned freezeMS, PHOrbRoute &route) {
        BeamTestClock::tick = 0;
        BeamTestClock::freezeAtMS = freezeMS;
        const auto status = PHOrbSolve(board, trial, cancel, route);
        BeamTestClock::freezeAtMS = 0;
        return status;
    };
    // Layer one has 30 starts x 4 directions. Cross the 2/3 share first
    // inside that layer, then inside layer two with an empty attack screen.
    for (const unsigned budget : {60u, 300u}) {
        if (budget == 300) options.attack.roster = AttackRosterFixture();
        options.milliseconds = 2500;
        PHOrbRoute full{}, paused{};
        const auto expected = PHOrbSolve(board, options, cancel, full);
        options.milliseconds = budget;
        const auto status = solveUntil(options, budget * 2 / 3 + 5, paused);
        Check(expected == PHOrbSolveStatus::Solved && status == expected && !paused.deadlineReached &&
              paused.beamExpansion.resumedLayers == 1 && paused.beamExpansion.parallelLayers == 2 &&
              paused.beamExpansion.peakWorkers == 6 && paused.exploredDepth == 2 && !paused.attackAlternativePasses &&
              paused.evaluated == full.evaluated && paused.count == full.count &&
              std::equal(full.cells, full.cells + full.count, paused.cells),
              budget == 60 ? "a solution found inside the expiring main share preserves the remaining moves" :
                             "an empty attack screen resumes all remaining parents and directions at the same depth");
    }
    // The same second-layer checkpoint has an eligible water-four direction
    // when the water member benefits from a four. Retain the original red L.
    auto withFour = options;
    withFour.attack.roster.members[1].four = 4;
    PHOrbRoute guided{};
    Check(solveUntil(withFour, 205, guided) == PHOrbSolveStatus::Solved && !guided.deadlineReached &&
          !guided.beamExpansion.resumedLayers && guided.attackAlternativePasses == 1 &&
          guided.attackAlternativeCandidates && guided.goalHits[0] && guided.hazardsSafe,
          "a feasible attack guide receives its reserved time instead of resuming the main beam");
    auto shortBudget = options;
    shortBudget.milliseconds = 60;
    shortBudget.recoveryPasses = 0;
    PHOrbRoute partial{};
    Check(solveUntil(shortBudget, 60, partial) == PHOrbSolveStatus::Solved && partial.deadlineReached &&
          !partial.beamExpansion.resumedLayers && partial.beamExpansion.parallelLayers == 1 &&
          partial.exploredDepth == 1 && partial.searchPasses == 1,
          "a hard deadline publishes the available legal solution without resuming or entering another layer");
    auto lease = SharedSolverPool().tryAcquire();
    PHOrbRoute fallback{};
    options.milliseconds = 2500;
    Check(lease && PHOrbSolve(board, options, cancel, fallback) == PHOrbSolveStatus::Solved &&
          fallback.beamExpansion.poolBusy && fallback.beamExpansion.workerLimit == 6 &&
          fallback.beamExpansion.peakWorkers == 1 && !fallback.beamExpansion.parallelLayers &&
          !fallback.beamExpansion.extraEvaluationCalls && !fallback.beamExpansion.extraCacheHits,
          "a held helper pool forces a recorded single-worker fallback");
}

static void SolverAuditRegressionTests() {
    // 1. SixFourGuide::color must reject templates whose holes are unreachable
    // across a tape wall instead of charging distanceDepth[cell] as low cost.
    {
        PHOrbBoard board{}; board.width = 6; board.height = 5;
        for (unsigned i = 0; i < 30; ++i) {
            board.types[i] = uint8_t(1 + (i % 6 + 2 * (i / 6)) % 5);
            board.tokens[i] = i + 1;
        }
        // Tape wall at column 3 separates columns 0..2 from columns 4..5.
        for (unsigned y = 0; y < 5; ++y) {
            const unsigned cell = y * 6 + 3;
            board.flags[cell] = PHOrbFlagTape; board.tapeMask |= Bits(1) << cell;
        }
        // Three fire orbs on the left, one fire orb isolated on the right.
        board.types[0] = board.types[6] = board.types[12] = board.types[5] = 0;
        PHOrbGoalSet goals{}; goals.count = 6;
        for (unsigned c = 0; c < 6; ++c) goals.items[c] = {PHOrbGoalFour, uint8_t(1u << c), 1, 0};
        const auto context = MakeContext(board, goals, true);
        SixFourGuide guide(context);
        SixFourGuideNode node{};
        std::copy_n(board.types, 30, node.cells.begin());
        for (unsigned i = 0; i < 30; ++i) node.colors[node.cells[i]] |= Bits(1) << i;
        guide.color(node, 0);
        Check(node.values[0] == 0 && !(node.mask & 1u),
            "SixFourGuide rejects four-line templates whose remaining donors are walled off by tape");
    }

    // 2. DerivedCascadeShapes preserves allowCascadeShapes in AttackAlternatives
    // so cascade-completed exact/shape goals are not treated as unmet.
    {
        PHOrbBoard board{}; board.width = 6; board.height = 5;
        for (unsigned i = 0; i < 30; ++i) {
            board.types[i] = uint8_t(2 + (i % 6 + 2 * (i / 6)) % 3);
            board.tokens[i] = i + 1;
        }
        // Wave 0 clears water {24,25,26}; fire {19,20} drop to {25,26} to form
        // an exact four-orb fire line {25,26,27,28} in wave 1.
        board.types[24] = board.types[25] = board.types[26] = 1;
        board.types[19] = board.types[20] = board.types[27] = board.types[28] = 0;
        PHOrbSolveOptions options;
        options.allowCascadeShapes = true;
        options.goals = Goal(PHOrbGoalExact, 1, 1); options.goals.items[0].length = 4;
        options.attack.roster.known = true; options.attack.roster.signature = 1; options.attack.roster.colors = 1;
        options.attack.roster.members[0].attribute[0] = 1000;
        options.attack.roster.members[0].four = 2.0;
        for (auto &m : options.attack.roster.members) {
            if (!m.four) m.four = 1;
            m.ell = m.tee = m.cross = m.square = m.combo7 = m.combo10 = m.combo14 = m.combo15 = m.link12 = 1;
            for (double &v : m.rainbow) v = 1;
            for (double &v : m.paired) v = 1;
            for (double &v : m.column) v = 1;
        }
        const auto context = MakeContext(board, options.goals, true, false, false, {}, -1, 0, {}, {}, options.attack, true);
        Node retained{}; retained.cells = BoardCells(board); retained.length = 2;
        retained.score = Evaluate(retained.cells, context);
        Check(retained.score.result.goalsMet && retained.score.result.cascadeGoalHits[0] == 1,
            "cascade fixture meets exact-4 fire goal only in wave 1");
        PHOrbGoalSet bonus = options.goals; bonus.bonusFirstWave = true;
        PHOrbGoalSet hearts = options.goals; hearts.firstWaveHearts = true;
        Check(DerivedCascadeShapes(context, options.goals) &&
            !DerivedCascadeShapes(context, bonus) && !DerivedCascadeShapes(context, hearts),
            "DerivedCascadeShapes preserves cascade mode unless first-wave contracts disable it");
        std::atomic_bool cancel{false};
        const auto choices = AttackAlternatives(board, context, retained, cancel, Clock::now() + std::chrono::seconds(1));
        bool proposedFireFour = false;
        for (const auto &choice : choices)
            if (choice.goals.items[choice.focus].kind == PHOrbGoalFour && choice.goals.items[choice.focus].colors == 1)
                proposedFireFour = true;
        Check(!proposedFireFour,
            "AttackAlternatives recognizes cascade-satisfied Fire Four on retained board instead of re-searching it");
    }

    // 3. Spinner recovery passes changing borderRepairWeight or stableHints
    // inflate shape progress relative to primary scoring, requiring canonical
    // normalization via alternateShapeHints.
    {
        auto board = PartialSquare();
        board.spinnerMask = Bits(1) << 14; board.spinnerColors = 63;
        board.types[14] = 0;
        auto goals = Goal(PHOrbGoalSquare, 1, 1);
        goals.items[goals.count++] = {PHOrbGoalFour, 32, 1, 0};
        const auto primary = MakeContext(board, goals, true);
        auto relaxedBorder = primary; relaxedBorder.borderRepairWeight = 1;
        auto unstable = primary; unstable.stableHints = false;
        const auto cells = BoardCells(board);
        const auto baseScore = Evaluate(cells, primary);
        const auto unstableScore = Evaluate(cells, unstable);
        Check(!baseScore.result.goalsMet && unstableScore.progress >= baseScore.progress &&
            SameEvaluation(baseScore.result, unstableScore.result),
            "disabling stableHints on spinner shapes changes partial progress without altering exact evaluation");
        const auto borderScore = Evaluate(cells, relaxedBorder);
        Check(borderScore.progress >= baseScore.progress && SameEvaluation(baseScore.result, borderScore.result),
            "reducing borderRepairWeight on spinner shapes changes partial progress without altering exact evaluation");
    }
}

static void ColumnShapeGuidanceTests() {
    PHOrbBoard board{}; board.width = 6; board.height = 5;
    for (unsigned i = 0; i < 30; ++i) {
        board.types[i] = uint8_t(1 + (i % 6 + 2 * (i / 6)) % 4); board.tokens[i] = i + 1;
    }
    for (unsigned i : {0u, 6u, 12u, 18u, 24u, 13u, 14u}) board.types[i] = 0;
    auto goals = Goal(PHOrbGoalColumn, 1, 1);
    const auto ordinary = MakeContext(board, goals);
    goals.bonusFirstWave = true;
    const auto bonus = MakeContext(board, goals);
    const auto pure = MakeContext(board, Goal(PHOrbGoalPureColumn, 1, 1));
    // The highest individual hint (middle) would strand both outer columns.
    ShapeHints columns;
    for (unsigned x : {1u,0u,2u}) {
        const auto &p = pure.patterns[0][x];
        OfferHint(columns,{p.cells,p.border,x==1 ? 3000u : 2600u,uint16_t(x+1),0,true});
    }
    std::array<Bits,PHOrbTypes> donors{};
    donors[0] = pure.patterns[0][0].cells | pure.patterns[0][2].cells;
    uint16_t layout = 0;
    Check(ShapePairNear(columns.items.data(),columns.count,donors,0,0,&layout)==5200 && layout==1,
        "two separated columns outscore the locally best column which would join both neighbours");
    Check(ShapePairNear(columns.items.data(),columns.count,donors,1)==3000,
        "a donor already used by another group cannot supply the second column");
    std::array<Bits, PHOrbTypes> colors{};
    for (unsigned i = 0; i < 30; ++i) colors[board.types[i]] |= Bits(1) << i;
    const auto ordinaryHints = FindShapeHints(colors, 0, 0, 0, ordinary);
    Check(EvaluateStatic(BoardCells(board), ordinary).result.goalsMet && ordinaryHints.count &&
        !ordinaryHints.items[0].exact && ordinaryHints.items[0].value == 3072 &&
        CascadeShapeNear(colors, 0, 1, ordinary) == 3072,
        "ordinary column hints allow a removed side branch");
    for (const auto *strict : {&pure, &bonus}) {
        const auto hints = FindShapeHints(colors, 0, 0, 0, *strict);
        Check(!EvaluateStatic(BoardCells(board), *strict).result.goalsMet && hints.count &&
            hints.items[0].exact && hints.items[0].value < 3072 && CascadeShapeNear(colors, 0, 1, *strict) < 3072,
            "pure and bonus columns penalize a marked side branch even without spinner repair");
    }
    board.types[14] = 1;
    colors.fill(0);
    for (unsigned i = 0; i < 30; ++i) colors[board.types[i]] |= Bits(1) << i;
    for (const auto *strict : {&pure, &bonus}) {
        const auto hints = FindShapeHints(colors, 0, 0, 0, *strict);
        Check(EvaluateStatic(BoardCells(board), *strict).result.goalsMet && hints.count &&
            hints.items[0].value == 3072 && CascadeShapeNear(colors, 0, 1, *strict) == 3072,
            "strict column hints ignore an unmarked same-color neighbour");
    }
}

int main() {
    ColumnShapeGuidanceTests();
    ParallelBeamCheckpointTests();
    ParallelCancellationTest();
    SolverAuditRegressionTests();
    FourHeartGroupGuidanceTests();
    AttackPolicyTests();
    HealingPolicyTests();
    SixFourRepairTests();
    FixedBoardScoreTests();
    FixedFirstColorGuidanceTests();
    FixedFourQualityPolicyTests();
    AllMetScores();
    PartialAndCacheScores();
    RankingAndThornSafety();
    ColorScoresUnaffected();
    FishingTransitionKeys();
    RouteSimplificationTests();
    FishingModelTests();
    FishingBudgetTests();
    ColorSpinnerGuidanceTests();
    ThornColorGuidanceTests();
    CursorRepairTests();
    SettledComboTests();
    RecoveryWorkerTests();
    BeamBucketTests();
    BeamRepairSelectionTests();
    RouteOrderTests();
    MultiFishingCacheTests();
    FourTakeGuideTests();
    SquareHintPolicyTests();
    std::printf("Private shape guidance tests: %s\n", failures ? "FAILED" : "passed");
    return failures ? 1 : 0;
}
