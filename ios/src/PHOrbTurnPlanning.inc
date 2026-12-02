// Common solo plans use current native evidence, never a team/template ID.
NSDictionary *PHOrbPlanForTeamTurn(NSDictionary *plan, const PHOrbSnapshot *state, BOOL recovery) {
    PHOrbGoalSet base={0};
    if (!state || ![plan[@"available"] boolValue] || !PHOrbReadGoals(plan[@"goals"],&base) ||
        !PHOrbCanPreview(state) || !state->automation.valid || state->automation.busy ||
        state->multiplayer.kind!=PHOrbMultiplayerNone || state->identity.sourceMode ||
        !PHBattleIsSinglePlayer(state->identity.entryMode,state->identity.multiplayer)) return plan;
    const PHOrbAssistRecoveryState *e=&state->assistRecovery;
    if (!e->valid || (state->board.minErase ?: 3)!=3 || state->board.minMatch>3) return plan;
    const BOOL hpKnown = state->automation.hpKnown;
    if (hpKnown && (!state->automation.hp || state->automation.hp > state->automation.maximumHP)) return plan;
    const BOOL keepGoals = [plan[@"assistRecoveryKeepGoals"] boolValue];
    const BOOL requireLeaders = !keepGoals && AssistHasLeaderConditions(e);
    if (requireLeaders && e->leaderGoalOverflow)
        return AssistBlocked([plan mutableCopy],@"leader-goal-limit",@"隊長技能的必要消法超過 6 項，已停止");
    const BOOL reduced = requireLeaders && e->leaderGoalsKnown && hpKnown && e->heartFourKnown && e->attackAwakeningsKnown;
    const BOOL injured=hpKnown && state->automation.hp<state->automation.maximumHP;
    const BOOL addHealing=injured && ![plan[@"assistRecoveryHeartPolicy"] isEqual:@"keep"];
    BOOL rankAttack = NO;
    if (!keepGoals && hpKnown && e->attackAwakeningsKnown) {
        rankAttack = recovery;
        for (unsigned c=0;c<5;++c) rankAttack |= e->attackFour[c] || e->attackColumn[c];
    }
    if (!requireLeaders && !addHealing && !rankAttack) return plan;
    PHOrbGoalSet goals={0};
    for (unsigned i=0;i<base.count;++i) {
        const PHOrbGoal g=base.items[i];
        // Only simple output recipes become optional quality. Exact, square,
        // cross, multigroup, Combo and color requirements remain mandatory.
        if (reduced && g.count==1 && (g.kind==PHOrbGoalFour || g.kind==PHOrbGoalColumn)) continue;
        if (!AssistMergeGoal(&goals,g)) return plan;
    }
    NSMutableDictionary *result=[plan mutableCopy];
    if (requireLeaders) for (unsigned i=0;i<e->leaderGoals.count;++i) if (!AssistMergeLeaderGoal(&goals,e->leaderGoals.items[i])) {
        result[@"available"]=@NO; result[@"message"]=@"目前隊長條件與必要目標超過 6 項，已停止"; return result;
    }
    // Unknown leader/output clauses keep the complete saved recipe. HP
    // recovery can still be added; it does not depend on reducing that recipe.
    if (addHealing) {
        const BOOL four=e->heartFourProviders && ![plan[@"assistRecoveryHeartPolicy"] isEqual:@"match"];
        BOOL covered=NO;
        for (unsigned i=0;i<goals.count;++i) if (goals.items[i].colors==32) {
            const PHOrbGoal g=goals.items[i];
            covered |= four ? g.kind==PHOrbGoalFour :
                (g.kind!=PHOrbGoalColors && g.kind!=PHOrbGoalCombo);
        }
        if (!covered && !AssistMergeGoal(&goals,(PHOrbGoal){(uint8_t)(four ? PHOrbGoalFour : PHOrbGoalMatch),32,1,(uint8_t)(four ? 0 : 3)})) {
            result[@"available"]=@NO; result[@"message"]=@"回血與必要目標超過 6 項，已停止"; return result;
        }
    }
    result[@"teamTurnOriginalGoals"]=plan[@"goals"]; result[@"goals"]=PHOrbGoalsJSON(&goals);
    result[@"message"]=PHOrbGoalsDescription(result[@"goals"]);
    result[@"teamTurnActive"]=@YES; result[@"teamTurnRecovery"]=@(recovery);
    result[@"teamTurnHPDependent"]=@YES;
    result[@"teamTurnLeaderRequired"]=@(requireLeaders);
    result[@"teamTurnLeaderReduced"]=@(reduced);
    result[@"teamTurnLeaderPartial"]=@(requireLeaders && e->leaderGoalsPartial);
    result[@"teamTurnLeaderMinimumCombo"]=@(requireLeaders ? e->leaderMinimumTotalCombo : 0);
    result[@"teamTurnLeaderGoals"]=PHOrbGoalsJSON(&e->leaderGoals);
    if (requireLeaders && e->leaderMinimumSkillUses) {
        result[@"teamTurnLeaderSkillUsesRequired"]=@(e->leaderMinimumSkillUses);
        result[@"teamTurnObservedSkillUses"]=@(state->automation.skillUses);
    }
    if (requireLeaders && e->leaderMinimumSkillUses > state->automation.skillUses)
        result[@"teamTurnReason"]=[NSString stringWithFormat:@"本回合已用 %u 次技能，隊長需要 %u 次，保留原配方與已確認的消珠條件",
            (unsigned)state->automation.skillUses,(unsigned)e->leaderMinimumSkillUses];
    else if (requireLeaders && e->leaderGoalsPartial)
        result[@"teamTurnReason"]=@"部分隊長效果可確認，保留完整配方並加入已辨識的發動條件";
    else if (!reduced)
        result[@"teamTurnReason"] = requireLeaders ? @"保留原配方並加入已確認的雙隊長條件" :
            addHealing ? @"保留原配方，依目前 HP 與有效覺醒追加回血目標" : @"保留原配方，依有效攻擊覺醒選路";
    else
        result[@"teamTurnReason"] = recovery ? @"先完成雙隊長、解除及回血要求，安全與回血相同時優先選有效攻擊消法，再比較步數" :
            @"完成隊長與指定條件後，依有效覺醒偏好多組四消及獨立縱列";
    return result;
}

NSDictionary *PHOrbPlanForUnmatchableTurn(NSDictionary *plan, const PHOrbSnapshot *state, unsigned colors) {
    PHOrbGoalSet goals={0};
    if (![plan[@"available"] boolValue] || !state || !state->unmatchableKnown || !state->unmatchableTurns ||
        !state->unmatchableRecovery.valid || state->unmatchableRecovery.turns!=state->unmatchableTurns || !colors || colors>31 ||
        (colors&state->board.unmatchableColors) || !PHOrbReadGoals(plan[@"goals"],&goals)) return plan;
    for (unsigned c=0;c<5;++c) if ((colors&(1u<<c)) &&
        (!state->unmatchableRecovery.providers[c] || state->unmatchableRecovery.perColor[c]<state->unmatchableTurns)) return plan;
    NSMutableDictionary *result=[plan mutableCopy];
    if (!AssistMergeGoal(&goals,(PHOrbGoal){PHOrbGoalFour,(uint8_t)colors,1,0})) {
        result[@"available"]=@NO; result[@"message"]=@"不可消回復與必要目標超過 6 項，已停止"; return result;
    }
    result[@"goals"]=PHOrbGoalsJSON(&goals); result[@"unmatchableRecoveryActive"]=@YES;
    result[@"unmatchableRecoveryColors"]=@(colors);
    result[@"message"]=PHOrbGoalsDescription(result[@"goals"]);
    return result;
}
