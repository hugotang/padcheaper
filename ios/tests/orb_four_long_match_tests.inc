#include "orb_four_long_match_fixture.h"

static void FourLongMatchPolicyTests() {
    const auto recorded=FourLongMatchLayout(false),shaped=FourLongMatchLayout(true);
    auto goals=FourLongMatchGoals(); PHOrbAttackObjective attack{}; attack.roster=FourLongMatchRoster();
    unsigned before[6]{},after[6]{};
    for (unsigned i=0;i<30;++i) { ++before[recorded.types[i]]; ++after[shaped.types[i]]; }
    Check(std::equal(std::begin(before),std::end(before),std::begin(after)),
        "constructed water square preserves the recorded eleven-water inventory");
    PHOrbActivityObjective policy{}; policy.preferFirstWaveCombos=true;
    auto context=MakeContext(recorded,goals,false,false,true,policy,-1,0,{}, {},attack);
    Node old{},box{}; old.length=box.length=2;
    old.cells=BoardCells(recorded); box.cells=BoardCells(shaped);
    old.score=Evaluate(old.cells,context); box.score=Evaluate(box.cells,context);
    Check(old.score.result.goalsMet && box.score.result.goalsMet && old.score.result.firstWaveCombos==6 &&
        box.score.result.firstWaveCombos==5 && box.score.result.squareGroups[1]==1 && !old.score.result.squareGroups[1] &&
        box.score.result.attackBaseline>old.score.result.attackBaseline,
        "recorded six-Combo eight-plus route and five-Combo square both satisfy leader goals but the square has stronger member output");
    Check(Better(old,box,false,false,policy,true),"legacy Combo-first policy rejects this useful square");
    policy.preferLongMatchAttack=PHOrbLongMatchAttackPreferred(recorded,goals,attack.roster);
    Check(policy.preferLongMatchAttack && Better(box,old,false,false,policy,true) && !Better(old,box,false,false,policy,true),
        "effective long-match output can beat one optional Combo after the original leader goals");
    auto weaker=box; weaker.score.result.attackBaseline=old.score.result.attackBaseline/2;
    Check(Better(old,weaker,false,false,policy,true),"square geometry alone cannot beat stronger verified member output");
    auto incomplete=box; incomplete.score.result.goalsMet=false;
    Check(Better(old,incomplete,false,false,policy,true),"long-match preference cannot replace required Combo or colors");
    incomplete=box; incomplete.score.result.hazardsSafe=false;
    Check(Better(old,incomplete,false,false,policy,true),"long-match preference cannot buy an unsafe release");
    incomplete=box; incomplete.thornDamage=1;
    Check(Better(old,incomplete,false,false,policy,true),"long-match preference cannot buy extra thorn damage");
    auto hearts=old; hearts.score.result.firstWaveFourColors|=32; policy.preferHeartFour=true;
    Check(Better(hearts,box,false,false,policy,true),"low-HP four-heart preference remains ahead of optional shapes");
    policy.preferHeartFour=false;
    auto unknown=box; unknown.score.result.attackBaselineKnown=false;
    Check(Better(old,unknown,false,false,policy,true),"unknown member baseline falls back to first-wave Combo");
    auto exact=goals; exact.items[0]={PHOrbGoalExact,63,1,5};
    Check(!PHOrbLongMatchAttackPreferred(recorded,exact,attack.roster),"exact-five leaders retain ordinary Combo preference");
    auto plain=attack.roster; plain.known=false;
    Check(!PHOrbLongMatchAttackPreferred(recorded,goals,plain),"missing roster never opts into long-match output");
    plain=AttackRosterFixture();
    Check(!PHOrbLongMatchAttackPreferred(recorded,goals,plain),"a long leader clause without effective row, square or link awakens no preference");
    plain.members[0].square=3.5;
    exact.items[0]={PHOrbGoalExact,1,1,8};
    Check(!PHOrbLongMatchAttackPreferred(ShapeFixture(PHOrbGoalSquare),exact,plain),"an exact-eight clause cannot be refined to a nine-square");

    // Ordinary diagnostic fields must describe actual first-removal geometry,
    // independently of activity scoring or whether a roster could be read.
    const uint8_t rowCells[]{1,1,1,1,1,1, 0,0,0,3,3,1, 4,4,4,2,2,1, 3,5,0,5,2,4, 1,1,1,5,3,4};
    auto row=recorded; std::copy_n(rowCells,30,row.types);
    auto value=Evaluate(BoardCells(row),MakeContext(row,goals,false)).result;
    Check(value.goalsMet && value.rowGroups[1]==1 && value.largestGroups[1]==8 && !value.squareGroups[1],
        "ordinary eight-plus row diagnostics count the connected eight, not only activity profiles");
    {
        // Both arrangements have eight connected water cells. Moving one
        // orb off the row completes a column, increasing actual hits 6 -> 7.
        auto partial=row;
        std::swap(partial.types[17],partial.types[10]);
        auto first=goals; first.bonusFirstWave=true;
        const auto guided=MakeContext(partial,first,true,false,true,policy,-1,0,{}, {},attack);
        const auto six=Evaluate(BoardCells(partial),guided);
        std::swap(partial.types[5],partial.types[16]);
        const auto seven=Evaluate(BoardCells(partial),guided);
        Check(guided.longMatchColors[0]==2 && six.result.largestGroups[1]==6 && seven.result.largestGroups[1]==7 &&
            !six.result.goalHits[0] && !seven.result.goalHits[0] && six.goalProgress[0]<seven.goalProgress[0],
            "4P link guidance distinguishes a marked seven from a six with two loose neighbours");
        auto neutral=policy; neutral.preferLongMatchAttack=false;
        Check(!MakeContext(partial,first,true,false,true,neutral,-1,0,{}, {},attack).longMatchColors[0],
            "ordinary boards retain their original match guidance without 4P long-link preference");
    }
    value=Evaluate(BoardCells(shaped),MakeContext(shaped,goals,false)).result;
    Check(value.squareGroups[1]==1 && value.largestGroups[1]==9 && !value.rowGroups[1],
        "a true isolated square is recorded without confusing it with a horizontal row");
    auto phases=shaped; phases.spinnerMask=1; phases.spinnerColors=3;
    value=Evaluate(BoardCells(phases),MakeContext(phases,{},false)).result;
    Check(!value.squareGroups[1],"shape diagnostics require the shape in every spinner phase");

    PHOrbSolveOptions options{}; options.goals=goals; options.attack=attack; options.activity=policy;
    context=MakeContext(recorded,goals,true,false,true,policy,-1,0,{}, {},attack);
    std::atomic_bool cancel{false};
    auto targets=AttackAlternatives(recorded,context,old,cancel,Clock::now()+std::chrono::seconds(5));
    Check(!targets.empty() && targets.size()<=4 && targets.front().longMatchShape &&
        targets.front().goals.items[targets.front().focus].kind==PHOrbGoalSquare &&
        targets.front().goals.items[targets.front().focus].colors==2,
        "recorded eleven-water supply reserves the first optional direction for its effective square");
    bool guidedRow=false;
    for (const auto &target:targets) if (target.goals.items[target.focus].kind==PHOrbGoalRow &&
        target.goals.items[target.focus].colors==2) {
        guidedRow=true;
        Check(target.longMatchShape && target.goals.count==3 && target.goals.items[0].length==8 &&
            target.goals.items[1].kind==PHOrbGoalCombo && target.goals.items[1].count==4,
            "row guidance retains both eight-plus and the four-Combo minimum");
    }
    Check(guidedRow,"recorded water inventory keeps a bounded row alternative beside the square");
    auto scarce=ShapeFixture(PHOrbGoalSquare); scarce.types[14]=1;
    Check(!PHOrbLongMatchAttackPreferred(scarce,goals,plain),"eight orbs with only a square awakening retain Combo priority");
    attack.roster=plain; context=MakeContext(scarce,goals,true,false,false,policy,-1,0,{}, {},attack);
    Node retained{}; retained.cells=BoardCells(scarce); retained.score=Evaluate(retained.cells,context);
    Check(AttackAlternatives(scarce,context,retained,cancel,Clock::now()+std::chrono::seconds(5)).empty(),
        "eight available attack orbs cannot create a ninth orb for square guidance");

    // Bounded integration coverage: only two harmless heart cells may move.
    // The valid square survives while optional directions remain unreachable.
    auto locked=shaped; locked.fixedStart=11;
    locked.tapeMask=((UINT64_C(1)<<30)-1)&~((UINT64_C(1)<<10)|(UINT64_C(1)<<11));
    for (unsigned i=0;i<30;++i) if (locked.tapeMask&(UINT64_C(1)<<i)) locked.flags[i]|=PHOrbFlagTape;
    options.steps=8; options.beam=16; options.milliseconds=100;
    PHOrbRoute route{}; PHOrbEvaluation replay{}; uint32_t damage=0; uint8_t contacts=0;
    Check(PHOrbSolve(locked,options,cancel,route)==PHOrbSolveStatus::Solved &&
        PHOrbEvaluateRoute(locked,route,options,replay,damage,contacts) && replay.goalsMet && replay.hazardsSafe && replay.squareGroups[1]==1,
        "bounded long-match search retains a replayable square and all original release requirements");
}
