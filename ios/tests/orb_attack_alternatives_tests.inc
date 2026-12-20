static void AttackRowPolicyTests() {
    auto roster=AttackRosterFixture(); roster.members[0].attribute[1]=100;
    roster.rowBonus[0]=.9;
    PHOrbAttackMatches mixed{}; mixed.combos=2; mixed.colors=3;
    mixed.groups[0][0]=mixed.groups[1][0]=1; mixed.rows[0]=1;
    Check(std::abs(PHOrbAttackBaseline(roster,mixed)-2625)<1e-8,
        "a team row boosts every matching attack attribute, without boosting other attributes");
    auto invalid=roster; invalid.rowBonus[0]=NAN;
    Check(!PHOrbAttackRosterValid(invalid),"an unknown row coefficient disables optional output ranking");
    for (unsigned layout=0;layout<3;++layout) {
        auto board=ShapeFixture(PHOrbGoalL);
        for (unsigned i=0;i<30;++i) board.types[i]=uint8_t(1+(i%6+2*(i/6))%4);
        for (unsigned i=0;i<6;++i) board.types[i]=0;
        if (!layout) { board.types[6]=board.types[12]=0; } // A row with a marked vertical branch.
        if (layout==1) for (unsigned i=6;i<12;++i) board.types[i]=0; // Adjacent rows are one group.
        if (layout==2) for (unsigned i=12;i<18;++i) board.types[i]=0; // Separated rows are two groups.
        PHOrbAttackObjective attack{}; attack.roster=AttackRosterFixture();
        attack.roster.members[1]={}; attack.roster.colors=1;
        const auto plain=Evaluate(BoardCells(board),MakeContext(board,{},false,false,false,{},-1,0,{}, {},attack)).result;
        attack.roster.rowBonus[0]=.9;
        const auto rows=Evaluate(BoardCells(board),MakeContext(board,{},false,false,false,{},-1,0,{}, {},attack)).result;
        const double expected=plain.attackBaseline*(1+.9*(layout==2 ? 2 : 1));
        Check(plain.attackBaseline>0 && std::abs(rows.attackBaseline-expected)<1e-8,
            "row triggers count removed connected groups, including branches, not horizontal lines");
    }
}

static void AttackAlternativePolicyTests() {
    auto board=ShapeFixture(PHOrbGoalL);
    auto goals=Goal(PHOrbGoalExact,63); goals.items[0].length=5;
    goals.items[goals.count++]={PHOrbGoalMatch,32,1,3}; goals.firstWaveHearts=true;
    auto context=MakeContext(board,goals);
    AttackAlternative target;
    for (unsigned kind:{unsigned(PHOrbGoalL),unsigned(PHOrbGoalT),unsigned(PHOrbGoalCross)})
        Check(AttackAlternativeGoals(context,{uint8_t(kind),1,1,0},target) && target.focus==0 &&
            target.goals.count==2 && target.goals.items[1].colors==32 && target.goals.firstWaveHearts,
            "exact five may explore L/T/cross while preserving the required first-wave heart clause");
    Check(AttackAlternativeGoals(context,{PHOrbGoalSquare,1,1,0},target) && target.goals.count==3 &&
        target.goals.items[0].kind==PHOrbGoalExact && target.goals.items[0].length==5,
        "a nine-square never substitutes for an exact-five condition");
    context.goals.items[0]={PHOrbGoalMatch,31,1,8};
    Check(AttackAlternativeGoals(context,{PHOrbGoalSquare,1,1,0},target) && target.focus==0 && target.goals.count==2,
        "a nine-square is a sufficient refinement of one eight-plus group");
    Check(AttackAlternativeGoals(context,{PHOrbGoalRow,1,1,0},target) && target.goals.count==3 &&
        target.goals.items[0].length==8,"a six-wide row must retain the original eight-plus condition");
    Check(AttackAlternativeGoals(context,{PHOrbGoalMatch,1,1,12},target) && target.focus==0 && target.goals.bonusFirstWave,
        "a twelve-link direction retains an eight-plus requirement and guides toward first-removal output");
    context.goals=Goal(PHOrbGoalCombo,0,8);
    Check(AttackAlternativeGoals(context,{PHOrbGoalCombo,0,7,0},target) && target.goals.comboFirstWave &&
        target.goals.items[0].count==8,"first-wave Combo guidance cannot lower an existing eight-Combo requirement");
    context.goals=goals;
    for (unsigned i=2;i<PHOrbMaxGoals;++i) context.goals.items[i]={PHOrbGoalMatch,uint8_t(1u<<(i-2)),1,3};
    context.goals.count=PHOrbMaxGoals;
    Check(AttackAlternativeGoals(context,{PHOrbGoalT,1,1,0},target) && target.goals.count==PHOrbMaxGoals,
        "a full six-goal set can refine a sufficient exact-five clause");
    context.goals.items[0]={PHOrbGoalExact,32,1,5};
    Check(!AttackAlternativeGoals(context,{PHOrbGoalT,16,1,0},target),
        "a full goal set cannot discard a condition to add an unrelated shape");
    context.goals=goals; context.goals.items[0].count=2;
    Check(AttackAlternativeGoals(context,{PHOrbGoalT,1,1,0},target) && target.goals.count==3 && target.goals.items[0].count==2,
        "one optional shape cannot replace a two-group hard requirement");

    PHOrbSolveOptions options; options.goals=goals; options.attack.roster=AttackRosterFixture();
    options.attack.roster.members[0].tee=8;
    context=MakeContext(board,goals,true,false,false,{},-1,0,{}, {},options.attack);
    Node retained; retained.cells=BoardCells(board); retained.score=Evaluate(retained.cells,context);
    std::atomic_bool cancel{false};
    auto choices=AttackAlternatives(board,context,retained,cancel,Clock::now()+std::chrono::seconds(5));
    Check(AttackAlternativesEligible(context,options) && choices.size()==1 &&
        choices[0].goals.items[choices[0].focus].kind==PHOrbGoalT,
        "a feasible exact-five board explores the effective holder's missing T without hard-coding a team");
    auto scarce=board; scarce.types[12]=1; retained.cells=BoardCells(scarce);
    Check(AttackAlternatives(scarce,context,retained,cancel,Clock::now()+std::chrono::seconds(5)).empty(),
        "insufficient same-color supply does not consume a shape pass");
    retained.cells=BoardCells(board); cancel=true;
    Check(AttackAlternatives(board,context,retained,cancel,Clock::now()+std::chrono::seconds(5)).empty(),
        "cancelled generation cannot prepare optional directions");
    cancel=false;
    Check(AttackAlternatives(board,context,retained,cancel,Clock::now()).empty(),
        "optional preparation obeys the original deadline");
    for (unsigned fault=0;fault<5;++fault) {
        auto policy=options; auto excluded=context;
        if (!fault) excluded.attack.roster={};
        if (fault==1) policy.fishCell=0;
        if (fault==2) excluded.activity.firstWaveOnly=true;
        if (fault==3) excluded.fixedBoard.unmatchableRecoveryColors=1;
        if (fault==4) policy.recoveryPasses=0;
        Check(!AttackAlternativesEligible(excluded,policy),
            "strict/no-roster, fishing, activity and recovery contracts retain their own search policy");
    }
    // A two-cell legal window retains the already-complete L/heart board;
    // optional T guidance has supply but cannot rearrange the taped region.
    // This makes pass/fallback coverage independent of beam quality or CPU.
    board.fixedStart=25;
    board.tapeMask=((UINT64_C(1)<<30)-1)&~(UINT64_C(3)<<24);
    for (unsigned i=0;i<30;++i) if (board.tapeMask&(UINT64_C(1)<<i)) board.flags[i]|=PHOrbFlagTape;
    options.steps=40; options.milliseconds=800; options.beam=64;
    PHOrbRoute route{};
    const auto status=PHOrbSolve(board,options,cancel,route);
    PHOrbEvaluation replay{}; uint32_t damage=0; uint8_t contacts=0;
    Check(status==PHOrbSolveStatus::Solved && route.attackAlternativePasses>0 && route.attackAlternativePasses<=4 &&
        PHOrbEvaluateRoute(board,route,options,replay,damage,contacts) && replay.goalsMet && replay.hazardsSafe,
        "optional search retains a replayable original exact-five/heart route, with at most four directions");

    // A prohibited colour must not suppress a feasible subset of the others.
    board=ShapeFixture(PHOrbGoalL); board.unmatchableColors=16;
    options={}; options.attack.roster=AttackRosterFixture();
    options.attack.roster.members[1]={}; options.attack.roster.colors=31;
    for (unsigned c=1;c<5;++c) options.attack.roster.members[0].attribute[c]=100;
    options.attack.roster.members[0].rainbow[0]=3.5;
    options.fixedBoard.forbiddenMatchColors=16;
    context=MakeContext(board,{},true,false,false,{},-1,0,options.fixedBoard,{},options.attack);
    retained.cells=BoardCells(board); retained.score=Evaluate(retained.cells,context);
    choices=AttackAlternatives(board,context,retained,cancel,Clock::now()+std::chrono::seconds(5));
    Check(retained.score.result.goalsMet && choices.size()==1 &&
        choices[0].goals.items[choices[0].focus].kind==PHOrbGoalColors &&
        choices[0].goals.items[choices[0].focus].colors==15 &&
        choices[0].goals.items[choices[0].focus].count==3,
        "a three-color output direction survives forbidden dark without lowering its count");
    options.attack.roster.members[0].rainbow[0]=1;
    options.attack.roster.members[0].paired[0]=50;
    options.fixedBoard.forbiddenMatchColors=2;
    context=MakeContext(board,{},true,false,false,{},-1,0,options.fixedBoard,{},options.attack);
    Check(AttackAlternatives(board,context,retained,cancel,Clock::now()+std::chrono::seconds(5)).empty(),
        "a fire-water awakening still requires both colours when water is forbidden");

    // 4P first-wave Combo priority (0.5.99 run 3 boards 9 & 10):
    // (1) Ordinary 4P leaders below first-wave capacity trigger comboRefinement,
    //     preserving heart-four when preferHeartFour is already satisfied.
    // (2) Optional shape alternatives that spend first-wave Combos below the
    //     retained count are screened out instead of burning beam budget.
    {
        auto gravis=ShapeFixture(PHOrbGoalL);
        // Recorded 0.5.99 run 3 board 9 (counts: 7, 8, 6, 1, 4, 4 -> capacity 8).
        const uint8_t b9[]={2,2,2,2,0,1,4,5,5,5,5,1,4,0,1,0,2,1,4,0,1,0,3,1,1,0,1,0,2,4};
        std::copy(std::begin(b9),std::end(b9),gravis.types);
        PHOrbGoalSet leaderGoals{}; leaderGoals.count=2;
        leaderGoals.items[0]={PHOrbGoalMatch,1,1,3};
        leaderGoals.items[1]={PHOrbGoalMatch,4,1,3};
        PHOrbActivityObjective act{};
        act.preferFirstWaveCombos=true; act.preferHeartFour=true;
        PHOrbAttackObjective atk{}; atk.roster=AttackRosterFixture();
        atk.roster.members[0].attribute[0]=333; atk.roster.members[0].attribute[2]=1050;
        atk.roster.members[0].four=1.7; atk.roster.members[1].attribute[2]=1000;
        atk.roster.members[1].square=12.25; atk.roster.rowBonus[2]=0.6;
        atk.roster.colors=31;
        auto ctx=MakeContext(gravis,leaderGoals,true,false,true,act,-1,0,{},{},atk);
        Node ret{}; ret.cells=BoardCells(gravis); ret.score=Evaluate(ret.cells,ctx);
        Check(ret.score.result.goalsMet && ret.score.result.heartFours==1 && ret.score.result.firstWaveCombos==7,
            "recorded run 3 board 9 retained layout satisfies leader + heart-four at 7 of 8 combos");
        auto alts=AttackAlternatives(gravis,ctx,ret,cancel,Clock::now()+std::chrono::seconds(5));
        const bool hasComboWithHeartFour=!alts.empty() && alts[0].comboRefinement &&
            alts[0].goals.firstWaveHearts &&
            std::any_of(alts[0].goals.items,alts[0].goals.items+alts[0].goals.count,[](const PHOrbGoal &g) {
                return g.kind==PHOrbGoalCombo && g.count==8;
            }) &&
            std::any_of(alts[0].goals.items,alts[0].goals.items+alts[0].goals.count,[](const PHOrbGoal &g) {
                return g.kind==PHOrbGoalFour && g.colors==32;
            });
        Check(hasComboWithHeartFour,
            "4P first-wave priority refines ordinary leaders toward capacity while preserving retained heart-four");
        // On a 6-heart board (counts 7,6,6,1,4,6 -> cap 9 without heart-four,
        // 8 with heart-four), comboRefinement caps at 8 and stops once met.
        auto sixHearts=gravis;
        sixHearts.types[14]=5; sixHearts.types[20]=5;
        Node ret6{}; ret6.cells=BoardCells(sixHearts); ret6.score=Evaluate(ret6.cells,ctx);
        ret6.score.result.heartFours=1; ret6.score.result.firstWaveCombos=7;
        auto alts6=AttackAlternatives(sixHearts,ctx,ret6,cancel,Clock::now()+std::chrono::seconds(5));
        const bool capsAtEight=!alts6.empty() && alts6[0].comboRefinement &&
            std::any_of(alts6[0].goals.items,alts6[0].goals.items+alts6[0].goals.count,[](const PHOrbGoal &g) {
                return g.kind==PHOrbGoalCombo && g.count==8;
            });
        ret6.score.result.firstWaveCombos=8;
        auto alts6AtCap=AttackAlternatives(sixHearts,ctx,ret6,cancel,Clock::now()+std::chrono::seconds(5));
        const bool chasesImpossible=std::any_of(alts6AtCap.begin(),alts6AtCap.end(),[](const AttackAlternative &a) {
            return a.comboRefinement;
        });
        Check(capsAtEight && !chasesImpossible,
            "heart-four combo refinement respects the combo ceiling after reserving four hearts");

        // Recorded 0.5.99 run 3 board 10 (counts: 5, 5, 7, 5, 4, 4 -> capacity 7).
        const uint8_t b10[]={5,0,3,1,3,0,5,2,2,2,3,0,5,1,1,1,3,0,5,3,4,4,4,4,1,2,2,2,2,0};
        std::copy(std::begin(b10),std::end(b10),gravis.types);
        atk.roster.members[0].tee=8; atk.roster.members[1].tee=8;
        ctx=MakeContext(gravis,leaderGoals,true,false,true,act,-1,0,{},{},atk);
        ret.cells=BoardCells(gravis); ret.score=Evaluate(ret.cells,ctx);
        Check(ret.score.result.goalsMet && ret.score.result.firstWaveCombos==7,
            "recorded run 3 board 10 already hits its 7-combo first-wave ceiling");
        alts=AttackAlternatives(gravis,ctx,ret,cancel,Clock::now()+std::chrono::seconds(5));
        const bool hasComboDroppingWoodShape=std::any_of(alts.begin(),alts.end(),[](const AttackAlternative &a) {
            const auto &g=a.goals.items[a.focus];
            return g.colors==4 && (g.kind==PHOrbGoalRow || g.kind==PHOrbGoalT);
        });
        const bool allPreserveSeven=std::all_of(alts.begin(),alts.end(),[](const AttackAlternative &a) {
            return a.goals.minimumFirstWaveCombos>=7;
        });
        Check(!hasComboDroppingWoodShape && allPreserveSeven,
            "4P optional shapes that drop first-wave Combos below retained are pruned at screening time");
    }

    // Recorded 0.5.100 run 2 (8030/4) board 12: when preferHeartFour is active
    // and retained already holds a first-wave heart-four, long-match shape
    // alternatives (Wood 3x3 square, Wood row) must pair {PHOrbGoalFour, 32, 1}
    // so an improved attack shape does not lose release rank by dropping hearts.
    {
        auto b12=ShapeFixture(PHOrbGoalL);
        const uint8_t cells[]={1,4,2,5,5,1, 4,2,4,0,4,3, 2,3,0,2,0,4, 5,4,2,5,0,2, 2,2,4,4,5,2};
        std::copy(std::begin(cells),std::end(cells),b12.types);
        PHOrbGoalSet goals{}; goals.count=2; goals.comboFirstWave=true;
        goals.items[0]={PHOrbGoalMatch,63,1,8};
        goals.items[1]={PHOrbGoalCombo,0,4,0};
        PHOrbActivityObjective act{};
        act.preferFirstWaveCombos=true; act.preferHeartFour=true; act.preferLongMatchAttack=true;
        PHOrbAttackObjective atk{}; atk.roster=AttackRosterFixture();
        atk.roster.members[0].attribute[2]=1050; atk.roster.members[0].attribute[3]=1000.0/3;
        atk.roster.members[0].combo7=atk.roster.members[0].combo14=4; atk.roster.members[0].square=12.25;
        atk.roster.members[1].attribute[1]=1000; atk.roster.members[1].attribute[4]=1000.0/3;
        atk.roster.members[1].square=12.25;
        atk.roster.rowBonus[1]=atk.roster.rowBonus[2]=0.6;
        atk.roster.colors=31;
        auto ctx=MakeContext(b12,goals,true,false,true,act,-1,0,{},{},atk);
        Node ret{}; ret.cells=BoardCells(b12); ret.score=Evaluate(ret.cells,ctx);
        ret.score.result.heartFours=1; ret.score.result.firstWaveFourColors=32;
        auto alts=AttackAlternatives(b12,ctx,ret,cancel,Clock::now()+std::chrono::seconds(5));
        const bool woodSquareFirst=!alts.empty() && alts[0].longMatchShape &&
            alts[0].goals.items[alts[0].focus].kind==PHOrbGoalSquare &&
            alts[0].goals.items[alts[0].focus].colors==4;
        const bool allPairHeartFour=!alts.empty() && std::all_of(alts.begin(),alts.end(),[](const AttackAlternative &a) {
            return a.goals.firstWaveHearts && std::any_of(a.goals.items,a.goals.items+a.goals.count,[](const PHOrbGoal &g) {
                return g.kind==PHOrbGoalFour && g.colors==32 && g.count==1;
            });
        });
        Check(woodSquareFirst && allPairHeartFour,
            "4P preferHeartFour pairs first-wave heart-four onto long-match and optional shape alternatives");
    }
}

static void RecordedFourPlayerInventoryTests() {
    auto board=ShapeFixture(PHOrbGoalL);
    const uint8_t impossible[]={5,0,4,5,1,1,3,4,5,4,3,4,2,1,2,4,3,3,2,0,0,3,1,0,2,0,4,5,5,1};
    std::copy(std::begin(impossible),std::end(impossible),board.types);
    auto goals=Goal(PHOrbGoalCombo,0,8);
    const auto issue=PHOrbInspectInventory(board,goals);
    Check(issue.kind==PHOrbInventoryKind::GoalCapacity && issue.required==8 && issue.available==7,
        "recorded 4P generation91 cannot supply eight groups without new skyfall");
    const uint8_t success[]={5,2,3,5,4,0,5,4,5,0,4,3,4,3,5,4,1,3,3,1,1,0,1,5,2,4,5,2,4,5};
    const uint8_t path[]={23,16,15,21,20,19,12,13,7,2,8,1,6,7,8,3,4,9,15,20,26,27,20,15,8,3,9};
    std::copy(std::begin(success),std::end(success),board.types);
    PHOrbRoute route{}; route.count=sizeof(path); route.diagonal=true;
    std::copy(std::begin(path),std::end(path),route.cells);
    PHOrbBoard released{}; PHOrbEvaluation result{};
    Check(PHOrbReplay(&board,&route,route.count-1,&released) && PHOrbEvaluate(released,goals,result) &&
        result.goalsMet && result.firstWaveCombos==5 && result.combos==8,
        "recorded strict generation93 separates five first-removal groups from three deterministic cascades");
    goals.minimumFirstWaveCombos=5;
    Check(PHOrbEvaluate(released,goals,result) && result.goalsMet && result.firstWaveCombos==5 &&
        result.combos==8 && result.goalHits[0]==8,
        "an independent first-wave minimum preserves the saved eight-total-Combo target");
    goals.minimumFirstWaveCombos=6;
    Check(PHOrbEvaluate(released,goals,result) && !result.goalsMet && result.firstWaveCombos==5 &&
        result.combos==8 && result.goalHits[0]==8,
        "one fewer first-wave Combo fails without changing the total-Combo goal hit");
    goals.minimumFirstWaveCombos=5; goals.items[0].count=9;
    Check(PHOrbEvaluate(released,goals,result) && !result.goalsMet && result.firstWaveCombos==5 &&
        result.combos==8 && result.goalHits[0]==8,
        "one fewer total Combo fails independently when the first-wave minimum is met");
    goals.items[0].count=8; goals.comboFirstWave=true;
    Check(PHOrbEvaluate(released,goals,result) && !result.goalsMet && result.goalHits[0]==5,
        "an explicit first-wave Combo policy remains distinct from the total-Combo goal");
    goals.comboFirstWave=false; goals.minimumFirstWaveCombos=0;
    // Later attachment e21be95c retains a different match's two-colour board.
    const uint8_t twoColors[]={0,4,4,4,4,4,4,0,0,0,0,4,4,4,4,0,4,4,4,0,4,0,0,0,0,4,4,0,4,4};
    std::copy(std::begin(twoColors),std::end(twoColors),board.types);
    goals=Goal(PHOrbGoalColors,31,4);
    const auto colorsIssue=PHOrbInspectInventory(board,goals);
    Check(colorsIssue.kind==PHOrbInventoryKind::GoalCapacity && colorsIssue.required==4 && colorsIssue.available==2,
        "recorded generation102 has twelve fire and eighteen dark orbs, insufficient for four attack colors");
    const uint8_t dain[]={2,3,5,2,3,2,5,3,0,1,1,2,2,0,4,0,2,1,3,4,2,5,4,3,3,2,4,3,4,2};
    const uint8_t dainPath[]={27,22,16,21,20,19,12,7,0,6,13,7,8,15,22,16,23,29,22};
    std::copy(std::begin(dain),std::end(dain),board.types);
    goals=Goal(PHOrbGoalExact,63); goals.items[0].length=5;
    goals.items[goals.count++]={PHOrbGoalColors,31,3,0};
    route={}; route.count=sizeof(dainPath); route.diagonal=true;
    std::copy(std::begin(dainPath),std::end(dainPath),route.cells);
    Check(PHOrbReplay(&board,&route,route.count-1,&released) && PHOrbEvaluate(released,goals,result) &&
        result.goalsMet && result.goalHits[0]==1 && result.firstWaveCombos==4 && result.combos==8 &&
        (result.firstWaveColors&31)==29,
        "recorded Dain generation120 meets exact five and three attack colors with four first combos and four cascades");
    auto darkL=Goal(PHOrbGoalL,16);
    Check(PHOrbEvaluate(released,darkL,result) && result.goalsMet,
        "strict exact-five search can incidentally produce a dark L without member-aware shape ranking");
    auto rainbow=Goal(PHOrbGoalColors,31,5);
    const auto withCascades=Evaluate(BoardCells(released),MakeContext(released,rainbow));
    rainbow.bonusFirstWave=true;
    const auto firstOnly=Evaluate(BoardCells(released),MakeContext(released,rainbow));
    const auto exactFirst=Evaluate(BoardCells(released),MakeContext(released,rainbow,false));
    Check(withCascades.result.goalsMet && withCascades.result.goalHits[0]==5 &&
        !firstOnly.result.goalsMet && firstOnly.result.goalHits[0]==4 &&
        firstOnly.goalProgress[0]>4u*4096/5 && firstOnly.goalProgress[0]<4096 &&
        SameEvaluation(firstOnly.result,exactFirst.result),
        "cascade-only water still supplies partial first-wave repair guidance without an exact goal hit");
}
