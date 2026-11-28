// phase29/subphase14 has not left scene1. Native creates the exact TIPS
// definition with a cWP_BUTTON9669; other dialogs reuse this action ID.
static void StageClearPhase(uint32_t phase) {
    // Key2 aliases the seeded player ID; this fixture does not use zero keys.
    uint32_t key1=0, key2=0;
    std::memcpy(&key1,reinterpret_cast<void *>(Header+PHBattleKey1RVA),sizeof(key1));
    std::memcpy(&key2,reinterpret_cast<void *>(Header+PHBattleKey2RVA),sizeof(key2));
    const uint32_t raw[]={((phase<<5)|(phase>>27))^0x766cfc6du,0,phase^key1^key2,phase};
    std::memcpy(reinterpret_cast<void *>(Menu+PHBattlePhaseOffset),raw,sizeof(raw));
}
static void StageClearTipsSeed() {
    Seed();
    const uintptr_t save=Header+PHSaveRVA, game=Header+PHGameMainRVA, window=Objects+256;
    Put<uint8_t>(save,1); Put<uint8_t>(save+1,1);
    Put<uintptr_t>(Header+PHSceneTableRVA+24,game); Put<uintptr_t>(game+0x70,Menu);
    Put<uintptr_t>(Header+PHBattleImplRVA,Menu); Put<uint16_t>(Header+PHBattleModeRVA,12);
    Put<uint16_t>(save+PHBattleDungeonOffset,700); Put<uint16_t>(save+PHBattleDungeonOffset+2,3);
    Put<uint8_t>(Header+PHBattleEntryHashRVA,1); StageClearPhase(29);
    Put<uint8_t>(Menu+PHStageClearSubphaseOffset,14); Put<uintptr_t>(Menu+PHOrbDialogOffset,window);
    Put<uintptr_t>(window+152,Header+PHStageClearTipsDefinitionRVA);
    Put<uintptr_t>(window+480,Header+PHStageClearTipsCallbackRVA);
    Put<uint16_t>(window+338,7); Put<float>(window+368,1); Put<int32_t>(window,-1);
    Put<uint16_t>(Objects+1024+42,9669); Put<int8_t>(Objects+1024+79,-1);
    // The native definition also instantiates title/body text before OK.
    Put<uintptr_t>(window+416,Objects+4096);
    for (unsigned i=0;i<3;++i) {
        const uintptr_t text=Objects+4096+256u*i;
        Put<uintptr_t>(text,Header+0x114d0b0); Put<uintptr_t>(text+64,window);
        Put<uint16_t>(text+42,i == 2 ? 9668 : 0);
        Put<uintptr_t>(text+8,i == 2 ? Objects+1024 : text+256);
    }
}
static void StageClearTipsNativeCases() {
    NSString *reason=nil;
    StageClearTipsSeed(); auto engine=PHCreateStageEngine(); auto s=ReadPage(engine);
    const auto original=input;
    Check(PHStageClearTipsPage(s) && s.interactive && s.battleIdentity.entryMode==12 && s.clearWindowSerial==7,
        "real battle scene29/sub14 and TIPS definition establish acknowledgement authority");
    Check([engine perform:PHStageClearTips floor:3 expected:&s reason:&reason]==PHStageActionSent && [engine inputStaged],
        "TIPS OK stages a native down without requiring menu scene81");
    Check([engine finishInput:&reason] && writes==2 && input==original,"TIPS down restores the original input bytes");
    Check([engine perform:PHStageClearTips floor:3 expected:&s reason:&reason]==PHStageActionRejected && writes==2,
        "pending TIPS tap cannot be resent");
    Put<int32_t>(Objects+256,9669); // The native button hit-test accepts down.
    Check([engine continueInput:Frame() reason:&reason] && [engine inputStaged],"TIPS sends up only to its accepted native button");
    Check([engine finishInput:&reason] && input==original && writes==4,"TIPS up restores original input");

    StageClearTipsSeed(); engine=PHCreateStageEngine(); Put<float>(Objects+256+364,0.5f); s=ReadPage(engine);
    Check(PHStageClearTipsPage(s) && !s.interactive &&
        [engine perform:PHStageClearTips floor:3 expected:&s reason:&reason]==PHStageActionDeferred && !writes,
        "TIPS entrance animation waits without tapping or scrolling");
    Put<float>(Objects+256+364,1); s=ReadPage(engine);
    Check([engine perform:PHStageClearTips floor:3 expected:&s reason:&reason]==PHStageActionSent,
        "ready TIPS follows the existing native button rectangle");
    [engine finishInput:&reason]; [engine cancelInput];
    StageClearTipsSeed(); engine=PHCreateStageEngine(); Put<uintptr_t>(Menu+PHOrbMultiDialogOffset,Objects+256); s=ReadPage(engine);
    Check(PHStageClearTipsPage(s) && !s.blocked &&
        [engine perform:PHStageClearTips floor:3 expected:&s reason:&reason]==PHStageActionSent,
        "reused native pool window is not mistaken for a second modal over itself");
    [engine finishInput:&reason]; [engine cancelInput];

    for (unsigned variant=0;variant<14;++variant) {
        StageClearTipsSeed(); engine=PHCreateStageEngine();
        switch (variant) {
            case 0: Put<uintptr_t>(Objects+256+152,Header+PHStageClearTipsDefinitionRVA+216); break;
            case 1: Put<uintptr_t>(Objects+256+480,Header+PHStageClearTipsCallbackRVA+8); break;
            case 2:
                Put<uintptr_t>(Menu+PHOrbMultiDialogOffset,Objects+2048);
                Put<uint32_t>(Objects+2048+344,1); Put<float>(Objects+2048+364,1); break;
            case 3: StageClearPhase(2); break;
            case 4: Put<uint8_t>(Menu+PHStageClearSubphaseOffset,13); break;
            case 5: Put<uint32_t>(Header+PHBattleMultiplayerRVA,1); break;
            case 6: Put<uint16_t>(Header+PHBattleModeRVA,10); break;
            case 7: Put<uint16_t>(Header+PHSaveRVA+PHBattleSourceModeOffset,1); break;
            case 8: Put<uint16_t>(Objects+1024+84,2); break;
            case 9: Put<uint16_t>(Objects+1024+42,9648); break;
            case 10: Put<uintptr_t>(Objects+1024+8,Objects+1024); break;
            case 11: Put<uintptr_t>(Objects+1024+64,Objects+2048); break;
            case 12: invisible=true; break;
            case 13: Put<uint8_t>(Input+213,1); break;
        }
        s=ReadPage(engine);
        Check([engine perform:PHStageClearTips floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes && !scrolls,
            "unknown prompt, wrong phase/mode/source, malformed button or manual input cannot authorize TIPS OK");
    }
    StageClearTipsSeed(); engine=PHCreateStageEngine(); Put<uint32_t>(Menu+PHBattlePhaseOffset+8,28); s=ReadPage(engine);
    Check(!s.battleKnown && !PHStageClearTipsPage(s) &&
        [engine perform:PHStageClearTips floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "inconsistent protected battle phase cannot authorize OK");
    StageClearTipsSeed(); engine=PHCreateStageEngine();
    Put<uintptr_t>(Menu+PHOrbMultiDialogOffset,Objects+2048); Put<uint32_t>(Objects+2048+344,7);
    s=ReadPage(engine);
    Check(PHStageClearTipsPage(s) && !s.blocked &&
        [engine perform:PHStageClearTips floor:3 expected:&s reason:&reason]==PHStageActionSent,
        "closed retained delay window does not block TIPS as a false active modal");
    [engine finishInput:&reason]; [engine cancelInput];
    StageClearTipsSeed(); engine=PHCreateStageEngine(); s=ReadPage(engine); changeTipsOnTransform=true;
    Check([engine perform:PHStageClearTips floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "window pool recycling during coordinate conversion revokes TIPS down");
    StageClearTipsSeed(); engine=PHCreateStageEngine(); s=ReadPage(engine); Put<uint8_t>(Header+PHBattleEntryHashRVA,2);
    Check([engine perform:PHStageClearTips floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "same-floor different entry cannot inherit the TIPS action");
    for (unsigned variant=0;variant<6;++variant) {
        StageClearTipsSeed(); engine=PHCreateStageEngine(); s=ReadPage(engine);
        Check([engine perform:PHStageClearTips floor:3 expected:&s reason:&reason]==PHStageActionSent,"begin TIPS release revalidation");
        [engine finishInput:&reason]; Put<int32_t>(Objects+256,9669);
        switch (variant) {
            case 0: Put<uint16_t>(Objects+256+338,8); break;
            case 1: StageClearPhase(30); break;
            case 2: Put<uint8_t>(Header+PHBattleEntryHashRVA,2); break;
            case 3: Put<int32_t>(Objects+256,-1); break;
            case 4: Put<uint16_t>(Objects+1024+84,2); break;
            case 5: Put<uint8_t>(Input+213,1); break;
        }
        [engine continueInput:Frame() reason:&reason];
        Check(![engine inputStaged] && writes==2,"changed page, identity, native down or input never receives stale TIPS release");
        [engine cancelInput];
    }
    StageClearTipsSeed(); engine=PHCreateStageEngine(); s=ReadPage(engine);
    [engine perform:PHStageClearTips floor:3 expected:&s reason:&reason]; [engine finishInput:&reason]; [engine cancelInput];
    Check([engine continueInput:Frame() reason:&reason] && ![engine inputStaged] && writes==2,
        "manual Stop cancels pending TIPS release");
    StageClearTipsSeed(); engine=PHCreateStageEngine(); s=ReadPage(engine);
    [engine perform:PHStageClearTips floor:3 expected:&s reason:&reason]; failWrite=true;
    Check(![engine finishInput:&reason] && [engine inputStaged],"TIPS restoration failure retains owned input storage");
    failWrite=false; Check([engine finishInput:&reason] && ![engine inputStaged],"TIPS restoration can safely retry");
    [engine cancelInput];
}
