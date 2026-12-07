// Common planning priorities. Every goal already in the plan is mandatory;
// healing is additional route quality, never a substitute for one of them.
NSDictionary *PHOrbPlanWithHealingPreference(NSDictionary *plan, const PHOrbSnapshot *state, BOOL enabled) {
    NSMutableDictionary *result=[plan mutableCopy];
    result[@"goalPriorityOrder"] = [plan[@"teamTurnRecovery"] boolValue] ?
        @[@"release-hazards",@"all-required-goals",@"avoid-extra-damage",@"hp-recovery",@"attack-quality",@"short-recovery-route",@"combo"] :
        @[@"release-hazards",@"all-required-goals",@"avoid-extra-damage",@"hp-recovery",@"attack-quality",@"combo-and-route"];
    result[@"healingPreferenceActive"]=@NO;
    result[@"healingSurvivalAuthorized"]=@NO;
    result[@"healingEstimateScope"]=@"first-wave-baseline-no-bonus-combo-or-enhancement-or-badge-no-skyfall";
    if (state && state->multiplayer.kind==PHOrbMultiplayerFour) {
        // Strict once never captures/ranks the member roster. Smart output
        // remains optional: later Combo/board validation can disable it.
        result[@"goalPriorityOrder"]=[plan[@"teamTurnActive"] boolValue] ?
            @[@"release-hazards",@"all-required-goals",@"avoid-extra-damage",@"optional-attack-quality",@"combo-and-route"] :
            @[@"release-hazards",@"all-required-goals",@"avoid-extra-damage",@"combo-and-route"];
        result[@"healingEstimateReason"]=@"four-player-no-solo-healing";
        if ([plan[@"teamTurnTier"] isEqual:@"four-combo"])
            result[@"goalPriorityOrder"]=@[@"release-hazards",@"all-required-goals",@"avoid-extra-damage",@"first-wave-combo",@"optional-attack-quality",@"route"];
        return result;
    }
    if (!enabled || ![plan[@"available"] boolValue] || !state || !state->automation.valid ||
        !PHOrbSmartPlanningMode(state)) return result;
    const PHOrbAutomationState *player=&state->automation;
    if (!player->hpKnown || !player->hp || !player->maximumHP || player->hp>player->maximumHP) {
        result[@"healingEstimateReason"]=@"unknown-hp"; return result;
    }
    if (player->hp==player->maximumHP) { result[@"healingEstimateReason"]=@"full-hp"; return result; }
    if (!state->assistRecovery.valid || !state->assistRecovery.healing.known || !state->assistRecovery.healing.signature) {
        result[@"healingEstimateReason"]=@"unsupported-or-unreadable-recovery-effects"; return result;
    }
    for (unsigned i=0;i<(unsigned)state->board.width*state->board.height;++i) {
        float value=0; memcpy(&value,&state->board.enhancement[i],4);
        if (value<0) { result[@"healingEstimateReason"]=@"weakened-orb"; return result; }
    }
    if (state->board.unmatchableColors&32u) { result[@"healingEstimateReason"]=@"hearts-unmatchable"; return result; }
    const PHOrbHealingState *h=&state->assistRecovery.healing;
    PHOrbHealingObjective objective={h->normal,h->four,player->maximumHP-player->hp};
    if (!PHOrbHealingValid(objective)) { result[@"healingEstimateReason"]=@"invalid-recovery-estimate"; return result; }
    result[@"healingPreferenceActive"]=@YES; result[@"healingEstimateReason"]=@"available";
    result[@"healingTarget"]=@(objective.target);
    result[@"healingNormalRCV"]=@(h->normal); result[@"healingFourRCV"]=@(h->four);
    result[@"healingPreferenceMessage"]=@"先滿足隊長、機制及指定目標，再優先補足目前缺少的 HP；回血為估值，不代表能承受下一擊。";
    return result;
}
