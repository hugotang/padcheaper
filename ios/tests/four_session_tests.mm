#import "PHFourSession.h"
#include "PHFourPolicy.h"
#include "PHOrbSessionState.h"
#include <cstdio>

static unsigned failures;
static void Check(bool ok,const char *why) { if (!ok) { ++failures; std::fprintf(stderr,"FAIL: %s\n",why); } }
#include "orb_four_recovery_policy_tests.inc"
#include "four_recorded_draft_tests.inc"
@interface FourEngine : NSObject <PHFourEngine> {
@public
    PHFourState live;
    PHFourAction action;
    NSUInteger sends,pick;
    bool staged,pending,failRead,failRestore;
}
@end
@implementation FourEngine
- (BOOL)read:(PHFourState *)state frame:(PHBattleFrame)frame reason:(NSString **)reason { *state=live; state->frame=frame; return !failRead; }
- (BOOL)perform:(PHFourAction)a candidate:(NSUInteger)i expected:(const PHFourState *)state reason:(NSString **)reason {
    ++sends; action=a; pick=i; staged=pending=true; return YES;
}
- (BOOL)continueInput:(PHBattleFrame)frame reason:(NSString **)reason { pending=false; staged=true; return YES; }
- (BOOL)finishInput:(NSString **)reason { if (staged && failRestore) return NO; staged=false; return YES; }
- (BOOL)inputStaged { return staged; }
- (BOOL)inputPending { return pending; }
- (void)cancelInput { pending=false; }
@end
@interface FourBattle : NSObject <PHFourBattleDriver> {
@public
    PHOrbSnapshot live;
    NSUInteger starts,stops,completed;
    bool busy,fault,roster,failRead,startWait,preparing,unsafeRevival;
    NSInteger preparation;
    NSUInteger prepares;
    NSString *phase;
    NSDictionary *skillTrace;
    NSArray *boardEvents;
}
@end
@implementation FourBattle
- (BOOL)stageBusy { return busy; }
- (BOOL)stageInputFault { return fault; }
- (BOOL)readFourBattle:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason { *state=live; return !failRead; }
- (BOOL)fourRosterMatches:(const PHFourState *)draft battle:(const PHOrbSnapshot *)state { return roster; }
- (BOOL)startFourBoard:(const PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason { if (startWait) return NO; ++starts; busy=true; phase=@"solving"; return YES; }
- (BOOL)fourStartCanWait { return startWait; }
- (BOOL)fourPreparingBoard { return preparing; }
- (BOOL)suspendFourForRevival:(const PHOrbSnapshot *)state {
    if (unsafeRevival || preparing || fault) return NO;
    [self queueStop:@"fixture native revival"]; return YES;
}
- (NSInteger)prepareFourBoard:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    ++prepares; preparing=preparation==1; if (!preparation) *state=live; return preparation;
}
- (NSDictionary *)snapshot {
    return @{@"phase":phase ?: @"idle",@"completed":@(completed),@"message":@"fixture stop",@"fourSkillRecovery":skillTrace ?: @{},
        @"fourBoardProgress":@{@"events":boardEvents ?: @[]}};
}
- (void)queueStop:(NSString *)reason { ++stops; busy=false; phase=@"stopped"; }
@end
static PHBattleFrame Frame() { PHBattleFrame f{}; f.header=100; f.player=42; f.epoch=7; f.ready=f.enabled=true; return f; }
static PHFourState Menu() {
    PHFourState s{}; s.frame=Frame(); s.valid=s.stable=s.interactive=s.inputQuiet=true;
    s.page=PHFourLobby; s.menu=s.requestedMenu=260; s.phase=18;
    s.globalOverlay=s.request=-1;
    // The recorded lobby retains category5 until native action9627 sets 11.
    s.category=5; s.variant=16; s.dungeon=777; s.floor=1; s.input=20; return s;
}
static void Overview(PHFourState &s) {
    s.page=PHFourOverview; s.menu=s.requestedMenu=267; s.variant=23; s.phase=18;
    s.category=11;
    s.stable=s.interactive=true;
}
static PHOrbSnapshot Board() {
    PHOrbSnapshot s{}; s.valid=s.present=s.settled=s.ordinary=true;
    s.identity.header=100; s.identity.player=42; s.identity.epoch=7; s.identity.impl=500;
    s.identity.dungeon=777; s.identity.floor=3; s.identity.entryMode=11; s.identity.multiplayer=1;
    s.inputManager=20; s.phase=2; s.fps=60; s.remainingFrames=600;
    s.board.width=6; s.board.height=5; s.board.minErase=s.board.minMatch=3;
    s.multiplayer.kind=PHOrbMultiplayerFour; s.multiplayer.known=s.multiplayer.clockKnown=true;
    s.multiplayer.teamCount=4; s.multiplayer.localSeat=s.multiplayer.viewTeam=1;
    s.multiplayer.countdownReady=1; s.multiplayer.clockStart=700; s.multiplayer.clockFlags=4;
    s.multiplayer.localStatus=3; s.multiplayer.networkFlags=1; s.multiplayer.connectionState=2; s.multiplayer.remainingSeconds=90;
    s.input.valid=true;
    s.leadersValid=false; // Roster capability is supplied by this fake driver.
    s.fourWaitReady=s.fourRevivalKnown=true; s.fourRevivalSerial=4;
    s.automation.valid=s.automation.statusKnown=true;
    return s;
}
static void Tick(PHFourSession *s,FourEngine *e,double time) {
    [s finishNativeFrame]; [s beforeFrame:Frame() time:time]; [s finishNativeFrame];
    (void)e;
}
static void Queue(PHFourSession *s,FourEngine *e) {
    [s start:Frame() time:1]; Tick(s,e,2); Tick(s,e,2.01);
    Overview(e->live); Tick(s,e,3); Tick(s,e,3.01);
    e->live.page=PHFourQueueConfirm; Tick(s,e,4); Tick(s,e,4.01);
    e->live.page=PHFourMatching; e->live.phase=59; e->live.interactive=false; Tick(s,e,5);
}
static void DraftPage(PHFourState &s,uint32_t menu=261) {
    s.page=PHFourDraft; s.data=90; s.seat=1; s.leader=9014198;
    s.menu=s.requestedMenu=menu; s.phase=18; s.interactive=s.stable=true;
    s.floor=3; s.matchDungeon=777; s.matchSeed=123; s.floorList=80;
    s.draftSourceKnown=s.eventSourceKnown=s.hostKnown=true; s.hostFlags=menu==261 ? 3 : 1;
    s.modal=0; s.modalKind=0; s.modalOwned=s.blocked=false; s.wait=PHFourWaitNone;
    s.draftPhase=7; s.timerActive=true; s.durationLowerBound=20; s.clock=100; s.canRefresh=true;
    s.preference.known=true; s.preference.combo=8;
    s.leaderCard.colors=1; s.leaderCard.known=true;
    for (unsigned i=0;i<5;++i) {
        auto &c=s.candidates[i]; c.id=9000100+i; c.colors=1u<<i; c.selectable=c.known=true; c.awakenings[0]=43;
    }
}
static void IntroPage(PHFourState &s,uint16_t phase=0,uint32_t modal=25,uint32_t menu=261) {
    DraftPage(s,menu); s.page=PHFourMatching; s.draftPhase=phase; s.hostFlags&=~1u;
    s.floor=1; s.leader=0; s.leaderCard={};
    s.interactive=s.draftSourceKnown=s.timerActive=false;
    for (auto &c:s.candidates) c={};
    s.modalKind=modal; s.modal=modal ? 50 : 0; s.modalOwned=s.blocked=modal!=0;
    s.wait=PHFourPassiveWait(s);
}
static void Draft(PHFourSession *s,FourEngine *e,uint32_t menu=261) {
    Queue(s,e); DraftPage(e->live,menu);
    Tick(s,e,6);
}
static void RefreshOffer(PHFourState &live) {
    ++live.offerIndex; ++live.clock; live.canRefresh=live.offerIndex<2;
    for (unsigned i=0;i<5;++i) {
        auto &c=live.candidates[i]; c.id=9000100+10*live.offerIndex+i; c.selectable=c.known=true;
        // Keep offer 2's remainder below the early-finish threshold so the
        // standard Picks() fixture continues to exercise both native refreshes.
        c.awakenings[0]=live.offerIndex==1 && i>0 ? 27 : 43;
    }
}
static void Picks(PHFourSession *s,FourEngine *e,bool retireOnLast=false) {
    double time=6.01;
    for (unsigned action=0;action<6 && s.active;++action) {
        Tick(s,e,time); time+=.1;
        if (e->action==PHFourRefresh) RefreshOffer(e->live);
        else {
            const unsigned i=PHFourSelected(e->live);
            e->live.selected[i]=e->live.candidates[e->pick].id;
            e->live.held[i]=e->live.candidates[e->pick];
            e->live.candidates[e->pick].selectable=false;
            if (retireOnLast && i==3) {
                e->live.page=PHFourWaiting; e->live.draftPhase=8;
                e->live.interactive=e->live.timerActive=e->live.canRefresh=false; e->live.clock=0;
                for (auto &c:e->live.candidates) c={};
            }
        }
        Tick(s,e,time); time+=.1;
    }
}
#include "four_revival_session_tests.inc"
static void FourFinalClockTests() {
    for (unsigned fps:{15u,30u,60u,90u,120u}) {
        auto s=Board(); s.fps=fps;
        s.multiplayer.remainingSeconds=PHOrbTiming::MinimumMatchSeconds(s);
        Check(PHOrbTiming::MultiplayerSearchRoom(s,true)==PHOrbTiming::MinimumSearchSeconds,
            "the match owner and puzzle driver agree at the frame-quantized search boundary");
    }
    // b5c28b53f75e, run 2. The shared puzzle driver had already completed
    // eight boards before this match. Its 21st release was this match's 13th.
    auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu(); b->roster=true;
    auto owner=[[PHFourSession alloc] initWithEngine:e battle:b]; Draft(owner,e); Picks(owner,e);
    e->live.page=PHFourBattle; b->live=Board(); b->live.fps=30; b->completed=8;
    double time=12; Tick(owner,e,time);
    for (unsigned board=1;board<=13;++board) {
        ++b->completed; b->busy=false; b->phase=@"complete"; b->live.phase=3;
        Tick(owner,e,++time);
        b->live.phase=2;
        if (board==13) {
            b->live.multiplayer.clockFlags=5; b->live.multiplayer.networkFlags=3;
            b->live.multiplayer.remainingSeconds=.569549560546875;
        }
        Tick(owner,e,++time);
    }
    NSDictionary *waiting=owner.snapshot;
    Check(owner.active && [waiting[@"phase"] isEqual:@"awaitResults"] && [waiting[@"boards"] isEqual:@13] &&
        [waiting[@"boardHistory"] count]==13 && [waiting[@"boardHistory"][12][@"releaseConfirmed"] boolValue] &&
        [waiting[@"releasedCompleted"] isEqual:@21] && ![waiting[@"submittedBoard"] boolValue] &&
        ![waiting[@"matchMismatch"] count] && b->prepares==13 && b->starts==13,
        "the final short clock archives all releases without preparing a fourteenth board");
    b->live.multiplayer.remainingSeconds=0; b->live.multiplayer.clockKnown=false; b->live.multiplayer.clockStart=0;
    Tick(owner,e,++time);
    Check(owner.active && b->starts==13,"a retired clock alone is not a result receipt");
    b->live.phase=67; Tick(owner,e,++time);
    NSDictionary *run=owner.snapshot[@"lastRun"];
    Check(!owner.active && [run[@"phase"] isEqual:@"complete"] && [run[@"boardHistory"] count]==13 &&
        [run[@"resultWait"][@"afterBoards"] isEqual:@13] && [run[@"resultWait"][@"remainingSeconds"] isEqual:@(.569549560546875)] &&
        [run[@"resultWait"][@"minimumSeconds"] doubleValue]>.86 && b->starts==13 && e->sends==9,
        "the same native results close the match and retain the clock that prevented another gesture");

    for (unsigned fault=0;fault<6;++fault) {
        e=[FourEngine new]; b=[FourBattle new]; e->live=Menu(); b->roster=fault!=5;
        owner=[[PHFourSession alloc] initWithEngine:e battle:b]; Draft(owner,e); Picks(owner,e);
        e->live.page=PHFourBattle; b->live=Board(); b->live.multiplayer.remainingSeconds=.85;
        Tick(owner,e,12);
        if (fault==5) {
            Check(!owner.active && ![owner.snapshot[@"resultWait"] count],"a short clock cannot conceal a wrong roster");
            continue;
        }
        Check(owner.active && [owner.snapshot[@"phase"] isEqual:@"awaitResults"],
            "the 50 ms minimum search must also fit after arming, a step and release");
        b->live.multiplayer.remainingSeconds=5; Tick(owner,e,13);
        if (fault==0) ++b->live.multiplayer.clockStart;
        if (fault==1) ++b->live.inputManager;
        if (fault==2) b->live.input.rawActiveMask=1;
        if (fault==3) [owner stop:@"manual stop"];
        Tick(owner,e,fault==4 ? 58 : 14);
        Check(!owner.active && [owner.snapshot[@"phase"] isEqual:@"stopped"] && !b->starts && !b->prepares && e->sends==9,
            "clock changes, input, manual stop or timeout end a passive wait without rearming");
    }
}
static void FourSkillStopTests() {
    for (unsigned completed:{20u,21u,22u}) {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu(); b->roster=true;
        auto owner=[[PHFourSession alloc] initWithEngine:e battle:b]; Draft(owner,e); Picks(owner,e);
        e->live.page=PHFourBattle; b->live=Board(); b->completed=20;
        b->skillTrace=@{@"attemptID":@3,@"status":@"confirmed",@"receipt":@YES,@"boardReread":@YES,
            @"nativeAttempt":@{@"nativeCanUseCalled":@YES,@"nativeStartCalled":@YES}};
        Tick(owner,e,12);
        // The native frame completes after the owner's poll. Stop arrives
        // before the owner can observe the next scene or count the release.
        b->completed=completed; b->busy=false; b->phase=@"complete";
        b->boardEvents=@[@{@"event":@"released",@"seconds":@1.5,@"nativePhase":@3}];
        [owner stop:@"manual stop between frames"];
        [owner stop:@"repeated stop"];
        NSDictionary *run=owner.snapshot[@"lastRun"],*row=[run[@"skillHistory"] firstObject];
        Check([run[@"boards"] unsignedIntValue]==unsigned(completed==21) && [run[@"releaseConfirmed"] boolValue]==(completed==21) &&
            [row[@"submitted"] boolValue] && [row[@"releaseConfirmed"] boolValue]==(completed==21) &&
            [[row[@"boardEvents"] lastObject][@"event"] isEqual:@"released"],
            "an immediate stop consumes only a single acknowledged completion even with a retained release event");
    }
}
static void FourSkillHistoryTests() {
    FourSkillStopTests();
    for (unsigned scenario=0;scenario<5;++scenario) {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu(); b->roster=true;
        auto owner=[[PHFourSession alloc] initWithEngine:e battle:b]; Draft(owner,e); Picks(owner,e);
        e->live.page=PHFourBattle; b->live=Board(); b->live.wave=3; b->completed=20;
        NSDictionary *wait=@{@"seconds":@3.05,@"dueMask":@1,@"sawPhase8":@YES,@"sawFinishing":@YES,
            @"boardChanged":@YES,@"hpChanged":@NO};
        NSDictionary *clear=@{@"enemyTimingKnown":@YES,@"enemyDueMask":@0,@"enemyFinishing":@NO};
        NSMutableDictionary *trace=[@{@"attemptID":@7,@"slot":@2,@"skill":@46319,@"purpose":@"leader-conversion",@"enemyWait":wait,@"status":@"started",
            @"projectedTier":@2,@"benefitTier":@2,
            @"nativeAttempt":@{@"nativeCanUseCalled":@YES,@"nativeCanUseResult":@YES,@"nativeStartCalled":@YES,@"reasonCode":@"started",
                @"expected":clear,@"before":clear,@"afterCanUse":clear}} mutableCopy];
        if (scenario==3) {
            trace[@"skill"]=@43740; trace[@"purpose"]=@"hp-recovery"; trace[@"hpKnown"]=@YES; trace[@"hpBefore"]=@49;
            trace[@"maximumHP"]=@10000; trace[@"projectedHPGain"]=@2000; trace[@"healingBenefit"]=@2000; trace[@"benefitTier"]=@0;
            trace[@"inventoryBefore"]=@{@"hearts":@6}; trace[@"projectedInventory"]=@{@"hearts":@0}; trace[@"wouldLoseHearts"]=@YES;
        } else if (scenario==0) {
            trace[@"role"]=@"extra"; trace[@"slot"]=@6; trace[@"skill"]=@45539;
            trace[@"catalog"]=@10000000; trace[@"extraRecord"]=@10000041;
        }
        b->skillTrace=[trace copy]; b->preparation=1; Tick(owner,e,12); Tick(owner,e,12.1);
        NSDictionary *pending=[owner.snapshot[@"skillHistory"] firstObject];
        trace[@"receipt"]=@YES; b->skillTrace=[trace copy]; Tick(owner,e,12.2); Tick(owner,e,12.3);
        Check([owner.snapshot[@"skillHistory"] count]==1 && [owner.snapshot[@"nativeSkillAttempts"] intValue]==1 &&
            [owner.snapshot[@"confirmedSkills"] intValue]==1 && ![pending[@"receipt"] boolValue] && ![pending[@"submitted"] boolValue],
            "polling one attempt preserves the initial snapshot and counts eligibility and receipt once");
        if (scenario==0) {
            [owner stop:@"manual stop before reread"];
            NSDictionary *row=[owner.snapshot[@"lastRun"][@"skillHistory"] firstObject];
            Check([row[@"role"] isEqual:@"extra"] && [row[@"slot"] isEqual:@6] && [row[@"skill"] isEqual:@45539] &&
                [row[@"extraRecord"] isEqual:@10000041] && [row[@"catalog"] isEqual:@10000000] &&
                [row[@"receipt"] boolValue] && ![row[@"boardReread"] boolValue] && ![row[@"submitted"] boolValue] &&
                ![row[@"releaseConfirmed"] boolValue] && ![row[@"boardEvents"] count],
                "stop during skill animation retains the receipt without attributing a board or release");
            continue;
        }
        trace[@"boardReread"]=@YES; trace[@"confirmedComboBonus"]=@0;
        if (scenario==3) {
            trace[@"status"]=@"healing-unconfirmed"; trace[@"hpAfter"]=@49; trace[@"actualHPGain"]=@0;
            trace[@"actualInventory"]=@{@"hearts":@1};
            b->skillTrace=[trace copy]; b->preparation=-1; Tick(owner,e,12.4);
            NSDictionary *row=[owner.snapshot[@"lastRun"][@"skillHistory"] firstObject];
            Check(!owner.active && [pending[@"status"] isEqual:@"started"] && [row[@"status"] isEqual:@"healing-unconfirmed"] &&
                [row[@"receipt"] boolValue] && [row[@"boardReread"] boolValue] && ![row[@"submitted"] boolValue] &&
                [row[@"projectedTier"] isEqual:@2] && [row[@"benefitTier"] isEqual:@0] &&
                [row[@"inventoryBefore"][@"hearts"] isEqual:@6] && [row[@"projectedInventory"][@"hearts"] isEqual:@0] &&
                [row[@"wouldLoseHearts"] isEqual:@YES] && [row[@"actualInventory"][@"hearts"] isEqual:@1] && !pending[@"actualInventory"] &&
                [row[@"hpKnown"] boolValue] && [row[@"hpBefore"] isEqual:@49] && [row[@"hpAfter"] isEqual:@49] && [row[@"actualHPGain"] isEqual:@0] &&
                [row[@"projectedHPGain"] isEqual:@2000] && [row[@"healingBenefit"] isEqual:@2000] && [row[@"maximumHP"] isEqual:@10000],
                "a receipt with no observed HP increase retains its own readback status and never claims healing");
            continue;
        }
        trace[@"status"]=@"confirmed"; b->skillTrace=[trace copy]; b->preparation=0;
        b->startWait=true; Tick(owner,e,12.4); b->startWait=false; Tick(owner,e,12.5);
        b->boardEvents=@[@{@"event":@"submitted",@"nativePhase":@2,@"seconds":@0},
            @{@"event":@"waiting-before-input",@"nativePhase":@8,@"seconds":@0.02,@"reason":@"verbose"}];
        if (scenario==1) {
            [owner stop:@"manual stop after submission"];
            NSDictionary *row=[owner.snapshot[@"lastRun"][@"skillHistory"] firstObject];
            Check([row[@"submitted"] boolValue] && ![row[@"releaseConfirmed"] boolValue] &&
                [[row[@"boardEvents"] lastObject][@"event"] isEqual:@"waiting-before-input"],
                "a stopped submission preserves its final wait events without claiming a release");
            continue;
        }
        if (scenario==4) {
            b->live.phase=33; b->live.multiplayer.clockFlags=21; b->live.multiplayer.remainingSeconds=47.84;
            Tick(owner,e,13);
            NSDictionary *run=owner.snapshot,*row=[run[@"skillHistory"] firstObject],*board=[run[@"boardHistory"] firstObject];
            Check([run[@"revivalWaiting"] boolValue] && ![run[@"boards"] intValue] && [board[@"board"] isEqual:@1] &&
                [board[@"board"] isEqual:row[@"board"]] && [board[@"wave"] isEqual:row[@"wave"]] &&
                [board[@"revivalSerial"] isEqual:@4] && [board[@"revivalSerial"] isEqual:row[@"revivalSerial"]] &&
                ![board[@"releaseConfirmed"] boolValue] && ![row[@"releaseConfirmed"] boolValue],
                "defeat before first input archives board one and its skill under the same pre-revival serial");
            [owner stop:@"fixture stopped during revival"];
            continue;
        }
        double time=13;
        for (unsigned board=1;board<=34;++board) {
            if (board>1) {
                const bool blocked=board==34;
                NSDictionary *native=blocked ? @{@"reasonCode":@"code-mismatch",@"nativeCanUseCalled":@NO} :
                    @{@"reasonCode":@"native-can-use-false",@"nativeCanUseCalled":@YES,@"nativeCanUseResult":@NO};
                b->skillTrace=@{@"attemptID":@(6+board),@"slot":@3,@"skill":@43740,@"purpose":@"hp-recovery",@"nativeAttempt":native};
                b->live.phase=2; Tick(owner,e,time++);
                b->boardEvents=@[];
            }
            ++b->completed; b->busy=false; b->phase=@"complete"; b->live.phase=board==34 ? 28 : 3;
            Tick(owner,e,time++);
        }
        NSDictionary *run=owner.snapshot[@"lastRun"]; NSArray *history=run[@"skillHistory"];
        NSArray *boards=run[@"boardHistory"];
        Check(!owner.active && [run[@"phase"] isEqual:@"complete"] && history.count==32 && [run[@"skillHistoryDropped"] intValue]==2 &&
            [run[@"nativeSkillAttempts"] intValue]==33 && [run[@"confirmedSkills"] intValue]==1 &&
            boards.count==16 && [boards.firstObject[@"board"] intValue]==19 &&
            [boards.lastObject[@"board"] intValue]==34 && [boards.lastObject[@"releaseConfirmed"] boolValue],
            "retain the first attempt and last 31 independently of the sixteen detailed boards including the winning final board");
        if (history.count!=32) continue;
        NSDictionary *first=history.firstObject,*last=history.lastObject;
        NSDictionary *sample=@{@"known":@YES,@"dueMask":@0,@"finishing":@NO};
        Check([first[@"enemyTiming"] isEqual:@{@"expected":sample,@"before":sample,@"afterCanUse":sample}] &&
            !last[@"enemyTiming"] && !last[@"projectedTier"] && !last[@"benefitTier"],
            "enemy checks outlive board eviction and a skipped native call inherits no timing or tiers");
        Check([first[@"attemptID"] intValue]==7 && [first[@"seconds"] doubleValue]==11 && [first[@"wave"] intValue]==3 &&
            [first[@"board"] intValue]==1 && [first[@"skill"] intValue]==46319 && [first[@"slot"] intValue]==2 &&
            [first[@"status"] isEqual:@"confirmed"] && [first[@"confirmedComboBonus"] isEqual:@0] && [first[@"revivalSerial"] isEqual:@4] &&
            [first[@"purpose"] isEqual:@"leader-conversion"] && [first[@"enemyWait"] isEqual:wait] && [first[@"receipt"] boolValue] &&
            [first[@"nativeCanUseCalled"] boolValue] && [first[@"nativeCanUseResult"] boolValue] && [first[@"nativeStartCalled"] boolValue] &&
            [first[@"boardReread"] boolValue] && [first[@"submitted"] boolValue] && [first[@"releaseConfirmed"] boolValue] &&
            [first[@"boardEvents"] count]==2 && [first[@"boardEvents"][1] count]==3 && [first[@"boardEvents"][1][@"nativePhase"] intValue]==8 &&
            [first[@"boardEvents"][1][@"seconds"] doubleValue]==.02,
            "the first skill retains its original clock, pre-skill wait and compact post-submission phase sequence");
        Check([history[1][@"board"] intValue]==4 && [history[1][@"nativeCanUseResult"] isEqual:@NO] &&
            [history[1][@"reasonCode"] isEqual:@"native-can-use-false"] && ![history[1][@"nativeStartCalled"] boolValue] &&
            [last[@"board"] intValue]==34 && [last[@"reasonCode"] isEqual:@"code-mismatch"] && last[@"nativeCanUseResult"]==NSNull.null &&
            ![last[@"receipt"] boolValue] && [last[@"releaseConfirmed"] boolValue] && [NSJSONSerialization isValidJSONObject:run],
            "native refusal, skipped eligibility and a final release on the results frame remain distinct");
        e->live=Menu(); Draft(owner,e); Picks(owner,e); e->live.page=PHFourBattle; b->live=Board(); Tick(owner,e,12);
        Check(owner.active && [owner.snapshot[@"runID"] intValue]==2 && ![owner.snapshot[@"skillHistory"] count] &&
            ![owner.snapshot[@"skillHistoryDropped"] intValue] && ![owner.snapshot[@"nativeSkillAttempts"] intValue] &&
            [owner.snapshot[@"lastRun"][@"skillHistory"] isEqual:history],
            "a new run ignores the previous driver's retained attempt and preserves its separate immutable receipt");
        [owner stop:@"fixture complete"];
    }
}
int main() { @autoreleasepool {
    FourFinalClockTests();
    FourSkillHistoryTests();
    FourRevivalSessionTests();
    FourRecordedDraftTests();
    FourRecoveryPolicyTests();
    for (uint32_t modal:{39u,40u}) for (unsigned fault=0;fault<5;++fault) {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu(); b->roster=true;
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b]; Draft(s,e); Picks(s,e);
        e->live.implFlags|=0x800; e->live.canRefresh=false; e->live.canFinishDraft=true;
        Tick(s,e,11); Tick(s,e,11.01);
        Check(e->sends==10 && e->action==PHFourFinishDraft,"full roster sends native OK exactly once");
        if (fault==3) {
            Tick(s,e,20); Check(!s.active && e->sends==10,"missing OK receipt stops without resending"); continue;
        }
        e->live.canFinishDraft=false; e->live.canAcceptDraft=true;
        e->live.modal=50; e->live.modalOwned=true; e->live.modalKind=modal; e->live.hostFlags&=~1u;
        if (fault==1) { e->live.modalKind=19; e->live.blocked=true; }
        if (fault==2) ++e->live.selected[0];
        if (fault==4) e->live.inputQuiet=false;
        Tick(s,e,12);
        if (fault) { Check(!s.active && e->sends==10,"foreign dialog, roster change or manual input revokes OK"); continue; }
        Check(e->sends==11 && e->action==PHFourAcceptDraft && PHFourButtonID(e->action,e->live)==(modal==39 ? 9721 : 9722),
            "owned confirmation uses the correct native button with host input flag cleared");
        Tick(s,e,12.01); e->live.modal=e->live.modalKind=0; e->live.modalOwned=false;
        e->live.canAcceptDraft=false; e->live.draftStep=1;
        Tick(s,e,13); Check(s.active && e->sends==11,"confirmation waits through native step1 without another tap");
        e->live.page=PHFourWaiting; e->live.draftPhase=8; Tick(s,e,13.1);
        e->live.draftPhase=9; e->live.canStart=true; e->live.hostFlags|=1u; Tick(s,e,14);
        Check(s.active && e->sends==12 && e->action==PHFourStart,"host starts only after confirmed draft completion");
    }
    for (unsigned wait=0;wait<3;++wait) {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu(); b->roster=true;
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b]; Draft(s,e); Picks(s,e,true);
        e->live.page=PHFourBattle; b->live=Board();
        if (wait==0) b->live.automation.valid=false;
        if (wait==1) b->startWait=true;
        if (wait==2) b->preparation=1;
        Tick(s,e,54); Tick(s,e,55);
        Check(s.active && !b->starts,"unstable team, paired window or pending conversion emits no puzzle");
        b->live.automation.valid=true; b->startWait=false; b->preparation=0; Tick(s,e,56);
        Check(s.active && b->starts==1,"stable preparation hands exactly one actual board to the puzzle driver");
        Check(s.snapshot[@"battleObservation"]!=nil,"run retains its independent battle handoff observation");
    }
    for (uint32_t menu:{261u,262u}) {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu();
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b]; Queue(s,e);
        e->live.page=PHFourTransition; e->live.phase=17; e->live.requestedMenu=menu; e->live.stable=false;
        Tick(s,e,5.5);
        Check(s.active && e->sends==3,"recorded menu267 to menu262 transition does not touch or stop");
        IntroPage(e->live,0,25,menu); e->live.matchSeed=122; e->live.floorList=79; Tick(s,e,6);
        Check(s.active && e->sends==3 && !b->starts,"known blocked wait modal preserves confirmed queue without input");
        Tick(s,e,40);
        IntroPage(e->live,3,0,menu); e->live.floor=3; Tick(s,e,50);
        Check(s.active && e->sends==3 && [s.snapshot[@"message"] containsString:@"動畫"],
            "native start can replace the provisional seed/list and choose the floor before leader binding");
        IntroPage(e->live,6,0,menu); Tick(s,e,55);
        DraftPage(e->live,menu); Tick(s,e,60);
        Check(s.active && e->sends==4 && e->action==PHFourPick,"settled verified draft resumes selection exactly once");
        NSArray<NSDictionary *> *history=s.snapshot[@"nativeHistory"];
        NSDictionary *first=history.lastObject[@"page"];
        Check([s.snapshot[@"schema"] intValue]==17 && first[@"draftPhase"]!=nil && first[@"globalOverlay"]!=nil,
            "bounded transition history includes modal and phase diagnostics");
    }
    {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu(); Overview(e->live);
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b];
        [s start:Frame() time:1]; Tick(s,e,2); Tick(s,e,2.01);
        e->live.page=PHFourQueueConfirm; Tick(s,e,3); Tick(s,e,3.01);
        IntroPage(e->live,3,0); e->live.floor=3; Tick(s,e,15);
        Check(s.active && e->sends==2 && ![s.snapshot[@"awaitingReceipt"] boolValue],
            "first observed host may already be in roulette after the native floor changed");
        for (unsigned i=0;i<30;++i) { e->live.draftStep=i%6; Tick(s,e,16+i); }
        Check([s.snapshot[@"nativeHistory"] count]==24,"diagnostic history is bounded");
        Tick(s,e,124);
        Check(!s.active && e->sends==2,"phase updates never renew confirmation-to-draft timeout or repeat confirmation");
    }
    for (uint32_t menu:{261u,262u}) for (unsigned failure=0;failure<14;++failure) {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu();
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b]; Queue(s,e);
        IntroPage(e->live,3,0,menu); Tick(s,e,6);
        if (failure==0) { e->live.modalKind=19; e->live.modal=50; e->live.blocked=true; }
        if (failure==1) e->live.inputQuiet=false;
        if (failure==2) ++e->live.input;
        if (failure==3) ++e->live.seat;
        if (failure==4) ++e->live.matchSeed;
        if (failure==5) ++e->live.data;
        if (failure==6) ++e->live.serial;
        if (failure==7) { DraftPage(e->live,menu); ++e->live.floorList; }
        if (failure==8) e->live.selected[0]=9000101;
        if (failure==9) e->failRead=true;
        if (failure==10) e->live.draftPhase=0;
        if (failure==11) [s stop:@"manual stop"];
        if (failure==12) e->live.hostFlags^=2u;
        if (failure==13) { e->live.menu=e->live.requestedMenu=menu==261 ? 262 : 261; e->live.hostFlags^=2u; }
        e->live.wait=PHFourPassiveWait(e->live);
        Tick(s,e,7);
        Check(!s.active && e->sends==3 && !b->starts,
            "modal, takeover, input, seat, match, window, selection, read failure, regression or stop revokes waiting");
    }
    {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu();
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b]; Draft(s,e); Tick(s,e,6.01);
        IntroPage(e->live,3,0); Tick(s,e,7);
        Check(!s.active && e->sends==4,"a bound draft cannot return to an intro or abandon its pending pick");
    }
    {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu();
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b];
        [s start:Frame() time:1]; Tick(s,e,2); Tick(s,e,2.01);
        e->live.page=PHFourTransition; e->live.stable=false; e->live.requestedMenu=267;
        e->live.variant=23; e->live.category=11; e->live.phase=17;
        Tick(s,e,2.5); Check(s.active && e->sends==1,"native lobby16 to Auto Match23 transition is allowed without another touch");
        Overview(e->live); Tick(s,e,3);
        Check(s.active && e->sends==2 && e->action==PHFourFind,"Auto Match overview receives find after opening receipt");
        NSDictionary *receipt=[s.snapshot[@"receipts"] firstObject];
        Check([receipt[@"fromMenu"] intValue]==260 && [receipt[@"toMenu"] intValue]==267 &&
            [receipt[@"fromVariant"] intValue]==16 && [receipt[@"toVariant"] intValue]==23,
            "receipt exposes the verified native menu and variant transition");
    }
    for (uint32_t menu:{267u,261u,262u}) {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu();
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b]; Queue(s,e);
        if (menu!=267) DraftPage(e->live,menu);
        e->live.category=5;
        Tick(s,e,6);
        Check(!s.active && e->sends==3 && !b->starts,
            "the lobby's inherited category never authorizes an overview, queue or draft with category5");
    }
    {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu(); Overview(e->live);
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b];
        [s start:Frame() time:1]; Tick(s,e,2); Tick(s,e,2.01);
        e->live.page=PHFourQueueConfirm; Tick(s,e,3); Tick(s,e,3.01);
        e->live.page=PHFourTransition; e->live.stable=false; e->live.phase=26;
        Tick(s,e,15); Check(s.active && e->sends==2,"Auto Match confirmation network request can wait beyond eight seconds");
        Tick(s,e,124); Check(!s.active && e->sends==2,"network wait has a bounded timeout and never repeats confirmation");
    }
    {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu();
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b];
        [s start:Frame() time:1]; Tick(s,e,2); Tick(s,e,2.01);
        e->live.page=PHFourTransition; e->live.stable=false; e->live.phase=26;
        Tick(s,e,15); Check(!s.active && e->sends==1,"opening cannot borrow Room Match request86's long network wait");
    }
    {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu();
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b];
        [s start:Frame() time:1]; Tick(s,e,2); Tick(s,e,2.01);
        e->live.page=PHFourOther; e->live.menu=e->live.requestedMenu=266;
        Tick(s,e,3); Check(!s.active && e->sends==1,"Room Match destination stops immediately and sends no find");
        NSDictionary *diag=s.snapshot,*attempt=diag[@"lastAttempt"],*native=diag[@"nativePage"];
        Check([attempt[@"button"] intValue]==9627 && [attempt[@"accepted"] boolValue] &&
            [native[@"menu"] intValue]==266 && [native[@"variant"] intValue]==16,
            "stopped diagnostics preserve attempted button and observed wrong destination");
        e->live=Menu(); e->live.menu=e->live.requestedMenu=266; e->live.page=PHFourOverview;
        [s start:Frame() time:4];
        Check(!s.active && e->sends==1 && [s.snapshot[@"lastAttempt"] count]==0 &&
            [s.snapshot[@"lastRun"][@"lastAttempt"][@"button"] intValue]==9627,
            "Room Match refusal has its own diagnostics and preserves the last accepted run's attempted button");
    }
    for (uint32_t menu:{261u,262u}) {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu();
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b]; Draft(s,e,menu); Picks(s,e);
        e->live.readStage="draft-candidate"; e->live.readIndex=2; e->failRead=true;
        Tick(s,e,12);
        NSDictionary *last=s.snapshot[@"lastRun"];
        Check(!s.active && [last[@"runID"] intValue]==1 && [last[@"stoppedFrom"] isEqual:@"draft"] &&
            [last[@"selected"] count]==4 && [last[@"receipts"] count]==9 && [last[@"draftDecisions"] count]==6 &&
            [last[@"nativePage"][@"readStage"] isEqual:@"draft-candidate"] &&
            [last[@"nativePage"][@"readIndex"] intValue]==2 && !last[@"lastRun"],
            "stopped run archives the actual draft, both refreshes and native failure checkpoint without nesting");
        const NSUInteger sends=e->sends,stops=b->stops;
        e->failRead=false; e->live=Menu(); e->live.menu=e->live.requestedMenu=266;
        for (unsigned retry=0;retry<4;++retry) {
            [s start:Frame() time:13+retry]; Tick(s,e,13.1+retry);
            Check(!s.active && [s.snapshot[@"runID"] intValue]==0 && [s.snapshot[@"lastAttempt"] count]==0 &&
                [s.snapshot[@"nativePage"][@"menu"] intValue]==266 &&
                [s.snapshot[@"lastRun"] isEqualToDictionary:last] && e->sends==sends && b->stops==stops,
                "repeated rejected starts preserve the earlier stopped run and never resume gameplay");
        }
        [s stop:@"later manual stop"];
        Check([s.snapshot[@"lastRun"] isEqualToDictionary:last],"inactive stop cannot replace the archived failure");
        e->live=Menu(); [s start:Frame() time:20];
        Check(s.active && [s.snapshot[@"runID"] intValue]==2 && ![s.snapshot[@"selected"] count] &&
            ![s.snapshot[@"receipts"] count] && [s.snapshot[@"lastRun"] isEqualToDictionary:last] && e->sends==sends,
            "new explicit start gets fresh authority while retaining the previous result for diagnosis");
        Tick(s,e,21); [s stop:@"new run stopped while awaiting release"];
        NSDictionary *next=s.snapshot[@"lastRun"];
        Check([next[@"runID"] intValue]==2 && [next[@"stoppedFrom"] isEqual:@"lobby"] &&
            [next[@"stoppedAwaitingReceipt"] boolValue] && [next[@"stoppedInputPending"] boolValue] &&
            !next[@"lastRun"] && [last[@"selected"] count]==4,
            "next accepted run replaces one bounded archive and preserves stop context before canceling input");
        Check([NSJSONSerialization isValidJSONObject:s.snapshot],"current and archived diagnostics remain JSON serializable");
    }
    {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu();
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b];
        [s start:Frame() time:1]; Tick(s,e,2); Tick(s,e,2.01);
        e->failRead=true; e->live.menu=e->live.requestedMenu=267; e->live.variant=23;
        Tick(s,e,3);
        Check(!s.active && ![s.snapshot[@"nativeReadOK"] boolValue] &&
            [s.snapshot[@"nativePage"][@"menu"] intValue]==267,
            "partial native read failure is visible with its observed destination");
    }
    {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu();
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b]; Queue(s,e);
        IntroPage(e->live,6,0); Tick(s,e,92);
        DraftPage(e->live); e->live.draftStep=3; e->live.leader=9010744; e->live.leaderCard={};
        e->live.interactive=false; e->live.readStage="draft-leader"; e->live.readIndex=-1; e->failRead=true;
        Tick(s,e,92.81);
        NSDictionary *last=s.snapshot[@"lastRun"],*page=last[@"nativePage"];
        Check(!s.active && e->sends==3 && !b->starts && ![last[@"draftDecisions"] count] &&
            ![last[@"leader"] unsignedIntValue] && [page[@"leader"] unsignedIntValue]==9010744 &&
            [page[@"draftSourceKnown"] boolValue] && ![page[@"leaderKnown"] boolValue] &&
            [page[@"readStage"] isEqual:@"draft-leader"] && [page[@"draftStep"] intValue]==3,
            "first draft failure records partial native leader separately from the never-bound draft");
    }
    {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu();
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b];
        [s start:Frame() time:1]; Tick(s,e,2); Tick(s,e,2.01);
        e->live.page=PHFourTransition; e->live.stable=false; e->live.menu=e->live.requestedMenu=130; e->live.phase=26;
        Tick(s,e,15); Check(!s.active && e->sends==1,"foreign page cannot borrow the longer network wait");
    }
    for (uint32_t menu:{261u,262u}) {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu(); b->roster=true;
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b]; Draft(s,e,menu); Picks(s,e);
        Check(s.active && e->sends==9 && [s.snapshot[@"selected"] count]==4,"one queue, two refreshes and four acknowledged picks");
        e->live.page=PHFourWaiting; Tick(s,e,11); Check(e->sends==9,"waiting without native host eligibility sends no action");
        e->live.page=PHFourBattle; b->live=Board();
        Check(PHOrbCanPreview(&b->live),"fixture is a legal native local board"); Tick(s,e,12);
        Check(b->starts==1,"one board starts after roster binding");
        b->busy=false; b->phase=@"complete"; b->completed=1; Tick(s,e,13);
        b->live.board.types[0]=1; Tick(s,e,13.1);
        Check(b->starts==1,"different colours and release alone never rearm a board");
        b->live.phase=3; Tick(s,e,14); b->live.phase=2; Tick(s,e,15);
        Check(b->starts==2,"observed resolve and fresh local idle permit the next board");
        b->live.phase=67; b->live.multiplayer.clockKnown=false; Tick(s,e,16);
        Check(!s.active && [s.snapshot[@"phase"] isEqual:@"complete"] && e->sends==9,"results stop even after native clock retires");
        NSDictionary *completed=s.snapshot[@"lastRun"];
        e->live=Menu(); e->live.menu=e->live.requestedMenu=266;
        [s start:Frame() time:20];
        Check(!s.active && [completed[@"phase"] isEqual:@"complete"] &&
            [completed[@"boardHistory"] count]==2 && [completed[@"boardHistory"][1][@"board"] intValue]==2 &&
            [s.snapshot[@"lastRun"] isEqualToDictionary:completed] && e->sends==9,
            "rejected start preserves a completed run including its final board without queuing or rematching");
        e->live=Menu(); Tick(s,e,21); Check(e->sends==9,"results never rematch");
    }
    {
        // Offer 2 early-finish: two strong candidates on offer 2 fill slots 3
        // and 4 without a second refresh, then confirm OK -> modal -> battle.
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu(); b->roster=true;
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b]; Draft(s,e);
        double time=6.01;
        for (unsigned step=0;step<5 && s.active;++step) {
            Tick(s,e,time); time+=.1;
            if (e->action==PHFourRefresh) {
                RefreshOffer(e->live);
                for (unsigned i=0;i<5;++i) e->live.candidates[i].awakenings[0]=43;
            } else {
                const unsigned i=PHFourSelected(e->live);
                e->live.selected[i]=e->live.candidates[e->pick].id;
                e->live.held[i]=e->live.candidates[e->pick];
                e->live.candidates[e->pick].selectable=false;
            }
            Tick(s,e,time); time+=.1;
        }
        Check(s.active && e->live.offerIndex==1 && PHFourSelected(e->live)==4 && e->sends==8,
            "strong offer 2 candidates complete all four picks with one refresh");
        e->live.implFlags|=0x800; e->live.canRefresh=false; e->live.canFinishDraft=true;
        Tick(s,e,time); Tick(s,e,time+.01);
        Check(s.active && e->action==PHFourFinishDraft && e->sends==9,
            "offer 2 early-finish presses native draft OK without waiting for offer 3");
        e->live.canFinishDraft=false; e->live.modal=60; e->live.modalKind=39; e->live.modalOwned=true;
        e->live.interactive=false; e->live.canAcceptDraft=true;
        Tick(s,e,time+.1); Tick(s,e,time+.11);
        Check(s.active && e->action==PHFourAcceptDraft && e->sends==10,
            "offer 2 early-finish accepts the native confirmation modal");
        [s stop:@"early finish verified"];
    }
    for (unsigned failure=0;failure<6;++failure) {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu(); b->roster=true;
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b]; Draft(s,e);
        if (failure==0) { Tick(s,e,6.01); Tick(s,e,15); }
        if (failure==1) { Tick(s,e,6.01); e->live.selected[0]=123; Tick(s,e,15); }
        if (failure==2) {
            [s beforeFrame:Frame() time:6.01]; e->failRestore=true; [s finishNativeFrame];
            Check(e->staged,"failed restoration retains the actually published lease");
        }
        if (failure==3) { [s stop:@"manual"]; Tick(s,e,7); }
        if (failure==4) { e->live.inputQuiet=false; Tick(s,e,6.01); Tick(s,e,7); }
        if (failure==5) { auto f=Frame(); ++f.epoch; [s beforeFrame:f time:7]; }
        Check(!s.active,"missing receipt, unexpected selection, restore failure, stop, takeover and account change revoke flow");
        NSUInteger sent=e->sends; Tick(s,e,20); Check(e->sends==sent,"stopped flow never retries");
    }
    {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu(); b->roster=true;
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b]; Draft(s,e); Picks(s,e,true);
        Check(s.active && e->sends==9 && [s.snapshot[@"selected"] count]==4,
            "last exact pick receipt survives native retirement of candidates and draft timer");
        Tick(s,e,11); Check(s.active && e->sends==9,"retired waiting page never selects again");
        e->live.page=PHFourBattle; b->live=Board(); Tick(s,e,12);
        Check(b->starts==1,"confirmed waiting roster can enter the first board");
    }
    {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu();
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b]; Draft(s,e); Tick(s,e,6.01);
        e->live.selected[0]=e->live.candidates[e->pick].id;
        ++e->live.candidates[(e->pick+1)%5].id;
        Tick(s,e,7); Check(e->sends==4 && [s.snapshot[@"selected"] count]==0,
            "a changed offered set cannot acknowledge the pending pick or send another");
        Tick(s,e,15); Check(!s.active && e->sends==4,"changed draft set stops without a retry");
    }
    {
        PHFourState a=Menu(),b=a; a.seat=b.seat=1; a.data=b.data=90; a.leader=b.leader=7;
        a.menu=a.requestedMenu=b.menu=b.requestedMenu=261; a.hostFlags=b.hostFlags=3;
        a.draftSourceKnown=b.draftSourceKnown=true;
        a.page=b.page=PHFourDraft;
        b.selected[0]=10; Check(PHFourPickReceipt(a,b,10),"exact single pick accepted");
        b.candidates[4].id=99;
        Check(!PHFourPickReceipt(a,b,10) && !PHFourSamePage(a,b),"changed candidates revoke same-page and draft receipt identity");
        b.page=PHFourWaiting;
        Check(PHFourPickReceipt(a,b,10),"waiting retires candidates but preserves exact selection identity");
        b.selected[1]=11; Check(!PHFourPickReceipt(a,b,10),"timeout autofill cannot impersonate a pick");
        a=Menu(); a.offerIndex=2; a.leaderCard.colors=1; a.preference.known=true; a.preference.colors=31; a.preference.colorCount=5;
        for (unsigned i=0;i<5;++i) { a.candidates[i].id=i+1; a.candidates[i].known=a.candidates[i].selectable=true; a.candidates[i].colors=1u<<i; }
        Check(PHFourChoose(a)==1,"draft combination preserves scarce leader attack colors");
        a.selected[0]=999; Check(PHFourChoose(a)==-1,"unknown selected card prevents heuristic continuation");
        auto x=Board(),y=x; ++y.multiplayer.clockStart;
        Check(!PHFourNewBoard(x,y,true),"new match clock cannot inherit old intent");
        y=x; y.multiplayer.localSeat=2; Check(!PHFourNewBoard(x,y,true),"remote seat cannot inherit old intent");
        y=x; ++y.wave; ++y.multiplayer.turnSerial;
        Check(PHFourReleased(x,y),"same-match native floor advance can acknowledge an already staged release");
        y.dragged=123; Check(!PHFourReleased(x,y),"floor advance with a held token is never release acknowledgement");
        y.dragged=0; ++y.multiplayer.clockStart; Check(!PHFourReleased(x,y),"new match cannot acknowledge the old release");
    }
    for (uint32_t menu:{261u,262u}) for (unsigned failure=0;failure<11;++failure) {
        PHFourState queue=Menu(); Overview(queue);
        PHFourState draft=queue; draft.page=PHFourDraft; draft.menu=draft.requestedMenu=menu; draft.floor=3;
        draft.hostFlags=menu==261 ? 3 : 1;
        draft.draftSourceKnown=true; draft.matchDungeon=777; draft.floorList=80;
        Check(PHFourDraftFromQueue(queue,draft),"native event floor selection may differ from queued floor 1");
        if (failure==0) draft.draftSourceKnown=false;
        if (failure==1) draft.matchDungeon=778;
        if (failure==2) draft.roundIndex=1;
        if (failure==3) draft.input++;
        if (failure==4) draft.impl++;
        if (failure==5) draft.variant=18;
        if (failure==6) queue.variant=16;
        if (failure==7) queue.menu=queue.requestedMenu=266;
        if (failure==8) draft.variant=16;
        if (failure==9) draft.hostFlags^=2u;
        if (failure==10) draft.requestedMenu=menu==261 ? 262 : 261;
        Check(!PHFourDraftFromQueue(queue,draft),"unbound floor, other event/round/input/owner/variant cannot inherit the queue");
    }
    for (unsigned failure=0;failure<4;++failure) {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu(); b->roster=true;
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b]; Draft(s,e); Picks(s,e);
        e->live.page=PHFourBattle; b->live=Board();
        if (failure==0) b->live.moves=1;
        if (failure==1) b->roster=false;
        if (failure==2) b->live.identity.floor=1;
        if (failure==3) e->live.variant=18;
        Tick(s,e,12); Check(!s.active && !b->starts,"manual board, foreign roster/floor or non-Auto-Match battle stops before a gesture");
    }
    {
        PHFourState a=Menu(); DraftPage(a); a.preference.combo=8;
        for (auto &c:a.candidates) c.awakenings[0]=0;
        a.candidates[0].awakenings[0]=82; // Twelve-link does not follow an eight-Combo leader.
        a.candidates[1].awakenings[0]=107;
        Check(PHFourChoose(a)==1,"eight-Combo leader retains combo-plus before generic color coverage or link12");
        a.selected[0]=a.candidates[1].id; a.held[0]=a.candidates[1]; a.candidates[1].selectable=false;
        Check(PHFourChoose(a)==-2,"unfavorable first offer keeps a slot open and refreshes");
        auto b=a; RefreshOffer(b);
        Check(PHFourRefreshReceipt(a,b),"one next offer, new clock and unchanged HOLD acknowledge refresh");
        auto bad=b; bad.selected[0]=123;
        Check(!PHFourRefreshReceipt(a,bad),"manual unhold cannot acknowledge refresh");
        bad=b; bad.clock=a.clock;
        Check(!PHFourRefreshReceipt(a,bad),"candidate replacement without the next native clock is not a receipt");
        bad=b; bad.offerIndex=2;
        Check(!PHFourRefreshTransition(a,bad),"skipping an offer is never authorized");
        bad=b; ++bad.serial;
        Check(!PHFourRefreshTransition(a,bad),"new native window cannot inherit refresh");
        a=b; a.offerIndex=2;
        Check(PHFourChoose(a)>=0,"last offer can fill using a HOLD absent from its new five candidates");
        a.preference={}; a.preference.length=6; a.preference.lengthColors=1;
        auto c=a.candidates[0]; c.colors=2; c.awakenings[0]=23; c.skill={};
        Check(PHFourMemberFit(a,c,31).awakenings==0,"fire-link preference does not reward a water row");
        c.colors=1; c.awakenings[0]=82;
        Check(PHFourMemberFit(a,c,31).awakenings==0,"six-link preference does not imply a twelve-link awakening");
        a.preference={}; a.preference.colors=31; a.preference.colorCount=5;
        c.skill.known=true; c.skill.boardColors=7;
        Check(PHFourMemberFit(a,c,31).skill<0,"three-color board change conflicts with five-color leader");
        c.skill.known=false; c.skill.partial=true;
        Check(PHFourMemberFit(a,c,31).skill<0,"partially decoded conversion retains its known destructive cost");
        c.skill.boardColors=63;
        const double partial=PHFourMemberFit(a,c,31).skill; c.skill.known=true;
        Check(partial>0 && partial<PHFourMemberFit(a,c,31).skill,"partial positive skill metadata receives less confidence");
        c.skill={}; c.awakenings[0]=107;
        const double comboFit=PHFourMemberFit(a,c,31).awakenings; c.awakenings[0]=48;
        Check(comboFit>PHFourMemberFit(a,c,31).awakenings,
            "rainbow leader credits compatible Combo awakenings ahead of costly optional square geometry");
        a={}; a.preference.colors=31; a.preference.colorCount=4; a.leaderCard.known=true; a.leaderCard.colors=15;
        a.candidates[0].id=1; a.candidates[0].known=a.candidates[0].selectable=true; a.candidates[0].colors=16;
        Check(PHFourChoose(a)==0,"first offer retains a fifth attacking colour even after the four-colour minimum is covered");
    }
    for (bool host:{false,true}) {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu(); b->roster=true;
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b]; Draft(s,e,host ? 261 : 262); Picks(s,e,true);
        e->live.draftPhase=9; e->live.canStart=host; e->live.readyToStart=true;
        Tick(s,e,11);
        Check(e->sends==(host ? 10u : 9u),"only an eligible host sends Start");
        if (host) {
            Check(e->action==PHFourStart,"host uses Start, not refresh or member input");
            Tick(s,e,11.01); e->live.hostFlags|=4; e->live.canStart=false; Tick(s,e,11.1);
            Tick(s,e,11.2); Check(e->sends==10,"start receipt never re-arms Start");
        }
        // Device log: ~43 s from the final pick to the battle scene. Allow a
        // further countdown after scene entry without inheriting that delay.
        e->live.page=PHFourBattle; b->live=Board(); b->live.settled=false;
        Tick(s,e,54); Tick(s,e,60);
        Check(s.active && !b->starts,"lobby delay does not consume the first board window");
        b->live.settled=true; Tick(s,e,61);
        Check(s.active && b->starts==1,"first board starts once its actual native window opens");
    }
    for (bool readable:{false,true}) {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu(); b->roster=true;
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b]; Draft(s,e); Picks(s,e,true);
        e->live.page=PHFourBattle; b->live=Board(); b->live.settled=false; b->failRead=!readable;
        Tick(s,e,54); Tick(s,e,55);
        Check(s.active,"first battle wait is initially bounded from scene entry");
        Tick(s,e,readable ? 100 : 85);
        Check(!s.active && !b->starts,"repeated battle frames never extend the first-board deadline");
    }
    for (unsigned fault=0;fault<5;++fault) {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu();
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b]; Queue(s,e); DraftPage(e->live);
        e->live.preference={}; for (auto &c:e->live.candidates) c.awakenings[0]=0;
        Tick(s,e,6); Check(e->action==PHFourRefresh,"no useful first-offer member requests refresh");
        Tick(s,e,6.01);
        if (fault==0) { RefreshOffer(e->live); for (auto &c:e->live.candidates) c.awakenings[0]=0; }
        if (fault==1) { RefreshOffer(e->live); e->live.offerIndex=2; }
        if (fault==2) e->live.selected[0]=e->live.candidates[0].id;
        if (fault==3) e->live.inputQuiet=false;
        if (fault==4) [s stop:@"manual stop"];
        Tick(s,e,7);
        if (fault==0) Check(s.active && e->sends==5,"valid refresh advances exactly once");
        else Check(!s.active && e->sends==4,"foreign refresh, timeout fill, takeover and stop never repeat the action");
    }
    {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu();
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b]; Queue(s,e); DraftPage(e->live);
        e->live.preference={}; for (auto &c:e->live.candidates) c.awakenings[0]=0;
        Tick(s,e,6); Tick(s,e,6.01); Tick(s,e,15);
        Check(!s.active && e->sends==4,"missing refresh receipt stops at the original deadline with no retry");
    }
    for (bool transition:{false,true}) {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu(); b->roster=true;
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b]; Draft(s,e); Picks(s,e,true);
        e->live.draftPhase=9; e->live.canStart=true; Tick(s,e,11); Tick(s,e,11.01);
        if (transition) {
            e->live.page=PHFourTransition; e->live.phase=17; e->live.stable=false; Tick(s,e,12);
            e->live.page=PHFourBattle; b->live=Board(); Tick(s,e,13);
            Check(s.active && b->starts==1 && e->sends==10,"observed battle transition can acknowledge Start before its intermediate flag was sampled");
        } else {
            Tick(s,e,20);
            Check(!s.active && e->sends==10,"missing host Start receipt is never retried");
        }
    }
    std::printf("four session failures: %u\n",failures); return failures ? 1 : 0;
} }
