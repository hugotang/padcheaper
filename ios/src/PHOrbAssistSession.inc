// Included inside PHOrbSession's implementation. Evidence is never borrowed
// from the throttled diagnostic observation and is not saved in a profile.
- (NSDictionary *)assistRecoveryTrace:(const PHOrbAssistRecoveryState *)state status:(NSString *)status {
    NSMutableArray *amounts = [NSMutableArray array], *providers = [NSMutableArray array], *members = [NSMutableArray array];
    for (unsigned color = 0; color < 5; ++color) {
        [amounts addObject:@(state->perColor[color])]; [providers addObject:@(state->providers[color])];
    }
    for (unsigned slot = 0; slot < 6; ++slot) [members addObject:@{@"slot":@(slot + 1),
        @"number":@(state->numbers[slot]), @"colors":@(state->colors[slot]), @"effectiveL":@(state->awakenings[slot]),
        @"latentCount":@(state->latents[slot]), @"blockers":@(state->blockers[slot])}];
    return @{@"status":status, @"known":@(state->valid), @"beforeTurns":@(state->turns), @"fresh":@(state->fresh),
        @"perColor":amounts, @"providers":providers, @"members":members, @"unknownMembers":@(state->unknownMembers),
        @"leaderGoalsKnown":@(state->leaderGoalsKnown), @"leaderGoalsPartial":@(state->leaderGoalsPartial),
        @"leaderMinimumTotalCombo":@(state->leaderMinimumTotalCombo), @"leaderGoalOverflow":@(state->leaderGoalOverflow),
        @"leaderMinimumSkillUses":@(state->leaderMinimumSkillUses),
        @"leaderRecoveryGoals":PHOrbGoalsJSON(&state->leaderRecoveryGoals),
        @"leaderRecoverySkillUses":@(state->leaderRecoverySkillUses),
        @"leaderGoals":PHOrbGoalsJSON(&state->leaderGoals),
        @"leaderShieldGoals":PHOrbGoalsJSON(&state->leaderShieldGoals), @"leaderShieldMinimumCombo":@(state->leaderShieldMinimumCombo),
        @"leaderShieldKnown":@(state->leaderShieldKnown), @"leaderShieldUnavailable":@(state->leaderShieldUnavailable),
        @"leaderAttackGoalsKnown":@(state->leaderAttackGoalsKnown), @"leaderAttackGoals":PHOrbGoalsJSON(&state->leaderAttackGoals),
        @"leaderAttackMinimumCombo":@(state->leaderAttackMinimumCombo),
        @"leaderAttackUnavailable":@(state->leaderAttackUnavailable),
        @"heartFourKnown":@(state->heartFourKnown),
        @"heartFourProviders":@(state->heartFourProviders), @"turnEndTickKnown":@(state->turnEndTickKnown),
        @"turn":@(_auto.turn), @"actualConfirmed":@NO, @"survivalKnown":@NO, @"healingKnown":@NO,
        @"healingEstimateKnown":@(state->healing.known), @"healingNormalRCV":@(state->healing.normal),
        @"healingFourRCV":@(state->healing.four), @"attackAwakeningsKnown":@(state->attackAwakeningsKnown),
        @"nativeQueueCapacityConfirmed":@NO};
}
- (BOOL)bindingNeedsAssistRecovery {
    if ([_profileLibrary[@"autoSelect"] boolValue]) {
        for (NSDictionary *profile in _profileLibrary[@"profiles"])
            if ([profile[@"settings"][@"assistRecoveryL"] boolValue]) return YES;
    }
    NSDictionary *selected = PHOrbProfileNamed(_profileLibrary, _profileLibrary[@"selected"]);
    return selected ? [selected[@"settings"][@"assistRecoveryL"] boolValue] : _assistRecoveryL;
}
- (BOOL)readAssistRecovery:(PHOrbSnapshot *)state reason:(NSString **)reason {
    state->assistRecovery = {};
    if (![_engine respondsToSelector:@selector(readAssistRecovery:frame:reason:)] ||
        ![_engine readAssistRecovery:state frame:_frame reason:reason] || !state->assistRecovery.valid) {
        state->assistRecovery={}; return NO;
    }
    _assistCheckedAt = _now;
    return YES;
}
- (NSDictionary *)assistRecoveryFailedRead:(const PHOrbSnapshot *)state {
    const bool boardRead = HasBoardObservation(*state);
    return @{@"turn":@(_auto.turn), @"observedTurn":@(_observedTurn), @"wave":@(state->wave),
        @"phase":@(state->phase), @"sessionPhase":SessionPhaseText(_phase), @"boardRead":@(boardRead),
        @"board":boardRead ? BoardTrace(state->board) : @{}};
}
- (BOOL)captureAssistRecovery:(PHOrbSnapshot *)state {
    NSString *reason = nil;
    if (![self readAssistRecovery:state reason:&reason]) {
        NSMutableDictionary *trace = [_assistTrace mutableCopy];
        trace[@"status"] = @"unavailable"; trace[@"known"] = @NO; trace[@"actualConfirmed"] = @NO;
        trace[@"reason"] = reason ?: @"缺少可核對的原生資料";
        trace[@"failedRead"] = [self assistRecoveryFailedRead:state];
        _assistTrace = [trace copy];
        [self queueStop:reason ?: (_smartOnceActive ? @"智慧攻守：隊伍與回血來源無法確認，已停止" :
            @"武裝回復 L：缺少可核對的原生資料，已停止")]; return NO;
    }
    return YES;
}
- (BOOL)validateAssistRecovery:(PHOrbSnapshot *)state {
    if (_requiredWaitRules && ![self validateRequiredCooldown:state]) return NO;
    if ([_goalPlan[@"leaderSource"] isEqual:@"current-team"] &&
        (!_preview.assistRecovery.valid || !PHOrbSameSkillState(&_preview.automation,&state->automation))) {
        [self queueStop:@"本回合隊長、隊員或已用技能次數已改變，請重新規劃"]; return NO;
    }
    if (!_preview.assistRecovery.valid) return YES;
    if (([_goalPlan[@"assistRecoveryHPDependent"] boolValue] || [_goalPlan[@"healingPreferenceActive"] boolValue] ||
        [_goalPlan[@"teamTurnHPDependent"] boolValue]) &&
        !PHOrbSamePlayerState(&_preview,state)) {
        NSString *reason = @"回血規劃的 HP、上限或覺醒狀態已改變，請重新規劃";
        NSMutableDictionary *trace = [_assistTrace mutableCopy];
        trace[@"status"] = @"changed-before-release"; trace[@"actualConfirmed"] = @NO; trace[@"reason"] = reason;
        trace[@"observedHPKnown"] = @(state->automation.hpKnown);
        trace[@"observedHP"] = @(state->automation.hp); trace[@"observedMaximumHP"] = @(state->automation.maximumHP);
        _assistTrace = [trace copy];
        [self queueStop:reason]; return NO;
    }
    if (![self captureAssistRecovery:state]) return NO;
    if (!PHOrbSameAssistRecovery(&_preview.assistRecovery, &state->assistRecovery)) {
        NSMutableDictionary *trace = [_assistTrace mutableCopy];
        trace[@"status"] = @"changed-before-release"; trace[@"actualConfirmed"] = @NO;
        trace[@"observedMechanism"] = [self assistRecoveryTrace:&state->assistRecovery status:@"changed"];
        _assistTrace = [trace copy];
        [self queueStop:@"隊長、有效覺醒、武裝無效或回血來源已改變，請重新規劃"]; return NO;
    }
    if (_preview.enemyTurn.known && (![_engine respondsToSelector:@selector(readEnemyTurnBound:frame:)] ||
        ![_engine readEnemyTurnBound:state frame:_frame] || !PHOrbSameEnemyTurnBound(&_preview.enemyTurn,&state->enemyTurn))) {
        if (!_startSent && !state->dragged && [self tryNextTeamTurnPlan:@"enemy-turn-source-changed" goals:_goalPlan[@"goals"]]) return NO;
        [self queueStop:@"敵傷或回血來源已改變，撤下本回合的無盾進攻"]; return NO;
    }
    return YES;
}
- (BOOL)confirmAssistRecoveryResult:(PHOrbSnapshot *)state {
    if (!_assistAwaitingResult) return YES;
    _assistAwaitingResult = false;
    NSMutableDictionary *trace = [_assistTrace mutableCopy];
    NSDictionary *last = _executionHistory.lastObject;
    const bool receipt = [last[@"releaseConfirmed"] boolValue] && [last[@"status"] isEqual:@"released"] &&
        [last[@"generation"] isEqual:@(_generation)] && [last[@"turn"] isEqual:@(_auto.turn)] &&
        [last[@"wave"] isEqual:@(_assistReleased.wave)];
    const bool context = receipt && PHBattleSameIdentity(&_assistReleased.identity, &state->identity) &&
        _assistReleased.inputManager == state->inputManager && state->wave >= _assistReleased.wave &&
        state->wave - _assistReleased.wave <= 1;
    NSString *reason = nil;
    const bool sampled = context && [self readAssistRecovery:state reason:&reason];
    const bool confirmed = sampled && !state->assistRecovery.turns;
    trace[@"status"] = confirmed ? @"observed-clear" : sampled ? @"unconfirmed-after-turn" : @"unavailable";
    trace[@"known"] = @(sampled); trace[@"actualConfirmed"] = @(confirmed);
    trace[@"observedTurns"] = sampled ? @(state->assistRecovery.turns) : NSNull.null;
    trace[@"waveChanged"] = @(_assistReleased.wave != state->wave);
    if (!confirmed) {
        if (context && !sampled) trace[@"failedRead"] = [self assistRecoveryFailedRead:state];
        trace[@"outcomeCode"] = !context ? @"assist-void-context-changed" : sampled ? @"assist-void-remaining" : @"assist-void-unreadable";
        reason = !context ? @"轉珠後無法核對同一場戰鬥的放手紀錄與樓層，未確認武裝回復；已停止" :
            sampled ? [NSString stringWithFormat:@"轉珠後讀到武裝無效仍有 %u 回合，可能殘留或再次施加；已停止", (unsigned)state->assistRecovery.turns] :
            [NSString stringWithFormat:@"轉珠後讀不到武裝無效剩餘回合，已停止：%@", reason ?: @"缺少可核對的原生資料"];
        trace[@"reason"] = reason;
    }
    // A normal duration tick, a later enemy reapply, or other native effects
    // cannot be separated by this sample. Never label the delta as L-only.
    trace[@"lOnlyAmountConfirmed"] = @NO; _assistTrace = [trace copy];
    if (receipt) {
        NSMutableDictionary *record = [last mutableCopy];
        record[@"assistRecovery"] = _assistTrace;
        [self storeExecutionOutcome:record];
        if (confirmed) _lastAssistRecoverySuccess = [record copy];
    }
    if (!confirmed) { [self queueStop:reason]; return NO; }
    [self logAutomation:@"已重新讀取確認武裝無效為 0；下一回合撤下臨時 L，重判隊伍、技能及原有目標"];
    return YES;
}
