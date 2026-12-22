// Result-only presentation controls, mapped from JP 23.7.0. No animation,
// rank, inventory or acquisition flags are written by the automation.
bool PresentationRead(PHStageState &s) {
    auto &p=s.presentation; p={};
    if (!PHStageBoundResultPhase(s.phase)) return true;
    const uintptr_t save=s.frame.header+PHSaveRVA;
    uint16_t mode=0, source=0; uint32_t multi=0;
    if (!Read(save+PHBattleSourceModeOffset,source) || source ||
        !Read(s.frame.header+PHBattleModeRVA,mode) || !PHStageEntryMode(s.category,mode) ||
        !Read(s.frame.header+PHBattleMultiplayerRVA,multi) || multi) return false;
    uint32_t resultFlags=0;
    if (!Read(s.impl+9964,resultFlags)) return false;
    p.rankSkipDone=(resultFlags&0x1000u)!=0;
    if (s.phase == 81 || s.phase == 83) {
        if (s.phase == 81 && PHStageRankSkipPhase(s.result) && !p.rankSkipDone) {
            float alpha=0, target=0;
            if (!Read(s.impl+PHStageRankSkipAlphaOffset,alpha) || !Read(s.impl+PHStageRankSkipAlphaOffset+4,target) ||
                !std::isfinite(alpha) || !std::isfinite(target) || alpha < 0 || alpha > 1 || target < 0 || target > 1) return false;
            p.rankSkipVisible=alpha == 1 && target == 1;
        }
        return true;
    }
    // 0x1004694AC supplies the current drop to 0x10022E998 with return87.
    // Gacha and other acquisition callers have different return routes.
    int16_t count=0, index=-1;
    uint32_t drop=0;
    if (!Read(s.impl+8012,p.returnPhase) || p.returnPhase != 87 ||
        !Read(save+PHStageDropCountOffset,count) || count <= 0 || count > PHStageMaxDrops ||
        !Read(s.impl+10036,index) || index < 0 || index >= count ||
        !Read(s.impl+PHStageDropInstanceOffset,p.instance) || !p.instance ||
        !Read(save+PHStageDropInstancesOffset+4u*unsigned(index),drop) || drop != p.instance ||
        !Read(s.impl+8444+40u*unsigned(index),p.catalog) || !p.catalog) return false;
    p.dropCount=uint16_t(count); p.dropIndex=uint16_t(index); p.known=true;
    if (s.phase != 117) return true;
    if (s.result == 1) {
        uint8_t ready=0, started=0, rarity=0; uint16_t number=0;
        float current=0, target=0, initial=0;
        if (!Read(s.impl+PHStageRevealActorOffset,p.actor) || !Range(p.actor,112) ||
            !Read(p.actor+88,number) || number != p.catalog || !Read(p.actor+86,rarity) || rarity > 20 ||
            !Read(p.actor+108,ready) || ready > 1 || !Read(p.actor+109,started) || started > 1 ||
            !Read(p.actor,initial) || !Read(p.actor+60,current) || !Read(p.actor+64,target) ||
            !std::isfinite(initial) || !std::isfinite(current) || !std::isfinite(target) ||
            initial < 0 || initial > 1 || current < 0 || current > 1 || target < 0 || target > 1) return false;
        p.revealStarted=started != 0;
        bool readyForTap=ready && initial == 1;
        if (!readyForTap && rarity >= 7) {
            // Rare egg cinematics use the acquisition singleton. Its owner
            // must still be this actor, and both native delays must finish.
            uintptr_t owner=0; float elapsed=0, delay=0, durations[3]{}, wait=0;
            const uintptr_t clock=s.frame.header+PHStageRevealClockRVA;
            if (!Read(s.frame.header+PHStageRevealOwnerRVA,owner) || owner != p.actor ||
                !Read(clock,elapsed) || !Read(clock+12,delay) ||
                !PHReadMemory(clock+40,durations,sizeof(durations)) || !Read(clock+56,wait) ||
                !std::isfinite(elapsed) || !std::isfinite(delay) || !std::isfinite(wait) ||
                elapsed < 0 || delay < 0 || wait < 0 || wait > 120) return false;
            float total=0;
            for (float duration : durations) {
                if (!std::isfinite(duration) || duration < 0 || duration > 120) return false;
                total+=duration;
            }
            // 0x1003DE734 forwards held to 0x1003DE99C. The rare
            // cinematic advances three native increments while held;
            // its final acknowledgement still needs a fresh began event.
            // Constructor/reset leaves elapsed0 for ordinary animation, even
            // for rare cards whose cinematic option is disabled. Require
            // positive native progress before granting the cinematic hold.
            p.revealHoldReady=total > 0 && elapsed > 0 && elapsed < total && !started && current == 0 && target == 0;
            readyForTap=total > 0 && elapsed >= total && delay >= wait;
        }
        p.revealReady=readyForTap && !started && current == 0 && target == 0;
    } else if (s.result == 3) {
        const uintptr_t detail=s.impl+PHStageDetailBaseOffset;
        uintptr_t record=0, modal=0, extra=0; uint32_t instance=0, recordID=0, tracking=0, flags=0, mode=0;
        uint16_t number=0; uint8_t owned=0; int8_t depth=0;
        float alpha=0, target=0, highlight=0, highlightTarget=0, expanded=0, expandedTarget=0;
        if (!Read(detail+PHStageDetailPhaseOffset,p.detailPhase) || !Read(detail+PHStageDetailInstanceOffset,instance) || instance != p.instance ||
            !Read(detail+PHStageDetailOwnedOffset,owned) || owned != 1 || !Read(detail+PHStageDetailModeOffset,mode) || mode != 1 ||
            !Read(detail+PHStageDetailRecordOffset,record) || !Range(record,72) ||
            !Read(record+8,recordID) || recordID != p.instance || !Read(record+16,number) || number != p.catalog ||
            !Read(detail+PHStageDetailModalOffset,modal) || !Read(detail+PHStageDetailExtraOffset,extra) || !Read(detail+PHStageDetailDepthOffset,depth) ||
            !Read(detail+PHStageDetailTrackingOffset,tracking) || !Read(detail+PHStageDetailFlagsOffset,flags) ||
            !Read(detail+420,alpha) || !Read(detail+424,target) ||
            !Read(detail+520,highlight) || !Read(detail+524,highlightTarget) ||
            !Read(detail+620,expanded) || !Read(detail+624,expandedTarget)) return false;
        for (float value : {alpha,target,highlight,highlightTarget,expanded,expandedTarget})
            if (!std::isfinite(value) || value < 0 || value > 2) return false;
        // A detail overlay/subview is not an acknowledgement of this reveal.
        if (modal || extra || depth || tracking || (flags&(2u|4u|0x10u))) s.blocked=true;
        p.detailReady=!s.blocked && p.detailPhase == 1 && alpha == 1 && target == 1 &&
            highlight == 0 && highlightTarget == 0 && expanded == 0 && expandedTarget == 0;
    } else if (s.result != 0 && s.result != 2) {
        s.blocked=true; // Additional orb-skin/reward menus require manual handling.
    }
    return true;
}
EntryLayout PresentationPoint(const PHStageState &s, PHStageAction action, bool begin, float *point) {
    uint16_t size[2]{};
    if (s.blocked || !Viewport(s.frame.header,size)) return EntryLayout::Invalid;
    if (action == PHStageRankSkip) {
        uint32_t flags=0, layout=0;
        if (s.phase != 81 || !PHStageRankSkipPhase(s.result) || !Read(s.impl+9964,flags) ||
            !Read(s.frame.header+PHStageLayoutRVA,layout)) return EntryLayout::Invalid;
        if (!s.presentation.rankSkipVisible || s.presentation.rankSkipDone) return EntryLayout::Waiting;
        if (begin ? (flags&7u)!=7u : (flags&7u)!=1u) return EntryLayout::Invalid;
        // Exact native 104x80 hit rectangle, adjusted for the current layout.
        point[0]=layout == 2 ? float(size[0])-52 : 588; point[1]=190;
    } else {
        if (s.phase != 117 || !s.presentation.known || s.presentation.returnPhase != 87) return EntryLayout::Invalid;
        if (action == PHStageMonsterReveal) {
            if (s.result != 1) return EntryLayout::Invalid;
            if (!s.presentation.revealReady) return EntryLayout::Waiting;
            // The egg itself accepts a began event anywhere after readiness.
            point[0]=float(size[0])*0.5f; point[1]=float(size[1])*0.5f;
        } else if (action == PHStageMonsterDismiss) {
            if (s.result != 3) return EntryLayout::Invalid;
            if (!s.presentation.detailReady) return EntryLayout::Waiting;
            // Native detail release closes from the art area below Y144.
            // Y256 is below lock/level controls (Y152..224), above awakening,
            // skill and status controls for the supported >=960 layout.
            if (size[1] < 960) return EntryLayout::Invalid;
            point[0]=float(size[0])*0.5f; point[1]=256;
        } else return EntryLayout::Invalid;
    }
    return point[0] >= 8 && point[0] <= size[0]-8 && point[1] >= 8 && point[1] <= size[1]-8 ?
        EntryLayout::Ready : EntryLayout::Invalid;
}
