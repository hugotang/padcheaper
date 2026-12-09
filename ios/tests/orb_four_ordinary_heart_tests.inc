static void FourOrdinaryHeartPolicyTests() {
    PHOrbBoard split{}; split.width=6; split.height=5; split.minErase=3;
    const uint8_t cells[]{0,0,0,0,0,1, 5,5,5,2,2,2, 3,3,3,4,4,4, 1,1,1,5,5,5, 2,3,4,0,1,2};
    std::copy_n(cells,30,split.types);
    for (unsigned i=0;i<30;++i) split.tokens[i]=i+1;
    auto merged=split;
    std::fill_n(merged.types+9,3,5); std::fill_n(merged.types+21,3,2);
    PHOrbGoalSet goals{}; goals.count=2;
    goals.items[0]={PHOrbGoalExact,63,1,5}; goals.items[1]={PHOrbGoalColors,31,3,0};
    PHOrbActivityObjective policy{}; policy.preferHeartRecovery=policy.preferFirstWaveCombos=true;
    auto context=MakeContext(split,goals,false,false,true,policy);
    Node two{},one{}; two.length=one.length=2;
    two.score=Evaluate(BoardCells(split),context); one.score=Evaluate(BoardCells(merged),context);
    Check(two.score.result.goalsMet && one.score.result.goalsMet &&
        two.score.result.firstWaveHeartOrbs==6 && two.score.result.heartMatches==2 &&
        two.score.result.firstWaveCombos==7 && two.score.result.heartRecoveryUnits==80 &&
        one.score.result.firstWaveHeartOrbs==6 && one.score.result.heartMatches==1 &&
        one.score.result.firstWaveCombos==6 && one.score.result.heartRecoveryUnits==63,
        "ordinary recovery counts first-wave group sizes and Combo, distinguishing two triples from a merged six");
    // Exercise the comparison boundary independently of how often search
    // finds each candidate. A high Combo count alone must not undo recovery.
    auto moreCombo=two; moreCombo.score.result.firstWaveCombos=8;
    moreCombo.score.result.heartRecoveryUnits=44; // One triple at eight Combo.
    moreCombo.score.result.heartMatches=1; moreCombo.score.result.firstWaveHeartOrbs=3;
    Check(Better(two,moreCombo,false,false,policy,true) && !Better(moreCombo,two,false,false,policy,true),
        "low HP can prefer two heart triples over one extra optional Combo");
    auto normal=policy; normal.preferHeartRecovery=false;
    Check(Better(moreCombo,two,false,false,normal,true),"healthy and manual policies keep their original Combo priority");
    for (unsigned fault=0;fault<3;++fault) {
        auto bad=two;
        if (fault==0) bad.score.result.goalsMet=false;
        if (fault==1) bad.score.result.hazardsSafe=false;
        if (fault==2) bad.thornDamage=1;
        Check(Better(moreCombo,bad,false,false,policy,true),"recovery cannot buy a missing leader clause, unsafe release or extra damage");
    }
    auto six=split; six.types[5]=0;
    auto value=Evaluate(BoardCells(six),context).result;
    Check(!value.goalsMet && !value.goalHits[0] && value.goalHits[1]>=3,
        "Dain's connected six is not an exact five even with five attack colors and healing");
    auto noColors=split;
    for (auto &c:noColors.types) if (c<5) c=0;
    value=Evaluate(BoardCells(noColors),context).result;
    Check(!value.goalsMet && value.goalHits[1]<3,"heart matches do not count as the third attacking color");
    auto heartFive=split;
    for (unsigned i=0;i<30;++i) {
        if (heartFive.types[i]==0) heartFive.types[i]=5;
        else if (heartFive.types[i]==5) heartFive.types[i]=0;
    }
    value=Evaluate(BoardCells(heartFive),context).result;
    Check(value.goalsMet && value.goalHits[0]==1 && value.firstWaveHeartOrbs==5 && value.heartRecoveryUnits==60,
        "a five-heart group satisfies Dain's any-color exact-five clause while attack colors remain independently required");
    auto cascade=split;
    const uint8_t laterHearts[]{
        0,2,4,0,2,4, 5,4,0,2,4,0, 3,2,4,0,2,4,
        3,5,5,2,4,0, 3,3,3,4,2,4};
    std::copy_n(laterHearts,30,cascade.types);
    value=Evaluate(BoardCells(cascade),MakeContext(cascade,{},false)).result;
    Check(value.combos>value.firstWaveCombos && !value.firstWaveHeartOrbs && !value.heartRecoveryUnits,
        "a later existing-orb heart cascade earns no first-wave recovery credit");
    PHOrbSolveOptions options{}; options.goals=goals; options.activity=policy;
    Check(PHOrbEvaluateWithOptions(split,options,value) && !value.healingEstimate && !value.healingTarget && value.heartRecoveryUnits==80,
        "relative recovery factors never pretend to be numeric HP or a survival bound");
    for (unsigned fault=0;fault<4;++fault) {
        auto b=split; auto o=options;
        if (fault==0) b.spinnerMask=1;
        if (fault==1) b.unmatchableColors=32;
        if (fault==2) o.activity.preferHeartFour=true;
        if (fault==3) o.activity.preferHeartThree=true;
        Check(!PHOrbEvaluateWithOptions(b,o,value),"ordinary recovery rejects unsupported or conflicting preference contracts");
    }
    Check(!TimedFishingActivitySupported(policy),"ordinary 4P heart recovery cannot enter fishing planners");
    PHOrbAttackObjective attack{}; attack.roster=AttackRosterFixture();
    auto guided=MakeContext(split,goals,true,false,true,policy,-1,0,{}, {},attack);
    Node retained{}; retained.cells=BoardCells(split); retained.score=Evaluate(retained.cells,guided);
    std::atomic_bool active{false};
    const auto alternatives=AttackAlternatives(split,guided,retained,active,Clock::now()+std::chrono::seconds(1));
    const auto combo=std::find_if(alternatives.begin(),alternatives.end(),[](const auto &a) { return a.comboRefinement; });
    Check(combo!=alternatives.end() && alternatives.size()<=4 && combo->goals.count==4 &&
        combo->goals.items[0].kind==PHOrbGoalExact && combo->goals.items[0].length==5 &&
        combo->goals.items[1].kind==PHOrbGoalColors && combo->goals.items[1].count==3 &&
        combo->goals.items[2].kind==PHOrbGoalCombo && combo->goals.items[2].count==8 &&
        combo->goals.items[3].kind==PHOrbGoalMatch && combo->goals.items[3].colors==32 &&
        combo->goals.items[3].count==2 && combo->goals.firstWaveHearts && combo->goals.comboFirstWave &&
        combo->goals.bonusFirstWave==goals.bonusFirstWave && guided.goals.count==2,
        "optional Combo and split-heart refinement preserves the exact-five and attacking-color release contract");
    Check(InferiorHeartRecoveryCandidate(one,two,policy) &&
        !InferiorHeartRecoveryCandidate(two,two,policy) && !InferiorHeartRecoveryCandidate(one,two,normal),
        "release scoring skips only strictly weaker recovery under the enabled policy");
    for (unsigned fault=0;fault<5;++fault) {
        auto unsafe=two;
        if (fault==0) unsafe.score.result.goalsMet=false;
        if (fault==1) unsafe.score.result.hazardsSafe=false;
        if (fault==2) unsafe.score.result.unmatchedBombs=1;
        if (fault==3) unsafe.score.result.poisonErased=3;
        if (fault==4) unsafe.thornDamage=1;
        Check(!InferiorHeartRecoveryCandidate(one,unsafe,policy),
            "potentially safer or complete releases still receive original-goal evaluation");
    }
    if (combo!=alternatives.end()) {
        auto optional=MakeContext(split,combo->goals,true,false,true,policy,-1,0,{}, {},attack);
        unsigned skipped=0;
        // Compare every legal adjacent swap against the full original
        // evaluator. The stronger optional goals may be unmet, but the
        // screening predicate must never discard a possible release winner.
        Node retainedOriginal=two; retainedOriginal.score=Evaluate(BoardCells(split),guided);
        for (unsigned a=0;a<30;++a) for (unsigned b=0;b<30;++b) {
            if (!PHOrbMoveAdjacent(a,b,6,5,true)) continue;
            Node candidate{}; candidate.cells=BoardCells(split); std::swap(candidate.cells[a],candidate.cells[b]);
            candidate.length=2; candidate.path[0]=uint8_t(a); candidate.path[1]=uint8_t(b);
            candidate.score=Evaluate(candidate.cells,optional);
            if (!InferiorHeartRecoveryCandidate(candidate,retainedOriginal,policy)) continue;
            ++skipped; candidate.score=Evaluate(candidate.cells,guided);
            for (bool thornPriority:{false,true}) for (bool poison:{false,true})
                Check(!Better(candidate,retainedOriginal,thornPriority,poison,policy,true),
                    "skipped optional recovery candidates cannot beat exact original-goal evaluation");
        }
        Check(skipped>0,"release-scoring equivalence exercises actual weaker heart layouts");
    }
    // A solved board must still get its second search depth with early-exit
    // requested, independently of the separate Combo preference.
    options.steps=2; options.beam=8; options.milliseconds=100; options.stopAtFirstSolution=true;
    options.activity.preferFirstWaveCombos=false;
    std::atomic_bool cancel{false}; PHOrbRoute route{}; uint32_t damage=0; uint8_t contacts=0;
    Check(PHOrbSolve(split,options,cancel,route)==PHOrbSolveStatus::Solved && route.exploredDepth==2,
        "ordinary heart recovery cannot stop at the first otherwise legal route");
    split.fixedStart=29; split.tapeMask=((UINT64_C(1)<<30)-1)&~((UINT64_C(1)<<28)|(UINT64_C(1)<<29));
    for (unsigned i=0;i<30;++i) if (split.tapeMask&(UINT64_C(1)<<i)) split.flags[i]|=PHOrbFlagTape;
    // Only one legal non-reversing swap exists: optional recovery must still
    // return it, without making a larger heart match a hard goal.
    Check(PHOrbSolve(split,options,cancel,route)==PHOrbSolveStatus::Solved &&
        PHOrbEvaluateRoute(split,route,options,value,damage,contacts) && value.goalsMet && value.hazardsSafe,
        "unimprovable recovery retains the legal exact-five route within the original movement restriction");
}
