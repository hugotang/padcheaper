#import "PHStageSession.h"
#import "PHTarget.h"
#import "PHInput.h"
#import <CoreFoundation/CoreFoundation.h>
#include "PHStagePolicy.h"
#include "PHClearRecord.h"
#include "PHStageGenerated.h"
#include "PHOrbGenerated.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace {
struct alignas(8) StageManager : std::array<uint8_t,PHOrbInputBytes> {};
template<class T> bool Read(uintptr_t p, T &v) { return PHReadMemory(p,&v,sizeof(v)); }
template<class T> void Store(uint8_t *p, T v) { std::memcpy(p,&v,sizeof(v)); }
void ClearStageTouches(StageManager &manager) {
    // Native draws may continue while pointer restoration is retried. Clear
    // BOTH private banks, including the previous-held latch at frame+219,
    // so neither stale held nor a derived release reaches a later page.
    // The native manager's configuration at2664 remains intact.
    std::fill_n(manager.data(),2664,0);
    Store<float>(manager.data()+2648,-1); Store<float>(manager.data()+2652,-1);
}
struct StageCalls {
    int (*stamina)(uintptr_t,uintptr_t,uintptr_t);
    int (*rectangle)(uintptr_t,uintptr_t,int16_t *,int);
    void (*scroll)(uintptr_t,int,int);
};
#if PH_STAGE_TESTS
StageCalls StageTestCalls{};
double StageTestInputTime=0;
#endif
double StageInputTime() {
#if PH_STAGE_TESTS
    return StageTestInputTime;
#else
    return NSProcessInfo.processInfo.systemUptime;
#endif
}
StageCalls Calls(uintptr_t header) {
#if PH_STAGE_TESTS
    (void)header; return StageTestCalls;
#else
    return {reinterpret_cast<int (*)(uintptr_t,uintptr_t,uintptr_t)>(header+PHStageStaminaRVA),
        reinterpret_cast<int (*)(uintptr_t,uintptr_t,int16_t *,int)>(header+PHStageButtonRectRVA),
        reinterpret_cast<void (*)(uintptr_t,int,int)>(header+PHStageScrollRVA)};
#endif
}
bool Range(uintptr_t p, size_t n) {
    return p && p <= UINTPTR_MAX - n && PHMemoryHasProtection(p,n,VM_PROT_READ|VM_PROT_WRITE,VM_PROT_EXECUTE);
}
bool Code(uintptr_t header, NSString **reason) {
    if (!PHValidateGuest(reinterpret_cast<const mach_header_64 *>(header),reason)) return false;
    for (const auto &guard : PHStageTextGuards) {
        uint8_t bytes[64];
        if (!PHAddressIsGuestCode(header+guard.rva,reinterpret_cast<const mach_header_64 *>(header)) ||
            !PHReadMemory(header+guard.rva,bytes,sizeof(bytes)) || std::memcmp(bytes,guard.bytes,sizeof(bytes))) {
            if (reason) *reason = @"本版原生樓層／結算程式校驗不符";
            return false;
        }
    }
    return true;
}
bool Window(uintptr_t window) {
    uint32_t flags = 0; float alpha = 0;
    return Range(window,488) && Read(window+344,flags) && Read(window+364,alpha) &&
        (flags & 1u) && !(flags & (2u|0x80u|0x4000000u)) && std::isfinite(alpha) && alpha >= 1;
}
bool Viewport(uintptr_t header, uint16_t *size) {
    return PHReadMemory(header+PHStageViewportRVA,size,4) && size[0]>=320 && size[0]<=2048 && size[1]>=640 && size[1]<=4096;
}
enum class EntryLayout { Invalid, Waiting, Ready };
// JP 23.7.0 uses the same label for the anchor drawn at 0x1002EB378
// and the hit-test centre at 0x1002EC864. Sprite 1758 belonged to 23.6.1.
constexpr unsigned EntryButtonSprite = 167, EntryLabelSprite = 1779;
constexpr int32_t EntryAction = 16390;
EntryLayout EntryRectangle(const PHStageState &s, int16_t *rect, NSString **reason) {
    // Menu77 draws part 16389. The input callback at 0x1002E93FC reads
    // handler+56 and hit-tests action 16390 directly via 0x100623CAC.
    uintptr_t impl=0, sprites=0, table=0; uint16_t size[2]{};
    int16_t anchor=0, button[2]{}, label[2]{}; float alpha=0, target=0;
    uint32_t layout=0; uint8_t tall=0;
    if (reason) *reason=@"無法讀取挑戰按鈕的原生版面";
    if (s.phase != 18 || s.menu != 77 || !s.interactive || !Read(s.handler+48,impl) || impl != s.impl ||
        !Read(s.handler+56,anchor) || !Read(s.handler+24,alpha) || !Read(s.handler+28,target) ||
        !std::isfinite(alpha) || !std::isfinite(target) || alpha < 0 || alpha > 1 || target != 1 ||
        !Viewport(s.frame.header,size) || !Read(s.frame.header+PHStageLayoutRVA,layout) ||
        !Read(s.frame.header+PHStageTallLayoutRVA,tall) || tall > 1) return EntryLayout::Invalid;
    if (anchor <= 0 || alpha != 1) {
        if (reason) *reason=@"等待潛入確認頁完成挑戰按鈕版面";
        return EntryLayout::Waiting;
    }
    if (!Read(s.frame.header+PHStageSpriteManagerRVA,sprites) || !Range(sprites,24) ||
        !Read(sprites+16,table) || !table || table > UINTPTR_MAX-(16u*EntryLabelSprite+12u) ||
        !PHReadMemory(table+16u*EntryButtonSprite+8u,button,sizeof(button)) ||
        !PHReadMemory(table+16u*EntryLabelSprite+8u,label,sizeof(label))) return EntryLayout::Invalid;
    if (button[0] < 32 || button[0] > 1024 || button[1] < 24 || button[1] > 512 ||
        label[1] <= 0 || label[1] > 512 || anchor >= size[1]) {
        if (reason) *reason=@"挑戰按鈕的原生尺寸或版面座標無效";
        return EntryLayout::Invalid;
    }
    // Mirror the native float arithmetic and truncation; no fixed screen tap.
    const int bottom=tall || (layout == 2 && size[1] > 960) ? int(size[1])-124 : 836;
    const float base=float(bottom-4);
    const int y=int(base-(base-(float(anchor)+float(label[1])*0.5f))*0.5f);
    rect[0]=int16_t(int(size[0]/2)-button[0]/2); rect[1]=int16_t(y-button[1]/2);
    rect[2]=button[0]; rect[3]=button[1];
    if (rect[0] < 0 || rect[1] < 0 || rect[0]+rect[2] > size[0] || rect[1]+rect[3] > size[1]) {
        if (reason) *reason=@"挑戰按鈕的原生點擊區域超出畫面";
        return EntryLayout::Invalid;
    }
    return EntryLayout::Ready;
}
bool Deck(PHStageState &s, uintptr_t save) {
    uint16_t count = 0;
    return Read(save+PHMusicSelectedDeckOffset,s.deck) && Read(save+PHMaxDecksOffset,count) &&
        count && count <= 32 && s.deck < count &&
        PHReadMemory(save+PHPrimaryDecksOffset+96u*s.deck,s.deckBytes,sizeof(s.deckBytes)) &&
        Read(save+PHStageOwnHelperOffset+96u*s.deck,s.helper);
}
bool StaminaInputs(uintptr_t header, uint16_t dungeon) {
    // The native effective-cost getter follows the event hash and reads the
    // server clock. Bound those indirect inputs before invoking it.
    uintptr_t clock=0, events=0, check=0; uint8_t synced=0; double server=0, local=0;
    const uintptr_t save=header+PHSaveRVA;
    if (!Read(header+PHStageClockRVA,clock) || !Range(clock,1062352) || !Read(clock+1062325,synced) || synced > 1 ||
        !Read(clock+1062336,server) || !Read(clock+1062344,local) || !std::isfinite(server) || !std::isfinite(local) ||
        !Read(save+PHStageEventsOffset,events)) return false;
    uint16_t index=0;
    if (!Read(save+PHStageEventBucketsOffset+2u*((7u*dungeon+11u)&1023u),index)) return false;
    if (events && index != UINT16_MAX) {
        std::array<bool,32768> seen{};
        for (unsigned n=0; index != UINT16_MAX; ++n) {
            if (index >= seen.size() || n >= seen.size() || seen[index] || events > UINTPTR_MAX-56u*(index+1u)) return false;
            seen[index]=true; uintptr_t record=events+56u*index;
            if (!Range(record,56) || !Read(record+48,index)) return false;
        }
    }
    return Read(save+PHStageEventsOffset,check) && check == events &&
        Read(header+PHStageClockRVA,check) && check == clock;
}
uintptr_t Parent(uintptr_t save, uint16_t dungeon) {
    if (!dungeon) return 0;
    uint32_t count = 0;
    if (!Read(save+PHStageParentCountOffset,count) || !count || count > 16384) return 0;
    // Same parent hash as native lookup, without its rebuilding fallback.
    uint32_t index=0;
    if (!Read(save+PHStageParentBucketsOffset+4u*(dungeon&511u),index)) return 0;
    std::array<bool,16384> seen{};
    for (unsigned n=0; index != UINT32_MAX; ++n) {
        if (index >= count || n >= count || seen[index]) return 0;
        seen[index]=true; uint16_t id=0; uintptr_t p=save+PHStageParentsOffset+84u*index;
        if (!Range(p,84) || !Read(p+30,id)) return 0;
        if (id == dungeon) return p;
        if (!Read(p+20,index)) return 0;
    }
    return 0;
}
bool ParentListRange(const PHStageState &state, uint16_t &first, uint16_t &count) {
    uint16_t total=0;
    return PHStageSoloCategory(state.category) && Read(state.impl+42958+8u*state.category,first) &&
        Read(state.impl+42960+8u*state.category,count) && count <= PHStageMaxDungeons &&
        Read(state.impl+10188,total) && total <= 16384 && unsigned(first)+count <= total;
}
struct ParentRoute { uint16_t floors; bool hidden, ordinary; };
bool ReadParentRoute(uintptr_t parent, uint16_t category, uint16_t dungeon, ParentRoute &record) {
    uint8_t kind=0, hidden=0; uint32_t route=0;
    if (!parent || !Read(parent+34,kind) || !Read(parent+10,hidden) || !Read(parent+12,route) || !Read(parent+36,record.floors)) return false;
    record.hidden=(hidden&1u)!=0;
    record.ordinary=PHStageParentKind(category,kind,dungeon) && route != 1 && route != 2;
    if (category == PHStageSpecialCategory) {
        uint8_t active=0; uint16_t flags=0;
        if (!Read(parent+7,active) || !Read(parent+32,flags)) return false;
        record.ordinary=record.ordinary && active == 1 && route == 0 && !((flags&1u) && record.floors >= 2);
    }
    return true;
}
bool SpecialListedParent(const PHStageState &state, uintptr_t parent) {
    ParentRoute record{}; uint16_t first=0, count=0;
    if (!ReadParentRoute(parent,state.category,state.dungeon,record) || record.hidden || !record.ordinary ||
        !ParentListRange(state,first,count) || !count) return false;
    std::array<uint16_t,PHStageMaxDungeons> ids;
    return PHReadMemory(state.impl+10190+2u*first,ids.data(),sizeof(uint16_t)*count) &&
        std::count(ids.begin(),ids.begin()+count,state.dungeon) == 1;
}
void FloorName(uintptr_t save, uintptr_t floor, char (&out)[128]) {
    // 0x1002A1EB0 -> 0x10023DF24: floor+0 is the offset into the shared
    // string table. 0x10023D8AC skips optional #...# and $...$ prefixes.
    // A missing/long/invalid label falls back to the canonical ordinal in UI.
    out[0]=0;
    uint32_t offset=0; uintptr_t strings=0, text=0;
    if (!Read(floor,offset) || offset >= 0x1000000 || !Read(save+PHStageStringsOffset,strings) ||
        !Range(strings,24) || !Read(strings+16,text) || !text || text > UINTPTR_MAX-offset-256) return;
    char bytes[256]{};
    for (unsigned i=0;i<sizeof(bytes);++i) {
        if (!Read(text+offset+i,bytes[i])) return;
        if (bytes[i]) continue;
        const char *label=bytes;
        for (char prefix : {'#','$'}) if (*label == prefix) {
            const char *end=std::strchr(label+1,prefix);
            if (!end) return;
            label=end+1;
        }
        const size_t length=std::strlen(label);
        if (length && length < sizeof(out)) std::memcpy(out,label,length+1);
        return;
    }
}
bool Floors(PHStageState &s, bool availableList) {
    uintptr_t save = s.frame.header + PHSaveRVA, parent = Parent(save,s.dungeon);
    uint16_t first = 0, availableCount = 0; uint8_t kind = 0;
    if (!parent || !Range(parent,84) || !Read(parent+36,s.floorCount) || !s.floorCount || s.floorCount > PHStageMaxFloors ||
        !Read(parent+38,first) || unsigned(first)+s.floorCount > 20480 || !Read(parent+34,kind) ||
        !PHStageParentKind(s.category,kind,s.dungeon)) return false;
    // Native Stage label is parent+54 and a decimal string at parent+60,
    // as used by 0x10023DD68. Unreadable metadata leaves ordinary navigation
    // unchanged; automatic Stage selection requires the explicit known flag.
    if (s.category == 12) {
        uintptr_t strings=0, text=0; uint32_t offset=0; uint16_t group=0;
        if (Read(parent+54,group) && Read(parent+60,offset) && offset < 0x1000000 &&
            Read(save+PHStageStringsOffset,strings) && Range(strings,24) && Read(strings+16,text) && text && text <= UINTPTR_MAX-offset-8) {
            unsigned value=0;
            for (unsigned i=0;i<4;++i) {
                uint8_t c=0;
                if (!Read(text+offset+i,c)) break;
                if (!c) {
                    if (i && value && value <= 99) { s.stageRouteKnown=true; s.stageGroup=group; s.stageIndex=uint16_t(value); }
                    break;
                }
                if (c < '0' || c > '9') break;
                value=value*10+c-'0';
            }
        }
    }
    if (availableList && (!Read(s.impl+43070,availableCount) || availableCount > s.floorCount)) return false;
    std::array<uint16_t,PHStageMaxFloors> available{};
    if (availableCount && !PHReadMemory(s.impl+43072,available.data(),availableCount*sizeof(uint16_t))) return false;
    for (unsigned j = 0; j < availableCount; ++j) {
        if (!available[j]) return false;
        for (unsigned k = 0; k < j; ++k) if (available[j] == available[k]) return false;
    }
    bool costInputsChecked=false;
    for (unsigned i = 0; i < s.floorCount; ++i) {
        auto &f = s.floors[i]; uint16_t playable = 0;
        uintptr_t p = save+PHStageFloorsOffset+220u*(first+i);
        if (!Range(p,220) || !Read(p+18,f.id) || !f.id || !Read(p+22,playable) ||
            !PHReadClearRecord(save,s.dungeon,f.id,f.cleared)) return false;
        if (s.category == PHStageSpecialCategory && s.menu == 30) FloorName(save,p,f.name);
        for (unsigned k = 0; k < i; ++k) if (f.id == s.floors[k].id) return false;
        f.playable = playable != 0; f.stamina = -1;
        for (unsigned j = 0; j < availableCount; ++j) if (available[j] == f.id) {
            f.available = true; f.action = uint16_t(9626+j);
        }
        if ((f.available && f.playable && (!f.cleared || s.category == PHStageSpecialCategory)) || (s.menu == 77 && f.id == s.floor)) {
            // Native effective cost accounts for first-clear zero stamina and
            // current event discounts. It cannot submit an entry or refill.
            if (!costInputsChecked && !StaminaInputs(s.frame.header,s.dungeon)) return false;
            costInputsChecked=true;
            f.stamina = Calls(s.frame.header).stamina(save+0x8f80,parent,p);
            if (f.stamina < 0 || f.stamina > UINT16_MAX) return false;
            if (s.menu == 77 && f.id == s.floor) s.entryStamina=f.stamina;
        }
    }
    for (unsigned j = 0; j < availableCount; ++j) {
        bool found = false;
        for (unsigned i = 0; i < s.floorCount; ++i) found |= s.floors[i].id == available[j];
        if (!found) return false;
    }
    s.floorsKnown = true; return true;
}
// One complete traversal distinguishes a filtered-out action from malformed
// native links. A broken list must never look like "everything is Clear".
bool Buttons(uintptr_t window, uint16_t first, unsigned count, uintptr_t *parts) {
    if (!parts || !count || count > PHStageMaxDungeons) return false;
    std::fill_n(parts,count,uintptr_t(0));
    uintptr_t part=0;
    if (!Read(window+416,part)) return false;
    std::array<uintptr_t,2048> seen{};
    for (unsigned n=0;part;++n) {
        if (n == seen.size() || !Range(part,96)) return false;
        for (unsigned j=0;j<n;++j) if (seen[j] == part) return false;
        seen[n]=part; uint16_t id=0; uintptr_t owner=0;
        if (!Read(part+42,id) || !Read(part+64,owner) || owner != window) return false;
        if (id >= first && unsigned(id-first) < count) {
            int8_t bank=0; float geometry[4]{};
            if (parts[id-first] || !Read(part+79,bank) || bank < -1 || bank > 7 ||
                !PHReadMemory(part+24,geometry,sizeof(geometry))) return false;
            for (float v : geometry) if (!std::isfinite(v) || std::fabs(v) > 1000000) return false;
            // ALL can contain long offscreen lists. Bound dimensions tightly,
            // but allow row centres beyond the viewport before native scroll.
            if (geometry[0] < 0 || geometry[0] > 8192 || geometry[1] < 0 || geometry[1] > 8192) return false;
            parts[id-first]=part;
        }
        if (!Read(part+8,part)) return false;
    }
    return true;
}
uintptr_t Button(uintptr_t window, uint16_t action) {
    uintptr_t part=0; uint16_t flags=0;
    return Buttons(window,action,1,&part) && part && Read(part+84,flags) && !(flags & 2u) ? part : 0;
}
#include "PHStageSaleNative.inc"
#include "PHStageResultNative.inc"
bool Dungeons(PHStageState &s) {
    const uintptr_t save=s.frame.header+PHSaveRVA;
    uint16_t first=0, count=0;
    if (!ParentListRange(s,first,count) || !Read(save+PHStageListFilterOffset+2u*s.category,s.listFilter)) return false;
    std::array<uintptr_t,PHStageMaxDungeons> buttons{};
    if (!Buttons(s.window,9626,PHStageMaxDungeons,buttons.data())) return false;
    for (unsigned i=count;i<buttons.size();++i) if (buttons[i]) return false;
    s.dungeonCount=count; unsigned inspectedFloors=0;
    for (unsigned i=0;i<count;++i) {
        auto &d=s.dungeons[i]; d.action=uint16_t(9626+i);
        if (!Read(s.impl+10190+2u*(first+i),d.id) || !d.id) return false;
        for (unsigned j=0;j<i;++j) if (s.dungeons[j].id == d.id) return false;
        const uintptr_t parent=Parent(save,d.id);
        ParentRoute record{}; uint16_t start=0;
        if (!ReadParentRoute(parent,s.category,d.id,record)) return false;
        if (s.category == PHStageSpecialCategory && (record.hidden || !record.ordinary)) continue;
        const uint16_t n=record.floors;
        if (!n || n > PHStageMaxFloors || !Read(parent+38,start) || unsigned(start)+n > 20480) return false;
        // The rendered window is the authority for the selected ALL/Stage
        // filter. Hidden rows are never selected by inventing an action ID.
        const uintptr_t part=buttons[i];
        if (!part || record.hidden) continue;
        uintptr_t vtable=0; uint16_t flags=0; uint32_t category=0;
        if (!Read(part,vtable) || vtable != s.frame.header+PHStageDungeonButtonVtableRVA ||
            !Read(part+84,flags) || !Read(part+88,category) || category != s.category) return false;
        d.eligible=!(flags & 2u) && record.ordinary;
        if (!d.eligible) continue;
        inspectedFloors+=n;
        if (inspectedFloors > 20480) return false;
        std::array<uint16_t,PHStageMaxFloors> ids{};
        for (unsigned j=0;j<n;++j) {
            uint16_t playable=0; bool cleared=false;
            uintptr_t floor=save+PHStageFloorsOffset+220u*(start+j);
            if (!Read(floor+18,ids[j]) || !ids[j] || !Read(floor+22,playable) ||
                !PHReadClearRecord(save,d.id,ids[j],cleared)) return false;
            for (unsigned k=0;k<j;++k) if (ids[k] == ids[j]) return false;
            if (playable && !cleared) ++d.unclearedFloors;
        }
    }
    s.dungeonsKnown=true; return true;
}
bool BattleClear(PHStageState &s) {
    const uintptr_t header=s.frame.header, save=header+PHSaveRVA, game=header+PHGameMainRVA;
    uintptr_t object=0, impl=0, active=0; uint32_t key1=0, key2=0, raw[4]{};
    uint16_t mode=0;
    auto &id=s.battleIdentity;
    id.header=header; id.game=game; id.player=s.frame.player; id.epoch=s.frame.epoch;
    if (!Read(header+PHSceneTableRVA+24,object) || object != game || !Read(game+0x70,impl) ||
        !impl || (impl & 7u) || impl > UINTPTR_MAX-0xc4000 ||
        !Read(header+PHBattleImplRVA,active) || active != impl || !Range(impl+0x92000,0x2c000) ||
        !Read(header+PHBattleModeRVA,mode) || !Read(header+PHBattleMultiplayerRVA,id.multiplayer) ||
        !Read(save+PHBattleSourceModeOffset,id.sourceMode) ||
        !Read(save+PHBattleDungeonOffset,id.dungeon) || !id.dungeon ||
        !Read(save+PHBattleDungeonOffset+2,id.floor) || !id.floor ||
        !PHReadMemory(header+PHBattleEntryHashRVA,id.entryHash,sizeof(id.entryHash)) ||
        !Read(header+PHBattleKey1RVA,key1) || !Read(header+PHBattleKey2RVA,key2) ||
        !PHReadMemory(impl+PHBattlePhaseOffset,raw,sizeof(raw)) ||
        !PHBattleDecodeProtected(raw,key1,key2,0x766cfc6du,&s.battlePhase) || s.battlePhase > 75 ||
        !Read(impl+PHStageClearSubphaseOffset,s.battleResult)) return false;
    bool hashPresent=false;
    for (uint8_t byte : id.entryHash) hashPresent |= byte != 0;
    if (!hashPresent) return false;
    id.impl=impl; id.entryMode=int16_t(mode); s.impl=impl;
    uintptr_t definition=0, callback=0, other=0; float target=0;
    uint32_t otherFlags=0; float otherAlpha=0;
    if (s.battlePhase == 29 && s.battleResult == 14) {
        if (!Range(impl+PHOrbDialogOffset,16) || !Read(impl+PHOrbDialogOffset,s.window) ||
            !Read(impl+PHOrbMultiDialogOffset,other)) return false;
        // The native delay prompt closes without clearing its slot. A closed
        // retained window is not a second active modal over TIPS.
        if (other && (!Range(other,488) || !Read(other+344,otherFlags) ||
            !Read(other+364,otherAlpha) || !std::isfinite(otherAlpha))) return false;
        const bool otherVisible=other && other != s.window && (otherFlags & 1u) && otherAlpha > 0;
        // The same dialog slot and action9669 also serve unrelated prompts.
        // Only the exact TIPS definition created by 0x10057D4BC is eligible.
        if (s.window) {
            if (!Range(s.window,488) || !Read(s.window+152,definition) || !Read(s.window+480,callback) ||
                !Read(s.window+338,s.clearWindowSerial) || !Read(s.window+368,target) || !std::isfinite(target)) return false;
            s.clearTips=definition == header+PHStageClearTipsDefinitionRVA &&
                callback == header+PHStageClearTipsCallbackRVA;
            s.blocked=otherVisible || !s.clearTips;
            s.interactive=s.clearTips && !s.blocked && Window(s.window) && target == 1;
        } else s.blocked=otherVisible; // Native creates TIPS on its next frame.
    }
    // Recheck the entry and protected phase without touching retired actors,
    // board tokens, or native result handlers.
    uint8_t scenes[2]{}, hash[32]{}; uint16_t dungeon=0, floor=0, source=0, finalMode=0;
    uint32_t player=0, multi=0, finalKey1=0, finalKey2=0, finalRaw[4]{}; uint8_t result=0;
    PHStageState deck{};
    if (!PHReadMemory(save,scenes,2) || scenes[0] != 1 || scenes[1] != 1 ||
        !Read(save+PHPlayerIDOffset,player) || player != id.player || !Deck(deck,save) || !PHStageSameDeck(s,deck) ||
        !Read(header+PHSceneTableRVA+24,object) || object != game || !Read(game+0x70,object) || object != impl ||
        !Read(header+PHBattleImplRVA,object) || object != impl ||
        !Read(header+PHBattleModeRVA,finalMode) || finalMode != mode ||
        !Read(header+PHBattleMultiplayerRVA,multi) || multi != id.multiplayer ||
        !Read(save+PHBattleSourceModeOffset,source) || source != id.sourceMode ||
        !Read(save+PHBattleDungeonOffset,dungeon) || dungeon != id.dungeon ||
        !Read(save+PHBattleDungeonOffset+2,floor) || floor != id.floor ||
        !PHReadMemory(header+PHBattleEntryHashRVA,hash,sizeof(hash)) || std::memcmp(hash,id.entryHash,sizeof(hash)) ||
        !Read(header+PHBattleKey1RVA,finalKey1) || finalKey1 != key1 ||
        !Read(header+PHBattleKey2RVA,finalKey2) || finalKey2 != key2 ||
        !PHReadMemory(impl+PHBattlePhaseOffset,finalRaw,sizeof(finalRaw)) || std::memcmp(raw,finalRaw,sizeof(raw)) ||
        !Read(impl+PHStageClearSubphaseOffset,result) || result != s.battleResult) return false;
    if (s.battlePhase == 29 && s.battleResult == 14) {
        uintptr_t pointer=0; uint16_t serial=0; float finalTarget=0, finalOtherAlpha=0; uint32_t finalOtherFlags=0;
        if (!Read(impl+PHOrbDialogOffset,pointer) || pointer != s.window ||
            !Read(impl+PHOrbMultiDialogOffset,pointer) || pointer != other) return false;
        if (other && (!Read(other+344,finalOtherFlags) || finalOtherFlags != otherFlags ||
            !Read(other+364,finalOtherAlpha) || finalOtherAlpha != otherAlpha)) return false;
        if (s.window && (!Read(s.window+152,pointer) || pointer != definition ||
            !Read(s.window+480,pointer) || pointer != callback || !Read(s.window+338,serial) || serial != s.clearWindowSerial ||
            !Read(s.window+368,finalTarget) || finalTarget != target ||
            s.interactive != (s.clearTips && !s.blocked && Window(s.window) && target == 1))) return false;
    }
    s.battleKnown=true;
    return true;
}
bool Capture(PHStageState &s, PHBattleFrame frame, NSString **reason) {
    s = {}; s.frame = frame; s.entryStamina=-1;
    if (reason) *reason = @"無法讀取原生樓層狀態";
    if (!NSThread.isMainThread || !frame.ready || !frame.header || frame.header > UINTPTR_MAX-0x3000000) return false;
    uintptr_t save = frame.header+PHSaveRVA; uint32_t player = 0;
    if (!Read(save+PHPlayerIDOffset,player) || !player || player != frame.player ||
        !Read(save,s.scene) || !Read(save+1,s.requestedScene) || s.scene > 3 || s.requestedScene > 3 ||
        !Deck(s,save)) return false;
    s.valid = true; s.stable = s.scene == s.requestedScene;
    if (!s.stable) { if (reason) *reason = nil; return true; }
    if (s.scene == 1) {
        PHStageState battle=s;
        // Loading may precede valid battle metadata. Preserve the existing
        // battle-driver wait, but never grant input from a partial capture.
        if (BattleClear(battle)) s=battle;
        PHInputState input{};
        if (!PHReadGameInput(frame.header,&input)) return false;
        s.inputQuiet=PHInputIsQuiet(&input);
        if (reason) *reason=s.blocked ? @"通關時出現未支援的原生視窗，請手動處理" : nil;
        return true;
    }
    if (s.scene != 0) { if (reason) *reason = nil; return true; }
    uintptr_t object = frame.header+PHStageMenuObjectRVA, check = 0, back = 0;
    if (!Read(frame.header+PHSceneTableRVA+8,check) || check != object ||
        !Read(object+88,s.impl) || !Range(s.impl,3169336) || !Read(s.impl,back) || back != object ||
        !Read(frame.header+PHStageMenuImplRVA,check) || check != s.impl ||
        !Read(s.impl+3790,s.phase) || !Read(s.impl+3792,s.result) ||
        !Read(s.impl+7644,s.menu) || !Read(s.impl+7648,s.requestedMenu) ||
        !Read(s.impl+7756,s.category) || !Read(s.impl+7760,s.dungeon) || !Read(s.impl+7762,s.floor) ||
        !Read(save+PHStageStaminaOffset,s.stamina) || !Read(save+PHStageStaminaOffset+2,s.maxStamina)) return false;
    // 0x10028A820 writes the battle mode from W+7756, falling back to
    // the saved menu category only when W's category is zero.
    uint8_t savedCategory=0;
    if (!Read(save+0x88be,savedCategory)) return false;
    s.plannedEntryMode=s.category ? s.category : savedCategory;
    uintptr_t modal = 0; int16_t overlay = 0; uint8_t inputBlock = 0;
    if (!Read(s.impl+10128,modal) || !Read(s.impl+10184,overlay) || !Read(s.impl+7908,inputBlock)) return false;
    s.blocked = modal || overlay >= 0;
    if (s.blocked && reason) *reason = @"出現原生確認／詳細資料視窗，請手動處理";
    if (s.phase == 18) {
        s.stable &= s.menu == s.requestedMenu;
        if (s.menu == 15 || s.menu == 217 || s.requestedMenu == 15 || s.requestedMenu == 217) {
            s.blocked = true; if (reason) *reason = @"體力不足，推進停止；不會自動補體力";
        } else if (s.menu == 48 || s.requestedMenu == 48) {
            s.blocked = true; if (reason) *reason = @"BOX 已滿，請先手動整理";
        }
        const bool parents=PHStageDungeonMenu(s);
        if (s.stable && !s.blocked && (parents || s.menu == 30 || s.menu == 40 || s.menu == 77)) {
            uint8_t operation=0;
            if (!parents && (!Read(s.impl+7713,operation) || operation != 20)) {
                if (reason) *reason=@"目前清單不在普通單人入場模式"; return false;
            }
            uintptr_t node = 0;
            if (!Read(s.impl+3704,node) || !Range(node,32) || !Read(node+16,s.window) ||
                !Read(node+24,s.handler)) return false;
            const uintptr_t expected = frame.header + (parents ? PHStageDungeonsHandlerRVA : s.menu == 30 ? PHStageFloorsHandlerRVA :
                s.menu == 40 ? PHStageHelperHandlerRVA : PHStageEntryHandlerRVA);
            if (s.handler != expected) return false;
            uintptr_t vtable=0;
            const uintptr_t expectedVtable=frame.header+(parents ? PHStageDungeonsVtableRVA : s.menu == 30 ? PHStageFloorsVtableRVA :
                s.menu == 40 ? PHStageHelperVtableRVA : PHStageEntryVtableRVA);
            if (!Read(s.handler,vtable) || vtable != expectedVtable) return false;
            // Parent rows live in the handler's separate scrolling window,
            // not the title/category window in the generic menu node.
            if (parents) {
                uint16_t category=0;
                if (!Read(s.handler+640,s.window) || !Read(s.handler+632,category) || category != s.category) return false;
            }
            s.interactive = Window(s.window) && !inputBlock;
            if (s.menu == 40) {
                uintptr_t data = 0; uint8_t filter = 0;
                if (!Read(s.handler+16,data) || !Range(data,33000) ||
                    !Read(data+30776,modal) || !Read(data+30808,filter)) return false;
                s.blocked = modal || (filter & 1u);
            } else if (s.menu == 77) {
                uint8_t boost = 0;
                if (!Read(s.handler+776,modal) || !Read(s.impl+7778,boost) ||
                    !Read(s.impl+43586,s.entrySource) ||
                    !Read(s.impl+43600,s.selectedHelperPlayer) || !Read(s.impl+43912,s.selectedHelper)) return false;
                s.blocked = modal || (boost & 2u);
                if (s.blocked && reason) *reason = @"入場頁有確認視窗或體力加倍選項，請手動處理";
            }
            if (!parents && s.interactive && !s.blocked && s.category == PHStageSpecialCategory &&
                (!SpecialListedParent(s,Parent(save,s.dungeon)) || !Read(save+PHStageListFilterOffset+2u*s.category,s.listFilter))) {
                if (reason) *reason=@"無法確認此 Special 地下城仍在目前的一般單人清單，請手動處理";
                return false;
            }
            if (s.menu == 30 && s.interactive && !s.blocked && PHStageSoloCategory(s.category)) {
                if (!Floors(s,true)) { if (reason) *reason = @"此樓層清單／Clear 資料尚不支援或無法確認"; return false; }
            }
            if (s.menu == 77 && s.interactive && !s.blocked && !Floors(s,false)) return false;
            if (parents && s.interactive && !Dungeons(s)) {
                if (reason) *reason=@"地下城總清單／Clear 資料無法確認"; return false;
            }
        }
        if (s.stable && !s.blocked && parents && s.dungeon) {
            // A result return retains its last dungeon, while a first visit
            // to the parent list may have no selected dungeon at all.
            const uintptr_t retained=Parent(save,s.dungeon); uint8_t kind=UINT8_MAX;
            const bool supported=retained && (s.category == PHStageSpecialCategory ? SpecialListedParent(s,retained) :
                Read(retained+34,kind) && PHStageParentKind(s.category,kind,s.dungeon));
            if (supported && !Floors(s,false)) return false;
        }
    } else if (PHStageBoundResultPhase(s.phase)) {
        if (!Read(save+PHBattleDungeonOffset,s.resultDungeon) || !Read(save+PHBattleDungeonOffset+2,s.resultFloor) ||
            !PHReadMemory(frame.header+PHBattleEntryHashRVA,s.resultEntryHash,sizeof(s.resultEntryHash))) return false;
        if (s.phase == 81 && (s.result == 20 || s.result == 81) && !s.blocked) {
            if (!Read(s.impl+8264,s.window)) return false;
            s.interactive = Window(s.window);
        }
        if (!s.blocked && !PresentationRead(s)) {
            if (reason) *reason=@"無法確認本場升級或首次獲得演出的來源";
            return false;
        }
        if (s.blocked && reason) *reason=@"首次獲得後出現其他控制或獎勵頁，請手動處理";
    }
    PHInputState input{};
    if (!PHReadGameInput(frame.header,&input)) return false;
    s.inputQuiet = PHInputIsQuiet(&input);
    uint8_t scenes[2], finalSavedCategory=0; PHStageState finalDeck{}; uint16_t phase = 0, result = 0, dungeon = 0, floor = 0;
    uint32_t menu=0, requestedMenu=0; uint16_t category=0;
    if (!PHReadMemory(save,scenes,2) || scenes[0] != s.scene || scenes[1] != s.requestedScene ||
        !Read(save+PHPlayerIDOffset,player) || player != frame.player || !Deck(finalDeck,save) || !PHStageSameDeck(s,finalDeck) ||
        !Read(object+88,check) || check != s.impl || !Read(s.impl+3790,phase) || phase != s.phase ||
        !Read(s.impl+3792,result) || result != s.result || !Read(s.impl+7760,dungeon) || dungeon != s.dungeon ||
        !Read(s.impl+7762,floor) || floor != s.floor || !Read(s.impl+7644,menu) || menu != s.menu ||
        !Read(s.impl+7648,requestedMenu) || requestedMenu != s.requestedMenu || !Read(s.impl+7756,category) || category != s.category ||
        !Read(save+0x88be,finalSavedCategory) || finalSavedCategory != savedCategory) return false;
    if (s.phase == 18 && s.stable && !s.blocked) {
        if (PHStageDungeonMenu(s) && s.interactive) {
            uint16_t filter=0;
            if (!Read(s.handler+640,check) || check != s.window ||
                !Read(save+PHStageListFilterOffset+2u*s.category,filter) || filter != s.listFilter) return false;
        } else if (s.menu == 77) {
            uint16_t source=0;
            if (!Read(s.impl+43586,source) || source != s.entrySource) return false;
        }
        if (s.category == PHStageSpecialCategory && s.interactive && !PHStageDungeonMenu(s)) {
            uint16_t filter=0;
            if (!Read(save+PHStageListFilterOffset+2u*s.category,filter) || filter != s.listFilter) return false;
        }
    }
    if (PHStageBoundResultPhase(s.phase) && !s.blocked) {
        PHStageState final=s;
        if (!Read(save+PHBattleDungeonOffset,final.resultDungeon) ||
            !Read(save+PHBattleDungeonOffset+2,final.resultFloor) ||
            !PHReadMemory(frame.header+PHBattleEntryHashRVA,final.resultEntryHash,sizeof(final.resultEntryHash)) ||
            !PresentationRead(final) || final.blocked || !PHStageSameActionInputs(s,final)) return false;
    }
    if (!s.blocked && reason) *reason = nil;
    return true;
}
bool RawPoint(uintptr_t header, float x, float y, float *raw) {
    uint8_t enabled = 0;
    if (!Read(header+PHOrbTransformEnabledRVA,enabled) || enabled > 1) return false;
    if (!enabled) { raw[0] = x; raw[1] = y; return true; }
    auto convert = reinterpret_cast<uintptr_t (*)(float *,const float *)>(header+PHOrbInputTransformRVA);
    const float zero[2]{}, ex[2]{1,0}, ey[2]{0,1}; float a[2]{}, b[2]{}, c[2]{}, check[2]{};
    convert(a,zero); convert(b,ex); convert(c,ey);
    float bx=b[0]-a[0], by=b[1]-a[1], cx=c[0]-a[0], cy=c[1]-a[1], det=bx*cy-by*cx;
    if (!std::isfinite(det) || std::fabs(std::fabs(det)-1) > 0.001f) return false;
    raw[0]=((x-a[0])*cy-(y-a[1])*cx)/det; raw[1]=(bx*(y-a[1])-by*(x-a[0]))/det;
    convert(check,raw);
    return std::isfinite(raw[0]) && std::isfinite(raw[1]) && std::fabs(raw[0]) < 8192 && std::fabs(raw[1]) < 8192 &&
        std::fabs(check[0]-x) < 0.01 && std::fabs(check[1]-y) < 0.01;
}
}

@interface PHNativeStageEngine : NSObject <PHStageEngine>
@end
@implementation PHNativeStageEngine {
    StageManager _manager;
    uintptr_t _header, _real;
    PHStageState _page;
    uintptr_t _buttonPart;
    uint16_t _buttonID, _actionFloor;
    unsigned _saleIndex;
    int16_t _entryRect[4];
    PHStageAction _action;
    float _x, _y;
    bool _staged, _releasePending;
    double _holdAt;
    unsigned _holdFrames;
}
- (BOOL)inputStaged { return _staged; }
- (BOOL)read:(PHStageState *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    return state && !_staged && frame.ready && frame.header && NSThread.isMainThread &&
        Code(frame.header,reason) && Capture(*state,frame,reason);
}
- (BOOL)readSale:(PHStageState *)state reason:(NSString **)reason {
    if (reason) *reason=@"無法確認本場掉落或原生出售視窗，推進已停止";
    if (!state || _staged || !NSThread.isMainThread) return NO;
    PHStageState fresh{}, expected=*state; expected.sale={};
    if (!Capture(fresh,state->frame,reason) || !PHStageSameActionInputs(expected,fresh) || !SaleRead(fresh)) return NO;
    *state=fresh; if (reason) *reason=nil; return YES;
}
- (BOOL)stage:(BOOL)begin down:(BOOL)down frame:(PHBattleFrame)frame reason:(NSString **)reason {
    PHStageState live{};
    if (reason) *reason=@"原生輸入尚未釋放或操作權限已改變";
    if (_staged || !frame.enabled || ![self read:&live frame:frame reason:reason]) return NO;
    if (_page.sale.known && ![self readSale:&live reason:reason]) return NO;
    PHStageState expected=_page;
    // Selecting a grid cell takes effect on down. Its paired up may observe
    // exactly that one newly selected item, never an arbitrary changed basket.
    if (!begin && _action == PHStageSaleSelect) expected.sale.selected |= uint32_t(1)<<_saleIndex;
    if (reason) *reason=@"送出手勢前的原生頁面、隊伍或輸入條件已改變";
    if (!PHStageSameActionInputs(expected,live) || live.blocked || !live.inputQuiet) return NO;
    uintptr_t real = 0; float raw[2];
    if (!Read(frame.header+PHBattleInputRVA,real) || !Range(real,PHOrbInputBytes) ||
        (!begin && real != _real) || !RawPoint(frame.header,_x,_y,raw)) return NO;
    // Revalidate after the only native coordinate conversion call.
    PHStageState final{};
    if (!Capture(final,frame,reason)) return NO;
    if (_page.sale.known && ![self readSale:&final reason:reason]) return NO;
    if (reason) *reason=@"座標轉換後的原生頁面、隊伍或輸入條件已改變";
    if (!PHStageSameActionInputs(live,final) || final.blocked || !final.inputQuiet) return NO;
    if (_buttonID) {
        int16_t rect[4]{};
        if (Button(final.window,_buttonID) != _buttonPart || !Calls(frame.header).rectangle(final.window,_buttonPart,rect,0) ||
            _x < rect[0]+8 || _x > rect[0]+rect[2]-8 || _y < rect[1]+8 || _y > rect[1]+rect[3]-8) return NO;
    }
    if (_action == PHStageSelectFloor && PHStageNextFloor(final) != _actionFloor) return NO;
    if (_action == PHStageSelectChosenFloor && !PHStageChosenFloorAvailable(final,_actionFloor)) return NO;
    if (_action == PHStageRepeatFloor && !PHStageChosenFloorAvailable(final,_actionFloor,true)) return NO;
    if (_action == PHStageSelectDungeon && PHStageNextDungeon(final) != _actionFloor) return NO;
    if (_action == PHStageRepeatDungeon && !PHStageRepeatDungeonAvailable(final,_actionFloor)) return NO;
    if (_action == PHStageReturnDungeons) {
        int16_t rect[4]{}; uint16_t flags=0;
        if (!PHStageFloorPage(final) || PHStageNextFloor(final) != 0 ||
            !PHReadMemory(final.handler+56,rect,sizeof(rect)) || !Read(final.handler+68,flags) || (flags & 1u) ||
            rect[0] != _x || rect[1] != _y || rect[2] < 24 || rect[3] < 24) return NO;
    }
    if (_action == PHStageSelectHelper && (!final.helper || final.floor != _actionFloor)) return NO;
    if (_action == PHStageEnter) {
        if (reason) *reason=@"送出挑戰前的樓層或體力條件已改變";
        if (final.floor != _actionFloor || final.entryStamina < 0 ||
            final.entryStamina > final.stamina || final.entryStamina > final.maxStamina) return NO;
        int16_t rect[4]{}; int32_t tracking=0;
        if (EntryRectangle(final,rect,reason) != EntryLayout::Ready) return NO;
        if (reason) *reason=@"挑戰按鈕版面已改變，已取消本次手勢";
        if (std::memcmp(rect,_entryRect,sizeof(rect))) return NO;
        if (!Read(final.window,tracking)) {
            if (reason) *reason=@"無法讀取原生挑戰按鈕的觸控狀態，已取消本次手勢";
            return NO;
        }
        if (begin ? tracking >= 0 : tracking != EntryAction) {
            if (reason) *reason=[NSString stringWithFormat:@"%@（tracking=%d，範圍 %d,%d %d×%d），已取消本次手勢",
                begin ? @"按下挑戰前已有其他操作" : @"遊戲未確認按下挑戰 16390",
                int(tracking),int(rect[0]),int(rect[1]),int(rect[2]),int(rect[3])];
            return NO;
        }
    }
    if ((_action == PHStageResult || PHStageHoldAction(_action) || PHStagePresentationAction(_action)) &&
        (final.resultDungeon != _page.dungeon || final.resultFloor != _actionFloor)) return NO;
    double holdNow=0;
    if (PHStageHoldAction(_action)) {
        uint16_t size[2]{};
        const bool egg=_action == PHStageMonsterHold;
        if (!(egg ? PHStageMonsterHoldPage(final) : PHStageRewardHoldPage(final)) || !Viewport(frame.header,size) ||
            _x != float(size[0])*0.5f || _y != (egg ? float(size[1])*0.5f : float(size[1])-48)) return NO;
        holdNow=StageInputTime();
        if (!std::isfinite(holdNow) || (!begin && holdNow < _holdAt)) return NO;
        // A limit crossed during coordinate revalidation becomes the paired
        // release, rather than extending the hold or reporting a page fault.
        if (!begin && (holdNow-_holdAt >= (egg ? 4.0 : 1.25) || _holdFrames >= (egg ? 240u : 90u))) down=NO;
    }
    if (PHStagePresentationAction(_action)) {
        float point[2]{};
        if (PresentationPoint(final,_action,begin,point) != EntryLayout::Ready || point[0] != _x || point[1] != _y) return NO;
    }
    if (PHStageSaleAction(_action)) {
        if (!final.sale.known || final.resultDungeon != _page.dungeon || final.resultFloor != _actionFloor) return NO;
        if (_action == PHStageSaleOpen) {
            uint32_t flags=0, layout=0; uint16_t size[2]{};
            if (final.result != 40 || !final.sale.openReady || !Read(final.impl+9964,flags) ||
                (begin ? !(flags&0x40u) : (flags&0x70u)!=0x10u) || !Viewport(frame.header,size) ||
                !Read(frame.header+PHStageLayoutRVA,layout) || _x != (layout == 2 ? float(size[0])-52 : 588) || _y != 190) return NO;
        } else {
            if (!final.sale.dialog || !final.interactive) return NO;
            if (_action == PHStageSaleSelect) {
                float point[2]{}; int8_t held=-1;
                if (SalePoint(final,_saleIndex,point) != EntryLayout::Ready || point[0] != _x || point[1] != _y ||
                    !Read(frame.header+PHStageSaleCallbackRVA+8,held) || (begin ? held != -1 : held != int(_saleIndex))) return NO;
            } else {
                int32_t tracking=0;
                if (!final.sale.eligible || final.sale.selected != final.sale.eligible ||
                    !Read(final.window,tracking) || (begin ? tracking >= 0 : tracking != 9625)) return NO;
            }
        }
    }
    if (_action == PHStageClearTips) {
        int32_t tracking=0;
        if (reason) *reason=@"通關 TIPS 的視窗或原生按下狀態已改變";
        if (!PHStageClearTipsPage(final) || !final.interactive || final.battleIdentity.floor != _actionFloor ||
            !Read(final.window,tracking) || (begin ? tracking >= 0 : tracking != 9669)) return NO;
    }
    uintptr_t current=0;
    PHInputState input{};
    if (reason) *reason=@"送出手勢前的原生輸入管理器或觸控狀態已改變";
    if (!Read(frame.header+PHBattleInputRVA,current) || current != real ||
        !PHReadGameInput(frame.header,&input) || !PHInputIsQuiet(&input)) return NO;
    if (begin) {
        _manager.fill(0);
        if (!PHReadMemory(real+2664,_manager.data()+2664,8)) return NO;
        Store<float>(_manager.data()+2648,-1); Store<float>(_manager.data()+2652,-1);
        Store<double>(_manager.data()+232,CFAbsoluteTimeGetCurrent());
        Store<double>(_manager.data()+240,CFAbsoluteTimeGetCurrent()+3600);
        Store<float>(_manager.data()+224,raw[0]); Store<float>(_manager.data()+228,raw[1]);
        Store<float>(_manager.data()+36,_x); Store<float>(_manager.data()+40,_y);
        Store<float>(_manager.data()+176,_x); Store<float>(_manager.data()+180,_y);
        Store<uint32_t>(_manager.data()+208,4);
        _holdAt=holdNow; _holdFrames=0;
    }
    Store<float>(_manager.data()+4,raw[0]); Store<float>(_manager.data()+8,raw[1]);
    _manager[213]=begin; _manager[214]=down; _manager[215]=!down; _manager[216]=0; _manager[2640]=down;
    // Preserve both touch banks between frames. Native 0x100069D14 calls
    // 0x10006A124 to derive held duration from the original down timestamp;
    // no synthetic duration or reward/animation counter is written here.
    _header=frame.header; _real=real; uintptr_t privateManager=reinterpret_cast<uintptr_t>(_manager.data());
    if (reason) *reason=@"無法暫存本次原生輸入手勢";
    if (!PHWriteData(_header+PHBattleInputRVA,&privateManager,sizeof(privateManager))) return NO;
    _staged=true; _releasePending=down;
    if (down) ++_holdFrames;
    if (reason) *reason=nil;
    return YES;
}
- (PHStageActionResult)perform:(PHStageAction)action floor:(uint16_t)floor expected:(const PHStageState *)expected reason:(NSString **)reason {
    if (reason) *reason = @"原生按鈕或操作條件無法確認";
    PHStageState s{};
    if (!expected || _staged || _releasePending || ![self read:&s frame:expected->frame reason:reason]) return PHStageActionRejected;
    if (expected->sale.known && ![self readSale:&s reason:reason]) return PHStageActionRejected;
    if (reason) *reason=@"操作前的原生頁面、隊伍或輸入條件已改變";
    if (!PHStageSameActionInputs(*expected,s) || !s.frame.enabled || s.blocked || !s.inputQuiet ||
        (action == PHStageClearTips ? !PHStageClearTipsPage(s) : (s.scene != 0 || !PHStageSoloCategory(s.category))))
        return PHStageActionRejected;
    uint16_t button = 0;
    _buttonID=0; _buttonPart=0;
    _action=action; _actionFloor=floor;
    if (action == PHStageSelectFloor || action == PHStageSelectChosenFloor || action == PHStageRepeatFloor) {
        if (action != PHStageSelectFloor ? !PHStageChosenFloorAvailable(s,floor,action == PHStageRepeatFloor) :
            (!PHStageFloorPage(s) || PHStageNextFloor(s) != floor)) return PHStageActionRejected;
        for (unsigned i=0;i<s.floorCount;++i) if (s.floors[i].id == floor) {
            const auto &f=s.floors[i];
            if (f.stamina < 0 || f.stamina > s.stamina || f.stamina > s.maxStamina) {
                if (reason) *reason=@"體力不足，未選關或補體力"; return PHStageActionRejected;
            }
            button=f.action;
        }
    } else if (action == PHStageSelectDungeon || action == PHStageRepeatDungeon) {
        if (action == PHStageRepeatDungeon ? !PHStageRepeatDungeonAvailable(s,floor) :
            (!PHStageDungeonPage(s) || PHStageNextDungeon(s) != floor)) return PHStageActionRejected;
        for (unsigned i=0;i<s.dungeonCount;++i) if (s.dungeons[i].id == floor) button=s.dungeons[i].action;
        if (!button) return PHStageActionRejected;
    } else if (action == PHStageReturnDungeons) {
        if (!PHStageFloorPage(s) || PHStageNextFloor(s) != 0) return PHStageActionRejected;
        int16_t rect[4]{}; uint16_t size[2]{}; uint16_t flags=0;
        if (!PHReadMemory(s.handler+56,rect,sizeof(rect)) || !Read(s.handler+68,flags) || (flags & 1u) ||
            !Viewport(s.frame.header,size) || rect[2] < 24 || rect[3] < 24) return PHStageActionRejected;
        // Native back uses a dedicated rectangle and vtable slot16, not a
        // cWP_BUTTON. Only an all-clear floor page may use this reviewed path.
        _x=float(rect[0]); _y=float(rect[1]); // Native hit test uses centre, width and height.
        if (_x < 8 || _y < 8 || _x > size[0]-8 || _y > size[1]-8) return PHStageActionRejected;
    } else if (action == PHStageSelectHelper) {
        if (s.menu != 40 || !s.interactive || s.floor != floor || !s.helper) {
            if (reason) *reason=@"目前隊伍沒有可選的自用助人，請手動設定"; return PHStageActionRejected;
        }
        button=6192;
    } else if (action == PHStageEnter) {
        if (reason) *reason=@"挑戰入場頁的樓層、入口或單人模式不符";
        if (s.menu != 77 || !s.interactive || s.floor != floor || s.entrySource ||
            !PHStageEntryMode(s.category,s.plannedEntryMode)) return PHStageActionRejected;
        if (s.selectedHelperPlayer && (s.selectedHelperPlayer != s.frame.player || !s.helper || s.selectedHelper != s.helper)) {
            if (reason) *reason=@"入場頁的助人與目前隊伍自用助人不符"; return PHStageActionRejected;
        }
        if (s.entryStamina < 0 || s.entryStamina > s.stamina || s.entryStamina > s.maxStamina) {
            if (reason) *reason=@"入場時體力不足，未按挑戰"; return PHStageActionRejected;
        }
        const auto geometry=EntryRectangle(s,_entryRect,reason);
        if (geometry == EntryLayout::Waiting) return PHStageActionDeferred;
        if (geometry != EntryLayout::Ready) return PHStageActionRejected;
        _x=float(_entryRect[0])+float(_entryRect[2])*0.5f;
        _y=float(_entryRect[1])+float(_entryRect[3])*0.5f;
    } else if (action == PHStageClearTips) {
        if (s.battleIdentity.floor != floor) return PHStageActionRejected;
        if (!s.interactive) return PHStageActionDeferred;
        button=9669;
    } else if (PHStageSaleAction(action)) {
        if (!s.sale.known || s.resultDungeon != s.dungeon || s.resultFloor != floor || !s.sale.eligible) return PHStageActionRejected;
        if (action == PHStageSaleOpen) {
            if (s.result != 40) return PHStageActionRejected;
            if (!s.sale.openReady) return PHStageActionDeferred;
            uint16_t size[2]{}; uint32_t layout=0;
            if (!Viewport(s.frame.header,size) || !Read(s.frame.header+PHStageLayoutRVA,layout)) return PHStageActionRejected;
            _x=layout == 2 ? float(size[0])-52 : 588; _y=190;
            if (_x > size[0]-8) return PHStageActionRejected;
        } else {
            if (s.result != 81 || !s.sale.dialog) return PHStageActionRejected;
            if (!s.interactive) return PHStageActionDeferred;
            if (action == PHStageSaleConfirm) {
                if (s.sale.selected != s.sale.eligible) return PHStageActionRejected;
                button=9625;
            } else {
                const uint32_t bit=PHStageNextSaleBit(s.sale);
                if (!bit) return PHStageActionRejected;
                _saleIndex=0; while (!(bit&(uint32_t(1)<<_saleIndex))) ++_saleIndex;
                float point[2]{}; int bank=-1, offset=0;
                const auto layout=SalePoint(s,_saleIndex,point,&bank,&offset);
                if (layout == EntryLayout::Invalid) return PHStageActionRejected;
                if (layout == EntryLayout::Waiting) {
                    Calls(s.frame.header).scroll(s.window,bank,offset); return PHStageActionDeferred;
                }
                _x=point[0]; _y=point[1];
            }
        }
    } else if (PHStagePresentationAction(action)) {
        if (s.resultDungeon != s.dungeon || s.resultFloor != floor) return PHStageActionRejected;
        float point[2]{};
        const auto layout=PresentationPoint(s,action,true,point);
        if (layout == EntryLayout::Waiting) return PHStageActionDeferred;
        if (layout != EntryLayout::Ready) return PHStageActionRejected;
        _x=point[0]; _y=point[1];
    } else if (PHStageHoldAction(action)) {
        uint16_t size[2]{};
        const bool egg=action == PHStageMonsterHold;
        if (!(egg ? PHStageMonsterHoldPage(s) : PHStageRewardHoldPage(s)) || s.resultDungeon != s.dungeon || s.resultFloor != floor ||
            !Viewport(s.frame.header,size)) return PHStageActionRejected;
        _x=float(size[0])*0.5f; _y=egg ? float(size[1])*0.5f : float(size[1])-48;
    } else if (action == PHStageResult) {
        if (s.phase != 81 || !PHStageResultTap(s.result)) return PHStageActionRejected;
        uint16_t resultDungeon=0, resultFloor=0;
        if (!Read(s.frame.header+PHSaveRVA+PHBattleDungeonOffset,resultDungeon) || resultDungeon != s.dungeon ||
            !Read(s.frame.header+PHSaveRVA+PHBattleDungeonOffset+2,resultFloor) || resultFloor != floor) return PHStageActionRejected;
        if (s.result == 20) {
            if (!s.interactive) return PHStageActionDeferred;
            button=8193; // Reviewed rank-up summary's single acknowledgement.
        }
        uintptr_t animation = s.result == 16 ? PHStageResultAnimBaseOffset :
            s.result == 21 ? PHStageResultAnimBaseOffset + 60u :
            s.result == 24 ? PHStageResultAnimBaseOffset + 100u :
            s.result == 85 ? PHStageResultAnimBaseOffset + 260u :
            s.result == 88 ? PHStageResultAnimBaseOffset + 300u : 0;
        if (animation) {
            float current=0, target=0;
            if (!Read(s.impl+animation,current) || !Read(s.impl+animation+4,target) ||
                !std::isfinite(current) || !std::isfinite(target)) return PHStageActionRejected;
            if (current != target) return PHStageActionDeferred;
        }
        uint16_t size[2]{}; uint8_t explicitButton=0; int16_t selected=0;
        if (!Viewport(s.frame.header,size) ||
            !Read(s.frame.header+PHSaveRVA+0x8fb2,explicitButton) ||
            ((s.result == 40 || s.result == 85 || s.result == 88) && (!Read(s.impl+10038,selected) || selected >= 0))) return PHStageActionRejected;
        // Central bottom, below top-right sell/rematch and monster icons.
        // The explicit native Next layout supplies its own Y coordinate.
        _x=float(size[0])*0.5f; _y=float(size[1])-48;
        if ((s.result == 40 || s.result == 85 || s.result == 88) && (explicitButton & 2u)) {
            int16_t y=0; uint32_t layout=0;
            if (!Read(s.impl+8194,y) || y < 300 || y > int(size[1])-24 ||
                !Read(s.frame.header+PHStageLayoutRVA,layout)) return PHStageActionRejected;
            _x=layout == 2 ? float(size[0])*0.5f : 320;
            if (_x > size[0]-24) return PHStageActionRejected;
            _y=float(y);
        }
        // The reward-member detail hit boxes occupy Y=680 (0x10045D1D8).
        // A short viewport must not turn a bottom acknowledgement into an
        // item selection before the native Next handler sees it.
        if ((s.result == 85 || s.result == 88) && std::fabs(_y-680) <= 52) return PHStageActionRejected;
        if (s.result == 40 && !(explicitButton & 2u)) {
            // 0x100464520 lays out drop icons in six columns. Reject a
            // bottom tap that overlaps a scrolled icon; never long-press it.
            int16_t drops=0, scroll=0;
            if (!Read(s.frame.header+PHSaveRVA+PHStageDropCountOffset,drops) || drops < 0 || drops > 64 ||
                !Read(s.impl+10060,scroll)) return PHStageActionRejected;
            const int columns=std::min(6,int(drops)), pitch=12*(6-columns)+102;
            for (int i=0; i<drops; ++i) {
                const float x=float(size[0]/2)-float((pitch*columns)/2)+float(pitch*(i%6)+pitch/2);
                const float y=(drops > 18 ? 546.0f : 570.0f)+float(pitch*(i/6)+pitch/2+scroll);
                if (std::fabs(_x-x) <= 52 && std::fabs(_y-y) <= 52) return PHStageActionRejected;
            }
        }
    } else return PHStageActionRejected;
    if (button) {
        if (reason) *reason=@"原生按鈕所屬頁面尚不可操作";
        if ((!PHStageClearTipsPage(s) && s.phase != 18 && !(s.phase == 81 &&
            (s.result == 20 || (action == PHStageSaleConfirm && s.sale.dialog)))) || !s.interactive)
            return PHStageActionRejected;
        uintptr_t part=Button(s.window,button);
        if (reason) *reason=[NSString stringWithFormat:@"找不到可操作的原生按鈕 %u",unsigned(button)];
        if (!part) return PHStageActionRejected;
        uintptr_t vtable=0;
        if (reason) *reason=[NSString stringWithFormat:@"原生按鈕 %u 的類型不符",unsigned(button)];
        if (!Read(part,vtable) || (vtable != s.frame.header+PHStageButtonVtableRVA &&
            !((action == PHStageSelectDungeon || action == PHStageRepeatDungeon) && vtable == s.frame.header+PHStageDungeonButtonVtableRVA) &&
            !(action == PHStageSelectHelper && vtable == s.frame.header+PHStageFriendButtonVtableRVA))) return PHStageActionRejected;
        int16_t rect[4]{};
        auto rectangle=Calls(s.frame.header).rectangle;
        uint16_t size[2]{};
        if (reason) *reason=[NSString stringWithFormat:@"原生按鈕 %u 的尺寸或可見範圍無法確認",unsigned(button)];
        if (!Viewport(s.frame.header,size)) return PHStageActionRejected;
        const bool visible=rectangle(s.window,part,rect,0);
        float x=float(rect[0])+float(rect[2])*(action == PHStageSelectHelper ? 0.35f : 0.5f);
        float y=float(rect[1])+float(rect[3])*0.5f;
        if (!visible || rect[2] < 32 || rect[3] < 24 || x < 8 || x > size[0]-8 || y < 8 || y > size[1]-8) {
            if (action == PHStageClearTips || action == PHStageSaleConfirm) return PHStageActionRejected;
            int8_t bank=-1; float height=0, y=0;
            if (!Read(part+79,bank) || bank < 0 || bank > 7 || !Read(part+28,height) || !Read(part+20,y) ||
                !std::isfinite(height) || !std::isfinite(y) || height < 24 || height > 512 || std::fabs(y)>1000000) return PHStageActionRejected;
            Calls(s.frame.header).scroll(s.window,bank,int(height*0.5f-y));
            return PHStageActionDeferred;
        }
        // Own helper's edit icon is at centre+192; the left half selects it.
        _x=x; _y=y;
        _buttonID=button; _buttonPart=part;
    }
    _page=s;
    return [self stage:YES down:YES frame:s.frame reason:reason] ? PHStageActionSent : PHStageActionRejected;
}
- (BOOL)continueInput:(PHBattleFrame)frame reason:(NSString **)reason {
    PHInputState input{};
    if (_staged || !PHReadGameInput(frame.header,&input) || !PHInputIsQuiet(&input)) {
        if (reason) *reason=@"偵測到手動操作或無法確認原生輸入，推進已停止";
        return NO;
    }
    if (!_releasePending) return YES;
    PHStageState live{};
    if (![self read:&live frame:frame reason:reason]) return NO;
    if (!PHStageSamePage(_page,live)) {
        // A down-driven result page already advanced. Discard the private
        // gesture instead of releasing it into the new page.
        _releasePending=false; return YES;
    }
    if ((_action == PHStageMonsterReveal && live.presentation.revealStarted) ||
        (_action == PHStageMonsterHold && !live.presentation.revealHoldReady)) {
        // Revealing, or finishing the held cinematic, retires this lease.
        // A finished cinematic receives its separate began only after a
        // fresh session observation; never release into that later control.
        // Require the same result identity before treating this as a receipt.
        if (live.resultDungeon != _page.resultDungeon || live.resultFloor != _page.resultFloor ||
            std::memcmp(live.resultEntryHash,_page.resultEntryHash,sizeof(live.resultEntryHash))) return NO;
        _releasePending=false; return YES;
    }
    if (_action == PHStageSelectFloor && live.floorsKnown && PHStageNextFloor(live) != _actionFloor) {
        _releasePending=false; return NO;
    }
    if (_action == PHStageSelectChosenFloor && !PHStageChosenFloorAvailable(live,_actionFloor)) {
        _releasePending=false; return NO;
    }
    if (_action == PHStageRepeatFloor && !PHStageChosenFloorAvailable(live,_actionFloor,true)) {
        _releasePending=false; return NO;
    }
    if (_action == PHStageSelectDungeon && PHStageNextDungeon(live) != _actionFloor) {
        _releasePending=false; return NO;
    }
    if (_action == PHStageRepeatDungeon && !PHStageRepeatDungeonAvailable(live,_actionFloor)) {
        _releasePending=false; return NO;
    }
    return [self stage:NO down:PHStageHoldAction(_action) frame:frame reason:reason];
}
- (void)cancelInput { _releasePending=false; ClearStageTouches(_manager); }
- (BOOL)finishInput:(NSString **)reason {
    if (!_staged) return YES;
    uintptr_t current=0;
    if (!Read(_header+PHBattleInputRVA,current)) {
        [self cancelInput];
        if (reason) *reason=@"無法確認原生輸入指標，已清除私有觸控並停止推進";
        return NO;
    }
    if (current != reinterpret_cast<uintptr_t>(_manager.data())) {
        _staged=_releasePending=false;
        if (reason) *reason=@"原生輸入管理器已更換，推進已停止"; return NO;
    }
    if (!PHWriteData(_header+PHBattleInputRVA,&_real,sizeof(_real))) {
        [self cancelInput];
        if (reason) *reason=@"等待恢復原生輸入指標，推進已停止"; return NO;
    }
    _staged=false; return YES;
}
@end
id<PHStageEngine> PHCreateStageEngine(void) { return [PHNativeStageEngine new]; }
