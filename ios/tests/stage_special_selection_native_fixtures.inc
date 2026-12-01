static void SeedSpecialChoices() {
    SeedSpecialFloor(1);
    const uintptr_t save=Header+PHSaveRVA;
    Put<uint16_t>(save+PHStageParentsOffset+36,2);
    Put<uint16_t>(save+PHStageFloorsOffset+220+18,9);
    Put<uint16_t>(save+PHStageFloorsOffset+220+22,1);
    Put<uint16_t>(Menu+43070,2); Put<uint16_t>(Menu+43072,9); Put<uint16_t>(Menu+43074,3);
    // Canonical [3,9], visible [9,3]. 9626 is the later canonical floor.
    Put<uintptr_t>(Objects+1024+8,Objects+1224);
    Put<uintptr_t>(Objects+1224,Header+PHStageButtonVtableRVA);
    Put<uint16_t>(Objects+1224+42,9627); Put<uintptr_t>(Objects+1224+64,Objects+256);
    Put<float>(Objects+1224+28,80); Put<float>(Objects+1224+20,-160);
    Put<uintptr_t>(save+PHStageStringsOffset,Objects+3000); Put<uintptr_t>(Objects+3016,Objects+3100);
    Put<uint32_t>(save+PHStageFloorsOffset,1); Put<uint32_t>(save+PHStageFloorsOffset+220,48);
    const char first[]="最初の道", second[]="#meta#$color$試練の道";
    std::memcpy(reinterpret_cast<void *>(Objects+3101),first,sizeof(first));
    std::memcpy(reinterpret_cast<void *>(Objects+3148),second,sizeof(second));
}
static void StageSpecialSelectionNativeCases() {
    NSString *reason=nil;
    const uintptr_t save=Header+PHSaveRVA;
    SeedSpecialChoices(); auto engine=PHCreateStageEngine(); auto s=ReadPage(engine);
    const auto original=input;
    Check(!std::strcmp(s.floors[0].name,"最初の道") && !std::strcmp(s.floors[1].name,"試練の道") &&
        PHStageNextFloor(s)==3 && PHStageChosenFloorAvailable(s,9) &&
        [engine perform:PHStageSelectFloor floor:9 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "ordinary floor selection still requires the canonical first uncleared row");
    invisible=true;
    Check([engine perform:PHStageSelectChosenFloor floor:9 expected:&s reason:&reason]==PHStageActionDeferred && scrolls==1 && !writes,
        "chosen Special floor scrolls its own actual row without issuing a tap");
    s=ReadPage(engine);
    Check([engine perform:PHStageSelectChosenFloor floor:9 expected:&s reason:&reason]==PHStageActionSent &&
        [engine finishInput:&reason] && [engine continueInput:Frame() reason:&reason] &&
        [engine finishInput:&reason] && writes==4 && input==original,
        "later canonical Special floor gets one down/up pair using the reversed visible row");
    for (unsigned scenario=0;scenario<10;++scenario) {
        SeedSpecialChoices(); engine=PHCreateStageEngine();
        if (scenario==0) ClearFloor(700,9);
        if (scenario==1) { Put<uint16_t>(Menu+43070,1); Put<uint16_t>(Menu+43072,3); }
        if (scenario==2) Put<uint16_t>(save+PHStageFloorsOffset+220+22,0);
        if (scenario==3) Put<uint16_t>(save+PHStageStaminaOffset,9);
        if (scenario==4) Put<uint16_t>(save+PHStageStaminaOffset+2,9);
        if (scenario==5) { Put<uint16_t>(Menu+7756,0); Put<uint8_t>(save+PHStageParentsOffset+34,0); }
        if (scenario==6) Put<uint16_t>(Objects+1024+84,2);
        s=ReadPage(engine);
        if (scenario==7) Put<uint8_t>(save+PHStageParentsOffset+7,0);
        if (scenario==8) changeDeckOnTransform=true;
        Check([engine perform:PHStageSelectChosenFloor floor:scenario==9 ? 8 : 9 expected:&s reason:&reason]==PHStageActionRejected && !writes,
            "chosen native input rejects Clear, unavailable, unplayable, unaffordable, wrong category, disabled or expired rows");
    }
    for (unsigned scenario=0;scenario<4;++scenario) {
        SeedSpecialChoices(); engine=PHCreateStageEngine(); s=ReadPage(engine);
        Check([engine perform:PHStageSelectChosenFloor floor:9 expected:&s reason:&reason]==PHStageActionSent &&
            [engine finishInput:&reason],"chosen floor stages a down before revalidation");
        if (scenario==0) ClearFloor(700,9);
        if (scenario==1) { Put<uint16_t>(Menu+43072,3); Put<uint16_t>(Menu+43074,9); }
        if (scenario==2) Put<uint16_t>(save+PHStageStaminaOffset,9);
        if (scenario==3) Put<uint8_t>(save+PHStageParentsOffset+7,0);
        Check(![engine continueInput:Frame() reason:&reason] && ![engine inputStaged] && writes==2,
            "Clear, row remapping, stamina loss and Special expiry revoke the chosen paired release");
    }
    for (unsigned scenario=0;scenario<4;++scenario) {
        SeedSpecialChoices(); engine=PHCreateStageEngine();
        if (scenario==0) Put<uintptr_t>(Objects+3016,UINTPTR_MAX-4);
        if (scenario==1) Put<uint32_t>(save+PHStageFloorsOffset+220,0x1000000);
        if (scenario==2) std::memset(reinterpret_cast<void *>(Objects+3148),'x',256);
        if (scenario==3) { Put<uint8_t>(Objects+3148,'#'); Put<uint8_t>(Objects+3149,0); }
        s=ReadPage(engine);
        Check(!s.floors[1].name[0] && PHStageChosenFloorAvailable(s,9) && !writes,
            "missing, overlong and malformed optional names fall back without altering native floor eligibility");
    }
}
