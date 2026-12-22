#import "PHOrbProfiles.h"
#import "PHOrbRules.h"
#import "PHOrbPlanning.h"
#import "PHFormationModel.h"
#include "PHTargetGenerated.h"
#include <stdio.h>

static unsigned failures;
static void Check(BOOL ok, const char *message) { if (!ok) { fprintf(stderr,"FAIL: %s\n",message); ++failures; } }
static NSDictionary *Settings(void) { return @{@"quality":@"fast", @"mode":@"combo", @"goals":@[], @"rules":@[PHOrbDefaultSkillRule()]}; }
static NSMutableDictionary *Profile(NSString *identifier) {
    return [@{@"id":identifier, @"name":identifier, @"team":@[@0,@0,@0,@0,@0,@0],
        @"dungeon":@0, @"floor":@0, @"settings":Settings()} mutableCopy];
}
static NSDictionary *Library(NSArray *profiles, NSString *selected, BOOL automatic) {
    return @{@"schema":@1, @"profiles":profiles, @"selected":selected, @"autoSelect":@(automatic)};
}
#include "orb_plan_tests.inc"
#include "orb_eight_profiles_tests.inc"
static void SharingTests(void) {
    NSString *reason = nil;
    Check([PHOrbCanonicalSettings(Settings())[@"allowCascadeShapes"] isEqual:@NO],"old profiles default cascade shapes off");
    NSMutableDictionary *cascadeProfile = Profile(@"cascade-shapes");
    NSMutableDictionary *cascadeSettings = [Settings() mutableCopy]; cascadeSettings[@"allowCascadeShapes"] = @YES;
    cascadeProfile[@"settings"] = cascadeSettings;
    NSData *cascadeData = PHOrbExportProfileData(cascadeProfile,&reason);
    NSDictionary *cascadeLibrary = PHOrbProfilesImportingData(PHOrbDefaultProfiles(),cascadeData,&reason);
    Check(cascadeLibrary && [cascadeLibrary[@"profiles"][0][@"settings"][@"allowCascadeShapes"] isEqual:@YES],
        "cascade shape preference survives profile export and import");
    cascadeSettings[@"allowCascadeShapes"] = @1;
    Check(!PHOrbCanonicalSettings(cascadeSettings),"numeric cascade shape preference is rejected");
    NSMutableDictionary *cascadePlan = [ReadPlanFixture() mutableCopy];
    NSMutableDictionary *cascadeBoard = [cascadePlan[@"board"] mutableCopy];
    cascadeBoard[@"allowCascadeShapes"] = @YES; cascadePlan[@"board"] = cascadeBoard;
    NSDictionary *cascadePlanProfile = PHOrbProfileFromPlan(cascadePlan,&reason);
    Check(cascadePlanProfile && [PHOrbPlanFromProfile(cascadePlanProfile)[@"board"][@"allowCascadeShapes"] isEqual:@YES],
        "team plan board preserves the same opt-in through import and export");
    NSDictionary *profile = Profile(@"portable");
    NSData *data = PHOrbExportProfileData(profile,&reason);
    NSDictionary *package = data ? [NSJSONSerialization JSONObjectWithData:data options:NSJSONReadingMutableContainers error:NULL] : nil;
    NSDictionary *library = PHOrbProfilesImportingData(PHOrbDefaultProfiles(),data,&reason);
    Check(library && !reason && [package[@"format"] isEqual:@"padcheaper-orb-profile"] &&
        [package[@"target"] isEqual:@(PHTargetID)] && ![library[@"autoSelect"] boolValue] &&
        [library[@"selected"] isEqual:@"portable"], "ordinary profile shares with the current target without automatic start");
    Check([PHOrbExportProfileData(library[@"profiles"][0],NULL) isEqual:data], "portable profile preserves canonical settings after roundtrip");
    Check(!PHOrbProfilesImportingData(library,data,&reason) && [reason containsString:@"ID"], "duplicate file import never overwrites existing settings");
    for (NSString *legacyTarget in @[@"jp.gungho.pad-ios-23.6.1-107553", @"jp.gungho.pad-ios-23.6.0-106878"]) {
        NSMutableDictionary *legacy=[package mutableCopy]; legacy[@"target"]=legacyTarget;
        NSData *legacyData=[NSJSONSerialization dataWithJSONObject:legacy options:0 error:NULL];
        NSDictionary *legacyLibrary=PHOrbProfilesImportingData(PHOrbDefaultProfiles(),legacyData,&reason);
        Check([legacyLibrary isEqual:library] && !reason &&
            [PHOrbExportProfileData(legacyLibrary[@"profiles"][0],NULL) isEqual:data] &&
            [legacy[@"target"] isEqual:legacyTarget],
            "exact legacy profile data imports unchanged and only a new export uses the current target");
        Check(!PHOrbProfilesImportingData(library,legacyData,&reason) && [reason containsString:@"ID"],
            "legacy target cannot bypass duplicate profile protection");
    }
    NSMutableDictionary *legacy=[package mutableCopy]; legacy[@"target"]=@"jp.gungho.pad-ios-23.6.1-107553";
    NSDictionary *planProfile = PHOrbProfileFromPlan(ReadPlanFixture(),NULL);
    NSData *planData = PHOrbExportProfileData(planProfile,NULL);
    NSDictionary *planLibrary = PHOrbProfilesImportingData(PHOrbDefaultProfiles(),planData,NULL);
    Check([planLibrary[@"profiles"][0] isEqual:planProfile], "shared full package preserves all formation, opening, rotation and goal data");
    for (NSDictionary *supported in @[package,legacy]) {
        for (NSDictionary *changes in @[@{@"schema":@2},@{@"schema":@YES},@{@"target":@"foreign"},
            @{@"target":@"jp.gungho.pad-ios-23.7.0-108627"},@{@"target":@"jp.gungho.pad-ios-23.6.1-107554"},
            @{@"target":@"jp.gungho.pad-ios-23.6.0-106879"},
            @{@"target":@"jp.gungho.pad-android-23.7.0"},@{@"target":@YES},@{@"target":NSNull.null},@{@"format":@"other"},
            @{@"apiHosts":@[@"example.invalid"]},@{@"profile":NSNull.null}]) {
            NSMutableDictionary *bad=[supported mutableCopy]; [bad addEntriesFromDictionary:changes];
            NSData *encoded=[NSJSONSerialization dataWithJSONObject:bad options:0 error:NULL];
            Check(!PHOrbProfilesImportingData(PHOrbDefaultProfiles(),encoded,NULL), "portable files reject foreign versions, keys and malformed profiles");
        }
    }
    Check(!PHOrbProfilesImportingData(PHOrbDefaultProfiles(),[NSMutableData dataWithLength:131073],NULL),"file import enforces byte limit");
    Check(!PHOrbExportProfileData(nil,NULL),"sharing with no selected profile is a reported error");
    NSMutableDictionary *badProfile=[profile mutableCopy]; badProfile[@"account"]=@42;
    Check(!PHOrbExportProfileData(badProfile,NULL),"export cannot include account or private config fields");
}
static void BundledDataCompatibilityTests(void) {
    NSArray *paths=@[@"ishida-uryu-gamewith-574233/team-plan.json", @"ishida-uryu-gamewith-574233/team-plan-heart-l.json",
        @"halloween-ciel-gamewith-579537/recommended.team-plan.json", @"halloween-ciel-gamewith-579537/recommended.post-opening.json",
        @"halloween-ciel-gamewith-579537/kenpachi-1.team-plan.json", @"halloween-ciel-gamewith-579537/kenpachi-1.post-opening.json",
        @"halloween-ciel-gamewith-579537/kenpachi-2.team-plan.json", @"halloween-ciel-gamewith-579537/kenpachi-2.post-opening.json",
        @"eight-player-thanks-2026/activity-profile.json"];
    for (NSString *path in paths) {
        NSData *data=[NSData dataWithContentsOfFile:[@"ios/templates/" stringByAppendingString:path]];
        NSDictionary *package=data ? [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL] : nil;
        NSDictionary *library=PHOrbProfilesImportingData(PHOrbDefaultProfiles(),data,NULL);
        Check([package[@"target"] isEqual:@"jp.gungho.pad-ios-23.6.0-106878"] && PHOrbProfilesValid(library) &&
            [library[@"profiles"] count]==1 && ![library[@"autoSelect"] boolValue] && ![library[@"eightAutoStart"] boolValue],
            "all nine historical templates keep their source target and import without automatic selection or match-start intent");
    }
}
#include "orb_assist_profiles_tests.inc"
#include "orb_himmel_plan_tests.inc"
#include "orb_magnard_profile_tests.inc"
#include "orb_maomao_profile_tests.inc"
#include "orb_fixed_profiles_tests.inc"
int main(void) {
    @autoreleasepool {
        NSMutableDictionary *preferences = [PHOrbDefaultProfiles() mutableCopy];
        Check(PHOrbProfilesValid(preferences) && ![preferences[@"onceFollowsTemplate"] boolValue] && ![preferences[@"onceSmartPlanning"] boolValue],
            "legacy one-shot defaults to strict panel goals");
        preferences[@"onceSmartPlanning"] = @YES;
        Check(PHOrbProfilesValid(preferences),"smart one-shot accepts a real boolean");
        preferences[@"onceFollowsTemplate"] = @YES;
        Check(!PHOrbProfilesValid(preferences),"smart and fixed-template sources cannot both be selected");
        preferences[@"onceFollowsTemplate"] = @NO;
        preferences[@"onceSmartPlanning"] = @1;
        Check(!PHOrbProfilesValid(preferences),"numeric one is not a smart preference");
        preferences[@"onceSmartPlanning"] = @YES;
        NSData *onceData = [NSJSONSerialization dataWithJSONObject:preferences options:0 error:NULL];
        Check([[[NSJSONSerialization JSONObjectWithData:onceData options:0 error:NULL] objectForKey:@"onceSmartPlanning"] isEqual:@YES],
            "smart one-shot choice survives JSON persistence");
        preferences[@"onceSmartPlanning"] = @NO;
        preferences[@"onceFollowsTemplate"] = @YES;
        Check(PHOrbProfilesValid(preferences),"one-shot template selection accepts a real boolean");
        preferences[@"onceFollowsTemplate"] = @1;
        Check(!PHOrbProfilesValid(preferences),"numeric one is not a template preference");
        PlanTests();
        AssistProfileTests();
        HimmelPlanTests();
        MagnardProfileTests();
        MagnardFullPlanTests();
        MaomaoProfileTests();
        SharingTests();
        FixedProfilesTests();
        BundledDataCompatibilityTests();
        Check(PHOrbProfilesValid(PHOrbDefaultProfiles()), "default has no saved start intent or automatic selection");
        Check([PHOrbCanonicalSettings(Settings())[@"thornComboPriority"] isEqual:@NO],
            "legacy profile settings keep damage-first thorn ranking");
        Check([PHOrbCanonicalSettings(Settings())[@"allowThornFishing"] isEqual:@NO], "legacy profile thorn fishing defaults off");
        Check([PHOrbCanonicalSettings(Settings())[@"allowThornsWithHeartMatch"] isEqual:@NO],
            "legacy profiles require heart four for thorn contact");
        Check([PHOrbCanonicalSettings(Settings())[@"allowPoisonWithHeartFour"] isEqual:@NO],
            "legacy profiles retain the strict poison policy");
        Check([PHOrbCanonicalSettings(Settings())[@"diagonal"] isEqual:@NO], "legacy profiles retain orthogonal-only movement");
        Check([PHOrbCanonicalSettings(Settings())[@"assistRecoveryL"] isEqual:@NO], "legacy profiles default to no conditional L recovery");
        Check([PHOrbCanonicalSettings(Settings())[@"ignoreComboAbsorb"] isEqual:@NO], "legacy profiles retain enemy Combo checks");
        Check([PHOrbCanonicalSettings(Settings())[@"waitRequiredSkill"] isEqual:@NO], "legacy profiles retain required-skill stops");
        Check([PHOrbCanonicalSettings(Settings())[@"minimumTotalCombo"] isEqual:@0],"legacy profiles do not acquire a total-Combo goal");
        for (id invalid in @[@YES,@(-1),@101,@1.5,@"15",NSNull.null]) {
            NSMutableDictionary *bad = [Settings() mutableCopy]; bad[@"minimumTotalCombo"] = invalid;
            Check(!PHOrbCanonicalSettings(bad),"total Combo requires an integer from zero to 100, never a Boolean or string");
        }
        for (id invalid in @[@1, @0, @"true", NSNull.null]) {
            NSMutableDictionary *settings = [Settings() mutableCopy]; settings[@"thornComboPriority"] = invalid;
            Check(!PHOrbCanonicalSettings(settings), "thorn priority requires a real JSON Boolean");
            [settings removeObjectForKey:@"thornComboPriority"]; settings[@"allowThornsWithHeartMatch"] = invalid;
            Check(!PHOrbCanonicalSettings(settings), "thorn recovery permission requires a real JSON Boolean");
            [settings removeObjectForKey:@"allowThornsWithHeartMatch"]; settings[@"allowThornFishing"] = invalid;
            Check(!PHOrbCanonicalSettings(settings), "thorn fishing requires JSON Boolean");
            [settings removeObjectForKey:@"allowThornFishing"]; settings[@"allowPoisonWithHeartFour"] = invalid;
            Check(!PHOrbCanonicalSettings(settings), "poison permission requires a real JSON Boolean");
            [settings removeObjectForKey:@"allowPoisonWithHeartFour"]; settings[@"diagonal"] = invalid;
            Check(!PHOrbCanonicalSettings(settings), "diagonal permission requires a real JSON Boolean");
            [settings removeObjectForKey:@"diagonal"]; settings[@"assistRecoveryL"] = invalid;
            Check(!PHOrbCanonicalSettings(settings), "assist recovery requires a real JSON Boolean");
            [settings removeObjectForKey:@"assistRecoveryL"]; settings[@"ignoreComboAbsorb"] = invalid;
            Check(!PHOrbCanonicalSettings(settings), "ignoring Combo absorption requires a real JSON Boolean");
            [settings removeObjectForKey:@"ignoreComboAbsorb"]; settings[@"waitRequiredSkill"] = invalid;
            Check(!PHOrbCanonicalSettings(settings), "required-skill wait requires a real JSON Boolean");
        }
        NSMutableDictionary *diagonalProfile = Profile(@"diagonal");
        NSMutableDictionary *diagonalSettings = [Settings() mutableCopy]; diagonalSettings[@"diagonal"] = @YES;
        diagonalProfile[@"settings"] = diagonalSettings;
        NSData *diagonalData = PHOrbExportProfileData(diagonalProfile, NULL);
        NSDictionary *diagonalLibrary = PHOrbProfilesImportingData(PHOrbDefaultProfiles(), diagonalData, NULL);
        Check([PHOrbProfileNamed(diagonalLibrary,@"diagonal")[@"settings"][@"diagonal"] isEqual:@YES],
            "an exported profile retains diagonal permission on import");
        NSMutableDictionary *ignoreProfile = Profile(@"ignore-combo");
        NSMutableDictionary *ignoreSettings = [Settings() mutableCopy]; ignoreSettings[@"ignoreComboAbsorb"] = @YES;
        ignoreSettings[@"waitRequiredSkill"] = @YES;
        ignoreProfile[@"settings"] = ignoreSettings;
        NSDictionary *ignoreLibrary = PHOrbProfilesImportingData(PHOrbDefaultProfiles(), PHOrbExportProfileData(ignoreProfile,NULL), NULL);
        Check([PHOrbProfileNamed(ignoreLibrary,@"ignore-combo")[@"settings"][@"ignoreComboAbsorb"] isEqual:@YES],
            "portable ordinary profiles retain the explicit Combo opt-out");
        Check([PHOrbProfileNamed(ignoreLibrary,@"ignore-combo")[@"settings"][@"waitRequiredSkill"] isEqual:@YES],
            "portable ordinary profiles retain required-skill waiting");
        for (NSDictionary *restricted in @[CoralPreflightProfile(7), EightGuideProfileFixture(YES)]) {
            NSMutableDictionary *bad = [restricted mutableCopy], *settings = [restricted[@"settings"] mutableCopy];
            settings[@"ignoreComboAbsorb"] = @YES; bad[@"settings"] = settings;
            Check(!PHOrbProfilesValid(Library(@[bad],bad[@"id"],NO)), "fixed and activity profiles cannot opt out of their Combo policy");
            settings[@"ignoreComboAbsorb"] = @NO; settings[@"waitRequiredSkill"] = @YES;
            Check(!PHOrbProfilesValid(Library(@[bad],bad[@"id"],NO)), "fixed and activity profiles cannot acquire cooldown waiting");
            settings[@"waitRequiredSkill"] = @NO; settings[@"minimumTotalCombo"] = @15;
            Check(!PHOrbProfilesValid(Library(@[bad],bad[@"id"],NO)),"fixed and activity profiles cannot acquire ordinary total-Combo policy");
        }
        NSMutableDictionary *generic = Profile(@"generic"), *team = Profile(@"team"), *stage = Profile(@"stage");
        team[@"team"] = @[@100,@101,@102,@103,@104,@0];
        stage[@"dungeon"] = @7; stage[@"floor"] = @2;
        NSArray *profiles = @[generic,team,stage];
        PHOrbSnapshot state = {0}; state.present = state.valid = state.automation.valid = true;
        state.identity.dungeon = 7; state.identity.floor = 2;
        for (NSUInteger i = 0; i < 6; ++i) { state.automation.members[i].active = true; state.automation.members[i].number = (uint16_t)(100+i); }
        NSDictionary *library = Library(profiles,@"",YES);
        Check(PHOrbProfilesValid(library) && [PHOrbResolveProfile(library,&state)[@"profile"][@"id"] isEqual:@"stage"],
            "exact dungeon stage wins over generic and team-only candidates");
        state.identity.floor = 3;
        Check([PHOrbResolveProfile(library,&state)[@"profile"][@"id"] isEqual:@"team"], "team profile is chosen when the stage does not match");
        ++state.automation.members[0].number;
        Check([PHOrbResolveProfile(library,&state)[@"profile"][@"id"] isEqual:@"generic"], "unbound profile is an explicit fallback");
        Check(![PHOrbResolveProfile(Library(@[team,stage],@"",YES),&state)[@"ok"] boolValue], "no match stops instead of using unrelated rules");
        --state.automation.members[0].number;
        NSMutableDictionary *duplicate = [team mutableCopy]; duplicate[@"id"] = @"same-team";
        Check(![PHOrbResolveProfile(Library(@[team,duplicate],@"",YES),&state)[@"ok"] boolValue], "equal specificity is ambiguous, never first-row wins");
        Check([PHOrbResolveProfile(Library(@[team,duplicate],@"same-team",NO),&state)[@"ok"] boolValue], "explicit selection resolves ambiguity");
        state.automation.members[5].number = 999;
        Check([PHOrbResolveProfile(Library(@[team],@"team",NO),&state)[@"ok"] boolValue], "an unbound helper may change");
        state.automation.members[1].active = false;
        Check(![PHOrbResolveProfile(Library(@[team],@"team",NO),&state)[@"ok"] boolValue], "selected profile must match active current members");
        state.automation.members[1].active = true;
        state.automation.valid = false;
        Check(![PHOrbResolveProfile(library,&state)[@"ok"] boolValue], "unknown context does not select even the generic profile");
        state.automation.valid = true; state.identity.multiplayer = 1;
        Check(![PHOrbResolveProfile(library,&state)[@"ok"] boolValue], "profile matching cannot override multiplayer restriction");
        state.identity.multiplayer = 0;
        Check([PHOrbResolveProfile(PHOrbDefaultProfiles(),&state)[@"profile"] count] == 0, "old users continue using their common settings");

        for (NSDictionary *change in @[@{@"id":@"bad/id"}, @{@"name":@"  "}, @{@"name":@YES}, @{@"dungeon":@YES},
            @{@"dungeon":@65536}, @{@"floor":@1}, @{@"team":@[@0]}, @{@"team":@[@YES,@0,@0,@0,@0,@0]},
            @{@"settings":@{@"quality":@"fast",@"mode":@"manual",@"goals":@[],@"rules":@[]}}, @{@"extra":@1}]) {
            NSMutableDictionary *bad = Profile(@"bad"); [bad addEntriesFromDictionary:change];
            Check(!PHOrbProfilesValid(Library(@[bad],@"bad",NO)), "malformed profile cannot be persisted");
        }
        Check(!PHOrbProfilesValid(Library(@[generic,generic],@"",NO)), "duplicate identifiers are refused");
        Check(!PHOrbProfilesValid(Library(profiles,@"missing",NO)), "selected identifier must exist");
        NSMutableDictionary *badLibrary = [library mutableCopy]; badLibrary[@"autoSelect"] = @1;
        Check(!PHOrbProfilesValid(badLibrary), "selection preference requires a real JSON Boolean");
        NSMutableArray *many = [NSMutableArray array];
        for (NSUInteger i = 0; i <= PHOrbMaxProfiles; ++i) [many addObject:Profile([NSString stringWithFormat:@"p%lu",(unsigned long)i])];
        Check(!PHOrbProfilesValid(Library(many,@"",NO)), "profile library is bounded");

        NSDictionary *original = Library(profiles,@"team",NO);
        NSMutableDictionary *settings = [Settings() mutableCopy]; settings[@"quality"] = @"thorough";
        settings[@"thornComboPriority"] = @YES;
        settings[@"allowThornsWithHeartMatch"] = @YES; settings[@"allowThornFishing"] = @YES;
        settings[@"allowPoisonWithHeartFour"] = @YES;
        NSDictionary *updated = PHOrbProfilesUpdatingSettings(original,settings);
        Check(PHOrbProfilesValid(updated) && [PHOrbProfileNamed(updated,@"team")[@"settings"][@"quality"] isEqual:@"thorough"] &&
            [PHOrbProfileNamed(original,@"team")[@"settings"][@"quality"] isEqual:@"fast"] &&
            [PHOrbProfileNamed(updated,@"stage") isEqual:stage], "working changes update only the selected immutable profile");
        NSData *json = [NSJSONSerialization dataWithJSONObject:updated options:0 error:NULL];
        NSDictionary *restored = [NSJSONSerialization JSONObjectWithData:json options:0 error:NULL];
        Check(PHOrbProfilesValid(restored) && [restored isEqual:updated] &&
            [PHOrbProfileNamed(restored,@"team")[@"settings"][@"thornComboPriority"] isEqual:@YES] &&
            [PHOrbProfileNamed(restored,@"team")[@"settings"][@"allowThornsWithHeartMatch"] isEqual:@YES] &&
            [PHOrbProfileNamed(restored,@"team")[@"settings"][@"allowThornFishing"] isEqual:@YES] &&
            [PHOrbProfileNamed(restored,@"team")[@"settings"][@"allowPoisonWithHeartFour"] isEqual:@YES],
            "profiles, bindings, thorn priority, poison policy and Boolean rules survive JSON persistence");
        NSMutableDictionary *rescue = [PHOrbDefaultSkillRule() mutableCopy];
        rescue[@"hpAtMost"] = @40; rescue[@"status"] = @"awoken_bind"; rescue[@"required"] = @YES;
        rescue[@"intervalMode"] = @"accepted"; rescue[@"startAfter"] = @2;
        settings[@"rules"] = @[rescue];
        updated = PHOrbProfilesUpdatingSettings(original,settings);
        json = [NSJSONSerialization dataWithJSONObject:updated options:0 error:NULL];
        restored = [NSJSONSerialization JSONObjectWithData:json options:0 error:NULL];
        Check(PHOrbProfilesValid(restored) && [PHOrbProfileNamed(restored,@"team")[@"settings"][@"rules"] isEqual:@[rescue]] &&
            [PHOrbProfileNamed(original,@"team")[@"settings"][@"rules"] isEqual:Settings()[@"rules"]],
            "rescue conditions, accepted timing and warmup persist together without mutating the original profile");
        Check([PHOrbCanonicalSettings(Settings())[@"recovery"] isEqual:PHOrbDefaultRecovery()] && PHOrbProfilesValid(original),
            "legacy four-key profile settings remain loadable and normalize to disabled hearts");
        NSDictionary *heartPolicy = @{@"hpAtMost":@35,@"groups":@2,@"shape":@"four"}; settings[@"recovery"] = heartPolicy;
        updated = PHOrbProfilesUpdatingSettings(original,settings);
        json = [NSJSONSerialization dataWithJSONObject:updated options:0 error:NULL];
        restored = [NSJSONSerialization JSONObjectWithData:json options:0 error:NULL];
        Check(PHOrbProfilesValid(restored) && [PHOrbProfileNamed(restored,@"team")[@"settings"][@"recovery"] isEqual:heartPolicy] &&
            !PHOrbProfileNamed(original,@"team")[@"settings"][@"recovery"],
            "heart threshold, shape and independent groups are saved with the chosen strategy without mutating legacy profiles");
        settings[@"mode"] = @"manual";
        settings[@"goals"] = @[@{@"kind":@"exact",@"colors":@63,@"count":@1,@"length":@5}];
        updated = PHOrbProfilesUpdatingSettings(original,settings);
        json = [NSJSONSerialization dataWithJSONObject:updated options:0 error:NULL];
        restored = [NSJSONSerialization JSONObjectWithData:json options:0 error:NULL];
        Check(PHOrbProfilesValid(restored) &&
            [PHOrbProfileNamed(restored,@"team")[@"settings"][@"goals"] isEqual:settings[@"goals"]],
            "copied exact-length leader goal survives a saved manual profile without becoming a minimum");
        settings[@"recovery"] = @{};
        Check(!PHOrbCanonicalSettings(settings) && !PHOrbProfilesUpdatingSettings(original,settings),
            "malformed conditional hearts cannot be dropped while saving other strategy fields");
        EightProfilesTests();
        printf("Orb profiles tests: %s\n", failures ? "FAILED" : "passed");
    }
    return failures ? 1 : 0;
}
