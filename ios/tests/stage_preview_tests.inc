// Preview must never prime navigation, a team transaction or a sale basket.
{
    StageFake *previewFake=Fixture();
    PHStageSession *previewSession=[[PHStageSession alloc] initWithEngine:previewFake battle:previewFake teams:previewFake];
    [previewSession configure:Config()];
    NSDictionary *before=[previewSession snapshot];
    NSDictionary *preview=[previewSession preview:Frame()];
    Check([preview[@"canStart"] boolValue] && [preview[@"scope"] containsString:@"僅本地下城 #700"],
        "preview describes the current subfloor scope");
    Check([[previewSession snapshot] isEqual:before] && previewFake->actions.empty() &&
        !previewFake->teamPreparations && !previewFake->starts && !previewFake->cancels,
        "read-only preview preserves run state, history, input and team preparation");
    previewFake->page.menu=previewFake->page.requestedMenu=289; previewFake->page.category=12;
    previewFake->page.dungeonsKnown=true; previewFake->page.dungeonCount=1;
    previewFake->page.dungeons[0]={700,9626,2,true}; previewFake->page.listFilter=9999;
    preview=[previewSession preview:Frame()];
    Check([preview[@"canStart"] boolValue] && [preview[@"scope"] containsString:@"ALL"],
        "preview rereads live parent scope without reusing a prior subfloor");
    previewFake->page.listFilter=3;
    Check([[[previewSession preview:Frame()] objectForKey:@"scope"] containsString:@"Stage 3"],
        "preview follows the current native filter");
    previewFake->unreadable=true;
    preview=[previewSession preview:Frame()];
    Check(![preview[@"canStart"] boolValue] && ![preview[@"scope"] containsString:@"Stage 3"],
        "unreadable preview discards stale scope");
    previewFake->unreadable=false;
    previewFake->page.dungeons[0].unclearedFloors=0;
    Check(![[previewSession preview:Frame()][@"canStart"] boolValue],"all-clear list does not offer a new run");
    previewFake->page.dungeons[0].unclearedFloors=1;
    NSMutableDictionary *config=[Config() mutableCopy]; config[@"stageProgression"]=@{@"autoTeams":@YES};
    [previewSession configure:config]; preview=[previewSession preview:Frame()];
    Check(![preview[@"canStart"] boolValue] && [preview[@"destination"] isEqual:@"settings"],
        "automatic Stage teams expose missing switches without enabling them");
    PHBattleFrame disabled=Frame(); disabled.enabled=false;
    Check(![[previewSession preview:disabled][@"canStart"] boolValue],"master-off preview cannot arm input");
    const unsigned reads=previewFake->reads;
    previewFake->inputStaged=true;
    Check(![[previewSession preview:Frame()][@"canStart"] boolValue] && previewFake->reads==reads,
        "preview never reads across a held native input lease");
    previewFake->inputStaged=false; previewFake->battleInputFault=true;
    Check(![[previewSession preview:Frame()][@"canStart"] boolValue] && previewFake->reads==reads,
        "preview refuses unresolved battle input without reading");
    previewFake->battleInputFault=false;
    [previewSession configure:Config()];
    previewFake->page.menu=previewFake->page.requestedMenu=30; previewFake->page.category=0;
    previewFake->page.dungeon=701;
    preview=[previewSession preview:Frame()];
    Check(![preview[@"canStart"] boolValue] && [preview[@"destination"] isEqual:@"orbs"],
        "missing strategy identifies the settings destination");
    previewFake->page.dungeon=700;
    Check([[previewSession preview:Frame()][@"canStart"] boolValue],"matching strategy enables only the explicit start");
    previewFake->page.menu=previewFake->page.requestedMenu=40;
    [previewSession start:Frame() time:1];
    Check(!previewSession.active && previewFake->actions.empty(),"Start rereads a page changed after successful preview");
    previewFake->page.menu=previewFake->page.requestedMenu=30;
    [previewSession start:Frame() time:2];
    const unsigned activeReads=previewFake->reads;
    before=[previewSession snapshot];
    Check(![[previewSession preview:Frame()][@"canStart"] boolValue] && previewFake->reads==activeReads &&
        [[previewSession snapshot] isEqual:before],"active preview does not replace bound scope or mutate a run");
}
