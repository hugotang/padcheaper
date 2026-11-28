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
