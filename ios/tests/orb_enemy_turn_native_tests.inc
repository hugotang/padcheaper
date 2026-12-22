static void EnemyTurnFixture(unsigned enemies=1) {
    EnemyDamageFixture();
    for (const auto &guard : EnemyTurnGuards)
        std::memcpy(reinterpret_cast<void *>(Header+guard.rva),guard.bytes,64);
    const uintptr_t wave=Header+PHOrbDungeonDumpWavesAddress;
    const uintptr_t enemy=Impl+PHOrbEnemyOffset;
    Put<uint16_t>(Header+PHOrbDungeonDumpCountAddress,1);
    Put<uint16_t>(wave+2,uint16_t(enemies));
    Put<uint8_t>(Impl+PHOrbStageNoSkyfallOffset,1);
    Put<uint16_t>(Impl+PHOrbObservationAssistVoidOffset,0);
    SetSurvivalHP(1051,2000);
    SetSkillRecord(900,109,{8,3,15000});
    for (unsigned slot : {0u,5u}) {
        const uintptr_t member=Impl+PHBattleMemberOffset+slot*PHBattleMemberStride;
        const uintptr_t row=Load<uintptr_t>(reinterpret_cast<const uint8_t *>(member+PHBattleCardParamOffset));
        Put<uint32_t>(row+PHOrbLeaderSkillOffset,900);
        Protected(member+PHBattleSourceSlotOffset,slot,0x6a875a8b);
    }
    Protected(Impl+PHOrbEnemyTurnReductionDurationOffset,0,0x6a875a8b);
    for (unsigned c=0;c<5;++c) {
        Protected(Impl+PHOrbEnemyTurnAttrReductionBaseOffset+36*c,0,0x6a875a8b);
        Put<float>(Impl+PHOrbEnemyTurnIncomingAttrOffset+4*c,1);
    }
    Put<float>(Impl+PHOrbEnemyTurnIncomingAllOffset,1);
    Protected(Impl+PHOrbEnemyCountOffset,enemies,0x766cfc6d);
    std::memset(reinterpret_cast<void *>(EnemyActionParameterAddress()+PHOrbEnemyActionsRowsOffset),0,EA::Rows*8);
    Put<int32_t>(enemy+1680,-1);
    std::memset(reinterpret_cast<void *>(enemy+2892),0,88);
    Protected(enemy+2320,0,0x6a875a8b);
    Protected(enemy+296,9,0x766cfc6d);
    for (unsigned i=0;i<enemies;++i) {
        const uintptr_t current=enemy+PHOrbEnemyStride*i, spawn=wave+8+DungeonDumpSpawnBytes*i;
        if (i) std::memcpy(reinterpret_cast<void *>(current),reinterpret_cast<void *>(enemy),PHOrbEnemyStride);
        Protected(current+624,i ? 100 : 200,0x766cfc6d);
        Put<uintptr_t>(current+PHOrbDungeonDumpSpawnPointerOffset,spawn);
        Put<uint16_t>(current+PHOrbDungeonDumpSpawnWaveOffset,0);
        Put<uint32_t>(spawn+4,400); Put<uint16_t>(spawn+8,10);
    }
}

static void EnemyTurnNativeTests() {
    const auto before=failures;
    EnemyTurnFixture();
    auto engine=[FixtureSkillEngine new];
    auto s=CaptureAssist(engine);
    auto read=[&] { return [engine readEnemyTurnBound:&s frame:Frame()]; };
    Check(read() && s.enemyTurn.known && s.enemyTurn.damageUpper==300 && s.enemyTurn.enemies==1,
        "final bound covers a living ordinary enemy with a long countdown and current 1.5x enrage");
    EnemyActionSetRecord(10,47,{0,200}); EnemyActionSetRow(0,10);
    EnemyActionSetRecord(11,82,{}); EnemyActionSetRow(1,11);
    Check(read() && s.enemyTurn.damageUpper==600,"percentage attack and ordinary fallback are alternatives");
    EnemyActionSetRecord(12,15,{1,3,100},50); EnemyActionSetRow(63,12,1);
    Check(read() && s.enemyTurn.damageUpper==1050 && PHOrbCanTakeEnemyTurn(&s,false),
        "even the last low-weight row includes its attached hit and maximum multihit count");
    SetSurvivalHP(1050,2000);
    Check(!read() && !s.enemyTurn.known,"changed player HP revokes old turn evidence");
    s=CaptureAssist(engine);
    Check(read() && !PHOrbCanTakeEnemyTurn(&s,false),"equal incoming damage leaves no surviving HP");
    EnemyTurnFixture(2); engine=[FixtureSkillEngine new];
    EnemyActionSetRecord(12,15,{1,3,100},50); EnemyActionSetRow(63,12,1);
    s=CaptureAssist(engine);
    Check(read() && s.enemyTurn.enemies==2 && s.enemyTurn.damageUpper==1575,
        "each spawn contributes its own worst possible attack, including attacks after a sibling dies");
    const auto enemy=Impl+PHOrbEnemyOffset;
    for (unsigned fault=0;fault<13;++fault) {
        EnemyTurnFixture(); engine=[FixtureSkillEngine new]; s=CaptureAssist(engine);
        if (fault==0) { EnemyActionSetRecord(13,50,{99}); EnemyActionSetRow(63,13,1); }
        if (fault==1) Put<uint16_t>(Header+PHOrbDungeonDumpCountAddress,2);
        if (fault==2) Put<uint32_t>(Header+PHOrbDungeonDumpWavesAddress+12,401);
        if (fault==3) Put<uint8_t>(Impl+PHOrbStageNoSkyfallOffset,0);
        if (fault==4) Put<float>(Impl+PHOrbEnemyTurnIncomingAllOffset,1.01f);
        if (fault==5) Protected(enemy+2320,1,0x6a875a8b);
        if (fault==6) Put<uint8_t>(Header+EnemyTurnGuards[0].rva,EnemyTurnGuards[0].bytes[0]^1u);
        if (fault==7) changeDungeonDuringRead=true;
        if (fault==8) s.board.minErase=4;
        if (fault==9) s.board.types[0]=PHOrbBomb;
        if (fault==10) s.multiplayer.kind=PHOrbMultiplayerThreeSolo;
        if (fault==11) Protected(enemy+624,UINT32_MAX,0x766cfc6d);
        if (fault==12) s.board.minMatch=4;
        Check(!read() && !s.enemyTurn.known && !writes,"uncovered action, state, arithmetic or capture cannot authorize a turn");
    }
    EnemyTurnFixture(); engine=[FixtureSkillEngine new]; s=CaptureAssist(engine);
    Check(read(),"input-race fixture starts from verified enemy evidence");
    clearNoSkyfallDuringCoordinateRead=true;
    Check(![engine stageCell:0 down:YES beginning:YES expected:&s frame:Frame() reason:nil] &&
        !clearNoSkyfallDuringCoordinateRead && !writes,"a changed enemy source at the final input boundary revokes the attack");
    if (failures==before) std::printf("Native enemy-turn bound and input guards: passed\n");
}
