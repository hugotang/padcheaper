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
    Check(Better(b,a,true,true,{},true),"recovery-turn minimum route outranks optional damage shapes");
    std::array<Node,4> nodes{{a,b,a,b}};
    for (unsigned i=0;i<nodes.size();++i) { nodes[i].thornDamage=i%2; nodes[i].score.result.poisonErased=i/2; }
    for (const auto &x:nodes) for (const auto &y:nodes) for (const auto &z:nodes)
        if (Better(x,y,true,true,{},true) && Better(y,z,true,true,{},true))
            Check(Better(x,z,true,true,{},true),"healing comparator preserves transitivity across damage and route keys");
}
