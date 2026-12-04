// Current enemy state is action evidence, independent of optional diagnostics.
- (BOOL)captureEnemyCombo:(PHOrbSnapshot *)state {
    return [self captureEnemyCombo:state avoidingAttributeColors:0];
}
- (BOOL)captureEnemyCombo:(PHOrbSnapshot *)state avoidingAttributeColors:(uint8_t)colors {
    state->enemyCombo = {};
    NSString *reason = nil; unsigned minimum = 0;
    const bool hasTotalTarget = _minimumTotalCombo || [_goalPlan[@"teamTurnLeaderMinimumCombo"] unsignedIntegerValue];
    const bool totalOnly = !colors && hasTotalTarget && (!_auto.active() || _ignoreComboAbsorb) &&
        (_smartOnceActive || (!_activeProfile[@"fixedPlan"] && !_activeProfile[@"activity"])) &&
        state->multiplayer.kind == PHOrbMultiplayerNone && state->identity.sourceMode == 0 &&
        PHBattleIsSinglePlayer(state->identity.entryMode,state->identity.multiplayer);
    if (colors && (!PHOrbSameTurn(&_stageAbsorbRefusal,state) ||
        !PHOrbSameSkillState(&_stageAbsorbRefusal.automation,&state->automation) ||
        state->automation.attributeAbsorbColors != colors)) {
        [self queueStop:[self stageAbsorbFailure:@"解吸收技能的充能、隊員來源、回合或吸收顏色已改變，取消避色路徑"]]; return NO;
    }
    const BOOL read = colors ? (_stageLightQuick && _auto.active() && !_auto.eight() &&
        PHOrbStageAttributeAvoidanceAllowed(state,colors) &&
        [_engine respondsToSelector:@selector(readEnemyCombo:avoidingAttributeColors:frame:reason:)] &&
        [_engine readEnemyCombo:state avoidingAttributeColors:colors frame:_frame reason:&reason]) :
        ([_engine respondsToSelector:@selector(readEnemyCombo:frame:reason:)] && [_engine readEnemyCombo:state frame:_frame reason:&reason]);
    if (!read || state->enemyCombo.avoidAttributeColors != colors ||
        (colors && (!state->enemyCombo.bonus.valid || !(state->enemyCombo.bonus.attackColors & 8u))) ||
        !state->enemyCombo.valid || (!totalOnly && !PHOrbEnemyComboRequirement(&state->enemyCombo, &minimum))) {
        if (!reason && state->enemyCombo.valid && state->enemyCombo.enemyCount <= 8) {
            for (unsigned slot = 0; slot < state->enemyCombo.enemyCount; ++slot) {
                if ((state->enemyCombo.aliveMask & (1u << slot)) && int16_t(state->enemyCombo.upperTurns[slot]) > 0)
                    reason = @"敵人有「Combo 以上吸收」；尚未能限制天降及加算後的最高 Combo，已停止";
            }
        }
        NSString *detail = reason ?: (colors ? @"無天降、可攻擊的光屬隊員或避色條件未確認" : @"敵人對策：Combo 吸收及減 Combo 資料未確認，已停止");
        [self queueStop:colors ? [self stageAbsorbFailure:detail] : detail]; return NO;
    }
    _enemyComboCheckedAt = _now;
    return YES;
}
- (BOOL)validateEnemyCombo:(PHOrbSnapshot *)state {
    if (!_preview.enemyCombo.valid) return YES;
    if (![self captureEnemyCombo:state avoidingAttributeColors:_preview.enemyCombo.avoidAttributeColors]) return NO;
    if (!PHOrbSameEnemyCombo(&_preview.enemyCombo, &state->enemyCombo)) {
        [self queueStop:_preview.enemyCombo.avoidAttributeColors ? [self stageAbsorbFailure:@"敵方吸收、攻擊屬性或加減 Combo 來源已改變，請重新開始"] :
            @"Combo 吸收、解吸收或加減 Combo 來源已改變，請重新開始"]; return NO;
    }
    return YES;
}
