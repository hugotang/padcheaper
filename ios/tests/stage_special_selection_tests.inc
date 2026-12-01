// Explicit Special starting floors use native canonical order, not numeric IDs
// or screen order, and never return to an earlier uncleared floor.
auto chosenFixture=[&] {
    StageFake *fixture=specialFixture();
    fixture->page.floors[0].cleared=false;
    fixture->page.floors[2].available=true; fixture->page.floors[2].stamina=10;
    return fixture;
};
auto choose=[](PHStageSession *session,uint16_t floor) {
    NSDictionary *preview=[session preview:Frame()];
    return @{@"context":preview[@"floorContext"],@"floor":@(floor)};
};
for (bool applied : {false,true}) {
    f=chosenFixture(); s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f];
    std::strcpy(f->page.floors[1].name,"試練の道");
    NSMutableDictionary *config=applied ? specialConfig() : [Config() mutableCopy];
    [s configure:config]; NSDictionary *before=[s snapshot], *selection=choose(s,3);
    NSDictionary *preview=[s preview:Frame() selection:selection];
    Check([preview[@"canStart"] boolValue] && [preview[@"startFloor"] intValue]==3 &&
        [preview[@"floorChoices"][0][@"floor"] intValue]==7 && [preview[@"floorChoices"][1][@"floor"] intValue]==3 &&
        [preview[@"floorChoices"][1][@"title"] containsString:@"試練の道"] &&
        [NSJSONSerialization isValidJSONObject:preview] && [[s snapshot] isEqual:before] && !f->teamPreparations && f->actions.empty(),
        "chosen preview exposes canonical options without input, team preparation or run mutation");
    [s start:Frame() time:1 selection:selection]; Tick(s,f,1.3);
    Check(s.active && f->actions==std::vector<PHStageAction>{PHStageSelectChosenFloor} && f->actionFloors[0]==3 &&
        [[s snapshot][@"startFloor"] intValue]==3 && ![[s snapshot][@"fromDungeonList"] boolValue],
        "the selected second floor is entered despite an earlier eligible uncleared floor");
    f->teamStatus=PHBattleEntryTeamReady; f->receipt=f->battle.identity;
    // Native menu40 has no floor snapshot; menu77 reads canonical floors again.
    f->page.floorsKnown=false; f->page.floor=3; f->page.menu=f->page.requestedMenu=40; Tick(s,f,2);
    f->page.floorsKnown=true; f->page.menu=f->page.requestedMenu=77; Tick(s,f,3);
    f->page.scene=f->page.requestedScene=1; Tick(s,f,4);
    Check(f->starts==1 && f->stageProfile && (!applied || (f->teamPreparations==1 && f->teamChecks==1)),
        "chosen start reaches the selected strategy through helper, Challenge and a fresh team receipt");
    Result(s,f); f->page.phase=18; f->page.menu=f->page.requestedMenu=30; f->page.floorsKnown=true;
    Tick(s,f,8);
    Check([[s snapshot][@"completed"] intValue]==0 && f->actionFloors.back()==3,"selection still waits for a new Clear receipt");
    f->page.floors[1].cleared=true; Tick(s,f,8.4);
    Check([[s snapshot][@"completed"] intValue]==1 && f->actions.back()==PHStageSelectChosenFloor &&
        f->actionFloors.back()==9 && (!applied || f->teamPreparations==2),
        "fresh Clear selects the following canonical floor, never the skipped first floor");
    [s stop:@"manual stop"]; const size_t actions=f->actions.size(); Tick(s,f,9);
    Check(f->actions.size()==actions && !s.active,"Stop cancels the selected range without further entry");
}
for (unsigned scenario=0;scenario<14;++scenario) {
    f=chosenFixture(); s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f]; [s configure:Config()];
    NSDictionary *selection=choose(s,9);
    if (scenario==0) f->page.dungeon=701;
    if (scenario==1) { f->page.category=f->page.plannedEntryMode=0; }
    if (scenario==2) f->page.menu=f->page.requestedMenu=29;
    if (scenario==3) f->page.floors[2].cleared=true;
    if (scenario==4) f->page.floors[2].available=false;
    if (scenario==5) f->page.floors[2].playable=false;
    if (scenario==6) f->page.stamina=9;
    if (scenario==7) f->page.floors[2].stamina=-1;
    if (scenario==8) std::swap(f->page.floors[1],f->page.floors[2]);
    if (scenario==9) ++f->page.listFilter;
    if (scenario==10) ++f->page.deckBytes[0];
    if (scenario==11) ++f->page.window;
    if (scenario==12) selection=@{@"context":selection[@"context"],@"floor":@65545};
    if (scenario==13) selection=@{@"context":selection[@"context"],@"floor":@9.5};
    NSDictionary *preview=[s preview:Frame() selection:selection];
    [s start:Frame() time:1 selection:selection]; Tick(s,f,1.3);
    Check(![preview[@"canStart"] boolValue] && !s.active && f->actions.empty() && !f->teamPreparations,
        "a stale, unavailable, unaffordable or malformed choice cannot fall back to a different row");
}
for (bool beforeTouchRelease : {false,true}) {
    f=chosenFixture(); s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f]; [s configure:Config()];
    NSDictionary *selection=choose(s,9); f->page.inputQuiet=!beforeTouchRelease;
    [s start:Frame() time:1 selection:selection];
    f->page.floors[2].cleared=true; f->page.inputQuiet=true;
    Tick(s,f,1.3); Tick(s,f,1.6);
    Check(!s.active && f->actions.empty(),"a chosen start cleared while waiting or preparing cannot select a substitute");
}
for (unsigned scenario=0;scenario<5;++scenario) {
    f=chosenFixture(); s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f]; [s configure:Config()];
    NSDictionary *selection=choose(s,3); [s start:Frame() time:1 selection:selection];
    if (scenario==0) std::swap(f->page.floors[1],f->page.floors[2]);
    if (scenario==1) ++f->page.listFilter;
    if (scenario==2) ++f->page.dungeon;
    if (scenario==3) ++f->page.helper;
    PHBattleFrame frame=Frame(); if (scenario==4) ++frame.epoch;
    [s beforeFrame:frame time:1.3]; [s finishNativeFrame];
    Check(!s.active && f->actions.empty(),"a selected range is revalidated again between Start and the first native gesture");
}
for (bool scoped : {false,true}) {
    f=chosenFixture(); s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f];
    NSMutableDictionary *config=[Config() mutableCopy], *library=[config[@"orbProfiles"] mutableCopy];
    NSMutableDictionary *profile=[library[@"profiles"][0] mutableCopy];
    if (scoped) profile[@"floor"]=@3;
    library[@"profiles"]=@[profile]; config[@"orbProfiles"]=library; [s configure:config];
    [s start:Frame() time:1 selection:choose(s,3)]; Tick(s,f,1.3); Enter(s,f); Result(s,f);
    f->page.phase=18; f->page.menu=f->page.requestedMenu=30; f->page.floors[1].cleared=true;
    if (!scoped) f->deferred=true;
    Tick(s,f,8);
    if (!scoped) { f->page.floors[1].cleared=false; f->deferred=false; Tick(s,f,8.4); }
    Check(!s.active && f->actions.size()==4 && [[s snapshot][@"completed"] intValue]==1,
        "the next floor needs the pinned strategy and a completed floor cannot re-enter after Clear regresses");
}
{
    f=chosenFixture(); s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f];
    NSMutableDictionary *config=[Config() mutableCopy], *library=[config[@"orbProfiles"] mutableCopy];
    NSMutableDictionary *profile=[library[@"profiles"][0] mutableCopy]; profile[@"floor"]=@9;
    library[@"profiles"]=@[profile]; config[@"orbProfiles"]=library; [s configure:config];
    Check(![[s preview:Frame()][@"canStart"] boolValue],"a floor-specific strategy refuses the automatic first row");
    NSDictionary *selection=choose(s,9);
    Check([[s preview:Frame() selection:selection][@"canStart"] boolValue],"selecting the strategy's later floor permits starting there");
    [s start:Frame() time:1 selection:selection]; Tick(s,f,1.3);
    f->page.floor=f->battle.identity.floor=9;
    f->page.menu=f->page.requestedMenu=40; Tick(s,f,2);
    f->page.menu=f->page.requestedMenu=77; Tick(s,f,3);
    f->page.scene=f->page.requestedScene=1; Tick(s,f,4);
    Check(f->starts==1,"a scoped later-floor strategy reaches Auto");
    f->battle.phase=28; f->automatic=false; Tick(s,f,5);
    f->page.scene=f->page.requestedScene=0; f->page.phase=81; f->page.result=40;
    f->page.resultDungeon=700; f->page.resultFloor=9;
    std::memcpy(f->page.resultEntryHash,f->battle.identity.entryHash,32); Tick(s,f,6);
    // Keep the native result visible through the existing one-second settle
    // delay before expecting its Next gesture and returning to the list.
    Tick(s,f,7.2);
    Check(f->actions.size()==4 && f->actions.back()==PHStageResult,
        "the selected tail acknowledges settled results before the list returns");
    f->page.phase=18; f->page.menu=f->page.requestedMenu=30; f->page.floors[2].cleared=true; Tick(s,f,8);
    Check(!s.active && [[s snapshot][@"phase"] isEqual:@"complete"] && [[s snapshot][@"completed"] intValue]==1 &&
        ![[s snapshot][@"completedDungeons"] intValue] && f->actions.size()==4 &&
        !f->page.floors[0].cleared && !f->page.floors[1].cleared,
        "finishing the selected tail neither enters earlier floors nor claims the entire dungeon is Clear");
    [s start:Frame() time:9]; Tick(s,f,9.3);
    Check(!s.active && f->actions.size()==4,"an ordinary subsequent start does not retain the prior panel selection");
}
std::printf("Special selection session cases exercised: canonical suffix, fresh receipts, stale choices, scope and completion\n");
