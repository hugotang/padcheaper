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
    // Recorded fixed Dain composite, with deliberately synthetic record IDs.
    for (unsigned mask:{1023u,63u,64u,95u}) {
        SmartMultiplayerNativeFixture(4);
        SetSkillRecord(900,138,{901,902});
        SetSkillRecord(901,235,{int32_t(mask),0,5,250});
        SetSkillRecord(902,170,{31,3,100,25});
        const uintptr_t dark=Impl+PHBattleMemberOffset+PHBattleMemberStride;
        Put<uint8_t>(Load<uintptr_t>(reinterpret_cast<uint8_t *>(dark+PHBattleCardParamOffset))+12,4);
        auto engine=[FixtureSkillEngine new]; PHOrbSnapshot state{};
        Check([engine readSmartOnce:&state frame:Frame() reason:nil],"fixed any-orb leader captures the local 4P source");
        [engine armMultiplayerOnce:YES];
        Check([engine readAssistRecovery:&state frame:Frame() reason:nil] && state.assistRecovery.leaderSignature,
            "fixed composite retains independent readable leader evidence");
        const auto &e=state.assistRecovery;
        if (mask==1023 || mask==63) Check(e.leaderGoalsKnown && e.leaderGoals.count==2 &&
            e.leaderGoals.items[0].kind==PHOrbGoalExact && e.leaderGoals.items[0].colors==63 &&
            e.leaderGoals.items[0].length==5 && e.leaderGoals.items[1].kind==PHOrbGoalColors &&
            e.leaderGoals.items[1].count==3 && e.leaderGoals.items[1].colors==31,
            "fixed any-orb exact five and three attacking colors both survive native parsing");
        else Check(!e.leaderGoalsKnown,"hazard-only and mixed unknown masks are never truncated into safe basic colors");
    }
    for (bool fixed:{false,true}) {
        if (fixed) SmartMultiplayerNativeFixture(4); else AttackNativeFixture();
        SetSkillRecord(900,138,{901,902});
        SetSkillRecord(901,fixed ? 170 : 235,fixed ? std::initializer_list<int32_t>{1023,3,100,25} :
            std::initializer_list<int32_t>{1023,0,5,250});
        SetSkillRecord(902,169,{6,2000,25});
        auto engine=[FixtureSkillEngine new]; PHOrbSnapshot state{};
        if (fixed) {
            Check([engine readSmartOnce:&state frame:Frame() reason:nil],"fixed invalid attack-color mask captures local source");
            [engine armMultiplayerOnce:YES];
            Check([engine readAssistRecovery:&state frame:Frame() reason:nil],"fixed invalid attack-color clause retains sibling Combo evidence");
        } else state=CaptureAssist(engine);
        Check(state.assistRecovery.leaderSignature && !state.assistRecovery.leaderGoalsKnown,
            "any-orb normalization does not expand ordinary leaders or attack-color-count clauses");
    }
    SmartMultiplayerNativeFixture(4);
    for (unsigned slot=0;slot<6;++slot) {
        const uintptr_t member=Impl+PHBattleMemberOffset+slot*PHBattleMemberStride;
        const uintptr_t row=Load<uintptr_t>(reinterpret_cast<uint8_t *>(member+PHBattleCardParamOffset));
        Put<uint8_t>(member+1286,1); Put<uint16_t>(row+748,116);
    }
    {
        auto engine=[FixtureSkillEngine new]; PHOrbSnapshot state{};
        Check([engine readSmartOnce:&state frame:Frame() reason:nil],"4P row fixture captures the local team");
        [engine armMultiplayerOnce:YES];
        Check([engine readAssistRecovery:&state frame:Frame() reason:nil] && state.assistRecovery.attackRoster.known &&
            std::abs(state.assistRecovery.attackRoster.rowBonus[0]-3.0)<1e-8,
            "mode11 uses 0.6 per effective row awakening and excludes the extra active-skill slot");
    }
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
