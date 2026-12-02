// Included by PHOrbPlanning.m. Adds a current enemy countermeasure after
// skills, before assist-L candidate expansion; never changes saved goals.
static NSDictionary *ComboBonusEvidence(const PHOrbComboBonusState *bonus, const PHOrbGoalSet *goals,
    unsigned width, unsigned height, const unsigned credits[PHOrbMaxComboEffects]) {
    NSMutableArray *effects = [NSMutableArray array];
    NSArray *kinds = @[@"link",@"colors",@"groups",@"heart-cross",@"l",@"awakenings",@"columns",@"awakening",@"all-links"];
    if (bonus->valid && bonus->count <= PHOrbMaxComboEffects) for (unsigned i = 0; i < bonus->count; ++i) {
        const PHOrbComboEffect *effect = &bonus->effects[i];
        NSMutableArray *colors = [NSMutableArray array];
        if (effect->kind == PHOrbComboGroups)
            for (unsigned k = 0; k < 5; ++k) [colors addObject:@((int8_t)effect->colors[k])];
        NSString *reason = credits[i] ? @"credited" : !effect->combos ? @"no-native-bonus" :
            !effect->condition ? @"no-native-condition" : @"not-proven-by-base-goals";
        PHOrbComboBonusState single = *bonus; single.count = 1; single.effects[0] = *effect;
        if (!credits[i] && (effect->combos > 20 || effect->source > 2 ||
            PHOrbGuaranteedComboBonuses(&single,goals,width,height,NULL))) reason = @"invalid-or-overflow";
        [effects addObject:@{@"source":@(effect->source), @"kind":effect->kind < kinds.count ? kinds[effect->kind] : @"unknown",
            @"condition":@(effect->condition), @"minimum":@(effect->minimum), @"colors":colors,
            @"nativeCombos":@(effect->combos), @"creditedCombos":@(credits[i]), @"reason":reason}];
    }
    NSMutableArray *providers = [NSMutableArray array];
    const unsigned awakenings[] = {27,48,60,78,126};
    if (bonus->valid) for (unsigned i = 0; i < 5; ++i)
        [providers addObject:@{@"awakening":@(awakenings[i]), @"colors":@(bonus->awakeningColors[i])}];
    if (bonus->valid) for (unsigned i = 0; i < 3; ++i)
        [providers addObject:@{@"awakening":@(79+i), @"colors":@(bonus->rainbowOwnerColors[i])}];
    return @{@"known":@(bonus->valid), @"scope":@"effective-battle-descriptors",
        @"effects":effects, @"awakeningProviders":providers,
        @"attackColors":bonus->valid ? @(bonus->attackColors) : (id)NSNull.null,
        @"columnColors":bonus->valid ? @(bonus->columnColors) : (id)NSNull.null,
        @"colorComboColors":bonus->valid ? @(bonus->colorComboColors) : (id)NSNull.null,
        @"pairedAwakenings":bonus->valid ? @(bonus->pairedAwakenings) : (id)NSNull.null};
}
NSDictionary *PHOrbPlanWithEnemyCombo(NSDictionary *plan, const PHOrbSnapshot *state, BOOL automatic) {
    NSMutableDictionary *result = [plan mutableCopy];
    result[@"enemyComboIgnored"] = @NO;
    result[@"enemyComboActive"] = @NO; result[@"enemyComboRequired"] = @0; result[@"enemyComboFirstWave"] = @NO;
    result[@"enemyCounterMessage"] = @""; result[@"enemyCounterBlocker"] = @"";
    result[@"enemyComboBonus"] = @0; result[@"enemyComboBonusSources"] = @[@0,@0,@0,@0];
    result[@"enemyComboBeforeBonus"] = @0; result[@"enemyComboBonusFirstWave"] = @NO; result[@"enemyComboBonusKnown"] = @NO;
    result[@"enemyComboBonusEvidence"] = @{};
    if (!automatic || ![plan[@"available"] boolValue]) return [result copy];
    PHOrbGoalSet goals = {0}; unsigned minimum = 0;
    NSString *blocker = nil, *message = nil;
    result[@"enemyCounterBaseGoals"] = plan[@"goals"] ?: @[];
    if (!state || !PHOrbCanPreview(state) || !state->automation.valid || state->automation.busy ||
        !state->automation.enemiesKnown || state->multiplayer.kind != PHOrbMultiplayerNone ||
        state->identity.sourceMode != 0 || !PHBattleIsSinglePlayer(state->identity.entryMode, state->identity.multiplayer) ||
        !PHOrbEnemyComboRequirement(&state->enemyCombo, &minimum) || !PHOrbReadGoals(plan[@"goals"], &goals)) {
        blocker = @"state-unavailable"; message = @"敵人對策：Combo 吸收或解吸收狀態未確認，已停止";
        if (state && state->enemyCombo.valid && state->enemyCombo.enemyCount <= 8)
            for (unsigned i = 0; i < state->enemyCombo.enemyCount; ++i)
                if ((state->enemyCombo.aliveMask & (1u << i)) && (int16_t)state->enemyCombo.upperTurns[i] > 0) {
                    blocker = @"upper-combo-unsupported";
                    message = @"敵人有「Combo 以上吸收」；目前無法核對加算與天降後的 Combo 上限，已停止";
                    break;
                }
    } else if (!minimum) {
        result[@"enemyCounterMessage"] = @"目前沒有需要突破的 Combo 吸收，保留原目標";
        return [result copy];
    } else {
        const unsigned beforeBonus = minimum;
        unsigned sources[3] = {0}, credits[PHOrbMaxComboEffects] = {0};
        const unsigned leaderBadge = PHOrbGuaranteedComboBonusProof(&state->enemyCombo.bonus,&goals,
            state->board.width,state->board.height,sources,credits);
        result[@"enemyComboBonusEvidence"] = ComboBonusEvidence(&state->enemyCombo.bonus,&goals,
            state->board.width,state->board.height,credits);
        const unsigned active = (int16_t)(uint16_t)(state->enemyCombo.adjustmentTurns << 6) > 0 &&
            state->enemyCombo.adjustment > 0 ? (unsigned)state->enemyCombo.adjustment : 0;
        const unsigned bonus = leaderBadge + active;
        minimum = minimum > bonus ? minimum - bonus : 1;
        result[@"enemyComboBeforeBonus"] = @(beforeBonus);
        result[@"enemyComboBonus"] = @(bonus);
        result[@"enemyComboBonusSources"] = @[@(sources[0]),@(sources[1]),@(sources[2]),@(active)];
        result[@"enemyComboBonusFirstWave"] = @(leaderBadge > 0);
        result[@"enemyComboBonusKnown"] = @(state->enemyCombo.bonus.valid);
        result[@"enemyComboActive"] = @YES; result[@"enemyComboRequired"] = @(minimum); result[@"enemyComboFirstWave"] = @YES;
        if (minimum > 14) {
            blocker = @"combo-limit";
            message = [NSString stringWithFormat:@"敵人 Combo 吸收對策已扣除可確認的 %u 加 Combo，仍要求首消至少 %u Combo，超出目前支援的 14 Combo；請先使用對應技能或手動處理", bonus, minimum];
        } else {
            unsigned index = goals.count;
            for (unsigned i = 0; i < goals.count; ++i) if (goals.items[i].kind == PHOrbGoalCombo) { index = i; break; }
            if (index == PHOrbMaxGoals) {
                blocker = @"goal-limit"; message = @"敵人 Combo 對策與原目標超過 6 項，未撤下原條件；請調整策略或先解吸收";
            } else {
                if (index == goals.count) goals.items[goals.count++] = (PHOrbGoal){PHOrbGoalCombo, 0, (uint8_t)minimum, 0};
                else goals.items[index].count = (uint8_t)MAX(minimum, goals.items[index].count);
                result[@"goals"] = PHOrbGoalsJSON(&goals);
                result[@"message"] = PHOrbGoalsDescription(result[@"goals"]);
                result[@"enemyCounterMessage"] = [NSString stringWithFormat:
                    @"敵人 Combo 吸收對策：首消至少 %u Combo；已預留減 Combo，計入隊長 +%u／助人 +%u／徽章 +%u／技能 +%u。加算條件須首消達成；未計天降或未確認效果。",
                    minimum,sources[0],sources[1],sources[2],active];
            }
        }
    }
    if (blocker) {
        result[@"available"] = @NO; result[@"message"] = message;
        result[@"enemyCounterMessage"] = message; result[@"enemyCounterBlocker"] = blocker;
    }
    return [result copy];
}
NSDictionary *PHOrbPlanIgnoringEnemyCombo(NSDictionary *plan) {
    NSMutableDictionary *result = [PHOrbPlanWithEnemyCombo(plan, NULL, NO) mutableCopy];
    result[@"enemyComboIgnored"] = @YES;
    result[@"enemyCounterBaseGoals"] = plan[@"goals"] ?: @[];
    result[@"enemyCounterMessage"] = @"已開啟「無視 Combo 吸收」：保留原目標，不追加敵人 Combo 條件；傷害仍可能被吸收。";
    return [result copy];
}

NSDictionary *PHOrbPlanWithTotalCombo(NSDictionary *plan, const PHOrbSnapshot *state, NSUInteger minimum) {
    if (!minimum || ![plan[@"available"] boolValue]) return plan;
    NSMutableDictionary *result = [plan mutableCopy];
    PHOrbGoalSet goals = {0};
    NSString *blocker = nil, *message = nil;
    result[@"totalComboTarget"] = @(minimum);
    if (minimum > 100 || !state || !PHOrbCanPreview(state) || !state->automation.valid || state->automation.busy ||
        state->multiplayer.kind != PHOrbMultiplayerNone || state->identity.sourceMode != 0 ||
        !PHBattleIsSinglePlayer(state->identity.entryMode,state->identity.multiplayer) ||
        !state->automation.enemiesKnown || !state->enemyCombo.valid || !state->enemyCombo.bonus.valid ||
        !PHOrbReadGoals(plan[@"goals"],&goals)) {
        blocker = @"total-combo-state-unavailable";
        message = @"總 Combo 目標：目前隊長、徽章或加減 Combo 資料未確認，未開始轉珠";
    } else {
        const PHOrbEnemyComboState *combo = &state->enemyCombo;
        unsigned sources[3] = {0}, credits[PHOrbMaxComboEffects] = {0};
        const unsigned proven = PHOrbGuaranteedComboBonusProof(&combo->bonus,&goals,
            state->board.width,state->board.height,sources,credits);
        const BOOL adjustmentActive = (int16_t)(uint16_t)(combo->adjustmentTurns << 6) > 0;
        const unsigned active = adjustmentActive && combo->adjustment > 0 ? (unsigned)combo->adjustment : 0;
        const unsigned debit = (adjustmentActive && combo->adjustment < 0 ? (unsigned)-(int)combo->adjustment : 0) +
            ((int16_t)(uint16_t)(combo->subtractTurns << 6) > 0 ? combo->subtract : 0);
        const unsigned before = (unsigned)minimum + debit, bonus = proven + active;
        const unsigned needed = before > bonus ? before - bonus : 1;
        result[@"totalComboRequired"] = @(needed); result[@"totalComboDebit"] = @(debit);
        result[@"totalComboBonusSources"] = @[@(sources[0]),@(sources[1]),@(sources[2]),@(active)];
        result[@"totalComboBonusEvidence"] = ComboBonusEvidence(&combo->bonus,&goals,state->board.width,state->board.height,credits);
        unsigned index = goals.count;
        for (unsigned i = 0; i < goals.count; ++i) if (goals.items[i].kind == PHOrbGoalCombo) { index = i; break; }
        if (needed > 14) {
            blocker = @"total-combo-limit";
            message = [NSString stringWithFormat:@"總 %@ Combo 扣除已確認加算及預留減算後，仍需首消 %u Combo，超過目前支援上限",@(minimum),needed];
        } else if (index == PHOrbMaxGoals) {
            blocker = @"total-combo-goal-limit"; message = @"總 Combo 與原目標超過 6 項，請調整目標";
        } else {
            if (index == goals.count) goals.items[goals.count++] = (PHOrbGoal){PHOrbGoalCombo,0,(uint8_t)needed,0};
            else goals.items[index].count = (uint8_t)MAX(needed,goals.items[index].count);
            result[@"totalComboRequired"] = @(goals.items[index].count);
            result[@"goals"] = PHOrbGoalsJSON(&goals);
            result[@"enemyComboFirstWave"] = @YES;
            result[@"enemyComboBonusFirstWave"] = @([plan[@"enemyComboBonusFirstWave"] boolValue] || proven > 0);
            result[@"message"] = PHOrbGoalsDescription(result[@"goals"]);
            message = [NSString stringWithFormat:@"總 %@ Combo：首消至少 %u；隊長 +%u／助人 +%u／徽章 +%u／技能 +%u，預留減算 %u。加算條件須首消達成。",
                @(minimum),goals.items[index].count,sources[0],sources[1],sources[2],active,debit];
        }
    }
    result[@"totalComboMessage"] = message ?: @"";
    if (blocker) { result[@"available"] = @NO; result[@"message"] = message; result[@"totalComboBlocker"] = blocker; }
    return [result copy];
}
