// Only scheduling, native acknowledgements and cycling phase choices are
// modeled here. This does not simulate public skill effects or native haste.
@interface MaomaoSessionEngine : FakeOrbEngine {
@public
    BOOL cyclePairs;
    unsigned pairSlots[2];
}
@end
@implementation MaomaoSessionEngine
- (PHOrbSkillResult)useSkill:(NSUInteger)slot expected:(const PHOrbSnapshot *)expected
    frame:(PHBattleFrame)frame reason:(NSString **)reason {
    if (cyclePairs && (slot == pairSlots[0] || slot == pairSlots[1]) && !live.automation.members[slot].charge)
        return PHOrbSkillUnavailable;
    return [super useSkill:slot expected:expected frame:frame reason:reason];
}
- (void)nativeFrame {
    const BOOL completing = skillFrames == 1 && !hangSkill;
    const NSUInteger slot = activeSkill;
    const uint32_t skill = completing ? chosenSkill[slot] : 0;
    [super nativeFrame];
    if (completing && cyclePairs && (slot == pairSlots[0] || slot == pairSlots[1])) {
        if (skill == 66001 || skill == 66006) chosenSkill[slot] = skill == 66001 ? 66006 : 66001;
        live.automation.members[slot].charge = 0;
    }
}
@end

static NSDictionary *MaomaoSessionProfile(NSString *variant) {
    NSString *path = [@"ios/templates/maomao-gamewith-584352/" stringByAppendingFormat:@"%@.team-plan.json",variant];
    NSData *data = [NSData dataWithContentsOfFile:path];
    NSDictionary *plan = data ? [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL] : nil;
    NSMutableDictionary *profile = [PHOrbProfileFromPlan(plan,NULL) mutableCopy];
    NSMutableDictionary *settings = [profile[@"settings"] mutableCopy];
    // Isolate scheduling from the separate shape-search regressions.
    settings[@"quality"] = @"fast"; settings[@"mode"] = @"combo"; settings[@"goals"] = @[];
    settings[@"minimumTotalCombo"] = @0;
    profile[@"settings"] = settings; return profile;
}
static void MaomaoSessionTests() {
    for (NSString *variant in @[@"recommended",@"duo"]) {
        NSDictionary *profile = MaomaoSessionProfile(variant);
        Check(profile != nil,"Maomao Session fixtures load both actual complete plans");
        if (!profile) continue;
        const bool recommended = [variant isEqual:@"recommended"];
        const std::vector<NSUInteger> openingOrder = recommended ? std::vector<NSUInteger>{0,1,4,5,2,4,3,1,2} :
            std::vector<NSUInteger>{0,3,1,2,4,0,4,5,4,2,4};
        for (unsigned scenario = 0; scenario < 3; ++scenario) {
            MaomaoSessionEngine *engine = [MaomaoSessionEngine new];
            PHOrbSession *session = PlanSession(engine,profile);
            for (unsigned tick = 0; tick < 2400 && [session.snapshot[@"automatic"] boolValue]; ++tick) {
                NSUInteger completed = [session.snapshot[@"opening"][@"completed"] unsignedIntegerValue];
                if (completed == [profile[@"opening"] count]) break;
                NSDictionary *step = profile[@"opening"][completed];
                unsigned slot = [step[@"slot"] unsignedIntValue]-1;
                engine->chosenSource[slot] = [step[@"source"] isEqual:@"body"] ? PHOrbSkillBody : PHOrbSkillAssist;
                engine->chosenSkill[slot] = [step[@"skill"] unsignedIntValue];
                engine->transformAfterSkill[slot] = [step[@"afterMonster"] unsignedIntValue];
                if (scenario == 2 && completed == 5) engine->failSkillAck = YES;
                Tick(session,engine,Frame());
            }
            if (scenario == 2) {
                Check(![session.snapshot[@"automatic"] boolValue] && !engine->stages &&
                    [session.snapshot[@"opening"][@"completed"] unsignedIntegerValue] == 5,
                    "missing acknowledgement halts either opening before a puzzle or inferred stage advancement");
                continue;
            }
            Check(engine->skillOrder == openingOrder && !engine->stages,
                "all nine or eleven source-ordered opening actions precede the first gesture");
            engine->cyclePairs = YES;
            engine->pairSlots[0] = recommended ? 3 : 5; engine->pairSlots[1] = recommended ? 2 : 4;
            for (unsigned slot = 0; slot < 6; ++slot) {
                engine->chosenSource[slot] = PHOrbSkillBody; engine->transformAfterSkill[slot] = 0;
                engine->unavailableSkills[slot] = slot != engine->pairSlots[0] && slot != engine->pairSlots[1];
                engine->live.automation.members[slot].charge = 0;
            }
            engine->chosenSkill[engine->pairSlots[0]] = 66001;
            engine->chosenSkill[engine->pairSlots[1]] = 66006;
            Check(UntilPhase(session,engine,@"turnWaiting") && engine->skillOrder == openingOrder,
                "first puzzle preserves opening supply and skips both ordinary pair stages");
            if (scenario == 1) engine->chosenSkill[engine->pairSlots[1]] = 66001;
            for (unsigned slot : engine->pairSlots) ++engine->live.automation.members[slot].charge;
            engine->live.automation.skillUses = 0;
            const NSUInteger gestures = engine->stages;
            const bool next = NextOrbTurn(session,engine);
            if (scenario == 1) {
                Check(!next && ![session.snapshot[@"automatic"] boolValue] && engine->stages == gestures,
                    "two supply stages cannot silently replace the mandatory buff phase");
                continue;
            }
            auto order = openingOrder; order.push_back(engine->pairSlots[0]); order.push_back(engine->pairSlots[1]);
            Check(next && engine->skillOrder == order,
                "second puzzle confirms one supply and one buff from different slots");
            [session queueStop:@"pause after both cycling stages"];
            for (unsigned slot : engine->pairSlots) ++engine->live.automation.members[slot].charge;
            engine->live.automation.skillUses = 0; engine->live.phase = 2; engine->live.moves = 0;
            for (unsigned i = 0; i < 8; ++i) Tick(session,engine,Frame(),0.12);
            [session queueAutomatic]; order.push_back(engine->pairSlots[1]); order.push_back(engine->pairSlots[0]);
            Check(UntilPhase(session,engine,@"turnWaiting") && engine->skillOrder == order && ObservedSkillTurn(session) == 3,
                "stop/resume retains the opening and swaps supply/buff casters on the third observed puzzle");
            [session queueStop:@"finish Maomao cycling fixture"];
        }
        FakeOrbEngine *manualEngine = [FakeOrbEngine new];
        PHOrbSession *manual = PlanSession(manualEngine,profile,^{ manualEngine->live.automation.skillUses = 1; });
        for (unsigned i = 0; i < 40; ++i) Tick(manual,manualEngine,Frame());
        Check(![manual.snapshot[@"automatic"] boolValue] && manualEngine->skillOrder.empty() && !manualEngine->stages,
            "an unrecorded manual opening skill prevents replay even with unchanged body forms");
    }
    // Complete imported r2 settings, including all shapes and total 15. These
    // are synthetic acknowledgements/bonuses plus the exact device board;
    // they do not claim native skill effects, badge identity or damage.
    NSData *data = [NSData dataWithContentsOfFile:@"ios/templates/maomao-gamewith-584352/recommended.team-plan.json"];
    NSDictionary *plan = [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL];
    for (unsigned scenario = 0; scenario < 5; ++scenario) {
        NSMutableDictionary *profile = [PHOrbProfileFromPlan(plan,NULL) mutableCopy];
        if (scenario == 3) {
            NSMutableDictionary *settings = [profile[@"settings"] mutableCopy]; settings[@"ignoreComboAbsorb"] = @YES;
            profile[@"settings"] = settings;
        }
        MaomaoSessionEngine *engine = [MaomaoSessionEngine new];
        PHOrbSession *session = PlanSession(engine,profile);
        for (unsigned tick = 0; tick < 2400 && [session.snapshot[@"automatic"] boolValue]; ++tick) {
            NSUInteger completed = [session.snapshot[@"opening"][@"completed"] unsignedIntegerValue];
            if (completed == [profile[@"opening"] count]) break;
            NSDictionary *step = profile[@"opening"][completed]; unsigned slot = [step[@"slot"] unsignedIntValue]-1;
            engine->chosenSource[slot] = [step[@"source"] isEqual:@"body"] ? PHOrbSkillBody : PHOrbSkillAssist;
            engine->chosenSkill[slot] = [step[@"skill"] unsignedIntValue];
            engine->transformAfterSkill[slot] = [step[@"afterMonster"] unsignedIntValue];
            Tick(session,engine,Frame());
        }
        const uint8_t cells[] = {4,5,5,2,5,4,4,2,4,2,5,4,4,2,5,2,4,4,4,2,2,4,4,4,4,5,2,4,2,2};
        std::copy(std::begin(cells),std::end(cells),engine->live.board.types);
        for (unsigned i : {18u,28u,29u}) engine->live.board.enhancement[i] = 1031127695u;
        engine->live.fps = 30; engine->live.remainingFrames = 360;
        for (unsigned slot = 0; slot < 6; ++slot) engine->unavailableSkills[slot] = YES;
        auto &bonus = engine->live.enemyCombo.bonus;
        bonus.valid = scenario != 2; bonus.count = 3; bonus.attackColors = bonus.columnColors = 20;
        bonus.effects[0] = PHOrbComboEffect{20,3,PHOrbComboLink,0,5,{}};
        bonus.effects[1] = PHOrbComboEffect{16,5,PHOrbComboColumns,1,1,{}};
        bonus.effects[2] = PHOrbComboEffect{4,uint16_t(scenario == 1 || scenario == 3 ? 0 : 2),PHOrbComboColumns,2,1,{}};
        Check([session.snapshot[@"opening"][@"completed"] isEqual:@9] && !engine->stages,
            "full Maomao regression reaches nine confirmed skills before any gesture");
        if (scenario == 4) {
            Check(UntilPhase(session,engine,@"arming"),"full-goal Maomao route reaches fresh input validation");
            bonus.effects[2].combos = 0;
            for (unsigned i = 0; i < 60; ++i) Tick(session,engine,Frame());
            Check(!engine->stages && ![session.snapshot[@"automatic"] boolValue],"badge bonus change before touch revokes the total-Combo route");
        } else {
            Check(UntilPhase(session,engine,scenario ? @"stopped" : @"turnWaiting"),"full Maomao regression resolves its board policy");
            Check(engine->releases == (scenario ? 0u : 1u),"only the proven total permits the complete recorded Maomao board to execute");
            NSDictionary *trace = session.snapshot[@"searchTrace"];
            if (!scenario) Check([trace[@"totalCombo"][@"minimumActual"] isEqual:@5] &&
                [trace[@"evaluation"][@"goalsMet"] boolValue] && [trace[@"evaluation"][@"firstWaveCombos"] unsignedIntValue] >= 5 &&
                [[session.snapshot[@"executionHistory"] lastObject][@"releaseConfirmed"] boolValue],
                "full imported shapes plus live total-Combo proof survive search and release");
            else Check(!engine->stages,"missing/unknown badge evidence cannot authorize the recorded six-Combo maximum");
        }
        [session queueStop:@"complete recorded Maomao fixture"];
    }
}
