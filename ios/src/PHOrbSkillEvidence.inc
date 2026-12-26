// Bounded, Session-owned evidence for ordinary solo rotation rules. These
// records never authorize skills, infer haste/delay, or permit a rescue stall.
// The battle counter is local to this Session; native pointers are not exported.
- (void)bindSkillEvidence:(const PHOrbSnapshot *)state {
    const bool sameBattle = PHBattleSameIdentity(&_skillEvidenceIdentity,&state->identity);
    if (_skillEvidenceBound && sameBattle) return;
    // Keep the stopped search available through scene exit and a rebind to
    // the same entry. A different verified solo identity starts a new maximum.
    if (!sameBattle) _slowestSpinnerFailure = @{};
    _skillEvidenceIdentity = state->identity; _skillEvidenceBound = true; ++_skillEvidenceBattle;
    [_skillUseHistory removeAllObjects]; [_lastConfirmedSkillUses removeAllObjects];
    // Keep the last stop as a frozen historical record, including its battle.
}
- (NSDictionary *)skillEvidenceState:(const PHOrbSnapshot *)state {
    NSMutableArray *members = [NSMutableArray array];
    for (NSUInteger slot = 0; slot < 6; ++slot) {
        const auto &member = state->automation.members[slot];
        [members addObject:@{@"slot":@(slot + 1),@"number":@(member.number),@"charge":@(member.charge),
            @"assistCatalogID":@(member.assistCatalogID),@"active":@(member.active),@"bound":@(member.bound),
            @"skillStages":@[@(member.skillStage[0]),@(member.skillStage[1])]}];
    }
    return @{@"dungeon":@(state->identity.dungeon),@"floor":@(state->identity.floor),@"wave":@(state->wave),
        @"phase":@(state->phase),@"members":members,@"skillUses":@(state->automation.skillUses),
        @"attributeAbsorbColors":state->automation.enemiesKnown ? @(state->automation.attributeAbsorbColors) : (id)NSNull.null,
        @"enemyEffects":@(state->automation.enemyEffects),@"playerBypass":@(state->automation.playerBypass),
        @"playerEffects":@(state->automation.playerEffects),@"statusKnown":@(state->automation.statusKnown),
        @"hp":@(state->automation.hp),@"maximumHP":@(state->automation.maximumHP),
        @"hpKnown":@(state->automation.hpKnown)};
}
- (void)recordConfirmedRuleSkill {
    if (_skillRule >= _skillRules.count || !PHBattleSameIdentity(&_skillBefore.identity,&_live.identity)) return;
    [self bindSkillEvidence:&_live];
    NSDictionary *rule = _skillRules[_skillRule];
    const NSUInteger slot = [rule[@"slot"] unsignedIntegerValue];
    if (!slot || slot > 6) return;
    NSDictionary *record = @{@"status":@"confirmed",@"battle":@(_skillEvidenceBattle),
        @"timingEpoch":@(_skillEvidenceTimingEpoch),
        @"observedTurn":@(_observedTurn),@"autoTurn":@(_auto.turn),@"rule":@(_skillRule + 1),@"slot":@(slot),
        @"profileID":_activeProfile[@"id"] ?: @"",@"requestedSkill":rule[@"skill"] ?: @0,
        @"requestedSource":rule[@"source"] ?: @"auto",
        @"assistFallback":@((_assistFallbackRules & (1u << _skillRule)) != 0),
        @"nativeDecision":_skillAttemptContexts[@(_skillRule)] ?: @{},
        @"trigger":[rule copy],@"before":[self skillEvidenceState:&_skillBefore],@"after":[self skillEvidenceState:&_live]};
    if (_skillUseHistory.count >= 24) [_skillUseHistory removeObjectAtIndex:0];
    [_skillUseHistory addObject:record]; _lastConfirmedSkillUses[@(slot)] = record;
}
- (void)recordRequiredSkillStop:(NSUInteger)index {
    if (index >= _skillRules.count) return;
    [self bindSkillEvidence:&_live];
    NSDictionary *rule = _skillRules[index];
    const NSUInteger slot = [rule[@"slot"] unsignedIntegerValue];
    NSDictionary *last = _lastConfirmedSkillUses[@(slot)] ?: @{};
    NSMutableDictionary *record = [@{@"schema":@1,@"battle":@(_skillEvidenceBattle),
        @"timingEpoch":@(_skillEvidenceTimingEpoch),
        @"observedTurn":@(_observedTurn),@"autoTurn":@(_auto.turn),@"rule":@(index + 1),@"slot":@(slot),
        @"profileID":_activeProfile[@"id"] ?: @"",@"trigger":[rule copy],@"reason":_ruleDecisions[index],
        @"nativeDecision":index < _decisionContexts.count ? _decisionContexts[index] : @{},
        @"state":[self skillEvidenceState:&_live],@"lastConfirmedUse":last,
        @"confirmedUses":[_skillUseHistory copy],@"historyLimit":@24,
        @"historyScope":@"ordinary-solo-rotation-confirmed-only",
        @"manualAndOpeningUsesIncluded":@NO,@"futureChargeKnown":@NO,@"survivalKnown":@NO,
        @"deferred":@NO} mutableCopy];
    if (_observedTurn && [last[@"observedTurn"] unsignedIntegerValue] &&
        [last[@"timingEpoch"] isEqual:@(_skillEvidenceTimingEpoch)] &&
        [last[@"observedTurn"] unsignedIntegerValue] <= _observedTurn)
        record[@"observedTurnsSinceLastUse"] = @(_observedTurn - [last[@"observedTurn"] unsignedIntegerValue]);
    _requiredSkillStop = [record copy];
}
- (NSString *)stageAbsorbFailure:(NSString *)reason {
    if (!_stageAvoidColors || _stageAbsorbRule >= _ruleDecisions.count || !_hasLive || !_live.valid ||
        _live.wave != _stageAbsorbRefusal.wave || !PHBattleSameIdentity(&_live.identity,&_stageAbsorbRefusal.identity)) return reason;
    NSString *detail = [NSString stringWithFormat:@"屬性吸收 · 嘗試開技時：%@；%@",
        _unavailableReasons[@(_stageAbsorbRule)] ?: @"解吸收技能尚差 1 充能",reason];
    _ruleDecisions[_stageAbsorbRule] = detail;
    [self recordRequiredSkillStop:_stageAbsorbRule];
    return detail;
}
