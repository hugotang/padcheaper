static void StageSpecialRepeatNativeCases() {
    NSString *reason=nil;
    const uintptr_t save=Header+PHSaveRVA;
    SeedSpecialChoices(); ClearFloor(700,9); auto engine=PHCreateStageEngine(); auto s=ReadPage(engine);
    const auto original=input;
    Check(s.floors[1].cleared && s.floors[1].stamina==10 && PHStageChosenFloorAvailable(s,9,true) &&
        !PHStageChosenFloorAvailable(s,9) &&
        [engine perform:PHStageSelectChosenFloor floor:9 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "Special cleared floor gets its current native stamina but remains unavailable to ordinary progression");
    invisible=true;
    Check([engine perform:PHStageRepeatFloor floor:9 expected:&s reason:&reason]==PHStageActionDeferred && scrolls==1 && !writes,
        "repeat scrolls the exact cleared floor's visible row");
    s=ReadPage(engine);
    Check([engine perform:PHStageRepeatFloor floor:9 expected:&s reason:&reason]==PHStageActionSent &&
        [engine finishInput:&reason] && [engine continueInput:Frame() reason:&reason] && [engine finishInput:&reason] &&
        writes==4 && input==original,"repeat uses one paired native gesture on an already Clear floor");
    SeedSpecialChoices(); engine=PHCreateStageEngine();
    StageTestCalls.stamina=[](uintptr_t saved,uintptr_t parent,uintptr_t floor) {
        ++costs; uint16_t dungeon=0, id=0; bool cleared=false;
        Check(saved==Header+PHSaveRVA+0x8f80 && Read(parent+30,dungeon) && Read(floor+18,id) &&
            PHReadClearRecord(Header+PHSaveRVA,dungeon,id,cleared),"first-clear stamina uses the native saved state");
        return cleared ? 30 : 0;
    };
    s=ReadPage(engine);
    Check(s.floors[1].stamina==0 && PHStageChosenFloorAvailable(s,9,true),"first-clear free entry is affordable");
    ClearFloor(700,9); Put<uint16_t>(save+PHStageStaminaOffset,20); s=ReadPage(engine);
    Check(s.floors[1].stamina==30 && !PHStageChosenFloorAvailable(s,9,true) &&
        [engine perform:PHStageRepeatFloor floor:9 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "the next repeat uses the now-paid stamina and cannot reuse the free first-clear cost");
    for (unsigned scenario=0;scenario<5;++scenario) {
        SeedSpecialChoices(); ClearFloor(700,9); engine=PHCreateStageEngine(); s=ReadPage(engine);
        Check([engine perform:PHStageRepeatFloor floor:9 expected:&s reason:&reason]==PHStageActionSent &&
            [engine finishInput:&reason],"repeat floor down staged before rechecking eligibility");
        if (scenario==0) Put<uint16_t>(save+PHStageStaminaOffset,9);
        if (scenario==1) Put<uint16_t>(save+PHStageStaminaOffset+2,9);
        if (scenario==2) Put<uint8_t>(save+PHStageParentsOffset+7,0);
        if (scenario==3) { Put<uint16_t>(Menu+43072,3); Put<uint16_t>(Menu+43074,9); }
        if (scenario==4) Put<uint16_t>(save+PHStageFloorsOffset+220+22,0);
        Check(![engine continueInput:Frame() reason:&reason] && writes==2,
            "cost, activity, row remapping and playability changes revoke the repeated floor release");
    }
    for (uint16_t category : {0,1,2,12}) {
        SeedParents(category); engine=PHCreateStageEngine(); s=ReadPage(engine);
        if (category != 1) {
            Check([engine perform:PHStageRepeatDungeon floor:700 expected:&s reason:&reason]==PHStageActionRejected && !writes,
                "repeat parent action is confined to Special"); continue;
        }
        Check(PHStageNextDungeon(s)==800 && PHStageRepeatDungeonAvailable(s,700) &&
            [engine perform:PHStageSelectDungeon floor:700 expected:&s reason:&reason]==PHStageActionRejected && !writes,
            "ordinary parent navigation still skips the Clear dungeon selected by repeat");
        invisible=true;
        Check([engine perform:PHStageRepeatDungeon floor:700 expected:&s reason:&reason]==PHStageActionDeferred && scrolls==1,
            "a returned Clear parent can scroll into view"); s=ReadPage(engine);
        Check([engine perform:PHStageRepeatDungeon floor:700 expected:&s reason:&reason]==PHStageActionSent &&
            [engine finishInput:&reason] && [engine continueInput:Frame() reason:&reason] && [engine finishInput:&reason] && writes==4,
            "repeat parent selects its actual rendered dungeon button despite other uncleared rows");
    }
    for (unsigned scenario=0;scenario<5;++scenario) {
        SeedParents(1); engine=PHCreateStageEngine(); s=ReadPage(engine);
        Check([engine perform:PHStageRepeatDungeon floor:700 expected:&s reason:&reason]==PHStageActionSent &&
            [engine finishInput:&reason],"repeat parent down staged before revalidation");
        if (scenario==0) Put<uint8_t>(save+PHStageParentsOffset+7,0);
        if (scenario==1) Put<uint16_t>(Objects+2400+84,2);
        if (scenario==2) Put<uint32_t>(save+PHStageParentsOffset+12,1);
        if (scenario==3) Put<uint16_t>(Menu+10190,701);
        if (scenario==4) changeDeckOnTransform=true;
        Check(![engine continueInput:Frame() reason:&reason] && writes==2,
            "expiry, disabled or redirected parent, changed row and transform-time deck changes revoke release");
    }
    std::printf("Special repeat native cases exercised: cleared floor, paid stamina, exact parent and release revalidation\n");
}
