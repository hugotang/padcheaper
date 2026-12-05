#import "PHFourSession.h"
#include "PHFourPolicy.h"
#include <cstdio>

static unsigned failures;
static void Check(bool ok,const char *why) { if (!ok) { ++failures; std::fprintf(stderr,"FAIL: %s\n",why); } }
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
    bool busy,fault,roster,failRead;
    NSString *phase;
}
@end
@implementation FourBattle
- (BOOL)stageBusy { return busy; }
- (BOOL)stageInputFault { return fault; }
- (BOOL)readFourBattle:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason { *state=live; return !failRead; }
- (BOOL)fourRosterMatches:(const PHFourState *)draft battle:(const PHOrbSnapshot *)state { return roster; }
- (BOOL)startFourBoard:(const PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason { ++starts; busy=true; phase=@"solving"; return YES; }
- (NSDictionary *)snapshot { return @{@"phase":phase ?: @"idle",@"completed":@(completed),@"message":@"fixture stop"}; }
- (void)queueStop:(NSString *)reason { ++stops; busy=false; phase=@"stopped"; }
@end
static PHBattleFrame Frame() { PHBattleFrame f{}; f.header=100; f.player=42; f.epoch=7; f.ready=f.enabled=true; return f; }
static PHFourState Menu() {
    PHFourState s{}; s.frame=Frame(); s.valid=s.stable=s.interactive=s.inputQuiet=true;
    s.page=PHFourLobby; s.menu=s.requestedMenu=260; s.phase=18;
    s.category=11; s.variant=16; s.dungeon=777; s.floor=1; s.input=20; return s;
}
static void Overview(PHFourState &s) {
    s.page=PHFourOverview; s.menu=s.requestedMenu=267; s.variant=23; s.phase=18;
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
    s.leadersValid=true;
    return s;
}
static void Tick(PHFourSession *s,FourEngine *e,double time) {
    [s finishNativeFrame]; [s beforeFrame:Frame() time:time]; [s finishNativeFrame];
    (void)e;
}
static void Draft(PHFourSession *s,FourEngine *e) {
    [s start:Frame() time:1]; Tick(s,e,2); Tick(s,e,2.01);
    Overview(e->live); Tick(s,e,3); Tick(s,e,3.01);
    e->live.page=PHFourQueueConfirm; Tick(s,e,4); Tick(s,e,4.01);
    e->live.page=PHFourMatching; e->live.phase=59; e->live.interactive=false; Tick(s,e,5);
    e->live.page=PHFourDraft; e->live.data=90; e->live.seat=1; e->live.leader=9014198;
    e->live.menu=e->live.requestedMenu=261; e->live.phase=18; e->live.interactive=true;
    e->live.floor=3; e->live.matchDungeon=777; e->live.matchSeed=123; e->live.floorList=80; e->live.draftSourceKnown=true;
    e->live.draftPhase=7; e->live.timerActive=true; e->live.durationLowerBound=20;
    e->live.leaderCard.colors=1; e->live.leaderCard.known=true;
    for (unsigned i=0;i<5;++i) {
        auto &c=e->live.candidates[i]; c.id=9000100+i; c.colors=1u<<i; c.selectable=c.known=true;
    }
    Tick(s,e,6);
}
static void Picks(PHFourSession *s,FourEngine *e,bool retireOnLast=false) {
    for (unsigned i=0;i<4;++i) {
        Tick(s,e,6.01+i); e->live.selected[i]=e->live.candidates[e->pick].id;
        e->live.candidates[e->pick].selectable=false;
        if (retireOnLast && i==3) {
            e->live.page=PHFourWaiting; e->live.draftPhase=8;
            e->live.interactive=e->live.timerActive=false; e->live.clock=0;
            for (auto &c:e->live.candidates) c={};
        }
        Tick(s,e,7+i);
    }
}
int main() { @autoreleasepool {
    {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu();
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b];
        [s start:Frame() time:1]; Tick(s,e,2); Tick(s,e,2.01);
        e->live.page=PHFourTransition; e->live.stable=false; e->live.requestedMenu=267;
        e->live.variant=23; e->live.phase=17;
        Tick(s,e,2.5); Check(s.active && e->sends==1,"native lobby16 to Auto Match23 transition is allowed without another touch");
        Overview(e->live); Tick(s,e,3);
        Check(s.active && e->sends==2 && e->action==PHFourFind,"Auto Match overview receives find after opening receipt");
        NSDictionary *receipt=[s.snapshot[@"receipts"] firstObject];
        Check([receipt[@"fromMenu"] intValue]==260 && [receipt[@"toMenu"] intValue]==267 &&
            [receipt[@"fromVariant"] intValue]==16 && [receipt[@"toVariant"] intValue]==23,
            "receipt exposes the verified native menu and variant transition");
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
        Check(!s.active && e->sends==1 && [s.snapshot[@"lastAttempt"] count]==0,
            "starting on Room Match refuses even a mislabeled overview and resets stale diagnostics");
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
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b];
        [s start:Frame() time:1]; Tick(s,e,2); Tick(s,e,2.01);
        e->live.page=PHFourTransition; e->live.stable=false; e->live.menu=e->live.requestedMenu=130; e->live.phase=26;
        Tick(s,e,15); Check(!s.active && e->sends==1,"foreign page cannot borrow the longer network wait");
    }
    {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu(); b->roster=true;
        auto s=[[PHFourSession alloc] initWithEngine:e battle:b]; Draft(s,e); Picks(s,e);
        Check(s.active && e->sends==7 && [s.snapshot[@"selected"] count]==4,"one queue and four acknowledged picks");
        e->live.page=PHFourWaiting; Tick(s,e,11); Check(e->sends==7,"waiting never presses reroll or ready");
        e->live.page=PHFourBattle; b->live=Board();
        Check(PHOrbCanPreview(&b->live),"fixture is a legal native local board"); Tick(s,e,12);
        Check(b->starts==1,"one board starts after roster binding");
        b->busy=false; b->phase=@"complete"; b->completed=1; Tick(s,e,13);
        b->live.board.types[0]=1; Tick(s,e,13.1);
        Check(b->starts==1,"different colours and release alone never rearm a board");
        b->live.phase=3; Tick(s,e,14); b->live.phase=2; Tick(s,e,15);
        Check(b->starts==2,"observed resolve and fresh local idle permit the next board");
        b->live.phase=67; b->live.multiplayer.clockKnown=false; Tick(s,e,16);
        Check(!s.active && [s.snapshot[@"phase"] isEqual:@"complete"] && e->sends==7,"results stop even after native clock retires");
        e->live=Menu(); Tick(s,e,17); Check(e->sends==7,"results never rematch");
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
        Check(s.active && e->sends==7 && [s.snapshot[@"selected"] count]==4,
            "last exact pick receipt survives native retirement of candidates and draft timer");
        Tick(s,e,11); Check(s.active && e->sends==7,"retired waiting page never selects again");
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
        a.draftSourceKnown=b.draftSourceKnown=true;
        a.page=b.page=PHFourDraft;
        b.selected[0]=10; Check(PHFourPickReceipt(a,b,10),"exact single pick accepted");
        b.candidates[4].id=99;
        Check(!PHFourPickReceipt(a,b,10) && !PHFourSamePage(a,b),"changed candidates revoke same-page and draft receipt identity");
        b.page=PHFourWaiting;
        Check(PHFourPickReceipt(a,b,10),"waiting retires candidates but preserves exact selection identity");
        b.selected[1]=11; Check(!PHFourPickReceipt(a,b,10),"timeout autofill cannot impersonate a pick");
        a=Menu(); a.leaderCard.colors=1; a.preference.known=true; a.preference.colors=31; a.preference.colorCount=5;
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
    for (unsigned failure=0;failure<9;++failure) {
        PHFourState queue=Menu(); Overview(queue);
        PHFourState draft=queue; draft.page=PHFourDraft; draft.menu=draft.requestedMenu=261; draft.floor=3;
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
    std::printf("four session failures: %u\n",failures); return failures ? 1 : 0;
} }
