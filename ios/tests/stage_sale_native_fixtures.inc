static void SeedSale(bool dialog=false) {
    Seed(); saleGeometry=true;
    const uintptr_t save=Header+PHSaveRVA, window=Objects+256;
    Put<uint16_t>(Menu+3790,81); Put<uint16_t>(Menu+3792,dialog ? 81 : 40);
    Put<int16_t>(Menu+10038,-1); Put<uint16_t>(save+PHBattleDungeonOffset,700);
    Put<uint16_t>(save+PHBattleDungeonOffset+2,3); Put<uint8_t>(Header+PHBattleEntryHashRVA,1);
    Put<uint32_t>(Menu+9964,0x78); Put<float>(Menu+PHStageSaleAlphaOffset,1); Put<float>(Menu+PHStageSaleAlphaOffset+4,1);
    Put<int16_t>(save+PHStageDropCountOffset,3); Put<uint16_t>(save+PHStageOwnedCountOffset,3);
    Put<uint32_t>(save+PHBattleCatalogCountOffset,128);
    Put<uintptr_t>(save+PHBattleCatalogPointerOffset,Header+0x1000000);
    for (unsigned i=0;i<3;++i) {
        Put<uint32_t>(save+PHStageDropInstancesOffset+4*i,1001+i);
        Put<uint16_t>(Menu+8444+40*i,100+i);
        Put<uint32_t>(Header+0x1000000+840*(100+i),100+i);
        Put<uint8_t>(Header+0x1000000+840*(100+i)+80,1);
        Put<uint8_t>(Header+0x1000000+840*(100+i)+81,UINT8_MAX);
        Put<uint8_t>(Header+0x1000000+840*(100+i)+178,UINT8_MAX);
        Put<uint32_t>(save+PHStageOwnedBucketsOffset+4*((1001+i)&255),i);
        Put<uint32_t>(save+PHStageOwnedRecordsOffset+72*i+8,1001+i);
        Put<uint16_t>(save+PHStageOwnedRecordsOffset+72*i+16,100+i);
    }
    Put<uint16_t>(save+PHStageOwnedRecordsOffset+72+36,8); // Native locked item is preserved.
    Put<int32_t>(window,-1); Put<float>(window+368,1); Put<uint16_t>(window+338,7);
    Put<uintptr_t>(window+152,Header+PHStageSaleDefinitionRVA);
    Put<uintptr_t>(window+480,Header+PHStageSaleCallbackRVA); Put<uintptr_t>(window+192,Menu);
    Put<int8_t>(Header+PHStageSaleCallbackRVA+8,-1);
    const uintptr_t parts[]={Objects+1024,Objects+1280,Objects+1536};
    for (unsigned i=0;i<3;++i) {
        const uintptr_t part=parts[i];
        Put<uintptr_t>(part,Header+(i==0 ? PHStageSaleGridVtableRVA : PHStageButtonVtableRVA));
        Put<uintptr_t>(part+8,i==2 ? 0 : parts[i+1]); Put<uintptr_t>(part+64,window);
        Put<uint16_t>(part+42,i==0 ? 9627 : i==1 ? 9625 : 9626); Put<int8_t>(part+79,-1);
        Put<float>(part+24,i==0 ? 336 : 104); Put<float>(part+28,i==0 ? 112 : 80);
        Put<float>(part+32,i==0 ? 320 : i==1 ? 240 : 400); Put<float>(part+36,i==0 ? 450 : 650);
    }
    Put<uint16_t>(parts[0]+40,55); Put<uint32_t>(parts[0]+84,4);
    if (dialog) Put<uintptr_t>(Menu+8264,window);
}
static PHStageState ReadSalePage(id<PHStageEngine> engine) {
    auto s=ReadPage(engine); NSString *reason=nil;
    Check([engine readSale:&s reason:&reason],"native sale page readable"); return s;
}
static void SelectSale(unsigned mask) {
    unsigned count=0;
    for (unsigned i=0;i<3;++i) if (mask&(1u<<i)) {
        Put<uint32_t>(Menu+9724+4*count,1001+i); Put<int8_t>(Menu+9852+count,int8_t(i)); ++count;
    }
    Put<uint8_t>(Menu+8442,uint8_t(count));
}
static void StageSaleNativeCases() {
    NSString *reason=nil;
    for (bool matches : {false,true}) {
        SeedSale(); auto special=PHCreateStageEngine(); PHStageState page{};
        Put<uint16_t>(Menu+7756,1); Put<uint16_t>(Header+PHBattleModeRVA,matches ? 1 : 0);
        const BOOL read=[special read:&page frame:Frame() reason:&reason];
        Check(read==matches && (!read || ([special readSale:&page reason:&reason] && page.sale.eligible==5)) && !writes,
            "Special results and optional sale require the same single-player mode and preserve the usual drop policy");
    }
    SeedSale(); auto engine=PHCreateStageEngine(); auto s=ReadSalePage(engine);
    Check(s.sale.count==3 && s.sale.eligible==5 && s.sale.openReady,"only eligible current-result instances are sale candidates");
    const auto original=input;
    Check([engine perform:PHStageSaleOpen floor:3 expected:&s reason:&reason]==PHStageActionSent,"sale opens through native input");
    [engine finishInput:&reason]; Put<uint32_t>(Menu+9964,0x18);
    Check([engine continueInput:Frame() reason:&reason],"sale open release requires native pressed flag");
    [engine finishInput:&reason]; Check(input==original && writes==4,"sale never writes BOX, request buffers or original input");
    SeedSale(); engine=PHCreateStageEngine(); Put<float>(Menu+PHStageSaleAlphaOffset,0.5); s=ReadSalePage(engine);
    Check([engine perform:PHStageSaleOpen floor:3 expected:&s reason:&reason]==PHStageActionDeferred && !writes,"sale waits for native button animation");

    SeedSale(true); engine=PHCreateStageEngine();
    Put<uint8_t>(Header+0x1000000+840*101+80,0);
    Put<uint16_t>(Header+PHSaveRVA+PHStageOwnedRecordsOffset+72+36,0);
    s=ReadSalePage(engine); const PHStageSale mixedBefore=s.sale;
    Check(s.sale.eligible==5 && s.sale.keptEvolution==2 && s.sale.keptStackable==2,
        "mixed result retains unlocked evolution material while ordinary drops remain eligible");
    Check(s.sale.dialog && s.sale.serial==7 && s.interactive,"sale dialog binds definition callback owner and pool serial");
    Check([engine perform:PHStageSaleSelect floor:3 expected:&s reason:&reason]==PHStageActionSent,"sale selects the first eligible native grid cell");
    [engine finishInput:&reason]; SelectSale(1); Put<int8_t>(Header+PHStageSaleCallbackRVA+8,0);
    Check([engine continueInput:Frame() reason:&reason],"selection up accepts exactly the item selected by down");
    [engine finishInput:&reason]; Put<int8_t>(Header+PHStageSaleCallbackRVA+8,-1);
    s=ReadSalePage(engine);
    Check([engine perform:PHStageSaleSelect floor:3 expected:&s reason:&reason]==PHStageActionSent,"selection skips retained evolution material");
    [engine finishInput:&reason]; SelectSale(5); Put<int8_t>(Header+PHStageSaleCallbackRVA+8,2);
    Check([engine continueInput:Frame() reason:&reason],"second selection receives its bound release");
    [engine finishInput:&reason]; Put<int8_t>(Header+PHStageSaleCallbackRVA+8,-1); s=ReadSalePage(engine);
    Check([engine perform:PHStageSaleConfirm floor:3 expected:&s reason:&reason]==PHStageActionSent,"exact native basket permits confirm");
    [engine finishInput:&reason]; Put<int32_t>(Objects+256,9625);
    Check([engine continueInput:Frame() reason:&reason],"sale confirmation requires matching native button down");
    [engine finishInput:&reason];
    Put<uint16_t>(Menu+3792,40); Put<uintptr_t>(Menu+8264,0);
    Put<uint8_t>(Header+PHSaveRVA+PHStageDropFlagsOffset,1); Put<uint8_t>(Header+PHSaveRVA+PHStageDropFlagsOffset+2,1);
    s=ReadSalePage(engine);
    Check(s.sale.sold==5 && !s.sale.eligible && s.sale.keptEvolution==2 && s.sale.keptStackable==2 &&
        PHStageSameDrops(mixedBefore,s.sale,true),
        "native sold receipts cover only selected ordinary drops and preserve the bound material masks");

    for (int scenario=0;scenario<14;++scenario) {
        SeedSale(true); engine=PHCreateStageEngine(); SelectSale(5); s=ReadSalePage(engine); writes=0;
        switch (scenario) {
            case 0: Put<uintptr_t>(Objects+256+152,Header+PHStageClearTipsDefinitionRVA); break;
            case 1: Put<uint16_t>(Objects+256+338,8); break;
            case 2: Put<uintptr_t>(Objects+256+192,Menu+8); break;
            case 3: Put<uint16_t>(Header+PHSaveRVA+PHStageOwnedRecordsOffset+36,8); break;
            case 4: Put<uint32_t>(Menu+9724,9999); break;
            case 5: SelectSale(1); break;
            case 6: Put<uint8_t>(Header+PHBattleEntryHashRVA,2); break;
            case 7: Put<uint32_t>(Header+PHBattleMultiplayerRVA,1); break;
            case 8: changeSaleOnTransform=true; break;
            case 9: Put<uintptr_t>(Objects+1536+8,Objects+1024); break;
            case 10: Put<uint16_t>(Header+PHSaveRVA+PHBattleSourceModeOffset,1); break;
            case 11: Put<uint8_t>(Header+0x1000000+840*100+80,0); break;
            case 12: Put<uint8_t>(Header+0x1000000+840*100+178,14); break;
            case 13: changeSaleTypeOnTransform=true; break;
        }
        Check([engine perform:PHStageSaleConfirm floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
            "changed dialog, lock, basket, entry, mode, material type, transformation or cyclic parts revoke sale before input");
    }
    SeedSale(true); engine=PHCreateStageEngine(); s=ReadSalePage(engine);
    Check([engine perform:PHStageSaleSelect floor:3 expected:&s reason:&reason]==PHStageActionSent,
        "ordinary drop selection is staged before a classification change");
    [engine finishInput:&reason]; SelectSale(1); Put<int8_t>(Header+PHStageSaleCallbackRVA+8,0);
    Put<uint8_t>(Header+0x1000000+840*100+80,0); const unsigned beforeTypeChange=writes;
    Check(![engine continueInput:Frame() reason:&reason] && writes==beforeTypeChange,
        "a selected drop becoming evolution material revokes the pending release");
    [engine cancelInput];
    SeedSale(true); engine=PHCreateStageEngine(); s=ReadSalePage(engine);
    Check([engine perform:PHStageSaleSelect floor:3 expected:&s reason:&reason]==PHStageActionSent,"selection down staged for missing receipt case");
    [engine finishInput:&reason]; const unsigned before=writes;
    Check(![engine continueInput:Frame() reason:&reason] && writes==before,"missing selection receipt is not retried or released into a different basket");
    [engine cancelInput];
    SeedSale(true); engine=PHCreateStageEngine(); Put<float>(Objects+1024+36,650); s=ReadSalePage(engine);
    Check([engine perform:PHStageSaleSelect floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "grid cell overlapping sale button cannot submit while selecting");
    SeedSale(true); engine=PHCreateStageEngine(); Put<uint16_t>(Objects+1280+84,2); s=ReadSalePage(engine);
    Check([engine perform:PHStageSaleSelect floor:3 expected:&s reason:&reason]==PHStageActionSent,
        "disabled confirm button still supplies geometry while selecting the first drop");
    [engine cancelInput]; [engine finishInput:&reason]; writes=0; SelectSale(5); s=ReadSalePage(engine);
    Check([engine perform:PHStageSaleConfirm floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "selection never grants permission to bypass a disabled native confirm button");
    SeedSale(true); engine=PHCreateStageEngine(); Put<uint16_t>(Objects+1280+84,2);
    Put<float>(Objects+1024+36,650); s=ReadSalePage(engine);
    Check([engine perform:PHStageSaleSelect floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "disabled confirm button area is also excluded from grid selection");
    SeedSale(); engine=PHCreateStageEngine(); Put<int16_t>(Header+PHSaveRVA+PHStageDropCountOffset,33);
    s=ReadPage(engine); Check(![engine readSale:&s reason:&reason] && !writes,"oversized native result list is unknown, never truncated for sale");
    for (unsigned scenario=0;scenario<2;++scenario) {
        SeedSale(true); engine=PHCreateStageEngine(); const uintptr_t save=Header+PHSaveRVA;
        const uint32_t instance=scenario ? 0xffff0064u : 1001u;
        Put<uint32_t>(save+PHStageDropInstancesOffset,instance); Put<uint32_t>(save+PHStageDropInstancesOffset+8,instance);
        Put<uint16_t>(Menu+8444+80,100); Put<uint32_t>(save+PHStageOwnedRecordsOffset+8,instance);
        Put<uint32_t>(save+PHStageOwnedBucketsOffset+4u*(instance&255u),0);
        s=ReadPage(engine); const BOOL readable=[engine readSale:&s reason:&reason];
        Check(readable==BOOL(scenario) && (!readable || (!s.sale.eligible && s.sale.keptStackable==5)),
            "duplicate ordinary instance rejects while every row sharing a native stack key is retained");
        if (scenario) {
            Put<uint8_t>(Menu+8442,2); Put<uint32_t>(Menu+9724,instance); Put<uint32_t>(Menu+9728,instance);
            Put<int8_t>(Menu+9852,0); Put<int8_t>(Menu+9853,2); s=ReadPage(engine);
            Check(![engine readSale:&s reason:&reason] && !writes,
                "a native basket containing protected stack rows is rejected");
        }
    }
    // Every type position participates. Flag8 excludes native stacking but
    // never disables the separate evolution-material preservation policy.
    for (unsigned offset : {80u,81u,178u}) for (uint8_t type : {0,12,14,15}) for (bool excluded : {false,true}) {
        SeedSale(); engine=PHCreateStageEngine(); const uintptr_t card=Header+0x1000000+840*100;
        Put<uint8_t>(card+offset,type); Put<uint16_t>(card+826,excluded ? 8 : 0); s=ReadSalePage(engine);
        const bool keep=type==0 || !excluded;
        Check(s.sale.eligible==(keep ? 4u : 5u) && s.sale.keptEvolution==(type==0 ? 1u : 0u) &&
            s.sale.keptStackable==(excluded ? 0u : 1u),
            "evolution and native stackable types are retained, including secondary and tertiary types");
    }
    SeedSale(); engine=PHCreateStageEngine(); const uintptr_t save=Header+PHSaveRVA;
    Put<uint16_t>(save+PHStageOwnedCountOffset,0);
    Put<uint8_t>(Header+0x1000000+840*100+80,0);
    Put<uint8_t>(Header+0x1000000+840*101+80,12);
    Put<uint8_t>(Header+0x1000000+840*102+80,14); s=ReadSalePage(engine);
    Check(!s.sale.eligible && s.sale.keptEvolution==1 && s.sale.keptStackable==7 && !writes,
        "all-material result has no sale candidates and needs no owned-record sale lookup");
    SeedSale(); engine=PHCreateStageEngine();
    Put<uint32_t>(save+PHStageDropInstancesOffset,0xffff0064u);
    Put<uint8_t>(save+PHStageDropFlagsOffset,0x46); s=ReadSalePage(engine);
    Check(s.sale.eligible==4 && s.sale.keptStackable==1,
        "native merged stack row is retained without depending on merged quantity flags");
    for (unsigned offset : {80u,81u,178u}) {
        SeedSale(); engine=PHCreateStageEngine(); Put<uint8_t>(Header+0x1000000+840*100+offset,16);
        s=ReadPage(engine); Check(![engine readSale:&s reason:&reason] && !writes,
            "unknown material classification never falls back to an ordinary sale candidate");
    }
    for (unsigned offset : {80u,81u,178u,826u}) {
        SeedSale(); engine=PHCreateStageEngine(); unreadableSaleByte=Header+0x1000000+840*100+offset;
        s=ReadPage(engine); Check(![engine readSale:&s reason:&reason] && !writes,
            "unreadable material type or stacking flag cannot become an ordinary sale candidate");
    }
    for (uint16_t number : {797,3973,1547,1548,1549,1550,1551,3891,5739,11565}) {
        SeedSale(); engine=PHCreateStageEngine(); const uintptr_t save=Header+PHSaveRVA;
        Put<uint32_t>(save+PHBattleCatalogCountOffset,12000); Put<uint16_t>(Menu+8444,number);
        const uintptr_t card=Header+0x1000000+840u*number;
        Put<uint32_t>(card,number); Put<uint8_t>(card+80,1);
        Put<uint8_t>(card+81,UINT8_MAX); Put<uint8_t>(card+178,UINT8_MAX); s=ReadSalePage(engine);
        Check(s.sale.eligible==4,"native excluded material IDs are never selected");
    }
    for (uint8_t flag : {4,8,16,32}) {
        SeedSale(); engine=PHCreateStageEngine(); Put<uint8_t>(Header+PHSaveRVA+PHStageDropFlagsOffset,flag);
        s=ReadSalePage(engine); Check(s.sale.eligible==4,"native prohibited drop flags are preserved");
    }
    SeedSale(); engine=PHCreateStageEngine(); Put<int16_t>(Header+PHSaveRVA+PHStageDropCountOffset,0);
    s=ReadSalePage(engine); Check(!s.sale.count && !s.sale.eligible,"empty result is known with no sale candidates");
    SeedSale(true); engine=PHCreateStageEngine(); Put<int8_t>(Objects+1024+79,0); Put<float>(Objects+1024+36,1700);
    s=ReadSalePage(engine);
    Check([engine perform:PHStageSaleSelect floor:3 expected:&s reason:&reason]==PHStageActionDeferred && scrolls==1 && !writes,
        "offscreen sale cell scrolls through native geometry without selecting");
    s=ReadSalePage(engine);
    Check([engine perform:PHStageSaleSelect floor:3 expected:&s reason:&reason]==PHStageActionSent,
        "freshly visible sale row can be selected after scrolling");
    [engine cancelInput]; Check([engine finishInput:&reason],"Stop restores an already staged sale input pointer");
    const unsigned cancelledWrites=writes;
    Check([engine continueInput:Frame() reason:&reason] && writes==cancelledWrites && ![engine inputStaged],
        "cancelled sale never emits its pending release or a confirm");
}
