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
static void FourHandoffSessionTests() {
    for (unsigned fault=0;fault<3;++fault) {
        auto e=[SmartOnceTestEngine new]; SmartMultiplayerBoard(e,4);
        const auto board=e->live;
        auto puzzle=[[PHOrbSession alloc] initWithEngine:e]; [puzzle configureSettings:CommonTurnSettings()];
        auto menu=[FourHandoffMenuEngine new]; auto &s=menu->live;
        s.valid=s.stable=s.interactive=s.inputQuiet=true; s.page=PHFourOverview;
        s.menu=s.requestedMenu=267; s.variant=23; s.phase=18; s.category=11;
        s.globalOverlay=s.request=-1; s.dungeon=board.identity.dungeon; s.floor=1; s.input=board.inputManager;
        auto owner=[[PHFourSession alloc] initWithEngine:menu battle:puzzle];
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
        const auto ready=e->live;
        s.page=PHFourBattle; FourHandoffTick(owner,puzzle,e);
        Check([owner.snapshot[@"submittedBoard"] boolValue] && !e->stages,"outer owner accepts a board without claiming a gesture");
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
