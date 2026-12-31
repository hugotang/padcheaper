// Shared team plans use current native evidence, never a team/template ID.
NSDictionary *PHOrbPlanForTeamTurn(NSDictionary *plan, const PHOrbSnapshot *state, BOOL recovery) {
    PHOrbGoalSet base={0};
    const BOOL asksAttack = [plan[@"teamTurnTier"] isEqual:@"unshielded-attack"];
    const BOOL asksShield = [plan[@"teamTurnTier"] isEqual:@"shield"];
    const BOOL currentLeaders = [plan[@"leaderSource"] isEqual:@"current-team"];
    NSDictionary *(^unavailable)(void) = ^NSDictionary *{
        return (currentLeaders || asksAttack || asksShield) ? AssistBlocked([plan mutableCopy],@"leader-evidence-unavailable",
            @"這次求路缺少可確認的隊長或敵傷條件，已停止") : plan;
    };
    const BOOL catalogBlocked = ![plan[@"available"] boolValue] && [plan[@"unsupported"] count] > 0;
    if ((currentLeaders || [plan[@"leaderSource"] isEqual:@"unindexed"]) &&
        !CurrentLeaderPairMatches(state,currentLeaders)) return unavailable();
    if (!state || (![plan[@"available"] boolValue] && !catalogBlocked) || !PHOrbReadGoals(plan[@"goals"],&base) ||
        !PHOrbCanPreview(state) || !state->automation.valid || state->automation.busy ||
        !PHOrbSmartPlanningMode(state)) return unavailable();
    const PHOrbAssistRecoveryState *e=&state->assistRecovery;
    if (currentLeaders && [plan[@"teamTurnLeaderSignature"] unsignedLongLongValue] != e->leaderSignature) return unavailable();
    if (!e->valid || (state->board.minErase ?: 3)!=3 || state->board.minMatch>3) return unavailable();
    if (state->multiplayer.kind==PHOrbMultiplayerFour) {
        // Competitive local turn: one native fixed-variant leader and four
        // selected members. No solo HP recipe or invented event-score weights.
        if (!PHOrbLeaderContextReady(state) || !state->leaderContext.extraHelper || !e->leaderSignature)
            return AssistBlocked([plan mutableCopy],@"four-player-team-unavailable",@"4 人單次：本機單邊隊長來源未確認");
        if (!e->leaderGoalsKnown)
            return AssistBlocked([plan mutableCopy],@"four-player-leader-unsupported",@"4 人單次：隊長條件尚未完整解析，可改用嚴格設定並確認隊長目標");
        if (recovery || asksAttack || asksShield)
            return AssistBlocked([plan mutableCopy],@"four-player-tier-unavailable",@"4 人單次不套用單人解除或耐久層級");
        const BOOL attack=[plan[@"teamTurnTier"] isEqual:@"four-attack"];
        const BOOL combo=[plan[@"teamTurnTier"] isEqual:@"four-combo"];
        if (!attack && !combo && (e->leaderShieldUnavailable || e->leaderAttackUnavailable))
            return AssistBlocked([plan mutableCopy],@"four-player-activation-unavailable",@"4P 完整隊長條件缺少有效發動來源");
        if (attack && (!e->leaderAttackGoalsKnown || e->leaderAttackUnavailable))
            return AssistBlocked([plan mutableCopy],@"four-player-attack-unavailable",@"4P 攻擊條件未完整確認");
        const PHOrbGoalSet goals=combo ? (PHOrbGoalSet){0} : attack ? e->leaderAttackGoals : e->leaderGoals;
        if (!AssistMergeLeaderGoals(&base,&goals))
            return AssistBlocked([plan mutableCopy],@"goal-limit",@"4 人隊長與指定目標超過六項");
        NSMutableDictionary *result=[plan mutableCopy];
        result[@"available"]=@YES; result[@"goals"]=PHOrbGoalsJSON(&base);
        result[@"message"]=PHOrbGoalsDescription(result[@"goals"]);
        result[@"teamTurnActive"]=@YES; result[@"teamTurnTier"]=combo ? @"four-combo" : attack ? @"four-attack" : @"four-player";
        result[@"teamTurnOriginalGoals"]=plan[@"goals"];
        result[@"teamTurnLeaderRequired"]=@(!combo); result[@"teamTurnLeaderGoals"]=PHOrbGoalsJSON(&goals);
        result[@"teamTurnLeaderMinimumCombo"]=@(combo ? 0 : attack ? e->leaderAttackMinimumCombo : e->leaderMinimumTotalCombo);
        result[@"teamTurnHPDependent"]=@NO;
        result[@"teamTurnReason"]=combo ? @"隊長條件不足：以首批 Combo 為先，再比較輸出與步數" : attack ?
            @"完整隊長條件不足：保留可達的攻擊條件" : e->attackRoster.known ?
            @"依本機單邊隊長與五位實際隊員比較首批輸出；關卡特殊消珠分數尚未估算" :
            @"依本機單邊隊長求路；隊員輸出估值不可用，保留既有消法偏好";
        return result;
    }
    const BOOL hpKnown = state->automation.hpKnown;
    if (hpKnown && (!state->automation.hp || state->automation.hp > state->automation.maximumHP)) return unavailable();
    const BOOL keepGoals = [plan[@"assistRecoveryKeepGoals"] boolValue];
    const BOOL preserveRequiredGoals = [plan[@"teamTurnPreserveRequiredGoals"] boolValue];
    const BOOL requireLeaders = (currentLeaders || !keepGoals) && AssistHasLeaderConditions(e);
    const BOOL reduced = requireLeaders && e->leaderGoalsKnown && hpKnown && e->heartFourKnown && e->attackAwakeningsKnown;
    const BOOL unshielded = state->multiplayer.kind==PHOrbMultiplayerNone &&
        requireLeaders && asksAttack && e->leaderAttackGoalsKnown &&
        PHOrbGoalsValid(&e->leaderAttackGoals) && (e->leaderAttackGoals.count || e->leaderAttackMinimumCombo) &&
        PHOrbCanTakeEnemyTurn(state,true);
    if (requireLeaders && !unshielded && e->leaderShieldUnavailable) {
        NSMutableDictionary *blocked=[plan mutableCopy];
        blocked[@"teamTurnTier"]=plan[@"teamTurnTier"] ?: @"recipe";
        blocked[@"teamTurnLeaderRequired"]=@YES;
        return AssistBlocked(blocked,@"leader-shield-unavailable",@"本回合的隊長減傷缺少有效發動來源");
    }
    const BOOL shieldKnown = requireLeaders && e->leaderShieldKnown &&
        PHOrbGoalsValid(&e->leaderShieldGoals) && (e->leaderShieldGoals.count || e->leaderShieldMinimumCombo);
    if ((asksAttack && !unshielded) || (asksShield && !shieldKnown)) return unavailable();
    const BOOL attackKnown = requireLeaders && e->leaderAttackFloorKnown && !e->leaderAttackUnavailable &&
        !e->leaderGoalOverflow && (e->leaderGoals.count || e->leaderMinimumTotalCombo);
    if (catalogBlocked && !attackKnown && !shieldKnown && !unshielded) return plan;
    const BOOL shieldOnly = !unshielded && shieldKnown && ([plan[@"teamTurnTier"] isEqual:@"shield"] || e->leaderAttackUnavailable ||
        e->leaderGoalOverflow || (catalogBlocked && !attackKnown));
    if (requireLeaders && !shieldOnly && !unshielded && (e->leaderGoalOverflow || e->leaderAttackUnavailable))
        return AssistBlocked([plan mutableCopy],e->leaderGoalOverflow ? @"leader-goal-limit" : @"leader-attack-unavailable",
            e->leaderGoalOverflow ? @"隊長技能的必要消法超過 6 項，已停止" : @"當回合進攻無法發動，也未能確認可用的隊長減傷");
    const BOOL leaderAttackOnly = !shieldOnly && !unshielded && attackKnown && (catalogBlocked || [plan[@"teamTurnTier"] isEqual:@"leader-attack"]);
    const BOOL useRecipe = !shieldOnly && !leaderAttackOnly && !unshielded;
    const PHOrbGoalSet *leaderGoals = shieldOnly ? &e->leaderShieldGoals : unshielded ? &e->leaderAttackGoals : &e->leaderGoals;
    const BOOL injured=hpKnown && state->automation.hp<state->automation.maximumHP;
    const BOOL addHealing=injured && useRecipe && ![plan[@"assistRecoveryHeartPolicy"] isEqual:@"keep"];
    BOOL rankAttack = NO;
    if (!keepGoals && hpKnown && e->attackAwakeningsKnown) {
        rankAttack = recovery || e->attackRoster.known;
        for (unsigned c=0;c<5;++c) rankAttack |= e->attackFour[c] || e->attackColumn[c];
    }
    if (!requireLeaders && !addHealing && !rankAttack) return plan;
    PHOrbGoalSet goals={0};
    // Auto recipes may fall back to actual shields. A manual smart one-shot
    // keeps its mandatory shapes through all tiers, including square counts.
    // Low-HP and enemy requirements are added downstream from fresh evidence.
    // A live pair supplies the leader clauses below. Reapplying its strict
    // preview as a saved recipe would also force optional RCV on every retry.
    for (unsigned i=0;!currentLeaders && (useRecipe || preserveRequiredGoals) && i<base.count;++i) {
        const PHOrbGoal g=base.items[i];
        // Only simple output recipes become optional quality. Exact, square,
        // cross, multigroup, Combo and color requirements remain mandatory.
        if (reduced && g.count==1 && (g.kind==PHOrbGoalFour || g.kind==PHOrbGoalColumn)) continue;
        if (!AssistMergeGoal(&goals,g)) return plan;
    }
    NSMutableDictionary *result=[plan mutableCopy];
    result[@"available"] = @YES;
    result[@"teamTurnActive"]=@YES;
    result[@"teamTurnTier"]=shieldOnly ? @"shield" : unshielded ? @"unshielded-attack" : leaderAttackOnly ? @"leader-attack" : @"recipe";
    result[@"teamTurnOriginalGoals"]=plan[@"goals"];
    result[@"teamTurnLeaderRequired"]=@(requireLeaders);
    result[@"teamTurnLeaderShieldGoals"]=PHOrbGoalsJSON(&e->leaderShieldGoals);
    result[@"teamTurnLeaderGoals"]=PHOrbGoalsJSON(leaderGoals);
    if (requireLeaders && !AssistMergeLeaderGoals(&goals,leaderGoals)) {
        result[@"teamTurnGoalLimit"]=@YES;
        result[@"available"]=@NO; result[@"message"]=@"目前隊長條件與必要目標超過 6 項，已停止"; return result;
    }
    // Unknown leader/output clauses keep the complete saved recipe. HP
    // recovery can still be added; it does not depend on reducing that recipe.
    if (unshielded && !PHOrbCanTakeEnemyTurn(state,false)) {
        // Search with a mandatory heart group. Actual first-wave removal is
        // also independently checked in the replay and immediately at release.
        if (!AssistMergeLeaderGoal(&goals,(PHOrbGoal){PHOrbGoalMatch,32,1,3})) {
            result[@"teamTurnGoalLimit"]=@YES;
            return AssistBlocked(result,@"goal-limit",@"必要回血與進攻條件超過六個目標");
        }
        result[@"teamTurnNeedsFirstHearts"]=@YES;
    }
    if (addHealing) {
        const BOOL four=e->heartFourProviders && ![plan[@"assistRecoveryHeartPolicy"] isEqual:@"match"];
        BOOL covered=NO;
        for (unsigned i=0;i<goals.count;++i) if (goals.items[i].colors==32) {
            const PHOrbGoal g=goals.items[i];
            covered |= four ? g.kind==PHOrbGoalFour :
                (g.kind!=PHOrbGoalColors && g.kind!=PHOrbGoalCombo);
        }
        if (!covered && !AssistAddHealingGoal(&goals,(PHOrbGoal){(uint8_t)(four ? PHOrbGoalFour : PHOrbGoalMatch),32,1,(uint8_t)(four ? 0 : 3)})) {
            result[@"teamTurnGoalLimit"]=@YES;
            result[@"available"]=@NO; result[@"message"]=@"回血與必要目標超過 6 項，已停止"; return result;
        }
        // On an assist turn, reserve the mandatory L before optional RCV.
        if (requireLeaders && !(recovery && e->turns)) AssistPreferLeaderRecovery(&goals,state);
    }
    result[@"goals"]=PHOrbGoalsJSON(&goals);
    if (requireLeaders && useRecipe) result[@"teamTurnRecipeAddsGoals"]=@(![[NSSet setWithArray:result[@"goals"]]
        isEqualToSet:[NSSet setWithArray:result[@"teamTurnLeaderGoals"]]]);
    result[@"message"]=PHOrbGoalsDescription(result[@"goals"]);
    result[@"teamTurnRecovery"]=@(recovery);
    result[@"teamTurnHPDependent"]=@YES;
    result[@"teamTurnLeaderReduced"]=@(reduced);
    result[@"teamTurnLeaderPartial"]=@(requireLeaders && e->leaderGoalsPartial);
    result[@"teamTurnLeaderMinimumCombo"]=@(requireLeaders ? (shieldOnly ? e->leaderShieldMinimumCombo :
        unshielded ? e->leaderAttackMinimumCombo : e->leaderMinimumTotalCombo) : 0);
    if (shieldOnly && e->leaderAttackUnavailable) result[@"teamTurnAttackStatus"]=@"activation-unavailable";
    if (requireLeaders && e->leaderMinimumSkillUses) {
        result[@"teamTurnLeaderSkillUsesRequired"]=@(e->leaderMinimumSkillUses);
        result[@"teamTurnObservedSkillUses"]=@(state->automation.skillUses);
    }
    if (unshielded)
        result[@"teamTurnReason"]=@"攻守無法兼得，本回合按已核對的敵傷上限及放手 HP 下限求進攻";
    else if (shieldOnly)
        result[@"teamTurnReason"]=preserveRequiredGoals ? @"保留手動必要形狀與組數，加入隊長減傷條款求路" :
            @"進攻配方未能達成，這一盤改以隊長減傷條款求路";
    else if (leaderAttackOnly)
        result[@"teamTurnReason"]=@"依當回合雙隊長的攻擊與減傷條件求路";
    else if (requireLeaders && e->leaderMinimumSkillUses > state->automation.skillUses)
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
    NSString *failure = plan[@"teamTurnFallback"][@"message"];
    if (failure.length) {
        NSString *detail = result[@"teamTurnReason"];
        if (shieldOnly && !preserveRequiredGoals) {
            NSString *status = result[@"teamTurnAttackStatus"];
            detail = [status isEqual:@"unknown-enemy-turn"] ? @"敵傷上限未確認，改求隊長減傷" :
                [status isEqual:@"lethal-bound"] ? @"無盾時 HP 不足，改求隊長減傷" : @"改求隊長減傷";
        }
        result[@"teamTurnReason"] = [NSString stringWithFormat:@"%@。%@",failure,detail];
    }
    return result;
}

// Only a currently matchable attacking color with enough native recovery
// for the entire effect can unlock a later existing-orb cascade.
unsigned PHOrbEligibleUnmatchableRecoveryColors(const PHOrbSnapshot *state) {
    if (!state || !state->unmatchableKnown || !state->unmatchableTurns || !state->board.unmatchableColors ||
        !state->unmatchableRecovery.valid || state->unmatchableRecovery.turns!=state->unmatchableTurns) return 0;
    unsigned colors=0;
    for (unsigned c=0;c<5;++c) if (!(state->board.unmatchableColors&(1u<<c)) &&
        state->unmatchableRecovery.providers[c] && state->unmatchableRecovery.perColor[c]>=state->unmatchableTurns)
        colors|=1u<<c;
    return colors;
}

// The offensive recipe resumes after the actual native skill becomes ready.
// A waiting turn needs current shield activation or an independent enemy-turn
// bound; activating a shield alone is not a proof against every enemy action.
NSDictionary *PHOrbPlanForSkillCooldown(NSDictionary *plan, const PHOrbSnapshot *state) {
    NSMutableDictionary *request=[plan mutableCopy];
    if (!state || state->multiplayer.kind!=PHOrbMultiplayerNone || state->identity.sourceMode ||
        !PHBattleIsSinglePlayer(state->identity.entryMode,state->identity.multiplayer) ||
        !PHOrbCanPreview(state) || !state->automation.valid || !state->automation.hpKnown ||
        !state->automation.statusKnown || !state->automation.hp ||
        state->automation.hp>state->automation.maximumHP || !state->assistRecovery.valid)
        return AssistBlocked(request,@"cooldown-state-unavailable",@"等候必要解除技：目前隊伍或 HP 未確認，已停止");
    const PHOrbAssistRecoveryState *e=&state->assistRecovery;
    const BOOL shield=AssistHasLeaderConditions(e) && e->leaderShieldKnown && !e->leaderShieldUnavailable &&
        PHOrbGoalsValid(&e->leaderShieldGoals) && (e->leaderShieldGoals.count || e->leaderShieldMinimumCombo);
    if (!shield && !PHOrbCanTakeEnemyTurn(state,true))
        return AssistBlocked(request,@"cooldown-defense-unavailable",@"等候必要解除技：缺少可發動的隊長減傷或可承受敵傷的證據，已停止");
    request[@"teamTurnTier"]=shield ? @"shield" : @"unshielded-attack";
    NSMutableDictionary *result=[PHOrbPlanForTeamTurn(request,state,NO) mutableCopy];
    if (![result[@"available"] boolValue]) return result;
    if (![result[@"teamTurnActive"] boolValue])
        return AssistBlocked(result,@"cooldown-plan-unavailable",@"等候必要技能：耐久規劃未能建立，已停止");
    PHOrbGoalSet goals={0};
    if (!PHOrbReadGoals(result[@"goals"],&goals))
        return AssistBlocked(result,@"cooldown-goals-unavailable",@"等候必要解除技：耐久目標無法確認，已停止");
    const unsigned recoveryColors=PHOrbEligibleUnmatchableRecoveryColors(state);
    if (state->automation.hp<state->automation.maximumHP) {
        // Injured turns require a heart group; the user's stricter low-HP
        // rule is merged later by the ordinary planner.
        if (!AssistMergeLeaderGoal(&goals,(PHOrbGoal){PHOrbGoalMatch,32,1,3}))
            return AssistBlocked(result,@"goal-limit",@"等候必要解除技：減傷與回血目標超過六項，已停止");
        // A proved latent route may unlock hearts for a later existing-orb
        // cascade. It receives no first-wave healing lower-bound credit.
        goals.firstWaveHearts=!shield || !(state->board.unmatchableColors&32u) || !recoveryColors;
        result[@"teamTurnNeedsFirstHearts"]=@(goals.firstWaveHearts);
    }
    result[@"goals"]=PHOrbGoalsJSON(&goals);
    // Fishing can change the supply, but every exchange retains the same
    // blocked colors. Match/shape groups may reuse any one allowed color.
    const unsigned blocked=state->board.unmatchableColors&63u;
    if (state->unmatchableKnown && state->unmatchableTurns && blocked) {
        for (unsigned i=0;i<goals.count;++i) {
            const PHOrbGoal goal=goals.items[i];
            if (goal.kind==PHOrbGoalCombo) continue;
            // Recovery takes effect after the first removal. A cooldown turn
            // cannot defer an exact count or the first-wave HP proof.
            const BOOL firstHearts=PHOrbGoalNeedsFirstWaveHearts(&goals,&goal);
            if (recoveryColors && !firstHearts && goal.kind!=PHOrbGoalExact) continue;
            const unsigned colorsNeeded=goal.kind==PHOrbGoalColors ? goal.count : 1;
            if ((unsigned)__builtin_popcount(goal.colors & ~blocked)>=colorsNeeded) continue;
            NSDictionary *clause=result[@"goals"][i];
            const BOOL needsHealing=goal.colors==32 && ![result[@"teamTurnLeaderGoals"] containsObject:clause];
            NSString *purpose=needsHealing ? @"耐久回血" : shield ? @"隊長減傷" : @"隊長攻擊";
            NSString *reason=[NSString stringWithFormat:@"%@不可消剩 %u 回合，無法達成%@條件「%@%@」，已停止耐久",
                blocked==63 ? @"全部六色" : PHOrbColorTitle(blocked), (unsigned)state->unmatchableTurns,
                purpose, firstHearts ? @"首消" : @"", PHOrbGoalDescription(clause)];
            result[@"available"]=@NO;
            result[@"skillCooldownBlockedGoal"]=clause;
            result[@"teamTurnReason"]=reason;
            result[@"message"]=reason;
            return result;
        }
    }
    result[@"skillCooldownWait"]=@YES;
    result[@"teamTurnReason"]=shield ? @"必要解除技冷卻中：本回合先發動隊長減傷與回血，下一回合重查技能" :
        @"必要解除技冷卻中：按已核對的敵傷上限繼續本回合，下一回合重查技能";
    result[@"message"]=PHOrbGoalsDescription(result[@"goals"]);
    return result;
}

NSDictionary *PHOrbPlanForUnmatchableTurn(NSDictionary *plan, const PHOrbSnapshot *state, unsigned colors) {
    PHOrbGoalSet goals={0};
    if (![plan[@"available"] boolValue] || !colors || (colors & ~PHOrbEligibleUnmatchableRecoveryColors(state)) ||
        !PHOrbReadGoals(plan[@"goals"],&goals)) return plan;
    NSMutableDictionary *result=[plan mutableCopy];
    if (!AssistMergeGoal(&goals,(PHOrbGoal){PHOrbGoalFour,(uint8_t)colors,1,0})) {
        result[@"teamTurnGoalLimit"]=@YES;
        result[@"available"]=@NO; result[@"message"]=@"不可消回復與必要目標超過 6 項，已停止"; return result;
    }
    result[@"goals"]=PHOrbGoalsJSON(&goals); result[@"unmatchableRecoveryActive"]=@YES;
    result[@"unmatchableRecoveryColors"]=@(colors);
    result[@"message"]=PHOrbGoalsDescription(result[@"goals"]);
    return result;
}
