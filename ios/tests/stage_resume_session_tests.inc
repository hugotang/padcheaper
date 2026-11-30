// A stopped Stage run resumes only on a new explicit request, retaining its
// result/navigation scope without another entry or team transaction.
for (unsigned scenario=0;scenario<12;++scenario) {
    f=Fixture(); f->page.category=f->page.plannedEntryMode=12;
    f->page.stageRouteKnown=true; f->page.stageGroup=5; f->page.stageIndex=4;
    f->battle.identity.entryMode=12;
    NSMutableDictionary *config=[AppliedConfig() mutableCopy];
    config[@"stageProgression"]=@{@"autoTeams":@YES,@"sellDrops":@(scenario==11)};
    s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f];
    [s configure:config]; [s start:Frame() time:1]; Tick(s,f,1.3);
    f->teamStatus=PHBattleEntryTeamReady; f->receipt=f->battle.identity; Enter(s,f);
    Check(s.active && f->starts==1,"resume fixture enters the selected Stage exactly once");
    f->battleStopReason=@"B6 · 測試解吸收技能充能 2／CD 3";
    f->automatic=false; Tick(s,f,5);
    Check(!s.active && [[s snapshot][@"resumeAvailable"] boolValue],"solver stop retains an explicit resume opportunity");
    Check([[s snapshot][@"message"] containsString:f->battleStopReason] && [[s snapshot][@"lastStopReason"] isEqual:[s snapshot][@"message"]],
        "Stage retains the bound battle cause for the panel instead of a generic Auto stopped notice");
    f->battle.wave=4; Tick(s,f,6);
    Check(!s.active && !f->automatic && !f->resumes,"manual floor clear never restarts Auto by itself");
    if (scenario==1) ++f->battle.identity.entryHash[0];
    if (scenario==2) f->rejectStrategy=true;
    if (scenario==3) f->page.deckBytes[0]^=1;
    if (scenario==4) f->page.inputQuiet=false;
    if (scenario==5) f->battleInputFault=true;
    if (scenario==6) f->battle.automation.busy=true;
    if (scenario==7) { config[@"stageProgression"]=@{@"autoTeams":@YES,@"sellDrops":@YES}; [s configure:config]; }
    if (scenario==8) f->battle.phase=28;
    if (scenario==9) f->battle.identity.multiplayer=1;
    if (scenario==10) f->unreadable=true;
    NSDictionary *before=[s snapshot], *preview=[s preview:Frame()];
    Check([[s snapshot] isEqual:before] && f->teamPreparations==1 && f->actions.size()==3,
        "resume preview is read-only and does not reapply a team or reenter");
    const bool expected=scenario==0 || scenario==11;
    Check([preview[@"canStart"] boolValue]==expected,"resume preview checks current entry, input, configuration and battle gates");
    if (scenario==11) [s start:Frame() time:7];
    else [s resume:Frame() time:7];
    if (!expected) Check([[s snapshot][@"lastStopReason"] containsString:f->battleStopReason],"a refused resume never erases the last stop cause");
    Check(s.active==expected && f->resumes==unsigned(expected) && f->starts==1 &&
        f->teamPreparations==1 && f->actions.size()==3,"explicit Start/Auto resumes only the original battle with no entry mutation");
    if (expected) {
        Check([[s snapshot][@"sellDrops"] boolValue]==(scenario==11) && [[s snapshot][@"resumes"] unsignedIntValue]==1,
            "resume retains the original sale preference and records the explicit resumption");
        if (scenario==11) {
            // An all-material result still passes through the retained sale
            // policy, then Next without selecting any preserved monster.
            f->page.sale.known=f->page.sale.openReady=true;
            f->page.sale.count=1; f->page.sale.keptEvolution=f->page.sale.keptStackable=1;
            f->page.sale.drops[0]={1001,100,0,false};
        }
        f->battle.phase=28; f->automatic=false; Tick(s,f,8);
        f->page.scene=f->page.requestedScene=0; f->page.phase=81; f->page.result=40;
        f->page.resultDungeon=700; f->page.resultFloor=3;
        std::memcpy(f->page.resultEntryHash,f->battle.identity.entryHash,32);
        Tick(s,f,9); Tick(s,f,10.2);
        Check(s.active && f->actions.back()==PHStageResult,"resumed run keeps result-page authority for its original entry");
        f->page.phase=18; f->page.menu=f->page.requestedMenu=30;
        f->page.floors[1].cleared=true; f->page.floors[2].available=true; Tick(s,f,11);
        Check([[s snapshot][@"completed"] unsignedIntValue]==1 && f->actions.back()==PHStageSelectFloor &&
            f->teamPreparations==2,"fresh Clear after resume continues the original range and prepares only the next entry");
    }
    [s stop:@"end resume fixture"];
}
std::puts("Stage resume session cases exercised: 12 explicit-resume, refusal, preserved sale, results and Clear scenarios");
