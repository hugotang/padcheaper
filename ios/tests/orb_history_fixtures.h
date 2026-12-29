// Captured inputs shared by the public solver regressions and the offline
// A/B probe. Search always starts from the board, never a recorded solution.
#pragma once
#include "PHOrbFishingTiming.h"
#include "orb_seeded_board.h"
#include <algorithm>
#include <iterator>

struct RecordedPuzzle {
    PHOrbBoard board;
    PHOrbSolveOptions options;
};

static PHOrbGoalSet ColorSpinnerGoals() {
    PHOrbGoalSet goals{};
    goals.items[goals.count++] = {PHOrbGoalColors,31,5,0};
    goals.items[goals.count++] = {PHOrbGoalMatch,32,1,3}; return goals;
}

static PHOrbBoard FourSpinnerThornBoard() {
    auto board = Board(6,5,1);
    const uint8_t types[] = {0,5,0,3,5,4,3,4,2,4,2,3,1,2,4,2,1,1,2,1,5,2,3,4,0,5,3,2,2,5};
    std::copy(std::begin(types),std::end(types),board.types);
    const uint32_t flags[] = {0,524288,0,0,0,524288,0,0,0,0,0,524288,0,524288,0,524288,0,524288,0,0,524288,0,0,524288,0,0,0,0,0,0};
    std::copy(std::begin(flags),std::end(flags),board.flags);
    const uint32_t enhancementBits[] = {1031127695,0,0,0,0,0,0,1031127695,1031127695,0,0,0,0,0,0,1031127695,0,1031127695,1031127695,0,1031127695,1031127695,1031127695,0,0,0,0,0,0,0};
    std::copy(std::begin(enhancementBits),std::end(enhancementBits),board.enhancement);
    const uint8_t blindTurns[] = {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
    std::copy(std::begin(blindTurns),std::end(blindTurns),board.blindTurns);
    const uint8_t thornPercent[] = {0,4,0,0,0,4,0,0,0,0,0,4,0,4,0,4,0,4,0,0,4,0,0,4,0,0,0,0,0,0};
    std::copy(std::begin(thornPercent),std::end(thornPercent),board.thornDamage);
    board.minErase = 3; board.spinnerColors = 63; board.spinnerMask = UINT64_C(4719744);
    return board;
}

static PHOrbSolveOptions ReportedColorOptions() {
    auto options = PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
    options.goals = ColorSpinnerGoals(); options.diagonal = true;
    options.allowPoisonWithHeartFour = true; options.thornComboPriority = true;
    // Thorn HP remains unknown; never borrow unrelated main-panel HP.
    options.thorns = {};
    return options;
}

static PHOrbBoard ReportedSpinnerVariant(const PHOrbBoard &original, unsigned variant) {
    auto board = original;
    if (variant == 1) {
        for (unsigned i = 0; i < 30; ++i) if (board.types[i] < 5) board.types[i] = uint8_t((board.types[i] + 1) % 5);
    } else if (variant == 2) {
        board.spinnerMask = 0;
        for (unsigned i = 0; i < 30; ++i) {
            const unsigned source = 29-i;
            board.types[i] = original.types[source]; board.flags[i] = original.flags[source];
            board.tokens[i] = original.tokens[source]; board.enhancement[i] = original.enhancement[source];
            board.blindTurns[i] = original.blindTurns[source]; board.thornDamage[i] = original.thornDamage[source];
            if (original.spinnerMask & (UINT64_C(1) << source)) board.spinnerMask |= UINT64_C(1) << i;
        }
    }
    return board;
}

// The 2026-12-04 eight-Combo request credits deterministic cascades.
static RecordedPuzzle RecordedTotalCombo() {
    PHOrbBoard board{}; board.width=6; board.height=5; board.minErase=3;
    const uint8_t cells[]={0,3,5,1,3,3, 2,5,1,5,3,0, 2,5,3,2,1,1,
        0,4,5,5,0,5, 5,5,2,4,2,3};
    std::copy_n(cells,30,board.types);
    auto options=PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
    options.goals.items[options.goals.count++] = {PHOrbGoalCombo,0,8,0};
    return {board,options};
}

// 0.5.102 post-skill boards. Preserve each tier's roster and budget.
static RecordedPuzzle RecordedFiveGroups(bool wood) {
    const char *cells = wood ? "312442222222123222222342112214" : "403300242040030004020300220040";
    auto board = Board(6, 5, 1);
    board.minErase = 3;
    for (unsigned i = 0; i < 30; ++i) board.types[i] = uint8_t(cells[i] - '0');
    if (wood) board.enhancement[15] = board.enhancement[19] = 1031127695;
    else for (unsigned i : {4u,5u,9u,22u}) board.enhancement[i] = 1031127695;
    auto options = PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
    options.diagonal = options.thornComboPriority = options.allowPoisonWithHeartFour = options.allowThornsWithHeartMatch = true;
    options.milliseconds = wood ? 362 : 395;
    options.activity.preferFirstWaveCombos = true;
    if (wood) options.goals.items[options.goals.count++] = {PHOrbGoalMatch,30,1,3};
    options.goals.items[options.goals.count++] = {PHOrbGoalCombo, 0, uint8_t(wood ? 8 : 6), 0};
    options.goals.comboFirstWave = true;
    auto &roster = options.attack.roster;
    roster.known = true;
    roster.signature = wood ? UINT64_C(17519022538310171622) : UINT64_C(4714257075793085464);
    roster.colors = wood ? 30 : 31;
    roster.rowBonus[wood ? 2 : 0] = roster.rowBonus[wood ? 3 : 1] = 0.6;
    struct Member { unsigned number, primary, secondary, combo7; };
    const Member woodTeam[] = {{12729,1,4,4},{2711,1,3,1},{12681,2,2,1},{2237,2,4,2},{2395,3,1,1}};
    const Member fireTeam[] = {{10644,4,4,8},{2393,1,4,1},{2594,2,4,1},{2235,0,3,2},{2943,3,4,1}};
    for (unsigned i = 0; i < 5; ++i) {
        const auto &member = wood ? woodTeam[i] : fireTeam[i];
        auto &m = roster.members[i];
        m.number = member.number;
        m.attribute[member.primary] = i ? 1000 : wood ? 1050 : 1150;
        if (member.primary != member.secondary) m.attribute[member.secondary] = 1000.0 / 3;
        m.combo7 = m.combo14 = member.combo7;
        m.combo10 = wood && !i ? 5 : 1;
        m.four = m.ell = m.tee = m.cross = m.square = m.combo15 = m.link12 = 1;
        std::fill_n(m.rainbow, 3, 1);
        std::fill_n(m.paired, 3, 1);
        std::fill_n(m.column, 5, 1);
        if (wood ? i == 1 : i == 2 || i == 4) {
            m.four = 1.7;
            m.rainbow[1] = 4.5;
            ++options.attack.four[member.primary];
            ++options.attack.four[member.secondary];
        }
    }
    roster.members[wood ? 4 : 1].square = 12.25;
    if (wood) roster.members[2].tee = 8;
    return {board,options};
}

static RecordedPuzzle RecordedLightColumn() {
    // 0.5.105, dungeon 7829 B1, generation 34. The phone stopped before
    // search. Positions and enhancement are recorded, bonus proof is a fixture.
    auto board = Board(6,5,1);
    const uint8_t cells[] = {3,3,2,2,5,5, 2,4,5,3,3,5, 3,2,2,5,3,3, 2,5,5,3,3,3, 2,2,3,3,5,2};
    std::copy(std::begin(cells),std::end(cells),board.types);
    std::fill_n(board.enhancement,30,1031127695u);
    for (unsigned i : {4u,9u,11u,13u,20u,21u,29u}) board.enhancement[i] = 0;
    board.minErase = 3; board.spinnerMask = UINT64_C(1)<<7; board.spinnerColors = 63;
    auto options = PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
    options.diagonal = options.thornComboPriority = options.allowPoisonWithHeartFour = true;
    options.allowThornsWithHeartMatch = options.allowThornFishing = true;
    auto &goals = options.goals;
    goals.items[goals.count++] = {PHOrbGoalMatch,8,2,3};
    goals.items[goals.count++] = {PHOrbGoalFour,32,1,0};
    goals.items[goals.count++] = {PHOrbGoalPureColumn,8,1,0};
    goals.items[goals.count++] = {PHOrbGoalCombo,0,1,0};
    goals.comboFirstWave = goals.bonusFirstWave = true;
    return {board,options};
}

static RecordedPuzzle CoralB15Panel() {
    auto board = Board(7,6,1);
    const uint8_t types[] = {7,2,4,2,2,7,4, 3,5,1,0,0,0,2, 1,3,2,7,0,5,1,
        7,1,1,7,4,2,5, 1,0,2,4,1,5,5, 7,7,5,3,3,2,3};
    std::copy(std::begin(types),std::end(types),board.types);
    for (unsigned cell : {1u,2u,3u,4u,8u,10u,11u,16u,18u,22u,23u,26u,27u,28u,29u,31u,37u,38u,39u,41u})
        board.enhancement[cell] = UINT32_C(1031127695);
    for (unsigned cell : {13u,20u,27u,39u,41u}) { board.flags[cell] = PHOrbFlagThorn; board.thornDamage[cell] = 4; }
    board.spinnerMask = UINT64_C(1)<<12; board.spinnerColors = 63; board.minErase = 3;
    auto options = PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
    options.diagonal = options.thornComboPriority = options.allowPoisonWithHeartFour = true;
    options.allowThornsWithHeartMatch = options.allowThornFishing = true; options.thorns = {398118,398118,0,true};
    for (unsigned mask : {1u,32u,2u,8u,4u,16u})
        options.goals.items[options.goals.count++] = {PHOrbGoalFour,uint8_t(mask),1,0};
    return {board,options};
}

// 0.5.107, dungeon 7843/2 B4, generations 10 and 12. Replay the recorded
// colors, leader goals and selected search budget with one fixed heart.
struct RecordedHeartBoard {
    unsigned generation, spinner;
    uint8_t types[20];
};
static constexpr RecordedHeartBoard RecordedHeartBoards[] = {
    {10,9, {3,3,2,2,5, 3,2,2,2,3, 3,3,2,3,2, 3,3,3,2,3}},
    {12,3, {2,3,3,5,3, 2,2,2,3,3, 5,3,2,2,2, 2,2,3,3,2}}
};
static constexpr PHOrbTimedFishingTiming RecordedHeartTiming{420,2,6,12,30,PHOrbFishingMinimumCountdown};

static RecordedPuzzle RecordedTwoHeartTakes(const RecordedHeartBoard &record) {
    auto board = Board(5,4,1);
    std::copy(std::begin(record.types),std::end(record.types),board.types);
    board.spinnerMask = UINT64_C(1) << record.spinner;
    board.spinnerColors = 63;
    board.minErase = 3;
    auto options = PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
    options.milliseconds = 799;
    options.diagonal = options.thornComboPriority = true;
    options.fishCell = int(record.spinner);
    options.attack.column[3] = 6;
    options.attack.comboAdjustment = 9;
    auto &goals = options.goals;
    goals.items[goals.count++] = {PHOrbGoalMatch,8,1,3};
    goals.items[goals.count++] = {PHOrbGoalMatch,32,1,3};
    goals.items[goals.count++] = {PHOrbGoalPureColumn,8,1,0};
    goals.items[goals.count++] = {PHOrbGoalCombo,0,4,0};
    goals.comboFirstWave = goals.bonusFirstWave = true;
    return {board,options};
}

static RecordedPuzzle RecordedSoloSpinnerAttack() {
    // 0.5.107, 7843-2 B5, observed turn 7, generation 19. The leader-attack
    // search and the acknowledged release retained the same starting board.
    auto board = Board(6,5,1);
    const uint8_t types[] = {5,3,5,2,2,5, 2,2,5,3,2,2, 5,0,2,2,3,5, 5,3,3,3,3,0, 2,3,3,3,5,2};
    std::copy_n(types,30,board.types);
    std::fill_n(board.enhancement,30,1031127695u);
    for (unsigned i : {1u,4u,5u,8u,13u,17u,23u}) board.enhancement[i] = 0;
    board.minErase = 3;
    board.spinnerMask = UINT64_C(1) << 13;
    board.spinnerColors = 63;
    auto options = PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
    options.threads = 2; // Effective iPhone XS automatic limit in this capture.
    options.diagonal = options.thornComboPriority = true;
    options.goals = {4, {{PHOrbGoalMatch,8,1,3}, {PHOrbGoalMatch,32,1,3},
        {PHOrbGoalPureColumn,8,1,0}, {PHOrbGoalCombo,0,1,0}}, true, true, false, 0};
    options.attack.comboAdjustment = 4 + 3 + 2; // Leader, helper and skill. The pure column must trigger on wave one.
    options.attack.column[3] = 6;
    auto &roster = options.attack.roster;
    roster.known = true;
    roster.signature = UINT64_C(13458091702156740338);
    roster.colors = 9;
    const unsigned numbers[] = {14501,14501,14524,14512,14494,14510};
    const double light[] = {72638.40000000001,72976.8,32930.4,45118.5,47152.799999999996,1890441.5999999999};
    const double combo10[] = {625,625,5,625,625,1};
    for (unsigned i = 0; i < 6; ++i) {
        auto &m = roster.members[i];
        m.number = numbers[i];
        m.attribute[3] = light[i];
        m.four = m.ell = m.tee = m.cross = m.square = m.link12 = 1;
        m.combo7 = i < 2 ? 4 : 1;
        m.combo10 = combo10[i];
        m.combo14 = i < 2 ? 9 : 1;
        m.combo15 = i == 2 || i == 5 ? 100 : 1;
        std::fill_n(m.paired,3,1);
        std::fill_n(m.rainbow,3,1);
        std::fill_n(m.column,5,1);
        m.column[3] = 7;
    }
    roster.members[2].column[2] = roster.members[4].column[2] = 7;
    roster.members[2].ell = 23.425600000000006;
    roster.members[3].attribute[0] = 14323.333333333332;
    roster.members[4].tee = 8;
    roster.members[5].cross = 9;
    return {board,options};
}

static PHOrbRoute RecordedSoloSpinnerRelease() {
    const uint8_t path[] = {1,8,3,4,9,10,16,21,28,27,21,14,19,12,7,8,14,20,25,18,12,7,14,20,26,19,12,6};
    PHOrbRoute phone{};
    phone.diagonal = true;
    phone.count = sizeof(path);
    std::copy_n(path,phone.count,phone.cells);
    return phone;
}
