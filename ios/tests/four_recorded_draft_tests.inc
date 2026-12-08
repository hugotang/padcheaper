// Full fixed IDs, attributes, three effective awakenings and skill effects
// from the 0.5.88 phone log (d115f63e) and matching raw fixed-variant records.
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
static void FourRecordedDraftTests() {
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
    Check(PHFourChoose(s)==1,"recorded Dain three-colour coverage no longer lets a fifth colour dominate compatible awakenings");
    const auto base=PHFourComposition(s,0);
    auto &healer=s.candidates[2]; healer=RecordedFourCard(10000101,8,8,104,0,0,1001,0,0,0,4,true);
    healer.skill.healPercent=50;
    const auto enabled=PHFourComposition(s,4);
    s.autoHealingPreference=false;
    Check(enabled.healingSkill>PHFourComposition(s,4).healingSkill && enabled.awakenings>base.awakenings,
        "usable healing and a first heart-four provider receive distinct draft utility without granting a skill intent");
}
