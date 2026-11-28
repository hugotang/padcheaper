// Current enemy state is action evidence, independent of optional diagnostics.
- (BOOL)captureEnemyCombo:(PHOrbSnapshot *)state {
    state->enemyCombo = {};
    NSString *reason = nil; unsigned minimum = 0;
    const bool totalOnly = _minimumTotalCombo && (!_auto.active() || _ignoreComboAbsorb) &&
        !_activeProfile[@"fixedPlan"] && !_activeProfile[@"activity"] &&
        state->multiplayer.kind == PHOrbMultiplayerNone && state->identity.sourceMode == 0 &&
        PHBattleIsSinglePlayer(state->identity.entryMode,state->identity.multiplayer);
    if (![_engine respondsToSelector:@selector(readEnemyCombo:frame:reason:)] ||
        ![_engine readEnemyCombo:state frame:_frame reason:&reason] ||
        !state->enemyCombo.valid || (!totalOnly && !PHOrbEnemyComboRequirement(&state->enemyCombo, &minimum))) {
        if (!reason && state->enemyCombo.valid && state->enemyCombo.enemyCount <= 8) {
            for (unsigned slot = 0; slot < state->enemyCombo.enemyCount; ++slot) {
                if ((state->enemyCombo.aliveMask & (1u << slot)) && int16_t(state->enemyCombo.upperTurns[slot]) > 0)
                    reason = @"敵人有「Combo 以上吸收」；尚未能限制天降及加算後的最高 Combo，已停止";
            }
        }
        [self queueStop:reason ?: @"敵人對策：Combo 吸收及減 Combo 資料未確認，已停止"]; return NO;
    }
    _enemyComboCheckedAt = _now;
    return YES;
}
- (BOOL)validateEnemyCombo:(PHOrbSnapshot *)state {
    if (!_preview.enemyCombo.valid) return YES;
    if (![self captureEnemyCombo:state]) return NO;
    if (!PHOrbSameEnemyCombo(&_preview.enemyCombo, &state->enemyCombo)) {
        [self queueStop:@"Combo 吸收、解吸收或加減 Combo 來源已改變，請重新開始"]; return NO;
    }
    return YES;
}
