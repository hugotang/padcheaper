// Source-only cases for applied entry teams and parent-list progression.
// Included inside stage_session_tests.mm's autoreleasepool; run with that suite.
    for (bool applied : {false,true}) {
        f=Fixture(); f->page.category=f->page.plannedEntryMode=12;
        f->battle.identity.entryMode=12;
        s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f];
        [s configure:applied ? AppliedConfig() : Config()]; [s start:Frame() time:1]; Tick(s,f,1.3);
        Check(s.active && f->actions==std::vector<PHStageAction>{PHStageSelectFloor},
            "direct uncleared Stage subfloor start accepts category12 with native or saved applied team");
        if (applied) { f->teamStatus=PHBattleEntryTeamReady; f->receipt=f->battle.identity; }
        Enter(s,f); Check(f->starts==1,"direct Stage start reaches the bound single-player Auto");
    }
    f=Fixture(); f->page.category=f->page.plannedEntryMode=12;
    s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f]; [s configure:AppliedConfig()];
    PHBattleFrame denied=Frame(); denied.policy.configured=true;
    denied.policy.modes.count=1; denied.policy.modes.values[0]=0;
    denied.policy.sources.count=denied.policy.multiplayer.count=1;
    [s start:denied time:1];
    Check(!s.active && f->actions.empty() && [[s snapshot][@"message"] containsString:@"入口允許"],
        "disallowed applied entry category fails before spending stamina");
    f=Fixture(); f->page.menu=f->page.requestedMenu=118; s=Start(f);
    Check(!s.active && [[s snapshot][@"startRead"] boolValue] && [[s snapshot][@"nativeMenu"] intValue]==118 &&
        [[s snapshot][@"message"] containsString:@"總清單"],"failed start keeps the actual page and actionable direction");
    f=Fixture(); f->page.menu=f->page.requestedMenu=40; s=Start(f);
    Check(!s.active && [[s snapshot][@"message"] containsString:@"助人選擇"],"helper page gets a specific back instruction");
    f=Fixture(); f->page.inputQuiet=false;
    s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f]; [s configure:Config()]; [s start:Frame() time:1];
    Check(s.active && f->actions.empty(),"Start finger release is awaited without a synthetic gesture");
    Tick(s,f,1.3); f->page.inputQuiet=true; Tick(s,f,1.5); Tick(s,f,1.8);
    Check(s.active && f->actions.size()==1,"quiet start resumes only on the original floor page");
    f=Fixture(); f->page.inputQuiet=false;
    s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f]; [s configure:Config()]; [s start:Frame() time:1]; Tick(s,f,4.1);
    Check(!s.active && f->actions.empty(),"holding Start indefinitely cannot retain authority");
    f=Fixture(); f->page.inputQuiet=false;
    s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f]; [s configure:Config()]; [s start:Frame() time:1];
    f->page.menu=f->page.requestedMenu=40; Tick(s,f,1.2);
    Check(!s.active && f->actions.empty(),"release wait cannot follow a manual page change");

    f=Fixture(); s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f];
    [s configure:AppliedConfig()]; [s start:Frame() time:1]; Tick(s,f,1.3); Enter(s,f);
    Check(s.active && !f->starts && f->teamChecks==1,"applied team waits before any battle Auto");
    f->teamStatus=PHBattleEntryTeamReady; f->receipt=f->battle.identity; f->receipt.entryHash[0]^=1; Tick(s,f,4.4);
    Check(!f->starts && s.active,"a successful old entry receipt cannot authorize this entry");
    f->receipt=f->battle.identity; Tick(s,f,4.8);
    Check(f->starts==1 && [[s snapshot][@"entryTeamConfirmed"] boolValue],"matching entry receipt starts Auto once");
    Result(s,f); f->page.phase=18; f->page.menu=f->page.requestedMenu=30;
    f->page.floors[1].cleared=true; f->page.floors[2].available=true; Tick(s,f,9);
    f->page.floor=9; f->page.menu=f->page.requestedMenu=40; Tick(s,f,10);
    f->page.menu=f->page.requestedMenu=77; Tick(s,f,11);
    f->page.scene=f->page.requestedScene=1; f->battle.phase=2; f->battle.identity.floor=9; ++f->battle.identity.entryHash[0]; Tick(s,f,12);
    Check(s.active && f->starts==1 && ![[s snapshot][@"entryTeamConfirmed"] boolValue],"next floor requires a new team receipt");
    f->receipt=f->battle.identity; Tick(s,f,12.3); Check(f->starts==2,"second independent applied entry starts once");
    for (unsigned scenario=0;scenario<4;++scenario) {
        f=Fixture(); s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f];
        [s configure:AppliedConfig()]; [s start:Frame() time:1]; Tick(s,f,1.3);
        if (scenario==0) { f->teamStatus=PHBattleEntryTeamRejected; Enter(s,f); }
        if (scenario==1) { [s stop:@"manual"]; Enter(s,f); }
        if (scenario==2) { NSMutableDictionary *c=[AppliedConfig() mutableCopy]; c[@"battle"]=@{@"autoApplyTeam":@NO}; [s configure:c]; Enter(s,f); }
        if (scenario==3) { Enter(s,f); Tick(s,f,64); }
        Check(!s.active && !f->starts,"failed, stopped, changed or missing entry application cannot start Auto");
    }
    f=Fixture(); f->rejectTeamConfig=true; s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f];
    [s configure:AppliedConfig()]; [s start:Frame() time:1]; Tick(s,f,1.3);
    Check(!s.active && f->actions.empty(),"mismatched automatic recipe rejects before navigation");
    f=Fixture(); s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f];
    [s configure:AppliedConfig()]; [s start:Frame() time:1]; Tick(s,f,1.3);
    f->page.floor=3; f->page.menu=f->page.requestedMenu=40; Tick(s,f,2);
    f->rejectTeamConfig=true; f->page.menu=f->page.requestedMenu=77; Tick(s,f,3);
    Check(!s.active && f->actions.size()==2,"lost entry-team readiness rejects immediately before Challenge");
    f=Fixture(); s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f];
    NSMutableDictionary *wrongTeam=[AppliedConfig() mutableCopy], *profiles=[wrongTeam[@"orbProfiles"] mutableCopy];
    NSMutableDictionary *profile=[profiles[@"profiles"][0] mutableCopy]; profile[@"team"]=@[@999,@0,@0,@0,@0,@0];
    profiles[@"profiles"]=@[profile]; wrongTeam[@"orbProfiles"]=profiles;
    [s configure:wrongTeam]; [s start:Frame() time:1]; Tick(s,f,1.3);
    Check(!s.active && f->actions.empty(),"known applied slot mismatch rejects before stamina or floor selection");

    for (uint16_t category : {0,1,2,12}) {
        const uint16_t parentMenu=category==1 ? 29 : category==2 ? 81 : 289;
        f=Fixture(); f->page.category=f->page.plannedEntryMode=category; f->battle.identity.entryMode=category;
        f->page.menu=f->page.requestedMenu=parentMenu;
        f->page.dungeonsKnown=true; f->page.dungeonCount=3; f->page.listFilter=9999;
        f->page.dungeons[0]={700,9626,0,true}; f->page.dungeons[1]={800,9627,1,true}; f->page.dungeons[2]={900,9628,1,true};
        s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f];
        NSMutableDictionary *allConfig=[Config() mutableCopy], *lib=[allConfig[@"orbProfiles"] mutableCopy];
        NSMutableDictionary *generic=[lib[@"profiles"][0] mutableCopy]; generic[@"dungeon"]=@0; lib[@"profiles"]=@[generic]; allConfig[@"orbProfiles"]=lib;
        [s configure:allConfig]; [s start:Frame() time:1]; Tick(s,f,1.3);
        Check(s.active && f->actions==std::vector<PHStageAction>{PHStageSelectDungeon} &&
            [[s snapshot][@"dungeonTarget"] intValue]==800,"parent list skips clear dungeons in canonical native order");
        Tick(s,f,1.6); Check(f->actions.size()==1,"pending parent selection is never resent");
        f->page.menu=f->page.requestedMenu=30; f->page.dungeon=800; f->page.floorCount=1;
        f->page.floors[0]={3,9626,false,true,true,10,{}}; Tick(s,f,1.9);
        f->battle.identity.dungeon=800; Enter(s,f,2.3);
        Check(f->starts==1,"selected parent flows through floor, helper and battle binding");
        f->battle.phase=28; Tick(s,f,5); f->page.scene=f->page.requestedScene=0;
        f->page.phase=81; f->page.result=40; f->page.resultDungeon=800; f->page.resultFloor=3;
        std::memcpy(f->page.resultEntryHash,f->battle.identity.entryHash,32); Tick(s,f,6); Tick(s,f,7.2);
        f->page.phase=18; f->page.menu=f->page.requestedMenu=30; f->page.floors[0].cleared=true; Tick(s,f,8);
        Tick(s,f,8.3); unsigned beforeReturn=unsigned(f->actions.size()); Tick(s,f,8.6);
        Check(s.active && f->actions.back()==PHStageReturnDungeons && f->actions.size()==beforeReturn,
            "all-clear floor uses one native Back only, then waits for its receipt");
        f->page.menu=f->page.requestedMenu=parentMenu; f->page.dungeons[1].unclearedFloors=0; Tick(s,f,9);
        Check(s.active && f->actions.back()==PHStageSelectDungeon && [[s snapshot][@"dungeonTarget"] intValue]==900 &&
            [[s snapshot][@"completedDungeons"] intValue]==1,"fresh Clear permits the next parent in the same category");
        f->page.menu=f->page.requestedMenu=30; f->page.dungeon=999; Tick(s,f,9.4);
        Check(!s.active,"an unexpected selected parent revokes progression before another entry");
    }
    f=Fixture(); f->page.menu=f->page.requestedMenu=289; f->page.dungeonsKnown=true;
    f->page.dungeonCount=2; f->page.dungeons[0]={700,9626,0,true}; f->page.dungeons[1]={800,9627,3,false}; s=Start(f);
    Check(!s.active && f->actions.empty(),"cleared or absent/unsupported parent rows cannot be entered");
    f=Fixture(); f->page.menu=f->page.requestedMenu=289; f->page.dungeonsKnown=true;
    f->page.dungeonCount=1; f->page.dungeons[0]={700,9626,1,true}; s=Start(f);
    f->page.inputQuiet=false; Tick(s,f,1.32); Check(!s.active,"parent list manual input revokes between observations");

    // Complete two independent parents with applied teams and native automatic
    // return. Each battle needs its own identity and its own successful receipt.
    f=Fixture(); f->page.category=f->page.plannedEntryMode=12;
    f->page.menu=f->page.requestedMenu=289; f->page.dungeonsKnown=true;
    f->page.dungeonCount=2; f->page.listFilter=9999;
    f->page.dungeons[0]={800,9626,1,true}; f->page.dungeons[1]={900,9627,1,true};
    s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f];
    NSMutableDictionary *both=[AppliedConfig() mutableCopy], *bothLib=[both[@"orbProfiles"] mutableCopy];
    NSMutableDictionary *any=[bothLib[@"profiles"][0] mutableCopy]; any[@"dungeon"]=@0;
    bothLib[@"profiles"]=@[any]; both[@"orbProfiles"]=bothLib;
    [s configure:both]; [s start:Frame() time:1]; Tick(s,f,1.3);
    for (unsigned pass=0;pass<2;++pass) {
        const double t=2+10*pass; const uint16_t dungeon=uint16_t(800+100*pass);
        f->page.menu=f->page.requestedMenu=30; f->page.dungeon=dungeon; f->page.floor=0;
        f->page.floorCount=1; f->page.floors[0]={3,9626,false,true,true,10,{}}; Tick(s,f,t);
        f->page.menu=f->page.requestedMenu=40; f->page.floor=3; Tick(s,f,t+1);
        f->page.menu=f->page.requestedMenu=77; Tick(s,f,t+2);
        f->page.scene=f->page.requestedScene=1; f->battle.phase=2;
        f->battle.identity.dungeon=dungeon; f->battle.identity.floor=3; f->battle.identity.entryMode=12;
        f->battle.identity.entryHash[0]=uint8_t(pass+2);
        f->teamStatus=PHBattleEntryTeamReady; Tick(s,f,t+3);
        Check(f->starts==pass && s.active,"new parent cannot borrow the previous parent's applied-team receipt");
        f->receipt=f->battle.identity; Tick(s,f,t+3.3); Check(f->starts==pass+1,"new parent Auto starts after its own receipt");
        f->battle.phase=28; Tick(s,f,t+4);
        f->page.scene=f->page.requestedScene=0; f->page.phase=81; f->page.result=40;
        f->page.resultDungeon=dungeon; f->page.resultFloor=3;
        std::memcpy(f->page.resultEntryHash,f->battle.identity.entryHash,32); Tick(s,f,t+5); Tick(s,f,t+6.2);
        f->page.phase=18; f->page.menu=f->page.requestedMenu=289;
        Tick(s,f,t+6.5); Check([[s snapshot][@"completed"] unsignedIntValue]==pass,"parent return still waits for fresh floor Clear");
        f->page.floors[0].cleared=true; f->page.dungeons[pass].unclearedFloors=0;
        Tick(s,f,t+7); Tick(s,f,t+7.3);
    }
    Check(!s.active && [[s snapshot][@"phase"] isEqual:@"complete"] && [[s snapshot][@"completed"] intValue]==2 &&
        [[s snapshot][@"completedDungeons"] intValue]==2 && f->starts==2 && f->actions.size()==10,
        "two parents finish in the same Stage list without a redundant Back, repeated entry or borrowed receipt");
    f->page.menu=f->page.requestedMenu=40; [s start:Frame() time:23];
    Check(!s.active && [[s snapshot][@"completed"] intValue]==0 && [[s snapshot][@"history"] count]==0 &&
        [[s snapshot][@"nativeMenu"] intValue]==40 && [[s snapshot][@"phase"] isEqual:@"idle"],
        "failed new start retains fresh page diagnostics rather than a previous successful run");

    for (unsigned scenario=0;scenario<3;++scenario) {
        f=Fixture(); f->page.menu=f->page.requestedMenu=289; f->page.dungeonsKnown=true; f->page.listFilter=9999;
        f->page.dungeonCount=1; f->page.dungeons[0]={700,9626,1,true}; s=Start(f);
        f->page.menu=f->page.requestedMenu=30; f->page.floors[1].cleared=f->page.floors[2].cleared=true; Tick(s,f,2);
        Tick(s,f,2.3);
        const auto actions=f->actions;
        if (scenario==0) { Tick(s,f,64); }
        else { f->page.menu=f->page.requestedMenu=289; f->page.dungeons[0].unclearedFloors=0;
            if (scenario==1) f->page.listFilter=5; else f->page.dungeons[0].unclearedFloors=1;
            Tick(s,f,3); }
        Check(!s.active && f->actions==actions,"return timeout, filter change or regressed Clear stops without repeated navigation");
    }
