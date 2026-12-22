#include "PHOrbFourRecovery.h"
#include "orb_four_long_match_fixture.h"
#include "orb_four_dain_fixture.h"

@interface FourConversionEngine : SmartOnceTestEngine {
@public
    bool fourArmed,afterSearchFailure;
    bool changeTurnOnSettledRead;
    NSUInteger conversionCalls;
    NSUInteger healingCalls;
    PHOrbSkillResult conversionResult;
}
@end
@implementation FourConversionEngine
- (BOOL)armFourRecovery:(const PHOrbSnapshot *)state afterSearchFailure:(BOOL)failed {
    fourArmed=state!=nullptr; afterSearchFailure=fourArmed && failed; return YES;
}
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
- (PHOrbSkillResult)useFourConversion:(NSUInteger)slot expected:(const PHOrbSnapshot *)expected frame:(PHBattleFrame)frame
    diagnostics:(NSDictionary **)diagnostics reason:(NSString **)reason {
    ++conversionCalls;
    if (!fourArmed || !PHOrbFourConversionBenefit(*expected,unsigned(slot),afterSearchFailure))
        return PHOrbSkillRejected;
    if (reason) *reason=conversionResult==PHOrbSkillUnavailable ? @"fixture native unavailable" : nil;
    if (diagnostics) *diagnostics=@{@"reasonCode":conversionResult==PHOrbSkillUnavailable ? @"native-can-use-false" : @"started",
        @"nativeCanUseCalled":@YES,@"nativeCanUseResult":@(conversionResult==PHOrbSkillStarted),
        @"nativeStartCalled":@(conversionResult==PHOrbSkillStarted),@"afterSearchFailure":@(afterSearchFailure)};
    if (conversionResult==PHOrbSkillStarted) { live.phase=22; live.automation.busy=true; live.automation.members[slot].state=2; }
    return conversionResult;
}
- (PHOrbSkillResult)useFourHealing:(NSUInteger)slot expected:(const PHOrbSnapshot *)expected frame:(PHBattleFrame)frame
    diagnostics:(NSDictionary **)diagnostics reason:(NSString **)reason {
    ++healingCalls;
    if (!fourArmed || !PHOrbFourHealingBenefit(*expected,unsigned(slot))) return PHOrbSkillRejected;
    if (diagnostics) *diagnostics=@{@"purpose":@"hp-recovery",@"nativeCanUseCalled":@YES,
        @"nativeStartCalled":@(conversionResult==PHOrbSkillStarted)};
    if (conversionResult==PHOrbSkillStarted) { live.phase=22; live.automation.busy=true; live.automation.members[slot].state=2; }
    return conversionResult;
}
@end
static void FourShortageBoard(SmartOnceTestEngine *engine,unsigned colors) {
    SmartMultiplayerBoard(engine,4);
    auto &s=engine->live; auto &e=s.assistRecovery;
    s.phase=2; s.moves=0; s.dragged=0; s.settled=true; s.boardTransition=false;
    for (unsigned slot=1;slot<=4;++slot) {
        auto &a=s.automation.members[slot];
        a.sourceCatalogIDs[0]=a.number;
        a.nativeCatalogIDs[0]=10000000u+a.number;
    }
    for (unsigned i=0;i<30;++i) s.board.types[i]=uint8_t(i/6%colors);
    e.leaderGoals={}; e.leaderGoals.count=1; e.leaderGoals.items[0]={PHOrbGoalColors,31,4,0};
    e.leaderAttackGoals={}; e.leaderAttackGoals.count=1; e.leaderAttackGoals.items[0]={PHOrbGoalColors,31,3,0};
    e.leaderAttackGoalsKnown=true; e.leaderMinimumTotalCombo=e.leaderAttackMinimumCombo=0;
}
// CommonTeamBoard permits only the equal-colour swap at 24 -> 25. The
// inventory admits 10 triples but the only legal release has seven groups.
static void FourSevenComboBoard(PHOrbSnapshot &state) {
    const uint8_t cells[]={1,1,1,2,2,2, 2,2,2,1,1,1, 1,1,1,2,2,2, 3,3,3,3,3,3, 3,3,3,3,3,3};
    std::copy_n(cells,30,state.board.types);
    state.assistRecovery.leaderGoals={}; state.assistRecovery.leaderAttackGoals={};
    state.assistRecovery.leaderMinimumTotalCombo=state.assistRecovery.leaderAttackMinimumCombo=8;
    state.enemyCombo={}; state.enemyCombo.valid=state.enemyCombo.bonus.valid=true;
}
@interface PHOrbSession (FourRecoveryBoundaryTests)
- (void)beginSolve;
- (BOOL)tryNextFourPlan:(NSString *)status goals:(NSArray *)goals;
@end
static void FourAlbertConversionSessionTests() {
    const unsigned inventory[][6]={{2,5,7,6,5,5},{4,7,6,5,2,6},{5,8,4,4,3,6},{4,4,3,5,6,8}};
    const unsigned hp[]={9260,7075,1427,3974};
    const uint32_t catalogs[]={9006657,10001346,10003509,10002395,10004740};
    const uint32_t skills[]={0,36062,43558,36063,46319};
    for (unsigned scenario=0;scenario<7;++scenario) {
        auto e=[FourConversionEngine new]; FourShortageBoard(e,2); auto &s=e->live;
        const unsigned board=scenario>=5 ? 3 : scenario<3 ? scenario : 0;
        SetLeaderContextFixture(&s,6657,43618,13834,0); SetExtraLeaderFixture(&s);
        s.leaderContext.catalogIDs[0]=s.leaderContext.parameterIDs[0]=catalogs[0];
        s.leaderContext.extraSelection=s.leaderContext.extraRecord=10000051; s.leaderContext.extraSkill=48674;
        auto &leader=s.assistRecovery; leader.leaderGoals.items[0]={PHOrbGoalMatch,63,1,8};
        leader.leaderAttackGoals=leader.leaderGoals; leader.leaderMinimumTotalCombo=4;
        s.board.tapeMask=0; s.board.fixedStart=0; std::fill_n(s.board.flags,30,0);
        // Boards 6 and 7 retain inventory only. The cell order here is synthetic.
        unsigned cell=0;
        for (unsigned c=0;c<6;++c) for (unsigned n=0;n<inventory[board][c];++n) s.board.types[cell++]=uint8_t(c);
        if (scenario==6) {
            // Board 11's released layout, with only a same-colour swap left
            // open to exercise the real Session preference on a known route.
            const uint8_t layout[]={4,2,3,3,3,0, 0,1,1,1,3,0, 5,5,5,2,3,0, 5,5,5,5,5,1, 2,4,4,4,4,4};
            std::copy_n(layout,30,s.board.types); s.board.fixedStart=13;
            s.board.tapeMask=((UINT64_C(1)<<30)-1)&~(UINT64_C(3)<<12);
            for (unsigned i=0;i<30;++i) if (s.board.tapeMask&(UINT64_C(1)<<i)) s.board.flags[i]=PHOrbFlagTape;
        }
        s.automation.hpKnown=true; s.automation.hp=hp[board]; s.automation.maximumHP=10000;
        leader.heartFourKnown=true; leader.heartFourProviders=10;
        s.enemyCombo={}; s.enemyCombo.valid=s.enemyCombo.bonus.valid=true; s.fourSkills.valid=true;
        for (unsigned slot=0;slot<5;++slot) {
            auto &a=s.automation.members[slot]; a.nativeCatalogIDs[0]=catalogs[slot];
            a.number=a.sourceCatalogIDs[0]=uint16_t(catalogs[slot]%100000u); a.assistCatalogID=0; a.selection=0;
            if (!slot) continue;
            auto &m=s.fourSkills.members[slot]; m.sourceSlot=slot; m.catalogID=catalogs[slot];
            m.rootSkill=m.activeSkill=skills[slot]; m.signature=slot; a.charge=m.cooldown=slot==4 ? 4 : 6;
            m.known=slot==2 || slot==4; if (!m.known) m.unsupportedEffect=90;
        }
        auto &g=s.fourSkills.members[4]; g.effectCount=2; g.effects[0]={173,{2,0,0,1}}; g.effects[1]={141,{9,24,24}};
        if (board<2) s.automation.members[4].charge=uint16_t(board+1);
        auto &a=s.automation.members[2]; auto &m=s.fourSkills.members[2]; m.effectCount=2;
        m.effects[0]={71,{0,5,-1}}; m.effects[1]={160,{1,3}}; e->conversionResult=PHOrbSkillStarted;
        if (scenario==3) a.charge=5;
        if (scenario==4) s.board.flags[0]|=PHOrbFlagLocked;
        if (scenario==5) {
            // Hypothetical selection of the first offer's 20% heal instead
            // of Yamato on recorded board 11, whose only eight-link is hearts.
            a.number=a.sourceCatalogIDs[0]=2239; a.nativeCatalogIDs[0]=m.catalogID=10002239;
            m.rootSkill=m.activeSkill=43746; a.charge=m.cooldown=5;
            m.effects[0]={117,{0,0,0,20}}; m.effects[1]={20,{5,4,3,4}};
            s.fourSkills.healRateKnown=true; s.fourSkills.healRateSignature=1; s.fourSkills.healRate=10000;
        }
        auto session=[[PHOrbSession alloc] initWithEngine:e]; Tick(session,e,Frame());
        PHOrbSnapshot state{}; Check([session readFourBattle:&state frame:Frame() reason:nil],"Albert preparation reads its current board");
        const NSInteger prepared=[session prepareFourBoard:&state frame:Frame() reason:nil];
        NSDictionary *trace=session.snapshot[@"fourSkillRecovery"];
        if (scenario<2) {
            Check(prepared==1 && e->conversionCalls==1 && !e->healingCalls && [trace[@"skill"] unsignedIntValue]==43558 &&
                [trace[@"slot"] unsignedIntValue]==3 && [trace[@"candidates"][2][@"projectedRemainingColors"] unsignedIntValue]==33 &&
                [trace[@"candidates"][2][@"projectedTier"] unsignedIntValue]==2 && [trace[@"candidates"][4][@"reason"] isEqual:@"not-charged"] &&
                [trace[@"purpose"] isEqual:@"leader-conversion"],
                "both recorded inventories lacking eight of one colour admit the charged fire/heart +3 conversion");
            s.phase=2; s.automation.busy=false; a.state=0; ++s.automation.skillUses;
            s.fourReceipt={}; s.fourReceipt.valid=true; s.fourReceipt.slot=2; s.fourReceipt.catalogID=m.catalogID; s.fourReceipt.skill=43558;
            s.enemyCombo.adjustmentTurns=0x401; s.enemyCombo.adjustment=3;
            for (unsigned i=0;i<30;++i) s.board.types[i]=(i%3==board) ? 0 : 5;
            Check([session prepareFourBoard:&state frame:Frame() reason:nil]==0 && !std::memcmp(state.board.types,s.board.types,30) &&
                [session.snapshot[@"fourSkillRecovery"][@"confirmedComboBonus"] unsignedIntValue]==3 &&
                [session.snapshot[@"fourSkillRecovery"][@"receipt"] boolValue] &&
                [session prepareFourBoard:&state frame:Frame() reason:nil]==0 && e->conversionCalls==1,
                "the exact slot-three receipt and active Combo lead to a fresh board without a second attempt");
        } else if (scenario==5) {
            Check(prepared==1 && e->healingCalls==1 && !e->conversionCalls && [trace[@"projectedHPGain"] unsignedIntValue]==2000 &&
                [trace[@"heartFourProviders"] unsignedIntValue]==10 && ![trace[@"heartFourPreferred"] boolValue] && ![trace[@"heartFourInventoryCompatible"] boolValue] &&
                ![trace[@"healingDeferredForHeartFour"] boolValue],
                "holding a ready 20-percent healer would allow it when an eight-heart leader group exhausts the four-heart donors");
        } else if (scenario==6) {
            Check(prepared==0 && !e->conversionCalls && !e->healingCalls && ![trace[@"heartFourInventoryCompatible"] boolValue] &&
                [session startFourBoard:&state frame:Frame() reason:nil] && UntilPhase(session,e,@"complete"),
                "the roster without a healer still releases the required eight-heart group");
            NSDictionary *plan=session.snapshot[@"goalPlan"],*release=[session.snapshot[@"executionHistory"] lastObject];
            Check(![plan[@"fourHeartFourPreference"] boolValue] && [plan[@"fourHeartRecoveryPreference"] boolValue] &&
                [release[@"releaseEvaluation"][@"goalsMet"] boolValue] && [release[@"releaseEvaluation"][@"firstWaveCombos"] unsignedIntValue]==5 &&
                [release[@"search"][@"heartFourGuidePasses"] isEqual:@0] && !e->healingCalls && !e->conversionCalls,
                "when all eight hearts belong to the leader link, the puzzle values their ordinary healing and skips the four-heart pass");
        } else {
            Check(prepared==0 && !e->conversionCalls && !e->healingCalls,
                "a sufficient critical board, uncharged source or locked random board never dispatches this non-healing skill");
            if (scenario==2) Check([trace[@"needsHealing"] boolValue] && [trace[@"heartFourPreferred"] boolValue] &&
                ![trace[@"healingDeferredForHeartFour"] boolValue] && [trace[@"status"] isEqual:@"no-beneficial-ready-skill"],
                "critical HP checks for actual healing while retaining its separate four-heart puzzle preference");
            if (scenario==4) Check([trace[@"candidates"][2][@"reason"] isEqual:@"projection-unavailable"] &&
                trace[@"candidates"][2][@"projectedLeaderComboCapacity"]==NSNull.null,
                "a locked random conversion still has no reliable projection");
        }
        [session queueStop:@"Albert skill fixture complete"];
    }
}
static void FourSpatialConversionSessionTests() {
    for (unsigned fault=0;fault<8;++fault) {
        auto e=[FourConversionEngine new]; FourShortageBoard(e,2); auto &s=e->live;
        // Retain 0.5.90 generation 97 for the immediate shortage. Move three
        // light orbs to dark for the separate, still feasible inventory case.
        const uint8_t types[30]={3,3,4,1,3,3, 3,3,0,2,3,3, 3,3,5,0,3,3,
            3,3,1,4,3,3, 3,3,5,0,3,3};
        std::copy_n(types,30,s.board.types);
        if (fault!=7) for (unsigned i:{5u,11u,17u}) s.board.types[i]=4;
        s.assistRecovery.leaderGoals={}; s.assistRecovery.leaderGoals.count=1;
        s.assistRecovery.leaderGoals.items[0]={PHOrbGoalMatch,31,1,3};
        s.assistRecovery.leaderAttackGoals=s.assistRecovery.leaderGoals;
        s.assistRecovery.leaderMinimumTotalCombo=s.assistRecovery.leaderAttackMinimumCombo=6;
        s.enemyCombo={}; s.enemyCombo.valid=s.enemyCombo.bonus.valid=true; s.fourSkills.valid=true;
        auto &m=s.fourSkills.members[1]; m.known=true; m.sourceSlot=1;
        m.catalogID=s.automation.members[1].nativeCatalogIDs[0]; m.activeSkill=m.rootSkill=46319;
        m.signature=1; m.cooldown=4; m.effectCount=1; m.effects[0]={71,{4,5,-1}};
        if (fault==1) m.effects[0]={71,{0,1,2,3,4,5,-1}}; // Lower capacity.
        if (fault==2) m.effects[0]={9,{2,3}}; // Equal capacity.
        s.automation.members[1].charge=4; s.automation.members[1].assistCatalogID=0;
        e->conversionResult=fault==4 ? PHOrbSkillUnavailable : PHOrbSkillStarted;
        auto session=[[PHOrbSession alloc] initWithEngine:e]; [session configureSettings:CommonTurnSettings()];
        Tick(session,e,Frame()); PHOrbSnapshot state{};
        if (fault==7) {
            Check([session readFourBattle:&state frame:Frame() reason:nil] &&
                [session prepareFourBoard:&state frame:Frame() reason:nil]==1 && e->conversionCalls==1 &&
                !e->afterSearchFailure && !e->stages,"twenty light orbs trigger shortage recovery on the initial read");
            NSDictionary *trace=session.snapshot[@"fourSkillRecovery"];
            Check([trace[@"inventoryCapacity"] isEqual:@5] && [trace[@"inventoryTier"] isEqual:@0] &&
                trace[@"projectedInventory"]==NSNull.null && trace[@"wouldLoseHearts"]==NSNull.null && !trace[@"actualInventory"],
                "a random two-colour conversion has no invented exact split or readback");
            [session queueStop:@"initial shortage fixture complete"];
            continue;
        }
        Check([session readFourBattle:&state frame:Frame() reason:nil] &&
            [session prepareFourBoard:&state frame:Frame() reason:nil]==0 && !e->conversionCalls &&
            [session startFourBoard:&state frame:Frame() reason:nil],
            "plain conversion does not spend a skill before searching an inventory-sufficient board");
        // Set up the real plan synchronously, then deliver the recorded
        // failure before processing worker callbacks. Cancellation retires it.
        now=NSProcessInfo.processInfo.systemUptime;
        [session beginSolve];
        Check([session tryNextFourPlan:@"goals-unmet" goals:session.snapshot[@"goalPlan"][@"goals"]] &&
            [session fourBoardRecoveryRequested] && !e->stages && !e->conversionCalls,
            "a failed same-board leader Combo plan hands control back before any input");
        if (fault==6) {
            [session queueStop:@"manual stop before plain conversion"];
            Check(![session fourBoardRecoveryRequested] && !e->fourArmed && !e->conversionCalls,
                "Stop revokes ordinary conversion recovery too"); continue;
        }
        if (fault==3) s.multiplayer.remainingSeconds=7.5;
        if (fault==5) s.board.types[0]=0;
        [session readFourBattle:&state frame:Frame() reason:nil];
        const NSInteger prepared=[session prepareFourBoard:&state frame:Frame() reason:nil];
        NSDictionary *trace=session.snapshot[@"fourSkillRecovery"];
        if (fault>=1 && fault<=3) {
            Check(prepared==0 && !e->conversionCalls && !e->fourArmed,
                "lower or equal capacity and insufficient native time do not spend the skill");
        } else if (fault==5) {
            Check(prepared<0 && !e->conversionCalls && !e->stages,
                "changed board cannot reuse the recorded failed-search capability");
        } else if (fault==4) {
            Check(prepared==0 && e->conversionCalls==1 &&
                [trace[@"status"] isEqual:@"unavailable"] &&
                [trace[@"nativeAttempt"][@"reasonCode"] isEqual:@"native-can-use-false"] &&
                [trace[@"reason"] isEqual:@"fixture native unavailable"] &&
                [session prepareFourBoard:&state frame:Frame() reason:nil]==0 && e->conversionCalls==1,
                "native refusal retains its reason with a nil caller reason and never tries a second skill");
        } else {
            Check(prepared==1 && e->conversionCalls==1 && e->afterSearchFailure && !e->stages &&
                [trace[@"candidates"][1][@"capacityRecovery"] boolValue],
                "only the failed spatial search enables the ready capacity-improving plain conversion");
            s.phase=2; s.automation.busy=false; s.automation.members[1].state=0; ++s.automation.skillUses;
            s.fourReceipt={}; s.fourReceipt.valid=true; s.fourReceipt.slot=1;
            s.fourReceipt.skill=m.activeSkill; s.fourReceipt.catalogID=m.catalogID;
            for (unsigned i=0;i<30;++i) s.board.types[i]=((i/6+i%6/3)%2) ? 4 : 5;
            Check([session prepareFourBoard:&state frame:Frame() reason:nil]==0 &&
                !std::memcmp(state.board.types,s.board.types,30) &&
                [session prepareFourBoard:&state frame:Frame() reason:nil]==0 &&
                [session startFourBoard:&state frame:Frame() reason:nil] && UntilPhase(session,e,@"complete") &&
                e->conversionCalls==1 && e->releases==1 &&
                [session.snapshot[@"fourSkillRecovery"][@"nativeAttempt"][@"afterSearchFailure"] boolValue],
                "ordinary conversion confirms its source, replans the actual board and releases only once");
        }
        Check([NSJSONSerialization isValidJSONObject:session.snapshot[@"fourSkillRecovery"]],
            "retained conversion diagnostics remain serializable");
        [session queueStop:@"plain conversion fixture complete"];
    }
}
static void FourDainHeartSessionTests() {
    for (unsigned scenario=0;scenario<6;++scenario) {
        auto e=[FourConversionEngine new]; FourShortageBoard(e,2); auto &s=e->live;
        const uint8_t isolated[]{0,0,0,0,0,1, 5,5,2,2,2,5, 3,3,3,4,4,4, 1,1,1,5,2,5, 2,3,4,0,1,2};
        const uint8_t split[]{0,0,0,0,0,1, 5,5,5,2,2,2, 3,3,3,4,4,4, 1,1,1,5,5,5, 2,3,4,0,1,2};
        std::copy_n(scenario==5 ? split : isolated,30,s.board.types);
        s.board.fixedStart=29;
        s.board.tapeMask=((UINT64_C(1)<<30)-1)&~((UINT64_C(1)<<28)|(UINT64_C(1)<<29));
        // FourShortageBoard inherits CommonTeamBoard's different taped cells.
        // Rebuild both representations so the two legal cells are not still
        // flagged as taped; the production reader requires exact agreement.
        for (unsigned i=0;i<30;++i) s.board.flags[i]=(s.board.flags[i]&~PHOrbFlagTape) |
            ((s.board.tapeMask&(UINT64_C(1)<<i)) ? PHOrbFlagTape : 0);
        Check(PHOrbBoardValid(&s.board),"Dain fixture tape flags exactly match the new movement mask");
        SetLeaderContextFixture(&s,14098,52001,13834,0); SetExtraLeaderFixture(&s);
        s.leaderContext.catalogIDs[0]=s.leaderContext.parameterIDs[0]=9014198;
        s.leaderContext.sourceCatalogIDs[0]=14198;
        s.automation.members[0].nativeCatalogIDs[0]=9014198; s.automation.members[0].number=14098;
        s.automation.hpKnown=scenario!=2; s.automation.hp=scenario==1 ? 6000 : 1256; s.automation.maximumHP=10000;
        auto &leader=s.assistRecovery; leader.leaderGoals=leader.leaderAttackGoals=FourDainGoals();
        leader.leaderMinimumTotalCombo=leader.leaderAttackMinimumCombo=0;
        leader.heartFourKnown=true; leader.heartFourProviders=0; leader.attackRoster=FourDainAttack().roster;
        s.enemyCombo={}; s.enemyCombo.valid=s.enemyCombo.bonus.valid=true;
        auto session=[[PHOrbSession alloc] initWithEngine:e];
        NSMutableDictionary *settings=[CommonTurnSettings() mutableCopy]; settings[@"mode"]=@"combo"; settings[@"goals"]=@[];
        [session configureSettings:settings];
        NSMutableDictionary *profiles=[PHOrbDefaultProfiles() mutableCopy]; profiles[@"onceSmartPlanning"]=@YES;
        profiles[@"fourHPRecovery"]=@NO; // Board recovery ranking is independent of the skill toggle.
        [session configureProfiles:profiles]; Tick(session,e,Frame());
        PHOrbSnapshot current{};
        Check([session readFourBattle:&current frame:Frame() reason:nil] && PHOrbCanPreview(&current),
            "Dain fixture supplies a valid preview before testing optional recovery policy");
        if (scenario==3) [session queueOnce];
        else Check([session startFourBoard:&current frame:Frame() reason:nil],"Dain board enters the explicit match puzzle scope");
        if (scenario==4) {
            Check(UntilPhase(session,e,@"arming"),"ordinary recovery reaches the real pre-touch boundary");
            s.automation.hp=s.automation.maximumHP;
            Check(UntilPhase(session,e,@"stopped") && !e->stages && !e->releases,
                "HP changes revoke the ordinary low-HP route before any native input");
        } else {
            Check(UntilPhase(session,e,@"complete"),"unreachable optional healing still releases the legal Dain route");
            NSDictionary *plan=session.snapshot[@"goalPlan"];
            NSDictionary *record=[session.snapshot[@"executionHistory"] lastObject];
            const bool preferred=scenario==0 || scenario==5;
            Check([plan[@"fourHeartRecoveryPreference"] boolValue]==preferred &&
                [record[@"search"][@"fourPreferHeartRecovery"] boolValue]==preferred &&
                [plan[@"goalPriorityOrder"] containsObject:@"first-wave-heart-recovery"]==preferred,
                "only low-HP 4P Auto enables ordinary heart recovery; healthy, unknown and manual policies stay separate");
            NSArray *goals=plan[@"goals"];
            Check([goals containsObject:@{@"kind":@"exact",@"colors":@63,@"count":@1,@"length":@5}] &&
                [goals containsObject:@{@"kind":@"colors",@"colors":@31,@"count":@3,@"length":@0}] &&
                [record[@"releaseEvaluation"][@"goalsMet"] boolValue] && e->releases==1,
                "Dain exact-five and three-color clauses survive optional heart recovery through release");
            if (preferred) Check([plan[@"teamTurnHPDependent"] boolValue] &&
                [record[@"releaseEvaluation"][@"heartRecoveryUnits"] unsignedIntValue]==(scenario==5 ? 80u : 0u),
                "ordinary recovery records first-wave factors, including a legal fallback with no heart group");
        }
        Check(!e->healingCalls && !e->conversionCalls,"ordinary heart preference never dispatches a skill");
        [session queueStop:@"Dain ordinary-heart fixture complete"];
    }
}
static void FourLongMatchSessionTests() {
    FourDainHeartSessionTests();
    for (unsigned scenario=0;scenario<8;++scenario) {
        auto e=[FourConversionEngine new]; FourShortageBoard(e,2); auto &s=e->live;
        s.board=FourLongMatchLayout(true); s.board.fixedStart=11;
        const bool threeHearts=scenario>=5;
        const bool manual=scenario==3 || scenario==4 || scenario==6;
        if (threeHearts) {
            // The two movable cells contain hearts. A third, taped heart
            // stays isolated. The original eight-plus route is executable.
            s.automation.hpKnown=true; s.automation.hp=2711; s.automation.maximumHP=10000;
        }
        s.board.tapeMask=((UINT64_C(1)<<30)-1)&~((UINT64_C(1)<<10)|(UINT64_C(1)<<11));
        for (unsigned i=0;i<30;++i) if (s.board.tapeMask&(UINT64_C(1)<<i)) s.board.flags[i]|=PHOrbFlagTape;
        auto &leader=s.assistRecovery; leader.leaderGoals=FourLongMatchGoals(); leader.leaderGoals.count=1;
        if (scenario==2) leader.leaderGoals.items[0]={PHOrbGoalMatch,31,1,3};
        leader.leaderAttackGoals=leader.leaderGoals;
        leader.leaderMinimumTotalCombo=leader.leaderAttackMinimumCombo=4;
        leader.attackRoster=scenario==1 ? PHOrbAttackRoster{} : FourLongMatchRoster();
        s.enemyCombo={}; s.enemyCombo.valid=s.enemyCombo.bonus.valid=true;
        auto session=[[PHOrbSession alloc] initWithEngine:e];
        NSMutableDictionary *settings=[CommonTurnSettings() mutableCopy];
        // Manual once preserves explicit user goals. The ordinary fixture's
        // fire-four/water-column requirements cannot fit this taped square.
        // Isolate the successful manual policy case, then retain those goals
        // in a separate negative case to prove they are never discarded.
        if (manual && scenario!=4) { settings[@"mode"]=@"combo"; settings[@"goals"]=@[]; }
        [session configureSettings:settings];
        NSMutableDictionary *profiles=[PHOrbDefaultProfiles() mutableCopy]; profiles[@"onceSmartPlanning"]=@YES;
        [session configureProfiles:profiles]; Tick(session,e,Frame());
        PHOrbSnapshot current{}; [session readFourBattle:&current frame:Frame() reason:nil];
        if (manual) [session queueOnce];
        else Check([session startFourBoard:&current frame:Frame() reason:nil],"explicit 4P board accepts long-match fixture");
        if (scenario==7) {
            Check(UntilPhase(session,e,@"arming"),"three-heart route reaches the real pre-touch boundary");
            s.automation.hp=s.automation.maximumHP;
            Check(UntilPhase(session,e,@"stopped") && !e->stages && !e->releases && !e->healingCalls && !e->conversionCalls,
                "changing HP before touch retires the low-HP route without sending input");
            [session queueStop:@"heart preference HP changed"];
            continue;
        }
        const bool blocked=scenario==4;
        const bool reached=UntilPhase(session,e,blocked ? @"stopped" : @"complete");
        if (!reached) std::fprintf(stderr,"Long-match Session scenario=%u phase=%s message=%s plan=%s\n",scenario,
            [session.snapshot[@"phase"] UTF8String],[session.snapshot[@"message"] UTF8String],
            [[session.snapshot[@"goalPlan"] description] UTF8String]);
        Check(reached,blocked ? "manual long-match fixture preserves incompatible explicit goals and stops" :
            "bounded long-match fixture releases through the real Session");
        NSDictionary *plan=session.snapshot[@"goalPlan"];
        NSArray *history=session.snapshot[@"executionHistory"];
        NSDictionary *search=history.lastObject[@"search"];
        const bool longAttack=scenario==0 || scenario==5;
        Check([plan[@"fourLongMatchAttackPreference"] boolValue]==longAttack &&
            [search[@"fourPreferLongMatchAttack"] boolValue]==longAttack,
            "only the current explicit 4P long leader with effective roster enables and records shape/output preference");
        const bool preferThree=threeHearts && !manual;
        Check([plan[@"fourHeartThreePreference"] boolValue]==preferThree &&
            [search[@"fourPreferHeartThree"] boolValue]==preferThree &&
            [plan[@"goalPriorityOrder"] containsObject:@"first-wave-heart-three"]==preferThree,
            "unreachable three hearts are an optional low-HP 4P Auto preference; manual once keeps its own policy");
        if (preferThree) Check([plan[@"teamTurnHPDependent"] boolValue] &&
            [search[@"heartThreeGuidePasses"] unsignedIntValue]>0 &&
            ![history.lastObject[@"releaseEvaluation"][@"heartMatches"] unsignedIntValue],
            "a bounded heart guide returns the legal original route when the board forbids joining the hearts");
        Check(e->healingCalls==0 && e->conversionCalls==0 && e->releases==unsigned(!blocked),
            "long-match output never spends a skill or submits a second board");
        if (blocked) Check(!e->stages && [plan[@"teamTurnPreserveRequiredGoals"] boolValue] &&
            [plan[@"teamTurnOriginalGoals"] isEqual:settings[@"goals"]],
            "manual required shapes remain explicit and prevent input when the taped board cannot satisfy them");
        [session queueStop:@"long-match fixture end"];
    }
}
static void FourDeferredHealingSessionTests() {
    for (bool changedHP:{false,true}) {
        auto e=[FourConversionEngine new]; FourShortageBoard(e,5); auto &s=e->live;
        for (unsigned i=26;i<30;++i) s.board.types[i]=5;
        s.assistRecovery.heartFourKnown=true; s.assistRecovery.heartFourProviders=2;
        s.automation.hpKnown=true; s.automation.hp=400; s.automation.maximumHP=1000;
        s.fourSkills.valid=s.fourSkills.healRateKnown=true; s.fourSkills.healRate=10000; s.fourSkills.healRateSignature=1;
        auto &a=s.automation.members[1]; a.charge=4; a.assistCatalogID=0; a.selection=0;
        a.nativeCatalogIDs[0]=10000101; a.number=a.sourceCatalogIDs[0]=101;
        auto &m=s.fourSkills.members[1]; m.known=true; m.sourceSlot=1; m.catalogID=a.nativeCatalogIDs[0];
        m.activeSkill=m.rootSkill=1001; m.signature=1; m.cooldown=4; m.effectCount=1; m.effects[0]={117,{0,0,0,50}};
        e->conversionResult=PHOrbSkillStarted;
        auto session=[[PHOrbSession alloc] initWithEngine:e]; [session configureSettings:CommonTurnSettings()];
        NSMutableDictionary *profiles=[PHOrbDefaultProfiles() mutableCopy];
        profiles[@"fourSkillRecovery"]=@NO; profiles[@"fourHPRecovery"]=@YES;
        [session configureProfiles:profiles]; Tick(session,e,Frame()); PHOrbSnapshot state{};
        Check([session readFourBattle:&state frame:Frame() reason:nil] &&
            [session prepareFourBoard:&state frame:Frame() reason:nil]==0 && !e->healingCalls &&
            [session.snapshot[@"fourSkillRecovery"][@"healingDeferredForHeartFour"] boolValue] &&
            [session startFourBoard:&state frame:Frame() reason:nil],
            "at 40% HP the effective four-heart reserve allows a first puzzle attempt with only healing enabled");
        // Inject failure before servicing the worker callback, with no leader Combo requirement.
        now=NSProcessInfo.processInfo.systemUptime; [session beginSolve];
        Check([session tryNextFourPlan:@"goals-unmet" goals:session.snapshot[@"goalPlan"][@"goals"]] &&
            [session fourBoardRecoveryRequested] && !e->stages && !e->healingCalls && !e->conversionCalls,
            "failed full leader search asks the match owner to reconsider the deferred heal before fallback");
        if (changedHP) ++s.automation.hp;
        Check([session readFourBattle:&state frame:Frame() reason:nil],"deferred heal rereads the local turn");
        const NSInteger prepared=[session prepareFourBoard:&state frame:Frame() reason:nil];
        if (changedHP) {
            Check(prepared<0 && !e->healingCalls && !e->conversionCalls && !e->stages,
                "HP drift revokes the same-board deferred healing request before any attempt");
        } else {
            NSDictionary *trace=session.snapshot[@"fourSkillRecovery"];
            Check(prepared==1 && e->healingCalls==1 && e->afterSearchFailure && !e->conversionCalls && !e->stages &&
                [trace[@"purpose"] isEqual:@"hp-recovery"] && [trace[@"routeFailure"][@"status"] isEqual:@"goals-unmet"] &&
                ![trace[@"healingDeferredForHeartFour"] boolValue],
                "the owned failed route admits one healing attempt even with four hearts still present");
            s.phase=2; s.automation.busy=false; a.state=0; ++s.automation.skillUses; s.automation.hp=900;
            s.fourReceipt={}; s.fourReceipt.valid=true; s.fourReceipt.slot=1;
            s.fourReceipt.skill=m.activeSkill; s.fourReceipt.catalogID=m.catalogID;
            Check([session prepareFourBoard:&state frame:Frame() reason:nil]==0 &&
                [session.snapshot[@"fourSkillRecovery"][@"actualHPGain"] unsignedIntValue]==500 &&
                [session startFourBoard:&state frame:Frame() reason:nil] && UntilPhase(session,e,@"complete") &&
                e->healingCalls==1 && !e->conversionCalls && e->releases==1,
                "confirmed deferred healing returns to a fresh leader plan with one release");
        }
        [session queueStop:@"deferred healing fixture end"];
    }
}
static void FourCompoundHealingSessionTests() {
    const uint32_t selections[]={0,UINT32_MAX,2};
    for (unsigned scenario=0;scenario<3;++scenario) {
        auto e=[FourConversionEngine new]; FourShortageBoard(e,5); auto &s=e->live;
        // Each CD5 offer would supply 15 of one colour and 20% HP on this synthetic board.
        for (unsigned i=0;i<30;++i) s.board.types[i]=uint8_t(i/5);
        auto &leader=s.assistRecovery; leader.leaderGoals.items[0]={PHOrbGoalMatch,63,1,8};
        leader.leaderAttackGoals=leader.leaderGoals; leader.leaderMinimumTotalCombo=4;
        s.enemyCombo={}; s.enemyCombo.valid=s.enemyCombo.bonus.valid=true;
        s.automation.hpKnown=true; s.automation.hp=400; s.automation.maximumHP=1000;
        s.fourSkills.valid=s.fourSkills.healRateKnown=true; s.fourSkills.healRate=10000; s.fourSkills.healRateSignature=1;
        for (unsigned slot:{1u,2u}) {
            auto &a=s.automation.members[slot]; auto &m=s.fourSkills.members[slot];
            a.active=true; a.bound=false; a.state=0; a.assistCatalogID=0; a.temporaryTurns=0;
            a.nativeCatalogIDs[0]=m.catalogID=slot==1 ? 10002235 : 10002237;
            a.number=a.sourceCatalogIDs[0]=uint16_t(m.catalogID%100000u);
            a.charge=m.cooldown=5; m.known=true; m.signature=m.sourceSlot=slot;
            m.activeSkill=m.rootSkill=slot==1 ? 43734 : 43740; m.effectCount=2;
            m.effects[0]={117,{0,0,0,20}};
            m.effects[1]=slot==1 ? PHOrbFourEffect{20,{5,0,1,0}} : PHOrbFourEffect{20,{5,2,0,2}};
        }
        s.automation.members[1].selection=1;
        s.automation.members[2].selection=selections[scenario];
        e->conversionResult=PHOrbSkillStarted;
        auto session=[[PHOrbSession alloc] initWithEngine:e]; Tick(session,e,Frame()); PHOrbSnapshot state{};
        Check([session readFourBattle:&state frame:Frame() reason:nil],"read compound healing fixture");
        const NSInteger prepared=[session prepareFourBoard:&state frame:Frame() reason:nil];
        NSDictionary *trace=session.snapshot[@"fourSkillRecovery"];
        Check([trace[@"candidates"][1][@"reason"] isEqual:@"selection-override"] &&
            ![trace[@"candidates"][1][@"benefitTier"] unsignedIntValue] && ![trace[@"candidates"][1][@"projectedHPGain"] unsignedIntValue],
            "a non-body selection cannot win either the conversion or healing ranking");
        if (scenario==2) {
            Check(prepared==0 && !trace[@"attemptID"] && !e->healingCalls && !e->conversionCalls &&
                [trace[@"candidates"][2][@"reason"] isEqual:@"selection-override"],
                "two unavailable body sources consume no native attempt");
        } else {
            Check(prepared==1 && e->healingCalls==1 && !e->conversionCalls && [trace[@"slot"] unsignedIntValue]==3 &&
                [trace[@"skill"] unsignedIntValue]==43740 && [trace[@"purpose"] isEqual:@"hp-recovery"] &&
                [trace[@"projectedTier"] isEqual:@2] && [trace[@"benefitTier"] isEqual:@2] &&
                [trace[@"projectedHPGain"] unsignedIntValue]==200 && [trace[@"candidates"][2][@"benefitTier"] unsignedIntValue]==2,
                "the next body skill repairs the missing eight-link and requires healing readback even at 40% HP");
            Check([trace[@"wouldLoseHearts"] isEqual:@YES] && [trace[@"inventoryBefore"][@"hearts"] isEqual:@5] &&
                [trace[@"projectedInventory"][@"hearts"] isEqual:@0] && [trace[@"projectedInventory"][@"lostHeartGroup"] isEqual:@YES] &&
                [trace[@"projectedInventory"][@"largestColorCount"] isEqual:@15] && !trace[@"actualInventory"] &&
                [trace[@"candidates"][2][@"linkBlockedByHeartLoss"] isEqual:@NO],
                "a healing conversion can spend an entire heart group without blocking an optional link repair");
            s.phase=2; s.automation.busy=false; s.automation.members[2].state=0; ++s.automation.skillUses;
            s.fourReceipt={}; s.fourReceipt.valid=true; s.fourReceipt.slot=2;
            s.fourReceipt.skill=43740; s.fourReceipt.catalogID=10002237;
            for (unsigned i=0;i<30;++i) if (s.board.types[i]==5 || s.board.types[i]==0) s.board.types[i]=2;
            if (scenario==1) s.board.types[0]=5; // The reread can differ from the projection.
            if (!scenario) s.automation.hp=600;
            const NSInteger finished=[session prepareFourBoard:&state frame:Frame() reason:nil];
            trace=session.snapshot[@"fourSkillRecovery"];
            Check([trace[@"receipt"] boolValue] && [trace[@"boardReread"] boolValue] && !std::memcmp(state.board.types,s.board.types,30) &&
                [trace[@"actualInventory"][@"hearts"] unsignedIntValue]==scenario &&
                [trace[@"actualInventory"][@"largestColorCount"] unsignedIntValue]==15-scenario &&
                [trace[@"actualInventory"][@"lostHeartGroup"] isEqual:@YES] &&
                e->healingCalls==1 && !e->conversionCalls && !e->stages,
                "compound recovery confirms the exact selected source and rereads its converted cells once");
            if (scenario==1) Check(finished<0 && [trace[@"status"] isEqual:@"healing-unconfirmed"] &&
                [trace[@"actualHPGain"] isEqual:@0],"a converted board and receipt alone cannot confirm compound healing");
            else Check(finished==0 && [trace[@"status"] isEqual:@"confirmed"] && [trace[@"actualHPGain"] isEqual:@200] &&
                [session prepareFourBoard:&state frame:Frame() reason:nil]==0 && e->healingCalls==1 && !e->conversionCalls,
                "actual HP gain completes the single compound attempt");
        }
        [session queueStop:@"compound healing fixture end"];
    }
}
static void FourDainSkillTraceSessionTests() {
    // 72adf0e0, 0.5.97 run 1. Board 10 retains counts only. Board 13
    // retains the original positions, including one heart in the top row.
    const unsigned counts10[]={5,4,4,7,3,7};
    const uint8_t board13[]={1,5,2,2,4,1, 3,4,2,4,1,0, 5,0,1,0,4,3, 5,0,0,1,3,1, 2,3,4,3,0,3};
    for (bool alternate:{false,true}) for (bool last:{false,true}) {
        auto e=[FourConversionEngine new]; FourShortageBoard(e,5); auto &s=e->live;
        SetLeaderContextFixture(&s,14098,52001,13834,0); SetExtraLeaderFixture(&s);
        s.leaderContext.catalogIDs[0]=s.leaderContext.parameterIDs[0]=9014198;
        s.leaderContext.sourceCatalogIDs[0]=s.automation.members[0].sourceCatalogIDs[0]=14198;
        s.automation.members[0].nativeCatalogIDs[0]=9014198; s.automation.members[0].number=14098;
        auto &leader=s.assistRecovery; leader.leaderGoals=leader.leaderAttackGoals=FourDainGoals();
        leader.leaderAttackGoals.items[1]={PHOrbGoalMatch,31,1,3};
        leader.heartFourKnown=true; leader.heartFourProviders=alternate ? 1u<<2 : 0;
        s.board.tapeMask=0; s.board.fixedStart=0; std::fill_n(s.board.flags,30,0);
        if (last) std::copy_n(board13,30,s.board.types);
        else {
            unsigned cell=0;
            for (unsigned c=0;c<6;++c) for (unsigned n=0;n<counts10[c];++n) s.board.types[cell++]=uint8_t(c);
        }
        s.automation.hpKnown=true; s.automation.hp=last ? 1890 : 4682; s.automation.maximumHP=10000;
        s.fourSkills.valid=s.fourSkills.healRateKnown=true; s.fourSkills.healRate=10000; s.fourSkills.healRateSignature=1;
        // For the alternate draft assume both new members are charged. Each
        // board is an independent preparation, not a simulated match outcome.
        auto member=[&](unsigned slot,uint32_t catalog,uint32_t skill,unsigned cooldown) -> PHOrbFourMember & {
            auto &a=s.automation.members[slot]; auto &m=s.fourSkills.members[slot];
            a.nativeCatalogIDs[0]=m.catalogID=catalog;
            a.sourceCatalogIDs[0]=uint16_t(catalog%1000000u);
            Check(PHBattleNumberForCatalogID(a.sourceCatalogIDs[0],&a.number),"Dain member has a valid display number");
            a.active=true; a.assistCatalogID=0; a.selection=0; m.known=true; m.signature=skill; m.sourceSlot=slot;
            m.activeSkill=m.rootSkill=skill; a.charge=m.cooldown=cooldown;
            return m;
        };
        auto &dain=member(0,9014198,52011,6); dain.parameter=s.leaderContext.parameters[0];
        dain.effectCount=1; dain.effects[0]={141,{15,40,0}};
        auto &heal=member(1,10002239,43746,5); heal.effectCount=2;
        if (last) s.automation.members[1].charge=3;
        heal.effects[0]={117,{0,0,0,20}}; heal.effects[1]={20,{5,4,3,4}};
        auto &support=member(3,10005991,36050,6); support.effectCount=1; support.effects[0]={173,{2,1,0,1}};
        if (alternate) {
            auto &boost=member(2,10002393,36061,6); boost.known=false; boost.unsupportedEffect=90;
            auto &backup=member(4,10002237,43740,5); backup.effectCount=2;
            backup.effects[0]={117,{0,0,0,20}}; backup.effects[1]={20,{5,2,0,2}};
        } else {
            auto &row=member(2,10012779,52015,6); row.effectCount=2;
            row.effects[0]={128,{1,1}}; row.effects[1]={146,{1,1}};
            auto &shield=member(4,10000812,36048,4); shield.known=false; shield.unsupportedEffect=3;
        }
        e->conversionResult=PHOrbSkillStarted;
        auto session=[[PHOrbSession alloc] initWithEngine:e]; Tick(session,e,Frame()); PHOrbSnapshot state{};
        Check([session readFourBattle:&state frame:Frame() reason:nil],"read Dain skill diagnostic fixture");
        Check(PHOrbFourReadyMember(state,0),"the Dain fixture supplies a fully charged fixed leader before preparation");
        const NSInteger prepared=[session prepareFourBoard:&state frame:Frame() reason:nil];
        NSDictionary *trace=session.snapshot[@"fourSkillRecovery"];
        if (alternate && !last) {
            Check(prepared==0 && !e->healingCalls && !e->conversionCalls && [trace[@"healingDeferredForHeartFour"] boolValue],
                "at 4682 HP the alternate heart-four holder lets the original seven hearts take priority");
            [session queueStop:@"Dain heart-four preparation complete"];
            continue;
        }
        NSDictionary *fixed=trace[@"candidates"][0];
        Check([fixed[@"skill"] isEqual:@52011] && [fixed[@"projectedTier"] isEqual:@1] &&
            [fixed[@"reason"] isEqual:@"no-leader-improvement"],
            "a charged Dain light/heart board loses the three attacking colours required for the shield");
        NSDictionary *bypass=trace[@"candidates"][3];
        Check([bypass[@"reason"] isEqual:@"support-only"] && [bypass[@"projectedTier"] isEqual:@2] &&
            [bypass[@"benefitTier"] isEqual:@0] && [bypass[@"projectedLeaderComboCapacity"] isEqual:trace[@"leaderInventoryComboUpper"]],
            "36050 leaves the board intact and supplies no conversion or healing benefit");
        if (!last) {
            Check(prepared==1 && e->healingCalls==1 && !e->conversionCalls && [trace[@"skill"] isEqual:@43746] &&
                [trace[@"projectedTier"] isEqual:@2] && [trace[@"benefitTier"] isEqual:@0] && [trace[@"projectedHPGain"] isEqual:@2000],
                "43746 preserves full Dain inventory on board 10 and is chosen for HP recovery alone");
        } else if (alternate) {
            Check(prepared==1 && e->healingCalls==1 && !e->conversionCalls && [trace[@"skill"] isEqual:@43740] &&
                [trace[@"projectedTier"] isEqual:@2] && [trace[@"projectedHPGain"] isEqual:@2000],
                "a charged 43740 can cover board 13 while 43746 recharges and all Dain clauses remain feasible");
        } else {
            Check(prepared==0 && !e->healingCalls && !e->conversionCalls && !trace[@"attemptID"] &&
                [trace[@"candidates"][1][@"reason"] isEqual:@"not-charged"] &&
                [trace[@"candidates"][2][@"reason"] isEqual:@"no-leader-improvement"] &&
                [trace[@"candidates"][2][@"projectedLeaderComboCapacity"] isEqual:@7] &&
                [trace[@"candidates"][4][@"reason"] isEqual:@"unsupported-skill"],
                "board 13 cannot dispatch the ready support skill while the healer recharges");
        }
        [session queueStop:@"Dain skill diagnostic fixture end"];
    }
}
static void FourAlbertActiveSkillTests() {
    // 63bd4414, 0.5.98 run 1. Only counts survive for boards 5, 8 and 9.
    // The leader and avatar charges are synthetic, as is the cell order.
    struct Example { unsigned board,counts[6],hp,leaderCharge,patternCharge,extraCharge,slot; };
    const Example examples[]={
        {5,{5,6,3,6,3,7},8437,6,6,12,4},
        {8,{3,7,4,3,7,6},10000,6,6,12,0},
        {9,{7,4,5,6,4,4},6850,5,6,12,2},
        {9,{7,4,5,6,4,4},6850,5,5,12,5}
    };
    for (const auto &sample:examples) for (bool wrongSlot:{false,true}) {
        auto e=[FourConversionEngine new]; FourShortageBoard(e,2); auto &s=e->live;
        SetLeaderContextFixture(&s,6657,43618,13834,0); SetExtraLeaderFixture(&s);
        auto &context=s.leaderContext;
        context.catalogIDs[0]=context.parameterIDs[0]=9006657;
        context.extraRecord=context.extraSelection=10000041; context.parameterIDs[1]=1; context.extraSkill=45539;
        auto &leader=s.assistRecovery;
        leader.leaderGoals.items[0]={PHOrbGoalMatch,63,1,8}; leader.leaderMinimumTotalCombo=4;
        leader.leaderAttackGoals=leader.leaderGoals;
        leader.leaderAttackGoals.items[leader.leaderAttackGoals.count++]={PHOrbGoalMatch,31,1,3};
        s.enemyCombo={}; s.enemyCombo.valid=s.enemyCombo.bonus.valid=true;
        s.board.tapeMask=0; s.board.fixedStart=0; std::fill_n(s.board.flags,30,0);
        unsigned cell=0;
        for (unsigned c=0;c<6;++c) for (unsigned n=0;n<sample.counts[c];++n) s.board.types[cell++]=uint8_t(c);
        s.automation.hpKnown=true; s.automation.hp=sample.hp; s.automation.maximumHP=10000;
        s.fourSkills.valid=s.fourSkills.healRateKnown=true; s.fourSkills.healRateSignature=1; s.fourSkills.healRate=10000;
        const uint32_t catalogs[]={9006657,10004413,20004013,10003509,10002239,10000000};
        const uint32_t skills[]={43628,36051,46322,43558,43746,45539};
        const unsigned cooldowns[]={6,8,6,6,5,12};
        const unsigned charges[]={sample.leaderCharge,8,sample.patternCharge,sample.board==5 ? 6u : sample.board-7,
            sample.board==5 ? 5u : sample.board-5,sample.extraCharge};
        auto &members=s.fourSkills.members;
        for (unsigned i=0;i<PHOrbFourSkillSlots;++i) {
            auto &a=s.automation.members[i]; auto &m=members[i];
            a.nativeCatalogIDs[0]=m.catalogID=catalogs[i]; a.sourceCatalogIDs[0]=uint16_t(catalogs[i]%1000000u);
            a.active=i!=5; a.selection=0; a.charge=charges[i];
            if (a.active) a.number=a.sourceCatalogIDs[0];
            m.known=true; m.sourceSlot=i; m.signature=m.rootSkill=m.activeSkill=skills[i];
            m.cooldown=cooldowns[i]; m.effectCount=2;
        }
        members[0].parameter=context.parameters[0]; members[5].parameter=context.parameters[1];
        s.automation.members[5].sourceCatalogIDs[0]=context.sourceCatalogIDs[1];
        members[0].effects[0]={173,{1,1}}; members[0].effects[1]={141,{9,4,4}};
        members[1].effects[0]={173,{3,1,0,1}}; members[1].effects[1]={71,{0,1,2,3,4,5,-1}};
        members[2].effectCount=1; members[2].effects[0]={176,{63,33,33,33,63,3}};
        members[3].effects[0]={71,{0,5,-1}}; members[3].effects[1]={160,{1,3}};
        members[4].effects[0]={117,{0,0,0,20}}; members[4].effects[1]={20,{5,4,3,4}};
        members[5].effectCount=1; members[5].effects[0]={71,{0,4,5,-1}};
        unsigned after[6]{};
        Check(PHOrbFourProjectedCounts(s.board,members[0],after) && after[2]==sample.counts[2]+9,
            "43628 preserves existing wood while generating nine more on the recorded inventories");
        e->conversionResult=PHOrbSkillStarted;
        auto session=[[PHOrbSession alloc] initWithEngine:e]; Tick(session,e,Frame()); PHOrbSnapshot state{};
        Check([session readFourBattle:&state frame:Frame() reason:nil],"read Albert six-slot inventory");
        const NSInteger prepared=[session prepareFourBoard:&state frame:Frame() reason:nil];
        NSDictionary *trace=session.snapshot[@"fourSkillRecovery"]; const unsigned slot=sample.slot;
        Check(prepared==1 && e->conversionCalls==1 && !e->healingCalls && [trace[@"candidates"] count]==6 &&
            [trace[@"slot"] isEqual:@(slot+1)] && [trace[@"skill"] isEqual:@(skills[slot])] && [trace[@"benefitTier"] isEqual:@2] &&
            [trace[@"candidates"][0][@"role"] isEqual:@"leader"] && [trace[@"candidates"][5][@"role"] isEqual:@"extra"] &&
            [trace[@"candidates"][5][@"extraRecord"] isEqual:@10000041] && [trace[@"candidates"][5][@"skill"] isEqual:@45539],
            "compare all six charged sources in display order and attempt just one full leader repair");
        if (sample.board==5) Check([trace[@"projectedHPGain"] isEqual:@1563] && [trace[@"healingBenefit"] isEqual:@0] &&
            [trace[@"purpose"] isEqual:@"leader-conversion"],"43746 restores missing HP incidentally at 8437/10000");
        ++s.automation.skillUses;
        s.fourReceipt={skills[slot],catalogs[slot],uint16_t(wrongSlot ? (slot+1)%6 : slot),0,true};
        const NSInteger pending=[session prepareFourBoard:&state frame:Frame() reason:nil];
        if (wrongSlot) {
            Check(pending<0 && ![session.snapshot[@"fourSkillRecovery"][@"receipt"] boolValue] && e->conversionCalls==1 && !e->stages,
                "a matching skill and catalog from another slot cannot settle during animation");
            [session queueStop:@"wrong skill receipt"]; continue;
        }
        Check(pending==1 && [session.snapshot[@"fourSkillRecovery"][@"receipt"] boolValue] && !e->stages,
            "the receipt alone cannot start a puzzle during the skill animation");
        s.phase=2; s.automation.busy=false; s.automation.members[slot].state=0;
        if (sample.board==5) s.automation.hp=10000;
        unsigned wood=0;
        for (unsigned i=0;i<30;++i) {
            auto &c=s.board.types[i];
            if (slot==0 && c!=2 && wood<9) { c=2; ++wood; }
            if (slot==2 && (i<6 || i>=24 || i%6==0 || i%6==5)) c=3;
            if (slot==4 && (c==5 || c==3)) c=4;
            if (slot==5) c=i<10 ? 0 : i<20 ? 4 : 5;
        }
        const NSInteger finished=[session prepareFourBoard:&state frame:Frame() reason:nil];
        trace=session.snapshot[@"fourSkillRecovery"];
        Check(finished==0 && [trace[@"receipt"] boolValue] && [trace[@"boardReread"] boolValue] &&
            [trace[@"actualHPGain"] isEqual:trace[@"projectedHPGain"]] && !std::memcmp(state.board.types,s.board.types,30) &&
            [session prepareFourBoard:&state frame:Frame() reason:nil]==0,"one verified receipt hands back the supplied post-skill board");
        Check(e->conversionCalls==1 && !e->healingCalls && !e->stages,"no follow-up attempt or gesture during preparation");
        [session queueStop:@"Albert active skill fixture complete"];
    }
}
static void FourShortClockSessionTest() {
    // 63bd4414, generation 47 after native revival. The recorded path used
    // a single swap. This checks the planning limit, not a particular route.
    auto e=[SmartOnceTestEngine new]; FourShortageBoard(e,2); auto &s=e->live;
    const uint8_t board12[]={0,0,1,4,2,0, 2,5,1,4,3,1, 3,0,4,1,4,1, 4,4,5,3,1,0, 2,3,4,4,5,0};
    s.board.fixedStart=0; s.board.tapeMask=0; std::fill_n(s.board.flags,30,0); std::copy_n(board12,30,s.board.types);
    s.fps=30; s.remainingFrames=480; s.multiplayer.remainingSeconds=1.15484619140625;
    s.assistRecovery.leaderGoals.items[0]={PHOrbGoalMatch,63,1,8}; s.assistRecovery.leaderMinimumTotalCombo=4;
    s.assistRecovery.leaderAttackGoals=s.assistRecovery.leaderGoals;
    s.assistRecovery.leaderAttackGoals.items[s.assistRecovery.leaderAttackGoals.count++]={PHOrbGoalMatch,31,1,3};
    auto session=[[PHOrbSession alloc] initWithEngine:e]; [session configureQuality:@"thorough"]; Tick(session,e,Frame());
    PHOrbSnapshot current{};
    Check([session readFourBattle:&current frame:Frame() reason:nil] && [session startFourBoard:&current frame:Frame() reason:nil] &&
        UntilPhase(session,e,@"complete") && e->releases==1,"the short clock still permits one bounded post-revival gesture");
    NSDictionary *search=session.snapshot[@"searchTrace"];
    const unsigned selected=[search[@"selectedBudgetMS"] unsignedIntValue];
    Check([search[@"stepLimit"] isEqual:@4] && selected && selected<=[search[@"budgetMS"] unsignedIntValue] &&
        [search[@"budgetMS"] unsignedIntValue]<=101,"the shared search keeps four native-frame steps plus start and release margins");
}
static void FourConversionSessionTests() {
    FourAlbertConversionSessionTests();
    FourAlbertActiveSkillTests();
    FourShortClockSessionTest();
    FourLongMatchSessionTests();
    FourDeferredHealingSessionTests();
    FourCompoundHealingSessionTests();
    FourDainSkillTraceSessionTests();
    for (unsigned fault=0;fault<10;++fault) {
        auto e=[FourConversionEngine new]; FourShortageBoard(e,5); auto &s=e->live;
        s.automation.hpKnown=fault!=4; s.automation.hp=fault==3 ? 1000 : fault==6 ? 400 : 200; s.automation.maximumHP=1000;
        s.fourSkills.valid=s.fourSkills.healRateKnown=true; s.fourSkills.healRate=10000; s.fourSkills.healRateSignature=1;
        auto &a=s.automation.members[1]; a.charge=fault==8 ? 3 : 4; a.assistCatalogID=0;
        auto &m=s.fourSkills.members[1]; m.known=true; m.sourceSlot=1; m.catalogID=a.nativeCatalogIDs[0];
        m.activeSkill=m.rootSkill=1001; m.signature=1; m.cooldown=4; m.effectCount=1; m.effects[0]={117,{0,0,0,50}};
        if (fault==6 || fault==7) {
            for (unsigned i=26;i<30;++i) s.board.types[i]=5;
            s.assistRecovery.heartFourKnown=true; s.assistRecovery.heartFourProviders=2;
        }
        e->conversionResult=fault==9 ? PHOrbSkillUnavailable : PHOrbSkillStarted;
        auto session=[[PHOrbSession alloc] initWithEngine:e];
        NSMutableDictionary *profiles=[PHOrbDefaultProfiles() mutableCopy]; profiles[@"fourSkillRecovery"]=@NO;
        if (fault==2) profiles[@"fourHPRecovery"]=@NO;
        [session configureProfiles:profiles]; Tick(session,e,Frame());
        PHOrbSnapshot state{}; [session readFourBattle:&state frame:Frame() reason:nil];
        const NSInteger prepared=[session prepareFourBoard:&state frame:Frame() reason:nil];
        if (fault==2 || fault==3 || fault==4 || fault==6 || fault==8 || fault==9) {
            Check(prepared==0 && e->healingCalls==unsigned(fault==9) && !e->conversionCalls,
                "disabled, full/unknown HP, noncritical four-heart route, uncharged or native-unavailable healing remains a puzzle");
            Check([session prepareFourBoard:&state frame:Frame() reason:nil]==0 && e->healingCalls==unsigned(fault==9),
                "a declined healing preparation never retries on the same board");
            if (fault==6) {
                Check([session startFourBoard:&state frame:Frame() reason:nil] && UntilPhase(session,e,@"complete") &&
                    [session.snapshot[@"goalPlan"][@"fourHeartFourPreference"] boolValue],
                    "noncritical low HP uses effective heart-four preference in the real puzzle plan");
            }
        } else {
            Check(prepared==1 && e->healingCalls==1 && !e->conversionCalls,"HP recovery can run independently of conversion recovery");
            NSDictionary *trace=session.snapshot[@"fourSkillRecovery"];
            Check([trace[@"candidates"][1][@"reason"] isEqual:@"beneficial-healing"] &&
                [trace[@"projectedTier"] isEqual:@2] && [trace[@"benefitTier"] isEqual:@0],
                "pure healing projects the original inventory with zero conversion benefit");
            s.phase=2; s.automation.busy=false; a.state=0; ++s.automation.skillUses;
            s.fourReceipt={}; s.fourReceipt.valid=true; s.fourReceipt.slot=1;
            s.fourReceipt.skill=fault==5 ? 1002 : 1001; s.fourReceipt.catalogID=m.catalogID;
            if (fault!=1) s.automation.hp=700;
            const NSInteger finished=[session prepareFourBoard:&state frame:Frame() reason:nil];
            Check((fault==1 || fault==5) ? finished<0 : finished==0,
                "HP recovery requires both the exact native skill receipt and a real HP increase");
            if (!fault || fault==7) Check([session.snapshot[@"fourSkillRecovery"][@"actualHPGain"] unsignedIntValue]==500 &&
                [session prepareFourBoard:&state frame:Frame() reason:nil]==0 && e->healingCalls==1,
                "confirmed healing records measured HP and cannot chain another skill");
        }
        [session queueStop:@"healing fixture end"];
    }
    for (unsigned scenario=0;scenario<4;++scenario) {
        auto e=[FourConversionEngine new]; FourShortageBoard(e,scenario==3 ? 5 : 2); auto &s=e->live;
        s.automation.hpKnown=true; s.automation.hp=scenario==1 ? 400 : 200; s.automation.maximumHP=1000;
        s.fourSkills.valid=s.fourSkills.healRateKnown=true; s.fourSkills.healRate=10000; s.fourSkills.healRateSignature=1;
        for (unsigned slot:{1u,2u}) {
            auto &a=s.automation.members[slot]; a.active=true; a.bound=false; a.state=0;
            a.charge=scenario==2 && slot==2 ? 3 : 4; a.assistCatalogID=0; a.temporaryTurns=0;
            auto &m=s.fourSkills.members[slot]; m.known=true; m.sourceSlot=slot; m.catalogID=a.nativeCatalogIDs[0];
            m.activeSkill=m.rootSkill=1000+slot; m.signature=slot; m.cooldown=4; m.effectCount=1;
            m.effects[0]=slot==1 ? PHOrbFourEffect{71,{0,1,2,3,4,5,-1,-1}} : PHOrbFourEffect{117,{0,0,0,50}};
        }
        if (scenario==3) {
            // Two equally useful 50% heals. Only the shorter CD converts hearts.
            for (unsigned i=26;i<30;++i) s.board.types[i]=5;
            auto &first=s.fourSkills.members[1]; first.effectCount=2;
            first.effects[0]={117,{0,0,0,50}}; first.effects[1]={9,{5,0}};
            s.automation.members[2].charge=s.fourSkills.members[2].cooldown=5;
        }
        e->conversionResult=PHOrbSkillStarted;
        auto session=[[PHOrbSession alloc] initWithEngine:e]; Tick(session,e,Frame());
        PHOrbSnapshot state{}; [session readFourBattle:&state frame:Frame() reason:nil];
        Check([session prepareFourBoard:&state frame:Frame() reason:nil]==1 &&
            e->healingCalls==unsigned(!scenario || scenario==3) && e->conversionCalls==unsigned(scenario==1 || scenario==2),
            "critical HP prioritizes ready healing; moderate HP or an uncharged healer retains useful leader conversion");
        if (scenario==3) {
            NSDictionary *trace=session.snapshot[@"fourSkillRecovery"];
            Check([trace[@"slot"] isEqual:@3] && [trace[@"wouldLoseHearts"] isEqual:@NO] &&
                [trace[@"candidates"][1][@"projectedInventory"][@"lostEffectiveHeartFour"] isEqual:@YES] &&
                [trace[@"projectedInventory"][@"effectiveHeartFour"] isEqual:@YES],
                "the equal heal preserving four hearts wins even with a longer cooldown");
        }
        Check([session prepareFourBoard:&state frame:Frame() reason:nil]==1 && e->healingCalls+e->conversionCalls==1,
            "a pending recovery never chains the other skill while awaiting its receipt");
        [session queueStop:@"healing and conversion priority fixture end"];
    }
    FourSpatialConversionSessionTests();
    for (unsigned fault=0;fault<6;++fault) {
        auto e=[FourConversionEngine new]; FourShortageBoard(e,2); auto &s=e->live;
        FourSevenComboBoard(s); s.fourSkills.valid=true;
        if (fault==4) s.assistRecovery.attackRoster={};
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
            NSDictionary *outcome=session.snapshot[@"searchTrace"][@"fourLeaderOutcome"];
            Check([outcome[@"tierGoalsMet"] isEqual:@YES] && [outcome[@"originalLeaderMet"] isEqual:@NO] &&
                [outcome[@"firstWaveCombos"] isEqual:@7] && [outcome[@"requiredFirstWaveCombos"] isEqual:@8],
                "seven Combo fulfils the fallback but misses the original eight-Combo minimum");
            [session queueStop:@"fixture fallback complete"]; continue;
        }
        Check(prepared==1 && e->conversionCalls==1 && !e->stages,"same-board Combo compound starts exactly once after failed search");
        s.phase=2; s.automation.busy=false; s.automation.members[1].state=0; ++s.automation.skillUses;
        s.fourReceipt={}; s.fourReceipt.valid=true; s.fourReceipt.slot=1; s.fourReceipt.skill=43561; s.fourReceipt.catalogID=m.catalogID;
        s.enemyCombo.adjustmentTurns=0x401; s.enemyCombo.adjustment=3;
        for (unsigned i=0;i<30;++i) s.board.types[i]=(i/6)%2 ? 1 : 5;
        Check([session prepareFourBoard:&state frame:Frame() reason:nil]==0 &&
            [session startFourBoard:&state frame:Frame() reason:nil] && UntilPhase(session,e,@"complete") &&
            e->conversionCalls==1 && e->releases==1,
            "confirmed compound rereads the real split board and completes one newly planned gesture");
        NSDictionary *outcome=session.snapshot[@"searchTrace"][@"fourLeaderOutcome"];
        Check([outcome[@"originalLeaderMet"] isEqual:@YES] && [outcome[@"requiredFirstWaveCombos"] isEqual:@5] &&
            [outcome[@"firstWaveCombos"] isEqual:@5] && [outcome[@"totalComboBonusSources"][3] isEqual:@3] &&
            [outcome[@"totalComboTarget"] isEqual:@8], "only the confirmed plus-three effect reduces the original target");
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
        NSDictionary *outcome=session.snapshot[@"searchTrace"][@"fourLeaderOutcome"];
        NSDictionary *released=[session.snapshot[@"executionHistory"] lastObject];
        NSDictionary *event=[session.snapshot[@"fourBoardProgress"][@"events"] lastObject];
        Check([outcome[@"tierGoalsMet"] isEqual:@YES] && [outcome[@"originalLeaderMet"] isEqual:@NO] &&
            [outcome isEqual:released[@"search"][@"fourLeaderOutcome"]] && [outcome isEqual:event[@"search"][@"fourLeaderOutcome"]],
            "a legal 4P fallback never claims that two colours activated the four-colour leader");
        const double firstDeadline=[session.snapshot[@"searchTrace"][@"fourSharedDeadline"] doubleValue];
        FourShortageBoard(e,4); ++e->live.wave; ++e->live.multiplayer.turnSerial;
        Check([session readFourBattle:&current frame:Frame() reason:nil] &&
            [session startFourBoard:&current frame:Frame() reason:nil] && UntilPhase(session,e,@"complete") &&
            [session.snapshot[@"goalPlan"][@"teamTurnTier"] isEqual:@"four-player"] && e->releases==2 &&
            [session.snapshot[@"searchTrace"][@"fourLeaderOutcome"][@"originalLeaderMet"] isEqual:@YES] &&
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
