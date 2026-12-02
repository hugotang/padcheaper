static void HealingPolicyTests() {
    // Owner A:100 RCV with two heart awakenings; owner B:900 without.
    const PHOrbHealingObjective h{1000,1125,5000};
    Check(PHOrbHeartGroupEstimate(h,4)==1406.25 && PHOrbHeartGroupEstimate(h,3)==1000 &&
        PHOrbHeartGroupEstimate(h,7)==2000 && PHOrbHealingEstimate(2406.25,2)==3007,
        "heart-four boosts only its owner, and four-plus-three differs from one seven");
    Check(PHOrbHealingEstimate(2*PHOrbHeartGroupEstimate(h,4),2)==3515 &&
        !PHOrbHealingValid({1000,900,1}) && !PHOrbHealingValid({NAN,1000,1}) &&
        !PHOrbHealingValid({1000,1000,0}) && PHOrbHealingEstimate(1e20,14)==UINT32_MAX,
        "separate heart fours, invalid coefficients, zero target and bounded arithmetic retain their contracts");
    auto board=ShapeFixture(PHOrbGoalL);
    PHOrbSolveOptions o; o.goals=Goal(PHOrbGoalL); o.healing=h;
    auto context=MakeContext(board,o.goals,false,false,false,{},-1,0,{},h);
    const auto value=Evaluate(BoardCells(board),context).result;
    Check(value.healingTarget==5000 && value.healingEstimate==PHOrbHealingEstimate(1406.25,value.firstWaveCombos) &&
        value.healingProgress==std::min(value.healingEstimate,5000u),"first-removal hearts use actual first-wave Combo only");
    board.enhancement[0]=UINT32_C(0xbf000000);
    Check(!MakeContext(board,o.goals,false,false,false,{},-1,0,{},h).healing.target,
        "a weakened token disables the optional estimate rather than overcrediting recovery");
    Node a{},b{}; a.length=b.length=3;
    a.score.result=b.score.result=value;
    a.score.result.healingProgress=4000; b.score.result.healingProgress=3000;
    b.score.result.combos=14;
    Check(Better(a,b,true,true,{},true),"complete safer routes prioritize useful healing above extra Combo");
    a.thornDamage=1;
    Check(Better(b,a,true,true,{},true),"healing cannot purchase additional thorn damage");
    a.thornDamage=0; a.score.result.goalsMet=false;
    Check(Better(b,a,true,true,{},true),"more recovery never replaces a required goal");
    a.score.result=b.score.result; a.score.result.healingProgress=b.score.result.healingProgress;
    a.score.result.attackPreference=b.score.result.attackPreference=true;
    a.score.result.attackShapeValue=4;
    Check(Better(a,b,true,true,{},true),"effective awakening quality ranks after capped HP preference");
    a.score.result.minimalRoute=b.score.result.minimalRoute=true; a.length=4;
    Check(Better(a,b,true,true,{},true),"an equally safe recovery turn with equal healing prefers effective attack over one fewer step");
    a.score.result.healingProgress--;
    Check(Better(b,a,true,true,{},true),"extra attack cannot displace useful recovery below the HP target");
    a.score.result.healingProgress=b.score.result.healingProgress;
    a.score.result.attackShapeValue=b.score.result.attackShapeValue;
    Check(Better(b,a,true,true,{},true),"equal healing and attack retain the shorter recovery gesture");

    // Captured B8 has six water and two light. Its water-or-light L must
    // consume five water, so a separate water four is outside the inventory.
    PHOrbBoard b8{}; b8.width=6; b8.height=5;
    const uint8_t types[]={1,0,2,4,5,7, 0,7,0,0,1,1, 7,3,0,5,1,5, 5,0,7,5,7,5, 7,1,3,5,0,1};
    std::copy_n(types,30,b8.types);
    PHOrbGoalSet base{}; base.count=4;
    base.items[0]={PHOrbGoalMatch,1,1,3}; base.items[1]={PHOrbGoalMatch,2,1,3};
    base.items[2]={PHOrbGoalFour,32,1,0}; base.items[3]={PHOrbGoalL,10,1,0};
    PHOrbGoalSet guided{}; unsigned focus=0;
    Check(!RecoveryFourGoals(b8,base,1,guided,focus) && RecoveryFourGoals(b8,base,0,guided,focus) &&
        guided.count==base.count && guided.items[focus].kind==PHOrbGoalFour && base.items[0].kind==PHOrbGoalMatch,
        "six water and two light leave room for a separate fire four but cannot fund both a water L and a water four");
    auto phases=b8;
    for (unsigned i : {5u,12u,20u}) { phases.spinnerMask|=UINT64_C(1)<<i; phases.types[i]=1; }
    phases.spinnerColors=26; // water / light / dark
    Check(!RecoveryFourGoals(phases,base,1,guided,focus),
        "water and light maxima cannot fund the L and a water four in the shared dark phase");
    phases.spinnerColors=10;
    Check(RecoveryFourGoals(phases,base,1,guided,focus),
        "the L may use different colours in different shared phases if every phase funds the four");
    auto latent=b8; latent.unmatchableColors=2;
    for (unsigned i=0;i<30;++i) latent.types[i]=uint8_t(2+(i%6+i/6)%2);
    for (unsigned i : {0u,1u,2u,5u}) latent.types[i]=1;
    for (unsigned i=24;i<28;++i) latent.types[i]=0;
    PHOrbSolveOptions after;
    after.goals=Goal(PHOrbGoalFour,2);
    after.fixedBoard.generalUnmatchableRecovery=true; after.fixedBoard.unmatchableRecoveryColors=1;
    after.attack.four[1]=1;
    const auto cascadeScore=[&] {
        return Evaluate(BoardCells(latent),MakeContext(latent,after.goals,true,false,false,{},-1,0,after.fixedBoard,{},after.attack));
    };
    const auto near=cascadeScore();
    Check(near.result.unmatchableRecovered && !near.result.goalsMet && !near.result.attackShapeValue &&
        near.goalProgress[0]>0 && near.goalProgress[0]<4096,
        "three aligned water after the first fire four guide search without earning attack weight or a goal");
    latent.types[27]=2;
    const auto blocked=cascadeScore();
    Check(!blocked.result.unmatchableRecovered && !blocked.goalProgress[0] && !blocked.result.attackShapeValue,
        "an incomplete recovery group gives no hint or attack credit for the blocked colour");
    std::array<Node,4> nodes{{a,b,a,b}};
    for (unsigned i=0;i<nodes.size();++i) { nodes[i].thornDamage=i%2; nodes[i].score.result.poisonErased=i/2; }
    for (const auto &x:nodes) for (const auto &y:nodes) for (const auto &z:nodes)
        if (Better(x,y,true,true,{},true) && Better(y,z,true,true,{},true))
            Check(Better(x,z,true,true,{},true),"healing comparator preserves transitivity across damage and route keys");
}
