// JP 23.7.0 draws menu77's part 16389 at 0x1002EB378 and checks the
// Challenge rectangle independently at 0x1002E93FC.
static void StageEntrySeed() {
    Seed();
    const uintptr_t handler=Header+PHStageEntryHandlerRVA;
    Put<uint32_t>(Menu+7644,77); Put<uint32_t>(Menu+7648,77); Put<uint16_t>(Menu+7762,3);
    Put<uint16_t>(Menu+7756,12); Put<uint8_t>(Header+PHSaveRVA+PHStageParentsOffset+34,12);
    Put<uintptr_t>(Objects+24,handler); Put<uintptr_t>(handler,Header+PHStageEntryVtableRVA);
    Put<uintptr_t>(handler+48,Menu); Put<int16_t>(handler+56,500);
    Put<float>(handler+24,1); Put<float>(handler+28,1);
    Put<uint32_t>(Menu+43600,42); Put<uint32_t>(Menu+43912,7001);
    Put<int32_t>(Objects+256,-1);
    Put<uint16_t>(Objects+1024+42,16389); Put<uintptr_t>(Objects+1024,Header+0x114d030);
    Put<uintptr_t>(Header+PHStageSpriteManagerRVA,Objects+2048);
    Put<uintptr_t>(Objects+2048+16,Objects+4096);
    Put<int16_t>(Objects+4096+16*167+8,320); Put<int16_t>(Objects+4096+16*167+10,80);
    // Give the old sprite a valid height far enough away to miss the button.
    Put<int16_t>(Objects+4096+16*1758+10,320);
    Put<int16_t>(Objects+4096+16*1779+8,200); Put<int16_t>(Objects+4096+16*1779+10,64);
    Put<uint32_t>(Header+PHStageLayoutRVA,2);
}

static void StageEntryNativeCases() {
    NSString *reason=nil;
    const uintptr_t handler=Header+PHStageEntryHandlerRVA;
    StageEntrySeed(); auto engine=PHCreateStageEngine(); auto s=ReadPage(engine);
    Check(!Button(s.window,16390),"actual entry fixture contains no generic Challenge button");
    const auto original=input;
    Check(s.category==12 && [engine perform:PHStageEnter floor:3 expected:&s reason:&reason]==PHStageActionSent,
        "Stage menu77 can press the native Challenge hit box without an invented button object");
    uintptr_t staged=0; Read(Header+PHBattleInputRVA,staged);
    // Only inspect the owned manager after the public inputStaged receipt.
    if ([engine inputStaged]) {
        float point[2]{}; std::memcpy(point,reinterpret_cast<const void *>(staged+36),sizeof(point));
        Check(point[0]==320 && point[1]==770,"tall native layout uses the drawn Challenge centre");
    }
    Check([engine finishInput:&reason] && writes==2 && input==original,"entry down restores the real input manager");
    Check([engine perform:PHStageEnter floor:3 expected:&s reason:&reason]==PHStageActionRejected && writes==2,
        "pending Challenge gesture cannot be sent twice");
    Put<int32_t>(Objects+256,16390); // Native handler acknowledged the down frame.
    Check([engine continueInput:Frame() reason:&reason] && [engine inputStaged],
        "only the native Challenge tracking ID authorizes its paired release");
    Check([engine finishInput:&reason] && writes==4 && input==original,"entry up restores original input without account writes");
    Check([engine continueInput:Frame() reason:&reason] && ![engine inputStaged] && writes==4,
        "completed Challenge gesture does not repeat its release");

    for (unsigned variant=0;variant<4;++variant) {
        StageEntrySeed(); engine=PHCreateStageEngine(); const uintptr_t save=Header+PHSaveRVA;
        Put<uint16_t>(Menu+7756,variant==2 ? 0 : 1); Put<uint8_t>(save+0x88be,1);
        Put<uint8_t>(save+PHStageParentsOffset+34,variant==2 ? 0 : 1); Put<uint8_t>(save+PHStageParentsOffset+7,1);
        Put<uint16_t>(Menu+42968,1); Put<uint16_t>(Menu+10188,1); Put<uint16_t>(Menu+10190,700);
        Put<uint16_t>(Menu+43586,variant==1 ? 1 : 0); s=ReadPage(engine);
        const auto result=[engine perform:PHStageEnter floor:3 expected:&s reason:&reason];
        if (variant==1 || variant==2) Check(result==PHStageActionRejected && !writes,"nonzero source and a saved Special mode on a normal page never enter");
        else {
            Check(result==PHStageActionSent,"ordinary Special may use the native Challenge button");
            [engine finishInput:&reason]; Put<int32_t>(Objects+256,16390);
            if (variant==0) {
                Put<uint32_t>(save+PHStageParentsOffset+12,1);
                Check(![engine continueInput:Frame() reason:&reason] && writes==2,"Special route changed between Challenge down and up");
            } else {
                Check([engine continueInput:Frame() reason:&reason] && [engine finishInput:&reason] && writes==4 && input==original,
                    "a stable Special entry completes one native Challenge gesture after tracking 16390");
            }
        }
    }

    for (unsigned variant=0;variant<3;++variant) {
        StageEntrySeed(); engine=PHCreateStageEngine();
        float x=320, y=682;
        if (variant==0) Put<uint32_t>(Header+PHStageLayoutRVA,0);
        if (variant==1) {
            Put<uint32_t>(Header+PHStageLayoutRVA,0); Put<uint8_t>(Header+PHStageTallLayoutRVA,1); y=770;
        }
        if (variant==2) {
            Put<uint16_t>(Header+PHStageViewportRVA,1024); Put<uint16_t>(Header+PHStageViewportRVA+2,1366);
            Put<int16_t>(handler+56,620); x=512; y=945;
        }
        s=ReadPage(engine);
        Check([engine perform:PHStageEnter floor:3 expected:&s reason:&reason]==PHStageActionSent,
            "legacy, tall override and wide entry layouts remain native-driven");
        Read(Header+PHBattleInputRVA,staged);
        if ([engine inputStaged]) {
            float point[2]{}; std::memcpy(point,reinterpret_cast<const void *>(staged+36),sizeof(point));
            Check(point[0]==x && point[1]==y,"entry gesture follows the selected native layout");
        }
        [engine finishInput:&reason]; [engine cancelInput];
    }
    for (unsigned variant=0;variant<2;++variant) {
        StageEntrySeed(); engine=PHCreateStageEngine();
        if (variant==0) Put<int16_t>(handler+56,-1);
        else Put<float>(handler+24,0.5f);
        s=ReadPage(engine); reason=nil;
        Check([engine perform:PHStageEnter floor:3 expected:&s reason:&reason]==PHStageActionDeferred && !writes && !scrolls && reason.length,
            "undrawn or animating Challenge waits without tapping or scrolling");
        Put<int16_t>(handler+56,500); Put<float>(handler+24,1); s=ReadPage(engine);
        Check([engine perform:PHStageEnter floor:3 expected:&s reason:&reason]==PHStageActionSent,
            "completed native layout can be used after a deferred observation");
        [engine finishInput:&reason]; [engine cancelInput];
    }
    for (unsigned variant=0;variant<8;++variant) {
        StageEntrySeed(); engine=PHCreateStageEngine();
        switch (variant) {
            case 0: Put<uintptr_t>(Header+PHStageSpriteManagerRVA,1); break;
            case 1: Put<uintptr_t>(Objects+2048+16,UINTPTR_MAX-8); break;
            case 2: Put<int16_t>(Objects+4096+16*167+10,-1); break;
            case 3: Put<uint16_t>(Header+PHStageViewportRVA+2,640); break;
            case 4: Put<uintptr_t>(handler+48,Menu+8); break;
            case 5: Put<int32_t>(Objects+256,16389); break;
            case 6: Put<uint16_t>(Header+PHSaveRVA+PHStageStaminaOffset,9); break;
            case 7: Put<int16_t>(Objects+4096+16*1779+10,0); break;
        }
        s=ReadPage(engine); reason=nil;
        Check([engine perform:PHStageEnter floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes && !scrolls && reason.length,
            "invalid entry geometry, tracking or stamina refuses input with a specific reason");
    }
    StageEntrySeed(); engine=PHCreateStageEngine(); s=ReadPage(engine); changeEntryOnTransform=true; reason=nil;
    Check([engine perform:PHStageEnter floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes && reason.length,
        "entry layout change during coordinate conversion revokes before down");
    for (unsigned variant=0;variant<5;++variant) {
        StageEntrySeed(); engine=PHCreateStageEngine(); s=ReadPage(engine);
        Check([engine perform:PHStageEnter floor:3 expected:&s reason:&reason]==PHStageActionSent,"begin entry release-revalidation fixture");
        [engine finishInput:&reason]; Put<int32_t>(Objects+256,16390);
        if (variant==0) Put<int16_t>(handler+56,600);
        if (variant==1) Put<int32_t>(Objects+256,-1);
        if (variant==2) Put<uint16_t>(Header+PHSaveRVA+PHStageStaminaOffset,9);
        if (variant==3) Put<int16_t>(Objects+4096+16*1779+10,96);
        if (variant==4) Put<int32_t>(Objects+256,16389);
        reason=nil;
        Check(![engine continueInput:Frame() reason:&reason] && ![engine inputStaged] && writes==2 && reason.length,
            "changed geometry, missing native down acknowledgement or stamina revokes entry release");
        if (variant==1 || variant==4)
            Check([reason containsString:variant==1 ? @"tracking=-1" : @"tracking=16389"] && [reason containsString:@"16390"],
                "missing and conflicting native down receipts identify the observed and required tracking IDs");
        [engine cancelInput];
    }
}
