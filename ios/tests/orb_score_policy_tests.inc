// Private contracts shared by ordinary, timed and multi-take search.
static void SquareHintPolicyTests() {
    const auto board = PartialSquare(); const auto cells = BoardCells(board);
    const auto primary = MakeContext(board,Goal(PHOrbGoalSquare));
    const auto expected = Evaluate(cells,primary);
    EvaluationCache cache(true); cache.nextPass();
    Check(SameScore(cache.score(cells,primary),expected), "square cache begins with canonical guidance");
    for (unsigned variant = 0; variant < 2; ++variant) {
        auto policy = Alternate(primary,variant);
        policy.squareUniqueSupply = variant == 0;
        policy.shapeHoleWeight = variant == 0 ? 4 : 8;
        policy.shapeDistanceWeight = variant == 0 ? 2 : 1;
        policy.borderRepairWeight = variant == 0 ? 1 : 0;
        const auto actual = Evaluate(cells,policy);
        Check(!actual.result.goalsMet && SameEvaluation(actual.result,expected.result),
            "square donor and filled-template guidance preserve every exact evaluation field");
        cache.nextPass();
        Check(SameScore(cache.score(cells,policy),actual) && cache.calls == variant+2,
            "square policy changes invalidate earlier cached guidance");
        Check(SameScore(cache.score(cells,policy),actual) && cache.hits == variant+1,
            "repeated square layouts reuse only their current policy");
    }
}

static void RouteOrderTests() {
    Node shortRoute, moreErased;
    shortRoute.length = 8;
    shortRoute.score.result.goalsMet = shortRoute.score.result.hazardsSafe = true;
    shortRoute.score.result.combos = 6; shortRoute.score.result.erased = 18;
    moreErased = shortRoute; moreErased.length = 16; moreErased.score.result.erased = 22;
    Check(Better(shortRoute,moreErased,false,false,{},true) &&
        !Better(moreErased,shortRoute,false,false,{},true) && Better(moreErased,shortRoute,false,false,{}),
        "returned ordinary routes prefer fewer moves at equal Combo; beam guidance retains erased-orb preference");
    auto equalLength = moreErased; equalLength.length = shortRoute.length;
    Check(Better(equalLength,shortRoute,false,false,{},true),
        "erased orbs break ties between equal-length, equal-Combo routes");
    auto higherCombo = moreErased; higherCombo.score.result.combos = 7;
    Check(Better(higherCombo,shortRoute,false,false,{},true), "shorter gestures cannot displace a higher Combo");
    auto bad = shortRoute; bad.score.result.hazardsSafe = false;
    Check(!Better(bad,moreErased,false,false,{},true), "shorter gestures cannot displace release safety");
    bad = shortRoute; bad.score.result.goalsMet = false;
    Check(!Better(bad,moreErased,false,false,{},true), "shorter gestures cannot displace required goals");
    bad = shortRoute; bad.thornDamage = 1;
    for (bool comboPriority : {false,true})
        Check(!Better(bad,moreErased,comboPriority,false,{},true),
            "equal-Combo shorter gestures cannot displace the lower thorn-damage route");
    bad = shortRoute; bad.score.result.poisonErased = 3; bad.score.result.heartFours = 1;
    Check(!Better(bad,moreErased,false,true,{},true),
        "even opted-in poison stays ahead of gesture length in final ranking");
    PHOrbActivityObjective activity; activity.firstWaveOnly = true;
    Check(Better(moreErased,shortRoute,false,false,activity,true),
        "activity profiles keep their existing ranking instead of inheriting ordinary route preferences");
    activity.stepCost = 2;
    Check(Better(shortRoute,moreErased,false,false,activity,true), "activity profiles retain their explicit step cost");

    // Four reds permit at most one Combo; only three currently form a run.
    // A longer route might clear the fourth, but cannot outrank one move.
    PHOrbBoard board{}; board.width = 5; board.height = 4; board.unmatchableColors = 2;
    for (unsigned i = 0; i < 20; ++i) { board.types[i] = 1; board.tokens[i] = i + 1; }
    for (unsigned i : {0u,1u,2u,18u}) board.types[i] = 0;
    auto options = PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
    options.goals = Goal(PHOrbGoalCombo,0,1);
    std::atomic_bool cancel{false}; PHOrbRoute route{};
    const auto status = PHOrbSolve(board,options,cancel,route);
    PHOrbEvaluation checked{}; uint32_t damage = 0; uint8_t contacts = 0;
    Check(status == PHOrbSolveStatus::Solved && route.count == 2 && route.combos == 1 && route.erased == 3 &&
        route.exploredDepth == 1 && !route.deadlineReached &&
        PHOrbEvaluateRoute(board,route,options,checked,damage,contacts) && checked.goalsMet && checked.hazardsSafe,
        "Combo upper bound stops deeper ordinary search once the best one-move route wins before erased count");
    board.spinnerMask = Bits(1) << 19; board.spinnerColors = 3;
    Check(PHOrbSolve(board,options,cancel,route) == PHOrbSolveStatus::Solved && route.count == 2 &&
        route.combos == 1 && route.exploredDepth == 1 && !route.deadlineReached &&
        PHOrbEvaluateRoute(board,route,options,checked,damage,contacts) && checked.goalsMet && checked.hazardsSafe,
        "a spinner cannot force extra layers after the ordinary one-move route reaches the all-phase Combo bound");
    std::fill_n(board.types,20,2); board.unmatchableColors = 4;
    board.types[0] = board.types[1] = board.types[19] = 0; board.types[5] = board.types[6] = 1;
    Check(InspectInventory(BoardCells(board),MakeContext(board,options.goals)).comboUpper == 1,
        "the bound minimizes total capacity per phase, not the capacities of individual colors independently");
}

static void MultiFishingCacheTests() {
    auto board = ShapeFixture(PHOrbGoalL);
    board.spinnerMask = (Bits(1) << 22) | (Bits(1) << 23); board.spinnerColors = 30;
    auto goals = Goal(PHOrbGoalL); goals.items[goals.count++] = {PHOrbGoalFour,32,1,0};
    auto context = MakeContext(board,goals,true,false,false,{},22);
    const auto originalPhases = context.spinnerStates;
    const auto cells = BoardCells(board);
    const unsigned size = board.width * board.height;
    PHOrbSolveOptions options; options.fishCell = 22;
    MultiFishingScoring scoring(board,options);
    PHOrbAssistFishingPlan plan; plan.goals = goals; plan.take[1] = plan.leave[2] = 1;
    scoring.select(plan.goals);
    const auto score = [&](const Cells &layout) { return scoring.score(layout); };
    const auto direct = MultiFishingScore(cells,context,22,board.spinnerColors);
    auto incomplete = score(cells); incomplete.result.goalsMet = false;
    auto otherDonor = plan; otherDonor.leave[2] = 0; otherDonor.leave[3] = 1;
    scoring.select(otherDonor.goals);
    Check(direct.result.goalsMet && !incomplete.result.goalsMet && SameScore(score(cells),direct) &&
        scoring.calls() == 1 && scoring.hits() == 1,
        "different donor plans reuse the exact same score without inheriting an incomplete exchange gate");
    Check(scoring.select(goals).spinnerStates == originalPhases, "multi-take evaluation restores the independent selected-spinner phases");
    // Equal colors preserve the evaluation, regardless of a different path or
    // pending donor/take counts. These remain in search nodes, not the cache.
    auto identical = cells; std::swap(identical[0],identical[6]);
    Check(identical == cells && SameScore(score(identical),direct) && scoring.calls() == 1,
        "equal-color swaps reuse the ungated layout score");
    // Find a different board in the same direct-mapped bucket. A collision
    // must compare cells; a hash-only lookup would incorrectly reuse direct.
    const auto bucket = [&](const Cells &layout) {
        uint64_t hash = UINT64_C(14695981039346656037);
        for (unsigned i = 0; i < size; ++i) { hash ^= layout[i]; hash *= UINT64_C(1099511628211); }
        return hash & 4095;
    };
    Cells collision{}; bool collided = false;
    for (unsigned n = 0; n < 46656 && !collided; ++n) {
        collision = cells; unsigned digits = n;
        for (unsigned i = 0; i < 6; ++i) { collision[i] = uint8_t(digits % 6); digits /= 6; }
        collided = collision != cells && bucket(collision) == bucket(cells);
    }
    Check(collided, "cache collision fixture has a different valid layout in the same bucket");
    if (collided) {
        const unsigned before = scoring.calls();
        Check(SameScore(score(collision),MultiFishingScore(collision,context,22,board.spinnerColors)) &&
            SameScore(score(cells),direct) && scoring.calls() == before + 2,
            "colliding layouts evict and recompute rather than sharing a score");
    }
    auto differentGoals = Goal(PHOrbGoalSquare);
    context = MakeContext(board,differentGoals,true,false,false,{},22); scoring.select(differentGoals);
    const unsigned before = scoring.calls();
    const auto other = score(cells);
    Check(!other.result.goalsMet && SameScore(other,MultiFishingScore(cells,context,22,board.spinnerColors)) &&
        scoring.calls() == before + 1,"different goals cannot borrow a score for the identical layout");
    auto firstWave = goals; firstWave.comboFirstWave = true; scoring.select(firstWave); score(cells);
    firstWave.bonusFirstWave = true; scoring.select(firstWave); score(cells);
    auto firstHearts = goals; firstHearts.firstWaveHearts = true; scoring.select(firstHearts); score(cells);
    scoring.select(goals);
    Check(SameScore(score(cells),direct) && scoring.calls() == before + 4,
        "all three phase flags isolate cached goals and revisiting the original entry hits");
    auto alternate = options; alternate.fishCell = 23; alternate.allowPoisonWithHeartFour = true;
    MultiFishingScoring separate(board,alternate); separate.select(goals);
    auto otherContext = MakeContext(board,goals,true,true,false,{},23);
    Check(SameScore(separate.score(cells),MultiFishingScore(cells,otherContext,23,board.spinnerColors)) &&
        separate.calls() == 1 && !separate.hits(),"a different call with another source and hazard policy cannot borrow any score");

    // Synthetic incomplete candidates. Two board cells identify generation
    // order without affecting Better() or this shape context's layout key.
    AssistFishingScratch scratch(8,32);
    const auto append = [&](unsigned progress, unsigned entries, unsigned end, unsigned layout) {
        const size_t index = scratch.next.size();
        AssistFishingNode node;
        node.drag.cells[0] = uint8_t(index % 6);
        node.drag.cells[1] = uint8_t(index / 6);
        node.drag.length = 2;
        node.drag.path[0] = 16;
        node.drag.path[1] = uint8_t(end);
        node.drag.score.progress = progress;
        node.drag.score.layouts[0] = uint16_t(layout);
        node.entries = uint8_t(entries);
        scratch.next.push_back(node);
    };
    const auto selected = [&](unsigned limit, bool diverse) {
        SelectAssistFishingBeam(scratch,limit,22,options,context,diverse);
        std::vector<unsigned> indices;
        for (const auto &node : scratch.beam) indices.push_back(node.drag.cells[0] + 6u * node.drag.cells[1]);
        return indices;
    };
    for (unsigned i = 0; i < 32; ++i) append(1,1,21,0);
    Check(selected(8,false) == std::vector<unsigned>{0,1,2,3,4,5,6,7},
        "equal multi-take scores and paths retain generation order in the elite and exchange lane");

    scratch.next.clear();
    append(10,PHOrbAssistFishingMaxExchanges,22,0); // Last lane, still entering the source.
    append(50,1,21,0);
    append(50,1,21,0);
    append(40,1,22,0);
    append(40,0,21,0);
    append(30,1,21,0); // Same lane and layout as the two best candidates.
    append(35,1,22,1);
    append(20,1,21,1);
    append(30,0,21,1);
    append(25,1,21,2);
    Check(selected(8,true) == std::vector<unsigned>{1,2,4,3,8,9,6,0},
        "diverse multi-take lanes skip elite layouts while distinguishing entry from exit and completed take counts");
    Check(selected(9,false) == std::vector<unsigned>{1,2,4,3,8,5,6,0,9},
        "ordinary multi-take selection visits nonempty exchange lanes in ascending round-robin order");
    Check(selected(3,true) == std::vector<unsigned>{1,2,4} &&
        selected(10,true) == std::vector<unsigned>{1,2,4,3,6,5,8,9,7,0},
        "small and unpruned multi-take layers use stable score order without allocating diversity slots");
    scratch.next[6].drag.score.layouts[0] = 0;
    scratch.next[7].drag.score.layouts[0] = 0;
    Check(selected(8,true) == std::vector<unsigned>{1,2,4,3,8,9,0,6},
        "reused layout and selection storage admits the best skipped duplicate after all unique lanes are exhausted");
}

static void FourTakeGuideTests() {
    auto board = ShapeFixture(PHOrbGoalT);
    for (unsigned cell = 24; cell <= 27; ++cell) board.types[cell] = 2;
    board.spinnerMask = (Bits(1) << 28) | (Bits(1) << 16); board.spinnerColors = 63;
    PHOrbSolveOptions options; options.fishCell = 28; options.diagonal = true;
    options.goals = Goal(PHOrbGoalT); options.goals.items[options.goals.count++] = {PHOrbGoalFour,32,1,0};
    Inventory fixed{};
    for (unsigned cell = 0; cell < 30; ++cell) if (!(board.spinnerMask & (Bits(1) << cell))) ++fixed[board.types[cell]];
    const auto four = FourTakeGoal(board,options,fixed);
    Check(four == 1,"a zero-fixed four-color and independent neutral phase enable the guide");
    if (four != 1) return;
    auto context = MakeContext(board,options.goals,true,false,true,{},28);
    FourTakeGuide guide(context,four,28);
    AssistFishingNode aligned; aligned.drag.cells = BoardCells(board); aligned.drag.path[0] = 23;
    aligned.takeLeft[5] = 1; aligned.entries = 3;
    for (unsigned cell = 24; cell < 27; ++cell) aligned.drag.cells[cell] = 5;
    auto scattered = aligned;
    std::swap(scattered.drag.cells[24],scattered.drag.cells[6]); std::swap(scattered.drag.cells[26],scattered.drag.cells[17]);
    auto distant = aligned; distant.drag.path[0] = 0;
    Check(!guide.rank(scattered,context) && !guide.rank(distant,context) && !guide.rank(aligned,context) &&
        aligned.drag.score.progress > scattered.drag.score.progress && aligned.drag.score.progress > distant.drag.score.progress &&
        !aligned.drag.score.result.goalHits[four] && !aligned.drag.score.result.goalsMet,
        "three aligned fixed orbs and a nearby return matter for ranking, never as a promised fourth orb");
    auto finished = aligned; finished.drag.cells[27] = 5; finished.takeLeft[5] = 0; finished.entries = 4;
    const auto exact = MultiFishingScore(finished.drag.cells,context,28,board.spinnerColors);
    Check(guide.rank(finished,context) && !exact.result.goalHits[four] && !exact.result.goalsMet,
        "a T and heart Four in the neutral phase still fail when another release phase joins a fifth heart");
    fixed[5] = 1;
    Check(FourTakeGoal(board,options,fixed) == PHOrbMaxGoals,"existing fixed supply preserves the baseline search");
    fixed[5] = 0; board.flags[4] |= PHOrbFlagThorn; board.thornDamage[4] = 4;
    Check(FourTakeGoal(board,options,fixed) == PHOrbMaxGoals,"a damaging board never uses the four-take guide");
}
