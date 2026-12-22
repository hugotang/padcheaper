static void StageEggHoldSeed() {
    StagePresentationSeed(117,1);
    Put<uint8_t>(Objects+8000+86,7); Put<uint8_t>(Objects+8000+108,0); Put<float>(Objects+8000,0.1f);
    Put<uintptr_t>(Header+PHStageRevealOwnerRVA,Objects+8000);
    const uintptr_t clock=Header+PHStageRevealClockRVA;
    Put<float>(clock,0.1f); Put<float>(clock+12,0.1f);
    Put<float>(clock+40,1); Put<float>(clock+44,1); Put<float>(clock+48,1); Put<float>(clock+56,1);
}
static void StageEggHoldNativeCases() {
    NSString *reason=nil;
    StageEggHoldSeed(); auto engine=PHCreateStageEngine(); auto s=ReadPage(engine);
    Check(s.presentation.revealHoldReady && !s.presentation.revealReady && !s.presentation.revealStarted,
        "current-result rare egg can be held before final acknowledgement readiness");
    const auto original=input;
    Check([engine perform:PHStageMonsterHold floor:3 expected:&s reason:&reason]==PHStageActionSent,
        "bound rare egg receives one native hold lease");
    uintptr_t held=0; Read(Header+PHBattleInputRVA,held); auto *bytes=reinterpret_cast<uint8_t *>(held);
    Check(bytes[213] && bytes[214],"egg hold begins on its first frame");
    [engine finishInput:&reason]; StageTestInputTime=101.3;
    Put<float>(Header+PHStageRevealClockRVA,1.2f);
    Check([engine continueInput:Frame() reason:&reason] && [engine inputStaged] && !bytes[213] && bytes[214],
        "egg cinematic keeps held beyond the shorter reward-count cap, without repeating began");
    [engine finishInput:&reason];
    Put<float>(Header+PHStageRevealClockRVA,3);
    Check([engine continueInput:Frame() reason:&reason] && ![engine inputStaged] && writes==4,
        "completed cinematic retires hold before its final acknowledgement and remaining delay");
    s=ReadPage(engine);
    Check(!s.presentation.revealHoldReady && !s.presentation.revealReady,
        "held acceleration does not bypass the native final delay");
    Put<float>(Header+PHStageRevealClockRVA+12,1); s=ReadPage(engine);
    Check(s.presentation.revealReady && [engine perform:PHStageMonsterReveal floor:3 expected:&s reason:&reason]==PHStageActionSent,
        "finished rare egg gets a separate fresh began acknowledgement");
    [engine finishInput:&reason]; Put<uint8_t>(Objects+8000+109,1); Put<float>(Objects+8000+64,1);
    Check([engine continueInput:Frame() reason:&reason] && ![engine inputStaged] && writes==6 && input==original,
        "native reveal receipt retires acknowledgement without release into detail");

    for (bool frameLimit : {false,true}) {
        StageEggHoldSeed(); engine=PHCreateStageEngine(); s=ReadPage(engine);
        [engine perform:PHStageMonsterHold floor:3 expected:&s reason:&reason]; [engine finishInput:&reason];
        if (frameLimit) {
            for (unsigned frame=1;frame<240;++frame) {
                Check([engine continueInput:Frame() reason:&reason] && [engine inputStaged],"egg hold continues within its frame cap");
                [engine finishInput:&reason];
            }
        } else StageTestInputTime=104;
        Check([engine continueInput:Frame() reason:&reason] && [engine inputStaged],"egg hold has both time and frame bounds");
        Read(Header+PHBattleInputRVA,held); bytes=reinterpret_cast<uint8_t *>(held);
        Check(!bytes[214] && bytes[215],"egg hold expires with one same-actor release");
        [engine finishInput:&reason]; const auto count=writes;
        Check([engine continueInput:Frame() reason:&reason] && ![engine inputStaged] && writes==count,
            "expired egg lease cannot repeat without a new session action");
    }
    for (unsigned changed=0;changed<14;++changed) {
        StageEggHoldSeed(); engine=PHCreateStageEngine(); s=ReadPage(engine);
        [engine perform:PHStageMonsterHold floor:3 expected:&s reason:&reason]; [engine finishInput:&reason];
        if (changed==0) Put<uint8_t>(Input+213,1);
        if (changed==1) Put<uint8_t>(Header+PHBattleEntryHashRVA,2);
        if (changed==2) Put<uint8_t>(Header+PHSaveRVA+PHPrimaryDecksOffset+10,1);
        if (changed==3) Put<uintptr_t>(Menu+10128,Objects+2048);
        if (changed==4) Put<uint16_t>(Header+PHStageViewportRVA,768);
        if (changed==5) Put<uintptr_t>(Header+PHStageRevealOwnerRVA,Objects+8100);
        if (changed==6) Put<uint32_t>(Menu+PHStageDropInstanceOffset,9002);
        if (changed==7) Put<uint16_t>(Menu+3792,3);
        if (changed==8) Put<uint16_t>(Menu+3790,87);
        if (changed==9) { Put<uint16_t>(Menu+3790,81); Put<uint16_t>(Menu+3792,40); }
        if (changed==10) Put<uint32_t>(Header+PHBattleMultiplayerRVA,1);
        if (changed==11) Put<uint16_t>(Header+PHSaveRVA+PHBattleSourceModeOffset,1);
        if (changed==12) [engine cancelInput];
        if (changed==13) presentationChangeOnTransform=6;
        [engine continueInput:Frame() reason:&reason];
        Check(![engine inputStaged] && writes==2,"changed egg identity/owner/page/input or Stop sends no further hold or release");
        [engine cancelInput];
    }
    for (unsigned invalid=0;invalid<8;++invalid) {
        StageEggHoldSeed(); engine=PHCreateStageEngine();
        if (invalid==0) Put<uint8_t>(Objects+8000+86,3);
        if (invalid==1) Put<uint8_t>(Objects+8000+109,1);
        if (invalid==2) Put<float>(Header+PHStageRevealClockRVA,3);
        if (invalid==3) Put<uint16_t>(Menu+8012,18);
        if (invalid==4) Put<float>(Header+PHStageRevealClockRVA,std::nanf(""));
        if (invalid==5) Put<uintptr_t>(Header+PHStageRevealOwnerRVA,Objects+8100);
        if (invalid==6) Put<uint8_t>(Header+PHStageEggHoldGuardRVA,0);
        if (invalid==7) Put<float>(Header+PHStageRevealClockRVA,0);
        PHStageState bad{};
        const BOOL read=[engine read:&bad frame:Frame() reason:&reason];
        Check((!read || !bad.presentation.revealHoldReady) &&
            (!read || [engine perform:PHStageMonsterHold floor:3 expected:&bad reason:&reason]==PHStageActionRejected) && !writes,
            "ordinary/not-started/finished/unbound or unreadable eggs never receive the cinematic hold");
    }
}
