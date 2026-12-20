#include "PHOrbFourRecovery.h"
#include "orb_four_dain_fixture.h"

static void FourDainHeartSolverTests() {
    for (const auto &record:FourDainRecords) {
        PHOrbSnapshot s{}; s.board=FourDainBoard(record);
        s.automation.valid=s.automation.hpKnown=true; s.automation.hp=record.hp; s.automation.maximumHP=10000;
        s.assistRecovery.valid=s.assistRecovery.heartFourKnown=true; // Confirmed zero effective providers.
        auto o=PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
        o.milliseconds=396; o.goals=FourDainGoals(); o.attack=FourDainAttack();
        o.diagonal=o.thornComboPriority=o.allowPoisonWithHeartFour=o.allowThornsWithHeartMatch=true;
        o.activity.preferFirstWaveCombos=true;
        o.activity.preferHeartRecovery=PHOrbFourOrdinaryHeartRecoveryPreferred(s);
        Check(o.activity.preferHeartRecovery==(record.board!=10) && !PHOrbFourPreferredHeartCount(s) &&
            o.steps==48 && o.beam==512,"recorded Dain policy distinguishes healthy six hearts from low-HP five or six hearts without awakening credit");
        PHOrbRoute device{}; device.diagonal=true; device.count=uint8_t(record.steps+1);
        std::copy_n(record.path,device.count,device.cells);
        PHOrbEvaluation v{}; uint32_t damage=0; uint8_t contacts=0;
        const unsigned recordedUnits=(record.heartOrbs+record.heartGroups)*(record.combos+3);
        Check(PHOrbEvaluateRoute(s.board,device,o,v,damage,contacts) && v.goalsMet && v.hazardsSafe &&
            v.firstWaveCombos==record.combos && v.firstWaveHeartOrbs==record.heartOrbs &&
            v.heartMatches==record.heartGroups && v.heartRecoveryUnits==recordedUnits,
            "Dain device paths reproduce first-wave groups without confusing recorded healing factor with actual HP");
        std::atomic_bool cancel{false}; PHOrbRoute route{}; PHOrbBoard replay{};
        v={};
        const auto status=PHOrbSolve(s.board,o,cancel,route);
        const bool valid=status==PHOrbSolveStatus::Solved && route.count>=2 && route.count<=49 &&
            PHOrbReplay(&s.board,&route,route.count-1,&replay) &&
            PHOrbEvaluateRoute(s.board,route,o,v,damage,contacts);
        // The final low-HP board must improve on its recorded one triple.
        // The six-heart board must retain at least the two-triple/7-Combo
        // recovery factor. Passing this replay is not phone HP evidence.
        const bool quality=record.board==10 ? v.firstWaveCombos>=record.combos :
            record.board==11 ? v.heartRecoveryUnits>=recordedUnits : v.heartRecoveryUnits>recordedUnits;
        const bool accepted=valid && v.goalsMet && v.hazardsSafe && !damage && quality &&
            v.goalHits[0]>=1 && v.goalHits[1]>=3 && Oracle(replay,true).first==v.firstWaveCombos &&
            route.backtracks<=o.backtrackLimit;
        std::fprintf(accepted ? stdout : stderr,
            "4P Dain board %u status=%u firstCombo=%u heartOrbs=%u heartGroups=%u recoveryUnits=%u steps=%u elapsedMS=%u\n",
            record.board,unsigned(status),unsigned(v.firstWaveCombos),unsigned(v.firstWaveHeartOrbs),
            unsigned(v.heartMatches),unsigned(v.heartRecoveryUnits),route.count ? unsigned(route.count-1) : 0u,unsigned(route.elapsedMS));
        Check(accepted,"recorded Dain search preserves exact-five/three-color conditions and improves ordinary low-HP recovery within 396 ms");
        std::printf("4P Dain acceptance: {\"board\":%u,\"status\":%u,\"goalsMet\":%s,\"firstCombo\":%u,\"heartOrbs\":%u,\"heartGroups\":%u,\"recoveryUnits\":%u,\"budgetMS\":396,\"elapsedMS\":%u,\"backtracks\":%u,\"path\":[",
            record.board,unsigned(status),v.goalsMet ? "true" : "false",v.firstWaveCombos,v.firstWaveHeartOrbs,
            v.heartMatches,v.heartRecoveryUnits,route.elapsedMS,route.backtracks);
        for (unsigned i=0;i<route.count;++i) std::printf("%s%u",i ? "," : "",unsigned(route.cells[i]));
        std::printf("]}\n");
    }
}

// 0.5.93 Albert rosters for the original-board heart search cases.
static PHOrbAttackObjective FourRecordedHeartAttack(bool run1=false) {
    PHOrbAttackObjective attack{};
    auto &r=attack.roster; r.known=true; r.signature=17945879483339396134ULL; r.colors=15;
    const unsigned numbers[]{6657,3747,12680,1346,1947},run1Numbers[]{6657,1346,3509,2395,4740};
    const unsigned primary[]{2,0,1,2,0},run1Primary[]{2,2,0,3,4},run1Secondary[]{3,3,1,1,3};
    for (unsigned i=0;i<5;++i) {
        auto &m=r.members[i]; m.number=run1 ? run1Numbers[i] : numbers[i];
        m.attribute[run1 ? run1Primary[i] : primary[i]]=i ? 1000 : 1050;
        if (run1) m.attribute[run1Secondary[i]]=1000.0/3;
        else if (i!=2) m.attribute[i==1 ? 2 : 3]=1000.0/3;
        m.four=m.ell=m.tee=m.cross=m.square=m.link12=1;
        m.combo7=m.combo10=m.combo14=m.combo15=1;
        std::fill_n(m.rainbow,3,1); std::fill_n(m.paired,3,1); std::fill_n(m.column,5,1);
    }
    r.members[0].square=r.members[3].square=12.25;
    r.members[0].combo7=r.members[0].combo14=4;
    r.rowBonus[2]=.6;
    if (run1) {
        r.signature=13724517840587152107ULL; r.colors=31;
        r.members[1].square=r.members[4].square=12.25; r.members[2].ell=2.2;
        r.rowBonus[3]=1.2; r.rowBonus[4]=.6;
        return attack;
    }
    r.members[1].cross=3; r.members[2].tee=8;
    r.members[4].four=1.7; r.members[4].ell=2.2; r.members[4].rainbow[1]=4.5;
    attack.four[0]=attack.four[3]=1;
    return attack;
}

static void FourAlbertLongMatchRecoveryTests() {
    // a85ec684, 0.5.96, board 13, HP 1886/10000. The same 30 cells were
    // searched at generation 39 and released with Combo fallback at 40.
    PHOrbBoard board{}; board.width=6; board.height=5; board.minErase=3;
    const uint8_t cells[]{2,0,1,0,3,3, 4,5,3,5,0,0, 0,1,1,3,1,5, 3,2,1,1,0,0, 0,1,4,4,3,3};
    std::copy_n(cells,30,board.types);
    for (unsigned i=0;i<30;++i) board.tokens[i]=i+1;
    for (unsigned i:{7u,9u,17u}) board.enhancement[i]=1031127695;
    auto options=PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
    options.milliseconds=306; // Captured attack-tier budget, also used for the stricter full goal below.
    options.diagonal=options.thornComboPriority=options.allowPoisonWithHeartFour=options.allowThornsWithHeartMatch=true;
    auto &roster=options.attack.roster;
    roster.known=true; roster.signature=11943995899845707384ULL; roster.colors=31;
    const unsigned number[]{6657,4740,1346,2393,2392},main[]{2,4,2,1,0},sub[]{3,3,3,4,1};
    for (unsigned i=0;i<5;++i) {
        auto &m=roster.members[i]; m.number=number[i]; m.attribute[main[i]]=i ? 1000 : 1050;
        m.attribute[sub[i]]=1000.0/3; m.square=12.25; roster.rowBonus[i]=.6;
        m.four=m.ell=m.tee=m.cross=m.combo7=m.combo10=m.combo14=m.combo15=m.link12=1;
        std::fill_n(m.rainbow,3,1); std::fill_n(m.paired,3,1); std::fill_n(m.column,5,1);
    }
    roster.members[0].combo7=roster.members[0].combo14=4;
    options.goals=Goals(PHOrbGoalMatch,63,1,8);
    options.goals.items[options.goals.count++]={PHOrbGoalCombo,0,4,0};
    options.goals.comboFirstWave=true;
    options.activity.preferFirstWaveCombos=options.activity.preferHeartThree=true;
    options.activity.preferLongMatchAttack=PHOrbLongMatchAttackPreferred(board,options.goals,roster);
    Check(options.activity.preferLongMatchAttack && options.steps==48 && options.beam==512,
        "the actual five members enable 4P row preference on the sole colour with eight orbs");

    // Two independently supplied drags. Neither is used to seed PHOrbSolve.
    const uint8_t released[]{22,16,17,10,3,8,9,16,21,15,22,27,21,26,25,18,24,19,13,6,1,0,6,12,18,24,19,25,20,13,18};
    const uint8_t witness[]{24,19,13,6,12,13,7,1,2,8,15,16,17,11,10,15,16,23,28,21,14,9,10,17,23,28,21,14,9,3,2,8,13,14,21,20,13,8};
    PHOrbEvaluation value{}; uint32_t damage=0; uint8_t contacts=0;
    PHOrbRoute drag{}; drag.diagonal=true; drag.count=uint8_t(std::size(released));
    std::copy_n(released,drag.count,drag.cells);
    Check(PHOrbEvaluateRoute(board,drag,options,value,damage,contacts) && !value.goalsMet &&
        value.firstWaveCombos==8 && value.largestGroups[0]==4 && value.heartMatches,
        "generation 40 released eight Combo and three hearts with the fire orbs split");
    drag.count=uint8_t(std::size(witness)); std::copy_n(witness,drag.count,drag.cells);
    Check(PHOrbEvaluateRoute(board,drag,options,value,damage,contacts) && value.goalsMet && value.hazardsSafe &&
        value.firstWaveCombos==4 && value.largestGroups[0]==8 && value.rowGroups[0] && value.firstWaveHeartOrbs==3,
        "a 37-swap witness forms an eight-fire row, light four, water triple and three hearts");

    std::atomic_bool cancel{false};
    for (bool full:{true,false}) {
        if (!full) {
            options.goals.comboFirstWave=false;
            options.goals.items[1]={PHOrbGoalMatch,31,1,3}; // Original generation 39 attack goal.
        }
        PHOrbRoute route{}; PHOrbBoard replay{}; value={};
        const auto status=PHOrbSolve(board,options,cancel,route);
        const bool accepted=status==PHOrbSolveStatus::Solved && route.count>=2 && route.count<=options.steps+1 &&
            PHOrbReplay(&board,&route,route.count-1,&replay) && PHOrbEvaluateRoute(board,route,options,value,damage,contacts) &&
            value.goalsMet && value.hazardsSafe && !damage && value.largestGroups[0]==8 && value.firstWaveHeartOrbs==3 &&
            (!full || value.firstWaveCombos>=4) && Oracle(replay,true).first==value.firstWaveCombos &&
            route.backtracks<=options.backtrackLimit && route.attackAlternativePasses<=4;
        std::printf("4P Albert link acceptance: {\"board\":13,\"tier\":\"%s\",\"status\":%u,\"budgetMS\":%u,\"elapsedMS\":%u,"
            "\"firstCombo\":%u,\"fire\":%u,\"rows\":%u,\"hearts\":%u,\"heartGuides\":%u,\"path\":[",
            full ? "full" : "attack",unsigned(status),options.milliseconds,route.elapsedMS,value.firstWaveCombos,
            value.largestGroups[0],value.rowGroups[0],value.firstWaveHeartOrbs,route.heartThreeGuidePasses);
        for (unsigned i=0;i<route.count;++i) std::printf("%s%u",i ? "," : "",unsigned(route.cells[i]));
        std::printf("]}\n");
        Check(accepted,
            full ? "Albert board 13 preserves the eight-link, shield and three hearts in the bounded search" :
                "Albert board 13 attack tier recovers the eight-link with hearts before pure Combo fallback");
    }
}

static void FourRecordedHeartSolverTests() {
    FourDainHeartSolverTests();
    FourAlbertLongMatchRecoveryTests();
    struct RecordedBoard {
        unsigned generation,hp,budgetMS,longColor;
        uint8_t types[30];
        std::vector<unsigned> enhanced;
        bool run1=false;
    };
    const RecordedBoard boards[]{
        {83,3089,396,1,{0,4,5,5,2,1, 3,4,5,0,1,5, 1,1,2,1,2,2, 2,0,1,3,1,0, 0,3,5,1,5,0},{2,3,8,26,28}},
        {85,1491,398,4,{4,2,0,4,4,3, 3,2,5,4,4,2, 4,0,5,5,2,3, 2,2,1,4,4,0, 0,3,5,3,5,0},{8,14,15,26,28}},
        {88,2711,396,0,{0,4,0,2,5,2, 3,0,5,4,4,0, 0,4,3,1,0,0, 1,2,2,0,3,2, 0,3,5,3,2,3},{4,8,26}},
        {53,1427,396,1,{4,2,1,2,1,0, 1,3,0,5,5,1, 4,5,0,1,4,3, 1,2,5,1,2,5, 3,0,5,3,0,1},{10,13,23},true}
    };
    for (const auto &record:boards) {
        PHOrbSnapshot s{}; auto &b=s.board; b.width=6; b.height=5; b.minErase=3;
        std::copy_n(record.types,30,b.types);
        for (unsigned i=0;i<30;++i) b.tokens[i]=i+1;
        for (unsigned i:record.enhanced) b.enhancement[i]=1031127695;
        s.automation.valid=s.automation.hpKnown=true; s.automation.hp=record.hp; s.automation.maximumHP=10000;
        s.assistRecovery.valid=s.assistRecovery.heartFourKnown=true; s.assistRecovery.heartFourProviders=10;
        auto o=PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
        o.milliseconds=record.budgetMS; o.goals=Goals(PHOrbGoalMatch,63,1,8); o.attack=FourRecordedHeartAttack(record.run1);
        o.goals.items[o.goals.count++]={PHOrbGoalCombo,0,4,0}; o.goals.comboFirstWave=true;
        o.diagonal=o.thornComboPriority=o.allowPoisonWithHeartFour=o.allowThornsWithHeartMatch=true;
        const unsigned hearts=PHOrbFourPreferredHeartCount(s);
        o.activity.preferFirstWaveCombos=true; o.activity.preferHeartThree=hearts==3; o.activity.preferHeartFour=hearts==4;
        o.activity.preferLongMatchAttack=PHOrbLongMatchAttackPreferred(b,o.goals,o.attack.roster);
        Check(hearts==(record.generation==88 ? 3u : 4u) && !o.activity.preferLongMatchAttack && o.steps==48 && o.beam==512,
            "recorded low-HP search uses the actual heart supply, roster, budget and gesture limits");

        uint32_t damage=0; uint8_t contacts=0;
        if (record.generation==88) {
            // Replay evidence only. Neither the 24-step device path nor the
            // extra twelve swaps below is provided to the independent solve.
            const uint8_t cells[]{8,15,21,22,28,21,20,19,14,7,8,13,12,7,0,1,2,8,13,6,1,2,9,16,11,
                5,10,17,22,21,26,20,15,16,21,15,10};
            PHOrbRoute witness{}; witness.diagonal=true; std::copy_n(cells,std::size(cells),witness.cells);
            PHOrbEvaluation v{};
            for (unsigned steps:{24u,36u}) {
                witness.count=uint8_t(steps+1);
                Check(PHOrbEvaluateRoute(b,witness,o,v,damage,contacts) && v.goalsMet && v.hazardsSafe &&
                    v.largestGroups[0]==8 && v.heartMatches==unsigned(steps==36) && v.firstWaveCombos==(steps==36 ? 6 : 5),
                    "the recorded drag and its legal extension have distinct first-wave heart and Combo results");
            }
        }
        std::atomic_bool cancel{false}; PHOrbRoute route{}; PHOrbBoard replay{};
        PHOrbEvaluation v{};
        const auto status=PHOrbSolve(b,o,cancel,route);
        const bool valid=status==PHOrbSolveStatus::Solved && route.count>=2 && route.count<=o.steps+1 &&
            PHOrbReplay(&b,&route,route.count-1,&replay) && PHOrbEvaluateRoute(b,route,o,v,damage,contacts);
        const unsigned requiredCombo=hearts==3 ? 6 : 4;
        const bool accepted=valid && v.goalsMet && v.hazardsSafe && !damage && v.largestGroups[record.longColor]>=8 &&
            v.heartMatches && (hearts==3 || (v.firstWaveFourColors&32)) && v.firstWaveCombos>=requiredCombo &&
            Oracle(replay,true).first==v.firstWaveCombos;
        std::fprintf(accepted ? stdout : stderr,
            "4P generation %u status=%u firstCombo=%u heartGroups=%u heartFour=%u link=%u steps=%u elapsedMS=%u\n",
            record.generation,unsigned(status),unsigned(v.firstWaveCombos),unsigned(v.heartMatches),
            unsigned((v.firstWaveFourColors & 32) != 0),unsigned(v.largestGroups[record.longColor]),
            route.count ? unsigned(route.count-1) : 0u,unsigned(route.elapsedMS));
        Check(accepted,"recorded 4P solve finds the low-HP first-wave heart group with its eight-link and Combo target");
        if (record.run1) {
            std::printf("4P Albert acceptance: {\"generation\":%u,\"firstCombo\":%u,\"heartFour\":%s,\"link\":%u,\"budgetMS\":%u,\"elapsedMS\":%u,\"heartFourGuidePasses\":%u,\"path\":[",
                record.generation,v.firstWaveCombos,(v.firstWaveFourColors&32) ? "true" : "false",
                v.largestGroups[record.longColor],record.budgetMS,route.elapsedMS,route.heartFourGuidePasses);
            for (unsigned i=0;i<route.count;++i) std::printf("%s%u",i ? "," : "",unsigned(route.cells[i]));
            std::printf("]}\n");
        }
    }

    // Recorded 0.5.100 run 2 (8030/4, leader 9006657):
    // - Board 6 (gen 64, 8 Fire + 7 Heart, preferLongMatchAttack=false): failed
    //   with goals-unmet before supplied-colour row rescue was added.
    // - Board 12 (gen 85, 9 Wood + 5 Heart, HP 2920): retains heart-four while
    //   allowing long-match alternatives to improve output.
    // - Board 13 (gen 87, 8 Fire + 6 Heart, HP 794): missed heart-four when the
    //   retained base route had only one heart triple (heartMatches==1).
    {
        PHOrbAttackObjective attack{};
        auto &r=attack.roster; r.known=true; r.signature=7669734072832482509ULL; r.colors=31;
        for (unsigned i=0;i<5;++i) {
            auto &m=r.members[i];
            m.four=m.ell=m.tee=m.cross=m.square=m.link12=1;
            m.combo7=m.combo10=m.combo14=m.combo15=1;
            std::fill_n(m.rainbow,3,1.0); std::fill_n(m.paired,3,1.0); std::fill_n(m.column,5,1.0);
        }
        r.members[0].number=6657; r.members[0].attribute[2]=1050; r.members[0].attribute[3]=1000.0/3;
        r.members[0].combo7=r.members[0].combo14=4; r.members[0].square=12.25;
        r.members[1].number=2393; r.members[1].attribute[1]=1000; r.members[1].attribute[4]=1000.0/3;
        r.members[1].square=12.25;
        r.members[2].number=2237; r.members[2].attribute[2]=1000; r.members[2].attribute[4]=1000.0/3;
        r.members[2].combo7=r.members[2].combo14=2;
        r.members[3].number=1947; r.members[3].attribute[0]=1000; r.members[3].attribute[3]=1000.0/3;
        r.members[3].four=1.7; r.members[3].ell=2.2; r.members[3].rainbow[1]=4.5;
        r.members[4].number=6158; r.members[4].attribute[2]=1100;
        r.members[4].four=1.7; r.members[4].rainbow[1]=4.5;
        r.rowBonus[1]=r.rowBonus[2]=0.6;
        attack.four[0]=attack.four[2]=attack.four[3]=1;

        struct Run2Board {
            unsigned board,hp,longColor;
            bool preferHeartFour;
            uint8_t types[30];
        };
        const Run2Board run2Boards[]{
            {6,9914,0,false,{0,0,2,4,0,0, 5,3,2,5,3,5, 0,5,3,3,5,2, 4,2,2,0,5,0, 1,5,4,1,0,1}},
            {12,2920,2,true,{1,4,2,5,5,1, 4,2,4,0,4,3, 2,3,0,2,0,4, 5,4,2,5,0,2, 2,2,4,4,5,2}},
            {13,794,0,true,{0,4,3,0,5,2, 1,0,0,1,5,2, 4,2,5,0,3,0, 3,1,1,4,0,1, 5,2,0,5,5,3}},
        };
        for (const auto &rec:run2Boards) {
            PHOrbBoard b{}; b.width=6; b.height=5; b.minErase=3;
            std::copy_n(rec.types,30,b.types);
            for (unsigned i=0;i<30;++i) b.tokens[i]=i+1;
            auto o=PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
            o.milliseconds=396;
            o.diagonal=o.thornComboPriority=o.allowPoisonWithHeartFour=o.allowThornsWithHeartMatch=true;
            o.goals=Goals(PHOrbGoalMatch,63,1,8);
            o.goals.items[o.goals.count++]={PHOrbGoalCombo,0,4,0};
            o.goals.comboFirstWave=true;
            o.attack=attack;
            o.activity.preferFirstWaveCombos=true;
            o.activity.preferHeartFour=rec.preferHeartFour;
            o.activity.preferLongMatchAttack=PHOrbLongMatchAttackPreferred(b,o.goals,o.attack.roster);
            Check(o.activity.preferLongMatchAttack==(rec.board==12),
                "0.5.100 run 2 boards enable long-match output only when the supplied colour has a long-match awakening");
            std::atomic_bool cancel{false}; PHOrbRoute route{}; PHOrbBoard replay{};
            PHOrbEvaluation v{}; uint32_t damage=0; uint8_t contacts=0;
            const auto status=PHOrbSolve(b,o,cancel,route);
            const bool valid=status==PHOrbSolveStatus::Solved && route.count>=2 && route.count<=49 &&
                PHOrbReplay(&b,&route,route.count-1,&replay) && PHOrbEvaluateRoute(b,route,o,v,damage,contacts);
            const bool accepted=valid && v.goalsMet && v.hazardsSafe && !damage &&
                v.largestGroups[rec.longColor]>=8 && v.firstWaveCombos>=4 &&
                (!rec.preferHeartFour || (v.firstWaveFourColors&32)) &&
                Oracle(replay,true).first==v.firstWaveCombos;
            std::fprintf(accepted ? stdout : stderr,
                "4P 0.5.100 run2 board %u status=%u firstCombo=%u heartFour=%u link=%u atk=%.1f steps=%u elapsedMS=%u\n",
                rec.board,unsigned(status),unsigned(v.firstWaveCombos),unsigned((v.firstWaveFourColors&32)!=0),
                unsigned(v.largestGroups[rec.longColor]),v.attackBaseline,
                route.count ? unsigned(route.count-1) : 0u,unsigned(route.elapsedMS));
            Check(accepted,"0.5.100 run 2 recorded board solves its eight-link, four-Combo and low-HP heart-four within 396 ms");
        }
    }
}
