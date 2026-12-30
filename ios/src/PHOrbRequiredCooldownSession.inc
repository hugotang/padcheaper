// Only a verified native body-CD refusal can defer a supported required
// rule. No skill receipt, guessed charge tick or multiplayer permission.
static BOOL RequiredCooldownRule(NSDictionary *rule) {
    return [rule[@"enabled"] boolValue] && [rule[@"required"] boolValue] &&
        [rule[@"source"] isEqual:@"body"] &&
        [@[@"none",@"awoken_bind"] containsObject:rule[@"status"]] &&
        [@[@"none",@"unmatchable"] containsObject:rule[@"obstacle"]] &&
        [@[@"none",@"damage_absorb",@"attribute_absorb",@"damage_void",@"combo_absorb"] containsObject:rule[@"enemy"]] &&
        (![rule[@"status"] isEqual:@"none"] || ![rule[@"obstacle"] isEqual:@"none"] || ![rule[@"enemy"] isEqual:@"none"]);
}
- (BOOL)prepareRequiredCooldown:(uint16_t)required {
    if (!_waitRequiredSkill || !required || !_auto.active() || _auto.eight() || _stageSkillsOnly || _stageLightQuick || _fixedOnceActive ||
        _activeProfile[@"fixedPlan"] || _activeProfile[@"activity"] ||
        _live.multiplayer.kind!=PHOrbMultiplayerNone || _live.identity.sourceMode ||
        !PHBattleIsSinglePlayer(_live.identity.entryMode,_live.identity.multiplayer) ||
        !PHOrbCanPreview(&_live) || !_live.automation.window ||
        (_requiredCooldownRules & required)!=required || (_unavailableRules & required)!=required ||
        !PHOrbSameAutomation(&_requiredCooldownRefusal,&_live)) return NO;
    NSMutableArray *rules=[NSMutableArray array];
    for (NSUInteger i=0;i<_skillRules.count;++i) if (required & (1u<<i)) {
        if (!RequiredCooldownRule(_skillRules[i]) ||
            ![_skillAttemptContexts[@(i)][@"bodyChargeDeficit"] unsignedIntegerValue]) return NO;
        [rules addObject:@{@"rule":@(i+1),@"slot":_skillRules[i][@"slot"],
            @"nativeDecision":_skillAttemptContexts[@(i)]}];
    }
    _requiredWaitRules=required;
    _requiredWaitTrace=@{@"status":@"pending-plan",@"rules":rules,@"observedTurn":@(_observedTurn),
        @"wave":@(_live.wave),@"deferred":@YES,@"skillConfirmed":@NO,
        @"futureChargeKnown":@NO,@"survivalKnown":@NO};
    return YES;
}
- (void)planRequiredCooldown {
    const auto &leader=_preview.assistRecovery;
    const bool shield=leader.leaderShieldKnown && !leader.leaderShieldUnavailable &&
        (leader.leaderShieldGoals.count || leader.leaderShieldMinimumCombo);
    if (!shield && [_engine respondsToSelector:@selector(readEnemyTurnBound:frame:)])
        [_engine readEnemyTurnBound:&_preview frame:_frame];

    NSMutableDictionary *plan=[PHOrbPlanForSkillCooldown(_goalPlan,&_preview) mutableCopy];
    NSMutableDictionary *trace=[_requiredWaitTrace mutableCopy];
    const BOOL available=[plan[@"available"] boolValue];
    if (available) {
        for (NSUInteger i=0;i<_skillRules.count;++i) if (_requiredWaitRules & (1u<<i))
            _ruleDecisions[i]=[_ruleDecisions[i] stringByAppendingString:@"；本回合嘗試減傷回血，下一回合重查技能"];
    } else if (plan[@"skillCooldownBlockedGoal"]) {
        NSMutableArray *charges=[NSMutableArray array];
        for (NSDictionary *rule in trace[@"rules"]) {
            NSDictionary *decision=rule[@"nativeDecision"];
            const unsigned charge=[decision[@"charge"] unsignedIntValue];
            const unsigned cooldown=charge+[decision[@"bodyChargeDeficit"] unsignedIntValue];
            [charges addObject:[NSString stringWithFormat:@"第 %@ 格 #%@ 本體冷卻中（充能 %u/%u）",
                rule[@"slot"],decision[@"number"],charge,cooldown]];
        }
        plan[@"message"]=[NSString stringWithFormat:@"%@，%@",[charges componentsJoinedByString:@"、"],plan[@"message"]];
        plan[@"teamTurnReason"]=plan[@"message"];
        trace[@"blocker"]=@"unmatchable-goal";
        trace[@"blockedGoal"]=plan[@"skillCooldownBlockedGoal"];
        trace[@"unmatchableColors"]=@(_preview.board.unmatchableColors);
        trace[@"unmatchableTurns"]=@(_preview.unmatchableTurns);
    }
    trace[@"status"]=available ? @"planned" : @"blocked";
    trace[@"deferred"]=@(available);
    trace[@"tier"]=plan[@"teamTurnTier"] ?: @"";
    trace[@"reason"]=(available ? plan[@"teamTurnReason"] : plan[@"message"]) ?: @"";
    trace[@"enemyTurnBoundKnown"]=@(_preview.enemyTurn.known);
    _requiredWaitTrace=[trace copy];
    plan[@"skillCooldownWaitTrace"]=_requiredWaitTrace;
    _goalPlan=[plan copy];
}
- (BOOL)validateRequiredCooldown:(const PHOrbSnapshot *)state {
    if (!_requiredWaitRules) return YES;
    const auto &a=_requiredCooldownRefusal.automation;
    const auto &b=state->automation;
    if (_auto.active() && !_auto.eight() && state->multiplayer.kind==PHOrbMultiplayerNone &&
        !state->identity.sourceMode && PHBattleIsSinglePlayer(state->identity.entryMode,state->identity.multiplayer) &&
        PHOrbSameTurn(&_requiredCooldownRefusal,state) && PHOrbSameLeaders(&_requiredCooldownRefusal,state) &&
        PHOrbSameSkillState(&a,&b) && PHOrbSamePlayerState(&_requiredCooldownRefusal,state) &&
        _requiredCooldownRefusal.unmatchableKnown==state->unmatchableKnown &&
        state->unmatchableTurns==_requiredCooldownRefusal.unmatchableTurns &&
        state->board.unmatchableColors==_requiredCooldownRefusal.board.unmatchableColors &&
        a.enemiesKnown && b.enemiesKnown && a.enemyEffects==b.enemyEffects && a.playerBypass==b.playerBypass &&
        a.attributeAbsorbColors==b.attributeAbsorbColors && a.activeEnemies==b.activeEnemies && !b.busy) return YES;
    [self queueStop:@"等候必要解除技期間，技能充能、隊伍、HP 或敵我效果已改變，請重新規劃"];
    return NO;
}
