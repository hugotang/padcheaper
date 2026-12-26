// One-shot policy coverage on bounded legal swaps. These cases use the real
// Session/planner and preserve separate native evidence reads.
#include "orb_attack_fixture.h"
@interface SmartOnceTestEngine : FixedTestEngine {
@public
    unsigned shortClockOnRead;
}
@end
@implementation SmartOnceTestEngine
- (BOOL)readSmartOnce:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    if (![self readAutomation:state frame:frame reason:reason]) return NO;
    if (!PHOrbSmartPlanningMode(state)) return NO;
    if (shortClockOnRead && --shortClockOnRead==0) state->multiplayer.remainingSeconds=.569549560546875;
    state->automation.window=false;
    return YES;
}
- (BOOL)readAutomation:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    if (![super readAutomation:state frame:frame reason:reason]) return NO;
    state->assistRecovery = {}; state->unmatchableRecovery = {}; state->enemyCombo = {};
    return YES;
}
@end

@interface FourReleaseAdvanceEngine : SmartOnceTestEngine {
@public
    bool replaceMatchOnRelease;
}
@end
@implementation FourReleaseAdvanceEngine
- (void)nativeFrame {
    const bool released=staged && !down && live.dragged;
    [super nativeFrame];
    if (released && !live.dragged) {
        ++live.wave; ++live.multiplayer.turnSerial;
        if (replaceMatchOnRelease) ++live.multiplayer.clockStart;
    }
}
@end

static void SmartMultiplayerBoard(SmartOnceTestEngine *e, unsigned players, bool continuation=false) {
    CommonTeamBoard(e,false);
    const auto team=e->live.automation;
    if (continuation) SetSessionContinuation(e,1); else SetMultiplayer(e,players,1);
    e->live.automation=team; e->live.automation.window=false;
    e->smartMultiplayerEvidence=YES;
    SetLeaderContextFixture(&e->live,14242,66063,13834,63039);
    e->live.assistRecovery.attackRoster=AttackRosterFixture();
    e->live.enemyCombo.bonus.valid=true;
    if (players==4) {
        e->live.fourWaitReady=true;
        e->live.automation.fourEnemyTimingKnown=true;
        SetExtraLeaderFixture(&e->live); e->live.automation.members[5]={};
        e->live.automation.hpKnown=false; // Competitive scoring has no solo HP recipe.
        e->live.assistRecovery.healing={};
    }
}

#include "orb_four_recovery_session_tests.inc"
#include "orb_four_wait_session_tests.inc"
#include "orb_four_handoff_tests.inc"
static void SmartMultiplayerSessionTests() {
    FourWaitSessionTests();
    FourHandoffSessionTests();
    FourConversionSessionTests();
    {
        auto e=[SmartOnceTestEngine new]; SmartMultiplayerBoard(e,4);
        auto session=[[PHOrbSession alloc] initWithEngine:e];
        auto &current=e->live;
        // Independent IDs from the retained 0.5.86 report. The member IDs
        // below are synthetic; this checks the actual Session roster bridge.
        current.leaderNumbers[0]=10744;
        current.leaderContext.catalogIDs[0]=current.leaderContext.parameterIDs[0]=9010744;
        current.leaderContext.sourceCatalogIDs[0]=10744; current.leaderContext.skillIDs[0]=46290;
        current.leaderContext.extraSelection=current.leaderContext.extraRecord=10000051;
        current.leaderContext.extraSkill=48674;
        PHFourState draft{}; draft.seat=current.multiplayer.localSeat; draft.leader=9010744;
        for (unsigned i=0;i<4;++i) {
            draft.selected[i]=10000101+i;
            current.automation.members[i+1].nativeCatalogIDs[0]=draft.selected[i];
        }
        Check(PHOrbCanPreview(&current) && PHOrbLeaderContextReady(&current) &&
            [session fourRosterMatches:&draft battle:&current],
            "real 4P roster bridge binds the fixed leader and four HOLD members independently of the extra helper");
        for (unsigned fault=0;fault<6;++fault) {
            auto changed=current; auto expected=draft;
            if (fault==0) expected.leader=current.leaderContext.extraSelection;
            if (fault==1) changed.leaderContext.catalogIDs[0]+=1000000; // Same public card number, different variant.
            if (fault==2) changed.automation.members[1].nativeCatalogIDs[0]=101;
            if (fault==3) std::swap(changed.automation.members[1],changed.automation.members[2]);
            if (fault==4) changed.automation.members[4].active=false;
            if (fault==5) ++expected.seat;
            Check(![session fourRosterMatches:&expected battle:&changed],
                "extra-helper substitution, same-number variant, changed HOLD slot, inactive member or wrong seat cannot inherit the draft");
        }
        Check(!e->multiplayerArms && !e->stages && !e->skillAttempts,
            "roster validation alone grants no puzzle or skill authority");
    }
    for (bool replaced:{false,true}) {
        auto e=[FourReleaseAdvanceEngine new]; SmartMultiplayerBoard(e,4);
        e->replaceMatchOnRelease=replaced;
        auto session=[[PHOrbSession alloc] initWithEngine:e];
        Check([session configureSettings:CommonTurnSettings()],"release-advance fixture configures smart goals");
        Tick(session,e,Frame()); PHOrbSnapshot current{};
        Check([session readFourBattle:&current frame:Frame() reason:nil] &&
            [session startFourBoard:&current frame:Frame() reason:nil],"4P release-advance fixture starts one board");
        Check(UntilPhase(session,e,replaced ? @"stopped" : @"complete") && e->releases==1 && !e->live.dragged &&
            [session.snapshot[@"completed"] unsignedIntegerValue]==NSUInteger(!replaced),
            "same-frame release and wave advance completes once, but a replacement match never acknowledges the old release");
    }
    {
        auto e=[SmartOnceTestEngine new]; SmartMultiplayerBoard(e,4);
        auto session=[[PHOrbSession alloc] initWithEngine:e];
        NSMutableDictionary *settings=[CommonTurnSettings() mutableCopy];
        settings[@"minimumTotalCombo"]=@99; // Deliberately impossible saved solo target.
        Check([session configureSettings:settings],"4P bridge fixture preserves saved panel settings");
        Tick(session,e,Frame()); PHOrbSnapshot current{};
        Check([session readFourBattle:&current frame:Frame() reason:nil] &&
            [session startFourBoard:&current frame:Frame() reason:nil],"outer 4P owner arms one fresh smart board");
        Check(UntilPhase(session,e,@"complete") && e->releases==1 && !e->skillAttempts && !e->eightArmed,
            "4P bridge executes one board without inheriting solo total Combo or skills");
        Check([session.snapshot[@"searchTrace"][@"goalMode"] isEqual:@"four-player-team"] &&
            [session.snapshot[@"minimumTotalCombo"] isEqual:@99],
            "4P effective leader goals do not rewrite saved settings");
        const NSUInteger arms=e->multiplayerArms, releasedReads=e->reads;
        for (unsigned i=0;i<20;++i) Tick(session,e,Frame());
        Check(e->multiplayerArms==arms && e->releases==1,"outer owner must explicitly authorize the next board");
        Check(e->reads==releasedReads && ![session.snapshot[@"onceReadiness"][@"monitoring"] boolValue],
            "the 4P puzzle driver leaves next-board reads to the match owner after release");
    }
    for (bool known:{false,true}) {
        auto e=[SmartOnceTestEngine new]; SmartMultiplayerBoard(e,4);
        e->live.assistRecovery.leaderGoalsKnown=known;
        e->live.assistRecovery.attackRoster={};
        NSDictionary *plan=PHOrbPlanForTeamTurn(@{@"available":@YES,@"goals":@[]},&e->live,NO);
        if (known) Check([plan[@"available"] boolValue] && [plan[@"teamTurnTier"] isEqual:@"four-player"],
            "optional member baseline is not a mandatory 4P leader-source gate");
        else Check(![plan[@"available"] boolValue] && [plan[@"message"] containsString:@"隊長條件尚未完整解析"],
            "4P diagnostics identify incomplete leader parsing instead of blaming optional member output");
    }
    for (unsigned mode=0;mode<3;++mode) {
        auto e=[SmartOnceTestEngine new]; SmartMultiplayerBoard(e,mode==1 ? 4 : 3,mode==2);
        auto session=TeamOnceSession(e,AssistSettings(NO));
        Check(UntilPhase(session,e,@"complete") && e->releases==1 && e->multiplayerArms==1 &&
            !e->skillAttempts && !e->targetCalls && !e->unmatchableReads && !e->eightArmed,
            "smart 3P, 4P and ThreeSolo complete exactly one local gesture without skills or Auto");
        NSDictionary *trace=session.snapshot[@"searchTrace"];
        Check([trace[@"attackPreference"][@"baselineKnown"] boolValue] &&
            [trace[@"evaluation"][@"memberAttackBaselineActive"] boolValue] &&
            ![trace[@"attackPreference"][@"nativeFourPlayerScoreKnown"] boolValue],
            "member output is observable without claiming the competitive event score");
        Check([trace[@"attackPreference"][@"teamRowBonus"] count]==5,
            "diagnostics expose the effective team row coefficients separately from member factors");
        Check(trace[@"attackAlternativePasses"] && trace[@"attackAlternativeCandidates"] &&
            trace[@"attackAlternativeImprovements"] && [trace[@"attackAlternativePasses"] unsignedIntValue]<=4,
            "search diagnostics distinguish bounded optional attack work from the ordinary search");
        if (mode==1) Check([session.snapshot[@"goalPlan"][@"teamTurnTier"] isEqual:@"four-player"] &&
            ![session.snapshot[@"goalPlan"][@"recoveryActive"] boolValue] &&
            ![session.snapshot[@"goalPlan"][@"healingPreferenceActive"] boolValue] &&
            [trace[@"turnObjectives"][@"goalPriorityOrder"] containsObject:@"optional-attack-quality"],
            "4P uses its single-leader tier and never inserts a solo HP target");
        const auto stages=e->stages;
        for (unsigned i=0;i<30;++i) Tick(session,e,Frame());
        [session queueAutomatic];
        Check(e->stages==stages && e->releases==1 && ![session.snapshot[@"automatic"] boolValue],
            "smart multiplayer never automatically plays another board");
    }
    for (unsigned players : {3u,4u}) for (bool held : {false,true}) for (unsigned change=0;change<5;++change) {
        auto e=[SmartOnceTestEngine new]; SmartMultiplayerBoard(e,players);
        auto session=TeamOnceSession(e,AssistSettings(NO));
        Check(UntilPhase(session,e,@"arming"),"multiplayer attack fixture reaches arming");
        if (held) UntilDragging(session,e);
        if (!change) ++e->live.assistRecovery.attackRoster.signature;
        if (change==1) ++e->live.automation.members[0].number;
        if (change==2) ++e->live.enemyCombo.bonus.sourceSignature;
        if (change==3) e->failAssist=YES;
        if (change==4) e->live.assistRecovery.attackRoster.rowBonus[0]=.9;
        Check(UntilPhase(session,e,@"stopped") && ![session.snapshot[@"completed"] unsignedIntValue] &&
            !e->live.dragged && e->releases==unsigned(held) && !e->skillAttempts,
            "changed member/Combo sources cancel before touch or cleanly release the owned multiplayer orb");
    }
    for (unsigned change=0;change<4;++change) {
        auto e=[SmartOnceTestEngine new]; SmartMultiplayerBoard(e,4);
        if (!change) e->live.multiplayer.remainingSeconds=0;
        if (change==1) e->live.multiplayer.viewTeam=0;
        if (change==2) e->live.multiplayer.countdownReady=0;
        if (change==3) e->live.leaderContext.extraHelper=false;
        auto session=TeamOnceSession(e,AssistSettings(NO));
        Check(UntilPhase(session,e,@"stopped") && !e->stages && !e->skillAttempts,
            "expired clocks, another board, countdown and an unverified extra slot refuse 4P input");
    }
}

static void SmartOnceSessionTests() {
    SmartMultiplayerSessionTests();
    {
        // Only a harmless fire swap is possible. Spinner 4 extends the water
        // four in phase 1. The fire shield still works in both phases.
        auto e = [SmartOnceTestEngine new]; CommonTeamBoard(e,false);
        auto &board = e->live.board; auto &leader = e->live.assistRecovery;
        board.spinnerMask = (UINT64_C(1) << 4) | (UINT64_C(1) << 11); board.spinnerColors = 6;
        leader.leaderGoals.items[1] = {PHOrbGoalFour,2,1,0};
        leader.leaderShieldKnown = true; leader.leaderShieldGoals.count = 1;
        leader.leaderShieldGoals.items[0] = leader.leaderGoals.items[0];
        auto session = TeamOnceSession(e,AssistSettings(NO));
        Check(UntilPhase(session,e,@"complete") && e->releases == 1 && !e->skillAttempts,
            "a failed water four can use a new, fully checked fire-shield tier");
        NSDictionary *state = session.snapshot, *failed = state[@"lastSpinnerFailure"], *released = state[@"lastSpinnerSuccess"];
        NSArray *history = state[@"spinnerHistory"], *phases = released[@"colorPhases"][@"phases"];
        Check(history.count == 2 && [history[0][@"generation"] isEqual:failed[@"generation"]] &&
            [history[1][@"generation"] isEqual:released[@"generation"]] && [history[1][@"tier"] isEqual:@"shield"] &&
            [history[1][@"originalLeaderMet"] isEqual:@NO] && [failed[@"evaluation"][@"goalsMet"] isEqual:@NO] &&
            [failed[@"colorPhases"][@"phaseCount"] isEqual:@2] && [failed[@"predictedBoard"][@"types"] count] == 30,
            "tier retries preserve the replayed failure and the independently acknowledged shield generation");
        Check(phases.count == 2 && [phases[0][@"originalLeaderMet"] isEqual:@YES] && [phases[1][@"originalLeaderMet"] isEqual:@NO] &&
            [phases[0][@"goalsMet"] boolValue] && [phases[1][@"goalsMet"] boolValue] &&
            ([phases[0][@"firstWaveFourColors"] unsignedIntValue] & 2) && !([phases[1][@"firstWaveFourColors"] unsignedIntValue] & 2) &&
            [phases[0][@"heartFours"] isEqual:@1] && [phases[1][@"heartRecoveryUnits"] unsignedIntValue] > 0,
            "each phase distinguishes the full leader, shield, attack four and heart recovery on the same prediction");
    }
    for (bool smart : {false,true}) {
        auto e=[SmartOnceTestEngine new]; CommonTeamBoard(e,false);
        // A rescue rule, assist-void setting and absorption are intentionally
        // present. Smart once must neither run skills nor add their goals.
        auto &s=e->live; s.assistRecovery.turns=3;
        s.board.unmatchableColors=4; s.unmatchableTurns=3; e->unknownUnmatchable=YES;
        s.automation.enemyEffects=PHOrbEnemyComboAbsorb; s.enemyCombo.turns[0]=3; s.enemyCombo.thresholds[0]=99;
        NSMutableDictionary *settings=[CommonTurnSettings(@[CommonRescueRule()]) mutableCopy];
        settings[@"assistRecoveryL"]=@YES;
        auto session=TeamOnceSession(e,settings,smart);
        NSMutableDictionary *otherMode=[PHOrbDefaultProfiles() mutableCopy]; otherMode[@"onceSmartPlanning"]=@(!smart);
        NSMutableDictionary *otherSettings=[settings mutableCopy]; otherSettings[@"quality"]=@"thorough";
        Check(![session configureProfiles:otherMode] && ![session configureSettings:otherSettings],
            "an active one-shot keeps the mode and recipe captured at its tap");
        Check(UntilPhase(session,e,smart ? @"complete" : @"stopped"),"smart once uses feasible leader/healing goals; strict once retains its impossible water column");
        NSDictionary *state=session.snapshot, *trace=state[@"searchTrace"], *plan=state[@"goalPlan"];
        Check(e->releases==unsigned(smart) && !e->skillAttempts && !e->targetCalls && !e->unmatchableReads && !e->enemyComboReads,
            "one-shot policy never starts skills, targeting, latent recovery or automatic absorption goals");
        Check(![plan[@"assistRecoveryActive"] boolValue] && ![plan[@"unmatchableRecoveryActive"] boolValue] &&
            [state[@"goals"] isEqual:settings[@"goals"]] && [trace[@"onceSmartPlanning"] boolValue]==smart &&
            ![state[@"automatic"] boolValue],"smart planning leaves the saved recipe and Auto intent unchanged");
        if (smart) {
            Check([plan[@"teamTurnLeaderRequired"] boolValue] && [plan[@"recoveryActive"] boolValue] &&
                [plan[@"healingPreferenceActive"] boolValue] && [trace[@"attackPreference"][@"fourWeights"][1] isEqual:@7] &&
                [trace[@"evaluation"][@"heartFours"] unsignedIntValue]>0,"smart once retains required hearts and useful attack/healing preferences");
            NSDictionary *receipt=[state[@"executionHistory"] lastObject];
            Check([receipt[@"scope"] isEqual:@"once"] && [receipt[@"search"][@"onceSmartPlanning"] boolValue] &&
                [receipt[@"releaseConfirmed"] boolValue],"one-shot release retains its selected planning mode");
            NSUInteger stages=e->stages;
            for (unsigned i=0;i<30;++i) Tick(session,e,Frame());
            Check(e->stages==stages && e->releases==1 && ![session.snapshot[@"once"] boolValue],"successful smart once never starts another board");
        }
        [session queueStop:@"one-shot policy complete"];
    }
    {
        auto e=[SmartOnceTestEngine new]; CommonTeamBoard(e,false);
        e->live.automation.window=false; e->live.automation.windowBlocks=PHOrbSkillWindowSeal | PHOrbSkillWindowLimit;
        auto session=TeamOnceSession(e,CommonTurnSettings());
        Check(UntilPhase(session,e,@"complete") && e->releases==1 && !e->skillAttempts,
            "skill-only seals and limits do not block a legal smart one-shot board");
        NSMutableDictionary *strict=[PHOrbDefaultProfiles() mutableCopy]; strict[@"onceSmartPlanning"]=@NO;
        Check([session configureProfiles:strict],"a completed smart one-shot can switch back to strict mode");
        CommonTeamBoard(e,false); e->live.moves=0; e->live.phase=2;
        [session queueOnce];
        Check(UntilPhase(session,e,@"stopped") && e->releases==1 &&
            ![session.snapshot[@"searchTrace"][@"onceSmartPlanning"] boolValue],
            "switching back to strict restores the saved impossible column without leaking smart goals");
    }
    // Total Combo remains the user's/leader's target; an absorption threshold
    // does not silently become another smart-once objective.
    {
        auto e=[SmartOnceTestEngine new]; CommonTeamBoard(e,false);
        e->live.enemyCombo.bonus.valid=true;
        e->live.enemyCombo.turns[0]=3; e->live.enemyCombo.thresholds[0]=99;
        e->live.automation.enemyEffects=PHOrbEnemyComboAbsorb;
        NSMutableDictionary *settings=[CommonTurnSettings() mutableCopy]; settings[@"minimumTotalCombo"]=@2;
        auto session=TeamOnceSession(e,settings);
        Check(UntilPhase(session,e,@"complete") && e->enemyComboReads && !e->skillAttempts &&
            [session.snapshot[@"searchTrace"][@"totalCombo"][@"target"] isEqual:@2],"smart once reads Combo credit without applying an enemy absorption target");
        [session queueStop:@"one-shot total combo complete"];
    }
    for (bool held : {false,true}) for (unsigned change=0;change<6;++change) {
        auto e=[SmartOnceTestEngine new]; CommonTeamBoard(e,false);
        auto session=TeamOnceSession(e,CommonTurnSettings());
        Check(UntilPhase(session,e,@"arming"),"smart once prepares a bounded route before evidence mutation");
        if (held) UntilDragging(session,e);
        switch (change) {
            case 0: --e->live.automation.hp; break;
            case 1: ++e->live.automation.members[0].number; break;
            case 2: ++e->live.automation.skillUses; break;
            case 3: ++e->live.assistRecovery.leaderSignature; break;
            case 4: ++e->live.assistRecovery.attackFour[1]; break;
            case 5: e->failAssist=YES; break;
        }
        Check(UntilPhase(session,e,@"stopped") && ![session.snapshot[@"completed"] unsignedIntValue] &&
            e->releases==unsigned(held) && !e->live.dragged && !e->skillAttempts,
            "changed HP/team/skills/leader/awakening evidence or failed reads cancel before input or release an owned drag");
        [session queueStop:@"one-shot changed evidence complete"];
    }
    for (unsigned change=0;change<4;++change) {
        auto e=[SmartOnceTestEngine new]; CommonTeamBoard(e,false);
        auto session=TeamOnceSession(e,CommonTurnSettings());
        Check(UntilSolveStarts(session,e),"smart once worker starts before stale-result check");
        if (change==0) --e->live.automation.hp;
        else if (change==1) ++e->live.assistRecovery.healing.signature;
        else if (change==2) [session stopByUser];
        else [session stopForLifecycle:@"background during smart search"];
        for (unsigned i=0;i<100;++i) Tick(session,e,Frame());
        Check(!e->stages && !e->skillAttempts && ![session.snapshot[@"busy"] boolValue],"stale or cancelled smart work cannot execute a late route");
    }
    for (unsigned players : {8u}) {
        auto e=[SmartOnceTestEngine new]; SetMultiplayer(e,players);
        auto session=TeamOnceSession(e,AssistSettings(NO));
        Check([session.snapshot[@"phase"] isEqual:@"stopped"] && !e->stages && !e->multiplayerArms &&
            ![session.snapshot[@"canOnce"] boolValue] &&
            [session.snapshot[@"onceReadiness"][@"blockers"] containsObject:@"smart-once-mode-unsupported"],
            "8P keeps its dedicated strict/activity planning contract");
    }
    for (unsigned invalid=0;invalid<5;++invalid) {
        auto e=[SmartOnceTestEngine new]; CommonTeamBoard(e,false);
        if (invalid==0) e->live.automation.hpKnown=false;
        else if (invalid==1) e->live.identity.sourceMode=1;
        else if (invalid==2) e->live.multiplayer.kind=PHOrbMultiplayerThreeSolo;
        else if (invalid==3) e->failAssist=YES;
        else e->live.assistRecovery.leaderSignature=0;
        auto session=TeamOnceSession(e,CommonTurnSettings());
        Check(UntilPhase(session,e,@"stopped") && !e->stages && !e->skillAttempts,
            "unknown required evidence and non-ordinary solo modes refuse smart input");
    }
    // Keep a stopped fixed profile in the Session, then request panel smart
    // goals. A retained fixed step must not lend its policy or skill actions.
    {
        auto e=[SmartOnceTestEngine new];
        NSMutableDictionary *library=FixedSessionLibrary(FixedSessionProfile(e)); library[@"onceSmartPlanning"]=@YES;
        auto session=StartFixedTestWithLibrary(e,library);
        AdvanceFixedToSolveOrStop(session,e); [session stopByUser];
        Check([session.snapshot[@"activeProfile"][@"fixedPlan"] isKindOfClass:NSDictionary.class],
            "stale-profile fixture retains the actual previously bound fixed strategy");
        CommonTeamBoard(e,false); e->live.enemyCombo.bonus.valid=true;
        NSMutableDictionary *settings=[CommonTurnSettings() mutableCopy]; settings[@"minimumTotalCombo"]=@2;
        Check([session configureSettings:settings],"stopped fixed strategy permits a new panel recipe");
        NSUInteger skills=e->skillAttempts, targets=e->targetCalls;
        [session queueOnce];
        Check(UntilPhase(session,e,@"complete") && e->releases==1 && e->skillAttempts==skills && e->targetCalls==targets &&
            [session.snapshot[@"goalPlan"][@"teamTurnActive"] boolValue] &&
            [session.snapshot[@"searchTrace"][@"totalCombo"][@"target"] isEqual:@2] &&
            ![session.snapshot[@"searchTrace"][@"onceFollowsTemplate"] boolValue],
            "smart once ignores a retained fixed-profile policy while preserving its own Combo proof");
    }
    // Reuse the bounded native-timing fixture: two actual heart takes remain
    // possible in smart mode, with evidence checked throughout held waits.
    for (bool revoke : {false,true}) {
        auto e=MultiFishingSessionEngine(true);
        e->live.assistRecovery.leaderSignature=77; e->live.assistRecovery.leaderGoalsKnown=true;
        auto session=MultiFishingSession(e);
        NSMutableDictionary *library=[PHOrbDefaultProfiles() mutableCopy]; library[@"onceSmartPlanning"]=@YES;
        Check([session configureProfiles:library],"smart multi-take fixture selects the public one-shot mode");
        FishingIntent(session,e);
        Check([session.snapshot[@"searchTrace"][@"multiFishingSelected"] boolValue],"smart once retains the shared spinner fishing search");
        if (revoke && MultiFishingSessionWait(session,e)) ++e->live.assistRecovery.leaderSignature;
        for (unsigned i=0;i<1000 && [session.snapshot[@"busy"] boolValue];++i) Tick(session,e,Frame(),1.0/60);
        Check(e->releases==1 && !e->live.dragged && !e->skillAttempts && ![session.snapshot[@"automatic"] boolValue] &&
            [session.snapshot[@"phase"] isEqual:revoke ? @"stopped" : @"complete"] &&
            [session.snapshot[@"completed"] unsignedIntegerValue]==NSUInteger(!revoke),
            "smart fishing completes one board or safely releases when its held team evidence is revoked");
    }
}
