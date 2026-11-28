// The native plain reader does not populate automation metadata. Keep that
// distinction here so manual total-Combo planning cannot pass on fake data
// that the real read: path would never provide.
@interface TotalComboSessionEngine : FakeOrbEngine
@end
@implementation TotalComboSessionEngine
- (BOOL)read:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    const BOOL read = [super read:state frame:frame reason:reason];
    state->automation = {}; return read;
}
- (BOOL)readAutomation:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    return [super read:state frame:frame reason:reason];
}
@end

static void TotalComboManualSessionTests() {
    for (unsigned scenario = 0; scenario < 5; ++scenario) {
        TotalComboSessionEngine *engine = [TotalComboSessionEngine new]; SetAssistBoard(engine,0);
        auto &bonus = engine->live.enemyCombo.bonus; bonus.valid = true; bonus.count = 1;
        bonus.effects[0] = PHOrbComboEffect{8,1,PHOrbComboLink,0,5,{}};
        engine->live.enemyCombo.upperTurns[0] = 1; // Manual goals do not add enemy countermeasures.
        NSArray *goals = @[@{@"kind":@"l",@"colors":@8,@"count":@1},@{@"kind":@"four",@"colors":@32,@"count":@1}];
        NSMutableDictionary *settings = [AssistSettings(NO,goals) mutableCopy]; settings[@"minimumTotalCombo"] = @3;
        PHOrbSession *session = [[PHOrbSession alloc] initWithEngine:engine];
        Check([session configureSettings:settings] && [session configureQuality:@"fast"] &&
            [session.snapshot[@"minimumTotalCombo"] isEqual:@3],"manual settings and quality changes retain total Combo");
        if (!scenario) {
            Tick(session,engine,Frame()); [session queueOnce];
            for (unsigned i = 0; i < 2000 && ![session.snapshot[@"phase"] isEqual:@"complete"] &&
                ![session.snapshot[@"phase"] isEqual:@"stopped"]; ++i) Tick(session,engine,Frame());
            Check([session.snapshot[@"phase"] isEqual:@"complete"] && engine->releases == 1 && engine->enemyComboReads > 1 &&
                [session.snapshot[@"searchTrace"][@"totalCombo"][@"minimumActual"] isEqual:@2],
                "manual once obtains fresh team evidence and enforces total Combo without adding enemy absorption goals");
        } else {
            Check(Preview(session,engine) && [session.snapshot[@"canExecute"] boolValue],"manual total-Combo preview is executable");
            if (scenario == 4) {
                settings[@"minimumTotalCombo"] = @4;
                Check([session configureSettings:settings] && ![session.snapshot[@"canExecute"] boolValue] &&
                    ![session.snapshot[@"path"] count],"changing only the total threshold invalidates the old preview");
            } else {
                if (scenario >= 2) Execute(session);
                if (scenario == 3) UntilDragging(session,engine);
                const NSUInteger before = engine->stages;
                ++bonus.sourceSignature;
                for (unsigned i = 0; i < 100 && ![session.snapshot[@"phase"] isEqual:@"stopped"]; ++i) Tick(session,engine,Frame());
                Check([session.snapshot[@"phase"] isEqual:@"stopped"] && engine->stages == before + (scenario == 3 ? 1u : 0u) &&
                    engine->releases == (scenario == 3 ? 1u : 0u),
                    "changed Combo evidence revokes preview/arming/held manual routes and permits only owned release");
            }
        }
        [session queueStop:@"manual total fixture complete"]; Tick(session,engine,Frame());
    }
}
