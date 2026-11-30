// The real entry transaction and lease tracker supply the Stage receipt.
        FullTeam(automatic); engine=[FakeBattleEngine new]; session=[PHBattleSession.alloc initWithEngine:engine];
        [session configureAutomaticLoadouts:automatic mask:63]; engine->live.present=false;
        frame=AutomaticFrame(); [session onFrame:frame atTime:100]; NSString *receiptReason=nil;
        Check([session canUseAutomaticLoadouts:automatic mask:63 frame:frame reason:&receiptReason] && !engine->entryCalls,
            "progression preflight accepts the saved recipe without performing a mutation");
        PHBattleLoadout other[6]; memcpy(other,automatic,sizeof(other)); ++other[0].assistSkillLevel;
        Check(![session canUseAutomaticLoadouts:other mask:63 frame:frame reason:&receiptReason],
            "receipt recipe includes training values, not only monster IDs");
        FreshEntry(engine); [session onFrame:frame atTime:100.01];
        engine->live.entryWindow=false; engine->live.phase=2;
        PHBattleIdentity expected=engine->live.identity;
        Check([session entryTeamStatus:automatic mask:63 identity:&expected reason:&receiptReason]==PHBattleEntryTeamReady,
            "successful entry transaction is confirmed by a fresh read before Auto");
        PHBattleIdentity wrong=expected; ++wrong.entryHash[0];
        Check([session entryTeamStatus:automatic mask:63 identity:&wrong reason:&receiptReason]==PHBattleEntryTeamWaiting,
            "same dungeon and floor with another entry hash cannot borrow the old success");
        Check([session entryTeamStatus:other mask:63 identity:&expected reason:&receiptReason]==PHBattleEntryTeamRejected,
            "applied receipt rejects a different full recipe");
        [session configureAutomaticLoadouts:other mask:63];
        Check([session entryTeamStatus:automatic mask:63 identity:&expected reason:&receiptReason]==PHBattleEntryTeamRejected,
            "changed automatic configuration revokes the earlier successful receipt");
        [session configureAutomaticLoadouts:automatic mask:63];
        engine->live.members[0].catalogID=450; engine->live.members[0].formID=450;
        Check([session entryTeamStatus:automatic mask:63 identity:&expected reason:&receiptReason]==PHBattleEntryTeamReady,
            "native transformation retains the successful provider identity");
        engine->readFailure=true;
        Check([session entryTeamStatus:automatic mask:63 identity:&expected reason:&receiptReason]==PHBattleEntryTeamWaiting,
            "stale cached team cannot stand in for a fresh unreadable state"); engine->readFailure=false;
        engine->live.members[0].providerUncertain=true;
        Check([session entryTeamStatus:automatic mask:63 identity:&expected reason:&receiptReason]==PHBattleEntryTeamWaiting,
            "uncertain provider waits rather than assuming success"); engine->live.members[0].providerUncertain=false;
        uint64_t token=engine->live.members[0].providerToken; engine->live.members[0].providerToken=0;
        Check([session entryTeamStatus:automatic mask:63 identity:&expected reason:&receiptReason]==PHBattleEntryTeamRejected,
            "live provider takeover rejects even before the cached lease poll"); engine->live.members[0].providerToken=token;
        [session queueRestore];
        Check([session entryTeamStatus:automatic mask:63 identity:&expected reason:&receiptReason]==PHBattleEntryTeamRejected,
            "pending restore revokes entry success");
        for (NSUInteger i=0;i<6;++i) [session onFrame:frame atTime:101+i*0.1];
        Check([session entryTeamStatus:automatic mask:63 identity:&expected reason:&receiptReason]==PHBattleEntryTeamRejected,
            "completed restore cannot reuse entryApplied history");
        for (NSUInteger scenario=0;scenario<3;++scenario) {
            engine=[FakeBattleEngine new]; session=[PHBattleSession.alloc initWithEngine:engine];
            [session configureAutomaticLoadouts:automatic mask:63]; engine->live.present=false;
            [session onFrame:frame atTime:100]; FreshEntry(engine);
            engine->nextResult=scenario==0 ? PHBattleMutationRejected : scenario==1 ? PHBattleMutationRolledBack : PHBattleMutationUncertain;
            [session onFrame:frame atTime:100.1]; expected=engine->live.identity; engine->live.phase=2; engine->live.entryWindow=false;
            Check([session entryTeamStatus:automatic mask:63 identity:&expected reason:&receiptReason]==PHBattleEntryTeamRejected && engine->entryCalls==1,
                "rejected, rolled back or uncertain entry transaction never yields a successful receipt");
        }
        // Scoped Stage recipes never replace the ordinary saved configuration.
        for (NSUInteger scenario=0;scenario<9;++scenario) {
            FullTeam(automatic); memcpy(other,automatic,sizeof(other)); other[0].bodyNumber=400;
            engine=[FakeBattleEngine new]; session=[PHBattleSession.alloc initWithEngine:engine];
            frame=AutomaticFrame(); [session configureAutomaticLoadouts:automatic mask:63];
            engine->live.present=false; [session onFrame:frame atTime:200];
            if (scenario==4) {
                FreshEntry(engine); [session onFrame:frame atTime:200.1];
                engine->live.present=false; ++engine->live.identity.entryHash[0];
                // No absent-state onFrame between the old receipt and prepare.
            }
            const NSUInteger originalCalls=engine->entryCalls;
            const uint16_t mode=scenario>=7 ? 1 : scenario==0 ? 12 : 0;
            Check([session prepareStageLoadouts:other mask:63 dungeon:3 floor:4 entryMode:mode frame:frame reason:&receiptReason] &&
                engine->entryCalls==originalCalls,"Stage recipe preparation uses a fresh absent read and performs no native mutation");
            Check([session canUseAutomaticLoadouts:other mask:63 frame:frame reason:&receiptReason] &&
                ![session canUseAutomaticLoadouts:automatic mask:63 frame:frame reason:&receiptReason],
                "the pending Stage entry accepts only its complete temporary recipe");
            if (scenario==1 || scenario==4 || scenario==5) [session clearStageLoadouts:YES];
            if (scenario==2) [session clearStageLoadouts:NO];
            if (scenario==3 || scenario==5) ++engine->live.identity.dungeon;
            if (scenario==6) { ++frame.epoch; engine->live.identity.epoch=frame.epoch; }
            if (scenario==0 || scenario==8) engine->live.mode=engine->live.identity.entryMode=mode;
            FreshEntry(engine); [session onFrame:frame atTime:200.2];
            const BOOL applied=scenario==0 || scenario==2 || scenario==5 || scenario==8;
            Check(engine->entryCalls==originalCalls+(applied ? 1 : 0),
                "pending Stop, stale receipt, wrong mode for the same floor, wrong dungeon and account changes cannot apply the temporary team");
            if (scenario==0 || scenario==8) {
                expected=engine->live.identity; engine->live.entryWindow=false; engine->live.phase=2;
                Check(engine->live.members[0].baseID==400 &&
                    [session entryTeamStatus:other mask:63 identity:&expected reason:&receiptReason]==PHBattleEntryTeamReady,
                    "temporary Stage recipe has a real successful-entry receipt");
            }
            if (scenario==2 || scenario==5) Check(engine->live.members[0].baseID==200,
                "Stop before Challenge and unrelated later manual entry retain the ordinary saved team");
            [session clearStageLoadouts:NO]; engine->live.present=false;
            [session onFrame:frame atTime:201]; FreshEntry(engine); ++engine->live.identity.entryHash[0];
            [session onFrame:frame atTime:201.1];
            Check(engine->live.members[0].baseID==200 && engine->entryCalls==originalCalls+(applied ? 2 : 1),
                "after the Stage entry, ordinary auto-apply again uses the unchanged saved recipe");
        }
