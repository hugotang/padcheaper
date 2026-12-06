// Bounded integration fixture: real template settings and selected awakenings,
// synthetic per-member ATK and a single legal equal-color swap.
#include "orb_attack_fixture.h"
static void MasterRainbowSessionTests() {
    NSData *data=[NSData dataWithContentsOfFile:@"ios/templates/mami-gamewith-565705/team-plan.json"];
    NSDictionary *plan=data ? [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL] : nil;
    NSDictionary *profile=plan ? PHOrbProfileFromPlan(plan,NULL) : nil;
    Check(profile!=nil,"Mami x Nagisa template parses for master-rainbow integration");
    if (!profile) return;
    NSArray *slots=plan[@"formation"][@"slots"];
    for (unsigned slot=1;slot<6;++slot)
        Check([slots[slot][@"body"][@"superAwakening"] unsignedIntValue]==142,
            "the template retains every selected all-stats-plus super awakening");
    for (unsigned outcome=0;outcome<4;++outcome) {
        auto e=[FixedTestEngine new]; CommonTeamBoard(e,false);
        auto &s=e->live; auto &b=s.board;
        const uint8_t five[]={0,0,0,1,1,1, 2,2,2,3,3,3, 4,4,4,5,5,5, 1,2,3,4,5,0, 2,3,4,5,0,1};
        std::copy(std::begin(five),std::end(five),b.types);
        b.fixedStart=1; b.tapeMask=((UINT64_C(1)<<30)-1)&~UINT64_C(3);
        for (unsigned i=0;i<30;++i) b.flags[i]=(b.tapeMask&(UINT64_C(1)<<i)) ? PHOrbFlagTape : 0;
        s.automation.hp=s.automation.maximumHP;
        auto &a=s.assistRecovery; a.healing={}; a.heartFourProviders=0;
        a.leaderGoals={}; a.leaderGoals.count=1; a.leaderGoals.items[0]={PHOrbGoalColors,31,4,0};
        a.leaderShieldGoals=a.leaderGoals; a.leaderShieldKnown=a.leaderAttackFloorKnown=true;
        a.attackRoster=AttackRosterFixture(); auto &r=a.attackRoster;
        r.colors=31;
        const unsigned attrs[]{3,3,0,1,4,3};
        const unsigned sub[]{1,3,1,2,3,2};
        for (unsigned slot=0;slot<6;++slot) {
            auto &m=r.members[slot]; m=r.members[0];
            m.number=slot ? [slots[slot][@"body"][@"id"] unsignedIntValue] : 14452;
            std::fill(std::begin(m.attribute),std::end(m.attribute),0);
            m.attribute[attrs[slot]]=100; m.attribute[sub[slot]]+=20;
            m.masterRainbow=slot==0 && outcome!=3 ? 1 : 0;
            s.automation.members[slot].number=uint16_t(m.number);
        }
        s.enemyCombo.bonus.valid=true; s.masterClock={300,0,true,false};
        NSMutableDictionary *settings=[profile[@"settings"] mutableCopy]; settings[@"rules"]=@[];
        auto session=TeamOnceSession(e,settings);
        Check(UntilPhase(session,e,@"arming"),"real Mami template board goals reach a bounded one-shot route");
        NSDictionary *prediction=session.snapshot[@"searchTrace"][@"evaluation"][@"masterRainbow"];
        Check([prediction[@"effectiveCount"] unsignedIntValue]==(outcome==3 ? 0 : 1) &&
            [prediction[@"predictedActive"] boolValue]==(outcome!=3),
            "template name cannot add awakenings absent from the actual effective roster");
        if (outcome==1) s.masterClock.elapsedFrames=301;
        if (outcome==2) s.masterClock.known=false;
        Check(UntilPhase(session,e,@"complete") && e->releases==1,
            "loss of optional master timing does not interrupt a legal mandatory-goal route");
        NSDictionary *release=[session.snapshot[@"executionHistory"] lastObject][@"releaseEvaluation"];
        Check([release[@"goalsMet"] boolValue] &&
            [release[@"masterRainbow"][@"predictedActive"] boolValue]==(outcome==0) &&
            ![release[@"masterRainbow"][@"nativeActivationVerified"] boolValue],
            "release diagnostics distinguish actual clock evidence from predicted activation");
        Check([session.snapshot[@"goals"] isEqual:settings[@"goals"]] && !e->skillAttempts,
            "master preference preserves the template goals and starts no skills");
        [session queueStop:@"master rainbow fixture complete"];
    }
}
