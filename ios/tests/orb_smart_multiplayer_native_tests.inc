static void SmartMultiplayerNativeFixture(unsigned players, bool continuation=false) {
    AttackNativeFixture(); SetNativeMultiplayer(players,1); SetNativeLeaderOwner(1);
    if (continuation) SetNativeContinuation(1);
    // Retain the real skill/member fixture and bind its current native owner.
    Put<uintptr_t>(Impl+PHOrbSkillDungeonRulesOffset,SurvivalDungeon);
    Put<uint16_t>(SurvivalDungeon+12,120);
    SetNativeLeader(0,100,900,0); SetNativeLeader(5,105,900,5);
    if (players==4) SetNativeExtraHelper();
    SetSkillRecord(900,169,{8,2000,25});
}
static void SmartMultiplayerNativeTests() {
    for (unsigned mode=0;mode<3;++mode) {
        const unsigned players=mode==1 ? 4 : 3;
        SmartMultiplayerNativeFixture(players,mode==2);
        auto engine=[FixtureSkillEngine new]; PHOrbSnapshot state{};
        const auto beforeGuest=guest, beforeImpl=implBytes;
        Check([engine readSmartOnce:&state frame:Frame() reason:nil] && state.automation.valid &&
            !state.automation.window && PHOrbCanPreview(&state) && PHOrbLeaderContextReady(&state),
            "smart multiplayer reader obtains the local team without granting an automation/skill window");
        Check(guest==beforeGuest && implBytes==beforeImpl && !writes && !readinessCalls,
            "smart team capture remains read-only before one-shot authorization");
        Check(![engine readAssistRecovery:&state frame:Frame() reason:nil],
            "multiplayer policy evidence still requires a manually armed local one-shot");
        [engine armMultiplayerOnce:YES];
        Check([engine readAssistRecovery:&state frame:Frame() reason:nil] && state.assistRecovery.leaderGoalsKnown &&
            state.assistRecovery.leaderMinimumTotalCombo==8 && state.assistRecovery.attackRoster.known &&
            [engine readEnemyCombo:&state frame:Frame() reason:nil] && state.enemyCombo.bonus.valid,
            "armed 3P/4P/ThreeSolo obtains stable leader, member and Combo evidence");
        if (players==4) {
            const auto &r=state.assistRecovery.attackRoster;
            Check(state.leaderContext.extraHelper && !r.members[5].number && r.members[0].four==std::pow(1.7,2) &&
                r.members[0].combo14==r.members[0].combo7,
                "4P ignores the extra active skill as a leader/member and uses native mode11 awakening factors");
            bool helper=false;
            for (unsigned i=0;i<state.enemyCombo.bonus.count;++i) helper|=state.enemyCombo.bonus.effects[i].source==1;
            Check(!helper,"4P contributes no fictitious helper Combo bonus");
        }
        Check([engine useSkill:0 expected:&state frame:Frame() reason:nil]==PHOrbSkillRejected && !skillStartCalls && !writes,
            "smart one-shot evidence never authorizes multiplayer skill execution");
        const auto input=realInput;
        Check([engine stageCell:0 down:YES beginning:YES expected:&state frame:Frame() reason:nil],
            "fresh smart multiplayer evidence passes the final native input boundary");
        NativeInputFrame(); Put<uintptr_t>(Impl+PHBattleDragPointerOffset,state.board.tokens[0]);
        Check([engine finishInput:nil] && realInput==input &&
            [engine readSmartOnce:&state frame:Frame() reason:nil] &&
            [engine readAssistRecovery:&state frame:Frame() reason:nil],"owned multiplayer orb survives read-only team refresh");
        const unsigned stagedWrites=writes;
        state.verifyTeamRelease=true; changeAttackDuringCoordinateRead=true;
        Check(![engine stageCell:0 down:NO beginning:NO expected:&state frame:Frame() reason:nil] &&
            !changeAttackDuringCoordinateRead && writes==stagedWrites,
            "ATK changing during coordinate conversion revokes a completed route release");
        // Raw ownership remains usable when team decoding fails mid-drag.
        Put<uint32_t>(Impl+PHBattleMemberOffset+PHOrbSkillMemberStateOffset,8);
        PHOrbSnapshot cleanup{};
        Check([engine readSmartOnce:&cleanup frame:Frame() reason:nil] && !cleanup.automation.valid &&
            cleanup.dragged==state.dragged,"a failed team read retains only the raw owned-orb cleanup snapshot");
        Check(![engine stageCell:0 down:YES beginning:NO expected:&state frame:Frame() reason:nil] && writes==stagedWrites,
            "failed team evidence cannot authorize another hold");
        cleanup.verifyTeamRelease=false;
        Check([engine stageCell:0 down:NO beginning:NO expected:&cleanup frame:Frame() reason:nil],
            "owned cleanup release does not depend on failed optional team reads");
        NativeInputFrame(); Put<uintptr_t>(Impl+PHBattleDragPointerOffset,0);
        Check([engine finishInput:nil] && realInput==input && GlobalInput()==Input,
            "smart multiplayer cancellation restores the user's input manager byte for byte");
    }
    for (unsigned fault=0;fault<3;++fault) {
        SmartMultiplayerNativeFixture(4); auto engine=[FixtureSkillEngine new]; PHOrbSnapshot state{};
        Check([engine readSmartOnce:&state frame:Frame() reason:nil],"4P race fixture captures team");
        [engine armMultiplayerOnce:YES];
        Check([engine readAssistRecovery:&state frame:Frame() reason:nil],"4P race fixture captures output evidence");
        if (!fault) changeTurnDuringCoordinateRead=true;
        if (fault==1) changeLeaderDuringCoordinateRead=true;
        if (fault==2) Put<uint8_t>(Impl+PHOrbMultiCountdownOffset,0);
        Check(![engine stageCell:0 down:YES beginning:YES expected:&state frame:Frame() reason:nil] && !writes,
            "turn/leader changes and a closed competitive window block all initial writes");
    }
    SmartMultiplayerNativeFixture(4);
    auto engine=[FixtureSkillEngine new]; PHOrbSnapshot state{};
    Put<uint16_t>(Impl+PHOrbRemainingOffset,600);
    changeSmartClockDuringTeamRead=true;
    Check([engine readSmartOnce:&state frame:Frame() reason:nil] && state.automation.valid &&
        !changeSmartClockDuringTeamRead && state.remainingFrames==60 && !writes,
        "smart multiplayer capture publishes the refreshed raw move clock after its team read");
    Reset();
}
