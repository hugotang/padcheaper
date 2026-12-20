// Fixed IDs, attributes, three effective awakenings and skill effects from
// the phone offers and matching fixed-variant records.
static PHFourCandidate RecordedFourCard(uint32_t id,uint8_t colors,uint8_t primary,
    uint16_t a,uint16_t b,uint16_t c,uint32_t skill,uint8_t board,uint8_t generated,
    uint8_t combos,uint16_t cooldown,bool automatic) {
    PHFourCandidate out{}; out.id=id; out.colors=colors; out.primaryColor=primary;
    out.known=out.selectable=true; out.awakenings[0]=a; out.awakenings[1]=b; out.awakenings[2]=c;
    out.skill.id=skill; out.skill.known=true; out.skill.boardColors=board; out.skill.generatedColors=generated;
    out.skill.combos=combos; out.skill.cooldown=cooldown; out.skill.converts=board || generated;
    out.skill.recoveryCompatible=automatic;
    return out;
}
static void HoldRecordedFourCard(PHFourState &s,unsigned index) {
    const unsigned slot=PHFourSelected(s);
    s.held[slot]=s.candidates[index]; s.selected[slot]=s.held[slot].id;
    s.candidates[index].selectable=false;
}
static void FourDainDraftTests() {
    // 72adf0e0, 0.5.97 run 1. Each offer is scored with only earlier HOLDs.
    PHFourState s{}; s.leader=9014198; s.autoConversionPreference=s.autoHealingPreference=true;
    s.preference.known=true; s.preference.colors=31; s.preference.colorCount=3;
    s.preference.exact=5; s.preference.exactColors=63;
    s.preference.requiredColorCounts[63]=1; s.preference.requiredColorCounts[31]=3;
    s.leaderCard=RecordedFourCard(s.leader,8,8,126,78,60,52011,0,40,0,6,true);
    s.leaderCard.skill.generationSlots[3]=s.leaderCard.skill.generationSlots[5]=15;
    s.leaderCard.skill.consumedColors=23;
    s.candidates[0]=RecordedFourCard(10012779,1,1,56,56,126,52015,0,1,0,6,true);
    s.candidates[1]=RecordedFourCard(10002393,18,2,109,117,104,36061,0,0,0,6,false);
    s.candidates[1].skill.attackPercent=200; s.candidates[1].skill.attackColors=18;
    s.candidates[2]=RecordedFourCard(10003511,20,4,56,60,45,43564,36,0,3,6,true);
    s.candidates[3]=RecordedFourCard(10012782,8,8,56,126,45,52024,0,8,0,6,true);
    s.candidates[4]=RecordedFourCard(10002239,20,16,120,125,43,43746,0,16,0,5,true);
    s.candidates[4].skill.healPercent=20; s.candidates[4].skill.consumedColors=40;
    Check(PHFourChoose(s)==4,"Dain keeps the 20% heal covering wood and dark");
    HoldRecordedFourCard(s,4);
    Check(PHFourChoose(s)==1,"water and the first heart-four holder outrank an optional fire T");
    HoldRecordedFourCard(s,1);
    Check(PHFourChoose(s)==-2,"retain both first-offer members through refresh");

    s.offerIndex=1;
    s.candidates[0]=RecordedFourCard(10005991,17,1,56,45,60,36050,0,0,0,6,false);
    s.candidates[1]=RecordedFourCard(10003510,6,2,56,60,45,43561,34,0,3,6,true);
    s.candidates[2]=RecordedFourCard(10001346,12,4,109,118,104,36062,0,0,0,6,false);
    s.candidates[2].skill.attackPercent=200; s.candidates[2].skill.attackColors=12;
    s.candidates[3]=RecordedFourCard(10002943,24,8,27,80,56,43644,63,0,0,3,true);
    s.candidates[4]=RecordedFourCard(10004740,24,16,109,119,120,46319,0,24,0,4,true);
    s.candidates[4].skill.generationSlots[3]=s.candidates[4].skill.generationSlots[4]=9;
    const auto shuffle=PHFourMemberFit(s,s.candidates[3],31);
    Check(shuffle.autoSkill==0 && shuffle.manualSkill>0,"six-colour shuffle lacks an exact-five inventory projection");
    auto shortGroup=s; shortGroup.preference.exact=3;
    Check(PHFourMemberFit(shortGroup,s.candidates[3],31).autoSkill>0,
        "the six-colour shuffle still supplies the three-orb inventory guaranteed for each colour");
    Check(PHFourChoose(s)==0,"Polowne supplies the missing fire attribute without automatic skill credit");
    HoldRecordedFourCard(s,0);
    Check(PHFourChoose(s)==-2,"keep a slot for the final native offer");

    s.offerIndex=2;
    s.candidates[0]=RecordedFourCard(10001947,9,1,27,80,60,43640,29,0,0,5,true);
    s.candidates[1]=RecordedFourCard(10002711,10,2,27,80,56,43641,31,0,0,6,true);
    s.candidates[2]=RecordedFourCard(10002237,20,4,118,123,43,43740,0,4,0,5,true);
    s.candidates[2].skill.healPercent=20; s.candidates[2].skill.consumedColors=33;
    s.candidates[3]=RecordedFourCard(10000812,10,8,56,78,60,36048,0,0,0,4,false);
    s.candidates[3].skill.known=false; s.candidates[3].skill.partial=true;
    s.candidates[3].skill.attackColors=8; s.candidates[3].skill.attackPercent=200;
    s.candidates[4]=RecordedFourCard(10001949,18,16,27,80,78,43646,27,0,0,5,true);
    Check(PHFourChoose(s)==2 && PHFourComposition(s,4).healingSkill>PHFourComposition(s,0).healingSkill,
        "Dain retains five attacking colours and picks a second 20% heal over alternate five-orb shapes");
    s.preference.exactColors=8;
    Check(PHFourMemberFit(s,s.candidates[3],31).awakenings==4,
        "a named light five gives full weight to one compatible shape");
}
static void FourAlbertPatternDraftTests() {
    // 63bd4414, 0.5.98 run 1. The extra avatar is independent of the offers.
    PHFourState s{}; s.leader=9006657; s.autoConversionPreference=s.autoHealingPreference=true;
    s.preference.known=true; s.preference.length=8; s.preference.lengthColors=63;
    s.preference.requiredColorCounts[63]=1; s.preference.combo=4;
    s.leaderCard=RecordedFourCard(s.leader,12,4,109,43,43,43628,0,4,0,6,true);
    s.leaderCard.skill.generationSlots[2]=9;
    s.candidates[0]=RecordedFourCard(10012779,1,1,56,56,126,52015,0,1,0,6,true);
    s.candidates[1]=RecordedFourCard(10004413,2,2,27,27,80,36051,63,0,0,8,true);
    s.candidates[2]=RecordedFourCard(10006158,4,4,27,80,56,43645,31,0,0,3,true);
    s.candidates[3]=RecordedFourCard(20004013,24,8,56,109,119,46322,0,8,0,6,true);
    s.candidates[3].skill.generationSlots[3]=18;
    s.candidates[4]=RecordedFourCard(10003903,24,16,61,125,124,43658,24,0,0,6,true);
    const double leader=PHFourComposition(s,0).autoSkill;
    const double backup=PHFourComposition(s,8).autoSkill-leader;
    Check(leader>0 && backup>0 && backup<leader && PHFourChoose(s)==3,
        "46322 backs up the leader's wood generator and takes the first HOLD");
    auto manual=s; manual.autoConversionPreference=false;
    Check(!PHFourComposition(manual,8).autoSkill && PHFourComposition(manual,8).manualSkill>leader,
        "the conversion switch covers both the fixed leader and perimeter converter");
    HoldRecordedFourCard(s,3);
    Check(PHFourChoose(s)==1,"the second HOLD retains the water attacker");
    HoldRecordedFourCard(s,1);
    Check(PHFourChoose(s)==-2,"refresh after two confirmed members");

    s.offerIndex=1;
    s.candidates[0]=RecordedFourCard(10003509,3,1,56,60,45,43558,33,0,3,6,true);
    s.candidates[1]=RecordedFourCard(10002236,18,2,117,122,43,43737,0,2,0,5,true);
    s.candidates[1].skill.consumedColors=36; s.candidates[1].skill.healPercent=20;
    s.candidates[2]=RecordedFourCard(10003414,6,4,56,79,78,36052,0,0,0,5,false);
    s.candidates[3]=RecordedFourCard(10000812,10,8,56,78,60,36048,0,0,0,4,false);
    s.candidates[3].skill.known=false; s.candidates[3].skill.partial=true;
    s.candidates[3].skill.attackColors=8; s.candidates[3].skill.attackPercent=200;
    s.candidates[4]=RecordedFourCard(10001949,18,16,27,80,78,43646,27,0,0,5,true);
    Check(PHFourChoose(s)==1,"two eight-link sources leave room for the 20 percent heal in offer two");
    HoldRecordedFourCard(s,1);
    Check(PHFourChoose(s)==-2,"keep one slot for the final offer");

    s.offerIndex=2;
    s.candidates[0]=RecordedFourCard(10003747,5,1,56,104,78,36055,45,0,0,4,false);
    s.candidates[1]=RecordedFourCard(10003510,6,2,56,60,45,43561,34,0,3,6,true);
    s.candidates[2]=RecordedFourCard(10012781,4,4,56,56,126,52021,0,4,0,6,true);
    s.candidates[3]=RecordedFourCard(10003522,12,8,124,123,45,46323,0,44,0,4,true);
    s.candidates[3].skill.generationSlots[2]=s.candidates[3].skill.generationSlots[3]=12;
    s.candidates[3].skill.generationSlots[5]=6; s.candidates[3].skill.consumedColors=19;
    s.candidates[4]=RecordedFourCard(10002239,20,16,120,125,43,43746,0,16,0,5,true);
    s.candidates[4].skill.healPercent=20; s.candidates[4].skill.consumedColors=40;
    Check(PHFourChoose(s)==0,"the final offer adds fire coverage and the first heart-four awakening");
}
static void FourRecordedDraftTests() {
    FourDainDraftTests();
    FourAlbertPatternDraftTests();
    {
        // a85ec684, 0.5.96: the three offers selected a single converter and
        // three manual attack boosts, passing a 20% heal in every offer.
        PHFourState a{}; a.preference.known=true; a.preference.length=8; a.preference.lengthColors=63;
        a.preference.requiredColorCounts[63]=1; a.preference.combo=4;
        a.autoConversionPreference=a.autoHealingPreference=true;
        a.leaderCard=RecordedFourCard(9006657,12,4,109,43,43,43628,0,4,0,6,true);
        a.leaderCard.skill.generationSlots[2]=9;
        a.candidates[0]=RecordedFourCard(10002235,9,1,116,121,43,43734,0,1,0,5,true);
        a.candidates[0].skill.healPercent=20; a.candidates[0].skill.consumedColors=34;
        a.candidates[1]=RecordedFourCard(10012780,2,2,56,56,126,52018,0,2,0,6,true);
        a.candidates[2]=RecordedFourCard(10001346,12,4,109,118,104,36062,0,0,0,6,false);
        a.candidates[2].skill.attackPercent=200; a.candidates[2].skill.attackColors=12;
        a.candidates[3]=RecordedFourCard(10002943,24,8,27,80,56,43644,63,0,0,3,true);
        a.candidates[4]=RecordedFourCard(10004740,24,16,109,119,120,46319,0,24,0,4,true);
        a.candidates[4].skill.generationSlots[3]=a.candidates[4].skill.generationSlots[4]=9;
        Check(PHFourComposition(a,0).autoSkill>0 && PHFourChoose(a)==2,
            "the fixed leader supplies wood and the first wood heart-four provider is retained");
        HoldRecordedFourCard(a,2);
        const auto generator=PHFourMemberFit(a,a.candidates[4],31);
        const auto shuffle=PHFourMemberFit(a,a.candidates[3],31);
        Check(shuffle.manualSkill>0 && shuffle.autoSkill==0,
            "43644 six-colour reshuffle cannot conservatively supply Albert's eight-link");
        Check(generator.autoSkill>shuffle.autoSkill &&
            generator.autoSkill>PHFourMemberFit(a,a.candidates[1],31).autoSkill && PHFourChoose(a)==4,
            "nine light and dark generation better covers the link than six-colour shuffle or one row");
        HoldRecordedFourCard(a,4);
        Check(PHFourChoose(a)==-2,"keep two first-offer members through refresh");
        a.offerIndex=1;
        a.candidates[0]=RecordedFourCard(10012779,1,1,56,56,126,52015,0,1,0,6,true);
        a.candidates[1]=RecordedFourCard(10002393,18,2,109,117,104,36061,0,0,0,6,false);
        a.candidates[1].skill.attackPercent=200; a.candidates[1].skill.attackColors=18;
        a.candidates[2]=RecordedFourCard(10002237,20,4,118,123,43,43740,0,4,0,5,true);
        a.candidates[2].skill.healPercent=20; a.candidates[2].skill.consumedColors=33;
        a.candidates[3]=RecordedFourCard(10012782,8,8,56,126,45,52024,0,8,0,6,true);
        a.candidates[4]=RecordedFourCard(10012783,16,16,56,126,45,52027,0,16,0,6,true);
        Check(PHFourChoose(a)==2,"wood heal-convert fills the missing recovery role in offer two");
        a.autoHealingPreference=false;
        Check(!PHFourComposition(a,4).healingSkill && PHFourChoose(a)==1,
            "turning off healing removes its automatic-use credit from the same offer");
        a.autoHealingPreference=true;
        HoldRecordedFourCard(a,2);
        Check(PHFourChoose(a)==-2,"the first healer remains held into the third offer");
        a.offerIndex=2;
        a.candidates[0]=RecordedFourCard(10002392,3,1,109,116,104,36060,0,0,0,6,false);
        a.candidates[0].skill.attackPercent=200; a.candidates[0].skill.attackColors=3;
        a.candidates[1]=RecordedFourCard(10001829,10,2,27,78,56,36056,30,0,0,4,false);
        a.candidates[1].skill.known=false; a.candidates[1].skill.partial=true;
        a.candidates[2]=RecordedFourCard(10003414,6,4,56,79,78,36052,0,0,0,5,false);
        a.candidates[3]=RecordedFourCard(10002238,10,8,119,124,43,43743,0,8,0,5,true);
        a.candidates[3].skill.healPercent=20; a.candidates[3].skill.consumedColors=48;
        a.candidates[4]=RecordedFourCard(10002396,24,16,109,120,104,36064,0,0,0,6,false);
        a.candidates[4].skill.attackPercent=200; a.candidates[4].skill.attackColors=24;
        const auto held=PHFourComposition(a,0),pair=PHFourComposition(a,8);
        Check(PHFourChoose(a)==3 && pair.healingSkill>held.healingSkill && pair.healingSkill<2*held.healingSkill,
            "light heal-convert adds a second cooldown while retaining the first heart-four holder");
        a.preference.lengthColors=1; a.preference.requiredColorCounts[1]=1;
        Check(PHFourChoose(a)==0,"a required fire link keeps the fire square and row at full weight");
    }
    {
        // 8831d8f0, Albert's first offer. A long group accepts hearts or any
        // attacking colour, and the four-Combo shield is a separate clause.
        PHFourState a{}; a.preference.known=true; a.preference.length=8; a.preference.lengthColors=63;
        a.preference.requiredColorCounts[63]=1; a.preference.combo=4;
        a.autoConversionPreference=a.autoHealingPreference=true;
        a.leaderCard=RecordedFourCard(9006657,12,4,109,43,43,0,0,0,0,0,false);
        a.candidates[0]=RecordedFourCard(10003509,3,1,56,60,45,43558,33,0,3,6,true);
        a.candidates[1]=RecordedFourCard(10002711,10,2,27,80,56,43641,31,0,0,6,true);
        a.candidates[2]=RecordedFourCard(10001346,12,4,109,118,104,36062,0,0,0,6,false);
        a.candidates[2].skill.attackColors=12; a.candidates[2].skill.attackPercent=200;
        a.candidates[3]=RecordedFourCard(10002943,24,8,27,80,56,43644,63,0,0,3,true);
        auto &healer=a.candidates[4]; healer=RecordedFourCard(10002239,20,16,120,125,43,43746,0,16,0,5,true);
        healer.skill.healPercent=20; healer.skill.consumedColors=40;
        auto withoutCombo=a.candidates[0]; withoutCombo.skill.combos=0;
        Check(PHFourMemberFit(a,withoutCombo,31).autoSkill>0 &&
            PHFourMemberFit(a,a.candidates[0],31).autoSkill>PHFourMemberFit(a,withoutCombo,31).autoSkill,
            "43558's fire-heart board still supplies an eight-link with the Combo adjustment");
        Check(PHFourChoose(a)==2,"Albert first keeps the recorded wood attacker with an effective heart-four awakening");
        a.selected[0]=a.candidates[2].id; a.held[0]=a.candidates[2];
        Check(PHFourMemberFit(a,healer,31).healingSkill>0 && PHFourChoose(a)==4,
            "Albert's next HOLD can cover 20-percent healing alongside the first heart-four provider");
        auto fire=RecordedFourCard(10002235,9,1,116,121,43,43734,0,1,0,5,true);
        auto light=RecordedFourCard(10002238,10,8,119,124,43,43743,0,8,0,5,true);
        fire.skill.healPercent=light.skill.healPercent=20; fire.skill.consumedColors=34; light.skill.consumedColors=48;
        Check(PHFourMemberFit(a,fire,31).healingSkill>0 && PHFourMemberFit(a,light,31).healingSkill>0,
            "the second and third offers' fire and light heal-converts also retain an any-colour long group");
        a.preference.requiredColorCounts[8]=1;
        Check(!PHFourMemberFit(a,healer,31).healingSkill,"a separate required light shape survives aggregation with the wildcard clause");
        a.preference.requiredColorCounts[8]=0; a.preference.colors=31; a.preference.colorCount=5;
        Check(!PHFourMemberFit(a,healer,31).healingSkill,"consuming light still conflicts with a five-attacking-colour condition");
    }
    PHFourState s{}; s.preference.known=true; s.preference.combo=6; s.autoConversionPreference=true;
    s.leader=9010744; s.leaderCard=RecordedFourCard(9010744,16,16,43,43,43,0,0,0,0,0,false);
    s.candidates[0]=RecordedFourCard(10012779,1,1,56,56,126,52015,0,1,0,6,true);
    s.candidates[1]=RecordedFourCard(10012780,2,2,56,56,126,52018,0,2,0,6,true);
    s.candidates[2]=RecordedFourCard(10006158,4,4,27,80,56,43645,31,0,0,3,true);
    s.candidates[3]=RecordedFourCard(10002395,10,8,109,119,104,36063,0,0,0,6,false);
    s.candidates[3].skill.attackColors=10; s.candidates[3].skill.attackPercent=200;
    s.candidates[4]=RecordedFourCard(10004740,24,16,109,119,120,46319,0,24,0,4,true);
    const int first=PHFourChoose(s);
    Check(first==3,"recorded first offer retains the first effective heart-four provider");
    s.candidates[3].awakenings[2]=0;
    const int withoutHearts=PHFourChoose(s);
    Check(withoutHearts==2 || withoutHearts==4,
        "without a heart-four provider the recorded first offer retains a compatible dark-preserving converter");
    s.candidates[3].awakenings[2]=104;
    if (first<0 || first>=5) return;
    s.selected[0]=s.candidates[first].id; s.held[0]=s.candidates[first];
    const int second=PHFourChoose(s);
    Check(second==2 || second==4,"the second HOLD complements heart-four recovery with a dark-preserving conversion");
    s.offerIndex=1;
    s.candidates[0]=RecordedFourCard(10003747,5,1,56,104,78,36055,45,0,0,4,false);
    s.candidates[1]=RecordedFourCard(10002711,10,2,27,80,56,43641,31,0,0,6,true);
    s.candidates[2]=RecordedFourCard(10003511,20,4,56,60,45,43564,36,0,3,6,true);
    s.candidates[3]=RecordedFourCard(10002943,24,8,27,80,56,43644,63,0,0,3,true);
    s.candidates[4]=RecordedFourCard(10012783,16,16,56,126,45,52027,0,16,0,6,true);
    Check(PHFourChoose(s)>=0,"combined utility can retain a useful second-offer member below the old individual thresholds");
    s.selected[0]=0; s.held[0]={}; s.offerIndex=2;
    s.candidates[0]=RecordedFourCard(10003509,3,1,56,60,45,43558,33,0,3,6,true);
    s.candidates[1]=RecordedFourCard(10003510,6,2,56,60,45,43561,34,0,3,6,true);
    s.candidates[2]=RecordedFourCard(10002594,20,4,27,80,56,36057,63,0,0,5,true);
    s.candidates[3]=RecordedFourCard(10003522,12,8,124,123,45,46323,0,44,0,4,true);
    s.candidates[3].skill.consumedColors=19; // 12 wood + 12 light + 6 hearts consume the eligible board.
    s.candidates[4]=RecordedFourCard(10000814,17,16,56,78,60,36049,0,0,0,4,false);
    s.candidates[4].skill.known=false; s.candidates[4].skill.partial=true;
    s.candidates[4].skill.attackColors=16; s.candidates[4].skill.attackPercent=200;
    const auto yamato=PHFourMemberFit(s,s.candidates[0],31),rag=PHFourMemberFit(s,s.candidates[2],31);
    Check(yamato.autoSkill>0 && rag.skill>yamato.skill && rag.autoSkill>0,
        "known conversion plus Combo receives recovery utility while removal of Nelle's dark attack remains penalized");
    Check(PHFourMemberFit(s,s.candidates[3],31).skill<0,
        "a full-board generation that removes dark also loses compatibility credit");
    Check(PHFourChoose(s)==2,"third offer starts with dark-preserving Ragnarok instead of a two-colour skill that removes the leader attack");
    s.preference.colors=31; s.preference.colorCount=4;
    const double firstAuto=PHFourComposition(s,4).autoSkill-PHFourComposition(s,0).autoSkill;
    s.candidates[3]=s.candidates[2]; s.candidates[3].id=10002943;
    const double secondAuto=PHFourComposition(s,12).autoSkill-PHFourComposition(s,4).autoSkill;
    Check(firstAuto>0 && secondAuto>0 && secondAuto<firstAuto,"duplicate conversion recovery has diminishing value for an orb-condition leader");
    s.autoConversionPreference=false;
    Check(PHFourComposition(s,4).autoSkill==0,"disabled Auto recovery cannot receive automatic-use credit");
    s={}; s.preference.known=true; s.preference.combo=8; s.autoConversionPreference=true;
    s.leaderCard=RecordedFourCard(9012829,6,2,56,56,60,0,0,0,0,0,false);
    auto andromeda=RecordedFourCard(10003510,6,2,56,60,45,43561,34,0,3,6,true);
    const auto understood=PHFourMemberFit(s,andromeda,6);
    andromeda.skill.recoveryCompatible=false;
    Check(understood.autoSkill>0 && understood.skill>PHFourMemberFit(s,andromeda,6).skill,
        "recorded eight-Combo leader gains usable Andromeda compound utility rather than manual-only credit");
    s={}; s.preference.known=true; s.preference.colors=31; s.preference.colorCount=3;
    s.preference.exact=5; s.preference.exactColors=63; s.autoConversionPreference=s.autoHealingPreference=true;
    s.leaderCard=RecordedFourCard(9014198,8,8,0,0,0,0,0,0,0,0,false);
    s.selected[0]=10005991; s.held[0]=RecordedFourCard(10005991,17,1,0,0,0,0,0,0,0,0,false);
    s.selected[1]=10012780; s.held[1]=RecordedFourCard(10012780,2,2,56,56,126,52018,0,2,0,6,true);
    s.offerIndex=1;
    s.candidates[0]=RecordedFourCard(10003511,20,4,56,60,45,43564,36,0,3,6,true);
    s.candidates[1]=RecordedFourCard(10000814,17,16,56,78,60,36049,0,0,0,4,false);
    s.candidates[1].skill.known=false; s.candidates[1].skill.partial=true;
    s.candidates[1].skill.attackColors=16; s.candidates[1].skill.attackPercent=200;
    Check(PHFourMemberFit(s,s.candidates[0],31).awakenings==4.0/3 && PHFourMemberFit(s,s.candidates[1],31).awakenings==4.0/3,
        "two permitted attributes give the same five-orb share to an L or a choice between L and cross");
    Check(PHFourChoose(s)==1,"recorded Dain three-colour coverage no longer lets a fifth colour dominate compatible awakenings");
    const auto base=PHFourComposition(s,0);
    auto &healer=s.candidates[2]; healer=RecordedFourCard(10000101,8,8,104,0,0,1001,0,0,0,4,true);
    healer.skill.healPercent=50;
    const auto enabled=PHFourComposition(s,4);
    s.autoHealingPreference=false;
    Check(enabled.healingSkill>PHFourComposition(s,4).healingSkill && enabled.awakenings>base.awakenings,
        "usable healing and a first heart-four provider receive distinct draft utility without granting a skill intent");
    {
        // 0.5.99 run 3 (8030/3, fixed leader Gravis 9012803): offer 2 retains a
        // strong fourth member instead of forcing a blind refresh into offer 3.
        PHFourState g{}; g.leader=9012803; g.autoConversionPreference=g.autoHealingPreference=true;
        g.preference.known=true; g.preference.colors=5; g.preference.colorCount=2;
        g.preference.length=3; g.preference.lengthColors=63;
        g.preference.requiredColorCounts[1]=1; g.preference.requiredColorCounts[4]=1;
        g.preference.requiredColorCounts[63]=1;
        g.leaderCard=RecordedFourCard(g.leader,5,4,27,56,45,43627,5,0,0,6,true);
        g.candidates[0]=RecordedFourCard(10012779,1,1,56,56,126,52015,0,1,0,6,true);
        g.candidates[1]=RecordedFourCard(10003510,6,2,56,60,45,43561,34,0,3,6,true);
        g.candidates[2]=RecordedFourCard(10001346,12,4,109,118,104,36062,0,0,0,6,false);
        g.candidates[2].skill.attackPercent=200; g.candidates[2].skill.attackColors=12;
        g.candidates[3]=RecordedFourCard(20004013,24,8,56,109,119,46322,0,8,0,6,true);
        g.candidates[3].skill.generationSlots[3]=18;
        g.candidates[4]=RecordedFourCard(10012783,16,16,56,126,45,52027,0,16,0,6,true);
        Check(PHFourChoose(g)==2,"Gravis offer 1 first retains the wood heart-four holder");
        HoldRecordedFourCard(g,2);
        Check(PHFourChoose(g)==3,"Gravis offer 1 second retains the light/dark coverage member");
        HoldRecordedFourCard(g,3);
        Check(PHFourChoose(g)==-2,"Gravis offer 1 still refreshes after two picks");

        g.offerIndex=1;
        g.candidates[0]=RecordedFourCard(10002392,3,1,109,116,104,36060,0,0,0,6,false);
        g.candidates[0].skill.attackPercent=200; g.candidates[0].skill.attackColors=3;
        g.candidates[1]=RecordedFourCard(10004413,2,2,27,27,80,36051,63,0,0,8,true);
        g.candidates[2]=RecordedFourCard(10003511,20,4,56,60,45,43564,36,0,3,6,true);
        g.candidates[3]=RecordedFourCard(10002238,10,8,119,124,43,43743,0,8,0,5,true);
        g.candidates[3].skill.healPercent=20; g.candidates[3].skill.consumedColors=48;
        g.candidates[4]=RecordedFourCard(10002239,20,16,120,125,43,43746,0,16,0,5,true);
        g.candidates[4].skill.healPercent=20; g.candidates[4].skill.consumedColors=40;
        Check(PHFourChoose(g)==4,"Gravis offer 2 first picks the CD5 20% healer");
        HoldRecordedFourCard(g,4);
        Check(PHFourChoose(g)==3,
            "Gravis offer 2 finishes early with the second CD5 20% healer instead of discarding it for offer 3");
        // 0.5.99 run 2 offer 2: 10002594 (+2.60, CD5 6-color shuffle + dark coverage)
        // also clears the 2.5 early-finish bar instead of refreshing to offer 3.
        g.candidates[1]=RecordedFourCard(10012779,1,1,56,56,126,52015,0,1,0,6,true);
        g.candidates[3]=RecordedFourCard(10002594,20,4,27,80,56,36057,63,0,0,5,true);
        g.held[1]=RecordedFourCard(10003414,6,4,56,79,78,36052,0,0,0,5,false); g.selected[1]=10003414;
        g.held[2]=RecordedFourCard(10002235,9,1,116,121,43,43734,0,1,0,5,true); g.selected[2]=10002235;
        g.held[2].skill.healPercent=20; g.held[2].skill.consumedColors=34;
        Check(PHFourChoose(g)==3,
            "Gravis run 2 offer 2 finishes early with the CD5 6-color shuffle covering dark");
        // Without strong fourth-slot candidates, offer 2 still refreshes to offer 3.
        g.candidates[3]=RecordedFourCard(10012783,16,16,56,126,45,52027,0,16,0,6,true);
        Check(PHFourChoose(g)==-2,"mediocre offer 2 remainders below threshold still refresh into offer 3");
    }
}
