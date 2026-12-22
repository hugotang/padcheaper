// Recorded source: fixtures/four-player-combo-20261204.json. A search miss is
// not an input failure, and an inventory ceiling alone is not a route proof.
static void FourComboSolverTests() {
    PHOrbBoard board{}; board.width=6; board.height=5; board.minErase=3;
    const uint8_t cells[]={0,3,5,1,3,3, 2,5,1,5,3,0, 2,5,3,2,1,1,
        0,4,5,5,0,5, 5,5,2,4,2,3};
    std::copy_n(cells,30,board.types);
    auto options=PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
    options.goals=Goals(PHOrbGoalCombo,0,8);
    std::atomic_bool cancel{false}; PHOrbRoute route{};
    const auto started=std::chrono::steady_clock::now();
    const auto status=PHOrbSolve(board,options,cancel,route);
    const auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now()-started).count();
    Check(status==PHOrbSolveStatus::Solved || status==PHOrbSolveStatus::GoalsUnmet,
        "recorded 4P Combo search produces a bounded solved route or an explicit goal miss");
    Check(route.backtracks<=options.backtrackLimit && route.count<=options.steps+1,
        "4P Combo backtracking retains the existing step and pass limits");
    Check(status==PHOrbSolveStatus::Solved || route.deadlineReached || route.backtracks>0,
        "an unsuccessful full-depth Combo search uses discarded frontiers while time remains");
    PHOrbBoard replay{};
    Check(route.count>1 && PHOrbReplay(&board,&route,route.count-1,&replay),
        "the recorded-board candidate replays through legal adjacent swaps");
    const auto independent=Oracle(replay);
    Check(independent.first==route.combos && (status!=PHOrbSolveStatus::Solved || independent.first>=8),
        "only independently replayed eight Combo can be labelled a solved route");
    Check(status==PHOrbSolveStatus::Solved || (route.comboDiversityPasses == 1 &&
        route.comboDiversityCandidates > 0 && route.comboDiversityRounds > 0),
        "the recorded Combo miss evaluates and selects candidates in its separate diversity search");
    Check(route.deadlineReached || independent.first>=7,
        "the completed bounded revisit improves the recorded six-Combo miss to at least seven");
    std::printf("Recorded 4P 8C: status=%s combos=%u oracle=%u steps=%u backtracks=%u elapsed=%lld ms deadline=%u path=",
        status==PHOrbSolveStatus::Solved ? "solved" : "goals-unmet",
        (unsigned)route.combos,(unsigned)independent.first,(unsigned)(route.count-1),
        (unsigned)route.backtracks,(long long)elapsed,(unsigned)route.deadlineReached);
    for (unsigned index=0;index<route.count;++index)
        std::printf("%s%u",index ? "," : "",(unsigned)route.cells[index]);
    std::printf("\n");
    cancel=true;
    Check(PHOrbSolve(board,options,cancel,route)==PHOrbSolveStatus::Cancelled,
        "cancellation is honored before a competitive Combo search starts");
}

// Choose one marked run from each separate group, independent of the
// production layout generator. Overlap and edge contact merge two groups.
static void FourFirstWaveGeometryTests() {
    std::vector<uint32_t> triples, borders;
    for (unsigned start = 0; start < 30; ++start) for (unsigned step : {1u, 6u}) {
        if (step == 1 ? start % 6 > 3 : start / 6 > 2) continue;
        uint32_t triple = 0, border = 0;
        for (unsigned i = start; i <= start + 2 * step; i += step) {
            triple |= 1u << i;
            for (unsigned j = 0; j < 30; ++j) {
                const int distance = std::abs(int(i % 6) - int(j % 6)) + std::abs(int(i / 6) - int(j / 6));
                if (distance <= 1) border |= 1u << j;
            }
        }
        triples.push_back(triple);
        borders.push_back(border);
    }
    std::set<uint32_t> five;
    unsigned highest = 0;
    const auto enumerate = [&](auto &self, size_t begin, uint32_t used, uint32_t blocked, unsigned groups) -> void {
        highest = std::max(highest, groups);
        if (groups == 5) five.insert(used);
        for (size_t i = begin; i < triples.size(); ++i)
            if (!(triples[i] & blocked)) self(self, i + 1, used | triples[i], blocked | borders[i], groups + 1);
    };
    enumerate(enumerate, 0, 0, 0, 0);
    Check(triples.size() == 38 && highest == 5 && five.size() == 2 && (*five.begin() ^ *five.rbegin()) == (1u << 30) - 1,
        "only the two complementary 6x5 layouts can separate five same-colour triples");
    for (uint32_t layout : five) {
        auto board = Board(6,5,1);
        for (unsigned i = 0; i < 30; ++i) board.types[i] = (layout & (1u << i)) ? 0 : 1 + (i % 6 + i / 6) % 2;
        unsigned extras = 0;
        for (unsigned i = 0; i < 30; ++i) if (board.types[i]) {
            auto extra = board;
            extra.types[i] = 0;
            if (Oracle(extra, true).first == 5) {
                Check(i / 6 == 0 || i / 6 == 4, "only end rows can hold excess same-colour orbs");
                ++extras;
            }
        }
        Check(extras == 4, "a twentieth orb necessarily connects two of the original five groups");
    }
    const unsigned balanced[6]={15,15}, eighteen[6]={18,12}, nineteen[6]={19,11}, twenty[6]={20,10};
    Check(PHOrbSixByFiveFirstWaveUpper(balanced)==10 && PHOrbSixByFiveFirstWaveUpper(eighteen)==8 &&
        PHOrbSixByFiveFirstWaveUpper(nineteen)==8 && PHOrbSixByFiveFirstWaveUpper(twenty)==7,
        "two partially occupied end rows or losing one group limit the other colour's Combo contribution");
    auto board = Board(6,5,1);
    Check(PHOrbStandardSixByFive(board) && !PHOrbStandardSixByFive(Board(7,6,1)), "geometry requires the 6x5 board");
    for (unsigned flag : {PHOrbFlagThorn, PHOrbFlagNail, PHOrbFlagCombo}) {
        board.flags[0] = flag;
        Check(!PHOrbStandardSixByFive(board), "special orbs retain ordinary search and inventory rules");
    }
    board.flags[0] = 0;
    board.minErase = 4;
    Check(!PHOrbStandardSixByFive(board), "a larger erase minimum needs its own geometry");
    board.minErase = 3;
    board.spinnerMask = 1;
    Check(!PHOrbStandardSixByFive(board), "spinner phases cannot share the five-group assumption");
}

// 0.5.102, CI #309. Preserve the two post-skill inventories, native attack
// providers and original tier budgets. The independent witnesses are never
// passed to the search.
static void FourFiveGroupSolverTests() {
    std::atomic_bool cancel{false};
    for (bool wood : {true, false}) {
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
        if (wood) options.goals = Goals(PHOrbGoalMatch, 30, 1, 3);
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
        const uint8_t woodPath[] = {0,7,1,2,3,10,4,9,14,7,13,14,21,28,23,29,28,27,26,25,20,15,10,9,14,21,15,16,11};
        const uint8_t firePath[] = {11,17,23,28,27,26,19,14,8,3,9,2,7,6,12,13,8,15,14,9,16,22,15,9,2,7};
        PHOrbRoute witness{};
        witness.diagonal = true;
        witness.count = uint8_t(wood ? std::size(woodPath) : std::size(firePath));
        std::copy_n(wood ? woodPath : firePath, witness.count, witness.cells);
        const auto verified = [&](const PHOrbRoute &route) {
            PHOrbBoard replay{};
            PHOrbEvaluation evaluation{};
            uint32_t damage = 0;
            uint8_t contacts = 0;
            return route.count >= 2 && route.count <= 49 && PHOrbReplay(&board, &route, route.count-1, &replay) &&
                Oracle(replay, true).first == 8 && PHOrbEvaluateRoute(board, route, options, evaluation, damage, contacts) &&
                evaluation.firstWaveCombos == 8 && evaluation.goalsMet && evaluation.hazardsSafe &&
                evaluation.attackBaselineKnown && !damage && !contacts;
        };
        Check(verified(witness), "the recorded first-wave eight-Combo witness meets the original leader and attack goals");
        PHOrbRoute route{};
        const auto status = PHOrbSolve(board, options, cancel, route);
        const auto &guide = route.fiveGroupGuide;
        std::printf("4P five groups: color=%s budget=%u elapsed=%u passes=%u candidates=%u improved=%u first=%u steps=%u\n",
            wood ? "wood" : "fire", options.milliseconds, route.elapsedMS, unsigned(guide.passes), guide.candidates,
            unsigned(guide.improved), unsigned(route.firstWaveCombos), route.count ? unsigned(route.count-1) : 0u);
        Check(status == PHOrbSolveStatus::Solved && verified(route) && route.firstWaveCombos == 8 &&
            guide.targetCombos == 8 && guide.passes <= 8 && (!guide.improved || (guide.passes && guide.candidates)),
            "4P independently finds eight first-wave groups before relaxing the recorded tier");
        if (!wood) continue;
        auto restricted = board;
        restricted.fixedStart = 7;
        restricted.tapeMask = ((UINT64_C(1) << 30) - 1) & ~(UINT64_C(3) << 6);
        for (unsigned i=0; i<30; ++i) if (restricted.tapeMask & (1u << i)) restricted.flags[i] |= PHOrbFlagTape;
        Check(PHOrbSolve(restricted,options,cancel,route)==PHOrbSolveStatus::GoalsUnmet && route.count==2 &&
            route.cells[0]==6 && route.cells[1]==7 && route.fiveGroupGuide.targetCombos==8 && !route.fiveGroupGuide.improved,
            "the eight-Combo witness cannot override a fixed start or a taped target");
        auto shortMove = options;
        shortMove.steps = 1;
        Check(PHOrbSolve(restricted,shortMove,cancel,route)==PHOrbSolveStatus::GoalsUnmet && !route.fiveGroupGuide.targetCombos,
            "a short gesture cannot reserve time for the five-group beam");
        options.goals.items[1].count = 9;
        auto shortage = PHOrbInspectInventory(board, options);
        Check(shortage.kind == PHOrbInventoryKind::GoalCapacity && shortage.available == 8,
            "eighteen wood orbs cannot supply six separate triples for a nine-Combo first wave");
        options.goals.comboFirstWave = false;
        Check(PHOrbInspectInventory(board, options).kind == PHOrbInventoryKind::None,
            "the first-wave ceiling does not reject a cascade-counted Combo goal");
    }

    auto board = Board(6,5,1);
    const uint8_t light[] = {3,3,3,1,3,3, 3,3,0,4,3,3, 3,3,5,4,3,3, 3,3,2,3,3,3, 3,3,2,2,3,3};
    std::copy_n(light,30,board.types);
    PHOrbSolveOptions options{};
    options.goals = Goals(PHOrbGoalCombo,0,6);
    options.goals.comboFirstWave = options.activity.preferFirstWaveCombos = true;
    PHOrbRoute route{};
    const auto issue = PHOrbInspectInventory(board,options);
    Check(issue.kind == PHOrbInventoryKind::GoalCapacity && issue.available == 5 &&
        PHOrbSolve(board,options,cancel,route) == PHOrbSolveStatus::InsufficientOrbs && !route.count && !route.evaluated,
        "recorded 22-light board goes directly to shortage handling before any expansion");
    options.goals = {};
    options.goals.minimumFirstWaveCombos = 6;
    Check(PHOrbInspectInventory(board,options).kind == PHOrbInventoryKind::FirstWaveComboCapacity,
        "a separate first-wave minimum uses the same 4P ceiling");
    options.activity.preferFirstWaveCombos = false;
    Check(PHOrbInspectInventory(board,options).kind == PHOrbInventoryKind::None,
        "a caller outside the 4P automatic objective retains its existing inventory policy");
}
