// Native type 11 rebuilds effective levels from battle EXP, independently of
// the configured profile cap. These cases are pending an authorized test run.
static void ConfigureSpecialLevels(Fixture &f) {
    Fixture::put<uint16_t>((uintptr_t)f.dungeon.data() + PHBattleDungeonTypeOffset,11);
    for (unsigned i=0;i<6;++i) {
        Fixture::encode(f.member(i)+PHBattleMemberExperienceOffset,0);
        Fixture::put<uint16_t>(f.member(i)+0x510,1);
        std::memcpy(f.originals[i],(void *)f.member(i),sizeof(f.originals[i]));
        const uintptr_t card=(uintptr_t)f.catalog.data()+(200+i)*PHBattleCatalogStride;
        Fixture::put<uint32_t>(card+PHBattleCatalogExperienceOffset,4000000);
        Fixture::put<float>(card+PHBattleCatalogExperienceCurveOffset,2.5f);
    }
    f.shadows();
}

static void TestSpecialLevelProfiles() {
    for (unsigned scenario=0;scenario<9;++scenario) {
        Fixture f; ConfigureSpecialLevels(f); f.enter();
        PHBattleLoadout team[6];
        for (unsigned i=0;i<6;++i) { team[i]=Loadout(i); team[i].level=120; f.awakening(200+i,0,21); }
        if (scenario==1) ConfigureDisabledAssists(f);
        if (scenario==2) f.corruptAppliedLevel=true;
        if (scenario==3) f.corruptAppliedSkillLevel=true;
        if (scenario==4) f.corruptAppliedExtraByte=4;
        if (scenario==5) f.corruptAppliedAssistByte=0;
        if (scenario==6) f.failRebuild=4;
        if (scenario==7) f.changeSpecialTypeOnRebuild=true;
        if (scenario==8) f.changeSpecialExperienceOnRebuild=true;
        id<PHBattleEngine> engine=PHCreateBattleEngine(); const auto before=f.state(engine);
        PHBattleMember output[6]{}; uint16_t boost=77; NSString *reason=nil;
        const auto result=[engine applyEntryLoadouts:team mask:63 state:&before members:output initialBoost:&boost reason:&reason];
        const auto after=f.state(engine);
        if (scenario<2) {
            Check(result==PHBattleMutationApplied && boost==8 && f.hpInitializations==1,
                "zero-EXP special entry accepts native Lv1 and retains native initial SB and HP calculation");
            for (unsigned i=0;i<6;++i) Check(output[i].level==1 && output[i].providerToken &&
                output[i].baseID==200+i && Fixture::get<uint16_t>(f.parameter(i)+6)==120 &&
                Fixture::decode(f.member(i)+PHBattleMemberExperienceOffset)==0,
                "effective level stays 1 while the installed profile cap remains 120 and EXP is untouched");
            Fixture::Set32(f.impl()+PHBattlePhaseOffset,2);
            for (unsigned i=0;i<6;++i) {
                const auto current=f.state(engine);
                Check([engine restoreLoadout:&before.members[i] state:&current slot:i reason:&reason]==PHBattleMutationApplied,
                    "special-level original sources still restore at their native effective level");
            }
        } else {
            Check(result==PHBattleMutationRolledBack && boost==77 && SameEntryMembers(before,after,YES) &&
                after.hpMatches && after.digestMatches && after.hp==before.hp,
                "special-level allowance never masks cultivation, assist, rule, EXP or partial transaction failure");
            if (scenario==2) Check([reason containsString:@"等級 1→98"] && [reason containsString:@"配方 120"],
                "special-level mismatch reports effective expectation separately from configured cap");
        }
        Check(f.allocated==f.released,"special-level restore and rollback release every owned parameter lease");
    }
    for (unsigned scenario=0;scenario<10;++scenario) {
        Fixture f; ConfigureSpecialLevels(f); if (scenario) f.enter();
        PHBattleLoadout team[6]{}; team[0]=Loadout(); team[0].level=120;
        const uintptr_t exp=f.member(0)+PHBattleMemberExperienceOffset;
        const uintptr_t card=(uintptr_t)f.catalog.data()+200*PHBattleCatalogStride;
        if (scenario==1) Fixture::encode(exp,1);
        if (scenario==2) Fixture::put<uint32_t>(exp+12,1); // Disagreeing protected copy.
        if (scenario==3) f.failReadAddress=exp;
        if (scenario==4) f.failReadAddress=(uintptr_t)f.dungeon.data()+PHBattleDungeonTypeOffset;
        if (scenario==5) Fixture::put<uint32_t>(card+PHBattleCatalogExperienceOffset,1); // Level-2 threshold rounds to zero.
        if (scenario==6) Fixture::put<float>(card+PHBattleCatalogExperienceCurveOffset,NAN);
        if (scenario==7) Fixture::put<uint16_t>(f.member(0)+0x510,2);
        if (scenario==9) {
            team[5]=Loadout(5); team[5].level=120;
            Fixture::encode(f.member(5)+PHBattleMemberExperienceOffset,1);
        }
        f.shadows();
        id<PHBattleEngine> engine=PHCreateBattleEngine(); const auto before=f.state(engine);
        if (scenario==8) f.image[PHBattleSpecialLevelBranchGuardRVA]^=1;
        PHBattleMember output[6]{}; uint16_t boost=77;
        const unsigned writes=f.writeCalls, rebuilds=f.rebuilds;
        auto result=scenario ? [engine applyEntryLoadouts:team mask:(scenario==9 ? 33 : 1) state:&before
            members:output initialBoost:&boost reason:nullptr] :
            [engine applyLoadout:team state:&before slot:0 member:output reason:nullptr];
        Check(result==PHBattleMutationRejected && f.writeCalls==writes && f.rebuilds==rebuilds && !f.allocated && boost==77,
            "unknown or unsupported special-level context rejects before any member mutation or allocation");
    }
    {
        Fixture f; f.enter(); f.corruptAppliedLevel=true;
        PHBattleLoadout team[6]{}; team[0]=Loadout(); team[0].level=120;
        id<PHBattleEngine> engine=PHCreateBattleEngine(); const auto before=f.state(engine);
        PHBattleMember output[6]{}; uint16_t boost=77;
        Check([engine applyEntryLoadouts:team mask:1 state:&before members:output initialBoost:&boost reason:nullptr]==
            PHBattleMutationRolledBack,"ordinary dungeons still require exactly the configured level");
    }
    std::puts("Special-level entry cases exercised: 20 zero-EXP, native level, strict cultivation, rollback and preflight scenarios");
}
