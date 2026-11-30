auto specialFixture=[] {
    StageFake *fixture=Fixture(); fixture->page.category=fixture->page.plannedEntryMode=1;
    fixture->battle.identity.entryMode=1; return fixture;
};
auto specialConfig=[] {
    NSMutableDictionary *config=[AppliedConfig() mutableCopy];
    NSMutableDictionary *plan=[PHStageGuideProfile(NO) mutableCopy];
    plan[@"id"]=@"special-selected"; plan[@"name"]=@"Special plan"; plan[@"formationID"]=@"linked";
    NSMutableDictionary *linked=[plan[@"formation"] mutableCopy]; linked[@"title"]=@"Special linked team";
    NSMutableArray *slots=[linked[@"slots"] mutableCopy]; NSMutableDictionary *slot=[slots[0] mutableCopy];
    NSMutableDictionary *body=[slot[@"body"] mutableCopy]; body[@"level"]=@119;
    slot[@"body"]=body; slots[0]=slot; linked[@"slots"]=slots;
    NSDictionary *other=config[@"formations"][@"teams"][0];
    config[@"formations"]=@{@"schema":@1,@"selected":other[@"id"],@"teams":@[other,@{@"id":@"linked",@"team":linked}]};
    config[@"orbProfiles"]=@{@"schema":@1,@"selected":plan[@"id"],@"autoSelect":@YES,@"profiles":@[Config()[@"orbProfiles"][@"profiles"][0],plan]};
    config[@"stageProgression"]=@{@"autoTeams":@YES,@"sellDrops":@NO};
    return config;
};
for (bool guideOn : {false,true}) {
    f=specialFixture(); s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f];
    NSMutableDictionary *config=specialConfig(); config[@"stageProgression"]=@{@"autoTeams":@(guideOn)};
    [s configure:config]; NSDictionary *preview=[s preview:Frame()];
    Check([preview[@"canStart"] boolValue] && [preview[@"scope"] containsString:@"Special"] &&
        [preview[@"message"] containsString:@"Special linked team"] && !f->teamPreparations && f->actions.empty(),
        "Special preview names the linked team, not the selected formation or the built-in guide, and never prepares an entry");
    [s start:Frame() time:1]; f->deferred=true; Tick(s,f,1.3); f->deferred=false; Tick(s,f,1.6);
    Check(f->teamPreparations==1 && f->stageLoadouts[0].bodyNumber==12960 && f->stageLoadouts[0].level==119 &&
        ![[s snapshot][@"autoTeams"] boolValue] && ![[s snapshot][@"skillsOnly"] boolValue],
        "Special pins updated training by formation ID just once even when scrolling or Stage guides are enabled");
    f->teamStatus=PHBattleEntryTeamReady; f->receipt=f->battle.identity; ++f->receipt.entryHash[0]; Enter(s,f);
    Check(!f->starts && s.active,"stale Special entry receipt cannot authorize the strategy");
    f->receipt=f->battle.identity; Tick(s,f,4.4);
    Check(f->starts==1 && [f->stageProfile[@"id"] isEqual:@"special-selected"] &&
        [f->stageProfile[@"formation"][@"title"] isEqual:@"Special linked team"],
        "the selected Special plan reaches Auto even when another strategy has more specific scope");
    Result(s,f); f->page.phase=18; f->page.menu=f->page.requestedMenu=30; Tick(s,f,8);
    Check(f->teamPreparations==1 && ![[s snapshot][@"completed"] unsignedIntValue],"Special waits for the new native Clear");
    f->page.floors[1].cleared=true; f->page.floors[2].available=true; Tick(s,f,8.4);
    Check(f->teamPreparations==2 && f->teamClears==1 && [[s snapshot][@"floor"] unsignedIntValue]==9,
        "fresh Clear retires the first entry and prepares the same selected Special team for the next floor");
    f->page.floor=9; f->page.menu=f->page.requestedMenu=40; Tick(s,f,9);
    f->page.menu=f->page.requestedMenu=77; Tick(s,f,10); [s stop:@"Stop after Special Challenge"];
    Check(f->teamClears==2 && f->clearedPendingEntry && f->starts==1,"Stop after Challenge suppresses fallback to an unrelated saved team");
    f->page.category=f->page.plannedEntryMode=12; f->page.menu=f->page.requestedMenu=30;
    f->page.stageRouteKnown=true; f->page.stageGroup=1; f->page.stageIndex=1; [s start:Frame() time:11]; Tick(s,f,11.3);
    Check([[s snapshot][@"autoTeams"] boolValue]==guideOn && (!guideOn || f->stageLoadouts[0].bodyNumber==4070),
        "returning to Stage uses the original guide preference"); [s stop:@"done"];
}
for (unsigned scenario=0;scenario<7;++scenario) {
    f=specialFixture(); s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f];
    NSMutableDictionary *config=specialConfig(), *library=[config[@"orbProfiles"] mutableCopy];
    NSMutableDictionary *selected=[library[@"profiles"][1] mutableCopy];
    if (scenario==0) library[@"selected"]=@"";
    if (scenario==1) selected[@"formationID"]=@"deleted";
    if (scenario==2) selected[@"formationID"]=config[@"formations"][@"selected"];
    if (scenario==3) selected[@"dungeon"]=@701;
    if (scenario==4) { selected[@"dungeon"]=@700; selected[@"floor"]=@9; }
    if (scenario==5) config[@"battle"]=@{@"autoApplyTeam":@NO};
    if (scenario==6) f->rejectTeamConfig=true;
    library[@"profiles"]=@[library[@"profiles"][0],selected]; config[@"orbProfiles"]=library;
    [s configure:config]; NSDictionary *preview=[s preview:Frame()]; [s start:Frame() time:1]; Tick(s,f,1.3);
    Check(![preview[@"canStart"] boolValue] && !s.active && f->actions.empty() && !f->teamPreparations,
        "missing selection, invalid link, wrong scope, disabled or unready replacement refuses before any navigation");
}
for (unsigned scenario=0;scenario<4;++scenario) {
    f=specialFixture(); s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f];
    NSMutableDictionary *config=[Config() mutableCopy]; config[@"stageProgression"]=@{@"autoTeams":@YES};
    [s configure:config]; [s start:Frame() time:1]; Tick(s,f,1.3);
    if (scenario==1) f->page.entrySource=1;
    if (scenario==2) f->battle.identity.entryMode=0;
    if (scenario==3) f->rejectStrategy=true;
    Enter(s,f);
    Check(!f->teamPreparations && !f->teamChecks && (scenario ? !s.active && !f->starts :
        s.active && f->starts==1 && [f->stageProfile[@"id"] isEqual:@"stage"]),
        "native Special team uses only the selected strategy and rejects other sources, modes and actual team mismatches");
    if (scenario==1) Check(f->actions.size()==2,"wrong Special source never presses Challenge");
    [s stop:@"done"];
}
for (bool wrongTeam : {false,true}) {
    f=specialFixture(); s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f];
    NSMutableDictionary *config=[AppliedConfig() mutableCopy], *library=[config[@"orbProfiles"] mutableCopy];
    NSMutableDictionary *selected=[library[@"profiles"][0] mutableCopy];
    selected[@"team"]=@[wrongTeam ? @999 : @200,@0,@0,@0,@0,@0]; library[@"profiles"]=@[selected]; config[@"orbProfiles"]=library;
    [s configure:config]; NSDictionary *preview=[s preview:Frame()]; [s start:Frame() time:1]; Tick(s,f,1.3);
    f->teamStatus=PHBattleEntryTeamReady; f->receipt=f->battle.identity; Enter(s,f);
    Check([preview[@"canStart"] boolValue]==!wrongTeam && !f->teamPreparations && (wrongTeam ?
        !s.active && f->actions.empty() : f->starts==1 && f->teamChecks==1 && [f->stageProfile[@"id"] isEqual:selected[@"id"]]),
        "a role-only strategy uses the saved automatic team only after checking known members and the fresh receipt");
    [s stop:@"done"];
}
for (bool changedFilter : {false,true}) {
    f=specialFixture(); s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f];
    f->page.menu=f->page.requestedMenu=29; f->page.dungeonsKnown=true; f->page.dungeonCount=1; f->page.listFilter=9999;
    f->page.dungeons[0]={700,9626,1,true}; [s configure:Config()]; [s start:Frame() time:1]; Tick(s,f,1.3);
    f->page.menu=f->page.requestedMenu=30; if (changedFilter) f->page.listFilter=100;
    else { f->page.floors[1].cleared=f->page.floors[2].cleared=true; }
    Tick(s,f,2);
    if (!changedFilter) {
        f->page.menu=f->page.requestedMenu=29; f->page.dungeons[0]={701,9626,1,true}; Tick(s,f,3);
    }
    Check(!s.active && f->actions==std::vector<PHStageAction>{PHStageSelectDungeon},
        "neither a changed Special filter nor the next dungeon outside the selected strategy permits another tap");
}
