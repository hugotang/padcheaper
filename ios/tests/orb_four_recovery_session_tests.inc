@interface FourConversionEngine : SmartOnceTestEngine {
@public
    bool fourArmed;
    bool changeTurnOnSettledRead;
    NSUInteger conversionCalls;
    PHOrbSkillResult conversionResult;
}
@end
@implementation FourConversionEngine
- (BOOL)armFourRecovery:(const PHOrbSnapshot *)state { fourArmed=state!=nullptr; return YES; }
- (BOOL)readSmartOnce:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    const BOOL result=[super readSmartOnce:state frame:frame reason:reason];
    if (result && changeTurnOnSettledRead) {
        ++live.multiplayer.turnSerial; state->multiplayer.turnSerial=live.multiplayer.turnSerial;
        changeTurnOnSettledRead=false;
    }
    return result;
}
- (BOOL)readAssistRecovery:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    const BOOL previous=multiplayerArmed; if (fourArmed) multiplayerArmed=YES;
    const BOOL result=[super readAssistRecovery:state frame:frame reason:reason]; multiplayerArmed=previous; return result;
}
- (BOOL)readEnemyCombo:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    const BOOL previous=multiplayerArmed; if (fourArmed) multiplayerArmed=YES;
    const BOOL result=[super readEnemyCombo:state frame:frame reason:reason]; multiplayerArmed=previous; return result;
}
- (BOOL)readFourRecovery:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    if (!fourArmed || ![super readSmartOnce:state frame:frame reason:reason]) return NO;
    state->automation.window=live.phase==2; return YES;
}
- (PHOrbSkillResult)useFourConversion:(NSUInteger)slot expected:(const PHOrbSnapshot *)expected frame:(PHBattleFrame)frame reason:(NSString **)reason {
    ++conversionCalls;
    if (!fourArmed || slot!=1 || !expected->fourSkills.valid) return PHOrbSkillRejected;
    if (conversionResult==PHOrbSkillStarted) { live.phase=22; live.automation.busy=true; live.automation.members[1].state=2; }
    return conversionResult;
}
@end
static void FourShortageBoard(SmartOnceTestEngine *engine,unsigned colors) {
    SmartMultiplayerBoard(engine,4);
    auto &s=engine->live; auto &e=s.assistRecovery;
    s.phase=2; s.moves=0; s.dragged=0; s.settled=true; s.boardTransition=false;
    for (unsigned i=0;i<30;++i) s.board.types[i]=uint8_t(i/6%colors);
    e.leaderGoals={}; e.leaderGoals.count=1; e.leaderGoals.items[0]={PHOrbGoalColors,31,4,0};
    e.leaderAttackGoals={}; e.leaderAttackGoals.count=1; e.leaderAttackGoals.items[0]={PHOrbGoalColors,31,3,0};
    e.leaderAttackGoalsKnown=true; e.leaderMinimumTotalCombo=e.leaderAttackMinimumCombo=0;
}
static void FourConversionSessionTests() {
    for (unsigned fault=0;fault<6;++fault) {
        auto e=[FourConversionEngine new]; FourShortageBoard(e,2); auto &s=e->live;
        s.assistRecovery.leaderGoals={}; s.assistRecovery.leaderAttackGoals={};
        s.assistRecovery.leaderMinimumTotalCombo=s.assistRecovery.leaderAttackMinimumCombo=8;
        std::fill_n(s.board.types,30,uint8_t(1)); // Ten inventory groups, only one spatial group.
        s.enemyCombo={}; s.enemyCombo.valid=s.enemyCombo.bonus.valid=true; s.fourSkills.valid=true;
        auto &m=s.fourSkills.members[1]; m.known=true; m.sourceSlot=1;
        m.catalogID=s.automation.members[1].nativeCatalogIDs[0]; m.activeSkill=m.rootSkill=43561;
        m.signature=1; m.cooldown=6; m.effectCount=2; m.effects[0]={71,{1,5,-1}}; m.effects[1]={160,{1,3}};
        s.automation.members[1].charge=fault==4 ? 5 : 6; s.automation.members[1].assistCatalogID=0;
        e->conversionResult=fault==5 ? PHOrbSkillUnavailable : PHOrbSkillStarted;
        auto session=[[PHOrbSession alloc] initWithEngine:e]; [session configureSettings:CommonTurnSettings()];
        Tick(session,e,Frame()); PHOrbSnapshot state{}; [session readFourBattle:&state frame:Frame() reason:nil];
        Check([session prepareFourBoard:&state frame:Frame() reason:nil]==0 && !e->conversionCalls,
            "inventory-sufficient board first tries a route without spending a skill");
        Check([session startFourBoard:&state frame:Frame() reason:nil],"failed-route fixture starts the owned board");
        now=NSProcessInfo.processInfo.systemUptime;
        for (unsigned i=0;i<2000 && ![session fourBoardRecoveryRequested] && !e->stages;++i) Tick(session,e,Frame());
        Check([session fourBoardRecoveryRequested] && !e->stages && !e->conversionCalls,
            "failed spatial Combo search requests outer-owner recovery before a weaker route");
        if (fault==1) {
            [session queueStop:@"manual stop"];
            Check(![session fourBoardRecoveryRequested] && ![session stageBusy] && !e->conversionCalls,
                "Stop revokes the queued skill recovery before any dispatch"); continue;
        }
        if (fault==2) ++s.multiplayer.clockStart;
        if (fault==3) s.automation.members[1].charge=0;
        [session readFourBattle:&state frame:Frame() reason:nil];
        const NSInteger prepared=[session prepareFourBoard:&state frame:Frame() reason:nil];
        if (fault==2 || fault==3) {
            Check(prepared<0 && !e->conversionCalls,"changed match or member evidence cancels deferred recovery");
            [session queueStop:@"fixture changed"]; continue;
        }
        if (fault>=4) {
            const double saved=[[session valueForKey:@"fourRetryBudgetLeft"] doubleValue];
            Check(prepared==0 && ![session fourPreparingBoard] && !e->stages && saved>0 && saved<=1,
                "unavailable recovery retains only the original remaining search budget");
            Check([session startFourBoard:&state frame:Frame() reason:nil] && UntilPhase(session,e,@"complete") &&
                [session.snapshot[@"goalPlan"][@"teamTurnTier"] isEqual:@"four-combo"] && e->releases==1 &&
                e->conversionCalls==(fault==5 ? 1u : 0u) && ![session fourBoardRecoveryRequested],
                "uncharged or native-unavailable recovery falls back once without repeating the failed full search or skill");
            [session queueStop:@"fixture fallback complete"]; continue;
        }
        Check(prepared==1 && e->conversionCalls==1 && !e->stages,"same-board Combo compound starts exactly once after failed search");
        s.phase=2; s.automation.busy=false; s.automation.members[1].state=0; ++s.automation.skillUses;
        s.fourReceipt={}; s.fourReceipt.valid=true; s.fourReceipt.slot=1; s.fourReceipt.skill=43561; s.fourReceipt.catalogID=m.catalogID;
        s.enemyCombo.adjustmentTurns=0x401; s.enemyCombo.adjustment=3;
        for (unsigned i=0;i<30;++i) s.board.types[i]=((i/6+i%6/3)%2) ? 1 : 5;
        Check([session prepareFourBoard:&state frame:Frame() reason:nil]==0 &&
            [session startFourBoard:&state frame:Frame() reason:nil] && UntilPhase(session,e,@"complete") &&
            e->conversionCalls==1 && e->releases==1,
            "confirmed compound rereads the real split board and completes one newly planned gesture");
        [session queueStop:@"fixture complete"];
    }
    for (unsigned fault=0;fault<6;++fault) {
        auto e=[FourConversionEngine new]; FourShortageBoard(e,2); auto &s=e->live;
        s.assistRecovery.leaderGoals={}; s.assistRecovery.leaderAttackGoals={};
        s.assistRecovery.leaderMinimumTotalCombo=s.assistRecovery.leaderAttackMinimumCombo=8;
        const unsigned counts[6]={6,8,8,1,2,5}; unsigned cell=0;
        for (unsigned c=0;c<6;++c) for (unsigned i=0;i<counts[c];++i) s.board.types[cell++]=uint8_t(c);
        s.enemyCombo={}; s.enemyCombo.valid=s.enemyCombo.bonus.valid=true;
        s.fourSkills.valid=true; auto &m=s.fourSkills.members[1];
        m.known=true; m.sourceSlot=1; m.catalogID=s.automation.members[1].nativeCatalogIDs[0];
        m.activeSkill=m.rootSkill=43561; m.signature=1; m.cooldown=6; m.effectCount=2;
        m.effects[0]={71,{1,5,-1}}; m.effects[1]={160,{1,3}};
        s.automation.members[1].charge=6; s.automation.members[1].assistCatalogID=0;
        e->conversionResult=PHOrbSkillStarted;
        if (fault==4) e->failEnemyCombo=YES;
        if (fault==5) s.automation.members[1].charge=5;
        auto session=[[PHOrbSession alloc] initWithEngine:e]; Tick(session,e,Frame());
        PHOrbSnapshot before{}; Check([session readFourBattle:&before frame:Frame() reason:nil],"Combo recovery reads smart fixed-team board");
        const NSInteger result=[session prepareFourBoard:&before frame:Frame() reason:nil];
        if (fault>=4) {
            Check(!result && !e->conversionCalls && !e->fourArmed,"unknown Combo evidence or uncharged member cannot cast");
            [session queueStop:@"fixture end"]; continue;
        }
        Check(result==1 && e->conversionCalls==1,"empty orb goals no longer hide the actual eight-Combo shortage");
        ++s.automation.skillUses; s.phase=2; s.automation.busy=false; s.automation.members[1].state=0;
        s.fourReceipt={}; s.fourReceipt.valid=true; s.fourReceipt.slot=1; s.fourReceipt.skill=43561; s.fourReceipt.catalogID=m.catalogID;
        s.enemyCombo.adjustmentTurns=fault==2 ? 0 : 0x401; s.enemyCombo.adjustment=fault==1 ? 2 : 3;
        if (fault==3) e->failEnemyCombo=YES;
        for (unsigned i=0;i<30;++i) s.board.types[i]=i<12 ? 1 : 5;
        PHOrbSnapshot after{}; const NSInteger finished=[session prepareFourBoard:&after frame:Frame() reason:nil];
        Check((fault ? finished<0 : finished==0 && after.enemyCombo.adjustment==3) && e->conversionCalls==1 && !e->stages,
            "compound completion requires exact source receipt, actual board and active native plus-three bonus");
        [session queueStop:@"fixture end"];
    }
    for (unsigned fault=0;fault<11;++fault) {
        auto e=[FourConversionEngine new]; FourShortageBoard(e,2);
        auto &s=e->live; s.fourSkills.valid=true;
        s.automation.members[1].nativeCatalogIDs[0]=10000101;
        auto &m=s.fourSkills.members[1]; m.known=true; m.sourceSlot=1; m.catalogID=s.automation.members[1].nativeCatalogIDs[0];
        m.activeSkill=m.rootSkill=1001; m.cooldown=4; m.signature=1; m.effectCount=1; m.effects[0]={71,{0,1,2,3,4,5,-1,-1}};
        s.automation.members[1].charge=5; s.automation.members[1].assistCatalogID=0;
        e->conversionResult=fault==4 ? PHOrbSkillUnavailable : PHOrbSkillStarted;
        auto session=[[PHOrbSession alloc] initWithEngine:e]; Tick(session,e,Frame());
        if (fault==8) {
            NSMutableDictionary *profiles=[PHOrbDefaultProfiles() mutableCopy]; profiles[@"fourSkillRecovery"]=@NO;
            Check([session configureProfiles:profiles],"conversion preference can be disabled before the match");
        }
        PHOrbSnapshot before{};
        Check([session readFourBattle:&before frame:Frame() reason:nil],"conversion fixture reads the current smart board");
        const NSInteger first=[session prepareFourBoard:&before frame:Frame() reason:nil];
        if (fault==8) {
            Check(first==0 && !e->conversionCalls && !e->fourArmed,"disabled recovery grants no native skill capability");
            continue;
        }
        Check(first==(fault==4 ? 0 : 1) && e->conversionCalls==1,"only one beneficial ready member is attempted");
        if (fault==4) {
            Check([session prepareFourBoard:&before frame:Frame() reason:nil]==0 && e->conversionCalls==1 && !e->fourArmed,
                "native unavailable proceeds with the actual board without repeating the skill"); continue;
        }
        Check([session stageBusy] && ![session configureProfiles:PHOrbDefaultProfiles()] && !e->stages,
            "pending conversion prevents preference changes and has emitted no gesture");
        if (fault==5) {
            [session queueStop:@"manual stop"];
            Check(!e->fourArmed && ![session fourPreparingBoard] && e->conversionCalls==1 && !e->stages,
                "Stop revokes the dedicated skill capability without replaying it"); continue;
        }
        if (fault==7) {
            [session setValue:@(NSProcessInfo.processInfo.systemUptime-9) forKey:@"fourRecoveryAt"];
            Check([session prepareFourBoard:&before frame:Frame() reason:nil]<0 && e->conversionCalls==1 && !e->stages,
                "missing native receipt reaches its original deadline without another skill or puzzle");
            [session queueStop:@"fixture timeout"]; continue;
        }
        ++s.automation.skillUses; s.fourReceipt={}; s.fourReceipt.valid=true; s.fourReceipt.skill=1001;
        s.fourReceipt.catalogID=m.catalogID; s.fourReceipt.slot=1;
        if (fault==1) ++s.fourReceipt.skill;
        if (fault==2) ++s.multiplayer.clockStart;
        if (fault==3) ++s.automation.skillUses;
        if (fault==6) s.automation.skillUses=before.automation.skillUses;
        if (fault==9) {
            PHOrbSnapshot acknowledged{};
            Check([session prepareFourBoard:&acknowledged frame:Frame() reason:nil]==1 &&
                [session fourPreparingBoard],"the exact receipt can precede the end of the skill animation");
            s.automation.skillUses=before.automation.skillUses;
        }
        s.phase=2; s.automation.busy=false; s.automation.members[1].state=0;
        if (fault==10) e->changeTurnOnSettledRead=true;
        for (unsigned i=0;i<30;++i) s.board.types[i]=uint8_t(i/6); // Actual receipt board, not the projected six-colour layout.
        PHOrbSnapshot after{};
        const NSInteger result=[session prepareFourBoard:&after frame:Frame() reason:nil];
        if (!fault) Check(result==0 && !e->fourArmed && ![session fourPreparingBoard] &&
            !std::memcmp(after.board.types,s.board.types,30) && e->conversionCalls==1,
            "matching source receipt settles onto the real native board");
        else Check(result<0 && e->conversionCalls==1 && !e->stages,"wrong or missing receipt, extra use or replaced match stops without resend");
        [session queueStop:@"fixture end"];
    }
    for (unsigned colors:{2u,3u}) {
        auto e=[FourConversionEngine new]; FourShortageBoard(e,colors);
        NSMutableDictionary *settings=[CommonTurnSettings() mutableCopy]; settings[@"mode"]=@"combo"; settings[@"goals"]=@[];
        auto session=TeamOnceSession(e,settings);
        Check(UntilPhase(session,e,@"complete") && e->releases==1 && !e->conversionCalls && !e->fourArmed,
            "smart manual once can fall back but never casts or arms a conversion");
        Check([session.snapshot[@"goalPlan"][@"teamTurnTier"] isEqual:colors==2 ? @"four-combo" : @"four-attack"],
            "two colours select first-wave Combo and three preserve Ideal attack conditions");
        Check([session.snapshot[@"searchTrace"][@"fourComboBeforeAttack"] boolValue]==(colors==2),
            "only the final Combo tier changes the optional attack ranking");
    }
    {
        auto e=[SmartOnceTestEngine new]; FourShortageBoard(e,2);
        auto session=TeamOnceSession(e,CommonTurnSettings());
        Check(UntilPhase(session,e,@"stopped") && !e->releases,
            "4P fallback still refuses an impossible manually required shape");
    }
    for (bool smart:{false,true}) {
        auto e=[SmartOnceTestEngine new]; FourShortageBoard(e,2);
        auto session=[[PHOrbSession alloc] initWithEngine:e];
        NSMutableDictionary *settings=[CommonTurnSettings() mutableCopy]; settings[@"mode"]=@"manual";
        settings[@"goals"]=@[@{@"kind":@"colors",@"colors":@31,@"count":@4,@"length":@0}];
        NSMutableDictionary *profiles=[PHOrbDefaultProfiles() mutableCopy]; profiles[@"onceSmartPlanning"]=@(smart); profiles[@"fourComboFallback"]=@NO;
        Check([session configureSettings:settings] && [session configureProfiles:profiles],"strict/disabled fallback fixture configures");
        Tick(session,e,Frame()); [session queueOnce];
        Check(UntilPhase(session,e,@"stopped") && !e->releases && !e->skillAttempts,
            "strict or disabled fallback never silently drops impossible leader requirements");
    }
    {
        auto e=[SmartOnceTestEngine new]; FourShortageBoard(e,2);
        auto session=[[PHOrbSession alloc] initWithEngine:e];
        Check([session configureSettings:CommonTurnSettings()],"one-match fallback fixture retains saved solo settings");
        Tick(session,e,Frame()); PHOrbSnapshot current{};
        Check([session readFourBattle:&current frame:Frame() reason:nil] &&
            [session startFourBoard:&current frame:Frame() reason:nil] && UntilPhase(session,e,@"complete") &&
            [session.snapshot[@"goalPlan"][@"teamTurnTier"] isEqual:@"four-combo"],"short board uses one-match Combo fallback");
        const double firstDeadline=[session.snapshot[@"searchTrace"][@"fourSharedDeadline"] doubleValue];
        FourShortageBoard(e,4); ++e->live.wave; ++e->live.multiplayer.turnSerial;
        Check([session readFourBattle:&current frame:Frame() reason:nil] &&
            [session startFourBoard:&current frame:Frame() reason:nil] && UntilPhase(session,e,@"complete") &&
            [session.snapshot[@"goalPlan"][@"teamTurnTier"] isEqual:@"four-player"] && e->releases==2 &&
            [session.snapshot[@"searchTrace"][@"fourSharedDeadline"] doubleValue]>firstDeadline,
            "a newly authorized board restores full leader conditions and gets its own search deadline");
    }
    {
        auto e=[SmartOnceTestEngine new]; FourShortageBoard(e,4);
        e->live.assistRecovery.leaderMinimumTotalCombo=99;
        e->live.assistRecovery.leaderAttackMinimumCombo=99;
        auto session=[[PHOrbSession alloc] initWithEngine:e];
        Check([session configureSettings:CommonTurnSettings()],"impossible native total-Combo fixture configures");
        Tick(session,e,Frame()); PHOrbSnapshot current{};
        const double began=NSProcessInfo.processInfo.systemUptime;
        Check([session readFourBattle:&current frame:Frame() reason:nil] &&
            [session startFourBoard:&current frame:Frame() reason:nil] && UntilPhase(session,e,@"complete") &&
            [session.snapshot[@"goalPlan"][@"teamTurnTier"] isEqual:@"four-combo"] && e->releases==1,
            "native total-Combo limits can fall through full and attack tiers before search");
        Check([session.snapshot[@"searchTrace"][@"fourSharedDeadline"] doubleValue]<=began+1.1,
            "total-Combo fallback retains the original at-most-one-second planning deadline");
    }
}
