#import "PHOrbProfiles.h"
#import "PHOrbPlanning.h"
#import "PHOrbRules.h"
#import "PHFormationModel.h"
#import "PHOrbEight.h"
#import <CoreFoundation/CoreFoundation.h>
#include "PHDataTarget.h"
#include <math.h>

static BOOL PHOrbProfileIsBoolean(id value) {
    return [value isKindOfClass:NSNumber.class] && CFGetTypeID((__bridge CFTypeRef)value) == CFBooleanGetTypeID();
}
static BOOL Integer(id value, NSUInteger maximum) {
    if (![value isKindOfClass:NSNumber.class] || PHOrbProfileIsBoolean(value)) return NO;
    double n = [value doubleValue];
    return isfinite(n) && n >= 0 && n <= maximum && trunc(n) == n;
}
static BOOL Identifier(id value, BOOL empty) {
    if (![value isKindOfClass:NSString.class] || [value length] > 80 || (!empty && ![value length])) return NO;
    NSCharacterSet *allowed = [NSCharacterSet characterSetWithCharactersInString:
        @"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_"];
    return [value rangeOfCharacterFromSet:allowed.invertedSet].location == NSNotFound;
}
static BOOL Keys(NSDictionary *value, NSArray *keys) {
    return [[NSSet setWithArray:value.allKeys] isEqual:[NSSet setWithArray:keys]];
}
static BOOL KeysWithOptional(NSDictionary *value, NSArray *required, NSArray *optional) {
    if (![value isKindOfClass:NSDictionary.class]) return NO;
    NSSet *actual = [NSSet setWithArray:value.allKeys];
    NSMutableSet *allowed = [NSMutableSet setWithArray:required]; [allowed addObjectsFromArray:optional];
    return [[NSSet setWithArray:required] isSubsetOfSet:actual] && [actual isSubsetOfSet:allowed];
}

#include "PHOrbFixedPlan.inc"

NSDictionary *PHOrbDefaultProfiles(void) {
    return @{@"schema":@1, @"selected":@"", @"autoSelect":@NO, @"profiles":@[]};
}

NSDictionary *PHOrbCanonicalSettings(id settings) {
    if (![settings isKindOfClass:NSDictionary.class]) return nil;
    NSString *quality = settings[@"quality"], *mode = settings[@"mode"];
    PHOrbGoalSet goals = {0};
    NSArray *rules = settings[@"rules"] ?: @[];
    NSDictionary *recovery = settings[@"recovery"] ?: PHOrbDefaultRecovery();
    NSNumber *thornComboPriority = settings[@"thornComboPriority"] ?: @NO;
    NSNumber *allowThornFishing = settings[@"allowThornFishing"] ?: @NO;
    NSNumber *allowThornsWithHeartMatch = settings[@"allowThornsWithHeartMatch"] ?: @NO;
    NSNumber *allowPoisonWithHeartFour = settings[@"allowPoisonWithHeartFour"] ?: @NO;
    NSNumber *diagonal = settings[@"diagonal"] ?: @NO;
    NSNumber *allowCascadeShapes = settings[@"allowCascadeShapes"] ?: @NO;
    NSNumber *assistRecoveryL = settings[@"assistRecoveryL"] ?: @NO;
    NSNumber *ignoreComboAbsorb = settings[@"ignoreComboAbsorb"] ?: @NO;
    NSNumber *waitRequiredSkill = settings[@"waitRequiredSkill"] ?: @NO;
    NSNumber *minimumTotalCombo = settings[@"minimumTotalCombo"] ?: @0;
    if (![quality isKindOfClass:NSString.class] || ![@[@"fast", @"balanced", @"thorough"] containsObject:quality] ||
        ![mode isKindOfClass:NSString.class] || ![@[@"combo", @"manual", @"leaders"] containsObject:mode] ||
        !PHOrbReadGoals(settings[@"goals"], &goals) || ([mode isEqual:@"manual"] && !goals.count) ||
        !PHOrbSkillRulesValid(rules) || !PHOrbRecoveryValid(recovery) || !PHOrbProfileIsBoolean(thornComboPriority) ||
        !PHOrbProfileIsBoolean(allowThornsWithHeartMatch) || !PHOrbProfileIsBoolean(allowThornFishing) ||
        !PHOrbProfileIsBoolean(allowPoisonWithHeartFour) || !PHOrbProfileIsBoolean(diagonal) || !PHOrbProfileIsBoolean(allowCascadeShapes) ||
        !PHOrbProfileIsBoolean(assistRecoveryL) || !PHOrbProfileIsBoolean(ignoreComboAbsorb) ||
        !PHOrbProfileIsBoolean(waitRequiredSkill) || !Integer(minimumTotalCombo,100)) return nil;
    NSMutableArray *saved = [NSMutableArray array];
    for (NSDictionary *rule in rules) [saved addObject:PHOrbNormalizedSkillRule(rule)];
    return @{@"quality":quality, @"mode":mode, @"goals":PHOrbGoalsJSON(&goals), @"rules":[saved copy],
        @"recovery":[recovery copy], @"thornComboPriority":thornComboPriority,
        @"allowThornsWithHeartMatch":allowThornsWithHeartMatch, @"allowThornFishing":allowThornFishing,
        @"allowPoisonWithHeartFour":allowPoisonWithHeartFour, @"diagonal":diagonal, @"allowCascadeShapes":allowCascadeShapes, @"assistRecoveryL":assistRecoveryL,
        @"ignoreComboAbsorb":ignoreComboAbsorb, @"waitRequiredSkill":waitRequiredSkill, @"minimumTotalCombo":minimumTotalCombo};
}

NSDictionary *PHOrbProfileNamed(NSDictionary *library, NSString *identifier) {
    for (NSDictionary *record in library[@"profiles"]) if ([record[@"id"] isEqual:identifier]) return record;
    return nil;
}

BOOL PHOrbProfilesValid(id library) {
    if (![library isKindOfClass:NSDictionary.class] ||
        !KeysWithOptional(library, @[@"schema", @"selected", @"autoSelect", @"profiles"], @[@"eightAutoStart", @"onceFollowsTemplate", @"onceSmartPlanning", @"fourComboFallback", @"fourSkillRecovery", @"fourHPRecovery"]) ||
        (library[@"fourComboFallback"] && !PHOrbProfileIsBoolean(library[@"fourComboFallback"])) ||
        (library[@"fourSkillRecovery"] && !PHOrbProfileIsBoolean(library[@"fourSkillRecovery"])) ||
        (library[@"fourHPRecovery"] && !PHOrbProfileIsBoolean(library[@"fourHPRecovery"])) ||
        (library[@"onceFollowsTemplate"] && !PHOrbProfileIsBoolean(library[@"onceFollowsTemplate"])) ||
        (library[@"onceSmartPlanning"] && !PHOrbProfileIsBoolean(library[@"onceSmartPlanning"])) ||
        ([library[@"onceFollowsTemplate"] boolValue] && [library[@"onceSmartPlanning"] boolValue]) ||
        (library[@"eightAutoStart"] && !PHOrbProfileIsBoolean(library[@"eightAutoStart"])) ||
        !Integer(library[@"schema"], 1) || ![library[@"schema"] isEqual:@1] || !Identifier(library[@"selected"], YES) ||
        !PHOrbProfileIsBoolean(library[@"autoSelect"]) || ![library[@"profiles"] isKindOfClass:NSArray.class] ||
        [library[@"profiles"] count] > PHOrbMaxProfiles) return NO;
    NSMutableSet *ids = [NSMutableSet set];
    for (id record in library[@"profiles"]) {
        if (![record isKindOfClass:NSDictionary.class] ||
            !(Keys(record, @[@"id", @"name", @"team", @"dungeon", @"floor", @"settings"]) ||
              Keys(record, @[@"id", @"name", @"team", @"dungeon", @"floor", @"settings", @"activity"]) ||
              Keys(record, @[@"id", @"name", @"team", @"dungeon", @"floor", @"settings", @"fixedPlan", @"source"]) ||
              KeysWithOptional(record, @[@"id", @"name", @"team", @"dungeon", @"floor", @"settings", @"formation", @"opening", @"source"], @[@"formationID"])) ||
            !Identifier(record[@"id"], NO) || [ids containsObject:record[@"id"]] ||
            ![record[@"name"] isKindOfClass:NSString.class] || [record[@"name"] length] > 60 ||
            ![[record[@"name"] stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet] length] ||
            ![record[@"team"] isKindOfClass:NSArray.class] || [record[@"team"] count] != 6 ||
            !Integer(record[@"dungeon"], UINT16_MAX) || !Integer(record[@"floor"], UINT16_MAX) ||
            (![record[@"dungeon"] unsignedIntValue] && [record[@"floor"] unsignedIntValue]) ||
            !PHOrbCanonicalSettings(record[@"settings"]) ||
            !KeysWithOptional(record[@"settings"], @[@"quality", @"mode", @"goals", @"rules"],
                @[@"recovery", @"thornComboPriority", @"allowThornsWithHeartMatch", @"allowThornFishing", @"allowPoisonWithHeartFour", @"diagonal", @"allowCascadeShapes", @"assistRecoveryL", @"ignoreComboAbsorb", @"waitRequiredSkill", @"minimumTotalCombo"])) return NO;
        for (id number in record[@"team"]) {
            uint16_t catalogID = 0;
            if (!Integer(number, UINT16_MAX) || ([number unsignedIntValue] &&
                !PHBattleCatalogIDForNumber([number unsignedIntValue], &catalogID))) return NO;
        }
        if (record[@"fixedPlan"]) {
            if (!PHOrbFixedPlanValid(record[@"fixedPlan"]) || [record[@"settings"][@"rules"] count] ||
                [record[@"settings"][@"minimumTotalCombo"] unsignedIntValue] ||
                [record[@"settings"][@"ignoreComboAbsorb"] boolValue] || [record[@"settings"][@"waitRequiredSkill"] boolValue] ||
                ![record[@"source"] isKindOfClass:NSString.class] || [record[@"source"] length] > 2048) return NO;
            for (unsigned i = 0; i < 6; ++i)
                if (![record[@"team"][i] isEqual:record[@"fixedPlan"][@"members"][i][@"body"]]) return NO;
        }
        if (record[@"activity"]) {
            if (!PHOrbEightActivityValid(record[@"activity"]) || [record[@"settings"][@"rules"] count] ||
                [record[@"settings"][@"minimumTotalCombo"] unsignedIntValue] ||
                [record[@"settings"][@"assistRecoveryL"] boolValue] ||
                [record[@"settings"][@"ignoreComboAbsorb"] boolValue] || [record[@"settings"][@"waitRequiredSkill"] boolValue] ||
                [record[@"settings"][@"recovery"][@"hpAtMost"] unsignedIntValue]) return NO;
            for (unsigned i = 0; i < 6; ++i)
                if (![record[@"team"][i] isEqual:record[@"activity"][@"members"][i][@"number"]]) return NO;
        }
        if (record[@"formation"]) {
            if (!PHFormationReadTeam(record[@"formation"], NULL, NULL) ||
                (record[@"formationID"] && !Identifier(record[@"formationID"], NO)) ||
                !PHOrbOpeningValid(record[@"opening"], record[@"formation"]) ||
                ![record[@"source"] isKindOfClass:NSString.class] || [record[@"source"] length] > 2048) return NO;
            for (NSUInteger i = 0; i < 6; ++i)
                if (![record[@"team"][i] isEqual:record[@"formation"][@"slots"][i][@"body"][@"id"]]) return NO;
        }
        [ids addObject:record[@"id"]];
    }
    return ![library[@"selected"] length] || [ids containsObject:library[@"selected"]];
}

NSDictionary *PHOrbProfilesUpdatingSettings(NSDictionary *library, NSDictionary *settings) {
    NSDictionary *canonical = PHOrbCanonicalSettings(settings);
    if (!PHOrbProfilesValid(library) || !canonical) return nil;
    if (![library[@"selected"] length]) return library;
    NSMutableArray *profiles = [NSMutableArray array];
    for (NSDictionary *record in library[@"profiles"]) {
        NSMutableDictionary *updated = [record mutableCopy];
        if ([record[@"id"] isEqual:library[@"selected"]]) updated[@"settings"] = canonical;
        [profiles addObject:[updated copy]];
    }
    NSMutableDictionary *result = [library mutableCopy]; result[@"profiles"] = [profiles copy];
    return PHOrbProfilesValid(result) ? [result copy] : nil;
}

static BOOL Matches(NSDictionary *record, const PHOrbSnapshot *state) {
    if (record[@"activity"]) return NO; // Explicit 8P selection has its own fixed-variant match.
    if ([record[@"dungeon"] unsignedIntValue] && [record[@"dungeon"] unsignedIntValue] != state->identity.dungeon) return NO;
    if ([record[@"floor"] unsignedIntValue] && [record[@"floor"] unsignedIntValue] != state->identity.floor) return NO;
    if (record[@"fixedPlan"]) return PHOrbFixedPlanMatchesTeam(record[@"fixedPlan"],state);
    if (record[@"formation"]) return PHOrbProfileMatchesOpeningTeam(record, state, 0) ||
        PHOrbProfileManualOpeningProgress(record, state) > 0;
    for (NSUInteger i = 0; i < 6; ++i) {
        unsigned number = [record[@"team"][i] unsignedIntValue];
        if (number && (!state->automation.members[i].active || number != state->automation.members[i].number)) return NO;
    }
    return YES;
}

static BOOL OpeningValidWithReason(id opening, NSDictionary *formation, NSString **reason) {
    if (reason) *reason = @"開場 opening 必須是最多 24 步的陣列，且編隊資料須有效；未匯入";
    if (![opening isKindOfClass:NSArray.class] || [opening count] > 24 || !PHFormationReadTeam(formation, NULL, NULL)) return NO;
    if (reason) *reason = @"編隊 formation 含缺少或不支援的欄位；未匯入";
    if (!KeysWithOptional(formation, @[@"schema", @"title", @"slots"], @[@"badge"])) return NO;
    NSMutableArray *bodies = [NSMutableArray array], *assists = [NSMutableArray array];
    for (NSDictionary *slot in formation[@"slots"]) {
        if (reason) *reason = [NSString stringWithFormat:@"編隊第 %lu 格的本體、武裝欄位或角色編號無效；未匯入",
            (unsigned long)bodies.count + 1];
        if (!Keys(slot, @[@"body", @"assist"]) || ![slot[@"body"][@"id"] unsignedIntValue]) return NO;
        for (NSString *kind in @[@"body", @"assist"]) {
            NSDictionary *card = slot[kind]; uint16_t catalogID = 0;
            if (!Keys(card, @[@"id", @"level", @"skill", @"awakenings", @"plus", @"superAwakening", @"latents"]) ||
                ([card[@"id"] unsignedIntValue] && !PHBattleCatalogIDForNumber([card[@"id"] unsignedIntValue], &catalogID))) return NO;
        }
        [bodies addObject:slot[@"body"][@"id"]];
        [assists addObject:slot[@"assist"][@"id"]];
    }
    NSUInteger index = 0;
    for (id step in opening) {
        if (reason) *reason = [NSString stringWithFormat:@"開場第 %lu 步含缺少或不支援的欄位，或欄位型別／數值無效；未匯入",
            (unsigned long)index + 1];
        if (!KeysWithOptional(step, @[@"slot", @"source", @"monster", @"assist", @"skill", @"afterMonster"],
                @[@"consumeAssist", @"puzzleAfter", @"bindBodySkill", @"requireReceipt"]) ||
            !Integer(step[@"slot"], 6) || ![step[@"slot"] unsignedIntValue] ||
            ![step[@"source"] isKindOfClass:NSString.class] || ![@[@"body", @"assist"] containsObject:step[@"source"]] ||
            !Integer(step[@"monster"], UINT16_MAX) || !Integer(step[@"assist"], UINT16_MAX) ||
            !Integer(step[@"skill"], 0x1ffff) || !Integer(step[@"afterMonster"], UINT16_MAX) ||
            (step[@"bindBodySkill"] && !PHOrbProfileIsBoolean(step[@"bindBodySkill"])) ||
            (step[@"requireReceipt"] && !PHOrbProfileIsBoolean(step[@"requireReceipt"])) ||
            (step[@"consumeAssist"] && !PHOrbProfileIsBoolean(step[@"consumeAssist"])) ||
            (step[@"puzzleAfter"] && !PHOrbProfileIsBoolean(step[@"puzzleAfter"]))) return NO;
        const BOOL bindBody = [step[@"bindBodySkill"] boolValue];
        if (reason) *reason = [NSString stringWithFormat:bindBody ?
            @"開場第 %lu 步 bindBodySkill 只允許本體來源、skill 0、afterMonster 0，且不能消耗武裝；未匯入" :
            @"開場第 %lu 步必須提供非零技能 ID；若要讀取並綁定本體技能，須明確設定 bindBodySkill: true；未匯入",
            (unsigned long)index + 1];
        if (bindBody ? ([step[@"skill"] unsignedIntValue] || ![step[@"source"] isEqual:@"body"] ||
                [step[@"afterMonster"] unsignedIntValue] || [step[@"consumeAssist"] boolValue]) :
                ![step[@"skill"] unsignedIntValue]) return NO;
        NSUInteger slot = [step[@"slot"] unsignedIntegerValue] - 1;
        uint16_t catalogID = 0;
        if (reason) *reason = [NSString stringWithFormat:@"開場第 %lu 步的角色／武裝與前一步結果不符，或變身／消耗武裝／轉珠順序無效；未匯入",
            (unsigned long)index + 1];
        if (![step[@"monster"] isEqual:bodies[slot]] ||
            ![step[@"assist"] isEqual:assists[slot]] ||
            ([step[@"source"] isEqual:@"assist"] && ![step[@"assist"] unsignedIntValue]) ||
            ([step[@"afterMonster"] unsignedIntValue] && !PHBattleCatalogIDForNumber([step[@"afterMonster"] unsignedIntValue], &catalogID)) ||
            ([step[@"consumeAssist"] boolValue] && (![step[@"source"] isEqual:@"assist"] || [step[@"afterMonster"] unsignedIntValue])) ||
            ([step[@"puzzleAfter"] boolValue] && index + 1 != [opening count])) return NO;
        if ([step[@"afterMonster"] unsignedIntValue]) bodies[slot] = step[@"afterMonster"];
        if ([step[@"consumeAssist"] boolValue]) assists[slot] = @0;
        ++index;
    }
    if (reason) *reason = nil;
    return YES;
}

BOOL PHOrbOpeningValid(id opening, NSDictionary *formation) {
    return OpeningValidWithReason(opening, formation, NULL);
}

static uint8_t OpeningConsumedAssists(NSDictionary *profile, NSUInteger completed) {
    uint8_t mask = 0;
    for (NSUInteger i = 0; i < completed; ++i) {
        NSDictionary *step = profile[@"opening"][i];
        if ([step[@"consumeAssist"] boolValue]) mask |= 1u << ([step[@"slot"] unsignedIntegerValue] - 1);
    }
    return mask;
}

BOOL PHOrbProfileMatchesOpeningTeam(NSDictionary *profile, const PHOrbSnapshot *state, NSUInteger completed) {
    if (!state || !state->automation.valid || !profile[@"formation"] || completed > [profile[@"opening"] count]) return NO;
    NSMutableArray *bodies = [NSMutableArray array];
    for (NSDictionary *slot in profile[@"formation"][@"slots"]) [bodies addObject:slot[@"body"][@"id"]];
    for (NSUInteger i = 0; i < completed; ++i) {
        NSDictionary *step = profile[@"opening"][i];
        if ([step[@"afterMonster"] unsignedIntValue]) bodies[[step[@"slot"] unsignedIntegerValue] - 1] = step[@"afterMonster"];
    }
    const uint8_t consumed = OpeningConsumedAssists(profile, completed);
    for (NSUInteger i = 0; i < 6; ++i) {
        const PHOrbSkillMember *member = &state->automation.members[i];
        uint16_t assist = 0;
        unsigned number = [profile[@"formation"][@"slots"][i][@"assist"][@"id"] unsignedIntValue];
        if (number && !PHBattleCatalogIDForNumber(number, &assist)) return NO;
        if (!member->active || member->temporaryTurns || member->number != [bodies[i] unsignedIntValue]) return NO;
        if (consumed & (1u << i)) {
            // Native type 250 clears the protected assist state and active
            // assist, retaining its source ID. Missing equipment alone is
            // insufficient evidence that this exact weapon was consumed.
            if (member->assistCatalogID || member->assistState || member->sourceCatalogIDs[1] != assist) return NO;
        } else if (member->assistCatalogID != assist) {
            const PHOrbAssistRecoveryState *evidence = &state->assistRecovery;
            // Only fresh policy evidence distinguishes retained, temporarily
            // voided equipment from consumption or a changed source weapon.
            if (![profile[@"settings"][@"assistRecoveryL"] boolValue] || !evidence->valid || !evidence->turns ||
                (evidence->dungeonFlags & 8u) || !(evidence->retainedAssists & (1u << i)) ||
                member->assistCatalogID || member->sourceCatalogIDs[1] != assist || !PHBattleAssistIsRetained(member->assistState) ||
                evidence->sourceAssists[i] != assist || evidence->activeAssists[i] ||
                evidence->assistStates[i] != member->assistState || evidence->numbers[i] != member->number ||
                evidence->temporaryIDs[i] != member->temporaryID || evidence->temporaryTurns[i]) return NO;
        }
    }
    return YES;
}

BOOL PHOrbProfileNeedsOpeningReceipts(NSDictionary *profile) {
    for (NSDictionary *step in profile[@"opening"])
        if ([step[@"bindBodySkill"] boolValue] || [step[@"requireReceipt"] boolValue]) return YES;
    return NO;
}

NSUInteger PHOrbProfileManualOpeningProgress(NSDictionary *profile, const PHOrbSnapshot *state) {
    NSArray *opening = profile[@"opening"];
    if (!profile[@"formation"] || ![opening isKindOfClass:NSArray.class] || PHOrbProfileNeedsOpeningReceipts(profile)) return 0;
    for (NSUInteger k = 1; k <= opening.count; ++k)
        if ([opening[k - 1][@"afterMonster"] unsignedIntValue] && PHOrbProfileMatchesOpeningTeam(profile, state, k)) return k;
    return 0;
}

BOOL PHOrbProfileMatchesRunningTeam(NSDictionary *profile, const PHOrbSnapshot *state) {
    if (!state || !state->automation.valid) return NO;
    PHOrbSnapshot identity = *state;
    const uint8_t consumed = OpeningConsumedAssists(profile, [profile[@"opening"] count]);
    for (NSUInteger i = 0; i < 6; ++i) {
        PHOrbSkillMember *member = &identity.automation.members[i];
        if (!member->temporaryTurns) continue;
        if (!member->temporaryKnown || !member->temporaryID || !member->identityNumber) return NO;
        member->number = member->identityNumber; member->assistCatalogID = member->identityAssist;
        if (consumed & (1u << i)) {
            uint16_t source = 0;
            if (!PHBattleCatalogIDForNumber([profile[@"formation"][@"slots"][i][@"assist"][@"id"] unsignedIntValue], &source) ||
                member->identityAssist != source || member->assistState) return NO;
            member->assistCatalogID = 0;
        }
        member->temporaryTurns = 0;
    }
    return PHOrbProfileMatchesOpeningTeam(profile, &identity, [profile[@"opening"] count]);
}

NSDictionary *PHOrbProfileFromPlan(id plan, NSString **reason) {
    if (reason) *reason = @"整包設定必須是完整 team-plan JSON，且不得缺少或加入不支援的頂層欄位；未匯入";
    if (![plan isKindOfClass:NSDictionary.class] || !Keys(plan, @[@"format", @"schema", @"target", @"id", @"name", @"formation",
            @"opening", @"rotation", @"board", @"dungeon", @"floor", @"source"])) return nil;
    if (reason) *reason = @"整包格式 format 必須為 padcheaper-team-plan；未匯入";
    if (![plan[@"format"] isEqual:@"padcheaper-team-plan"]) return nil;
    if (reason) *reason = @"整包 schema 只支援整數 1；未匯入";
    if (!Integer(plan[@"schema"], 1) || ![plan[@"schema"] isEqual:@1]) return nil;
    if (reason) *reason = [NSString stringWithFormat:@"設定的遊戲版本 target 不受支援：%@；未匯入", plan[@"target"]];
    if (!PHDataTargetIsSupported(plan[@"target"])) return nil;
    if (reason) *reason = @"編隊 formation 格式或數值無效，須包含六格本體與武裝資料；未匯入";
    if (!PHFormationReadTeam(plan[@"formation"], NULL, NULL) ||
        !OpeningValidWithReason(plan[@"opening"], plan[@"formation"], reason)) return nil;
    if (reason) *reason = @"盤面 board 含缺少或不支援的欄位；未匯入";
    if (!KeysWithOptional(plan[@"board"], @[@"quality", @"mode", @"goals", @"recovery"],
            @[@"thornComboPriority", @"allowThornsWithHeartMatch", @"allowThornFishing", @"allowPoisonWithHeartFour", @"diagonal", @"allowCascadeShapes", @"assistRecoveryL", @"ignoreComboAbsorb", @"waitRequiredSkill", @"minimumTotalCombo"])) return nil;
    if (reason) *reason = @"盤面目標或循環技能 rotation 的條件／數值無效；未匯入";
    NSMutableDictionary *settings = [plan[@"board"] mutableCopy]; settings[@"rules"] = plan[@"rotation"];
    NSDictionary *canonical = PHOrbCanonicalSettings(settings);
    if (!canonical) return nil;
    NSMutableArray *team = [NSMutableArray array];
    for (NSDictionary *slot in plan[@"formation"][@"slots"]) [team addObject:slot[@"body"][@"id"]];
    NSDictionary *profile = @{@"id":plan[@"id"], @"name":plan[@"name"], @"team":team, @"dungeon":plan[@"dungeon"],
        @"floor":plan[@"floor"], @"settings":canonical, @"formation":plan[@"formation"], @"opening":plan[@"opening"], @"source":plan[@"source"]};
    if (reason) *reason = @"策略 ID、名稱、關卡、來源說明或隊伍資料無效；未匯入";
    if (!PHOrbProfilesValid(@{@"schema":@1, @"selected":@"", @"autoSelect":@NO, @"profiles":@[profile]})) return nil;
    NSData *data = [NSJSONSerialization dataWithJSONObject:profile options:0 error:NULL];
    if (reason) *reason = nil;
    return data ? [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL] : nil;
}

NSDictionary *PHOrbPlanFromProfile(NSDictionary *profile) {
    if (!profile[@"formation"] || !PHOrbProfilesValid(@{@"schema":@1, @"selected":@"", @"autoSelect":@NO, @"profiles":@[profile]})) return nil;
    NSMutableDictionary *board = [PHOrbCanonicalSettings(profile[@"settings"]) mutableCopy]; [board removeObjectForKey:@"rules"];
    return @{@"format":@"padcheaper-team-plan", @"schema":@1, @"target":@(PHTargetID),
        @"id":profile[@"id"], @"name":profile[@"name"], @"formation":profile[@"formation"], @"opening":profile[@"opening"],
        @"rotation":profile[@"settings"][@"rules"], @"board":board, @"dungeon":profile[@"dungeon"],
        @"floor":profile[@"floor"], @"source":profile[@"source"]};
}

NSDictionary *PHOrbProfilesImportingPlan(NSDictionary *library, id plan, NSString **reason) {
    NSDictionary *profile = PHOrbProfileFromPlan(plan, reason);
    if (!profile || !PHOrbProfilesValid(library)) return nil;
    if (PHOrbProfileNamed(library, profile[@"id"])) {
        if (reason) *reason = @"相同 ID 的策略已存在；請先刪除舊版或修改匯入 ID，避免覆蓋設定";
        return nil;
    }
    if ([library[@"profiles"] count] >= PHOrbMaxProfiles) { if (reason) *reason = @"策略庫已滿（64 份）"; return nil; }
    NSMutableArray *profiles = [library[@"profiles"] mutableCopy]; [profiles addObject:profile];
    NSMutableDictionary *result = [library mutableCopy];
    result[@"selected"] = profile[@"id"]; result[@"autoSelect"] = @NO; result[@"profiles"] = profiles;
    return [result copy];
}

NSDictionary *PHOrbProfileUpdatingFormation(NSDictionary *profile, NSDictionary *formation) {
    if (!profile[@"formation"] || !PHFormationReadTeam(formation, NULL, NULL) ||
        !PHOrbProfilesValid(@{@"schema":@1, @"selected":@"", @"autoSelect":@NO, @"profiles":@[profile]})) return nil;
    for (NSUInteger i = 0; i < 6; ++i) for (NSString *kind in @[@"body", @"assist"])
        if (![profile[@"formation"][@"slots"][i][kind][@"id"] isEqual:formation[@"slots"][i][kind][@"id"]]) return nil;
    if (!PHOrbOpeningValid(profile[@"opening"], formation)) return nil;
    NSMutableDictionary *updated = [profile mutableCopy]; updated[@"formation"] = formation;
    return [updated copy];
}

NSDictionary *PHOrbFormationsSelectingProfile(NSDictionary *formations, NSDictionary *profile) {
    if (!PHFormationReadLibrary(formations, NULL, NULL) || !PHOrbProfileUpdatingFormation(profile, profile[@"formation"])) return nil;
    NSMutableArray *teams = [formations[@"teams"] mutableCopy]; NSString *identifier = nil;
    if (profile[@"formationID"]) {
        for (NSDictionary *record in teams) if ([record[@"id"] isEqual:profile[@"formationID"]]) {
            if (!PHOrbProfileUpdatingFormation(profile, record[@"team"])) return nil;
            return @{@"schema":@1, @"selected":record[@"id"], @"teams":teams};
        }
        return nil; // A deleted/incompatible binding must never silently restore the imported snapshot.
    }
    NSUInteger compatible = 0;
    for (NSDictionary *record in teams) if (PHOrbProfileUpdatingFormation(profile, record[@"team"])) {
        if (++compatible > 1) return nil;
        if ([record[@"team"] isEqual:profile[@"formation"]]) identifier = record[@"id"];
    }
    if (compatible && !identifier) return nil;
    if (!identifier) {
        if (teams.count >= PHFormationLibraryCapacity) return nil;
        identifier = NSUUID.UUID.UUIDString.lowercaseString;
        [teams addObject:@{@"id":identifier, @"team":profile[@"formation"]}];
    }
    return @{@"schema":@1, @"selected":identifier, @"teams":teams};
}

NSData *PHOrbExportProfileData(NSDictionary *profile, NSString **reason) {
    if (reason) *reason = @"請先選擇一份有效策略";
    if (![profile isKindOfClass:NSDictionary.class] || !PHOrbProfilesValid(@{@"schema":@1, @"selected":@"",
            @"autoSelect":@NO, @"profiles":@[profile]})) return nil;
    NSMutableDictionary *canonical = [profile mutableCopy]; canonical[@"settings"] = PHOrbCanonicalSettings(profile[@"settings"]);
    NSDictionary *package = profile[@"formation"] ? PHOrbPlanFromProfile(canonical) :
        profile[@"fixedPlan"] ? PHOrbFixedPlanPackageFromProfile(canonical) :
        @{@"format":@"padcheaper-orb-profile", @"schema":@1, @"target":@(PHTargetID), @"profile":canonical};
    NSData *data = [NSJSONSerialization dataWithJSONObject:package options:NSJSONWritingPrettyPrinted | NSJSONWritingSortedKeys error:NULL];
    if (!data.length || data.length > 131072) { if (reason) *reason = @"分享檔案超過單份 128 KiB 上限"; return nil; }
    if (reason) *reason = nil;
    return data;
}

NSDictionary *PHOrbProfilesImportingData(NSDictionary *library, NSData *data, NSString **reason) {
    if (reason) *reason = @"JSON 格式、版本或內容無效；未更動隊伍與策略";
    if (!PHOrbProfilesValid(library) || ![data isKindOfClass:NSData.class] || !data.length || data.length > 131072) return nil;
    id package = [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL];
    if (![package isKindOfClass:NSDictionary.class]) return nil;
    if ([package[@"format"] isEqual:@"padcheaper-team-plan"]) return PHOrbProfilesImportingPlan(library,package,reason);
    if ([package[@"format"] isEqual:@"padcheaper-fixed-plan"]) {
        NSDictionary *profile = PHOrbFixedPlanFromPackage(package,reason);
        if (!profile) return nil;
        if (PHOrbProfileNamed(library,profile[@"id"])) { if (reason) *reason = @"相同 ID 的策略已存在；未覆蓋舊設定"; return nil; }
        if ([library[@"profiles"] count] >= PHOrbMaxProfiles) { if (reason) *reason = @"策略庫已滿（64 份）"; return nil; }
        NSMutableDictionary *result = [library mutableCopy];
        result[@"profiles"] = [library[@"profiles"] arrayByAddingObject:profile];
        result[@"selected"] = profile[@"id"]; result[@"autoSelect"] = @NO;
        return [result copy];
    }
    if (!Keys(package,@[@"format",@"schema",@"target",@"profile"]) ||
        ![package[@"format"] isEqual:@"padcheaper-orb-profile"] || !Integer(package[@"schema"],1) ||
        ![package[@"schema"] isEqual:@1] || !PHDataTargetIsSupported(package[@"target"]) ||
        ![package[@"profile"] isKindOfClass:NSDictionary.class]) return nil;
    NSDictionary *profile = package[@"profile"];
    if (profile[@"formation"] || profile[@"fixedPlan"] || !PHOrbProfilesValid(@{@"schema":@1, @"selected":@"", @"autoSelect":@NO, @"profiles":@[profile]})) return nil;
    if (PHOrbProfileNamed(library,profile[@"id"])) { if (reason) *reason = @"相同 ID 的策略已存在；未覆蓋舊設定"; return nil; }
    if ([library[@"profiles"] count] >= PHOrbMaxProfiles) { if (reason) *reason = @"策略庫已滿（64 份）"; return nil; }
    NSMutableDictionary *canonical = [profile mutableCopy]; canonical[@"settings"] = PHOrbCanonicalSettings(profile[@"settings"]);
    NSArray *profiles = [library[@"profiles"] arrayByAddingObject:[canonical copy]];
    if (reason) *reason = nil;
    NSMutableDictionary *result = [library mutableCopy];
    result[@"selected"] = profile[@"id"]; result[@"autoSelect"] = @NO; result[@"profiles"] = profiles;
    return [result copy];
}

NSString *PHOrbPlanDescription(NSDictionary *plan) {
    NSDictionary *profile = PHOrbProfileFromPlan(plan, NULL);
    if (!profile) return @"無效整包設定";
    NSMutableArray *lines = [NSMutableArray arrayWithObject:profile[@"name"]];
    for (NSUInteger i = 0; i < 6; ++i) {
        NSDictionary *slot = profile[@"formation"][@"slots"][i];
        [lines addObject:[NSString stringWithFormat:@"位置 %lu：#%@／武裝 #%@ · Lv.%@", (unsigned long)i + 1,
            slot[@"body"][@"id"], slot[@"assist"][@"id"], slot[@"body"][@"level"]]];
    }
    [lines addObject:@"\n開場（依序完成）："];
    NSUInteger index = 0;
    for (NSDictionary *step in profile[@"opening"]) [lines addObject:[NSString stringWithFormat:@"%lu. 位置 %@ %@技能 %@%@%@%@",
        (unsigned long)++index, step[@"slot"], [step[@"source"] isEqual:@"body"] ? @"本體" : @"武裝",
        [step[@"bindBodySkill"] boolValue] ? @"（核對角色後讀取並綁定）" : step[@"skill"],
        [step[@"afterMonster"] unsignedIntValue] ? [NSString stringWithFormat:@" → #%@", step[@"afterMonster"]] : @"",
        [step[@"consumeAssist"] boolValue] ? @" · 確認武裝消耗" : @"",
        [step[@"puzzleAfter"] boolValue] ? @" · 先轉此盤再接循環" : @""]];
    if (!index) [lines addObject:@"沒有開場步驟，開始後使用循環規則"];
    if (PHOrbProfileNeedsOpeningReceipts(profile))
        [lines addObject:@"須從首層未操作的隊伍開始；停止後只依本場已確認的開場紀錄接續，不推測手動進度"];
    [lines addObject:@"\n循環（依優先順序）："];
    for (NSDictionary *rule in profile[@"settings"][@"rules"]) [lines addObject:PHOrbSkillRuleDescription(rule)];
    [lines addObject:[NSString stringWithFormat:@"\n盤面目標：%@\n求路品質：%@", PHOrbGoalsDescription(profile[@"settings"][@"goals"]), profile[@"settings"][@"quality"]]];
    [lines addObject:[profile[@"settings"][@"diagonal"] boolValue] ?
        @"斜向轉珠：開啟；可走相鄰八方向，消除仍按橫直規則" : @"斜向轉珠：關閉；只走上下左右"];
    [lines addObject:[profile[@"settings"][@"allowCascadeShapes"] boolValue] ?
        @"盤內掉落形狀：開啟；單人普通盤依既有珠預測，不預測新天降；首消回復／加算及固定計畫維持原規則" :
        @"盤內掉落形狀：關閉；形狀目標只算首消"];
    [lines addObject:[profile[@"settings"][@"thornComboPriority"] boolValue] ?
        @"荊棘盤優先 Combo：開啟；仍需符合回復條件及整條路徑的 HP 預算" : @"荊棘盤優先 Combo：關閉；優先較少傷害"];
    [lines addObject:[profile[@"settings"][@"allowThornsWithHeartMatch"] boolValue] ?
        @"荊棘盤心三連即可：開啟；每個轉轉相位都需首消有效心珠組，且拖珠傷害低於目前 HP；回復量由使用者確認" :
        @"荊棘盤心三連即可：關閉；接觸荊棘仍要求首消心四連"];
    [lines addObject:[profile[@"settings"][@"allowThornFishing"] boolValue] ?
        @"荊棘盤允許取色：開啟；僅單人，仍需通過整條路徑 HP 與首消回復條件" :
        @"荊棘盤允許取色：關閉"];
    [lines addObject:[profile[@"settings"][@"allowPoisonWithHeartFour"] boolValue] ?
        @"心四連時允許消毒／猛毒：開啟；採用已確認的隊伍回復能力，優先目標與 Combo；邪魔可消，爆彈須首消全消" :
        @"心四連時允許消毒／猛毒：關閉；避免毒／猛毒消除，爆彈須首消全消"];
    [lines addObject:@"\n儲存並選用會同時選取隊伍與策略；入場套隊沿用既有開關。按「開始自動轉」才執行開場及循環。"];
    return [lines componentsJoinedByString:@"\n"];
}

static NSString *ProfileMismatchMessage(NSDictionary *record, const PHOrbSnapshot *state) {
    NSMutableArray<NSString *> *details = [NSMutableArray array];
    unsigned dungeon = [record[@"dungeon"] unsignedIntValue], floor = [record[@"floor"] unsignedIntValue];
    if (dungeon && dungeon != state->identity.dungeon)
        [details addObject:[NSString stringWithFormat:@"地下城目前 %u，策略要求 %u", (unsigned)state->identity.dungeon, dungeon]];
    if (floor && floor != state->identity.floor)
        [details addObject:[NSString stringWithFormat:@"子關卡目前 %u，策略要求 %u", (unsigned)state->identity.floor, floor]];
    // Full plans have opening/transform/assist matching of their own. Their
    // entry team is not necessarily the expected current form.
    BOOL ordinary = !record[@"activity"] && !record[@"fixedPlan"] && !record[@"formation"];
    if (ordinary) for (NSUInteger i = 0; i < 6; ++i) {
        unsigned expected = [record[@"team"][i] unsignedIntValue];
        if (!expected) continue;
        const PHOrbSkillMember *member = &state->automation.members[i];
        if (!member->active)
            [details addObject:[NSString stringWithFormat:@"位置 %lu 未讀到有效隊員，策略要求 #%u", (unsigned long)i + 1, expected]];
        else if (member->number != expected)
            [details addObject:[NSString stringWithFormat:@"位置 %lu 目前 #%u，策略要求 #%u", (unsigned long)i + 1,
                (unsigned)member->number, expected]];
    }
    NSString *context = details.count ? [NSString stringWithFormat:@"：%@", [details componentsJoinedByString:@"；"]] : @"";
    return [NSString stringWithFormat:@"策略「%@」與目前隊伍或關卡不符%@；請核對隊伍形態及策略的開場條件後再開始", record[@"name"], context];
}

NSDictionary *PHOrbResolveProfile(NSDictionary *library, const PHOrbSnapshot *state) {
    if (!PHOrbProfilesValid(library) || !state || !state->valid || !state->present || !state->automation.valid ||
        state->multiplayerDisabled || !PHBattleIsSinglePlayer(state->identity.entryMode, state->identity.multiplayer) ||
        state->identity.sourceMode != 0) return @{@"ok":@NO, @"message":@"無法核對策略所需的單人隊伍及關卡資料"};
    if (![library[@"autoSelect"] boolValue]) {
        NSDictionary *record = PHOrbProfileNamed(library, library[@"selected"]);
        if (!record) return @{@"ok":@YES, @"profile":@{}, @"message":@"通用設定"};
        if (!Matches(record, state)) return @{@"ok":@NO, @"message":ProfileMismatchMessage(record, state)};
        return @{@"ok":@YES, @"profile":record, @"message":record[@"name"]};
    }
    NSDictionary *best = nil; NSUInteger bestScore = 0, ties = 0;
    for (NSDictionary *record in library[@"profiles"]) if (Matches(record, state)) {
        NSUInteger score = [record[@"floor"] unsignedIntValue] ? 128 : [record[@"dungeon"] unsignedIntValue] ? 64 : 0;
        for (NSNumber *number in record[@"team"]) score += number.unsignedIntValue != 0;
        if (!best || score > bestScore) { best = record; bestScore = score; ties = 1; }
        else if (score == bestScore) ++ties;
    }
    if (!best) return @{@"ok":@NO, @"message":@"沒有符合目前隊伍與關卡的策略；請選擇策略或關閉開始時自動配對"};
    if (ties > 1) return @{@"ok":@NO, @"message":@"有多個同樣具體的策略符合目前隊伍與關卡；請改為手動選擇"};
    return @{@"ok":@YES, @"profile":best, @"message":best[@"name"]};
}
