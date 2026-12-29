// Search-only hints. None of the partial layouts below is an execution witness.
static PHOrbBoard ShapeBoardForCursor() {
    auto board = ColorSpinnerGuidanceBoard();
    for (unsigned i = 0; i < 30; ++i) board.types[i] = uint8_t(1 + (i % 6 + 2 * (i / 6)) % 4);
    for (unsigned i : {0u,1u,8u}) board.types[i] = 0;
    board.types[9] = board.types[3] = board.types[2];
    for (unsigned i : {24u,25u,26u}) board.types[i] = 5;
    board.spinnerMask = Bits(1) << 29;
    board.spinnerColors = 63;
    return board;
}

static void CursorRepairTests() {
    auto board = ShapeBoardForCursor();
    const auto primary = MakeContext(board,Goal(PHOrbGoalColors,33,2));
    auto guided = primary;
    guided.cursorGuidance = guided.colorGuidance = true;
    guided.colorFocus = 0;
    EvaluationCache cache(true);
    cache.nextPass();
    Node far;
    far.cells = BoardCells(board);
    far.path[0] = 9;
    far.path[far.length++] = 3;
    far.score = cache.score(far.cells,guided);
    far.repairDistance = CursorRepairDistance(far,guided);
    const auto original = Evaluate(far.cells,primary);
    Check(!far.score.result.goalsMet && SameEvaluation(far.score.result,original.result) &&
        far.score.repair.holes == (Bits(1) << 2) && far.score.repair.donors == (Bits(1) << 8),
        "the missing red triple uses a fixed hole and donor across all six spinner phases");
    Node near = far;
    near.path[near.length++] = 2;
    std::swap(near.cells[2],near.cells[3]);
    near.repairDistance = CursorRepairDistance(near,guided);
    Check(near.cells == far.cells && near.repairDistance == 0 && far.repairDistance == 1 &&
        SameScore(cache.score(near.cells,guided),far.score) && cache.hits == 1,
        "a same-colour swap needs a fresh cursor distance even with the same cached layout");
    Check(BetterForSearch(near,far,0,false,false,guided) && !BetterForSearch(near,far,0,false,false,primary) &&
        Better(far,near,false,false,{},true) && !Better(near,far,false,false,{},true),
        "only the recovery beam prefers the closer endpoint over the shorter release");
    auto preferred = far;
    ++preferred.score.result.combos;
    Check(BetterForSearch(preferred,near,0,true,false,guided) && !BetterForSearch(near,preferred,0,true,false,guided),
        "an explicit Combo priority wins before cursor proximity");
    auto unsafe = near;
    unsafe.score.result.hazardsSafe = false;
    Check(!BetterForSearch(unsafe,far,0,false,false,guided),"a nearby hole cannot override an unsafe release");
    auto held = far;
    held.length = 1;
    held.path[0] = 8;
    Check(CursorRepairDistance(held,guided) == 1,
        "holding the donor still requires travelling to the hole");
    const auto stationary = MakeColorMovement(guided,Bits(1) << 8);
    const auto pickedUp = MakeColorMovement(guided,0);
    Check(CursorRepairDistance(far,stationary) == PHOrbMaxCells && CursorRepairDistance(held,pickedUp) == 1,
        "only picking up a thorn makes its donor available in the zero-contact graph");
    held.thornContacts = 1;
    Check(CursorRepairDistance(held,pickedUp) == PHOrbMaxCells,
        "a displaced thorn invalidates the initial movement graph");

    auto diagonal = guided;
    diagonal.diagonal = true;
    auto corner = far;
    corner.length = 1;
    corner.path[0] = 15;
    Check(CursorRepairDistance(corner,guided) == 2 && CursorRepairDistance(corner,MakeColorMovement(diagonal,0)) == 1,
        "diagonal dragging shortens the approach to the donor without changing match adjacency");
    for (unsigned cell : {2u,8u,14u,20u,26u}) {
        board.tapeMask |= Bits(1) << cell;
        board.flags[cell] |= PHOrbFlagTape;
    }
    const auto taped = MakeContext(board,guided.goals);
    Check(CursorRepairDistance(far,taped) == PHOrbMaxCells,
        "a taped repair hole cannot attract the cursor");
    far.score.repair = {Bits(1) << 1,Bits(1) << 7};
    Check(CursorRepairDistance(far,taped) == PHOrbMaxCells,
        "a donor and hole on the other side of a tape wall are both unreachable");
    far.score.repair = {Bits(1) << 2,Bits(1) << 29};
    Check(CursorRepairDistance(far,guided) == PHOrbMaxCells,
        "a rotating cell is unavailable even when the captured colour fits");
    far.score.repair = {(Bits(1) << 2) | (Bits(1) << 4),Bits(1) << 8};
    Check(CursorRepairDistance(far,guided) == PHOrbMaxCells,
        "one reachable donor cannot attract the cursor to a two-hole repair");

    auto shape = ShapeBoardForCursor();
    std::swap(shape.types[2],shape.types[8]);
    shape.types[9] = 0;
    auto shapes = MakeContext(shape,Goal(PHOrbGoalFour));
    const auto exact = Evaluate(BoardCells(shape),shapes);
    shapes.cursorGuidance = true;
    const auto repair = Evaluate(BoardCells(shape),shapes);
    Check(SameEvaluation(exact.result,repair.result) && !exact.repair.holes &&
        repair.repair.holes == (Bits(1) << 3) && repair.repair.donors == (Bits(1) << 9),
        "the selected first-wave four keeps its unused fixed donor across spinner phases");
}

static void SettledComboTests() {
    auto board = ColorSpinnerGuidanceBoard(5,4);
    std::fill_n(board.types,20,4);
    board.unmatchableColors = 1u << 4;
    for (unsigned i : {7u,12u,17u}) board.types[i] = 0;
    for (unsigned i : {2u,15u,16u}) board.types[i] = 1;
    for (unsigned i : {0u,1u,9u}) board.types[i] = 2;
    const auto primary = MakeContext(board,Goal(PHOrbGoalCombo,0,3));
    auto guided = primary;
    guided.comboDiversity = true;
    const auto original = Evaluate(BoardCells(board),primary);
    const auto loose = Evaluate(BoardCells(board),guided);
    // Red clears vertically, water drops into a horizontal triple. Wood
    // settles at 5,6,9. Moving only the third wood closer helps the hint.
    std::swap(board.types[8],board.types[9]);
    const auto tight = Evaluate(BoardCells(board),guided);
    Check(SameEvaluation(loose.result,original.result) && loose.potential == original.potential &&
        !original.comboCapacity && loose.result.firstWaveCombos == 1 && loose.result.combos == 2 &&
        !loose.result.goalsMet && loose.comboCapacity == 3 && tight.comboCapacity == 3 &&
        tight.settledCluster > loose.settledCluster,
        "only the settled pair and third donor improve the estimate after two deterministic waves");
    for (bool longerRun : {false,true}) {
        auto effects = ColorSpinnerGuidanceBoard();
        effects.unmatchableColors = 1u << 4;
        if (longerRun) effects.minErase = 4;
        else effects.minMatch = 4;
        std::fill_n(effects.types,30,4);
        for (unsigned i : {0u,1u,8u}) effects.types[i] = 0;
        for (unsigned i : {3u,5u,15u,17u}) effects.types[i] = PHOrbPoison;
        for (unsigned i : {2u,4u,12u,14u}) effects.types[i] = PHOrbMortalPoison;
        for (unsigned i : {6u,10u,23u,29u}) effects.types[i] = PHOrbBomb;
        auto rules = MakeContext(effects,primary.goals);
        rules.comboDiversity = true;
        const auto score = Evaluate(BoardCells(effects),rules);
        Check(!score.comboCapacity && !score.settledCluster && score.result.unmatchedBombs == 4 && !score.result.hazardsSafe,
            "minimum run and group size, unmatchable colours, poison and bombs constrain residual supply");
    }
    auto tooLong = ColorSpinnerGuidanceBoard(5,4);
    tooLong.minErase = 6;
    std::fill_n(tooLong.types,20,0);
    auto impossible = MakeContext(tooLong,primary.goals);
    impossible.comboDiversity = true;
    Check(!Evaluate(BoardCells(tooLong),impossible).comboCapacity,
        "a run longer than either axis has no possible residual group");
    board.spinnerMask = Bits(1) << 8;
    board.spinnerColors = 63;
    auto phases = MakeContext(board,primary.goals);
    phases.comboDiversity = true;
    unsigned capacity = PHOrbMaxCells, cluster = 255;
    for (unsigned p = 0; p < phases.variants; ++p) {
        auto cells = BoardCells(board);
        cells[8] = phases.spinnerStates[p][8];
        const auto variant = EvaluateStatic(cells,phases);
        capacity = std::min(capacity,unsigned(variant.comboCapacity));
        cluster = std::min(cluster,unsigned(variant.settledCluster));
    }
    const auto worst = Evaluate(BoardCells(board),phases);
    Check(phases.variants == 6 && worst.comboCapacity == capacity && worst.settledCluster == cluster,
        "settled inventory and clustering each retain their worst complete shared phase");

    auto six = ColorSpinnerGuidanceBoard();
    six.unmatchableColors = 1u << 4;
    auto rescue = MakeContext(six,Goal(PHOrbGoalCombo,0,2));
    rescue.comboDiversity = true;
    const Bits pair = 3 | (Bits(1) << 29);
    const Bits edges = (Bits(1) << 5) | (Bits(1) << 6) | (Bits(1) << 17) | (Bits(1) << 24);
    Check(SettledCluster(pair | (Bits(1) << 3),4,3,rescue) > SettledCluster(pair | (Bits(1) << 5),4,3,rescue) &&
        !SettledCluster(edges,4,3,rescue),"a larger inventory rewards a nearby third orb without wrapping at a row edge");
    Node merged, split;
    merged.cells.fill(4); split.cells.fill(4);
    std::fill_n(merged.cells.begin(),6,0);
    for (unsigned i : {0u,1u,4u,6u,10u,11u}) split.cells[i] = 0;
    merged.score = Evaluate(merged.cells,rescue); split.score = Evaluate(split.cells,rescue);
    Check(merged.score.comboCapacity == 1 && split.score.comboCapacity == 2 &&
        BetterForSearch(split,merged,PHOrbMaxGoals,false,false,rescue) && Better(merged,split,false,false,{},true),
        "the rescue can explore two remaining triples while release still prefers an actual Combo");
    split.score.result.hazardsSafe = false;
    Check(!BetterForSearch(split,merged,PHOrbMaxGoals,false,false,rescue),
        "a larger residual estimate cannot outrank hazard safety");
}

static void RecoveryWorkerTests() {
    for (bool colors : {false,true}) {
        auto board = ColorSpinnerGuidanceBoard();
        board.unmatchableColors = 1u << 4;
        std::fill_n(board.types,30,4);
        board.tapeMask = 63;
        for (unsigned i = 0; i < 6; ++i) {
            board.flags[i] = PHOrbFlagTape;
            board.types[i] = colors ? uint8_t(i % 2 ? 4 : 1) : 0;
        }
        if (colors) for (unsigned i : {7u,9u,10u,14u}) board.types[i] = 0;
        auto options = PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
        options.steps = 12; options.beam = 32; options.milliseconds = 2500;
        options.goals = colors ? Goal(PHOrbGoalColors,3,2) : Goal(PHOrbGoalCombo,0,2);
        std::atomic_bool cancel{false}; PHOrbRoute serial{}, parallel{};
        options.threads = 1;
        const auto status = PHOrbSolve(board,options,cancel,serial);
        options.threads = 2;
        const auto other = PHOrbSolve(board,options,cancel,parallel);
        Check(status == PHOrbSolveStatus::GoalsUnmet && status == other && !serial.deadlineReached &&
            !parallel.deadlineReached && serial.count > 1 && serial.count == parallel.count &&
            serial.backtracks && serial.evaluated == parallel.evaluated && parallel.beamExpansion.parallelLayers &&
            std::equal(serial.cells,serial.cells + serial.count,parallel.cells) &&
            (colors ? serial.searchPasses == 2 + serial.backtracks : serial.comboDiversityPasses == 1),
            "serial and worker expansion retain the same legal partial route through recovery and revisits");
        if (!colors) {
            options.goals.comboFirstWave = true;
            Check(PHOrbSolve(board,options,cancel,parallel) == PHOrbSolveStatus::GoalsUnmet &&
                !parallel.comboDiversityPasses,"first-wave Combo never uses settled total-Combo guidance");
        }
    }
}
