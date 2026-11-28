static void MaomaoProfileTests(void) {
    NSString *directory = @"ios/templates/maomao-gamewith-584352/";
    for (NSString *variant in @[@"recommended",@"duo"]) {
        NSData *data = [NSData dataWithContentsOfFile:[directory stringByAppendingFormat:@"%@.team-plan.json",variant]];
        NSDictionary *plan = data ? [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL] : nil;
        NSString *reason = nil;
        NSDictionary *library = PHOrbProfilesImportingData(PHOrbDefaultProfiles(),data,&reason);
        NSDictionary *profile = [library[@"profiles"] firstObject];
        const BOOL recommended = [variant isEqual:@"recommended"];
        Check(profile && !reason && PHOrbProfileNeedsOpeningReceipts(profile) &&
            [profile[@"opening"] count] == (recommended ? 9u : 11u),
            "both Maomao complete plans import with mandatory opening receipts");
        if (!profile) continue;
        NSData *shared = PHOrbExportProfileData(profile,NULL);
        NSDictionary *again = PHOrbProfilesImportingData(PHOrbDefaultProfiles(),shared,NULL);
        Check([again[@"profiles"][0] isEqual:profile] && !PHOrbProfilesImportingData(library,data,NULL),
            "Maomao roundtrip preserves strict shapes, region rules and receipts without overwriting a saved ID");
        NSData *postData = [NSData dataWithContentsOfFile:[directory stringByAppendingFormat:@"%@.post-opening.json",variant]];
        NSString *postReason = nil;
        NSDictionary *post = [PHOrbProfilesImportingData(PHOrbDefaultProfiles(),postData,&postReason)[@"profiles"] firstObject];
        Check(post && !postReason,"manual opening profile imports through the strict ordinary-profile format");
        if (!post) fprintf(stderr,"Maomao %s manual profile: %s\n",variant.UTF8String,postReason.UTF8String);
        Check(post && !post[@"opening"] && ![post[@"id"] isEqual:profile[@"id"]] &&
            [post[@"settings"] isEqual:profile[@"settings"]],
            "manual opening handoff has identical first-puzzle timing and an independent profile ID");
        PHOrbGoalSet goals = {0};
        Check(PHOrbReadGoals(profile[@"settings"][@"goals"],&goals) &&
            goals.count == 4 && [profile[@"settings"][@"minimumTotalCombo"] isEqual:recommended ? @15 : @0] &&
            goals.items[0].kind == PHOrbGoalPureColumn && goals.items[0].colors == 4 &&
            goals.items[1].kind == PHOrbGoalPureColumn && goals.items[1].colors == 16 && goals.items[1].count == 2 &&
            goals.items[2].kind == PHOrbGoalFour && goals.items[2].colors == 32 &&
            goals.items[3].kind == PHOrbGoalMatch && goals.items[3].length == 5,
            "Maomao preserves two separate dark columns, wood column, heart four and the five-link leader threshold");
        NSArray *rules = profile[@"settings"][@"rules"];
        Check(rules.count == 11 && [rules[6][@"boardSize"] isEqual:@"6x5"] &&
            [rules[6][@"excludeLeftColumn"] boolValue] && [rules[6][@"atLeast"] isEqual:@1],
            "Jinshi's retained-heart gate is visible and fits the existing rule limit");
        if (rules.count != 11) continue;
        for (unsigned i = 7; i < 11; ++i) Check([rules[i][@"skill"] isEqual:i < 9 ? @66001 : @66006] &&
            [rules[i][@"group"] isEqual:i < 9 ? @3 : @4] && [rules[i][@"required"] boolValue] &&
            [rules[i][@"startAfter"] isEqual:@1] && [rules[i][@"source"] isEqual:@"body"],
            "supply and buff are separate required groups with exact evolving child IDs, both deferred past the first puzzle");
        PHOrbSnapshot state = {0}; state.automation.valid = true;
        for (unsigned i = 0; i < 6; ++i) {
            state.automation.members[i].active = true;
            state.automation.members[i].number = [post[@"team"][i] unsignedIntValue];
            PHBattleCatalogIDForNumber([plan[@"formation"][@"slots"][i][@"assist"][@"id"] unsignedIntValue],
                &state.automation.members[i].assistCatalogID);
        }
        Check(!PHOrbProfileManualOpeningProgress(profile,&state),
            "forms alone cannot adopt Maomao's multi-stage manual opening");
        for (id value in @[@1,@"true",NSNull.null]) {
            NSMutableDictionary *bad = [plan mutableCopy]; NSMutableArray *opening = [plan[@"opening"] mutableCopy];
            NSMutableDictionary *step = [opening[0] mutableCopy]; step[@"requireReceipt"] = value;
            opening[0] = step; bad[@"opening"] = opening;
            Check(!PHOrbProfileFromPlan(bad,NULL),"opening receipt opt-in requires a real Boolean");
        }
    }
    NSData *reference = [NSData dataWithContentsOfFile:[directory stringByAppendingString:@"strategy.reference.json"]];
    Check(!PHOrbProfilesImportingData(PHOrbDefaultProfiles(),reference,NULL),
        "article reference and public skill evidence are not executable profiles");
}
