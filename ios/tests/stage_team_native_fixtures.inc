static void SeedStageRoute(const char *text="2") {
    Seed(); const uintptr_t save=Header+PHSaveRVA, parent=save+PHStageParentsOffset;
    Put<uint16_t>(Menu+7756,12); Put<uint8_t>(save+0x88be,12); Put<uint8_t>(parent+34,12);
    Put<uint16_t>(parent+54,4); Put<uint32_t>(parent+60,8);
    Put<uintptr_t>(save+PHStageStringsOffset,Objects+3000); Put<uintptr_t>(Objects+3016,Objects+3100);
    std::memcpy(reinterpret_cast<void *>(Objects+3108),text,std::strlen(text)+1);
}
static void StageTeamNativeCases() {
    NSString *reason=nil;
    SeedStageRoute(); auto engine=PHCreateStageEngine(); auto s=ReadPage(engine);
    Check(s.stageRouteKnown && s.stageGroup==4 && s.stageIndex==2 && PHStageFloorOrdinal(s,3)==1,
        "Stage reads the actual parent group and decimal index, not the ALL filter or dungeon ID");
    changeStageOnTransform=true;
    Check([engine perform:PHStageSelectFloor floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "Stage metadata changed during coordinate conversion revokes the down gesture");
    for (const char *text : {"", "0", "100", "2x", "1234", "-1"}) {
        SeedStageRoute(text); engine=PHCreateStageEngine(); s=ReadPage(engine);
        Check(PHStageFloorPage(s) && !s.stageRouteKnown && !writes,
            "unknown Stage text preserves ordinary navigation but cannot select a guide team");
    }
    for (unsigned scenario=0;scenario<3;++scenario) {
        SeedStageRoute(); engine=PHCreateStageEngine();
        if (!scenario) Put<uintptr_t>(Header+PHSaveRVA+PHStageStringsOffset,UINTPTR_MAX-8);
        if (scenario==1) Put<uintptr_t>(Objects+3016,UINTPTR_MAX-4);
        if (scenario==2) Put<uint32_t>(Header+PHSaveRVA+PHStageParentsOffset+60,0x1000000);
        s=ReadPage(engine); Check(!s.stageRouteKnown && !writes,"invalid Stage string pointers and oversized offsets are unknown");
    }
}
