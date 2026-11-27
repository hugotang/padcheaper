static void RegionRuleTests(void) {
    NSMutableDictionary *rule = [PHOrbDefaultSkillRule() mutableCopy];
    [rule addEntriesFromDictionary:@{@"color":@5,@"atLeast":@1,@"boardSize":@"6x5",@"excludeLeftColumn":@YES}];
    PHOrbSnapshot state = {0}; state.settled = true; state.board.width = 6; state.board.height = 5;
    state.automation.valid = state.automation.boardKnown = true;
    state.automation.members[0].active = true;
    for (unsigned y = 0; y < 5; ++y) state.board.types[y*6] = 5;
    Check(PHOrbTriggerSkillRule(rule,&state,1,NULL) == PHOrbRuleNo,
        "hearts only in Jinshi's replacement column must skip the optional skill");
    state.board.types[7] = 5;
    Check(PHOrbTriggerSkillRule(rule,&state,1,NULL) == PHOrbRuleYes,
        "a retained heart outside the replacement column enables the skill");
    state.board.spinnerMask = UINT64_C(1)<<7; state.board.spinnerColors = 33;
    Check(PHOrbTriggerSkillRule(rule,&state,1,NULL) == PHOrbRuleNo,
        "one sampled heart hue cannot authorize Jinshi's conversion");
    state.board.spinnerMask = 0; state.board.width = 7; state.board.height = 6;
    Check(PHOrbTriggerSkillRule(rule,&state,1,NULL) == PHOrbRuleNo,
        "the source board's retained cells cannot prove a post-resize heart");
    state.automation.boardKnown = false;
    Check(PHOrbTriggerSkillRule(rule,&state,1,NULL) == PHOrbRuleUnknown,
        "missing board evidence is not a known absent heart");
    for (NSDictionary *change in @[@{@"excludeLeftColumn":@1},@{@"excludeLeftColumn":@"true"},
        @{@"boardSize":@"6x6"},@{@"boardSize":@6},@{@"color":@-1,@"atLeast":@0}]) {
        NSMutableDictionary *bad = [rule mutableCopy]; [bad addEntriesFromDictionary:change];
        Check(!PHOrbSkillRulesValid(@[bad]),"region constraints require a valid size, Boolean and color predicate");
    }
    NSMutableDictionary *legacy = [PHOrbDefaultSkillRule() mutableCopy];
    [legacy removeObjectsForKeys:@[@"boardSize",@"excludeLeftColumn"]];
    Check(PHOrbSkillRulesValid(@[legacy]) && [PHOrbNormalizedSkillRule(legacy) isEqual:PHOrbDefaultSkillRule()],
        "older rules acquire no board-size or excluded-column restriction");
    Check([PHOrbSkillRuleDescription(rule) containsString:@"不計最左直行"],
        "imported region conditions are visible in the rule description");
}
