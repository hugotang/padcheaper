#import "PHStageSession.h"
#import "PHOrbProfiles.h"
#import "PHFormationModel.h"
#import "PHStageTeams.h"
#include "PHStagePolicy.h"
#include <cstdio>
#include <vector>

static unsigned failures;
static void Check(bool value, const char *why) {
    if (!value) { ++failures; std::fprintf(stderr,"FAIL: %s\n",why); }
}
@interface StageFake : NSObject <PHStageEngine,PHStageBattleDriver,PHBattleEntryTeamDriver> {
@public
    PHStageState page;
    PHOrbSnapshot battle;
    std::vector<PHStageAction> actions;
    std::vector<uint16_t> actionFloors;
    unsigned starts, stops, cancels, reads, resumes;
    bool automatic, busy, reject, deferred, unreadable, inputPending, inputStaged, failRelease, failRestore, rejectStrategy, battleInputFault;
    bool rejectTeamConfig;
    PHBattleEntryTeamStatus teamStatus;
    PHBattleIdentity receipt;
    unsigned teamChecks;
    NSDictionary *stageProfile;
    NSString *battleStopReason;
    PHBattleLoadout stageLoadouts[6];
    unsigned teamPreparations, teamClears;
    bool skillsOnly, clearedPendingEntry;
}
@end
@implementation StageFake
- (BOOL)read:(PHStageState *)s frame:(PHBattleFrame)f reason:(NSString **)reason {
    ++reads; if (unreadable) return NO; *s=page; s->frame=f; return YES;
}
- (BOOL)readSale:(PHStageState *)s reason:(NSString **)reason {
    if (unreadable) return NO; s->sale=page.sale; return s->sale.known;
}
- (PHStageActionResult)perform:(PHStageAction)a floor:(uint16_t)floor expected:(const PHStageState *)s reason:(NSString **)reason {
    if (reject) return PHStageActionRejected;
    if (deferred) return PHStageActionDeferred;
    actions.push_back(a); actionFloors.push_back(floor); inputPending=inputStaged=true; return PHStageActionSent;
}
- (BOOL)continueInput:(PHBattleFrame)f reason:(NSString **)reason {
    if (failRelease || !page.inputQuiet) return NO;
    if (inputPending) { inputPending=false; inputStaged=true; }
    return YES;
}
- (BOOL)finishInput:(NSString **)reason { if (failRestore) return NO; inputStaged=false; return YES; }
- (BOOL)inputStaged { return inputStaged; }
- (void)cancelInput { ++cancels; inputPending=false; }
- (BOOL)stageBusy { return busy || automatic; }
- (BOOL)stageAutomatic { return automatic; }
- (BOOL)stageInputFault { return battleInputFault; }
- (NSString *)stageStopReasonForEntry:(const PHBattleIdentity *)entry {
    return entry && PHBattleSameIdentity(entry,&receipt) ? battleStopReason : nil;
}
- (BOOL)readStageBattle:(PHOrbSnapshot *)s frame:(PHBattleFrame)f reason:(NSString **)reason {
    if (unreadable) return NO; *s=battle; return YES;
}
- (BOOL)startStageBattle:(const PHOrbSnapshot *)s frame:(PHBattleFrame)f reason:(NSString **)reason {
    if (rejectStrategy) { if (reason) *reason=@"隊伍與策略不符"; return NO; }
    ++starts; automatic=true; return YES;
}
- (void)queueStop:(NSString *)reason { ++stops; automatic=busy=false; }
- (BOOL)startStageBattle:(const PHOrbSnapshot *)s frame:(PHBattleFrame)f selectedProfile:(NSDictionary *)profile reason:(NSString **)reason {
    stageProfile=profile; return [self startStageBattle:s frame:f reason:reason];
}
- (BOOL)startStageBattle:(const PHOrbSnapshot *)s frame:(PHBattleFrame)f profile:(NSDictionary *)profile
    skillsOnly:(BOOL)only reason:(NSString **)reason {
    stageProfile=profile; skillsOnly=only;
    return [self startStageBattle:s frame:f reason:reason];
}
- (BOOL)canResumeStageBattle:(const PHOrbSnapshot *)s frame:(PHBattleFrame)f
    profile:(NSDictionary *)profile skillsOnly:(BOOL)only reason:(NSString **)reason {
    return !rejectStrategy && !busy && !automatic && !battleInputFault && f.ready && f.enabled &&
        PHOrbCanPreview(s) && s->automation.valid && !s->automation.busy && !s->moves &&
        PHBattleSameIdentity(&receipt,&s->identity) && [profile isEqual:stageProfile] && skillsOnly==bool(only);
}
- (BOOL)resumeStageBattle:(const PHOrbSnapshot *)s frame:(PHBattleFrame)f
    profile:(NSDictionary *)profile skillsOnly:(BOOL)only reason:(NSString **)reason {
    if (![self canResumeStageBattle:s frame:f profile:profile skillsOnly:only reason:reason]) return NO;
    ++resumes; automatic=true; return YES;
}
- (BOOL)canPrepareStageLoadouts:(const PHBattleLoadout *)loadouts mask:(uint8_t)mask entryMode:(uint16_t)mode
    frame:(PHBattleFrame)frame reason:(NSString **)reason {
    return !rejectTeamConfig && mask==63 && mode==page.plannedEntryMode;
}
- (BOOL)prepareStageLoadouts:(const PHBattleLoadout *)loadouts mask:(uint8_t)mask dungeon:(uint16_t)dungeon
    floor:(uint16_t)floor entryMode:(uint16_t)mode frame:(PHBattleFrame)frame reason:(NSString **)reason {
    if (rejectTeamConfig || mode!=page.plannedEntryMode || dungeon!=page.dungeon || !floor) return NO;
    ++teamPreparations; std::memcpy(stageLoadouts,loadouts,sizeof(stageLoadouts)); return mask==63;
}
- (void)clearStageLoadouts:(BOOL)pending { ++teamClears; clearedPendingEntry=pending; }
- (BOOL)canUseAutomaticLoadouts:(const PHBattleLoadout *)loadouts mask:(uint8_t)mask frame:(PHBattleFrame)frame reason:(NSString **)reason {
    return !rejectTeamConfig && mask && loadouts[0].bodyNumber;
}
- (PHBattleEntryTeamStatus)entryTeamStatus:(const PHBattleLoadout *)loadouts mask:(uint8_t)mask
    identity:(const PHBattleIdentity *)identity reason:(NSString **)reason {
    ++teamChecks;
    return teamStatus == PHBattleEntryTeamReady && !PHBattleSameIdentity(&receipt,identity) ? PHBattleEntryTeamWaiting : teamStatus;
}
@end

static PHBattleFrame Frame() {
    PHBattleFrame f{}; f.header=1; f.player=42; f.epoch=3; f.ready=f.enabled=true; return f;
}
static NSDictionary *Config() {
    return @{@"orbProfiles":@{@"schema":@1,@"selected":@"stage",@"autoSelect":@NO,@"profiles":@[
        @{@"id":@"stage",@"name":@"Stage fixture",@"dungeon":@700,@"floor":@0,
          @"team":@[@0,@0,@0,@0,@0,@0],@"settings":PHOrbCanonicalSettings(@{@"quality":@"balanced",@"mode":@"combo",@"goals":@[]})}]}};
}
static NSDictionary *AppliedConfig() {
    NSMutableDictionary *c=[Config() mutableCopy];
    c[@"features"]=@{@"battleSwap":@YES}; c[@"battle"]=@{@"autoApplyTeam":@YES};
    NSMutableDictionary *team=[PHFormationLibraryFromTeam(nil)[@"teams"][0][@"team"] mutableCopy];
    NSMutableArray *slots=[NSMutableArray array];
    for (unsigned i=0;i<6;++i) {
        NSMutableDictionary *slot=[team[@"slots"][i] mutableCopy], *body=[slot[@"body"] mutableCopy];
        body[@"id"]=@(200+i); slot[@"body"]=body; [slots addObject:slot];
    }
    team[@"slots"]=slots; team[@"title"]=@"Applied fixture";
    c[@"formations"]=PHFormationLibraryFromTeam(team); return c;
}
static StageFake *Fixture() {
    StageFake *f=[StageFake new]; auto &s=f->page;
    s.frame=Frame(); s.valid=s.stable=s.interactive=s.inputQuiet=s.floorsKnown=true;
    s.impl=80; s.window=88; s.handler=96; s.phase=18; s.menu=s.requestedMenu=30;
    s.dungeon=700; s.category=0; s.helper=101; s.stamina=s.maxStamina=100;
    s.floorCount=3;
    // Canonical IDs are deliberately nonmonotonic and visible actions reverse.
    s.floors[0]={7,9628,true,true,true,10,{}}; s.floors[1]={3,9627,false,true,true,10,{}}; s.floors[2]={9,9626,false,false,true,-1,{}};
    auto &b=f->battle; b.identity={1,2,3,42,3,700,3,{1},0,0,0};
    b.present=b.valid=b.settled=b.ordinary=b.automation.valid=b.input.valid=true;
    b.inputManager=4; b.phase=2; b.board.width=6; b.board.height=5;
    for (unsigned i=0;i<30;++i) { b.board.types[i]=uint8_t(i%6); b.board.tokens[i]=i+100; }
    return f;
}
static void Tick(PHStageSession *s, StageFake *f, double t) {
    [s beforeFrame:Frame() time:t]; [s finishNativeFrame];
    // Complete the second native frame without advancing the observation clock.
    if (f->inputPending) { [s beforeFrame:Frame() time:t+0.01]; [s finishNativeFrame]; }
}
static PHStageSession *Start(StageFake *f) {
    auto *s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f];
    [s configure:Config()]; [s start:Frame() time:1]; Tick(s,f,1.3); return s;
}
static void Enter(PHStageSession *s, StageFake *f, double time=2) {
    f->page.floor=3; f->page.menu=f->page.requestedMenu=40; Tick(s,f,time);
    f->page.menu=f->page.requestedMenu=77; Tick(s,f,time+1);
    f->page.scene=f->page.requestedScene=1; Tick(s,f,time+2);
}
static void Result(PHStageSession *s, StageFake *f, bool seenBattleClear=true) {
    if (seenBattleClear) { f->battle.phase=28; f->automatic=false; Tick(s,f,5); }
    f->page.scene=f->page.requestedScene=0; f->page.phase=81; f->page.result=40;
    f->page.resultDungeon=700; f->page.resultFloor=3;
    std::memcpy(f->page.resultEntryHash,f->battle.identity.entryHash,32); Tick(s,f,6); Tick(s,f,7.2);
}
int main() { @autoreleasepool {
    Check(PHOrbProfilesValid(Config()[@"orbProfiles"]),"fixture uses the real profile schema");
    StageFake *f=Fixture(); PHStageSession *s=Start(f);
    Check(s.active && f->actions==std::vector<PHStageAction>{PHStageSelectFloor} &&
        [[s snapshot][@"floor"] intValue]==3,"first available uncleared canonical floor, not smallest ID or first visible row");
    Tick(s,f,1.6); Check(f->actions.size()==1,"floor click is not resent while native response is pending");
    Enter(s,f); Check(f->actions.size()==3 && f->starts==1 && f->automatic,"own helper, entry, then one Auto start");
    Tick(s,f,4.5); Check(f->starts==1,"battle polling cannot restart Auto");
    Result(s,f); Check(f->actions.back()==PHStageResult,"bound clear advances the known result page");
    Tick(s,f,8); Check(f->actions.size()==4,"same result page is not tapped twice");
    f->page.phase=18; f->page.menu=f->page.requestedMenu=30; Tick(s,f,9);
    Check(f->actions.size()==4 && [[s snapshot][@"completed"] intValue]==0,"result alone does not count clear or reenter");
    f->page.floors[1].cleared=true; f->page.floors[2].available=true; Tick(s,f,10);
    Check(f->actions.size()==5 && [[s snapshot][@"completed"] intValue]==1 && [[s snapshot][@"floor"] intValue]==9,
        "only a fresh Clear receipt unlocks the next native available floor");
    f->page.floor=9; f->page.menu=f->page.requestedMenu=40; Tick(s,f,11);
    f->page.menu=f->page.requestedMenu=77; Tick(s,f,12);
    f->page.scene=f->page.requestedScene=1; f->battle.phase=2;
    f->battle.identity.floor=9; f->battle.identity.entryHash[0]=2; Tick(s,f,13);
    Check(s.active && f->starts==2 && f->automatic,"next floor starts exactly one new Auto with a new entry identity");
    f->battle.phase=28; Tick(s,f,14);
    f->page.scene=f->page.requestedScene=0; f->page.phase=81; f->page.resultFloor=9;
    f->page.resultEntryHash[0]=2; Tick(s,f,15); Tick(s,f,16.2);
    f->page.phase=18; f->page.menu=f->page.requestedMenu=30; f->page.floors[2].cleared=true; Tick(s,f,17);
    Check(!s.active && !f->automatic && f->starts==2 && f->actions.size()==8 && [[s snapshot][@"completed"] intValue]==2,
        "two independent entries each finish results and Clear verification, then stop without repeating clear floors");

    f=Fixture(); s=Start(f); Enter(s,f); Result(s,f,false);
    f->page.phase=18; f->page.menu=f->page.requestedMenu=23;
    f->page.floors[1].cleared=f->page.floors[2].cleared=true; Tick(s,f,9);
    Check(!s.active && !f->automatic && f->stops==1 && [[s snapshot][@"phase"] isEqual:@"complete"] && f->actions.size()==4,
        "native all-clear return to dungeon list completes without another entry, including skipped terminal battle frame");

    f=Fixture(); s=Start(f); Enter(s,f); f->automatic=false; Tick(s,f,5);
    Check(!s.active && f->starts==1 && f->actions.size()==3,"solver or skill stop cancels the outer run without restart");
    f=Fixture(); s=Start(f); Enter(s,f); f->page.scene=f->page.requestedScene=0; f->page.phase=11; Tick(s,f,5);
    Check(!s.active && f->actions.size()==3,"defeat/exit has no successful result authority");
    f=Fixture(); s=Start(f); Enter(s,f); f->battle.identity.entryHash[0]=2; Tick(s,f,5);
    Check(!s.active,"a different battle with identical floor IDs still revokes the run");
    f=Fixture(); s=Start(f); Enter(s,f); f->page.scene=f->page.requestedScene=0;
    f->page.phase=81; f->page.result=40; f->page.resultDungeon=700; f->page.resultFloor=9; Tick(s,f,5);
    Check(!s.active && f->actions.size()==3,"wrong-floor result cannot authorize a tap or clear");
    f=Fixture(); s=Start(f); Enter(s,f); Result(s,f); f->page.resultEntryHash[0]^=1; Tick(s,f,8);
    Check(!s.active && f->actions.size()==4,"changed result entry hash revokes even the same dungeon/floor");
    f=Fixture(); s=Start(f); f->rejectStrategy=true; Enter(s,f);
    Check(!s.active && f->starts==0,"actual team mismatch blocks Auto despite a matching dungeon profile");

    f=Fixture(); s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f];
    [s configure:@{@"orbProfiles":PHOrbDefaultProfiles()}]; [s start:Frame() time:1]; Tick(s,f,2);
    Check(!s.active && f->actions.empty(),"no selected strategy blocks before spending stamina");
    f=Fixture(); s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f];
    NSMutableDictionary *teamConfig=[AppliedConfig() mutableCopy]; [teamConfig removeObjectForKey:@"formations"];
    [s configure:teamConfig]; [s start:Frame() time:1]; Tick(s,f,2);
    Check(!s.active && f->actions.empty(),"missing saved formation blocks before spending stamina");
    f=Fixture(); f->page.floors[1].available=false; s=Start(f);
    Check(!s.active && f->actions.empty(),"locked remaining floors do not enter or report all clear");
    f=Fixture(); f->page.floors[1].cleared=f->page.floors[2].cleared=true; s=Start(f);
    Check(!s.active && [[s snapshot][@"phase"] isEqual:@"complete"] && f->actions.empty(),"already clear performs no input");
    for (uint16_t category : {3,4,5,7,8,9,10,11,13}) {
        f=Fixture(); f->page.category=category; s=Start(f);
        Check(!s.active && f->actions.empty(),"unreviewed categories including all multiplayer remain ineligible");
    }
    f=Fixture(); s=Start(f); f->page.blocked=true; Tick(s,f,2);
    Check(!s.active && f->actions.size()==1,"modal/refill/BOX failure receives no acknowledgement");
    f=Fixture(); s=Start(f); f->page.inputQuiet=false; Tick(s,f,2);
    Check(!s.active,"manual touch revokes navigation");
    f=Fixture(); s=Start(f); f->page.inputQuiet=false; Tick(s,f,1.32);
    Check(!s.active,"short manual input between observation polls still revokes navigation");
    f=Fixture(); s=Start(f); f->battleInputFault=true; Tick(s,f,1.32);
    Check(!s.active && f->actions.size()==1,"battle input fault prevents selection input even between polls");
    f=Fixture(); s=Start(f); f->page.deckBytes[10]^=1; Tick(s,f,2);
    Check(!s.active,"native deck edits revoke navigation");
    f=Fixture(); s=Start(f); PHBattleFrame changed=Frame(); ++changed.epoch;
    [s beforeFrame:changed time:2]; Check(!s.active,"same-account login epoch change revokes navigation");
    f=Fixture(); s=Start(f); changed=Frame(); changed.ready=false;
    [s beforeFrame:changed time:2]; Check(!s.active,"background or missing context revokes navigation");
    f=Fixture(); s=Start(f); [s configure:@{@"orbProfiles":PHOrbDefaultProfiles()}];
    Check(!s.active,"configuration change revokes captured strategy authority");
    f=Fixture(); s=Start(f); [s stop:@"manual"]; Tick(s,f,2);
    Check(!s.active && f->actions.size()==1 && f->cancels==1,"manual Stop has no automatic rearm");
    f=Fixture(); s=Start(f); Tick(s,f,65);
    Check(!s.active && f->actions.size()==1,"entry transition timeout never retries the action");
    f=Fixture(); s=Start(f); Tick(s,f,1.1);
    Check(!s.active && f->actions.size()==1,"clock rollback cancels instead of retaining a future observation deadline");
    f=Fixture(); f->deferred=true; s=Start(f); Tick(s,f,65);
    Check(!s.active && f->actions.empty(),"scroll deferral is bounded and cannot reset deadline");
    f=Fixture(); s=Start(f); f->page.floor=3; f->page.menu=f->page.requestedMenu=40; Tick(s,f,2);
    f->page.menu=f->page.requestedMenu=77; f->page.entryStamina=10; f->deferred=true;
    Tick(s,f,3); Tick(s,f,3.4);
    Check(s.active && f->actions.size()==2 && [[s snapshot][@"phase"] isEqual:@"entry"] &&
        [[s snapshot][@"nativeStamina"] intValue]==100 && [[s snapshot][@"entryStamina"] intValue]==10,
        "deferred Challenge layout stays at entry with no tap and retains cost diagnostics");
    f->deferred=false; Tick(s,f,3.8); Tick(s,f,4.2);
    Check(s.active && f->actions.size()==3 && f->actions.back()==PHStageEnter && [[s snapshot][@"phase"] isEqual:@"loading"],
        "ready Challenge layout submits one entry and waits without resending");
    f=Fixture(); s=Start(f); f->page.floor=3; f->page.menu=f->page.requestedMenu=40; Tick(s,f,2);
    f->page.menu=f->page.requestedMenu=77; f->deferred=true; Tick(s,f,3); Tick(s,f,63);
    Check(!s.active && f->actions.size()==2,"unfinished Challenge layout cannot keep entry armed beyond its original deadline");
    f=Fixture(); s=Start(f); Enter(s,f); Result(s,f); f->page.result=81; Tick(s,f,8); Tick(s,f,39);
    Check(!s.active && f->actions.size()==4,"sell dialog is never tapped and eventually stops");
    f=Fixture(); s=Start(f); f->failRelease=true; Tick(s,f,2);
    Check(!s.active,"input release failure stops navigation");
    f=Fixture(); s=Start(f); f->inputStaged=f->failRestore=true; [s finishNativeFrame];
    Check(!s.active && s.inputStaged,"pointer restoration failure stops navigation while retaining the lease");
    [s start:Frame() time:2]; Check(!s.active,"an unresolved input lease prevents restarting progression");
    f->failRestore=false; [s finishNativeFrame]; Check(!s.inputStaged,"stopped run still retries restoration");
    #include "stage_progression_followup_tests.inc"
    #include "stage_preview_tests.inc"
    {
        #include "stage_special_session_tests.inc"
        #include "stage_special_selection_tests.inc"
        #include "stage_special_repeat_tests.inc"
    }
    #include "stage_clear_tips_session_tests.inc"
    {
        #include "stage_sale_session_tests.inc"
    }
    {
        #include "stage_team_session_tests.inc"
        #include "stage_resume_session_tests.inc"
    }
    {
        #include "stage_result_animation_session_tests.inc"
        #include "stage_reward_hold_session_tests.inc"
        #include "stage_egg_hold_session_tests.inc"
        std::printf("Stage reward/egg hold session cases exercised: consecutive results, separate acknowledgement, Next/Clear and timeout\n");
    }
    std::printf("stage session: %u failures\n",failures); return failures ? 1 : 0;
} }
