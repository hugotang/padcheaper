#include "orb_attack_fixture.h"
#include <cstddef>
#include "orb_attack_alternatives_tests.inc"
#include "orb_master_rainbow_tests.inc"
#include "orb_four_long_match_tests.inc"
#include "orb_four_ordinary_heart_tests.inc"

static void AttackCaptureIdentityTests() {
    PHOrbAssistRecoveryState original{}; original.valid=true;
    original.attackRoster=AttackRosterFixture();
    original.attackRoster.scaleCount=original.leaderAttackScaleCount=1;
    original.attackRoster.scales[0]=original.leaderAttackScales[0]={2,1,0,4,8};
    auto padded=original;
    const auto fillPadding=[](void *value,size_t first,size_t end) {
        auto *bytes=static_cast<unsigned char *>(value);
        std::fill(bytes+first,bytes+end,0xa5);
    };
    for (auto &m:padded.attackRoster.members)
        fillPadding(&m,offsetof(PHOrbAttackMember,number)+sizeof(m.number),offsetof(PHOrbAttackMember,attribute));
    for (auto &s:padded.attackRoster.scales)
        fillPadding(&s,offsetof(PHOrbAttackScale,maximum)+sizeof(s.maximum),sizeof(s));
    for (auto &s:padded.leaderAttackScales)
        fillPadding(&s,offsetof(PHOrbAttackScale,maximum)+sizeof(s.maximum),sizeof(s));
    fillPadding(&padded.attackRoster,offsetof(PHOrbAttackRoster,known)+sizeof(padded.attackRoster.known),sizeof(padded.attackRoster));
    Check(PHOrbSameAssistRecovery(&original,&padded),
        "unchanged member and leader captures ignore C/C++ padding bytes");
    for (unsigned change=0;change<6;++change) {
        auto changed=padded;
        if (!change) ++changed.attackRoster.members[0].attribute[0];
        if (change==1) ++changed.attackRoster.members[0].combo14;
        if (change==2) ++changed.attackRoster.scales[0].maximum;
        if (change==3) ++changed.leaderAttackScales[0].step;
        if (change==4) ++changed.attackRoster.signature;
        if (change==5) changed.attackRoster.rowBonus[0]=.9;
        Check(!PHOrbSameAssistRecovery(&original,&changed),
            "changed attack or leader evidence still revokes the old gesture");
    }
}

static void AttackPolicyTests() {
    FourLongMatchPolicyTests();
    FourOrdinaryHeartPolicyTests();
    MasterRainbowTests();
    AttackCaptureIdentityTests();
    AttackRowPolicyTests();
    AttackAlternativePolicyTests();
    RecordedFourPlayerInventoryTests();
    auto roster=AttackRosterFixture();
    PHOrbAttackMatches fire{},water{};
    fire.combos=water.combos=1; fire.colors=1; water.colors=2;
    fire.groups[0][PHOrbAttackFour]=water.groups[1][PHOrbAttackFour]=1.25;
    roster.members[0].four=2.2; roster.members[1].four=4.84;
    Check(PHOrbAttackRosterValid(roster) && PHOrbAttackBaseline(roster,fire)>PHOrbAttackBaseline(roster,water),
        "one high-ATK TPA owner can outweigh two awakenings on a low-ATK member");
    auto invalid=roster; invalid.members[0].four=NAN;
    Check(!PHOrbAttackRosterValid(invalid),"nonfinite awakening factors invalidate optional ranking");
    invalid=roster; invalid.colors=31;
    Check(!PHOrbAttackRosterValid(invalid),"inactive attribute providers cannot inflate rainbow ranking");
    auto combo=roster; combo.members[0].four=1;
    combo.members[0].combo7=4; combo.members[0].combo14=9;
    combo.members[0].combo10=5; combo.members[0].combo15=100;
    fire.groups[0][PHOrbAttackFour]=1;
    for (unsigned n : {6u,7u,9u,10u,13u,14u,15u}) {
        fire.combos=n;
        const double expected=1000*(1+.25*(n-1))*(n>=14 ? 9 : n>=7 ? 4 : 1)*(n>=10 ? 5 : 1)*(n>=15 ? 100 : 1);
        Check(PHOrbAttackBaseline(combo,fire)==expected,"actual Combo thresholds use each member's normal/plus factors once");
    }
    fire.combos=6;
    Check(PHOrbAttackBaseline(combo,fire,1)==10000 && PHOrbAttackBaseline(combo,fire,-6)==0,
        "only proved Combo credit activates seven Combo and native debits can remove all output");
    auto columns=AttackRosterFixture(); columns.members[0].attribute[1]=100;
    columns.members[0].column[0]=7;
    PHOrbAttackMatches mixed{}; mixed.combos=2; mixed.colors=3;
    mixed.groups[0][0]=mixed.groups[1][0]=1; mixed.columns[0]=1;
    Check(PHOrbAttackBaseline(columns,mixed)==9750,
        "a column multiplies the holder's other attribute but never another member's output");
    mixed.columns[0]=2;
    Check(PHOrbAttackBaseline(columns,mixed)==67500,"two separate native column triggers multiply independently");
    auto scaled=AttackRosterFixture(); scaled.scaleCount=2;
    scaled.scales[0]={2,1,0,4,6}; scaled.scales[1]={3,2,35,2,3};
    fire.colors=33; fire.combos=5;
    Check(PHOrbAttackRosterValid(scaled) && PHOrbAttackBaseline(scaled,fire)==18000,
        "supported leader ramps include hearts for color clauses and actual Combo for Combo clauses");
    fire.combos=8;
    Check(PHOrbAttackBaseline(scaled,fire)==33000,"leader Combo ramp saturates at its native maximum");
    auto huge=AttackRosterFixture(); huge.members[0].combo7=huge.members[0].combo14=1e50;
    huge.members[0].combo10=huge.members[0].combo15=1e50;
    fire.combos=15;
    Check(PHOrbAttackRosterValid(huge) && PHOrbAttackBaseline(huge,fire)==1e60,
        "large valid awakening products saturate instead of becoming nonfinite or zero");
    fire.colors=2; fire.groups[0][PHOrbAttackFour]=0;
    Check(PHOrbAttackBaseline(huge,fire)==0,"a saturated factor with no matched owner still deals zero baseline output");

    // Real first-removal matching, including shape identity and spinner minima.
    auto board=ShapeFixture(PHOrbGoalL); auto goals=Goal(PHOrbGoalL);
    PHOrbAttackObjective attack{}; attack.roster=AttackRosterFixture();
    auto value=Evaluate(BoardCells(board),MakeContext(board,goals,false,false,false,{},-1,0,{}, {},attack)).result;
    Check(value.attackBaselineKnown && value.attackBaseline>0,"real board evaluation carries the member baseline");
    for (unsigned fault=0;fault<4;++fault) {
        auto b=board; auto a=attack; PHOrbFixedBoardPolicy fixed{}; PHOrbActivityObjective activity{};
        if (!fault) b.enhancement[0]=UINT32_C(0xbf000000);
        if (fault==1) a.roster.members[0].four=NAN;
        if (fault==2) fixed.unmatchableRecoveryColors=1;
        if (fault==3) activity.firstWaveOnly=true;
        const auto c=MakeContext(b,goals,false,false,false,activity,-1,0,fixed,{},a);
        Check(!c.attack.roster.known && !Evaluate(BoardCells(b),c).result.attackBaselineKnown,
            "weakening, invalid sources, recovery cascades and activity scoring disable the optional baseline explicitly");
    }
    Node a{},b{}; a.length=b.length=3; a.score.result=b.score.result=value;
    a.score.result.goalsMet=b.score.result.goalsMet=true;
    a.score.result.hazardsSafe=b.score.result.hazardsSafe=true;
    a.score.result.attackBaseline=10000; b.score.result.attackBaseline=100;
    Check(Better(a,b,false,false,{},true),"complete equal-safety routes prefer member output");
    {
        PHOrbActivityObjective policy{}; policy.preferFirstWaveCombos=true;
        auto highCombo=b,highAttack=a;
        highCombo.score.result.firstWaveCombos=6; highAttack.score.result.firstWaveCombos=3;
        Check(Better(highCombo,highAttack,false,false,policy,true),
            "4P satisfied leader routes rank first-wave Combo before optional output without requiring first-wave-only goals");
        const auto ordinary=Evaluate(BoardCells(board),MakeContext(board,goals,false,false,false,{},-1,0,{}, {},attack)).result;
        const auto preferred=Evaluate(BoardCells(board),MakeContext(board,goals,false,false,false,policy,-1,0,{}, {},attack)).result;
        Check(SameEvaluation(ordinary,preferred),"4P Combo preference leaves cascade, goal and hazard evaluation unchanged");
        policy.preferHeartFour=true; highAttack.score.result.firstWaveFourColors|=32;
        highCombo.score.result.firstWaveFourColors&=uint8_t(~32u);
        Check(Better(highAttack,highCombo,false,false,policy,true),"effective low-HP four-heart preference precedes optional Combo");
        highAttack.score.result.goalsMet=false;
        Check(Better(highCombo,highAttack,false,false,policy,true),"four hearts cannot replace required leader goals");
        highAttack.score.result.goalsMet=true; highAttack.score.result.hazardsSafe=false;
        Check(Better(highCombo,highAttack,false,false,policy,true),"four hearts cannot buy unsafe damage");
        highAttack.score.result.hazardsSafe=true; highAttack.score.result.firstWaveFourColors=0;
        highAttack.score.result.heartMatches=1; highAttack.score.result.resolvedFours=1;
        Check(Better(highCombo,highAttack,false,false,policy,true),"a heart triple or cascade four is not a first-wave heart four");
    }
    {
        PHOrbActivityObjective hearts{}; hearts.preferHeartThree=hearts.preferFirstWaveCombos=true;
        auto plain=a,healed=b;
        plain.score.result.firstWaveCombos=6; plain.score.result.heartMatches=0;
        healed.score.result.firstWaveCombos=5; healed.score.result.heartMatches=1;
        Check(Better(healed,plain,false,false,hearts,true),"a first-wave triple precedes optional Combo at low HP");
        hearts.preferLongMatchAttack=true;
        Check(Better(healed,plain,false,false,hearts,true),"a first-wave triple precedes optional long-match output");
        healed.score.result.heartMatches=0;
        Check(Better(plain,healed,false,false,hearts,true),"a cascade-only heart group earns no first-wave preference");
        healed.score.result.heartMatches=1; healed.score.result.goalsMet=false;
        Check(Better(plain,healed,false,false,hearts,true),"three hearts cannot replace a required condition");
        healed.score.result.goalsMet=true; healed.score.result.hazardsSafe=false;
        Check(Better(plain,healed,false,false,hearts,true),"three hearts cannot make an unsafe route executable");
    }
    {
        PHOrbActivityObjective combo{}; combo.firstWaveOnly=combo.comboPriority=combo.comboBeforeAttack=true;
        auto highCombo=b,highAttack=a; highCombo.score.result.firstWaveCombos=8; highAttack.score.result.firstWaveCombos=7;
        Check(Better(highCombo,highAttack,false,false,combo,true) && !Better(highAttack,highCombo,false,false,combo,true),
            "4P fallback prefers eight first-wave combos over seven even with stronger optional attack");
        highAttack.score.result.firstWaveCombos=8;
        Check(Better(highAttack,highCombo,false,false,combo,true),"equal first-wave Combo retains member-output tie breaking");
        highCombo.score.result.goalsMet=false;
        Check(Better(highAttack,highCombo,false,false,combo,true),"4P fallback cannot replace a required manual goal");
        highCombo.score.result.goalsMet=true; highCombo.score.result.firstWaveCombos=9; highCombo.score.result.hazardsSafe=false;
        Check(Better(highAttack,highCombo,false,false,combo,true),"more Combo cannot replace release safety");
        const auto c=MakeContext(board,goals,false,false,false,combo,-1,0,{}, {},attack);
        Check(c.attack.roster.known && Evaluate(BoardCells(board),c).result.attackBaselineKnown,
            "4P Combo priority keeps the optional first-wave member baseline available");
    }
    a.score.result.goalsMet=false;
    Check(Better(b,a,false,false,{},true),"output cannot replace a required leader or user goal");
    a.score.result.goalsMet=true; a.thornDamage=1;
    Check(Better(b,a,true,true,{},true),"output cannot purchase additional thorn damage");
    a.thornDamage=0; a.score.result.healingTarget=b.score.result.healingTarget=1000;
    a.score.result.healingProgress=1; b.score.result.healingProgress=1000;
    Check(Better(b,a,false,false,{},true),"useful recovery remains ahead of optional attack");
    auto spinner=board; spinner.spinnerMask=1; spinner.spinnerColors=3; spinner.types[0]=0;
    const auto shared=Evaluate(BoardCells(spinner),MakeContext(spinner,goals,false,false,false,{},-1,0,{}, {},attack)).result;
    double lower=1e60;
    for (unsigned c=0;c<2;++c) {
        auto phase=spinner; phase.spinnerMask=0; phase.spinnerColors=0; phase.types[0]=uint8_t(c);
        lower=std::min(lower,Evaluate(BoardCells(phase),MakeContext(phase,goals,false,false,false,{},-1,0,{}, {},attack)).result.attackBaseline);
    }
    Check(shared.attackBaseline==lower,"spinner ranking retains the weakest supported phase, not its visible color");
}
