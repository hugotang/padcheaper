// Ordinary solo attack without a board-triggered shield. Cover every enemy
// with one whole action even if the player kills it or its countdown is long.
// The final loaded spawn and the restricted action set also cover the kill branch.
struct EnemyTurnSources {
    EnemyActionCapture actions;
    EnemyDamageCapture damage;
    EnemyDispatchCapture dispatch;
    uint8_t wave[DungeonDumpWaveBytes];
    uint16_t waves, hpTurns;
    uint8_t noSkyfall;
    uint32_t pending, thorns;
    float incoming[6];
};

bool EnemyTurnBoard(const PHOrbSnapshot &s) {
    if (!s.ordinary || !s.present || !s.valid || s.phase!=2 || s.boardTransition ||
        (!s.settled && !s.dragged) || !PHInputIsQuiet(&s.input) || !PHOrbBoardValid(&s.board) ||
        s.multiplayerDisabled || s.multiplayer.kind!=PHOrbMultiplayerNone || s.identity.sourceMode ||
        !PHBattleIsSinglePlayer(s.identity.entryMode,s.identity.multiplayer) ||
        !s.automation.valid || s.automation.busy || !s.automation.enemiesKnown || s.automation.partsMask ||
        !s.automation.hpKnown || !s.automation.hp || !s.automation.statusKnown || s.automation.playerEffects ||
        !s.assistRecovery.valid || !s.assistRecovery.leaderAttackGoalsKnown || s.assistRecovery.turns ||
        (s.board.minErase && s.board.minErase!=3) || s.board.minMatch>3 ||
        s.automation.hp>s.automation.maximumHP || s.automation.maximumHP>INT32_MAX ||
        (s.board.spinnerColors & ~63u)) return false;
    for (const auto &member : s.automation.members) if (member.bound || member.temporaryTurns) return false;
    for (unsigned i=0;i<unsigned(s.board.width)*s.board.height;++i)
        if (s.board.types[i]>=PHOrbPoison || (s.board.flags[i]&PHOrbFlagThorn)) return false;
    return true;
}

bool CollectEnemyTurnBound(const PHOrbSnapshot &s, uint32_t k1, uint32_t k2, PHOrbEnemyTurnBound &result) {
    auto storage=std::make_unique<EnemyTurnSources>();
    auto &src=*storage;
    std::memset(&src,0,sizeof(src));
    const uintptr_t header=s.identity.header, impl=s.identity.impl;
    if (!PHReadU16(header+PHOrbDungeonDumpCountAddress,&src.waves) || !src.waves || src.waves>DungeonDumpMaxWaves ||
        s.wave!=unsigned(src.waves-1) || !PHReadU8(impl+PHOrbStageNoSkyfallOffset,&src.noSkyfall) || !(src.noSkyfall&1) ||
        !PHReadU16(impl+PHOrbHPModifierTurnsOffset,&src.hpTurns) || PositiveDuration(src.hpTurns) ||
        !PHReadU32(impl+PHOrbPendingDamageOffset,&src.pending) || src.pending>=s.automation.hp ||
        !PHReadU32(impl+PHOrbPendingThornDamageOffset,&src.thorns) || src.thorns>src.pending) return false;
    const uintptr_t wave=header+PHOrbDungeonDumpWavesAddress+s.wave*DungeonDumpWaveBytes;
    if (!PHReadMemory(wave,src.wave,sizeof(src.wave)) || !CollectEnemyActions(s,k1,k2,src.actions)) return false;
    const auto &actions=src.actions;
    if (!actions.enemyCount || actions.enemyCount!=s.automation.activeEnemies ||
        Load<int16_t>(src.wave+2)!=int(actions.enemyCount) || actions.readBudgetExceeded ||
        (actions.graph.issues & EA::CaptureIssues) ||
        !CollectEnemyDispatch(s,actions,k1,k2,src.dispatch) || !CollectEnemyDamage(s,actions,k1,k2,src.damage)) return false;
    const auto &context=src.dispatch.context;
    if (!src.dispatch.dungeon || src.dispatch.dungeon!=src.damage.dungeon || !context.known ||
        src.dispatch.dungeonFlags!=src.damage.dungeonFlags || context.preDispatchHook ||
        context.specialMarker==ED::SpecialMarker || context.loopState==ED::TickExcludedState ||
        context.redirect!=ED::Redirect::Inactive || src.damage.context.callbackPresent || src.damage.context.immediate) return false;

    // 23.7.0 sub_10057584C (23.6.1 sub_10056A178). The ordinary damage consumer
    // also reads active incoming-damage modifiers. A raw attack bound is valid
    // only if those layers can at most preserve the damage. Check every attack attribute.
    int16_t duration=0; uint16_t packed=0;
    auto inactive=[&](unsigned offset) {
        uint32_t words[4]{};
        return PHReadMemory(impl+offset,words,sizeof(words)) &&
            EnemyActionShort(reinterpret_cast<const uint8_t *>(words),0,k1,k2,duration) && !duration;
    };
    if (!inactive(PHOrbEnemyTurnReductionDurationOffset) || !PHReadU16(impl+PHOrbEnemyTurnPackedStatusOffset,&packed) || PositiveDuration(packed) ||
        !PHReadMemory(impl+PHOrbEnemyTurnIncomingAttrOffset,src.incoming,5*sizeof(float)) ||
        !PHReadMemory(impl+PHOrbEnemyTurnIncomingAllOffset,src.incoming+5,sizeof(float))) return false;
    for (unsigned color=0;color<5;++color) if (!inactive(PHOrbEnemyTurnAttrReductionBaseOffset+36*color)) return false;
    for (float factor : src.incoming) if (!std::isfinite(factor) || factor<0 || factor>1) return false;

    uint64_t total=0;
    for (unsigned i=0;i<actions.enemyCount;++i) {
        const auto &e=actions.enemies[i]; const auto &d=src.damage.enemies[i];
        const uintptr_t enemy=impl+PHOrbEnemyOffset+i*PHOrbEnemyStride;
        const unsigned offset=8+i*DungeonDumpSpawnBytes;
        uintptr_t spawn=0; uint16_t index=0;
        if (!PHReadPointer(enemy+PHOrbDungeonDumpSpawnPointerOffset,&spawn) || spawn!=wave+offset ||
            !PHReadU16(enemy+PHOrbDungeonDumpSpawnWaveOffset,&index) || index!=s.wave ||
            !e.identityKnown || !e.rowsKnown || !e.stateKnown || !e.hp || e.flags || e.active[1]!=1 ||
            e.actionState>=0 || e.attribute<0 || e.attribute>=5 || e.catalogID!=Load<uint32_t>(src.wave+offset+4) ||
            e.level!=Load<uint16_t>(src.wave+offset+8) || e.special!=-1 || e.pending!=-1 ||
            e.selected!=-1 || e.compound || e.overrideState || !d.overrideKnown || d.overrideEnabled ||
            !EH::Valid(d.state) || d.state.phase || d.state.separateHP>0 || d.state.survival ||
            d.state.normalPercent || d.state.superTriggerPercent || d.state.hpThreshold>0 || d.state.countThreshold>0) return false;
        if (e.attackAddition>INT32_MAX || e.enrageTurns<0) return false;
        ET::AttackState attack{int64_t(e.attack),int32_t(e.attackAddition),e.enrage,e.enrageTurns,true};
        auto ordinary=ET::BeforeShields(ET::Describe(actions.graph,-1),attack,0);
        if (!ordinary.known) return false;
        int64_t worst=ordinary.damage;
        // Rows are alternatives within this enemy. Any unknown effect, even a
        // low-weight row or an HP trigger currently out of range, closes the proof.
        if (context.actionsEnabled) for (unsigned row=0;row<EA::Rows;++row) {
            int32_t id=Load<int32_t>(e.rows+8*row);
            if (!id) continue;
            const auto *node=actions.graph.find(id);
            if (id<0 || !node || !node->known || node->record.word(0)!=id) return false;
            const unsigned op=node->record.opcode();
            if (op!=15 && op!=47 && op!=82) return false;
            const auto bound=ET::BeforeShields(ET::Describe(actions.graph,id),attack,0);
            if (!bound.known || bound.effects) return false;
            worst=std::max(worst,bound.damage);
        }
        total+=uint64_t(worst);
        if (total>INT32_MAX) return false;
    }
    result={};
    result.damageUpper=uint32_t(total); result.pendingDamage=src.pending; result.enemies=uint8_t(actions.enemyCount);
    if (s.assistRecovery.heartFloorSignature && !(s.board.unmatchableColors&32) &&
        !(PHOrbBoardObstacles(&s)&PHOrbObstacleWeakened))
        result.oneHeartHealLower=s.assistRecovery.oneHeartHealLower;
    // Hash the roster, catalog records and modifiers used by the proof.
    // The diagnostic damage capture also contains animation and HP interpolation
    // bytes that are allowed to change while a legal drag is in progress.
    CC_SHA256_CTX digest{};
    CC_SHA256_Init(&digest);
    CC_SHA256_Update(&digest,&src.actions,sizeof(src.actions));
    CC_SHA256_Update(&digest,&src.waves,sizeof(src.waves));
    CC_SHA256_Update(&digest,src.wave,sizeof(src.wave));
    CC_SHA256_Update(&digest,&src.dispatch.dungeon,sizeof(src.dispatch.dungeon));
    CC_SHA256_Update(&digest,&src.dispatch.dungeonFlags,sizeof(src.dispatch.dungeonFlags));
    CC_SHA256_Update(&digest,src.incoming,sizeof(src.incoming));
    CC_SHA256_Update(&digest,&s.assistRecovery.leaderSignature,sizeof(s.assistRecovery.leaderSignature));
    CC_SHA256_Update(&digest,&s.assistRecovery.heartFloorSignature,sizeof(s.assistRecovery.heartFloorSignature));
    CC_SHA256_Final(result.source,&digest);
    result.known=true;
    return true;
}

bool ReadEnemyTurnBound(PHOrbSnapshot &s) {
    s.enemyTurn={};
    if (!EnemyTurnBoard(s)) return false;
    const uintptr_t header=s.identity.header, impl=s.identity.impl;
    if (!CheckDungeonDumpCode(header) || !CheckEnemyDispatchCode(header) || !CheckEnemyThreatCode(header) ||
        !CheckEnemySelectorCode(header) || !CheckEnemyDamageCode(header) ||
        !CheckEnemyPolicyCode(header,PHOrbStageAbsorbTextGuards) || !CheckEnemyPolicyCode(header,EnemyTurnGuards)) return false;
    PHOrbEnemyTurnBound first{},second{};
    uint32_t key1=0,key2=0,last1=0,last2=0,phase=0,wave=0,moves=0;
    uintptr_t held=0;
    PHOrbSnapshot live=s;
    live.automation={}; live.automation.window=true;
    PHOrbAssistRecoveryState policy{};
    if (!ConfirmOrbEntryIdentity(s.identity) || !PHReadU32(header+PHBattleKey1RVA,&key1) ||
        !PHReadU32(header+PHBattleKey2RVA,&key2) || !CollectEnemyTurnBound(s,key1,key2,first) ||
        !CollectEnemyTurnBound(s,key1,key2,second) || !PHOrbSameEnemyTurnBound(&first,&second) ||
        !ReadAutomationFields(live) || live.automation.busy || !PHOrbSameAutomationExceptWindow(&s,&live) ||
        !CollectAssistRecovery(live,key1,key2,policy) || !PHOrbSameAssistRecovery(&s.assistRecovery,&policy) ||
        !ConfirmOrbEntryIdentity(s.identity) || !PHReadU32(header+PHBattleKey1RVA,&last1) || key1!=last1 ||
        !PHReadU32(header+PHBattleKey2RVA,&last2) || key2!=last2 ||
        !Decode(impl+PHBattlePhaseOffset,key1,key2,0x766cfc6du,phase) || phase!=s.phase ||
        !Decode(impl+PHBattleWaveOffset,key1,key2,0x766cfc6du,wave) || wave!=s.wave ||
        !PHReadU32(impl+PHOrbMoveSerialOffset,&moves) || moves!=s.moves ||
        !PHReadPointer(impl+PHBattleDragPointerOffset,&held) || held!=s.dragged) return false;
    s.enemyTurn=first;
    return true;
}
