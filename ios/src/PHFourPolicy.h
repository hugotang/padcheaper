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
    if (s.variant==16)
        return !s.scene && !s.requestedScene && s.category==11 && s.menu==260 && s.requestedMenu==260;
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
static inline bool PHFourSameCandidates(const PHFourState &a,const PHFourState &b) {
    for (unsigned i=0;i<5;++i) if (a.candidates[i].id!=b.candidates[i].id) return false;
    return true;
}
static inline bool PHFourSamePage(const PHFourState &a,const PHFourState &b) {
    return a.valid && b.valid && PHFourSameFrame(a.frame,b.frame) && a.page==b.page &&
        a.scene==b.scene && a.requestedScene==b.requestedScene && a.impl==b.impl &&
        a.phase==b.phase && a.menu==b.menu && a.requestedMenu==b.requestedMenu &&
        a.handler==b.handler && a.window==b.window && a.serial==b.serial && a.input==b.input &&
        a.category==b.category && a.variant==b.variant && a.dungeon==b.dungeon && a.floor==b.floor &&
        a.data==b.data && a.modal==b.modal && a.modalKind==b.modalKind && a.seat==b.seat &&
        a.draftPhase==b.draftPhase && a.draftStep==b.draftStep && a.clock==b.clock &&
        a.timerActive==b.timerActive && a.hostFlags==b.hostFlags && a.leader==b.leader &&
        a.draftSourceKnown==b.draftSourceKnown && a.roundIndex==b.roundIndex &&
        a.matchSeed==b.matchSeed && a.matchDungeon==b.matchDungeon && a.floorList==b.floorList &&
        a.durationLowerBound==b.durationLowerBound &&
        PHFourSameCandidates(a,b) &&
        !std::memcmp(a.selected,b.selected,sizeof(a.selected));
}
static inline bool PHFourPickReceipt(const PHFourState &a,const PHFourState &b,uint32_t id) {
    if (!id || a.seat!=b.seat || a.data!=b.data || a.dungeon!=b.dungeon || a.floor!=b.floor ||
        a.menu!=b.menu || !PHFourDraftRole(a) || !PHFourDraftRole(b) ||
        a.input!=b.input || a.variant!=b.variant || !a.draftSourceKnown || !b.draftSourceKnown ||
        a.roundIndex!=b.roundIndex || a.matchSeed!=b.matchSeed || a.floorList!=b.floorList ||
        a.matchDungeon!=b.matchDungeon || (b.page==PHFourDraft && !PHFourSameCandidates(a,b)) ||
        a.leader!=b.leader || !PHFourSameFrame(a.frame,b.frame)) return false;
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
static inline bool PHFourSameMatch(const PHOrbSnapshot &a,const PHOrbSnapshot &b) {
    const auto &x=a.multiplayer,&y=b.multiplayer;
    return a.valid && b.valid && a.present && b.present && !b.multiplayerDisabled &&
        PHBattleSameIdentity(&a.identity,&b.identity) && a.inputManager==b.inputManager &&
        x.known && y.known && x.kind==PHOrbMultiplayerFour && y.kind==PHOrbMultiplayerFour &&
        x.teamCount==4 && y.teamCount==4 && x.localSeat<4 && x.localSeat==y.localSeat &&
        x.viewTeam==x.localSeat && y.viewTeam==y.localSeat &&
        x.clockKnown && y.clockKnown && x.clockStart && x.clockStart==y.clockStart;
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
static inline unsigned PHFourAwakening(const PHFourCandidate &c,unsigned id) {
    unsigned n=0;
    const unsigned normal[]={27,60,78,48,43,61,79,80,81},plus[]={96,108,110,109,107,111,112,113,114};
    for (unsigned value:c.awakenings) {
        if (value==id || (id>=22 && id<=26 && value==id+94)) ++n;
        for (unsigned i=0;i<9;++i) if (id==normal[i] && value==plus[i]) n+=2;
    }
    return n;
}
// A bounded draft heuristic, not predicted damage or event points. Score all
// remaining combinations so one attractive card cannot discard colour/provider
// coverage needed by the fixed leader. Unknown preferences use coverage only.
static inline int PHFourChoose(const PHFourState &s) {
    const unsigned selected=PHFourSelected(s);
    if (selected>=4 || s.preference.awakeningCount>32) return -1;
    for (uint32_t id:s.selected) if (id) {
        unsigned found=0; for (const auto &c:s.candidates) found+=c.id==id;
        if (found!=1) return -1; // No reroll/unknown selected-card fallback.
    }
    int best=-1; double bestScore=-1e100;
    for (unsigned mask=1;mask<32;++mask) {
        if (unsigned(__builtin_popcount(mask))!=4-selected) continue;
        unsigned colors=s.leaderCard.colors, providers[32]{}; double score=0; bool valid=true;
        auto add=[&](const PHFourCandidate &c) {
            colors|=c.colors;
            for (unsigned j=0;j<s.preference.awakeningCount;++j) providers[j]+=PHFourAwakening(c,s.preference.awakenings[j]);
            if (!c.known) return;
            score+=.25*PHFourAwakening(c,19)+.5*PHFourAwakening(c,53);
            if (s.preference.combo>=7) score+=2*PHFourAwakening(c,43);
            if (s.preference.combo>=10) score+=3*PHFourAwakening(c,61);
            if (s.preference.exact==4) score+=2*PHFourAwakening(c,27);
            if (s.preference.exact==5) score+=2*(PHFourAwakening(c,60)+PHFourAwakening(c,78))+3*PHFourAwakening(c,126);
            if (s.preference.length>=6) for (unsigned col=0;col<5;++col) if (c.colors&(1u<<col)) score+=PHFourAwakening(c,22+col);
            if ((s.preference.length>=6 && s.preference.length<=9) || s.preference.exact==9) score+=3*PHFourAwakening(c,48);
            if (s.preference.length>=6 || s.preference.exact>=12) score+=4*PHFourAwakening(c,82);
            if (s.preference.colorCount>=3 && s.preference.colorCount<=5) score+=2*PHFourAwakening(c,76+s.preference.colorCount);
        };
        add(s.leaderCard);
        for (unsigned i=0;i<5;++i) {
            const auto &c=s.candidates[i];
            bool held=false; for (uint32_t id:s.selected) held|=id && id==c.id;
            if (held) add(c);
            if (!(mask&(1u<<i))) continue;
            if (!c.id || !c.selectable || held) { valid=false; break; }
            add(c);
        }
        if (!valid) continue;
        score+=__builtin_popcount(colors)*4;
        if (s.preference.known) {
            const unsigned covered=unsigned(__builtin_popcount(colors&s.preference.colors));
            score+=10000*std::min(covered,unsigned(s.preference.colorCount));
            for (unsigned j=0;j<s.preference.awakeningCount;++j) score+=providers[j] ? 10000 : 0;
        }
        if (score>bestScore) { bestScore=score; best=__builtin_ctz(mask); }
    }
    return best;
}
