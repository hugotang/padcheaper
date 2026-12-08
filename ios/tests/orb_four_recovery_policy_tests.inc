#include "PHOrbFourRecovery.h"
static void FourRecoveryPolicyTests() {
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
    Check(!PHOrbFourConversionBenefit(s,0) && !PHOrbFourConversionBenefit(s,5),"only the four selected members are eligible");
    unsigned counts[6]{};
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
    Check(PHOrbFourConversionBenefit(s,1)==2,"compound bonus can ease a failed spatial search despite sufficient inventory");
    m.effectCount=1; m.effects[0]={160,{1,3}};
    Check(!PHOrbFourConversionBenefit(s,1),"pure Combo skills remain outside the conversion capability");

    // 0.5.90 Nere board8: seven inventory groups with twenty light orbs;
    // full spatial search failed. A two-colour conversion guarantees nine
    // inventory groups but still requires a new route on the actual board.
    const unsigned concentrated[6]={3,2,1,20,2,2}; cell=0;
    for (unsigned c=0;c<6;++c) for (unsigned j=0;j<concentrated[c];++j) s.board.types[cell++]=uint8_t(c);
    e.leaderMinimumTotalCombo=e.leaderAttackMinimumCombo=6;
    m.effectCount=1; m.effects[0]={71,{4,5,-1}};
    Check(PHOrbFourInventoryTier(s,concentrated)==2 && !PHOrbFourConversionBenefit(s,1) &&
        PHOrbFourConversionBenefit(s,1,true)==2,"ordinary conversion improves capacity only after the unchanged board's failed search");
    for (unsigned fault=0;fault<9;++fault) {
        auto bad=s; auto &skill=bad.fourSkills.members[1];
        if (fault==0) skill.effects[0]={71,{0,1,2,3,4,5,-1}}; // Lower guaranteed capacity.
        if (fault==1) skill.effects[0]={9,{0,3}}; // Seven groups remain seven.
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
}
