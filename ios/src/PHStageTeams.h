#pragma once
#import "PHOrbProfiles.h"
#import "PHOrbRules.h"

// Recipes reviewed against GameWith 549596 and the pinned JP catalog.
// r2 fills the empty body latent sets with six one-slot skill-delay resists.
// Light r3 requires cleansing only the attack/recovery colours. Other blocked
// colours remain native board restrictions, without requiring an idle cleanse.
// Kept independent of the user's selected formation and saved profile library.
static inline NSDictionary *PHStageGuideTeam(BOOL breath) {
    const unsigned numbers[6]={12960,10436,12909,831,12930,12930};
    const unsigned levels[6]={120,99,120,110,120,120};
    const unsigned skills[6]={5,1,5,10,5,5};
    const unsigned awakenings[6]={9,8,9,9,9,9};
    const unsigned supers[6]={108,0,108,28,108,108};
    NSMutableArray *slots=[NSMutableArray array];
    for (unsigned i=0;i<6;++i) {
        NSDictionary *body=@{@"id":@(breath ? 4070 : numbers[i]),@"level":@(breath ? 110 : levels[i]),
            @"skill":@(breath ? 11 : skills[i]),@"awakenings":@(breath ? 4 : awakenings[i]),
            @"superAwakening":@(breath ? (i<3 ? 56 : 0) : supers[i]),@"plus":@[@99,@99,@99],
            @"latents":@[@11,@11,@11,@11,@11,@11]};
        [slots addObject:@{@"body":body,@"assist":@{@"id":@0,@"level":@0,@"skill":@0,@"awakenings":@0,
            @"superAwakening":@0,@"plus":@[@0,@0,@0],@"latents":@[]}}];
    }
    return @{@"schema":@1,@"title":breath ? @"Stage 前段｜帕蘭固定傷害" : @"Stage 後段｜四之宮光 L",@"slots":slots};
}
static inline NSDictionary *PHStageGuideRule(unsigned slot, unsigned monster, unsigned skill, NSDictionary *conditions) {
    NSMutableDictionary *r=[PHOrbDefaultSkillRule() mutableCopy];
    r[@"slot"]=@(slot); r[@"monster"]=@(monster); r[@"source"]=@"body"; r[@"skill"]=@(skill);
    [r addEntriesFromDictionary:conditions]; return r;
}
static inline NSDictionary *PHStageGuideProfile(BOOL breath) {
    NSMutableArray *rules=[NSMutableArray array];
    if (breath) {
        for (unsigned i=1;i<=6;++i) [rules addObject:PHStageGuideRule(i,4070,9533,@{@"group":@1})];
    } else {
        [rules addObject:PHStageGuideRule(2,10436,38610,@{@"enemy":@"damage_absorb",@"required":@YES,@"group":@2})];
        [rules addObject:PHStageGuideRule(2,10436,38610,@{@"enemy":@"attribute_absorb",@"required":@YES,@"group":@2})];
        [rules addObject:PHStageGuideRule(3,12909,56846,@{@"enemy":@"damage_void",@"required":@YES})];
        [rules addObject:PHStageGuideRule(3,12909,56846,@{@"obstacle":@"unmatchable",@"unmatchableColors":@40,@"required":@YES})];
        [rules addObject:PHStageGuideRule(1,12960,56814,@{@"status":@"awoken_bind",@"required":@YES,@"group":@3})];
        [rules addObject:PHStageGuideRule(3,12909,56846,@{@"status":@"awoken_bind",@"required":@YES,@"group":@3})];
        [rules addObject:PHStageGuideRule(1,12960,56814,@{})];
        for (unsigned i=5;i<=6;++i) [rules addObject:PHStageGuideRule(i,12930,56827,@{@"group":@1})];
    }
    NSDictionary *formation=PHStageGuideTeam(breath);
    NSMutableArray *team=[NSMutableArray array];
    for (NSDictionary *slot in formation[@"slots"]) [team addObject:slot[@"body"][@"id"]];
    NSDictionary *settings=PHOrbCanonicalSettings(@{@"quality":@"balanced",@"mode":breath ? @"combo" : @"manual",
        @"goals":breath ? @[] : @[@{@"kind":@"l",@"colors":@8,@"count":@1,@"length":@0}],@"rules":rules});
    if (!settings) return nil;
    return @{@"id":breath ? @"stage-gw549596-breath-r2" : @"stage-gw549596-light-r3",
        @"name":formation[@"title"],@"formation":formation,@"team":team,@"dungeon":@0,@"floor":@0,
        @"source":@"https://xn--0ck4aw2h.gamewith.jp/article/show/549596",@"settings":settings,
        @"opening":breath ? @[] : @[@{@"slot":@3,@"source":@"body",@"monster":@12909,@"assist":@0,
            @"skill":@56842,@"afterMonster":@0,@"requireReceipt":@YES}]};
}
