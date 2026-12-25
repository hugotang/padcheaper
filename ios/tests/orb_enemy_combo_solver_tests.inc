static void EnemyComboSolverTests() {
    {
        auto packed = Goals(PHOrbGoalColors,27,4);
        packed.items[packed.count++] = {PHOrbGoalPureColumn,4,1,0};
        PHOrbComboBonusState bonus{}; bonus.valid = true; bonus.count = 2; bonus.attackColors = 31;
        bonus.effects[0] = PHOrbComboEffect{31,2,PHOrbComboAllLinks,0,3,{}};
        bonus.effects[1] = PHOrbComboEffect{31,3,PHOrbComboColors,1,5,{}};
        Check(PHOrbGuaranteedComboBonuses(&bonus,&packed,6,5,nullptr) == 5,
            "four packed singleton colors and a wood column still prove all five colors and their triples");
        packed.items[0].count = 3;
        Check(!PHOrbGuaranteedComboBonuses(&bonus,&packed,6,5,nullptr),
            "three of four colors do not guarantee each individual color");
        packed.items[0].count = 4;
        bonus.effects[0].minimum = 4;
        bonus.effects[1] = PHOrbComboEffect{1,3,PHOrbComboGroups,1,2,{0,0,255,255,255}};
        Check(!PHOrbGuaranteedComboBonuses(&bonus,&packed,6,5,nullptr),
            "an all-colors condition proves neither a four-link nor two fire groups");
    }
    for (unsigned index = 0; index < 3; ++index) {
        PHOrbComboBonusState bonus{}; bonus.valid = true; bonus.count = 1; bonus.attackColors = 31;
        bonus.effects[0] = PHOrbComboEffect{1u << (10+index),5,PHOrbComboAwakenings,0,1,{}};
        bonus.rainbowOwnerColors[index] = 16;
        auto goals = Goals(PHOrbGoalColors,31,3+index);
        Check(PHOrbGuaranteedComboBonuses(&bonus,&goals,6,5,nullptr) == (index == 2 ? 5u : 0u),
            "a rainbow bonus requires a guaranteed attack from an effective holder");
        goals.items[goals.count++] = {PHOrbGoalMatch,16,1,3};
        Check(PHOrbGuaranteedComboBonuses(&bonus,&goals,6,5,nullptr) == 5,
            "the rainbow threshold and a separate holder-color goal together prove the bonus");
        bonus.rainbowOwnerColors[index] = 0;
        Check(!PHOrbGuaranteedComboBonuses(&bonus,&goals,6,5,nullptr),"matching all colors cannot supply a missing awakening");
    }
    for (unsigned c = 0; c < 5; ++c) {
        PHOrbComboBonusState bonus{}; bonus.valid = true; bonus.count = 1; bonus.attackColors = 31;
        bonus.effects[0] = PHOrbComboEffect{73+c,5,PHOrbComboAwakening,0,1,{}};
        bonus.colorComboColors = uint8_t(1u << c);
        auto goals = Goals(PHOrbGoalMatch,1u << c,2,3);
        Check(PHOrbGuaranteedComboBonuses(&bonus,&goals,6,5,nullptr) == 5,"two distinct groups activate their elemental combo provider");
        goals.items[0].count = 1; goals.items[0].length = 6;
        Check(!PHOrbGuaranteedComboBonuses(&bonus,&goals,6,5,nullptr),"one connected six is only one elemental group");
        goals = Goals(PHOrbGoalMatch,1u << c,2,3); bonus.attackColors &= uint8_t(~(1u << c));
        Check(!PHOrbGuaranteedComboBonuses(&bonus,&goals,6,5,nullptr),"the matched color needs a live attacker");
    }
    for (unsigned pair = 0; pair < 3; ++pair) {
        const unsigned colors[] = {3,6,5};
        PHOrbComboBonusState bonus{}; bonus.valid = true; bonus.count = 2;
        bonus.attackColors = uint8_t(colors[pair]); bonus.pairedAwakenings = uint8_t(1u << pair);
        bonus.effects[0] = PHOrbComboEffect{1u << (22 + pair),3,PHOrbComboAwakenings,0,1,{}};
        bonus.effects[1] = PHOrbComboEffect{133 + pair,3,PHOrbComboAwakening,1,1,{}};
        auto pairGoals = Goals(PHOrbGoalColors,colors[pair],2);
        Check(PHOrbGuaranteedComboBonuses(&bonus,&pairGoals,6,5,nullptr) == 6,
            "paired-color awakening supports conjunction and direct encodings with both live attacking colors");
        pairGoals.items[0].count = 1;
        Check(!PHOrbGuaranteedComboBonuses(&bonus,&pairGoals,6,5,nullptr), "one of either pair color cannot prove simultaneous attack");
        pairGoals.items[0].count = 2; pairGoals.items[0].colors = 7;
        Check(!PHOrbGuaranteedComboBonuses(&bonus,&pairGoals,6,5,nullptr), "two of three colors do not guarantee the specific pair");
        pairGoals.items[0].colors = uint8_t(colors[pair]); bonus.attackColors &= uint8_t(bonus.attackColors - 1);
        Check(!PHOrbGuaranteedComboBonuses(&bonus,&pairGoals,6,5,nullptr), "matched color without an active attacking attribute earns no pair credit");
        bonus.attackColors = uint8_t(colors[pair]); bonus.pairedAwakenings = 0;
        Check(!PHOrbGuaranteedComboBonuses(&bonus,&pairGoals,6,5,nullptr), "pair goals cannot invent an awakening provider");
        bonus.pairedAwakenings = uint8_t(1u << pair); bonus.valid = false;
        Check(!PHOrbGuaranteedComboBonuses(&bonus,&pairGoals,6,5,nullptr), "unknown native pair evidence cannot grant any credit");
    }
    auto cascade = ShapeBoard(6,5,{26,27,28});
    cascade.types[24] = cascade.types[25] = cascade.types[20] = 5;
    const auto expected = EffectOracle(cascade);
    Check(expected.combos > expected.firstCombos && expected.firstCombos == 1,
        "fixture has a heart group that forms only after the first removal");
    auto goals = Goals(PHOrbGoalCombo,0,expected.combos);
    PHOrbEvaluation result{};
    Check(PHOrbEvaluate(cascade,goals,result) && result.goalsMet && result.combos == expected.combos,
        "ordinary saved Combo goals retain deterministic cascade semantics");
    goals.comboFirstWave = true;
    Check(PHOrbEvaluate(cascade,goals,result) && !result.goalsMet && result.goalHits[0] == expected.firstCombos &&
        result.firstWaveCombos == expected.firstCombos && result.combos == expected.combos,
        "enemy countermeasure cannot use a later cascade as a guaranteed lower bound");
    goals.items[0].count = uint8_t(expected.firstCombos);
    Check(PHOrbEvaluate(cascade,goals,result) && result.goalsMet,
        "a proved first-removal threshold passes without changing the total score");
    auto trigger = Goals(PHOrbGoalMatch,32,1,3);
    Check(PHOrbEvaluate(cascade,trigger,result) && result.goalsMet,"legacy heart-match goal permits an existing-orb cascade");
    trigger.bonusFirstWave = true;
    Check(PHOrbEvaluate(cascade,trigger,result) && !result.goalsMet,
        "heart match in a later cascade cannot authorize a leader Combo credit");
    trigger = Goals(PHOrbGoalColors,32,1); trigger.bonusFirstWave = true;
    Check(PHOrbEvaluate(cascade,trigger,result) && !result.goalsMet,
        "color-count bonus triggers also require first-removal evidence");
    auto wideColumn = ShapeBoard(6,5,{2,8,14,20,26,12,13});
    trigger = Goals(PHOrbGoalColumn,1,1);
    Check(PHOrbEvaluate(wideColumn,trigger,result) && result.goalsMet,
        "ordinary column goals allow connected horizontal branches");
    trigger.comboFirstWave = true;
    Check(PHOrbEvaluate(wideColumn,trigger,result) && result.goalsMet,
        "scoping only the Combo count to the first removal leaves the ordinary column rule intact");
    trigger.comboFirstWave = false;
    trigger.bonusFirstWave = true;
    Check(PHOrbEvaluate(wideColumn,trigger,result) && !result.goalsMet,
        "a column with a removed side branch cannot prove native column-awakening activation");
    auto exactColumn = ShapeBoard(6,5,{2,8,14,20,26});
    Check(PHOrbEvaluate(exactColumn,trigger,result) && result.goalsMet,
        "one full-height single-column removal proves the stricter bonus trigger");
    PHOrbComboBonusState bonus{}; bonus.valid = true; bonus.count = 1; bonus.attackColors = 8;
    bonus.awakeningColors[4] = 8;
    bonus.effects[0] = PHOrbComboEffect{16,2,PHOrbComboAwakenings,0,1,{}};
    auto t = Goals(PHOrbGoalT,8,1); unsigned sources[3]{};
    Check(PHOrbGuaranteedComboBonuses(&bonus,&t,6,5,sources) == 2 && sources[0] == 2,
        "T awakening bonus requires a matching live attribute provider");
    bonus.awakeningColors[4] = 16;
    Check(!PHOrbGuaranteedComboBonuses(&bonus,&t,6,5,sources),"dark-only T providers do not activate from a light T");
    bonus.effects[0] = PHOrbComboEffect{9,3,PHOrbComboAllLinks,0,5,{}};
    Check(!PHOrbGuaranteedComboBonuses(&bonus,&t,6,5,sources),"all-color connected bonus cannot be satisfied by one selected color");
    t.items[t.count++] = PHOrbGoal{PHOrbGoalT,1,1,0};
    Check(PHOrbGuaranteedComboBonuses(&bonus,&t,6,5,sources) == 3,"each selected color's length is guaranteed by its own T");
    bonus.effects[0] = PHOrbComboEffect{1,4,PHOrbComboGroups,1,2,{3,3,255,255,255}};
    t = Goals(PHOrbGoalT,8,1); t.items[t.count++] = PHOrbGoal{PHOrbGoalMatch,8,1,3};
    Check(!PHOrbGuaranteedComboBonuses(&bonus,&t,6,5,sources),"one group meeting two overlapping goals is not two light combos");
    t.items[0].count = 2;
    Check(PHOrbGuaranteedComboBonuses(&bonus,&t,6,5,sources) == 4,"two distinct light groups satisfy a repeated-color leader condition");
    bonus.effects[0].colors[1] = 128; bonus.effects[0].colors[2] = 3;
    Check(!PHOrbGuaranteedComboBonuses(&bonus,&t,6,5,sources),"any negative native color terminates the group list");
    bonus.effects[0].colors[1] = 6;
    Check(!PHOrbGuaranteedComboBonuses(&bonus,&t,6,5,sources),"unsupported group colors never supply credit");
    bonus.effects[0] = PHOrbComboEffect{63,3,PHOrbComboColors,0,3,{}};
    t = Goals(PHOrbGoalColors,63,5);
    Check(!PHOrbGuaranteedComboBonuses(&bonus,&t,6,5,sources),"missing attack attributes cannot be replaced by clearing inactive colors");
    bonus.attackColors = 31;
    Check(PHOrbGuaranteedComboBonuses(&bonus,&t,6,5,sources) == 3,"five cleared colors guarantee a three-color trigger with all attributes active");
    bonus.effects[0].condition = 127;
    Check(!PHOrbGuaranteedComboBonuses(&bonus,&t,6,5,sources),"unsupported color masks are not narrowed into a supported condition");
    bonus.effects[0] = PHOrbComboEffect{17,3,PHOrbComboAwakenings,2,1,{}};
    bonus.awakeningColors[0] = bonus.awakeningColors[4] = 8;
    t = Goals(PHOrbGoalT,8,1);
    Check(!PHOrbGuaranteedComboBonuses(&bonus,&t,6,5,sources),"a conjunction badge needs every specified awakening trigger");
    t.items[t.count++] = PHOrbGoal{PHOrbGoalFour,8,1,0};
    Check(PHOrbGuaranteedComboBonuses(&bonus,&t,6,5,sources) == 3,"independently guaranteed four and T satisfy the conjunction badge");
    bonus.effects[0] = PHOrbComboEffect{126,2,PHOrbComboAwakening,2,1,{}};
    t = Goals(PHOrbGoalT,8,2);
    Check(PHOrbGuaranteedComboBonuses(&bonus,&t,6,5,sources) == 2,"repeated-awakening bonuses credit only the proved first occurrence");
    unsigned credits[PHOrbMaxComboEffects];
    bonus.count = 3;
    bonus.effects[1] = PHOrbComboEffect{16,0,PHOrbComboAwakenings,2,1,{}};
    bonus.effects[2] = PHOrbComboEffect{0,0,PHOrbComboColumns,2,1,{}};
    Check(PHOrbGuaranteedComboBonusProof(&bonus,&t,6,5,sources,credits) == 2 &&
        credits[0] == 2 && !credits[1] && !credits[2],
        "empty native badge descriptors remain diagnostic evidence without invalidating a supported bonus");
    bonus.count = 6;
    for (unsigned i = 0; i < bonus.count; ++i) bonus.effects[i] = PHOrbComboEffect{126,20,PHOrbComboAwakening,2,1,{}};
    Check(!PHOrbGuaranteedComboBonusProof(&bonus,&t,6,5,sources,credits) &&
        !sources[0] && !sources[1] && !sources[2] &&
        std::all_of(credits,credits + PHOrbMaxComboEffects,[](unsigned value){ return value == 0; }),
        "aggregate overflow clears every diagnostic credit, including earlier valid effects");
    // Board/path captured from the 0.5.47 stop. The badge is explicit synthetic
    // evidence: the old log recorded only its zero aggregate, not its inputs.
    PHOrbBoard recorded{}; recorded.width = 6; recorded.height = 5; recorded.minErase = 3;
    recorded.fixedStart = 9; recorded.spinnerMask = 1; recorded.spinnerColors = 63;
    const uint8_t types[] = {5,0,3,2,3,3,5,5,2,3,3,5,3,5,0,1,5,5,3,4,1,3,4,5,1,5,2,5,5,4};
    std::copy(types,types + 30,recorded.types);
    PHOrbRoute recordedRoute{};
    const uint8_t path[] = {8,2,3,8,13,14,9,16,21,26,25,19,13,18,24,19,20,15,21,22,29,28,27,21,26,27,22,21,15,9,2,8,15};
    recordedRoute.count = sizeof(path); recordedRoute.diagonal = true;
    std::copy(path,path + sizeof(path),recordedRoute.cells);
    PHOrbBoard recordedEnd{};
    auto recordedGoals = Goals(PHOrbGoalT,8,1);
    recordedGoals.items[recordedGoals.count++] = PHOrbGoal{PHOrbGoalFour,32,1,0};
    recordedGoals.items[recordedGoals.count++] = PHOrbGoal{PHOrbGoalCombo,0,7,0};
    recordedGoals.comboFirstWave = recordedGoals.bonusFirstWave = true;
    Check(PHOrbReplay(&recorded,&recordedRoute,recordedRoute.count - 1,&recordedEnd) &&
        PHOrbEvaluate(recordedEnd,recordedGoals,result) && result.goalsMet && result.firstWaveCombos == 7,
        "captured route has first-removal light T, heart four and seven Combos across the spinner phases");
    recordedGoals.items[2].count = 9;
    Check(PHOrbEvaluate(recordedEnd,recordedGoals,result) && !result.goalsMet && result.goalHits[2] == 7,
        "the same recorded route correctly fails when only six bonus Combos are proved");

    goals.items[0].count = 1;
    for (unsigned seed = 1; seed <= 40; ++seed) {
        auto board = Board(6,5,seed);
        board.spinnerMask = (UINT64_C(1) << 0) | (UINT64_C(1) << 29); board.spinnerColors = 63;
        unsigned minimum = PHOrbMaxCells;
        for (unsigned phase = 0; phase < 6; ++phase) {
            auto sample = board; sample.spinnerMask = 0; sample.spinnerColors = 0;
            for (unsigned cell : {0u,29u}) sample.types[cell] = uint8_t((board.types[cell] + phase) % 6);
            minimum = std::min(minimum,EffectOracle(sample).firstCombos);
        }
        Check(PHOrbEvaluate(board,goals,result) && result.firstWaveCombos == minimum && result.goalHits[0] == minimum &&
            result.goalsMet == (minimum >= 1), "first-removal credit uses the independent minimum across all shared spinner phases");
    }
    auto near = ShapeBoard(6,5,{24,25,27});
    for (unsigned cell : {12u,13u,14u}) near.types[cell] = 5;
    TapeExcept(near,{26,27}); near.fixedStart = 27;
    auto options = PHOrbOptionsForQuality(PHOrbSearchQuality::Fast);
    options.steps = 1; options.milliseconds = 1000; options.goals = Goals(PHOrbGoalCombo,0,2);
    options.goals.comboFirstWave = true;
    std::atomic_bool cancel{false}; PHOrbRoute route{}; PHOrbBoard replay{};
    Check(PHOrbSolve(near,options,cancel,route) == PHOrbSolveStatus::Solved && route.goalsMet &&
        PHOrbReplay(&near,&route,route.count - 1,&replay) && EffectOracle(replay).firstCombos >= 2,
        "the solver can complete a first-removal countermeasure through a real adjacent swap");
}
