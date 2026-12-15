- (BOOL)armFourRecovery:(const PHOrbSnapshot *)state afterSearchFailure:(BOOL)afterSearchFailure {
    if (!state) { _fourRecoveryArmed=_fourRecoveryAfterSearch=false; _fourRecoveryMatch={}; return YES; }
    if (_fourRecoveryArmed || _staged || _multiplayerBegan || _multiplayerOnce || _eightAuto || _multiplayerDisabled ||
        !PHOrbCanPreview(state) || !state->automation.valid || !PHOrbLeaderContextReady(state) ||
        !state->leaderContext.extraHelper || !PHFourSameMatch(*state,_multiplayerArmCandidate) ||
        !PHOrbSameTurn(state,&_multiplayerArmCandidate) || !PHOrbSameLeaders(state,&_multiplayerArmCandidate) ||
        !PHOrbSamePlanBoard(&state->board,&_multiplayerArmCandidate.board)) return NO;
    _fourRecoveryArmed=true; _fourRecoverySpent=false; _fourRecoveryAfterSearch=afterSearchFailure;
    _fourRecoveryMatch=*state; return YES;
}
- (BOOL)readFourRecovery:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    if (!state || !_fourRecoveryArmed || !frame.ready || !frame.enabled || !NSThread.isMainThread || _staged) return NO;
    if (![self read:state frame:frame reason:reason] || !PHFourSameMatch(_fourRecoveryMatch,*state) ||
        state->wave!=_fourRecoveryMatch.wave || state->moves || state->dragged || !PHInputIsQuiet(&state->input) ||
        state->multiplayer.finished || state->multiplayer.resolvePending ||
        state->multiplayer.turnSerial!=_fourRecoveryMatch.multiplayer.turnSerial ||
        (state->phase!=2 && state->phase!=22)) { _fourRecoveryArmed=false; return NO; }
    // Phase 22 supplies metadata only. Re-read both sources on an observation
    // copy so a new private row cannot inherit the previous avatar's receipt.
    auto verifyLeaders=[&](PHOrbSnapshot &sample) {
        if (sample.phase==2 && !sample.boardTransition) return PHOrbSameLeaders(&_fourRecoveryMatch,&sample);
        PHOrbSnapshot window=sample; window.phase=2; window.boardTransition=false;
        if (!PHOrbMultiplayerWindow(&window)) return false;
        window.leadersValid=ReadLeaders(window,window.identity.header+PHSaveRVA,window.identity.impl);
        if (!PHOrbSameLeaders(&_fourRecoveryMatch,&window)) return false;
        sample.leaderContext=window.leaderContext;
        return true;
    };
    if (!CheckCode(frame.header,reason) || !CheckObservationCode(frame.header) || !verifyLeaders(*state)) return NO;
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
        !SameMultiplayerRead(first.multiplayer,final.multiplayer) || !PHInputIsQuiet(&final.input) || !verifyLeaders(final) ||
        (first.phase==2 && (!PHOrbSameTurn(&first,&final) || !PHOrbSamePlanBoard(&first.board,&final.board) ||
         !PHOrbSameLeaders(&first,&final)))) return NO;
    *state=final; state->automation=first.automation; state->fourSkills=first.fourSkills; state->fourReceipt=first.fourReceipt;
    return YES;
}
- (PHOrbSkillResult)useFourConversion:(NSUInteger)slot expected:(const PHOrbSnapshot *)expected
    frame:(PHBattleFrame)frame diagnostics:(NSDictionary **)diagnostics reason:(NSString **)reason {
    return [self useFourRecovery:slot healing:NO expected:expected frame:frame diagnostics:diagnostics reason:reason];
}
- (PHOrbSkillResult)useFourHealing:(NSUInteger)slot expected:(const PHOrbSnapshot *)expected
    frame:(PHBattleFrame)frame diagnostics:(NSDictionary **)diagnostics reason:(NSString **)reason {
    return [self useFourRecovery:slot healing:YES expected:expected frame:frame diagnostics:diagnostics reason:reason];
}
- (PHOrbSkillResult)useFourRecovery:(NSUInteger)slot healing:(BOOL)healing expected:(const PHOrbSnapshot *)expected
    frame:(PHBattleFrame)frame diagnostics:(NSDictionary **)diagnostics reason:(NSString **)reason {
    if (reason) *reason=nil;
    NSMutableDictionary *trace=[@{@"slot":@(slot+1),@"afterSearchFailure":@(_fourRecoveryAfterSearch),
        @"purpose":healing ? @"hp-recovery" : @"leader-conversion",
        @"nativeCanUseCalled":@NO,@"nativeCanUseResult":NSNull.null,@"nativeStartCalled":@NO} mutableCopy];
    auto finish=[&](PHOrbSkillResult result,NSString *code,NSString *message) {
        trace[@"reasonCode"]=code; trace[@"reason"]=message ?: @"";
        if (diagnostics) *diagnostics=[trace copy];
        if (reason) *reason=message;
        return result;
    };
    auto capture=[&](const PHOrbSnapshot &s,NSString *key) {
        const auto &a=s.automation.members[slot]; const auto &m=s.fourSkills.members[slot];
        trace[key]=@{@"selection":@(int32_t(a.selection)),@"state":@(a.state),@"charge":@(a.charge),
            @"cooldown":@(m.cooldown),@"catalog":@(m.catalogID),@"skill":@(m.activeSkill),
            @"enemyTimingKnown":@(s.automation.fourEnemyTimingKnown),@"enemyDueMask":@(s.automation.fourEnemyDueMask),
            @"enemyFinishing":@(s.automation.fourEnemyFinishing),
            @"window":@(s.automation.window),@"busy":@(s.automation.busy),@"skillUses":@(s.automation.skillUses),
            @"remainingSeconds":std::isfinite(s.multiplayer.remainingSeconds) ? @(s.multiplayer.remainingSeconds) : NSNull.null};
    };
    if (!_fourRecoveryArmed || _fourRecoverySpent || !expected || slot>=PHOrbFourSkillSlots || _staged ||
        _multiplayerOnce || _multiplayerBegan || !frame.ready || !frame.enabled || !NSThread.isMainThread)
        return finish(PHOrbSkillRejected,@"capability-invalid",@"4P 本盤技能授權或執行來源已失效");
    capture(*expected,@"expected");
    if (!CheckFourConversionCode(frame.header) || !CheckEnemyDispatchCode(frame.header))
        return finish(PHOrbSkillUnavailable,@"code-mismatch",@"4P 技能來源或效果校驗不符，略過技能");
    PHOrbSnapshot live{};
    if (![self readFourRecovery:&live frame:frame reason:reason] || !PHOrbCanPreview(&live) ||
        !PHOrbSameAutomation(expected,&live) || !PHOrbSameFourSkills(expected->fourSkills,live.fourSkills) ||
        !PHOrbSamePlanBoard(&_fourRecoveryMatch.board,&live.board))
        return finish(PHOrbSkillRejected,@"board-or-source-changed",@"4P 開技前盤面或隊員來源已改變");
    capture(live,@"before");
    if (PHFourEnemyPending(*expected) || PHFourEnemyPending(live))
        return finish(PHOrbSkillUnavailable,@"enemy-not-clear",@"4P 敵方行動尚未確認結束，未判定開技");
    if (!expected->automation.fourEnemyTimingKnown || !live.automation.fourEnemyTimingKnown)
        return finish(PHOrbSkillUnavailable,@"enemy-timing-unavailable",@"4P 無法讀取敵方行動時機，略過技能");
    if (![self readAssistRecovery:&live frame:frame reason:reason] ||
        !PHOrbSameAssistRecovery(&expected->assistRecovery,&live.assistRecovery))
        return finish(PHOrbSkillRejected,@"leader-evidence-changed",@"4P 開技前隊長條件已改變");
    if ((live.assistRecovery.leaderMinimumTotalCombo || live.assistRecovery.leaderAttackMinimumCombo ||
        PHOrbFourSkillCombo(live.fourSkills.members[slot])) &&
        (![self readEnemyCombo:&live frame:frame reason:reason] ||
        !PHOrbSameEnemyCombo(&expected->enemyCombo,&live.enemyCombo)))
        return finish(PHOrbSkillRejected,@"combo-evidence-changed",@"4P 開技前 Combo 條件已改變");
    const unsigned benefit=healing ? PHOrbFourHealingBenefit(live,unsigned(slot)) :
        PHOrbFourConversionBenefit(live,unsigned(slot),_fourRecoveryAfterSearch);
    trace[healing ? @"healingBenefit" : @"benefitTier"]=@(benefit);
    trace[@"projectedHPGain"]=@(PHOrbFourHealAmount(live,live.fourSkills.members[slot]));
    if (!benefit) return finish(PHOrbSkillUnavailable,@"no-benefit",healing ? @"4P 回復技未達低血量與有效回復條件" : @"4P 轉色未能改善本盤隊長條件");
    if (!live.automation.window) return finish(PHOrbSkillUnavailable,@"window-closed",@"4P 技能操作窗口尚未開啟");
    if (live.automation.busy) return finish(PHOrbSkillUnavailable,@"members-busy",@"4P 隊員仍在動作中");
    if (live.automation.skillUses>=255) return finish(PHOrbSkillUnavailable,@"skill-use-limit",@"4P 技能使用次數已達可確認上限");
    if (!std::isfinite(live.multiplayer.remainingSeconds) || live.multiplayer.remainingSeconds<8)
        return finish(PHOrbSkillUnavailable,@"insufficient-time",@"4P 剩餘時間不足以確認技能回報");
    const auto &m=live.fourSkills.members[slot];
    const uintptr_t address=live.identity.impl+PHBattleMemberOffset+slot*PHBattleMemberStride;
    // JP23.6.1 0x10059FB74 only consumes a positive override. Both zero and
    // -1 resolve the body for these assist-free fixed members. Never rewrite
    // selection; can-use and the reread below must establish source zero.
    const uint32_t selection=live.automation.members[slot].selection;
    if (selection!=0 && selection!=UINT32_MAX)
        return finish(PHOrbSkillUnavailable,@"selection-override",@"4P 隊員技能選擇不是已確認的預設值，未改寫或開技");
    _fourRecoverySpent=true; // One native eligibility/start attempt per arm.
    trace[@"nativeCanUseCalled"]=@YES;
    const BOOL available=[self nativeCanUseGame:live.identity.game member:address selector:-1 header:frame.header];
    trace[@"nativeCanUseResult"]=@(available);
    NativeSkillReadiness readiness{};
    const BOOL known=[self nativeSkillReadiness:&readiness member:address header:frame.header];
    PHOrbSnapshot checked{}; uint8_t source=255;
    trace[@"readinessKnown"]=@(known);
    trace[@"readiness"]=@{@"bodySkill":@(readiness.baseSkill),@"bodyCooldown":@(readiness.baseCooldown),@"assistSkill":@(readiness.assistSkill)};
    if (![self readFourRecovery:&checked frame:frame reason:reason])
        return finish(PHOrbSkillRejected,@"reread-failed",@"4P 原生技能判定後無法重讀本盤");
    capture(checked,@"afterCanUse");
    if (!PHOrbSameAutomation(&live,&checked) || !PHOrbSameFourSkills(live.fourSkills,checked.fourSkills) ||
        !PHOrbSamePlanBoard(&live.board,&checked.board))
        return finish(PHOrbSkillRejected,@"source-changed-after-can-use",@"4P 原生技能判定後盤面或隊員來源改變");
    if (!known || readiness.baseSkill!=int32_t(m.activeSkill) || readiness.baseCooldown!=m.cooldown || readiness.assistSkill)
        return finish(PHOrbSkillRejected,@"readiness-source-mismatch",@"4P 原生技能來源或冷卻與本體技不符");
    const bool sourceKnown=PHReadU8(live.identity.impl+PHOrbSkillSelectedSourceOffset,&source);
    trace[@"selectedSource"]=sourceKnown ? @(source) : NSNull.null;
    if (!sourceKnown || source)
        return finish(PHOrbSkillRejected,@"selected-source-not-body",@"4P 原生選定來源未確認為本體技");
    if (!checked.automation.fourEnemyTimingKnown || PHFourEnemyPending(checked))
        return finish(PHOrbSkillUnavailable,@"enemy-not-clear-after-can-use",@"4P 原生判定後敵方行動尚未確認結束，未開技");
    if (![self readAssistRecovery:&checked frame:frame reason:reason] ||
        !PHOrbSameAssistRecovery(&live.assistRecovery,&checked.assistRecovery))
        return finish(PHOrbSkillRejected,@"leader-changed-after-can-use",@"4P 原生技能判定後隊長條件改變");
    if (live.enemyCombo.valid && (![self readEnemyCombo:&checked frame:frame reason:reason] ||
        !PHOrbSameEnemyCombo(&live.enemyCombo,&checked.enemyCombo)))
        return finish(PHOrbSkillRejected,@"combo-changed-after-can-use",@"4P 原生技能判定後 Combo 條件改變");
    if (healing && PHOrbFourHealingBenefit(checked,unsigned(slot))!=benefit)
        return finish(PHOrbSkillRejected,@"healing-changed-after-can-use",@"4P 原生技能判定後 HP 或回復條件改變");
    if (!available) return finish(PHOrbSkillUnavailable,@"native-can-use-false",@"4P 原生判定此技能不可用");
    if (!checked.automation.window || checked.automation.busy)
        return finish(PHOrbSkillUnavailable,@"window-closed-after-can-use",@"4P 原生判定後技能窗口已關閉");
    if (!std::isfinite(checked.multiplayer.remainingSeconds) || checked.multiplayer.remainingSeconds<8)
        return finish(PHOrbSkillUnavailable,@"insufficient-time-after-can-use",@"4P 原生判定後剩餘時間不足");
    trace[@"nativeStartCalled"]=@YES;
    [self nativeStartGame:live.identity.game member:address header:frame.header];
    PHOrbSnapshot accepted{};
    if (![self readFourRecovery:&accepted frame:frame reason:reason] || accepted.phase!=22 ||
        !PHOrbSameFourSkills(live.fourSkills,accepted.fourSkills) || accepted.automation.members[slot].state!=2) {
        return finish(PHOrbSkillRejected,@"start-unconfirmed",@"4P 遊戲未確認技能啟動，已停止且不重送");
    }
    return finish(PHOrbSkillStarted,@"started",nil);
}
