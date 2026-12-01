// Authored regression cases; executed only by an explicitly requested suite.
auto teamConfig=[] {
    NSMutableDictionary *c=[AppliedConfig() mutableCopy];
    c[@"stageProgression"]=@{@"autoTeams":@YES,@"sellDrops":@NO}; return c;
};
for (unsigned group=1;group<=5;++group) for (unsigned index : {1u,2u,3u,10u}) {
    f=Fixture(); f->page.category=f->page.plannedEntryMode=12;
    f->page.stageRouteKnown=true; f->page.stageGroup=group; f->page.stageIndex=index;
    f->battle.identity.entryMode=12;
    s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f]; [s configure:teamConfig()];
    [s start:Frame() time:1]; Tick(s,f,1.3);
    const bool breath=group<4 || (group==4 && index<=2);
    Check(s.active && f->teamPreparations==1 && f->stageLoadouts[0].bodyNumber==(breath ? 4070 : 12960),
        "Stage metadata selects the correct built-in complete recipe before floor selection");
    for (unsigned slot=0;slot<6;++slot) {
        const auto &body=f->stageLoadouts[slot];
        Check(body.latentCount==6,"Stage r2 fills all six body latent slots before the entry transaction");
        for (unsigned latent=0;latent<6;++latent)
            Check(body.latents[latent]==11,"Stage r2 passes skill delay resistance through the complete loadout");
    }
    f->teamStatus=PHBattleEntryTeamReady; f->receipt=f->battle.identity; Enter(s,f);
    Check(f->starts==1 && f->skillsOnly==breath && f->stageProfile &&
        PHOrbProfilesValid(@{@"schema":@1,@"selected":f->stageProfile[@"id"],@"autoSelect":@NO,@"profiles":@[f->stageProfile]}),
        "entry receipt and matching immutable skill profile are required together");
    [s stop:@"stop mapped run"];
    Check(f->teamClears==1 && !f->clearedPendingEntry,"stopping the battle clears the temporary recipe");
}
for (unsigned scenario=0;scenario<4;++scenario) {
    f=Fixture(); f->page.category=f->page.plannedEntryMode=12;
    f->page.stageRouteKnown=scenario!=0; f->page.stageGroup=scenario==1 ? 6 : 4; f->page.stageIndex=3;
    f->battle.identity.entryMode=12;
    s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f]; [s configure:teamConfig()];
    [s start:Frame() time:1]; Tick(s,f,1.3);
    if (scenario==2) {
        f->page.floor=3; f->page.menu=f->page.requestedMenu=40; Tick(s,f,2);
        f->page.menu=f->page.requestedMenu=77; ++f->page.stageIndex; Tick(s,f,3);
    }
    if (scenario==3) {
        f->page.floor=3; f->page.menu=f->page.requestedMenu=40; Tick(s,f,2);
        f->page.menu=f->page.requestedMenu=77; Tick(s,f,3); [s stop:@"stop loading"];
        Check(f->clearedPendingEntry,"Stop after Challenge revokes the pending Stage team application");
    }
    Check(!s.active && !f->starts,"unknown Stage, missing arena plan, changed metadata and Stop do not start Auto");
}
f=Fixture(); f->page.category=f->page.plannedEntryMode=12;
f->page.stageRouteKnown=true; f->page.stageGroup=6; f->page.stageIndex=1; f->battle.identity.entryMode=12;
NSMutableDictionary *arena=[PHStageGuideProfile(NO) mutableCopy]; arena[@"id"]=@"arena-specific";
arena[@"dungeon"]=@700; arena[@"floor"]=@3;
NSMutableDictionary *mapped=teamConfig(); mapped[@"orbProfiles"]=@{@"schema":@1,@"selected":arena[@"id"],@"autoSelect":@NO,@"profiles":@[arena]};
s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f]; [s configure:mapped]; [s start:Frame() time:1]; Tick(s,f,1.3);
f->teamStatus=PHBattleEntryTeamReady; f->receipt=f->battle.identity; Enter(s,f);
Check(s.active && [f->stageProfile[@"id"] isEqual:@"arena-specific"] && !f->skillsOnly,
    "arena selects an explicitly scoped full plan instead of a generic preset");
f=Fixture(); f->page.category=f->page.plannedEntryMode=12; f->page.stageRouteKnown=true;
f->page.stageGroup=4; f->page.stageIndex=2; f->deferred=true;
s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f]; [s configure:teamConfig()]; [s start:Frame() time:1];
Tick(s,f,1.3); Tick(s,f,1.6); Tick(s,f,1.9);
Check(f->teamPreparations==1 && f->actions.empty(),"scroll deferrals do not rebind or restart Stage preparation");
[s stop:@"end deferred case"];
// The boundary is canonical floor ordinal, never its numeric ID or screen row.
for (unsigned ordinal : {4u,5u}) {
    f=Fixture(); f->page.category=f->page.plannedEntryMode=12;
    f->page.stageRouteKnown=true; f->page.stageGroup=4; f->page.stageIndex=2; f->page.floorCount=5;
    for (unsigned i=0;i<5;++i) f->page.floors[i]={uint16_t(20-i),uint16_t(9630-i),i+1<ordinal,true,true,0,{}};
    s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f]; [s configure:teamConfig()];
    [s start:Frame() time:1]; Tick(s,f,1.3);
    Check(s.active && f->stageLoadouts[0].bodyNumber==(ordinal==4 ? 4070 : 12960) &&
        [[s snapshot][@"stageOrdinal"] unsignedIntValue]==ordinal,
        "4-2-4 uses breath and ten-wave 4-2-5 switches to the light team");
    [s stop:@"boundary case"];
}
for (unsigned scenario=0;scenario<3;++scenario) {
    f=Fixture(); f->page.category=f->page.plannedEntryMode=12;
    f->page.stageRouteKnown=true; f->page.stageGroup=6; f->page.stageIndex=1;
    NSMutableDictionary *generic=[arena mutableCopy]; generic[@"id"]=@"arena-generic"; generic[@"floor"]=@0;
    NSMutableDictionary *duplicate=[arena mutableCopy]; duplicate[@"id"]=@"arena-duplicate";
    mapped=teamConfig(); mapped[@"orbProfiles"]=@{@"schema":@1,@"selected":generic[@"id"],@"autoSelect":@NO,
        @"profiles":scenario==0 ? @[generic,arena] : scenario==1 ? @[generic,arena,duplicate] : @[generic]};
    if (scenario==2) generic[@"dungeon"]=@701;
    s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f]; [s configure:mapped];
    [s start:Frame() time:1]; Tick(s,f,1.3);
    Check(s.active==(scenario==0) && (scenario!=0 || [[s snapshot][@"stageProfile"] isEqual:@"arena-specific"]),
        "exact-floor full plan outranks dungeon scope, while ambiguity or wrong dungeon stops before selection");
    [s stop:@"plan selection case"];
}
f=Fixture(); f->page.category=f->page.plannedEntryMode=12; f->page.stageRouteKnown=true;
f->page.stageGroup=4; f->page.stageIndex=2; f->deferred=true;
s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f]; [s configure:teamConfig()];
[s start:Frame() time:1]; Tick(s,f,1.3); f->page.floors[1].cleared=true; f->page.floors[2].available=true; Tick(s,f,1.6);
Check(!s.active && f->teamClears==1 && !f->actions.size(),"changed target while scrolling revokes the prepared recipe");
