// Real PHFourSession + PHOrbSession bridge, with native I/O replaced only at
// the edges. This covers the gap hidden by the old always-busy FourBattle fake.
#include "PHFourPolicy.h"
@interface FourHandoffMenuEngine : NSObject <PHFourEngine> {
@public
    PHFourState live;
    PHFourAction action;
    NSUInteger pick;
    bool pending;
}
@end
@implementation FourHandoffMenuEngine
- (BOOL)read:(PHFourState *)s frame:(PHBattleFrame)f reason:(NSString **)r { *s=live; s->frame=f; return YES; }
- (BOOL)perform:(PHFourAction)a candidate:(NSUInteger)i expected:(const PHFourState *)s reason:(NSString **)r {
    action=a; pick=i; pending=true; return YES;
}
- (BOOL)continueInput:(PHBattleFrame)f reason:(NSString **)r { pending=false; return YES; }
- (BOOL)finishInput:(NSString **)r { return YES; }
- (BOOL)inputStaged { return NO; }
- (BOOL)inputPending { return pending; }
- (void)cancelInput { pending=false; }
@end
static void FourHandoffTick(PHFourSession *owner,PHOrbSession *puzzle,SmartOnceTestEngine *engine) {
    now+=.02; [owner beforeFrame:Frame() time:now];
    [puzzle beforeFrame:Frame() time:now];
    [engine nativeFrame]; [puzzle finishNativeFrame]; [owner finishNativeFrame];
    [puzzle afterFrame:Frame() time:now];
    [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.001]];
}
static void FourHandoffDraft(PHFourSession *owner,PHOrbSession *puzzle,FourHandoffMenuEngine *menu,SmartOnceTestEngine *e) {
    const auto board=e->live; auto &s=menu->live;
    s.valid=s.stable=s.interactive=s.inputQuiet=true; s.page=PHFourOverview;
    s.menu=s.requestedMenu=267; s.variant=23; s.phase=18; s.category=11;
    s.globalOverlay=s.request=-1; s.dungeon=board.identity.dungeon; s.floor=1; s.input=board.inputManager;
    now=NSProcessInfo.processInfo.systemUptime; [owner start:Frame() time:now];
    FourHandoffTick(owner,puzzle,e); FourHandoffTick(owner,puzzle,e);
    s.page=PHFourQueueConfirm; FourHandoffTick(owner,puzzle,e); FourHandoffTick(owner,puzzle,e);
    s.page=PHFourMatching; s.phase=59; s.interactive=false; FourHandoffTick(owner,puzzle,e);
    s.page=PHFourDraft; s.menu=s.requestedMenu=262; s.phase=18;
    s.hostFlags=1; s.hostKnown=s.eventSourceKnown=s.draftSourceKnown=true;
    s.floor=board.identity.floor; s.matchDungeon=s.dungeon; s.matchSeed=123; s.floorList=80;
    s.seat=board.multiplayer.localSeat; s.data=90; s.leader=board.leaderContext.catalogIDs[0];
    s.leaderCard.id=s.leader; s.leaderCard.known=true; s.leaderCard.colors=1;
    s.preference.known=true; s.preference.combo=6; s.draftPhase=7; s.interactive=true;
    s.timerActive=true; s.durationLowerBound=20; s.clock=100; s.canRefresh=true;
    for (unsigned i=0;i<5;++i) { auto &c=s.candidates[i]; c.id=10000100+i; c.known=c.selectable=true; c.colors=1; c.awakenings[0]=43; }
    FourHandoffTick(owner,puzzle,e);
    for (unsigned action=0;action<6 && owner.active;++action) {
        FourHandoffTick(owner,puzzle,e); FourHandoffTick(owner,puzzle,e);
        if (menu->action==PHFourRefresh) {
            ++s.offerIndex; ++s.clock; s.canRefresh=s.offerIndex<2;
            for (auto &c:s.candidates) { c.id+=10; c.selectable=true; }
        } else if (menu->action==PHFourPick) {
            const unsigned slot=PHFourSelected(s);
            if (slot>=4) break;
            s.selected[slot]=s.candidates[menu->pick].id; s.held[slot]=s.candidates[menu->pick];
            s.candidates[menu->pick].selectable=false;
        } else { Check(false,"handoff setup requires an actual pick or refresh action"); break; }
        FourHandoffTick(owner,puzzle,e);
    }
    Check(owner.active && PHFourSelected(s)==4,"real bridge finishes four acknowledged member picks across offers");
    for (unsigned i=0;i<4;++i) e->live.automation.members[i+1].nativeCatalogIDs[0]=s.selected[i];
}
static void FourRecoveryHandoffTests() {
    for (unsigned fault=0;fault<7;++fault) {
        auto e=[FourConversionEngine new]; FourShortageBoard(e,2); auto &b=e->live;
        b.assistRecovery.leaderGoals={}; b.assistRecovery.leaderAttackGoals={};
        b.assistRecovery.leaderMinimumTotalCombo=b.assistRecovery.leaderAttackMinimumCombo=8;
        std::fill_n(b.board.types,30,uint8_t(1)); // Sufficient inventory; impossible first-wave geometry.
        b.enemyCombo={}; b.enemyCombo.valid=b.enemyCombo.bonus.valid=true;
        auto puzzle=[[PHOrbSession alloc] initWithEngine:e]; [puzzle configureSettings:CommonTurnSettings()];
        if (fault==4) {
            NSMutableDictionary *profiles=[PHOrbDefaultProfiles() mutableCopy]; profiles[@"fourComboFallback"]=@NO;
            Check([puzzle configureProfiles:profiles],"strict Combo bridge disables only the weaker fallback");
        }
        auto menu=[FourHandoffMenuEngine new];
        auto owner=[[PHFourSession alloc] initWithEngine:menu battle:puzzle];
        FourHandoffDraft(owner,puzzle,menu,e);
        b.fourSkills.valid=true; auto &m=b.fourSkills.members[1];
        m.known=true; m.sourceSlot=1; m.catalogID=b.automation.members[1].nativeCatalogIDs[0];
        m.activeSkill=m.rootSkill=43561; m.signature=1; m.cooldown=6; m.effectCount=2;
        m.effects[0]={71,{1,5,-1}}; m.effects[1]={160,{1,3}};
        b.automation.members[1].charge=(fault==1 || fault==4) ? 5 : 6; b.automation.members[1].assistCatalogID=0;
        e->conversionResult=fault==2 ? PHOrbSkillUnavailable : PHOrbSkillStarted;
        menu->live.page=PHFourBattle; FourHandoffTick(owner,puzzle,e);
        for (unsigned i=0;i<2000 && owner.active && ![puzzle fourBoardRecoveryRequested] && !e->stages;++i)
            FourHandoffTick(owner,puzzle,e);
        Check(owner.active && [puzzle fourBoardRecoveryRequested] && !e->stages && !e->conversionCalls,
            "real outer owner first permits the full search and receives a pre-input recovery request");
        if (fault==3) [owner stop:@"manual stop before deferred skill"];
        if (fault==5) ++b.multiplayer.clockStart;
        if (fault==6) {
            now+=46; [owner beforeFrame:Frame() time:now];
        } else FourHandoffTick(owner,puzzle,e);
        if (fault==3 || fault>=5) {
            Check(!owner.active && ![puzzle fourBoardRecoveryRequested] && !e->conversionCalls && !e->stages,
                "Stop, replaced match and original wait expiry revoke deferred recovery in both owners");
            continue;
        }
        if (!fault) {
            Check([puzzle fourPreparingBoard] && e->conversionCalls==1 && !e->stages,
                "outer owner dispatches the selected compound once and waits for its native receipt");
            b.phase=2; b.automation.busy=false; b.automation.members[1].state=0; ++b.automation.skillUses;
            b.fourReceipt={}; b.fourReceipt.valid=true; b.fourReceipt.slot=1;
            b.fourReceipt.skill=43561; b.fourReceipt.catalogID=m.catalogID;
            b.enemyCombo.adjustmentTurns=0x401; b.enemyCombo.adjustment=3;
            for (unsigned i=0;i<30;++i) b.board.types[i]=((i/6+i%6/3)%2) ? 1 : 5;
        }
        for (unsigned i=0;i<2000 && owner.active && ![owner.snapshot[@"boards"] unsignedIntegerValue];++i)
            FourHandoffTick(owner,puzzle,e);
        if (fault==4) Check(!owner.active && !e->conversionCalls && !e->releases,
            "strict full conditions remain required when no ready compound exists");
        else {
            Check(owner.active && e->releases==1 && [owner.snapshot[@"boards"] unsignedIntegerValue]==1 &&
                e->conversionCalls==(fault==1 ? 0u : 1u) && ![puzzle fourBoardRecoveryRequested] &&
                [puzzle.snapshot[@"goalPlan"][@"teamTurnTier"] isEqual:!fault ? @"four-player" : @"four-combo"],
                "real owner completes one new skill-assisted or deferred fallback route without reopening recovery");
            if (fault==2) {
                b.phase=3; FourHandoffTick(owner,puzzle,e);
                b.phase=2; b.moves=0; b.automation.valid=false; FourHandoffTick(owner,puzzle,e);
                NSDictionary *retained=[owner.snapshot[@"boardHistory"] lastObject][@"skillRecovery"];
                Check([retained[@"nativeAttempt"][@"reasonCode"] isEqual:@"native-can-use-false"] &&
                    [retained[@"nativeAttempt"][@"nativeCanUseCalled"] boolValue] &&
                    ![retained[@"nativeAttempt"][@"nativeStartCalled"] boolValue] &&
                    [retained[@"reason"] isEqual:@"fixture native unavailable"],
                    "archived board retains the exact native refusal and call boundary after fallback release");
            }
            b.phase=28; FourHandoffTick(owner,puzzle,e);
            Check(!owner.active && [owner.snapshot[@"phase"] isEqual:@"complete"],"recovered route still stops at native results");
            Check([owner.snapshot[@"nativeSkillAttempts"] unsignedIntegerValue]==unsigned(fault!=1) &&
                [owner.snapshot[@"confirmedSkills"] unsignedIntegerValue]==unsigned(!fault),
                "repeated preparation polls retain one native eligibility attempt and count only an exact skill receipt");
        }
        [owner stop:@"recovery bridge fixture complete"];
    }
}
static void FourBetweenBoardHandoffTests() {
    for (unsigned fault=0;fault<5;++fault) {
        auto e=[FourReleaseAdvanceEngine new]; SmartMultiplayerBoard(e,4); auto &b=e->live;
        b.fourRevivalKnown=true; b.fourRevivalSerial=4;
        auto puzzle=[[PHOrbSession alloc] initWithEngine:e]; [puzzle configureSettings:CommonTurnSettings()];
        auto menu=[FourHandoffMenuEngine new]; auto owner=[[PHFourSession alloc] initWithEngine:menu battle:puzzle];
        FourHandoffDraft(owner,puzzle,menu,e);
        const auto submitted=b;
        menu->live.page=PHFourBattle; FourHandoffTick(owner,puzzle,e);
        for (unsigned i=0;i<2000 && owner.active && ![owner.snapshot[@"boards"] unsignedIntegerValue];++i)
            FourHandoffTick(owner,puzzle,e);
        Check(owner.active && e->releases==1 && [puzzle.snapshot[@"phase"] isEqual:@"complete"],
            "between-board bridge first completes an actual gesture and its native release");
        b.phase=3; FourHandoffTick(owner,puzzle,e);
        b.phase=2; b.moves=0; b.dragged=0;
        const auto ready=b; // Keep the wave/turn already advanced by native release.
        b.automation={}; FourHandoffTick(owner,puzzle,e);
        Check(owner.active && [owner.snapshot[@"betweenBoards"] boolValue] &&
            ![owner.snapshot[@"submittedBoard"] boolValue] && [owner.snapshot[@"boardHistory"] count]==1,
            "real driver remains complete while the outer owner archives and waits for next-board members");
        const auto stages=e->stages;
        b.phase=33; b.ordinary=b.settled=false;
        b.multiplayer.clockFlags=21; b.multiplayer.remainingSeconds=44.9;
        if (fault==2) b.input.rawActiveMask=1;
        FourHandoffTick(owner,puzzle,e);
        if (fault==2) {
            Check(!owner.active && e->stages==stages && e->releases==1,
                "observed user input after archiving blocks revival without sending another gesture"); continue;
        }
        Check(owner.active && [owner.snapshot[@"revivalWaiting"] boolValue] && ![puzzle stageBusy] &&
            [owner.snapshot[@"boardHistory"] count]==1 && e->stages==stages,
            "archived real completion can suspend for native revival without duplicate history or input");
        if (fault==1) [owner stop:@"manual stop in between-board revival"];
        b.phase=27; b.fourRevivalSerial=5; FourHandoffTick(owner,puzzle,e);
        now+=.16; // Two .02 ticks plus .16 = .20 elapsed; 44.9 - 30 - .2 = 14.7.
        b=ready; b.phase=0; b.fourRevivalSerial=5;
        b.multiplayer.clockStart+=100; b.multiplayer.clockFlags=5; b.multiplayer.remainingSeconds=14.7;
        if (fault==4) ++b.multiplayer.turnSerial;
        FourHandoffTick(owner,puzzle,e);
        b.phase=2;
        if (!fault) {
            auto oldTurn=submitted; oldTurn.multiplayer.clockStart=b.multiplayer.clockStart;
            Check(!PHFourWaitRoster(oldTurn,b),
                "the previous submitted turn cannot describe the observed between-board roster");
        }
        if (fault==3) ++b.automation.members[1].nativeCatalogIDs[0];
        FourHandoffTick(owner,puzzle,e); FourHandoffTick(owner,puzzle,e);
        if (fault) Check(!owner.active && e->stages==stages && e->releases==1,
            "manual Stop, a changed revived roster or an unobserved turn cannot reactivate the archived real driver");
        else {
            for (unsigned i=0;i<2000 && owner.active && [owner.snapshot[@"boards"] unsignedIntegerValue]<2;++i)
                FourHandoffTick(owner,puzzle,e);
            const bool resumed=owner.active && e->releases==2 && [owner.snapshot[@"boards"] unsignedIntegerValue]==2 &&
                [owner.snapshot[@"boardHistory"] count]==1 && ![owner.snapshot[@"betweenBoards"] boolValue];
            if (!resumed) std::fprintf(stderr,"Between-board revival releases=%lu owner=%s puzzle=%s\n",
                (unsigned long)e->releases,owner.snapshot.description.UTF8String,puzzle.snapshot.description.UTF8String);
            Check(resumed,
                "verified between-board revival submits and releases one fresh route with no duplicate archive");
            b.phase=28; FourHandoffTick(owner,puzzle,e);
            Check(!owner.active && [owner.snapshot[@"phase"] isEqual:@"complete"],
                "resumed between-board bridge still ends at this match's results");
        }
        [owner stop:@"between-board bridge fixture complete"];
    }
}
static void FourHandoffSessionTests() {
    FourRecoveryHandoffTests();
    FourBetweenBoardHandoffTests();
    for (unsigned fault=0;fault<8;++fault) {
        auto e=[SmartOnceTestEngine new]; SmartMultiplayerBoard(e,4);
        e->live.fourRevivalKnown=true; e->live.fourRevivalSerial=4;
        const auto board=e->live;
        auto puzzle=[[PHOrbSession alloc] initWithEngine:e]; [puzzle configureSettings:CommonTurnSettings()];
        auto menu=[FourHandoffMenuEngine new]; auto &s=menu->live;
        auto owner=[[PHFourSession alloc] initWithEngine:menu battle:puzzle];
        FourHandoffDraft(owner,puzzle,menu,e);
        const auto ready=e->live;
        s.page=PHFourBattle; FourHandoffTick(owner,puzzle,e);
        Check([owner.snapshot[@"submittedBoard"] boolValue] && !e->stages,"outer owner accepts a board without claiming a gesture");
        if (fault>=3) {
            if (fault>=6) {
                for (unsigned i=0;i<2000 && owner.active && ![owner.snapshot[@"boards"] unsignedIntegerValue];++i)
                    FourHandoffTick(owner,puzzle,e);
                Check(e->releases==1 && owner.active,"revival bridge first records a real native release");
            }
            e->live.phase=33; e->live.ordinary=e->live.settled=false; e->live.automation={};
            e->live.multiplayer.clockFlags=21; e->live.multiplayer.remainingSeconds=47.84;
            FourHandoffTick(owner,puzzle,e);
            const auto paused=e->live;
            Check(owner.active && [owner.snapshot[@"revivalWaiting"] boolValue] && ![puzzle stageBusy],
                "real owner suspends an unstarted puzzle or an acknowledged release before native revival");
            if (fault==4) [owner stop:@"manual stop during revival"];
            e->live.phase=27; e->live.fourRevivalSerial=5; FourHandoffTick(owner,puzzle,e);
            // The recorded 47.84 -> 17.5 clock includes .34 seconds beyond
            // the native thirty-second penalty: two .02 ticks plus .30 here.
            now+=.30;
            e->live=ready; e->live.phase=0; e->live.multiplayer.clockStart+=100;
            e->live.multiplayer.clockFlags=5; e->live.multiplayer.remainingSeconds=fault==5 ? 47.5 : 17.5;
            e->live.fourRevivalSerial=5;
            if (fault==3) Check(!PHFourRevivalClock(paused,e->live,.04) && PHFourRevivalClock(paused,e->live,.34),
                "recorded revival clock rejects an impossible elapsed interval and accepts consistent time");
            FourHandoffTick(owner,puzzle,e);
            e->live.phase=2;
            if (fault==7) ++e->live.automation.members[1].nativeCatalogIDs[0];
            FourHandoffTick(owner,puzzle,e); FourHandoffTick(owner,puzzle,e);
            if (fault==3 || fault==6) {
                const unsigned expected=fault==6 ? 2 : 1;
                for (unsigned i=0;i<2000 && owner.active && [owner.snapshot[@"boards"] unsignedIntegerValue]<expected;++i)
                    FourHandoffTick(owner,puzzle,e);
                const bool resumed=owner.active && e->releases==expected && [owner.snapshot[@"boards"] unsignedIntegerValue]==expected;
                if (!resumed) std::fprintf(stderr,"Revival handoff fault=%u releases=%lu owner=%s puzzle=%s\n",
                    fault,(unsigned long)e->releases,owner.snapshot.description.UTF8String,puzzle.snapshot.description.UTF8String);
                Check(resumed,
                    "verified revival discards old route and drives one new real puzzle under the same outer intent");
                e->live.phase=28; FourHandoffTick(owner,puzzle,e);
                Check(!owner.active && [owner.snapshot[@"phase"] isEqual:@"complete"],"revived real bridge still terminates at results");
            } else Check(!owner.active && e->releases==(fault==7 ? 1u : 0u),
                "manual Stop, wrong time penalty or changed real roster cannot revive automation");
            [owner stop:@"revival fixture complete"]; continue;
        }
        e->live.phase=8; e->live.settled=e->live.ordinary=false; e->live.automation={};
        FourHandoffTick(owner,puzzle,e); FourHandoffTick(owner,puzzle,e);
        Check(owner.active && [owner.snapshot[@"boardProgress"][@"waiting"] boolValue] && !e->stages,
            "outer owner remains active while the real inner driver suspends before input");
        if (fault==1) [owner stop:@"manual stop fixture"];
        if (fault==2) { ++e->live.multiplayer.clockStart; FourHandoffTick(owner,puzzle,e); }
        e->live=ready;
        for (unsigned i=0;i<2000 && owner.active && ![owner.snapshot[@"boards"] unsignedIntegerValue];++i)
            FourHandoffTick(owner,puzzle,e);
        if (fault) Check(!owner.active && !e->stages,"Stop and match replacement revoke both owners without replay");
        else Check(owner.active && [owner.snapshot[@"boards"] unsignedIntegerValue]==1 && e->releases==1,
            "phase2 -> submission -> phase8 -> phase2 completes one real driver gesture under the same owner");
        [owner stop:@"fixture complete"];
        NSDictionary *retained=owner.snapshot[@"lastRun"];
        // A later manual stop/read on the shared puzzle driver must not alter
        // this run's retained failure/progress, nor seed a new lobby attempt.
        [puzzle queueStop:@"later manual action"];
        Check([owner.snapshot[@"lastRun"] isEqual:retained],"4P progress survives later activity on the shared puzzle driver");
        s={}; s.valid=s.stable=s.interactive=s.inputQuiet=true; s.page=PHFourOverview;
        s.menu=s.requestedMenu=267; s.variant=23; s.phase=18; s.category=11;
        s.globalOverlay=s.request=-1; s.input=board.inputManager;
        [owner start:Frame() time:now+.02]; [owner stop:@"new draft stopped"];
        Check(![owner.snapshot[@"boardProgress"] count] && ![owner.snapshot[@"skillRecovery"] count],
            "a new run stopped before board submission cannot inherit old board or skill diagnostics");
    }
}
