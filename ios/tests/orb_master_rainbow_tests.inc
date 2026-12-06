// Source-authored regressions. Do not execute until the next build/test request.
static PHOrbAttackRoster MasterRosterFixture() {
    auto roster=AttackRosterFixture(); roster.colors=31;
    roster.members[0].number=14452; roster.members[0].masterRainbow=1;
    for (unsigned c=2;c<5;++c) roster.members[0].attribute[c]=100;
    return roster;
}
static void MasterRainbowTests() {
    auto roster=MasterRosterFixture();
    PHOrbAttackMatches matches{}; matches.combos=4; matches.colors=15;
    for (unsigned c=0;c<4;++c) matches.groups[c][0]=1;
    Check(PHOrbAttackBaseline(roster,matches,0,true)==(1200*50+100)*1.75,
        "141 multiplies only the effective holder; unrelated members retain their own ATK");
    roster.members[0].masterRainbow=2;
    Check(PHOrbAttackBaseline(roster,matches,0,true)==(1200*2500+100)*1.75,
        "two effective 141 awakenings multiply the holder twice");
    auto evidence=PHOrbAssistRecoveryState{}; evidence.attackRoster=roster;
    auto changed=evidence; --changed.attackRoster.members[0].masterRainbow;
    Check(!PHOrbSameAssistRecovery(&evidence,&changed),"141 count participates in fieldwise team identity");

    auto board=ShapeFixture(PHOrbGoalL);
    const uint8_t five[]={0,0,0,1,1,1, 2,2,2,3,3,3, 4,4,4,5,5,5, 1,2,3,4,5,0, 2,3,4,5,0,1};
    std::copy(std::begin(five),std::end(five),board.types);
    PHOrbSolveOptions options; options.goals=Goal(PHOrbGoalColors,31,4);
    options.attack.roster=MasterRosterFixture();
    options.attack.masterTiming={300,0,4,24,90,82,12,true};
    PHOrbEvaluation raw{};
    Check(PHOrbEvaluateWithOptions(board,options,raw) && raw.masterColors==5 && !raw.masterActive &&
        raw.attackBaseline==raw.attackUntimedBaseline && raw.masterAttackBaseline>raw.attackBaseline,
        "layout evaluation leaves timing unqualified while retaining five attacking colors");
    auto value=raw;
    PHOrbApplyMasterRoute(value,options.attack.masterTiming,48);
    Check(value.masterActive && value.masterRequiredFrames==216 && value.masterFollowUpBasisPoints==500,
        "ordinary drag reserves movement and release, and reports five percent separately");
    PHOrbApplyMasterRoute(value,options.attack.masterTiming,48,1);
    Check(!value.masterActive && value.masterRequiredFrames==306 && value.masterFollowUpBasisPoints==0 &&
        value.attackBaseline==raw.attackBaseline,"one fishing wait can remove both timed benefits from the same board");
    PHOrbApplyMasterRoute(value,options.attack.masterTiming,10,2,true);
    Check(value.masterActive && value.masterRequiredFrames==264,"multi fishing charges every take plus all settle periods");
    auto timing=options.attack.masterTiming; timing.limitFrames=264;
    PHOrbApplyMasterRoute(value,timing,10,2,true);
    Check(value.masterActive,"native inclusive deadline accepts a fully reserved route exactly at the limit");
    --timing.limitFrames; PHOrbApplyMasterRoute(value,timing,10,2,true);
    Check(!value.masterActive,"one frame beyond the native deadline receives no multiplier");
    timing.known=false; PHOrbApplyMasterRoute(value,timing,1);
    Check(!value.masterTimingKnown && !value.masterActive && value.goalsMet,
        "unknown clock removes only the optional benefit, never a satisfied hard goal");

    PHOrbMasterClock clock{300,20,true,false};
    PHOrbApplyMasterRelease(value,clock,60,4.7,24);
    Check(!value.masterActive,"monotonic runtime includes delays even if the native sample is behind");
    clock.elapsedFrames=290; PHOrbApplyMasterRelease(value,clock,60,.1,24);
    Check(!value.masterActive,"native elapsed time also dominates a short wall-time estimate");
    clock.elapsedFrames=0; PHOrbApplyMasterRelease(value,clock,60,.5,24);
    Check(value.masterActive && value.masterRequiredFrames==54,"live release uses elapsed time, not replayed route duration twice");
    clock.finalized=true; PHOrbApplyMasterRelease(value,clock,60,.5,24);
    Check(!value.masterTimingKnown,"a previous finalized elapsed field cannot qualify a new held route");

    // Exact same layout and synthetic token permutation, different route time.
    PHOrbRoute shortRoute{},longRoute{}; shortRoute.count=2; shortRoute.cells[0]=0; shortRoute.cells[1]=1;
    longRoute=shortRoute; longRoute.count=6;
    for (unsigned i=0;i<longRoute.count;++i) longRoute.cells[i]=uint8_t(i%2);
    timing=options.attack.masterTiming; timing.limitFrames=30; options.attack.masterTiming=timing;
    PHOrbEvaluation shortValue{},longValue{}; uint32_t damage=0; uint8_t contacts=0;
    Check(PHOrbEvaluateRoute(board,shortRoute,options,shortValue,damage,contacts) &&
        PHOrbEvaluateRoute(board,longRoute,options,longValue,damage,contacts) && shortValue.masterActive && !longValue.masterActive,
        "public route replay qualifies time per path even when the final board is identical");
    const auto context=MakeContext(board,options.goals,false,false,false,{},-1,0,{}, {},options.attack);
    EvaluationCache cache(true); const auto cached=cache.score(BoardCells(board),context);
    Node a{},b{}; a.length=2; b.length=6; a.score=b.score=cached;
    Check(Better(a,b,false,false,{},true,{},timing) && !Better(b,a,false,false,{},true,{},timing) &&
        cache.score(BoardCells(board),context).result.attackBaseline==raw.attackBaseline,
        "route comparator cannot contaminate a layout cache with a short path's 50x bonus");
    b.score.result.goalsMet=false;
    Check(Better(a,b,false,false,{},true,{},timing),"141 never replaces mandatory user or leader clauses");
    b.score=a.score; b.score.result.healingTarget=a.score.result.healingTarget=100;
    b.score.result.healingProgress=100;
    Check(Better(b,a,false,false,{},true,{},timing),"required useful healing ranks ahead of the optional multiplier");

    auto missing=options; missing.attack.roster.colors=15;
    missing.attack.roster.members[0].attribute[4]=0;
    Check(PHOrbEvaluateWithOptions(board,missing,value) && value.masterColors==4,
        "five orb colors with no dark attacker count as four attacking colors");
    PHOrbApplyMasterRoute(value,options.attack.masterTiming,1);
    Check(value.masterActive && !value.masterFollowUpBasisPoints,"four colors retain holder ATK without five-color follow-up");

    // Fire is a later-wave existing-orb match: two high orbs fall onto a third.
    const uint8_t cascade[]={1,1,1,2,2,2, 3,3,3,4,0,1, 2,4,0,3,4,2,
        0,0,1,1,1,4, 5,5,5,2,3,4};
    std::copy(std::begin(cascade),std::end(cascade),board.types);
    Check(PHOrbEvaluateWithOptions(board,options,value) && !(value.firstWaveColors&1) &&
        (value.resolvedAttackColors&1) && value.masterColors>=4,
        "existing-orb cascades may complete 141 colors without requiring the no-skyfall shape option");

    // Each phase individually has only four colors. Their union must not be five.
    std::copy(std::begin(five),std::end(five),board.types);
    for (unsigned i=12;i<15;++i) board.types[i]=PHOrbJammer;
    board.spinnerMask=UINT64_C(7)<<6; board.spinnerColors=(1u<<2)|(1u<<4);
    Check(PHOrbEvaluateWithOptions(board,options,value) && value.resolvedAttackColors==31 && value.masterColors==4,
        "different fourth colors across shared spinner phases cannot fabricate five-color activation");
    PHOrbApplyMasterRoute(value,options.attack.masterTiming,1);
    Check(value.masterActive && !value.masterFollowUpBasisPoints,"all phases may satisfy four without any satisfying five");

    auto hard=MakeContext(board,Goal(PHOrbGoalColors,31,5)); AttackAlternative alternative;
    Check(AttackAlternativeGoals(hard,{PHOrbGoalColors,31,4,0},alternative,true) &&
        alternative.goals.items[0].count==5 && !alternative.goals.bonusFirstWave,
        "four-color exploration preserves the user's five-color requirement and cascade scope");
    value=raw; value.masterAwakenings=21;
    PHOrbApplyMasterRoute(value,options.attack.masterTiming,1);
    Check(value.masterFollowUpBasisPoints==10000,"141 follow-up percentage saturates at the native 100 percent ceiling");
}
