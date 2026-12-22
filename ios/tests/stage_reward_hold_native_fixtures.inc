static void StageRewardHoldNativeCases() {
    NSString *reason=nil;
    for (uint16_t result : {6,8,9,10}) {
        StagePresentationSeed(81,result); auto engine=PHCreateStageEngine(); auto s=ReadPage(engine);
        const auto original=input;
        Check([engine perform:PHStageRewardHold floor:3 expected:&s reason:&reason]==PHStageActionSent,
            "reviewed reward count subpage grants one bounded hold");
        uintptr_t held=0; Read(Header+PHBattleInputRVA,held);
        auto *bytes=reinterpret_cast<uint8_t *>(held);
        double began=0; float duration=0;
        std::memcpy(&began,bytes+232,sizeof(began)); std::memcpy(&duration,bytes+192,sizeof(duration));
        Check(bytes[213]==1 && bytes[214]==1 && !bytes[215] && duration==0,
            "reward hold begins once with no fabricated elapsed duration");
        // Model the native updater's retained frame bank; production must
        // preserve it, and only native processing may compute duration.
        bytes[1320+219]=1; Store<float>(bytes+192,0.3f);
        [engine finishInput:&reason]; StageTestInputTime+=0.3;
        Check([engine continueInput:Frame() reason:&reason] && [engine inputStaged],
            "same counting page continues its held lease");
        double stillBegan=0; std::memcpy(&stillBegan,bytes+232,sizeof(stillBegan));
        std::memcpy(&duration,bytes+192,sizeof(duration));
        Check(!bytes[213] && bytes[214]==1 && !bytes[215] && bytes[1320+219]==1 &&
            stillBegan==began && duration==0.3f,
            "continuation retains native timing/frame bank without repeated began or reset");
        [engine finishInput:&reason]; StageTestInputTime=101.25;
        Check([engine continueInput:Frame() reason:&reason] && [engine inputStaged] &&
            !bytes[213] && !bytes[214] && bytes[215]==1,
            "time bound produces exactly one paired release on the same page");
        [engine finishInput:&reason]; const auto count=writes;
        Check([engine continueInput:Frame() reason:&reason] && ![engine inputStaged] && writes==count && input==original,
            "expired hold never repeats and real touch records remain untouched");
    }
    StagePresentationSeed(81,10); auto engine=PHCreateStageEngine(); auto s=ReadPage(engine);
    [engine perform:PHStageRewardHold floor:3 expected:&s reason:&reason]; [engine finishInput:&reason];
    for (unsigned frame=1;frame<90;++frame) {
        Check([engine continueInput:Frame() reason:&reason] && [engine inputStaged],"bounded reward hold continues before frame cap");
        [engine finishInput:&reason];
    }
    Check([engine continueInput:Frame() reason:&reason] && [engine inputStaged],"frame cap releases even with a stalled test clock");
    uintptr_t held=0; Read(Header+PHBattleInputRVA,held);
    Check(!reinterpret_cast<uint8_t *>(held)[214] && reinterpret_cast<uint8_t *>(held)[215],"frame cap is an up, never another down");
    [engine finishInput:&reason];

    StagePresentationSeed(81,10); engine=PHCreateStageEngine(); s=ReadPage(engine);
    [engine perform:PHStageRewardHold floor:3 expected:&s reason:&reason]; [engine finishInput:&reason];
    StageTestInputTime=101.24; presentationChangeOnTransform=5;
    Check([engine continueInput:Frame() reason:&reason] && [engine inputStaged],
        "hold expiry during coordinate conversion produces its same-page release");
    Read(Header+PHBattleInputRVA,held);
    Check(!reinterpret_cast<uint8_t *>(held)[214] && reinterpret_cast<uint8_t *>(held)[215],
        "final clock read cannot extend a hold past the duration cap");
    [engine finishInput:&reason];

    for (unsigned fault=0;fault<3;++fault) {
        StagePresentationSeed(81,10); engine=PHCreateStageEngine(); s=ReadPage(engine);
        const auto original=input;
        [engine perform:PHStageRewardHold floor:3 expected:&s reason:&reason];
        Read(Header+PHBattleInputRVA,held); auto *bytes=reinterpret_cast<uint8_t *>(held);
        // Retained native held/latch state, as produced by 0x100069D14.
        bytes[1320+214]=bytes[1320+219]=bytes[2641]=1;
        if (fault==0) {
            [engine cancelInput]; // Stop after staging, before another native draw.
        } else {
            failWrite=fault==1;
            unreadableInputByte=fault==2 ? Header+PHBattleInputRVA : 0;
            Check(![engine finishInput:&reason] && [engine inputStaged],
                "restoration fault retains the allocation until the original pointer is restored");
        }
        PHInputState quiet{};
        Check(PHInputDecode(bytes,PHInputDataSize,&quiet) && PHInputIsQuiet(&quiet) &&
            !bytes[1320+219] && input==original,
            "Stop or restore failure clears both private banks without touching real input");
        // Native updater derives up only from the former-held latch. A page
        // transition while restoration is pending must see no such event.
        Put<uint16_t>(Menu+3792,40);
        Check(!bytes[213] && !bytes[214] && !bytes[215] && !bytes[1320+214] && !bytes[1320+215] && !bytes[1320+219],
            "a later result control receives neither held nor a derived release during recovery");
        failWrite=false; unreadableInputByte=0;
        Check([engine finishInput:&reason] && ![engine inputStaged],"quiet faulted lease can still restore its original owner");
        const auto restoredWrites=writes;
        Check([engine continueInput:Frame() reason:&reason] && ![engine inputStaged] && writes==restoredWrites,
            "cancelled/faulted hold is not resurrected after successful pointer restoration");
    }

    for (uint16_t next : {9,15,16,20,40,81,85,88}) {
        StagePresentationSeed(81,10); engine=PHCreateStageEngine(); s=ReadPage(engine);
        [engine perform:PHStageRewardHold floor:3 expected:&s reason:&reason]; [engine finishInput:&reason];
        Put<uint16_t>(Menu+3792,next);
        Check([engine continueInput:Frame() reason:&reason] && ![engine inputStaged] && writes==2,
            "page transition retires hold without down/up in rank, sale, Next or the next count");
    }
    for (uint16_t result : {0,5,7,11,15,16,20,40,81,85,88}) {
        StagePresentationSeed(81,result); engine=PHCreateStageEngine(); s=ReadPage(engine);
        Check([engine perform:PHStageRewardHold floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
            "unreviewed subpages and interactive reward controls cannot start a hold");
    }
    for (unsigned changed=0;changed<10;++changed) {
        StagePresentationSeed(81,10); engine=PHCreateStageEngine(); s=ReadPage(engine);
        [engine perform:PHStageRewardHold floor:3 expected:&s reason:&reason]; [engine finishInput:&reason];
        auto frame=Frame();
        if (changed==0) Put<uint8_t>(Input+213,1);
        if (changed==1) Put<uint8_t>(Header+PHBattleEntryHashRVA,2);
        if (changed==2) Put<uint8_t>(Header+PHSaveRVA+PHPrimaryDecksOffset+10,1);
        if (changed==3) Put<uintptr_t>(Menu+10128,Objects+2048);
        if (changed==4) Put<uint16_t>(Header+PHStageViewportRVA,768);
        if (changed==5) Put<uintptr_t>(Header+PHBattleInputRVA,Objects+8000);
        if (changed==6) frame.enabled=false;
        if (changed==7) ++frame.epoch;
        if (changed==8) StageTestInputTime=99;
        if (changed==9) [engine cancelInput];
        [engine continueInput:frame reason:&reason];
        Check(![engine inputStaged] && writes==2,"manual/identity/deck/modal/layout/owner/permission/clock/Stop change cancels held input");
        [engine cancelInput];
    }
    StagePresentationSeed(81,10); engine=PHCreateStageEngine(); s=ReadPage(engine); presentationChangeOnTransform=4;
    Check([engine perform:PHStageRewardHold floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "hold rechecks entry hash after coordinate conversion before its first down");
    for (uintptr_t rva : {PHStageRewardHoldUpdateGuardRVA,PHStageRewardHoldDurationGuardRVA}) {
        StagePresentationSeed(81,10); engine=PHCreateStageEngine(); s=ReadPage(engine);
        Put<uint8_t>(Header+rva,0);
        Check([engine perform:PHStageRewardHold floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
            "changed native duration/updater code cannot grant a hold");
    }
}
