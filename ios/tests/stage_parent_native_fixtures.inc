// Synthetic native data for the parent route and direct Stage floor route.
static void ClearFloor(uint16_t dungeon,uint16_t floor,unsigned record=0) {
    const uintptr_t save=Header+PHSaveRVA, p=save+PHMusicClearRecordsOffset+12u*record;
    uint16_t previous=0;
    Read(save+PHMusicClearBucketsOffset+2u*uint8_t(unsigned(dungeon)*floor),previous);
    Put<uint16_t>(p,previous); Put<uint16_t>(p+2,dungeon); Put<uint16_t>(p+4,floor); Put<uint8_t>(p+8,2);
    Put<uint16_t>(save+PHMusicClearBucketsOffset+2u*uint8_t(unsigned(dungeon)*floor),uint16_t(record));
}
static void SeedParents(uint16_t category=12) {
    Seed(); const uintptr_t save=Header+PHSaveRVA, window=Objects+1600;
    const uint16_t menuID=category==1 ? 29 : category==2 ? 81 : 289;
    Put<uint32_t>(Menu+7644,menuID); Put<uint32_t>(Menu+7648,menuID);
    Put<uint16_t>(Menu+7756,category); Put<uint16_t>(Menu+7760,0); Put<uint8_t>(Menu+7713,0);
    Put<uintptr_t>(Objects+24,Header+PHStageDungeonsHandlerRVA);
    Put<uintptr_t>(Header+PHStageDungeonsHandlerRVA,Header+PHStageDungeonsVtableRVA);
    Put<uint16_t>(Header+PHStageDungeonsHandlerRVA+632,category);
    Put<uintptr_t>(Header+PHStageDungeonsHandlerRVA+640,window);
    Put<uint32_t>(window+344,1); Put<float>(window+364,1);
    Put<uint16_t>(save+PHStageListFilterOffset+2u*category,9999);
    Put<uint16_t>(Menu+42958+8u*category,0); Put<uint16_t>(Menu+42960+8u*category,3);
    Put<uint16_t>(Menu+10188,3); Put<uint32_t>(save+PHStageParentCountOffset,3);
    std::memset(reinterpret_cast<void *>(save+PHStageParentBucketsOffset),0xff,2048);
    // Native renders reverse order, while action IDs refer to canonical order.
    Put<uintptr_t>(window+416,Objects+2800);
    for (unsigned i=0;i<3;++i) {
        const uint16_t id=uint16_t(700+100*i);
        const uintptr_t parent=save+PHStageParentsOffset+84u*i, part=Objects+2400+200u*i;
        Put<uint16_t>(Menu+10190+2u*i,id); Put<uint32_t>(save+PHStageParentBucketsOffset+4u*(id&511u),i);
        Put<uint16_t>(parent+30,id); Put<uint32_t>(parent+20,UINT32_MAX);
        Put<uint8_t>(parent+34,category==2 ? 5 : uint8_t(category));
        Put<uint8_t>(parent+7,1);
        Put<uint16_t>(parent+36,1); Put<uint16_t>(parent+38,uint16_t(i));
        Put<uint16_t>(save+PHStageFloorsOffset+220u*i+18,3);
        Put<uint16_t>(save+PHStageFloorsOffset+220u*i+22,1);
        Put<uintptr_t>(part,Header+PHStageDungeonButtonVtableRVA);
        Put<uint16_t>(part+42,uint16_t(9626+i)); Put<uintptr_t>(part+64,window);
        Put<float>(part+24,540); Put<float>(part+28,80); Put<float>(part+20,-160);
        Put<int8_t>(part+79,0); Put<uint32_t>(part+88,category);
        Put<uintptr_t>(part+8,i ? part-200 : 0);
    }
    ClearFloor(700,3);
}
static void SeedSpecialFloor(uint8_t kind) {
    Seed(); const uintptr_t parent=Header+PHSaveRVA+PHStageParentsOffset;
    Put<uint16_t>(Menu+7756,1); Put<uint8_t>(parent+7,1); Put<uint8_t>(parent+34,kind);
    Put<uint16_t>(Menu+42966,0); Put<uint16_t>(Menu+42968,1);
    Put<uint16_t>(Menu+10188,1); Put<uint16_t>(Menu+10190,700);
}
static void StageParentNativeCases() {
    NSString *reason=nil; PHStageState s{}, bad{}; id<PHStageEngine> engine;
    const uintptr_t save=Header+PHSaveRVA, window=Objects+1600;
    for (uint16_t category : {0,1,2,12}) {
        SeedParents(category); engine=PHCreateStageEngine(); s=ReadPage(engine);
        Check(PHStageDungeonPage(s) && s.window==window && PHStageNextDungeon(s)==800 && !costs,
            "separate parent window skips Clear rows without calling stamina or depending on floor operation20");
        const auto original=input;
        invisible=true;
        Check([engine perform:PHStageSelectDungeon floor:800 expected:&s reason:&reason]==PHStageActionDeferred && scrolls==1 && !writes,
            "parent row offscreen scrolls using the actual native button");
        s=ReadPage(engine);
        Check([engine perform:PHStageSelectDungeon floor:800 expected:&s reason:&reason]==PHStageActionSent,
            "normal, Special, technical kind5 and Stage parents use their rendered action");
        Check([engine finishInput:&reason] && [engine continueInput:Frame() reason:&reason] && [engine inputStaged] &&
            [engine finishInput:&reason] && writes==4 && input==original,
            "parent selection sends one paired gesture and restores the real manager");
    }
    SeedParents(); engine=PHCreateStageEngine();
    Put<uint16_t>(save+PHStageListFilterOffset+24,5);
    Put<uintptr_t>(Objects+2800+8,Objects+2400); s=ReadPage(engine);
    Check(PHStageNextDungeon(s)==900 && !s.dungeons[1].eligible && s.listFilter==5,
        "an ALL/Stage filter excludes absent rows without inventing a selection");
    SeedParents(); engine=PHCreateStageEngine(); Put<uint16_t>(Objects+2600+84,2); s=ReadPage(engine);
    Check(PHStageNextDungeon(s)==900,"disabled parent row is ineligible");
    SeedParents(); engine=PHCreateStageEngine(); Put<float>(Objects+2600+36,18000); Put<float>(Objects+2600+20,-18000);
    s=ReadPage(engine); invisible=true;
    Check([engine perform:PHStageSelectDungeon floor:800 expected:&s reason:&reason]==PHStageActionDeferred && scrolls==1 && !writes,
        "long ALL list permits distant finite row centres and uses native scroll before any tap");
    SeedParents(); engine=PHCreateStageEngine(); Put<uint32_t>(save+PHStageParentsOffset+84+12,1); s=ReadPage(engine);
    Check(PHStageNextDungeon(s)==900,"special redirect menu288 parent is not entered");
    SeedParents(); engine=PHCreateStageEngine(); Put<uint8_t>(save+PHStageParentsOffset+84+10,1); s=ReadPage(engine);
    Check(PHStageNextDungeon(s)==900,"native hidden parent is not entered");
    for (unsigned scenario=0;scenario<7;++scenario) {
        SeedParents(); engine=PHCreateStageEngine();
        if (scenario==0) Put<uintptr_t>(Objects+2400+8,Objects+2800);
        if (scenario==1) Put<uintptr_t>(Objects+2600+64,Objects+256);
        if (scenario==2) Put<uint16_t>(Objects+2600+42,9628);
        if (scenario==3) Put<uint16_t>(Menu+10192,700);
        if (scenario==4) Put<uint16_t>(Header+PHStageDungeonsHandlerRVA+632,0);
        if (scenario==5) Put<uint32_t>(Objects+2600+88,0);
        if (scenario==6) Put<uintptr_t>(Objects+2600,Header+1);
        Check(![engine read:&bad frame:Frame() reason:&reason] && !writes,
            "malformed links, owner, duplicate IDs, category or vtable cannot look like an empty/cleared list");
    }
    SeedParents(); engine=PHCreateStageEngine();
    Put<uint32_t>(save+PHStageParentBucketsOffset+4*(800&511),0);
    Put<uint32_t>(save+PHStageParentsOffset+20,0);
    Check(![engine read:&bad frame:Frame() reason:&reason],"parent hash cycle rejects instead of treating missing parent as Clear");
    SeedParents(); engine=PHCreateStageEngine();
    Put<uint16_t>(Menu+42960+96,PHStageMaxDungeons+1);
    Check(![engine read:&bad frame:Frame() reason:&reason],"oversized parent list rejects");
    SeedParents(); engine=PHCreateStageEngine(); s=ReadPage(engine);
    Put<uint16_t>(save+PHStageListFilterOffset+24,5);
    Check([engine perform:PHStageSelectDungeon floor:800 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "filter change after capture revokes parent tap");
    SeedParents(); engine=PHCreateStageEngine(); s=ReadPage(engine);
    [engine perform:PHStageSelectDungeon floor:800 expected:&s reason:&reason]; [engine finishInput:&reason];
    ClearFloor(800,3,1);
    Check(![engine continueInput:Frame() reason:&reason] && writes==2,
        "new Clear before release cannot select the now-cleared parent");
    SeedParents(); engine=PHCreateStageEngine(); ClearFloor(800,3,1); ClearFloor(900,3,2);
    Put<uint16_t>(Menu+7760,800); s=ReadPage(engine);
    Check(PHStageNextDungeon(s)==0 && PHStageReturnPage(s) && s.floors[0].cleared,
        "automatic result return retains selected dungeon Clear and fresh parent availability");
    SeedParents(); engine=PHCreateStageEngine(); Put<uint16_t>(Menu+42960+96,0); Put<uintptr_t>(window+416,0);
    s=ReadPage(engine); Check(PHStageDungeonPage(s) && PHStageNextDungeon(s)==0,"valid empty native filter has no entry");

    // The user's failing attempt was already inside an uncleared subfloor list.
    // Exercise that path directly, independently of parent navigation.
    for (uint16_t category : {2,12}) {
        Seed(); engine=PHCreateStageEngine(); Put<uint16_t>(Menu+7756,category);
        Put<uint8_t>(save+PHStageParentsOffset+34,category==2 ? 5 : 12); s=ReadPage(engine);
        Check(PHStageFloorPage(s) && PHStageNextFloor(s)==3 &&
            [engine perform:PHStageSelectFloor floor:3 expected:&s reason:&reason]==PHStageActionSent,
            "direct uncleared Stage and technical kind5 subfloor start is supported");
        [engine finishInput:&reason]; [engine cancelInput];
    }
    Seed(); engine=PHCreateStageEngine(); Put<uint16_t>(Menu+7756,12); Put<uint16_t>(Menu+7760,3);
    Put<uint16_t>(save+PHStageParentsOffset+30,3); Put<uint32_t>(save+PHStageParentBucketsOffset+4*3,0);
    s=ReadPage(engine); Check(PHStageFloorPage(s),"native kind0 tutorial dungeon IDs below6 are valid in category12");

    for (uint8_t kind : {1,3}) {
        SeedSpecialFloor(kind); engine=PHCreateStageEngine(); s=ReadPage(engine);
        Check(PHStageFloorPage(s) && s.plannedEntryMode==1 && !s.stageRouteKnown && PHStageNextFloor(s)==3 &&
            [engine perform:PHStageSelectFloor floor:3 expected:&s reason:&reason]==PHStageActionSent,
            "direct Special subfloor uses only its canonical active ordinary parent");
        [engine finishInput:&reason]; Put<uint8_t>(save+PHStageParentsOffset+7,0);
        Check(![engine continueInput:Frame() reason:&reason] && writes==2,"expired Special parent revokes the paired gesture");
    }
    for (unsigned scenario=0;scenario<8;++scenario) {
        const auto changeParent=[&](uintptr_t parent) {
            if (scenario==0) Put<uint8_t>(parent+34,4);
            if (scenario==1 || scenario==2) Put<uint32_t>(parent+12,scenario);
            if (scenario==3) Put<uint8_t>(parent+10,1);
            if (scenario==4) Put<uint8_t>(parent+7,0);
            if (scenario==5) { Put<uint16_t>(parent+32,1); Put<uint16_t>(parent+36,2); }
            if (scenario==6) Put<uint8_t>(parent+34,7);
            if (scenario==7) Put<uint32_t>(parent+12,3);
        };
        SeedParents(1); engine=PHCreateStageEngine(); changeParent(save+PHStageParentsOffset+84);
        s=ReadPage(engine); Check(PHStageNextDungeon(s)==900 && !s.dungeons[1].eligible,
            "Special parent list skips redirected, hidden, expired and extra-confirmation routes");
        SeedSpecialFloor(1); engine=PHCreateStageEngine(); changeParent(save+PHStageParentsOffset);
        Check(![engine read:&bad frame:Frame() reason:&reason] && !writes,"direct subfloor cannot bypass the Special parent policy");
    }
    SeedSpecialFloor(1); engine=PHCreateStageEngine(); Put<uint16_t>(Menu+10190,701);
    Check(![engine read:&bad frame:Frame() reason:&reason] && !writes,"non-canonical Special subfloor has no entry authority");
    SeedParents(1); engine=PHCreateStageEngine(); Put<uint16_t>(Objects+2600+42,10684); s=ReadPage(engine);
    Check(!s.dungeons[1].eligible && PHStageNextDungeon(s)==900,"a schedule-only button cannot authorize its canonical index");
    SeedParents(1); engine=PHCreateStageEngine(); Put<uint16_t>(Menu+7760,800);
    Put<uint32_t>(save+PHStageParentsOffset+84+12,1); s=ReadPage(engine);
    Check(PHStageDungeonPage(s) && !s.floorsKnown && PHStageNextDungeon(s)==900,
        "an unrelated retained special-entry record cannot supply a Clear receipt or hide ordinary parent rows");
    SeedParents(1); engine=PHCreateStageEngine(); Put<uint32_t>(Menu+7644,289); Put<uint32_t>(Menu+7648,289);
    s=ReadPage(engine); Check(!PHStageDungeonPage(s),"menu289 is not a Special list even with the same handler");

    for (unsigned scenario=0;scenario<4;++scenario) {
        Seed(); engine=PHCreateStageEngine();
        if (scenario!=0) ClearFloor(700,3);
        const uintptr_t handler=Header+PHStageFloorsHandlerRVA;
        const int16_t back[]={70,260,100,64}; std::memcpy(reinterpret_cast<void *>(handler+56),back,sizeof(back));
        if (scenario==1) Put<uint16_t>(handler+68,1);
        s=ReadPage(engine);
        auto result=[engine perform:PHStageReturnDungeons floor:0 expected:&s reason:&reason];
        if (scenario<2) {
            Check(result==PHStageActionRejected && !writes,"Back requires all Clear and no special confirmation flag");
        } else {
            Check(result==PHStageActionSent,"all-clear floor may return through the native Back rectangle");
            uintptr_t manager=0; float x=0,y=0; Read(Header+PHBattleInputRVA,manager);
            std::memcpy(&x,reinterpret_cast<void *>(manager+36),4); std::memcpy(&y,reinterpret_cast<void *>(manager+40),4);
            Check(x==70 && y==260,"Back uses native centre coordinates, not top-left geometry");
            [engine finishInput:&reason];
            if (scenario==3) Put<int16_t>(handler+56,71);
            const BOOL continued=[engine continueInput:Frame() reason:&reason];
            Check(scenario==2 ? continued && [engine inputStaged] : !continued && ![engine inputStaged],
                "Back release rechecks live rectangle authority");
            [engine finishInput:&reason]; [engine cancelInput];
        }
    }
}
