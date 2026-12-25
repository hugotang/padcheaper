#include "PHOrbFourRecovery.h"
static void FourHealingPolicyTests() {
    PHOrbSnapshot s{}; s.automation.valid=s.automation.hpKnown=true;
    s.automation.hp=200; s.automation.maximumHP=1000;
    s.board.width=6; s.board.height=5; s.board.minErase=s.board.minMatch=3;
    for (unsigned i=0;i<30;++i) s.board.types[i]=uint8_t(i/5);
    auto &e=s.assistRecovery; e.valid=e.leaderGoalsKnown=e.leaderAttackGoalsKnown=true; e.leaderSignature=1;
    e.leaderGoals.count=e.leaderAttackGoals.count=1;
    e.leaderGoals.items[0]=e.leaderAttackGoals.items[0]={PHOrbGoalColors,31,3,0};
    s.fourSkills.valid=s.fourSkills.healRateKnown=true; s.fourSkills.healRate=10000; s.fourSkills.healRateSignature=1;
    auto &a=s.automation.members[1]; a.active=true; a.charge=4; a.nativeCatalogIDs[0]=10000101;
    auto &m=s.fourSkills.members[1]; m.known=true; m.sourceSlot=1; m.catalogID=a.nativeCatalogIDs[0];
    m.rootSkill=m.activeSkill=1001; m.signature=1; m.cooldown=4; m.effectCount=1; m.effects[0]={117,{0,0,0,50}};
    Check(PHOrbFourHealingBenefit(s,1)==500 && !PHOrbFourConversionBenefit(s,1),
        "pure max-HP healing is useful at low HP even with satisfied leader inventory");
    s.fourSkills.healRate=5000;
    Check(PHOrbFourHealingBenefit(s,1)==250,"dungeon regendn scales the estimated useful skill healing");
    m.effects[0]={8,{300}};
    Check(PHOrbFourHealingBenefit(s,1)==150,"fixed-HP healing uses the same native dungeon modifier");
    s.fourSkills.healRate=10000; m.effects[0]={117,{0,0,100,100}};
    Check(PHOrbFourHealingBenefit(s,1)==800,"compound fixed/percent healing is capped at actual missing HP");
    for (unsigned fault=0;fault<15;++fault) {
        auto bad=s;
        if (fault==0) bad.automation.hp=1000;
        if (fault==1) bad.automation.hp=0;
        if (fault==2) bad.automation.hp=501;
        if (fault==3) bad.automation.hpKnown=false;
        if (fault==4) bad.fourSkills.healRateKnown=false;
        if (fault==5) bad.fourSkills.healRate=0;
        if (fault==6) bad.automation.members[1].charge=3;
        if (fault==7) bad.automation.members[1].bound=true;
        if (fault==8) bad.fourSkills.members[1].effects[0]={117,{0,100,0,50}};
        if (fault==9) bad.fourSkills.members[1].effects[0]={8,{99}};
        if (fault==10) { auto &x=bad.fourSkills.members[1]; x.effectCount=2; x.effects[1]={71,{0,5,-1}}; }
        if (fault==11) { auto &x=bad.fourSkills.members[1]; x.effectCount=2; x.effects[1]={999,{}}; }
        if (fault==12) bad.assistRecovery.leaderGoalsKnown=false;
        if (fault==13) bad.assistRecovery.leaderSignature=0;
        if (fault==14) bad.assistRecovery.leaderGoalOverflow=true;
        Check(!PHOrbFourHealingBenefit(bad,1),"HP evidence, useful amount, charge and preserved leader conditions gate healing");
    }
    Check(!PHOrbFourHealingBenefit(s,0) && !PHOrbFourHealingBenefit(s,5),"empty leader and avatar evidence cannot authorize healing");
    e.heartFourKnown=true; e.heartFourProviders=2;
    Check(PHOrbFourPreferredHeartCount(s)==4,"low HP and effective recovery awakening prefer an available four-heart match");
    Check(!PHOrbFourOrdinaryHeartRecoveryPreferred(s),"effective heart-four preference keeps its distinct ranking");
    e.heartFourProviders=0;
    Check(PHOrbFourPreferredHeartCount(s)==0,"bound or disabled recovery awakenings confer no four-heart preference");
    Check(PHOrbFourOrdinaryHeartRecoveryPreferred(s),"five available hearts without a recovery holder still receive low-HP recovery preference");
    e.heartFourProviders=2; e.heartFourKnown=false;
    Check(PHOrbFourPreferredHeartCount(s)==0,"unreadable awakening effects cannot confer a heart-four preference");
    Check(PHOrbFourOrdinaryHeartRecoveryPreferred(s),"unknown awakenings permit only ordinary heart recovery without an awakening multiplier");
    for (unsigned hearts:{4u,5u,6u,7u}) {
        auto extra=s;
        for (unsigned i=0;i<30;++i) extra.board.types[i]=i<hearts ? 5 : uint8_t(i%5);
        Check(PHOrbFourOrdinaryHeartRecoveryPreferred(extra),"spare hearts do not fall through the low-HP policy gap");
        for (unsigned fault=0;fault<7;++fault) {
            auto bad=extra;
            if (fault==0) bad.automation.hpKnown=false;
            if (fault==1) bad.automation.hp=501;
            if (fault==2) bad.board.spinnerMask=1;
            if (fault==3) bad.board.unmatchableColors=32;
            if (fault==4) bad.board.minErase=4;
            if (fault==5) bad.board.flags[10]=PHOrbFlagThorn;
            if (fault==6) bad.board.types[10]=PHOrbPoison;
            Check(!PHOrbFourOrdinaryHeartRecoveryPreferred(bad),"unknown HP, healthy or unsupported boards cannot opt into ordinary heart recovery");
        }
    }
    e.heartFourKnown=true; s.automation.hp=501;
    Check(PHOrbFourPreferredHeartCount(s)==0,"ordinary healthy boards retain Combo priority");
    s.board.types[25]=s.board.types[26]=0; // Three hearts left from the original five.
    e.heartFourKnown=false; e.heartFourProviders=0;
    Check(PHOrbFourPreferredHeartCount(s)==0,"three hearts above the low-HP threshold keep ordinary ranking");
    s.automation.hp=500;
    Check(PHOrbFourPreferredHeartCount(s)==3,"at exactly half HP an ordinary triple needs no recovery awakening");
    Check(!PHOrbFourOrdinaryHeartRecoveryPreferred(s),"the exactly-three-heart guide remains separate from spare-heart recovery");
    s.automation.hpKnown=false;
    Check(PHOrbFourPreferredHeartCount(s)==0,"unknown HP cannot opt into heart-three ranking");
    s.automation.hpKnown=true; s.board.unmatchableColors=32;
    Check(PHOrbFourPreferredHeartCount(s)==0,"unmatchable hearts are ineligible");
    s.board.unmatchableColors=0; s.board.types[27]=0;
    Check(PHOrbFourPreferredHeartCount(s)==0,"two remaining hearts cannot provide a first-wave triple");
}
static void FourAlbertLinkRecoveryTests() {
    // 0.5.96 run 1, boards 10 and 13. These are inventory projections only.
    const unsigned inventories[][6]={{7,3,1,4,6,9},{8,7,2,7,3,3}};
    const unsigned hp[]={2167,1886};
    PHOrbSnapshot s{}; s.board.width=6; s.board.height=5; s.board.minErase=3;
    s.automation.valid=s.automation.hpKnown=true; s.automation.maximumHP=10000;
    s.enemyCombo.valid=s.enemyCombo.bonus.valid=true;
    auto &leader=s.assistRecovery;
    leader.valid=leader.leaderGoalsKnown=leader.leaderAttackGoalsKnown=true; leader.leaderSignature=1;
    leader.leaderGoals.count=1; leader.leaderGoals.items[0]={PHOrbGoalMatch,63,1,8};
    leader.leaderMinimumTotalCombo=4; leader.leaderAttackGoals=leader.leaderGoals;
    leader.leaderAttackGoals.items[leader.leaderAttackGoals.count++]={PHOrbGoalMatch,31,1,3};
    leader.heartFourKnown=true; leader.heartFourProviders=28;
    leader.attackRoster.known=true; leader.attackRoster.signature=1; leader.attackRoster.colors=31;
    s.fourSkills.valid=s.fourSkills.healRateKnown=true; s.fourSkills.healRate=10000; s.fourSkills.healRateSignature=1;
    auto &member=s.automation.members[1]; member.active=true;
    auto &skill=s.fourSkills.members[1]; skill.known=true; skill.sourceSlot=1; skill.signature=1;
    bool capacity=false,link=false,losesHearts=false;
    for (unsigned i=0;i<2;++i) {
        unsigned cell=0;
        for (unsigned c=0;c<6;++c) for (unsigned n=0;n<inventories[i][c];++n) s.board.types[cell++]=uint8_t(c);
        s.automation.hp=hp[i];
        member.nativeCatalogIDs[0]=skill.catalogID=10004740; skill.activeSkill=skill.rootSkill=46319;
        member.charge=skill.cooldown=4; skill.effectCount=2;
        skill.effects[0]={173,{2,0,0,1}}; skill.effects[1]={141,{9,24,24}};
        unsigned after[6]{},projected=0,colors=0;
        Check(PHOrbFourProjectedCounts(s.board,skill,after,&projected,true,&colors) &&
            after[3]==(i ? 16u : 13u) && after[4]==(i ? 12u : 15u) &&
            PHOrbFourGoalComboCapacity(inventories[i],leader.leaderGoals)==7 &&
            PHOrbFourGoalComboCapacity(after,leader.leaderGoals,projected,colors)==7,
            "46319 guarantees two eight-link attack colours but leaves just two other cells");
        Check(!PHOrbFourConversionBenefit(s,1,true,&capacity,&link,&losesHearts) && !capacity && !link && losesHearts,
            "at recorded low HP retain the heart match instead of spending it for another possible link");
        auto healthy=s; healthy.automation.hp=5001;
        Check(!PHOrbFourConversionBenefit(healthy,1) &&
            PHOrbFourConversionBenefit(healthy,1,true,&capacity,&link,&losesHearts)==2 && !capacity && link && !losesHearts,
            "only a failed search can justify an extra attack link at equal Combo capacity");
        healthy.assistRecovery.attackRoster.known=false;
        Check(!PHOrbFourConversionBenefit(healthy,1,true),"unknown attack providers confer no extra link benefit");

        // Substitute one of the real CD5 offers into the same inventory and HP.
        struct Offer { unsigned card,skill; PHOrbFourEffect conversion; };
        const Offer offers[]={
            {10002235,43734,{20,{5,0,1,0}}},
            {10002237,43740,{20,{5,2,0,2}}},
            {10002238,43743,{20,{5,3,4,3}}}
        };
        member.charge=skill.cooldown=5; skill.effects[0]={117,{0,0,0,20}};
        for (const auto &offer:offers) {
            member.nativeCatalogIDs[0]=skill.catalogID=offer.card;
            skill.activeSkill=skill.rootSkill=offer.skill; skill.effects[1]=offer.conversion;
            Check(PHOrbFourProjectedCounts(s.board,skill,after) && !after[5] && PHOrbFourInventoryTier(s,after)==2 &&
                PHOrbFourHealingBenefit(s,1)==2000,
                "the actual 20% heals consume hearts but still supply the eight-link, attack and four Combo");
        }
    }
    // A deterministic conversion of the three dark orbs on board 13 leaves
    // the three hearts and adds light as a second eight-link attack colour.
    member.nativeCatalogIDs[0]=skill.catalogID=10000101; skill.activeSkill=skill.rootSkill=1001;
    skill.effectCount=1; skill.effects[0]={9,{4,3}};
    Check(PHOrbFourConversionBenefit(s,1,true,&capacity,&link,&losesHearts)==2 && link && !capacity && !losesHearts,
        "preserving three hearts permits extra link recovery even at low HP");
    leader.attackRoster.colors=1;
    Check(!PHOrbFourConversionBenefit(s,1,true),"a new link without an attacking member adds no recovery benefit");
    leader.attackRoster.colors=31; leader.leaderGoals.items[0].kind=PHOrbGoalExact;
    Check(!PHOrbFourConversionBenefit(s,1,true),"minimum-link recovery cannot justify an exact-size match");
    leader.leaderGoals.items[0].kind=PHOrbGoalMatch;
    // Exchange one light for an unlocked heart, then protect the three others.
    s.board.types[17]=5;
    for (unsigned cell=27;cell<30;++cell) s.board.flags[cell]=PHOrbFlagLocked;
    skill.effects[0]={20,{5,3,4,3}};
    Check(!PHOrbFourConversionBenefit(s,1,true,&capacity,&link,&losesHearts) && losesHearts,
        "three protected hearts cannot replace the effective four-heart group at equal Combo capacity");
}
static void FourRecoveryPolicyTests() {
    FourHealingPolicyTests();
    FourAlbertLinkRecoveryTests();
    {
        const unsigned lower[6]={3,0,0,0,0,3}; // One 30-cell fire/heart board, with unknown split.
        PHOrbGoalSet g{}; g.count=1; g.items[0]={PHOrbGoalMatch,63,1,15};
        Check(PHOrbFourInventoryFits(lower,g,4,9,33),"an unrestricted two-colour split guarantees at least 15 in one colour");
        g.items[0].length=16;
        Check(!PHOrbFourInventoryFits(lower,g,4,9,33),"a 15/15 split disproves a guarantee of 16");
        g.items[0]={PHOrbGoalMatch,1,1,8};
        Check(!PHOrbFourInventoryFits(lower,g,4,9,33),"the dominant colour need not be the named fire colour");
        g.items[0]={PHOrbGoalExact,63,1,8};
        Check(!PHOrbFourInventoryFits(lower,g,4,9,33),"a longest-colour bound must not imply an exact-size clause");
        g.items[0]={PHOrbGoalMatch,63,2,8};
        Check(!PHOrbFourInventoryFits(lower,g,4,9,33),"the single-group projection does not grant multiple eight-links");
        g.items[0]={PHOrbGoalColors,31,2,0};
        Check(!PHOrbFourInventoryFits(lower,g,4,9,33),"fire and hearts cannot provide two attacking colours");
        g.items[0]={PHOrbGoalMatch,63,1,8};
        Check(!PHOrbFourInventoryFits(lower,g,10,9,33),"an eight-link inventory never substitutes for missing Combo capacity");
        g.count=2; g.items[1]={PHOrbGoalCombo,0,9,0};
        Check(!PHOrbFourInventoryFits(lower,g,0,9,33),"an eight-link cannot also be counted as three Combos on the two-colour projection");
        g.items[1]={PHOrbGoalMatch,63,1,5};
        Check(PHOrbFourInventoryFits(lower,g,7,9,33),"a guaranteed eight-link also supplies the nested five-link on a random board");
        g.items[0]={PHOrbGoalMatch,1,1,8}; g.items[1]={PHOrbGoalCombo,0,9,0};
        const unsigned nineFire[6]={9,6,6,3,3,3},lowerWithLink[6]={8,0,0,0,0,3};
        Check(!PHOrbFourInventoryFits(nineFire,g,0) && !PHOrbFourInventoryFits(lowerWithLink,g,0,9,33),
            "known fire supply still incurs the eight-link cost on actual and partially known boards");
        g.items[1].count=8;
        Check(PHOrbFourInventoryFits(nineFire,g,0),"the known fire board admits its witnessed eight-Combo layout");
        auto disjoint=g; disjoint.items[0]={PHOrbGoalSquare,1,1,0}; disjoint.items[1]={PHOrbGoalFour,1,1,0};
        Check(!PHOrbFourInventoryFits(nineFire,disjoint,0),"a single fire square cannot also supply a separate fire four");
        disjoint.items[0]={PHOrbGoalPureColumn,1,1,0}; disjoint.items[1]={PHOrbGoalMatch,1,1,6};
        const unsigned twelveFire[6]={12,6,3,3,3,3};
        Check(!PHOrbFourInventoryFits(nineFire,disjoint,0) && PHOrbFourInventoryFits(twelveFire,disjoint,8) &&
            !PHOrbFourInventoryFits(twelveFire,disjoint,9),
            "4P projections charge a pure column and a longer same-color link separately");
        disjoint.items[1]={PHOrbGoalRow,2,1,0};
        Check(!PHOrbFourInventoryFits(twelveFire,disjoint,0) && !PHOrbFourGoalComboCapacity(twelveFire,disjoint),
            "no conversion can put a pure column and a full row on the same 4P release");
        const unsigned withHearts[6]={9,3,3,3,6,6};
        Check(!PHOrbFourCanReserveHeartFour(g,withHearts) && PHOrbFourInventoryFits(withHearts,g,0),
            "reserving four hearts and eight fire leaves only seven Combos although either reservation alone fits eight");
        g.items[0]={PHOrbGoalMatch,63,1,8};
        g.count=1;
        const unsigned board11[6]={4,4,3,5,6,8},board13[6]={5,8,4,4,3,6};
        Check(!PHOrbFourCanReserveHeartFour(g,board11,4) && PHOrbFourCanReserveHeartFour(g,board13,4),
            "only board 13 can set aside four hearts while preserving the eight-link inventory");
        g.items[0]={PHOrbGoalExact,32,1,3};
        Check(PHOrbFourCanReserveHeartFour(g,board11) && !PHOrbFourCanReserveHeartFour(g,board13),
            "an exact triple cannot share the same four hearts");
        g.items[0]={PHOrbGoalMatch,32,1,3};
        Check(PHOrbFourCanReserveHeartFour(g,board13) && !PHOrbFourCanReserveHeartFour(g,board13,8),
            "four hearts satisfy a minimum triple but use up one of this board's eight theoretical Combo groups");
        g.count=2; g.items[0]={PHOrbGoalColors,3,2,0}; g.items[1]={PHOrbGoalColors,35,3,0};
        Check(PHOrbFourCanReserveHeartFour(g,board13),"reserved hearts leave one shared fire-and-water requirement");
        std::swap(g.items[0],g.items[1]);
        Check(PHOrbFourCanReserveHeartFour(g,board13),"equivalent residual colour masks do not depend on clause order");
    }
    PHOrbSnapshot s{}; s.board.width=6; s.board.height=5; s.board.minErase=s.board.minMatch=3;
    for (unsigned i=0;i<30;++i) s.board.types[i]=i<13 ? 0 : 4; // Retained two-colour 0.5.87 inventory.
    auto &e=s.assistRecovery; e.valid=e.leaderGoalsKnown=e.leaderAttackGoalsKnown=true; e.leaderSignature=46291;
    e.leaderGoals.count=e.leaderAttackGoals.count=1;
    e.leaderGoals.items[0]={PHOrbGoalColors,31,4,0}; e.leaderAttackGoals.items[0]={PHOrbGoalColors,31,3,0};
    s.automation.valid=s.fourSkills.valid=true;
    auto &a=s.automation.members[1]; a.active=true; a.charge=6; a.nativeCatalogIDs[0]=10000101;
    auto &m=s.fourSkills.members[1]; m.known=true; m.sourceSlot=1; m.catalogID=a.nativeCatalogIDs[0];
    m.rootSkill=m.activeSkill=1001; m.signature=1;
    m.cooldown=6; m.effectCount=1; m.effects[0]={71,{0,1,2,3,4,5,-1,-1}};
    {
        auto linked=s; const unsigned counts[6]={9,6,6,3,3,3}; unsigned cell=0;
        for (unsigned c=0;c<6;++c) for (unsigned n=0;n<counts[c];++n) linked.board.types[cell++]=uint8_t(c);
        auto &leader=linked.assistRecovery;
        leader.leaderGoals.items[0]=leader.leaderAttackGoals.items[0]={PHOrbGoalMatch,1,1,8};
        leader.leaderMinimumTotalCombo=leader.leaderAttackMinimumCombo=9;
        linked.enemyCombo.valid=linked.enemyCombo.bonus.valid=true;
        auto &skill=linked.fourSkills.members[1]; skill.effectCount=2;
        skill.effects[0]={9,{2,1}}; skill.effects[1]={160,{1,1}};
        Check(PHOrbFourInventoryTier(linked,counts)==0 && PHOrbFourConversionBenefit(linked,1)==2,
            "a known conversion with one added Combo can repair the joint shortage before a spatial search");
        skill.effectCount=1;
        Check(!PHOrbFourConversionBenefit(linked,1),"the same conversion alone still cannot supply nine with the fire link");
    }
    Check(PHOrbFourConversionBenefit(s,1)==2,"six-colour board can repair full Ideal leader inventory");
    e.leaderMinimumTotalCombo=e.leaderAttackMinimumCombo=8;
    Check(!PHOrbFourConversionBenefit(s,1),"unknown active Combo evidence cannot justify the eight-Combo requirement");
    s.enemyCombo.valid=s.enemyCombo.bonus.valid=true;
    Check(!PHOrbFourConversionBenefit(s,1),"a random six-colour board can guarantee only six inventory groups without a bonus");
    s.enemyCombo.adjustmentTurns=0x401; s.enemyCombo.adjustment=2;
    Check(PHOrbFourConversionBenefit(s,1)==2,"existing active Combo bonus can make the six-colour lower bound sufficient");
    s.enemyCombo={};
    e.leaderMinimumTotalCombo=e.leaderAttackMinimumCombo=0;
    m.effects[0]={127,{1,2}};
    Check(PHOrbFourConversionBenefit(s,1)==1,"one water column can recover three attacking colours but not four");
    m.effects[0]={9,{0,4}};
    Check(!PHOrbFourConversionBenefit(s,1),"conversion removing a necessary colour has no recovery benefit");
    m.effects[0]={71,{0,1,2,3,4,5,-1,-1}};
    for (unsigned fault=0;fault<8;++fault) {
        auto bad=s;
        if (fault==0) bad.automation.members[1].charge=5;
        if (fault==1) bad.automation.members[1].bound=true;
        if (fault==2) bad.fourSkills.members[1].known=false;
        if (fault==3) bad.fourSkills.members[1].sourceSlot=2;
        if (fault==4) bad.automation.members[1].assistCatalogID=123;
        if (fault==5) bad.board.flags[0]=PHOrbFlagLocked;
        if (fault==6) bad.board.spinnerMask=1;
        if (fault==7) { bad.fourSkills.members[1].effectCount=2; bad.fourSkills.members[1].effects[1]={999,{}}; }
        Check(!PHOrbFourConversionBenefit(bad,1),"unready, unknown, wrong-source or unpredictable conversion cannot authorize a skill");
    }
    Check(!PHOrbFourConversionBenefit(s,0) && !PHOrbFourConversionBenefit(s,5) && !PHOrbFourConversionBenefit(s,6),
        "missing leader and extra evidence or an out-of-range slot cannot authorize conversion");
    unsigned counts[6]{};
    {
        auto board=s.board; std::fill_n(board.types,30,0);
        auto pattern=m; pattern.effects[0]={176,{63,33,33,33,63,3}};
        Check(PHOrbFourProjectedCounts(board,pattern,counts) && counts[3]==18 && counts[0]==12,
            "46322 converts the 18 outer cells of an unlocked 6x5 board to light");
        board.flags[0]=board.flags[7]=PHOrbFlagLocked;
        Check(PHOrbFourProjectedCounts(board,pattern,counts) && counts[3]==17 && counts[0]==13,
            "a locked corner is preserved while an interior lock has no effect");
        pattern.effectCount=2; pattern.effects[1]=pattern.effects[0]; pattern.effects[0]={172,{}};
        Check(PHOrbFourProjectedCounts(board,pattern,counts) && counts[3]==18,
            "unlocking before a fixed pattern includes the protected corner");
        board.flags[0]=board.flags[7]=0; pattern.effects[0]={71,{0,1,-1}};
        Check(!PHOrbFourProjectedCounts(board,pattern,counts),"a pattern after a shuffle cannot assume exact positions");
        board.types[1]=2; pattern.effectCount=1; pattern.effects[0]={176,{2,0,0,0,0,5}};
        Check(PHOrbFourProjectedCounts(board,pattern,counts) && counts[5]==1 && !counts[2],
            "the first mask starts at the top left and uses an index for the target colour");
        board.types[1]=5;
        Check(!PHOrbFourProjectedCounts(board,pattern,counts),"unchanged pattern cells give no conversion benefit");
        for (const auto &bad:{PHOrbFourEffect{176,{}},PHOrbFourEffect{176,{64}},PHOrbFourEffect{176,{-1}},
            PHOrbFourEffect{176,{1,0,0,0,0,6}},PHOrbFourEffect{176,{1,0,0,0,0,3,1}}})
            Check(!PHOrbFourEffectKnown(bad),"reject empty, out-of-board, random, hazard or extended patterns");
    }
    m.effects[0]={141,{12,44,0}};
    Check(PHOrbFourProjectedCounts(s.board,m,counts) && counts[2]==12 && counts[3]==12 && counts[5]==6,
        "native generation truncates in colour order at thirty positions, not twelve of every colour");
    m.effects[0]={71,{0,1,2,3,4,5,-1,-1}}; m.effectCount=2; m.effects[1]={154,{3,2}};
    Check(PHOrbFourProjectedCounts(s.board,m,counts) && counts[1]==6 && !counts[0],
        "post-board mask conversion keeps its own target colour instead of deleting that lower bound");
    m.effects[1]={127,{1,2}};
    Check(!PHOrbFourProjectedCounts(s.board,m,counts),"row positions after a random board cannot be invented");
    m.effectCount=2; m.effects[0]={172,{}}; m.effects[1]={71,{0,1,2,3,4,5,-1,-1}};
    s.board.flags[0]=PHOrbFlagLocked;
    Check(PHOrbFourConversionBenefit(s,1)==2,"known unlock before board replacement restores conservative eligibility");
    std::swap(m.effects[0],m.effects[1]);
    Check(!PHOrbFourConversionBenefit(s,1),"unlock after a locked random board cannot retroactively justify that board");

    s.board.flags[0]=0; e.leaderGoals={}; e.leaderAttackGoals={};
    e.leaderMinimumTotalCombo=e.leaderAttackMinimumCombo=8;
    s.enemyCombo.valid=s.enemyCombo.bonus.valid=true;
    const unsigned recorded[6]={6,8,8,1,2,5}; unsigned cell=0;
    for (unsigned c=0;c<6;++c) for (unsigned j=0;j<recorded[c];++j) s.board.types[cell++]=uint8_t(c);
    Check(PHOrbFourInventoryTier(s,recorded)==0,"recorded generation32 has seven actual groups for an eight-Combo leader");
    m.effectCount=2; m.effects[0]={71,{1,5,-1}}; m.effects[1]={160,{1,3}};
    unsigned capacity=0;
    Check(PHOrbFourProjectedCounts(s.board,m,counts,&capacity) && capacity==9 &&
        PHOrbFourConversionBenefit(s,1)==2,"Andromeda two-colour plus three Combo repairs the recorded shortage without predicting positions");
    m.effectCount=3; m.effects[2]={160,{1,2}};
    Check(PHOrbFourSkillCombo(m)==2 && PHOrbFourRequiredCombo(s,e.leaderGoals,8,PHOrbFourSkillCombo(m))==6,
        "recovery uses the final compound Combo replacement rather than adding or taking the maximum");
    m.effectCount=2;
    s.enemyCombo.adjustmentTurns=0x401; s.enemyCombo.adjustment=4;
    Check(PHOrbFourRequiredCombo(s,e.leaderGoals,8,3)==5 && !PHOrbFourConversionBenefit(s,1),
        "native replacement three does not stack with or improve the existing four-Combo buff");
    s.enemyCombo.adjustment=-2; s.enemyCombo.subtractTurns=0x401; s.enemyCombo.subtract=2;
    Check(PHOrbFourRequiredCombo(s,e.leaderGoals,8)==12 && PHOrbFourRequiredCombo(s,e.leaderGoals,8,3)==7,
        "replacement removes the signed active adjustment but preserves independent Combo subtraction");
    s.enemyCombo.adjustmentTurns=0; s.enemyCombo.subtractTurns=0;
    for (unsigned i=0;i<30;++i) s.board.types[i]=uint8_t(i/15);
    bool capacityRecovery=true;
    Check(!PHOrbFourConversionBenefit(s,1) && PHOrbFourConversionBenefit(s,1,true,&capacityRecovery)==2 && !capacityRecovery,
        "a sufficient board may use a Combo conversion only after a failed spatial search");
    m.effectCount=1; m.effects[0]={160,{1,3}};
    Check(!PHOrbFourConversionBenefit(s,1),"pure Combo skills remain outside the conversion capability");

    // 0.5.90 Nere board 8 and 0.5.102 board 7. The old inventory-only
    // estimate was seven/eight, but neither board can supply six first-wave groups.
    const unsigned concentrated[6]={3,2,1,20,2,2}; cell=0;
    for (unsigned c=0;c<6;++c) for (unsigned j=0;j<concentrated[c];++j) s.board.types[cell++]=uint8_t(c);
    e.leaderMinimumTotalCombo=e.leaderAttackMinimumCombo=6;
    m.effectCount=1; m.effects[0]={71,{4,5,-1}};
    const unsigned twentyTwo[6]={1,1,3,22,2,1};
    Check(PHOrbFourGoalComboCapacity(concentrated,e.leaderGoals)==5 && PHOrbFourInventoryTier(s,concentrated)==0 &&
        PHOrbFourConversionBenefit(s,1)==2 && PHOrbFourInventoryTier(s,twentyTwo)==0,
        "a proven first-wave shortage admits the existing conversion before spatial search");
    s.enemyCombo.adjustmentTurns=1; s.enemyCombo.adjustment=1;
    Check(PHOrbFourInventoryTier(s,twentyTwo)==2 && !PHOrbFourConversionBenefit(s,1),
        "confirmed Combo credit is deducted before testing the geometric ceiling");
    s.enemyCombo.adjustmentTurns=0;
    const unsigned spatial[6]={3,2,1,17,5,2}; cell=0;
    for (unsigned c=0;c<6;++c) for (unsigned j=0;j<spatial[c];++j) s.board.types[cell++]=uint8_t(c);
    Check(PHOrbFourInventoryTier(s,spatial)==2 && !PHOrbFourConversionBenefit(s,1) &&
        PHOrbFourConversionBenefit(s,1,true,&capacityRecovery)==2 && capacityRecovery,
        "an inventory-sufficient board still requires a failed search before capacity recovery");
    for (unsigned fault=0;fault<9;++fault) {
        auto bad=s; auto &skill=bad.fourSkills.members[1];
        if (fault==0) skill.effects[0]={71,{0,1,2,3,4,5,-1}}; // Lower guaranteed capacity.
        if (fault==1) skill.effects[0]={9,{2,3}}; // Seven groups remain seven.
        if (fault==2) skill.effects[0]={172,{}}; // Unlock alone is not a conversion.
        if (fault==3) bad.automation.members[1].charge=5;
        if (fault==4) bad.board.flags[0]=PHOrbFlagLocked;
        if (fault==5) { skill.effectCount=2; skill.effects[1]={999,{}}; }
        if (fault==6) {
            bad.assistRecovery.leaderGoals.count=bad.assistRecovery.leaderAttackGoals.count=1;
            bad.assistRecovery.leaderGoals.items[0]=bad.assistRecovery.leaderAttackGoals.items[0]={PHOrbGoalColors,1,1,0};
        }
        if (fault==7) {
            bad.enemyCombo.adjustmentTurns=0x401; bad.enemyCombo.adjustment=4;
            skill.effectCount=2; skill.effects[1]={160,{1,3}};
        }
        if (fault==8) skill.effects[0]={160,{1,3}};
        Check(!PHOrbFourConversionBenefit(bad,1,true),
            "failed search cannot justify lower/equal capacity, lost conditions, unready, unknown, locked or pure Combo effects");
    }
    const unsigned beforeFire[6]={3,5,5,4,5,8}, fire[6]={16,0,5,4,5,0};
    const unsigned beforeWood[6]={7,5,5,3,4,6}, wood[6]={0,5,18,3,4,0};
    e.heartFourKnown=true; e.heartFourProviders=2;
    const auto hearts=PHOrbFourSupplyFor(s,beforeFire);
    const auto red=PHOrbFourSupplyFor(s,fire);
    Check(hearts.effectiveFour && hearts.hearts==8 && !red.effectiveFour && !red.hearts && red.largest==16 && red.leaderUpper==8,
        "43734 spends the compatible four-heart supply while restoring HP on board 12");
    e.leaderMinimumTotalCombo=e.leaderAttackMinimumCombo=8;
    const auto green=PHOrbFourSupplyFor(s,wood);
    Check(!PHOrbFourSupplyFor(s,beforeWood).fourCompatible && green.largest==18 && !green.hearts && green.leaderUpper==8 &&
        PHOrbFourInventoryTier(s,wood)==2,
        "43740 on board 8 retains exactly the required eight groups, without reserving four of six hearts");
    Check(PHOrbFourSkillRank(false,2,2000,&hearts,6)>PHOrbFourSkillRank(false,2,2000,&red,4) &&
        PHOrbFourSkillRank(false,2,2000,&red,6)>PHOrbFourSkillRank(false,2,2000,&green,4) &&
        PHOrbFourSkillRank(true,0,2000,&green,6)>PHOrbFourSkillRank(true,2,0,&hearts,4) &&
        PHOrbFourSkillRank(false,2,2000,&green,6)>PHOrbFourSkillRank(false,2,1500,&hearts,4),
        "only equal heals compare heart supply, usable Combo and concentration before cooldown");
}
