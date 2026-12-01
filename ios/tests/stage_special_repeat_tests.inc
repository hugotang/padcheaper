// A repeat counts successful independent entries into exactly one subfloor.
auto repeatSelection=[&](PHStageSession *session,uint16_t floor,unsigned count) {
    NSMutableDictionary *selection=[choose(session,floor) mutableCopy];
    selection[@"mode"]=@"repeat"; selection[@"repeatCount"]=@(count); return selection;
};
for (bool initiallyClear : {false,true}) for (bool parents : {false,true}) for (bool applied : {false,true}) {
    f=chosenFixture(); f->page.floors[1].cleared=initiallyClear;
    s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f]; [s configure:applied ? specialConfig() : Config()];
    NSDictionary *selection=repeatSelection(s,3,2), *before=[s snapshot];
    NSDictionary *preview=[s preview:Frame() selection:selection];
    Check([preview[@"canStart"] boolValue] && [preview[@"floorChoices"][1][@"enabled"] boolValue] &&
        [preview[@"scope"] containsString:@"共 2 次"] && [preview[@"mode"] isEqual:@"repeat"] &&
        [[s snapshot] isEqual:before] && !f->teamPreparations && f->actions.empty(),
        "repeat preview includes already Clear floors without preparing or entering a battle");
    [s start:Frame() time:1 selection:selection]; Tick(s,f,1.3);
    for (unsigned run=0;run<2;++run) {
        const double time=2+10*run;
        f->battle.phase=2; f->battle.identity.entryHash[0]=uint8_t(run+1);
        f->teamStatus=PHBattleEntryTeamReady;
        if (!run) f->receipt=f->battle.identity;
        Enter(s,f,time);
        if (applied && run) {
            Check(f->starts==1 && s.active,"the second repeat cannot use the first entry's team receipt");
            f->receipt=f->battle.identity; Tick(s,f,time+2.4);
        }
        Check(f->starts==run+1 && f->automatic && (!applied || f->teamPreparations==run+1),
            "each repeated entry prepares the pinned team and starts a new Auto once");
        f->battle.phase=28; f->automatic=false; Tick(s,f,time+3);
        f->page.scene=f->page.requestedScene=0; f->page.phase=81; f->page.result=40;
        f->page.resultDungeon=700; f->page.resultFloor=3;
        std::memcpy(f->page.resultEntryHash,f->battle.identity.entryHash,32);
        Tick(s,f,time+4); Tick(s,f,time+5.2);
        f->page.phase=18; f->page.result=0; f->page.menu=f->page.requestedMenu=parents ? 29 : 30;
        f->page.dungeonsKnown=parents; f->page.dungeonCount=2;
        // A different uncleared dungeon must never become the repeat target.
        f->page.dungeons[0]={800,9626,1,true}; f->page.dungeons[1]={700,9627,0,true};
        if (!initiallyClear && !run) {
            Tick(s,f,time+6);
            Check(![[s snapshot][@"completed"] unsignedIntValue],"the first clear still waits for its saved Clear record");
        }
        f->page.floors[1].cleared=true; Tick(s,f,time+6.3);
        Check([[s snapshot][@"completed"] unsignedIntValue]==run+1 && ![[s snapshot][@"completedDungeons"] unsignedIntValue],
            "repeats count runs without claiming other floors or the whole dungeon");
        if (!run && parents) {
            Tick(s,f,time+6.6);
            Check(f->actions.back()==PHStageRepeatDungeon && f->actionFloors.back()==700,
                "native parent return reopens only the pinned cleared dungeon");
            f->page.menu=f->page.requestedMenu=30; f->page.dungeonsKnown=false; Tick(s,f,time+6.9);
        }
        if (!run) Check(f->actions.back()==PHStageRepeatFloor && f->actionFloors.back()==3,
            "a successful repeat selects the same floor despite earlier and later uncleared floors");
    }
    const auto actions=f->actions.size(); Tick(s,f,30);
    Check(!s.active && [[s snapshot][@"phase"] isEqual:@"complete"] && f->starts==2 && f->actions.size()==actions &&
        !f->page.floors[0].cleared && !f->page.floors[2].cleared && (!applied || f->teamClears==2),
        "the exact requested repeat count stops without touching another floor or leaving a prepared team");
}
for (id count in @[@0,@-1,@101,@1.5,@"2",NSNull.null]) {
    f=chosenFixture(); s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f]; [s configure:Config()];
    NSMutableDictionary *selection=repeatSelection(s,3,2); selection[@"repeatCount"]=count;
    NSDictionary *preview=[s preview:Frame() selection:selection]; [s start:Frame() time:1 selection:selection]; Tick(s,f,1.3);
    Check(!s.active && ![preview[@"canStart"] boolValue] && f->actions.empty(),"invalid repeat counts cannot start an unbounded run");
}
for (unsigned scenario=0;scenario<8;++scenario) {
    f=chosenFixture(); s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f]; [s configure:Config()];
    NSMutableDictionary *selection=repeatSelection(s,3,2);
    if (scenario==0) [selection removeObjectForKey:@"floor"];
    if (scenario==1) [selection removeObjectForKey:@"repeatCount"];
    if (scenario==2) selection[@"mode"]=@"forever";
    if (scenario==3) selection[@"mode"]=@"progression";
    if (scenario==4) f->page.dungeon=701;
    if (scenario==5) f->page.category=f->page.plannedEntryMode=0;
    if (scenario==6) f->page.floors[1].available=false;
    if (scenario==7) f->page.stamina=9;
    NSDictionary *preview=[s preview:Frame() selection:selection]; [s start:Frame() time:1 selection:selection]; Tick(s,f,1.3);
    Check(!s.active && ![preview[@"canStart"] boolValue] && f->actions.empty(),
        "repeat requires an explicit eligible Special floor on the original list and a bounded count");
}
for (unsigned scenario=0;scenario<5;++scenario) {
    f=chosenFixture(); f->page.floors[1].cleared=true;
    s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f]; [s configure:Config()];
    [s start:Frame() time:1 selection:repeatSelection(s,3,2)]; Tick(s,f,1.3); Enter(s,f);
    if (scenario==0) {
        // Dungeon Clear alone followed by a list is insufficient for a repeat.
        f->battle.phase=28; f->automatic=false; Tick(s,f,5);
    } else if (scenario==1) {
        f->automatic=false; Tick(s,f,5);
    } else if (scenario==2) {
        f->page.scene=f->page.requestedScene=0; f->page.phase=81; f->page.result=40;
        f->page.resultDungeon=700; f->page.resultFloor=3; f->page.resultEntryHash[0]=8; Tick(s,f,5);
    } else {
        // The successful result can independently witness a missed last frame.
        Result(s,f,false);
        if (scenario==3) f->page.stamina=9;
    }
    f->page.scene=f->page.requestedScene=0; f->page.phase=18; f->page.menu=f->page.requestedMenu=30; Tick(s,f,8);
    Check([[s snapshot][@"completed"] intValue]==(scenario>=3 ? 1 : 0) && s.active==(scenario==4),
        "old Clear cannot count a failure, missing result or wrong result; native success still works without the terminal frame");
    if (scenario==4) [s stop:@"manual"];
}
for (unsigned scenario=0;scenario<3;++scenario) {
    f=chosenFixture(); f->page.floors[1].cleared=true;
    s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f]; [s configure:Config()];
    [s start:Frame() time:1 selection:repeatSelection(s,3,2)]; Tick(s,f,1.3); Enter(s,f); Result(s,f);
    f->page.phase=18; f->page.menu=f->page.requestedMenu=30; Tick(s,f,8);
    f->battle.phase=2;
    if (scenario==1) std::memset(f->battle.identity.entryHash,0,32);
    if (scenario==2) f->battle.identity.entryHash[0]=2;
    Enter(s,f,9);
    if (scenario==2) {
        f->page.scene=f->page.requestedScene=0; f->page.phase=81; f->page.result=40;
        // The result still carries entryHash=1 from the first battle.
        Tick(s,f,12);
    }
    Check(!s.active && f->starts==(scenario==2 ? 2u : 1u) && [[s snapshot][@"completed"] intValue]==1,
        "replayed or empty entry identity and a prior battle's result never authorize another completion");
}
{
    f=chosenFixture(); f->page.floors[1].cleared=true;
    s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f];
    NSMutableDictionary *config=[Config() mutableCopy]; config[@"stageProgression"]=@{@"sellDrops":@YES}; [s configure:config];
    [s start:Frame() time:1 selection:repeatSelection(s,3,2)]; Tick(s,f,1.3); Enter(s,f);
    f->page.sale.known=true; // First entry has nothing to sell.
    Result(s,f); f->page.phase=18; f->page.menu=f->page.requestedMenu=30; Tick(s,f,8);
    f->battle.phase=2; f->battle.identity.entryHash[0]=2; Enter(s,f,9);
    f->battle.phase=28; f->automatic=false; Tick(s,f,12);
    f->page.scene=f->page.requestedScene=0; f->page.phase=81; f->page.result=40;
    f->page.resultEntryHash[0]=2; f->page.sale={}; f->page.sale.known=f->page.sale.openReady=true;
    f->page.sale.count=1; f->page.sale.eligible=1; f->page.sale.drops[0]={2001,100,0,false};
    Tick(s,f,13); Tick(s,f,14.2);
    Check(f->actions.back()==PHStageSaleOpen && [[s snapshot][@"completed"] intValue]==1,
        "the repeated floor gets a new sale transaction instead of inheriting the prior no-sale receipt");
    f->page.phase=18; f->page.menu=f->page.requestedMenu=30; Tick(s,f,15);
    Check(!s.active && [[s snapshot][@"completed"] intValue]==1,"unfinished repeated sale cannot count or authorize another entry");
}
for (unsigned scenario=0;scenario<8;++scenario) {
    f=chosenFixture(); f->page.floors[1].cleared=true;
    s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f]; [s configure:Config()];
    [s start:Frame() time:1 selection:repeatSelection(s,3,2)]; Tick(s,f,1.3); Enter(s,f); Result(s,f);
    f->page.phase=18; f->page.menu=f->page.requestedMenu=29; f->page.dungeonsKnown=true;
    f->page.dungeonCount=1; f->page.dungeons[0]={700,9626,0,true}; Tick(s,f,8);
    const auto actions=f->actions.size(); PHBattleFrame frame=Frame();
    if (scenario==0) [s stop:@"manual stop between repeats"];
    if (scenario==1) f->page.dungeons[0].eligible=false;
    if (scenario==2) ++f->page.listFilter;
    if (scenario==3) f->page.blocked=true;
    if (scenario==4) f->page.inputQuiet=false;
    if (scenario==5) frame.ready=false;
    if (scenario==6) ++frame.epoch;
    if (scenario==7) ++f->page.deckBytes[0];
    [s beforeFrame:frame time:8.4]; [s finishNativeFrame]; Tick(s,f,9);
    Check(!s.active && f->actions.size()==actions && [[s snapshot][@"completed"] intValue]==1,
        "Stop, expiry, filter, modal, touch, background, login and deck changes cancel before reentering the parent");
}
{
    f=chosenFixture(); f->page.floors[1].cleared=true;
    s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f]; [s configure:Config()];
    [s start:Frame() time:1 selection:repeatSelection(s,3,1)]; Tick(s,f,1.3); Enter(s,f); Result(s,f);
    f->page.phase=18; f->page.menu=f->page.requestedMenu=30; Tick(s,f,8);
    Check(!s.active && [[s snapshot][@"completed"] intValue]==1,"one requested repeat stops at one successful run");
    [s start:Frame() time:9]; Tick(s,f,9.3);
    Check(f->actions.back()==PHStageSelectFloor && f->actionFloors.back()==7 && ![[s snapshot][@"repeatCount"] intValue],
        "a later ordinary Start forgets the prior repeat mode, target and count"); [s stop:@"done"];
}
std::printf("Special repeat session cases exercised: independent entries, finite count, parent return, sale, stale receipts and stops\n");
