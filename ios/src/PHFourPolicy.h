#pragma once
#include "PHFourSession.h"
#include <algorithm>
#include <cmath>
#include <cstring>

static inline bool PHFourSameFrame(PHBattleFrame a, PHBattleFrame b) {
    return a.header==b.header && a.player==b.player && a.epoch==b.epoch && b.ready && b.enabled;
}
static inline unsigned PHFourSelected(const PHFourState &s) {
    unsigned n=0; for (uint32_t id:s.selected) n+=id!=0; return n;
}
static inline bool PHFourDraftMenu(uint32_t menu) { return menu==261 || menu==262; }
static inline bool PHFourDraftRole(const PHFourState &s) {
    // Both entries dispatch to the same draft handler. Its constructor sets
    // flag 2 only for menu261; menu262 receives the native match-start event.
    return PHFourDraftMenu(s.menu) && s.requestedMenu==s.menu &&
        bool(s.hostFlags&2u)==(s.menu==261);
}
// Passive only: native host/queue identity is checked separately from the
// shuffled floor and leader, which are not final during phases 0..6.
static inline PHFourWait PHFourPassiveWait(const PHFourState &s) {
    if (!s.valid || !s.stable || !s.inputQuiet || !s.hostKnown || !s.eventSourceKnown ||
        s.page!=PHFourMatching || s.scene || s.requestedScene || s.phase!=18 || !PHFourDraftRole(s) ||
        s.variant!=23 || s.category!=11 || s.seat>=4 || s.roundIndex || PHFourSelected(s) ||
        s.globalModal || s.globalOverlay>=0 ||
        (s.hostFlags&(0x20u|0x40u|0x100u|0x200u|0x400u)) || (s.implFlags&0x340u) ||
        (s.request!=-1 && s.request!=93) || s.draftPhase>6 || s.draftStep>5) return PHFourWaitNone;
    // 0x10034DA98 builds 24/25/26 for the three Auto Match layouts;
    // 0x10034A100 closes them when phase 1 begins. No acknowledgement tap.
    if (s.modal || s.modalKind)
        return s.modal && s.modalOwned && s.modalKind>=24 && s.modalKind<=26 && s.draftPhase<=1 ?
            PHFourWaitPlayers : PHFourWaitNone;
    return s.draftPhase<=1 ? PHFourWaitPlayers : PHFourWaitIntro;
}
static inline bool PHFourIntroFromQueue(const PHFourState &queue,const PHFourState &s) {
    return PHFourPassiveWait(s)!=PHFourWaitNone && PHFourSameFrame(queue.frame,s.frame) &&
        queue.input==s.input && queue.impl==s.impl && queue.variant==23 &&
        queue.menu==267 && queue.requestedMenu==267 && queue.category==11 && queue.floor==1 &&
        queue.dungeon==s.dungeon && s.matchDungeon==s.dungeon && s.floorList;
}
static inline bool PHFourSameIntro(const PHFourState &a,const PHFourState &b) {
    return PHFourSameFrame(a.frame,b.frame) && a.input==b.input && a.impl==b.impl &&
        a.handler==b.handler && a.window==b.window && a.serial==b.serial && a.data==b.data && a.seat==b.seat &&
        a.menu==b.menu && PHFourDraftRole(a) && PHFourDraftRole(b) &&
        a.variant==b.variant && a.dungeon==b.dungeon && a.eventSourceKnown && b.eventSourceKnown &&
        a.matchDungeon==b.matchDungeon && a.roundIndex==b.roundIndex &&
        // Native message 47 can replace the provisional seed/list at match
        // start (0x1003A0550 -> 0x10039ECB4). Freeze them once intro begins.
        (a.draftPhase<=1 || (a.matchSeed==b.matchSeed && a.floorList==b.floorList));
}
// JP 23.6.1: lobby 260/16 --9627--> overview 267/23 --> draft 261 or262 /23.
// 9625 enters Room Match (266/16). A lobby variant is not match authority.
static inline bool PHFourRoute(const PHFourState &s) {
    // The lobby constructor sets variant16 but leaves the previous category.
    // Action9627 assigns category11 together with variant23/menu267.
    // Capture still verifies the lobby dispatch, owner, callback and controls.
    if (s.variant==16)
        return !s.scene && !s.requestedScene && s.menu==260 && s.requestedMenu==260;
    if (s.variant!=23 || s.scene>1 || s.requestedScene>1) return false;
    if (s.scene || s.requestedScene) return true; // Bound draft/battle checked by the session.
    if (s.category!=11) return false;
    return (s.menu==260 && s.requestedMenu==267 && s.phase==17) ||
        (s.menu==267 && (s.requestedMenu==267 || (s.phase==17 && PHFourDraftMenu(s.requestedMenu)))) ||
        (PHFourDraftMenu(s.menu) && s.requestedMenu==s.menu);
}
static inline uint16_t PHFourButtonID(PHFourAction action,const PHFourState &s) {
    if (!PHFourRoute(s) || s.scene || s.requestedScene || s.phase!=18 || s.menu!=s.requestedMenu) return 0;
    if (action==PHFourOpen && s.page==PHFourLobby && s.menu==260 && s.variant==16) return 9627;
    if (PHFourDraftRole(s) && s.variant==23) {
        if (action==PHFourRefresh && s.canRefresh) return 9720;
        if (action==PHFourFinishDraft && s.canFinishDraft) return 9720;
        if (action==PHFourAcceptDraft && s.canAcceptDraft) return s.modalKind==39 ? 9721 : 9722;
        if (action==PHFourStart && s.canStart) return 9708;
    }
    if (s.menu!=267 || s.variant!=23) return 0;
    return action==PHFourFind && s.page==PHFourOverview ? 41 :
        action==PHFourConfirm && s.page==PHFourQueueConfirm ? 42 : 0;
}
static inline bool PHFourNetworkWait(PHFourAction action,const PHFourState &sent,const PHFourState &s) {
    if (!s.valid || s.blocked || !s.inputQuiet || !PHFourSameFrame(sent.frame,s.frame) ||
        s.input!=sent.input || s.impl!=sent.impl || s.scene || s.requestedScene ||
        !PHFourRoute(s) || s.variant!=23 || sent.variant!=23 || s.category!=11) return false;
    // Opening Auto Match is a direct menu transition, not Room Match's request86.
    if (action==PHFourConfirm)
        return s.dungeon==sent.dungeon && s.floor==sent.floor &&
            (s.menu==267 || PHFourDraftMenu(s.menu)) && (s.requestedMenu==267 || PHFourDraftMenu(s.requestedMenu)) &&
            (s.phase==59 || s.phase==60 || s.phase==42 || s.phase==43 || s.phase==35 || s.phase==25 || s.phase==26 || s.phase==17);
    return false;
}
static inline bool PHFourSameCard(const PHFourCandidate &x,const PHFourCandidate &y) {
    return x.id==y.id && x.colors==y.colors && x.primaryColor==y.primaryColor && x.known==y.known && x.skill.id==y.skill.id &&
        x.skill.signature==y.skill.signature && x.skill.known==y.skill.known && x.skill.partial==y.skill.partial &&
        x.skill.converts==y.skill.converts && x.skill.recoveryCompatible==y.skill.recoveryCompatible &&
        !std::memcmp(x.skill.generationSlots,y.skill.generationSlots,sizeof(x.skill.generationSlots)) &&
        x.skill.healFixed==y.skill.healFixed && x.skill.healPercent==y.skill.healPercent &&
        !std::memcmp(x.awakenings,y.awakenings,sizeof(x.awakenings));
}
static inline bool PHFourDraftDialog(const PHFourState &s) {
    return s.page==PHFourDraft && s.draftPhase==7 && s.draftStep==0 && PHFourSelected(s)==4 &&
        (s.implFlags&0x800u) && s.modal && s.modalOwned && (s.modalKind==39 || s.modalKind==40);
}
static inline bool PHFourSameCandidates(const PHFourState &a,const PHFourState &b) {
    for (unsigned i=0;i<5;++i) {
        if (!PHFourSameCard(a.candidates[i],b.candidates[i])) return false;
    }
    return true;
}
static inline bool PHFourDraftIdentity(const PHFourState &a,const PHFourState &b) {
    for (unsigned i=0;i<4;++i) if (a.selected[i] && a.selected[i]==b.selected[i] &&
        !PHFourSameCard(a.held[i],b.held[i])) return false;
    return PHFourSameFrame(a.frame,b.frame) && a.data==b.data && a.seat==b.seat && a.variant==b.variant &&
        a.menu==b.menu && PHFourDraftRole(a) && PHFourDraftRole(b) && a.handler==b.handler &&
        a.window==b.window && a.serial==b.serial && a.input==b.input && a.impl==b.impl &&
        a.dungeon==b.dungeon && a.floor==b.floor && a.leader==b.leader && PHFourSameCard(a.leaderCard,b.leaderCard) &&
        a.preference.signature==b.preference.signature &&
        a.draftSourceKnown && b.draftSourceKnown && a.roundIndex==b.roundIndex &&
        a.matchSeed==b.matchSeed && a.matchDungeon==b.matchDungeon && a.floorList==b.floorList;
}
static inline bool PHFourRefreshTransition(const PHFourState &a,const PHFourState &b) {
    if (!PHFourDraftIdentity(a,b) || a.offerIndex>=2 || b.page!=PHFourDraft || b.draftPhase!=7 ||
        std::memcmp(a.selected,b.selected,sizeof(a.selected)) || PHFourSelected(b)>=4) return false;
    return b.offerIndex==a.offerIndex ? PHFourSameCandidates(a,b) : b.offerIndex==a.offerIndex+1;
}
static inline bool PHFourRefreshReceipt(const PHFourState &a,const PHFourState &b) {
    return PHFourRefreshTransition(a,b) && b.offerIndex==a.offerIndex+1 && b.interactive &&
        b.timerActive && b.clock && b.clock!=a.clock && b.durationLowerBound-b.elapsed>1 &&
        !PHFourSameCandidates(a,b);
}
static inline bool PHFourActionReady(PHFourAction action,const PHFourState &s) {
    return !s.blocked && s.inputQuiet && (action==PHFourRefresh ? s.canRefresh : action==PHFourStart ? s.canStart :
        action==PHFourFinishDraft ? s.canFinishDraft : action==PHFourAcceptDraft ? s.canAcceptDraft : s.interactive);
}
static inline bool PHFourSamePage(const PHFourState &a,const PHFourState &b) {
    if (!PHFourSameCard(a.leaderCard,b.leaderCard)) return false;
    for (unsigned i=0;i<4;++i) if (!PHFourSameCard(a.held[i],b.held[i])) return false;
    return a.valid && b.valid && PHFourSameFrame(a.frame,b.frame) && a.page==b.page &&
        a.scene==b.scene && a.requestedScene==b.requestedScene && a.impl==b.impl &&
        a.phase==b.phase && a.menu==b.menu && a.requestedMenu==b.requestedMenu &&
        a.handler==b.handler && a.window==b.window && a.serial==b.serial && a.input==b.input &&
        a.category==b.category && a.variant==b.variant && a.dungeon==b.dungeon && a.floor==b.floor &&
        a.data==b.data && a.modal==b.modal && a.modalKind==b.modalKind && a.seat==b.seat &&
        a.draftPhase==b.draftPhase && a.draftStep==b.draftStep && a.clock==b.clock &&
        a.timerActive==b.timerActive && a.hostFlags==b.hostFlags && a.leader==b.leader &&
        a.implFlags==b.implFlags && a.offerIndex==b.offerIndex && a.preference.signature==b.preference.signature &&
        a.canRefresh==b.canRefresh && a.canStart==b.canStart && a.readyToStart==b.readyToStart &&
        a.canFinishDraft==b.canFinishDraft && a.canAcceptDraft==b.canAcceptDraft &&
        a.localFlags==b.localFlags && a.refreshX==b.refreshX && a.refreshY==b.refreshY &&
        a.startX==b.startX && a.startY==b.startY &&
        !std::memcmp(a.participants,b.participants,sizeof(a.participants)) &&
        !std::memcmp(a.readyMembers,b.readyMembers,sizeof(a.readyMembers)) &&
        a.draftSourceKnown==b.draftSourceKnown && a.roundIndex==b.roundIndex &&
        a.matchSeed==b.matchSeed && a.matchDungeon==b.matchDungeon && a.floorList==b.floorList &&
        a.durationLowerBound==b.durationLowerBound &&
        PHFourSameCandidates(a,b) &&
        !std::memcmp(a.selected,b.selected,sizeof(a.selected));
}
static inline bool PHFourPickReceipt(const PHFourState &a,const PHFourState &b,uint32_t id) {
    if (!id || !PHFourDraftIdentity(a,b) ||
        (b.page==PHFourDraft && (a.offerIndex!=b.offerIndex || !PHFourSameCandidates(a,b)))) return false;
    unsigned added=0;
    for (unsigned i=0;i<4;++i) {
        if (a.selected[i]==b.selected[i]) continue;
        if (a.selected[i] || b.selected[i]!=id || ++added>1) return false;
    }
    return added==1;
}
static inline bool PHFourDraftFromQueue(const PHFourState &queue,const PHFourState &draft) {
    // Auto Match queues floor 1; the host then chooses a native shuffled floor.
    // The reader independently confirms list[round] == floor and its dungeon.
    return PHFourSameFrame(queue.frame,draft.frame) && queue.input==draft.input &&
        queue.impl==draft.impl && queue.variant==23 && draft.variant==23 &&
        queue.menu==267 && queue.requestedMenu==267 && PHFourDraftRole(draft) &&
        queue.category==11 && draft.category==11 && queue.floor==1 &&
        queue.dungeon==draft.dungeon && draft.matchDungeon==draft.dungeon &&
        draft.draftSourceKnown && draft.floorList && draft.roundIndex==0;
}
static inline bool PHFourSameEntry(const PHOrbSnapshot &a,const PHOrbSnapshot &b) {
    const auto &x=a.multiplayer,&y=b.multiplayer;
    return a.valid && b.valid && a.present && b.present && !b.multiplayerDisabled &&
        PHBattleSameIdentity(&a.identity,&b.identity) && a.inputManager==b.inputManager &&
        x.known && y.known && x.kind==PHOrbMultiplayerFour && y.kind==PHOrbMultiplayerFour &&
        x.teamCount==4 && y.teamCount==4 && x.localSeat<4 && x.localSeat==y.localSeat &&
        x.viewTeam==x.localSeat && y.viewTeam==y.localSeat;
}
static inline bool PHFourSameMatch(const PHOrbSnapshot &a,const PHOrbSnapshot &b) {
    return PHFourSameEntry(a,b) && a.multiplayer.clockKnown && b.multiplayer.clockKnown &&
        a.multiplayer.clockStart && a.multiplayer.clockStart==b.multiplayer.clockStart;
}
static inline unsigned PHFourRevivalPhase(uint32_t phase) {
    return phase==32 ? 1 : phase==33 ? 2 : phase==26 ? 3 : phase==27 ? 4 : 0;
}
static inline bool PHFourRevivalContext(const PHOrbSnapshot &origin,const PHOrbSnapshot &current,bool terminalClock=false) {
    const auto &m=current.multiplayer;
    return PHFourSameEntry(origin,current) && origin.fourRevivalKnown && current.fourRevivalKnown &&
        current.wave==origin.wave && current.multiplayer.turnSerial==origin.multiplayer.turnSerial &&
        !current.dragged && PHInputIsQuiet(&current.input) &&
        !current.boardTransition && PHOrbMultiplayerLocalReady(&m) && !m.resolvePending && !m.finished &&
        m.countdownReady==1 && m.clockKnown && m.clockStart && (m.clockFlags&0x26u)==4u &&
        std::isfinite(m.remainingSeconds) && (terminalClock ? (m.remainingSeconds>=0 && m.remainingSeconds<=1) : m.remainingSeconds>1) &&
        m.remainingSeconds<=86400;
}
static inline bool PHFourRevivalClock(const PHOrbSnapshot &paused,const PHOrbSnapshot &current,double elapsed,bool terminalClock=false) {
    const auto &a=paused.multiplayer,&b=current.multiplayer;
    if (!PHFourRevivalContext(paused,current,terminalClock) || !(elapsed>=0 && elapsed<=20) ||
        (current.phase!=0 && current.phase!=2) || (a.clockFlags&0x36u)!=0x14u || (b.clockFlags&0x36u)!=4u ||
        current.fourRevivalSerial!=paused.fourRevivalSerial+1 || !std::isfinite(a.remainingSeconds) || a.remainingSeconds<=1)
        return false;
    // Native clamps the 30-second deduction at zero. Positive residual time
    // still has to fit both bounds; only a new board with >1 s may resume.
    const double remaining=a.remainingSeconds-30;
    if (b.remainingSeconds==0) return terminalClock && remaining<=0;
    if (remaining<=0 || (!terminalClock && remaining<=1)) return false;
    return b.remainingSeconds<=remaining+.15 && b.remainingSeconds>=remaining-elapsed-.15;
}
static inline bool PHFourNewBoard(const PHOrbSnapshot &submitted,const PHOrbSnapshot &current,bool resolved) {
    if (!resolved || !PHFourSameMatch(submitted,current) || !PHOrbCanPreview(&current) || current.moves ||
        current.dragged || current.multiplayer.resolvePending) return false;
    // A confirmed native resolve -> idle edge permits an identical colour
    // layout. Colour inequality alone must never authorize another gesture.
    return current.wave>=submitted.wave && current.multiplayer.turnSerial>=submitted.multiplayer.turnSerial;
}
static inline bool PHFourReleased(const PHOrbSnapshot &held,const PHOrbSnapshot &current) {
    return !current.dragged && PHFourSameMatch(held,current) &&
        current.wave>=held.wave && current.multiplayer.turnSerial>=held.multiplayer.turnSerial;
}
// JP23.6.1: phase 2 can start enemy effects in 8; their completion returns
// through 0 or 10/11 to 2. These states grant no input or new-board receipt.
static inline bool PHFourPassivePhase(uint32_t phase) {
    return phase==0 || phase==8 || phase==10 || phase==11;
}
static inline bool PHFourEnemyPending(const PHOrbSnapshot &state) {
    const auto &team=state.automation;
    return state.phase==2 && state.multiplayer.kind==PHOrbMultiplayerFour && team.valid &&
        (team.fourEnemyDueMask || team.fourEnemyFinishing);
}
static inline bool PHFourWaitContext(const PHOrbSnapshot &origin,const PHOrbSnapshot &current) {
    const auto &m=current.multiplayer;
    return PHFourSameMatch(origin,current) && PHOrbSameTurn(&origin,&current) && current.fourWaitReady &&
        !current.moves && !current.dragged && PHInputIsQuiet(&current.input) &&
        PHOrbMultiplayerLocalReady(&m) && !m.resolvePending && !m.finished && m.countdownReady==1 &&
        (m.clockFlags&0x36u)==4u && std::isfinite(m.remainingSeconds) && m.remainingSeconds>1 && m.remainingSeconds<=86400;
}
static inline bool PHFourWaitRoster(const PHOrbSnapshot &origin,const PHOrbSnapshot &current) {
    if (!current.automation.valid || !current.automation.statusKnown || current.automation.busy ||
        !PHOrbSameLeaders(&origin,&current) || origin.automation.skillUses!=current.automation.skillUses) return false;
    for (unsigned i=0;i<6;++i) {
        const auto &a=origin.automation.members[i],&b=current.automation.members[i];
        if (a.active!=b.active || std::memcmp(a.nativeCatalogIDs,b.nativeCatalogIDs,sizeof(a.nativeCatalogIDs)) ||
            std::memcmp(a.sourceCatalogIDs,b.sourceCatalogIDs,sizeof(a.sourceCatalogIDs)) ||
            a.assistCatalogID!=b.assistCatalogID || a.temporaryID!=b.temporaryID || a.temporaryTurns!=b.temporaryTurns ||
            a.temporaryKnown!=b.temporaryKnown ||
            std::memcmp(a.skillStage,b.skillStage,sizeof(a.skillStage)) ||
            std::memcmp(a.skillLevel,b.skillLevel,sizeof(a.skillLevel)) ||
            std::memcmp(a.skillUses,b.skillUses,sizeof(a.skillUses))) return false;
    }
    return true;
}
static inline unsigned PHFourAwakening(const PHFourCandidate &c,unsigned id) {
    unsigned n=0;
    const unsigned normal[]={27,60,78,48,43,61,79,80,81},plus[]={96,108,110,109,107,111,112,113,114};
    for (unsigned value:c.awakenings) {
        if (value==id || (id>=22 && id<=26 && value==id+94)) ++n;
        for (unsigned i=0;i<9;++i) if (id==normal[i] && value==plus[i]) n+=2;
    }
    return n;
}
// Preference scores describe known activation compatibility, not predicted
// damage. Skill value describes compatibility; it grants no activation intent.
struct PHFourFit {
    double providers=0, awakenings=0, skill=0, coverage=0, attack=0, manualSkill=0, autoSkill=0, healingSkill=0;
    double total() const { return providers+awakenings+skill+coverage+attack; }
};
static inline unsigned PHFourLeaderAttackColors(const PHFourState &s) {
    return s.leaderCard.primaryColor ? s.leaderCard.primaryColor : s.leaderCard.colors;
}
static inline double PHFourLeaderAttackWeight(const PHFourState &s) {
    // A compatibility weight from the fixed variant's effective awakenings,
    // not ordinary encyclopedia data or a claim about final damage/4P score.
    const auto &c=s.leaderCard;
    return std::min(3.0,1+.5*PHFourAwakening(c,43)+.25*PHFourAwakening(c,61));
}
static inline const PHFourCandidate *PHFourHeld(const PHFourState &s,unsigned slot) {
    if (!s.selected[slot]) return nullptr;
    if (s.held[slot].id==s.selected[slot] && s.held[slot].known) return &s.held[slot];
    for (const auto &c:s.candidates) if (c.id==s.selected[slot] && c.known) return &c;
    return nullptr;
}
static inline PHFourFit PHFourMemberFit(const PHFourState &s,const PHFourCandidate &c,unsigned colors) {
    PHFourFit f{}; if (!c.known) return f;
    const auto &p=s.preference;
    const unsigned length=p.lengthColors&c.colors, exact=p.exactColors&c.colors;
    // 19 is move time, 53 its plus version; 21/56 are skill boosts.
    f.awakenings=.5*(PHFourAwakening(c,19)+2*PHFourAwakening(c,53));
    const bool rainbow=p.colorCount>=3;
    const unsigned attackColors=PHFourLeaderAttackColors(s);
    const double attackWeight=PHFourLeaderAttackWeight(s);
    if (c.colors&attackColors) f.attack=.3*attackWeight;
    const bool compact=!p.length || p.length<=6;
    f.awakenings+=(p.combo>=7 ? 3 : compact ? 2 : .5)*PHFourAwakening(c,43);
    f.awakenings+=(p.combo>=10 ? 5 : compact ? 1 : .25)*PHFourAwakening(c,61);
    if (p.combo>=15) f.awakenings+=8*PHFourAwakening(c,144);
    if (p.exact==4 && exact) f.awakenings+=4*PHFourAwakening(c,27);
    const unsigned ell=PHFourAwakening(c,60),cross=PHFourAwakening(c,78),tee=PHFourAwakening(c,126);
    const bool exactFive=p.exact==5 && exact;
    if (exactFive && !p.ellColors && !p.crossColors) {
        // One five-orb group has one shape. A dual-attribute member can
        // benefit from either of its colours among the permitted choices.
        const double share=double(__builtin_popcount(exact))/__builtin_popcount(p.exactColors);
        f.awakenings+=share*std::max({4*ell,4*cross,5*tee});
    } else {
        const bool leaderL=(p.ellColors&c.colors) || exactFive;
        f.awakenings+=(leaderL ? 4 : rainbow ? .3 : .8)*ell;
        if ((p.crossColors&c.colors) || exactFive) f.awakenings+=4*cross;
        f.awakenings+=(exactFive ? 5 : rainbow ? .5 : 1)*tee;
    }
    // A single wildcard link can be spent on only one colour. Keep the full
    // shape weight for a named colour and share it across alternatives.
    const double linkWeight=length ? 1.0/__builtin_popcount(p.lengthColors) : 0;
    const double exactWeight=exact ? 1.0/__builtin_popcount(p.exactColors) : 0;
    const double squareWeight=std::max(p.length>=6 && p.length<=9 ? linkWeight : 0,p.exact==9 ? exactWeight : 0);
    f.awakenings+=4*squareWeight*PHFourAwakening(c,48);
    f.awakenings+=6*std::max(p.length>=12 ? linkWeight : 0,p.exact>=12 ? exactWeight : 0)*PHFourAwakening(c,82);
    if (p.length>=6) for (unsigned col=0;col<5;++col) if (length&(1u<<col))
        f.awakenings+=2*linkWeight*PHFourAwakening(c,22+col);
    if (p.colorCount>=3 && p.colorCount<=5) for (unsigned n=3;n<=p.colorCount;++n)
        f.awakenings+=4*PHFourAwakening(c,76+n);
    if (!rainbow) for (unsigned n=3;n<=5;++n) if (unsigned(__builtin_popcount(colors&31))>=n)
        f.awakenings+=.75*PHFourAwakening(c,76+n);
    // Optional geometry has a cost on a 30-orb rainbow board. Credit it
    // modestly, instead of zeroing every awakening not named by the leader.
    if (!(p.exact==4 && exact)) f.awakenings+=(rainbow ? .6 : 1)*PHFourAwakening(c,27);
    if (!squareWeight) f.awakenings+=(rainbow ? .15 : .7)*PHFourAwakening(c,48);
    const auto &k=c.skill;
    if (k.known || k.partial) {
        const unsigned needed=p.colors|p.lengthColors|p.exactColors|p.ellColors|p.crossColors;
        // Each shape accepts any colour in its mask. The rainbow clause
        // separately requires its stated number of distinct attack colours.
        // Battle preparation checks the actual inventory and effect order.
        const unsigned possible=(k.boardColors ? k.boardColors : 63u)&~(k.consumedColors&~k.generatedColors);
        bool destroys=unsigned(__builtin_popcount(possible&p.colors))<p.colorCount ||
            (p.lengthColors && !(possible&p.lengthColors)) || (p.exactColors && !(possible&p.exactColors)) ||
            (p.ellColors && !(possible&p.ellColors)) || (p.crossColors && !(possible&p.crossColors));
        for (unsigned mask=1;mask<64 && !destroys;++mask) if (p.requiredColorCounts[mask])
            destroys=unsigned(__builtin_popcount(possible&mask))<p.requiredColorCounts[mask];
        if (!destroys) {
            double manual=std::min(2.0,k.timeTenths/10.0),conversion=0;
            const double comboValue=p.combo ? std::min(3.0,double(k.combos)) : 0;
            if ((needed|attackColors)&k.generatedColors) conversion+=1;
            // A six-colour shuffle can leave every colour below eight. A
            // two-colour shuffle or a nine-orb generator can supply a link.
            // Native exclusions and the resulting Combo still need a board.
            if (k.boardColors && ((needed|attackColors)&k.boardColors)) {
                const bool suppliesLink=p.length<=3 || (!(k.boardColors&~p.lengthColors) &&
                    30>(p.length-1)*__builtin_popcount(k.boardColors));
                // A multicolour shuffle projects three of each colour. The
                // minimum-link bound does not cover larger exact-size goals.
                if (suppliesLink && p.exact<=3) conversion+=2;
                else manual+=.5;
            }
            if (p.length>3) for (unsigned color=0;color<6;++color)
                if ((p.lengthColors&(1u<<color)) && k.generationSlots[color]>=p.length) {
                    conversion+=2;
                    break;
                }
            if (k.attackPercent>100 && (colors&k.attackColors)) manual+=std::min(2.0,(k.attackPercent-100)/100.0);
            const double discount=(k.known ? 1 : .5)/(1+k.cooldown/8.0);
            const bool recoveryGoal=p.known && (p.combo || p.colorCount || p.length || p.exact || p.ellColors || p.crossColors);
            if (recoveryGoal && k.recoveryCompatible && k.converts && k.known) f.autoSkill=(conversion+comboValue)*discount;
            else manual+=conversion+comboValue;
            f.manualSkill=manual*discount;
            if (k.known && k.recoveryCompatible && (k.healFixed || k.healPercent))
                f.healingSkill=(1+std::min(2.0,k.healPercent/10.0))*discount;
            f.skill=f.autoSkill+.25*f.manualSkill;
            // Meeting six Combo while removing the dark leader's attack is
            // not equivalent to a board that can activate its 7-Combo damage.
            const unsigned lost=k.boardColors ? attackColors&~k.boardColors :
                attackColors&k.consumedColors&~k.generatedColors;
            if (lost) f.skill-=attackWeight/(1+k.cooldown/8.0);
        } else f.skill=-2;
    }
    return f;
}
static inline PHFourFit PHFourComposition(const PHFourState &s,unsigned mask) {
    PHFourFit f{}; unsigned colors=s.leaderCard.colors,providers[32]{};
    if (s.preference.awakeningCount>32) return f;
    auto collect=[&](const PHFourCandidate &c) {
        colors|=c.colors;
        for (unsigned j=0;j<s.preference.awakeningCount;++j) providers[j]+=PHFourAwakening(c,s.preference.awakenings[j]);
    };
    collect(s.leaderCard);
    for (unsigned i=0;i<4;++i) if (auto c=PHFourHeld(s,i)) collect(*c);
    for (unsigned i=0;i<5;++i) if (mask&(1u<<i)) collect(s.candidates[i]);
    f.providers=10000*std::min(unsigned(__builtin_popcount(colors&s.preference.colors)),unsigned(s.preference.colorCount));
    for (unsigned j=0;j<s.preference.awakeningCount;++j) if (providers[j]) f.providers+=10000;
    // Required providers already dominate above. Extra colours retain backup
    // value, with diminishing returns for a three-colour leader.
    const unsigned covered=__builtin_popcount(colors&s.preference.colors&31);
    const unsigned required=s.preference.colorCount;
    f.coverage=.2*__builtin_popcount(colors&31);
    if (required>=3) for (unsigned n=required;n<covered;++n)
        f.coverage+=(required==4 ? 2.5 : n==required ? 1.5 : .75);
    double bestConversion=0,backupConversion=0,bestHealing=0,backupHealing=0; unsigned heartHolders=0;
    auto add=[&](const PHFourCandidate &c) {
        auto m=PHFourMemberFit(s,c,colors); f.awakenings+=m.awakenings; f.skill+=m.skill; f.attack+=m.attack;
        if (PHFourAwakening(c,29) || PHFourAwakening(c,104)) ++heartHolders;
        if (!s.autoHealingPreference) {
            f.manualSkill+=m.healingSkill; f.skill+=.25*m.healingSkill;
        } else {
            f.skill+=m.healingSkill; f.healingSkill+=m.healingSkill;
            backupHealing=std::max(backupHealing,std::min(bestHealing,m.healingSkill));
            bestHealing=std::max(bestHealing,m.healingSkill);
        }
        f.manualSkill+=m.manualSkill;
        if (!s.autoConversionPreference) {
            f.skill-=.75*m.autoSkill; f.manualSkill+=m.autoSkill;
        } else {
            f.autoSkill+=m.autoSkill;
            backupConversion=std::max(backupConversion,std::min(bestConversion,m.autoSkill));
            bestConversion=std::max(bestConversion,m.autoSkill);
        }
    };
    add(s.leaderCard);
    for (unsigned i=0;i<4;++i) if (auto c=PHFourHeld(s,i)) add(*c);
    for (unsigned i=0;i<5;++i) if (mask&(1u<<i)) add(s.candidates[i]);
    // A second source can cover the leader's cooldown on the next board.
    // Both categories count the best two at full and three-quarter value.
    const double redundant=.75*(f.autoSkill-bestConversion)-.5*backupConversion;
    f.skill-=redundant; f.autoSkill-=redundant;
    const double redundantHealing=.75*(f.healingSkill-bestHealing)-.5*backupHealing;
    f.skill-=redundantHealing; f.healingSkill-=redundantHealing;
    // One effective four-heart holder is useful; repeated holders must not
    // crowd out the leader's providers or the rest of the team's utility.
    if (heartHolders) f.awakenings+=2+.25*std::min(3u,heartHolders-1);
    return f;
}
// -2: deliberately retain space and request the next native offer; -1: invalid.
// The first offer retains at most two members; the second offer can finish the
// fourth slot early for a high-value or missing-provider candidate instead of
// discarding it for a blind third offer. The final offer fills all remaining
// slots, considering the full composition including prior HOLDs.
static inline int PHFourChoose(const PHFourState &s) {
    const unsigned selected=PHFourSelected(s);
    if (selected>=4 || s.offerIndex>2 || s.preference.awakeningCount>32) return -1;
    for (unsigned i=0;i<4;++i) if (s.selected[i] && !PHFourHeld(s,i)) return -1;
    if (s.offerIndex==0 && selected>=2) return -2;
    int best=-1; double bestScore=-1e100,bestMember=-1e100;
    const auto base=PHFourComposition(s,0);
    const double earlyThreshold=s.offerIndex==0 ? 1.75 : selected==3 ? 2.5 : 1.25;
    for (unsigned mask=1;mask<32;++mask) {
        if (unsigned(__builtin_popcount(mask))!=(s.offerIndex<2 ? 1 : 4-selected)) continue;
        bool valid=true; int first=-1; double strongest=-1e100;
        for (unsigned i=0;i<5;++i) if (mask&(1u<<i)) {
            const auto &c=s.candidates[i]; bool held=false;
            for (uint32_t id:s.selected) held|=id && id==c.id;
            if (!c.id || !c.known || !c.selectable || held) { valid=false; break; }
            auto fit=PHFourComposition(s,1u<<i);
            const double marginal=fit.total()-base.total();
            if (marginal>strongest) { strongest=marginal; first=int(i); }
        }
        if (!valid) continue;
        const auto fit=PHFourComposition(s,mask);
        if (s.offerIndex<2 && fit.providers<=base.providers &&
            (s.preference.colorCount<3 || fit.coverage-base.coverage<4) &&
            fit.total()-base.total()<earlyThreshold) continue;
        const double score=fit.total();
        if (score>bestScore || (score==bestScore && strongest>bestMember)) {
            bestScore=score; bestMember=strongest; best=first;
        }
    }
    return best<0 && s.offerIndex<2 ? -2 : best;
}
