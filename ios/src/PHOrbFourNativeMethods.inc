- (BOOL)armFourRecovery:(const PHOrbSnapshot *)state {
    if (!state) { _fourRecoveryArmed=false; _fourRecoveryMatch={}; return YES; }
    if (_fourRecoveryArmed || _staged || _multiplayerBegan || _multiplayerOnce || _eightAuto || _multiplayerDisabled ||
        !PHOrbCanPreview(state) || !state->automation.valid || !PHOrbLeaderContextReady(state) ||
        !state->leaderContext.extraHelper || !PHFourSameMatch(*state,_multiplayerArmCandidate) ||
        !PHOrbSameTurn(state,&_multiplayerArmCandidate) ||
        !PHOrbSamePlanBoard(&state->board,&_multiplayerArmCandidate.board)) return NO;
    _fourRecoveryArmed=true; _fourRecoverySpent=false; _fourRecoveryMatch=*state; return YES;
}
- (BOOL)readFourRecovery:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    if (!state || !_fourRecoveryArmed || !frame.ready || !frame.enabled || !NSThread.isMainThread || _staged) return NO;
    if (![self read:state frame:frame reason:reason] || !PHFourSameMatch(_fourRecoveryMatch,*state) ||
        state->wave!=_fourRecoveryMatch.wave || state->moves || state->dragged || !PHInputIsQuiet(&state->input) ||
        state->multiplayer.finished || state->multiplayer.resolvePending ||
        state->multiplayer.turnSerial!=_fourRecoveryMatch.multiplayer.turnSerial ||
        (state->phase!=2 && state->phase!=22)) { _fourRecoveryArmed=false; return NO; }
    // A skill animation retires the ordinary puzzle phase, not the local
    // network/clock requirements. This copy is observation-only.
    PHOrbSnapshot window=*state; window.phase=2; window.boardTransition=false;
    if (!PHOrbMultiplayerWindow(&window) || !CheckCode(frame.header,reason) || !CheckObservationCode(frame.header)) return NO;
    PHOrbSnapshot first=*state,second=*state;
    for (PHOrbSnapshot *s:{&first,&second}) {
        s->automation={};
        s->automation.window=s->ordinary && s->phase==2 && PHOrbMultiplayerWindow(s);
        if (!s->automation.window) s->automation.windowBlocks=PHOrbSkillWindowScene;
        // Keep the same status/HP facts as smart once. CollectFourSkills adds
        // exact charge-shadow and fixed-source checks to this dedicated path.
        if (!ReadAutomationFields(*s,false,reason) || !CollectFourSkills(*s,s->fourSkills) || !ReadFourReceipt(*s)) return NO;
    }
    if (!PHOrbSameFourSkills(first.fourSkills,second.fourSkills) ||
        std::memcmp(&first.automation,&second.automation,sizeof(first.automation)) ||
        std::memcmp(&first.fourReceipt,&second.fourReceipt,sizeof(first.fourReceipt))) return NO;
    PHOrbSnapshot final{};
    if (![self read:&final frame:frame reason:reason] || !PHFourSameMatch(first,final) ||
        first.phase!=final.phase || first.wave!=final.wave || first.moves!=final.moves || first.dragged!=final.dragged ||
        !SameMultiplayerRead(first.multiplayer,final.multiplayer) || !PHInputIsQuiet(&final.input) ||
        (first.phase==2 && (!PHOrbSameTurn(&first,&final) || !PHOrbSamePlanBoard(&first.board,&final.board) ||
         !PHOrbSameLeaders(&first,&final)))) return NO;
    *state=final; state->automation=first.automation; state->fourSkills=first.fourSkills; state->fourReceipt=first.fourReceipt;
    return YES;
}
- (PHOrbSkillResult)useFourConversion:(NSUInteger)slot expected:(const PHOrbSnapshot *)expected
    frame:(PHBattleFrame)frame reason:(NSString **)reason {
    if (reason) *reason=nil;
    if (!_fourRecoveryArmed || _fourRecoverySpent || !expected || slot<1 || slot>4 || _staged ||
        _multiplayerOnce || _multiplayerBegan || !frame.ready || !frame.enabled || !NSThread.isMainThread) return PHOrbSkillRejected;
    if (!CheckFourConversionCode(frame.header)) {
        if (reason) *reason=@"4P 轉色效果校驗不符，略過技能";
        return PHOrbSkillUnavailable;
    }
    PHOrbSnapshot live{};
    if (![self readFourRecovery:&live frame:frame reason:reason] || !PHOrbCanPreview(&live) ||
        !PHOrbSameAutomation(expected,&live) || !PHOrbSameFourSkills(expected->fourSkills,live.fourSkills)) return PHOrbSkillRejected;
    if (![self readAssistRecovery:&live frame:frame reason:reason] ||
        !PHOrbSameAssistRecovery(&expected->assistRecovery,&live.assistRecovery)) return PHOrbSkillRejected;
    if ((live.assistRecovery.leaderMinimumTotalCombo || live.assistRecovery.leaderAttackMinimumCombo ||
        PHOrbFourSkillCombo(live.fourSkills.members[slot])) &&
        (![self readEnemyCombo:&live frame:frame reason:reason] ||
        !PHOrbSameEnemyCombo(&expected->enemyCombo,&live.enemyCombo))) return PHOrbSkillRejected;
    if (!PHOrbFourConversionBenefit(live,unsigned(slot))) return PHOrbSkillUnavailable;
    if (!live.automation.window || live.automation.busy || live.automation.skillUses>=255 ||
        live.multiplayer.remainingSeconds<8) return PHOrbSkillUnavailable;
    const auto &m=live.fourSkills.members[slot];
    const uintptr_t address=live.identity.impl+PHBattleMemberOffset+slot*PHBattleMemberStride;
    // Native idle tap uses -1. Only a body-only fixed source is accepted;
    // an old explicit override is never rewritten by this capability.
    if (live.automation.members[slot].selection!=UINT32_MAX) return PHOrbSkillUnavailable;
    const BOOL available=[self nativeCanUseGame:live.identity.game member:address selector:-1 header:frame.header];
    NativeSkillReadiness readiness{};
    const BOOL known=[self nativeSkillReadiness:&readiness member:address header:frame.header];
    PHOrbSnapshot checked{}; uint8_t source=255;
    if (![self readFourRecovery:&checked frame:frame reason:reason] || !PHOrbSameAutomation(&live,&checked) ||
        !PHOrbSameFourSkills(live.fourSkills,checked.fourSkills) || !known || readiness.baseSkill!=int32_t(m.activeSkill) ||
        readiness.baseCooldown!=m.cooldown || readiness.assistSkill ||
        !PHReadU8(live.identity.impl+PHOrbSkillSelectedSourceOffset,&source) || source ||
        ![self readAssistRecovery:&checked frame:frame reason:reason] ||
        !PHOrbSameAssistRecovery(&live.assistRecovery,&checked.assistRecovery)) return PHOrbSkillRejected;
    if (live.enemyCombo.valid && (![self readEnemyCombo:&checked frame:frame reason:reason] ||
        !PHOrbSameEnemyCombo(&live.enemyCombo,&checked.enemyCombo))) return PHOrbSkillRejected;
    if (!available) { if (reason) *reason=@"4P 原生判定此轉色技能不可用"; return PHOrbSkillUnavailable; }
    if (!checked.automation.window || checked.automation.busy || checked.multiplayer.remainingSeconds<8) return PHOrbSkillUnavailable;
    _fourRecoverySpent=true; // Any ambiguous start must never be resent.
    [self nativeStartGame:live.identity.game member:address header:frame.header];
    PHOrbSnapshot accepted{};
    if (![self readFourRecovery:&accepted frame:frame reason:reason] || accepted.phase!=22 ||
        !PHOrbSameFourSkills(live.fourSkills,accepted.fourSkills) || accepted.automation.members[slot].state!=2) {
        if (reason) *reason=@"4P 遊戲未確認轉色技能啟動，已停止且不重送";
        return PHOrbSkillRejected;
    }
    return PHOrbSkillStarted;
}
