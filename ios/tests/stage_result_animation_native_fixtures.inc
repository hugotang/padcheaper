static void StagePresentationSeed(uint16_t phase=117, uint16_t subphase=1) {
    Seed();
    const uintptr_t save=Header+PHSaveRVA;
    Put<uint16_t>(Menu+3790,phase); Put<uint16_t>(Menu+3792,subphase);
    Put<uint16_t>(save+PHBattleDungeonOffset,700); Put<uint16_t>(save+PHBattleDungeonOffset+2,3);
    Put<uint8_t>(Header+PHBattleEntryHashRVA,1);
    Put<uint16_t>(Menu+8012,87); Put<int16_t>(save+PHStageDropCountOffset,2);
    Put<int16_t>(Menu+10036,1); Put<uint32_t>(Menu+PHStageDropInstanceOffset,9001);
    Put<uint32_t>(save+PHStageDropInstancesOffset+4,9001); Put<uint16_t>(Menu+8444+40,193);
    Put<uintptr_t>(Menu+PHStageRevealActorOffset,Objects+8000);
    Put<uint16_t>(Objects+8000+88,193); Put<uint8_t>(Objects+8000+86,3);
    Put<float>(Objects+8000,1); Put<uint8_t>(Objects+8000+108,1);
    const uintptr_t detail=Menu+PHStageDetailBaseOffset, record=Objects+9000;
    Put<uint8_t>(detail+PHStageDetailPhaseOffset,1); Put<uint32_t>(detail+PHStageDetailInstanceOffset,9001);
    Put<uint8_t>(detail+PHStageDetailOwnedOffset,1); Put<uint32_t>(detail+PHStageDetailModeOffset,1);
    Put<uintptr_t>(detail+PHStageDetailRecordOffset,record); Put<uint32_t>(record+8,9001); Put<uint16_t>(record+16,193);
    Put<float>(detail+420,1); Put<float>(detail+424,1);
}
static void StageResultAnimationNativeCases() {
    NSString *reason=nil; PHStageState bad{};
    StagePresentationSeed(); auto engine=PHCreateStageEngine(); auto s=ReadPage(engine);
    Check(s.presentation.known && s.presentation.dropIndex==1 && s.presentation.revealReady &&
        s.resultDungeon==700 && s.resultFloor==3 && s.resultEntryHash[0]==1,
        "first acquisition uses the result entry identity outside phase81");
    const auto realInput=input;
    Check([engine perform:PHStageMonsterReveal floor:3 expected:&s reason:&reason]==PHStageActionSent,
        "ready current-result acquisition receives a native began gesture");
    [engine finishInput:&reason];
    Put<uint8_t>(Objects+8000+109,1); Put<float>(Objects+8000+64,1);
    Check([engine continueInput:Frame() reason:&reason] && ![engine inputStaged] && writes==2 && input==realInput,
        "native began receipt retires reveal lease without releasing into its animation");

    StagePresentationSeed(); engine=PHCreateStageEngine(); Put<float>(Objects+8000,0.5); Put<uint8_t>(Objects+8000+108,0);
    s=ReadPage(engine);
    Check([engine perform:PHStageMonsterReveal floor:3 expected:&s reason:&reason]==PHStageActionDeferred && !writes,
        "acquisition entrance waits without early taps");
    Put<uint8_t>(Objects+8000+86,7); Put<uintptr_t>(Header+PHStageRevealOwnerRVA,Objects+8000);
    const uintptr_t clock=Header+PHStageRevealClockRVA;
    Put<float>(clock,3); Put<float>(clock+12,1);
    Put<float>(clock+40,1); Put<float>(clock+44,1); Put<float>(clock+48,1); Put<float>(clock+56,1);
    s=ReadPage(engine);
    Check(s.presentation.revealReady && [engine perform:PHStageMonsterReveal floor:3 expected:&s reason:&reason]==PHStageActionSent,
        "rare cinematic requires its bound actor and both native elapsed clocks");
    [engine finishInput:&reason]; [engine cancelInput];
    Put<float>(clock,2.9); s=ReadPage(engine);
    Check(!s.presentation.revealReady,"rare cinematic does not take an early click");
    Put<uintptr_t>(Header+PHStageRevealOwnerRVA,Objects+8100);
    Check(![engine read:&bad frame:Frame() reason:&reason],"different rare cinematic owner is rejected");

    for (unsigned invalid=0;invalid<8;++invalid) {
        StagePresentationSeed(); engine=PHCreateStageEngine();
        if (invalid==0) Put<uint16_t>(Menu+8012,18);
        if (invalid==1) Put<int16_t>(Menu+10036,2);
        if (invalid==2) Put<uint32_t>(Header+PHSaveRVA+PHStageDropInstancesOffset+4,9002);
        if (invalid==3) Put<uint16_t>(Objects+8000+88,194);
        if (invalid==4) Put<uint32_t>(Header+PHBattleMultiplayerRVA,1);
        if (invalid==5) Put<uint16_t>(Header+PHSaveRVA+PHBattleSourceModeOffset,1);
        if (invalid==6) Put<float>(Objects+8000,std::nanf(""));
        if (invalid==7) Put<int16_t>(Header+PHSaveRVA+PHStageDropCountOffset,33);
        Check(![engine read:&bad frame:Frame() reason:&reason] && !writes,
            "unbound/non-result/multiplayer/malformed acquisition cannot grant input");
    }
    StagePresentationSeed(); engine=PHCreateStageEngine(); s=ReadPage(engine); presentationChangeOnTransform=1;
    Check([engine perform:PHStageMonsterReveal floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "acquisition instance changed by coordinate conversion cancels before down");
    StagePresentationSeed(); engine=PHCreateStageEngine(); s=ReadPage(engine); presentationChangeOnTransform=4;
    Check([engine perform:PHStageMonsterReveal floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "fresh result entry hash is rechecked after coordinate conversion");

    StagePresentationSeed(117,3); engine=PHCreateStageEngine(); s=ReadPage(engine);
    Check(s.presentation.detailReady && [engine perform:PHStageMonsterDismiss floor:3 expected:&s reason:&reason]==PHStageActionSent,
        "finished current-result monster detail receives its native close gesture");
    [engine finishInput:&reason];
    Check([engine continueInput:Frame() reason:&reason] && [engine inputStaged],"detail close requires paired native release");
    [engine finishInput:&reason];
    Check(writes==4 && input==realInput,"presentation input never changes the real touch records");
    for (unsigned invalid=0;invalid<6;++invalid) {
        StagePresentationSeed(117,3); engine=PHCreateStageEngine();
        const uintptr_t detail=Menu+PHStageDetailBaseOffset;
        if (invalid==0) Put<uintptr_t>(detail+PHStageDetailModalOffset,Objects+10000);
        if (invalid==1) Put<int8_t>(detail+PHStageDetailDepthOffset,1);
        if (invalid==2) Put<uint32_t>(detail+PHStageDetailTrackingOffset,19);
        if (invalid==3) { Put<float>(detail+620,1); Put<float>(detail+624,1); }
        if (invalid==4) Put<uint16_t>(Header+PHStageViewportRVA+2,800);
        if (invalid==5) { Put<float>(detail+420,0.5); Put<uint8_t>(detail+PHStageDetailPhaseOffset,0); }
        s=ReadPage(engine);
        Check([engine perform:PHStageMonsterDismiss floor:3 expected:&s reason:&reason]!=PHStageActionSent && !writes,
            "nested detail/held control/expanded layout/short viewport/entrance cannot receive close");
    }
    StagePresentationSeed(117,3); engine=PHCreateStageEngine(); s=ReadPage(engine); presentationChangeOnTransform=3;
    Check([engine perform:PHStageMonsterDismiss floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "detail layout changes during conversion cancel close");
    StagePresentationSeed(117,3); engine=PHCreateStageEngine(); s=ReadPage(engine);
    [engine perform:PHStageMonsterDismiss floor:3 expected:&s reason:&reason]; [engine finishInput:&reason];
    Put<uint32_t>(Menu+PHStageDetailBaseOffset+PHStageDetailTrackingOffset,19);
    Check(![engine continueInput:Frame() reason:&reason] && writes==2,"unexpected native detail down tracking never gets an up");
    [engine cancelInput];

    for (uint16_t phase : {15,16,17,21,24}) {
        StagePresentationSeed(81,phase); engine=PHCreateStageEngine();
        Put<float>(Menu+PHStageRankSkipAlphaOffset,1); Put<float>(Menu+PHStageRankSkipAlphaOffset+4,1); Put<uint32_t>(Menu+9964,7);
        s=ReadPage(engine);
        Check(s.presentation.rankSkipVisible && [engine perform:PHStageRankSkip floor:3 expected:&s reason:&reason]==PHStageActionSent,
            "reviewed rank phase targets visible native Skip");
        [engine finishInput:&reason]; Put<uint32_t>(Menu+9964,1);
        Check([engine continueInput:Frame() reason:&reason] && [engine inputStaged],"Skip up requires exact native down tracking");
        [engine finishInput:&reason];
    }
    StagePresentationSeed(81,16); engine=PHCreateStageEngine();
    Put<float>(Menu+PHStageRankSkipAlphaOffset,0.5); Put<float>(Menu+PHStageRankSkipAlphaOffset+4,1); Put<uint32_t>(Menu+9964,7); s=ReadPage(engine);
    Check([engine perform:PHStageRankSkip floor:3 expected:&s reason:&reason]==PHStageActionDeferred && !writes,
        "Skip appearance animation is waited out");
    Put<float>(Menu+PHStageRankSkipAlphaOffset,1); s=ReadPage(engine); presentationChangeOnTransform=2;
    Check([engine perform:PHStageRankSkip floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "Skip completion during conversion revokes the old action");
    StagePresentationSeed(81,16); engine=PHCreateStageEngine();
    Put<float>(Menu+PHStageRankSkipAlphaOffset,1); Put<float>(Menu+PHStageRankSkipAlphaOffset+4,1); Put<uint32_t>(Menu+9964,7); s=ReadPage(engine);
    [engine perform:PHStageRankSkip floor:3 expected:&s reason:&reason]; [engine finishInput:&reason];
    Check(![engine continueInput:Frame() reason:&reason] && writes==2,"unacknowledged Skip down is never released or retried");
    [engine cancelInput];
    StagePresentationSeed(81,40); engine=PHCreateStageEngine(); s=ReadPage(engine);
    Check([engine perform:PHStageRankSkip floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "top-right sale position cannot be mistaken for rank Skip");
    StagePresentationSeed(81,16); engine=PHCreateStageEngine();
    Put<float>(Menu+PHStageRankSkipAlphaOffset,1); Put<float>(Menu+PHStageRankSkipAlphaOffset+4,1); Put<uint32_t>(Menu+9964,7);
    Put<uint32_t>(Header+PHStageLayoutRVA,2); Put<uint16_t>(Header+PHStageViewportRVA,768); s=ReadPage(engine);
    Check([engine perform:PHStageRankSkip floor:3 expected:&s reason:&reason]==PHStageActionSent,
        "Skip uses viewport width for native layout2");
    uintptr_t staged=0; float x=0; Read(Header+PHBattleInputRVA,staged);
    std::memcpy(&x,reinterpret_cast<const void *>(staged+36),sizeof(x));
    Check(x==716,"Skip centre follows width minus52 rather than a fixed screenshot coordinate");
    [engine finishInput:&reason]; [engine cancelInput];
}
