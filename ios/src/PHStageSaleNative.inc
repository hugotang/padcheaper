// Native result sale: 0x10045D86C, 0x100477C7C and 0x100466298.
// Read only. Selection and submission are performed by ordinary native touches.
bool SaleOwned(uintptr_t save, uint32_t instance, uint16_t catalog, bool &locked) {
    uint16_t count=0; uint32_t index=0; int32_t hashState=0;
    if (!instance || !Read(save+PHStageOwnedCountOffset,count) || !count || count > 64000 ||
        !Read(save+PHStageOwnedHashStateOffset,hashState) ||
        !Read(save+PHStageOwnedBucketsOffset+4u*(instance&255u),index)) return false;
    // Native can fall back to a linear scan when its index is not built.
    // Reject malformed links; use the bounded fallback only for an absent hash.
    if (hashState == -2 || (index&0x80000000u)) {
        index=UINT32_MAX;
        for (unsigned i=0;i<count;++i) {
            uint32_t id=0;
            if (!Read(save+PHStageOwnedRecordsOffset+72u*i+8,id)) return false;
            if (id == instance) { index=i; break; }
        }
    }
    for (unsigned hop=0;hop<count;++hop) {
        if (index >= count) return false;
        const uintptr_t record=save+PHStageOwnedRecordsOffset+72u*index;
        uint32_t id=0; uint16_t number=0, flags=0;
        if (!Range(record,72) || !Read(record+8,id)) return false;
        if (id == instance) {
            if (!Read(record+16,number) || number != catalog || !Read(record+36,flags)) return false;
            locked=(flags&8u)!=0; return true;
        }
        if (!Read(record+68,index)) return false;
    }
    return false;
}
bool SaleRead(PHStageState &s) {
    auto &sale=s.sale; sale={};
    const uintptr_t header=s.frame.header, save=header+PHSaveRVA;
    int16_t count=0; uint16_t source=0, mode=0; uint32_t multi=0;
    if (s.scene || s.phase != 81 || (s.result != 40 && s.result != 81) || s.blocked ||
        !PHStageSoloCategory(s.category) || !Read(save+PHBattleSourceModeOffset,source) || source ||
        !Read(header+PHBattleModeRVA,mode) || !PHStageEntryMode(s.category,mode) ||
        !Read(header+PHBattleMultiplayerRVA,multi) || multi ||
        !Read(save+PHStageDropCountOffset,count) || count < 0 || count > PHStageMaxDrops) return false;
    sale.count=uint16_t(count);
    uintptr_t catalog=0; uint32_t catalogCount=0;
    for (unsigned i=0;i<sale.count;++i) {
        auto &drop=sale.drops[i];
        if (!Read(save+PHStageDropInstancesOffset+4u*i,drop.instance) ||
            !Read(save+PHStageDropFlagsOffset+i,drop.flags) ||
            !Read(s.impl+8444+40u*i,drop.catalog)) return false;
        // Stackable drops can share an instance key; preserve every such row,
        // including merged rows, without using the BOX's total stack quantity.
        for (unsigned j=0;j<i;++j) if (drop.instance && drop.instance < 0xffff0000u &&
            drop.instance == sale.drops[j].instance) return false;
        if (drop.flags&1u) { sale.sold |= uint32_t(1)<<i; continue; }
        if (!drop.catalog || !drop.instance) continue;
        if (!catalog && (!Read(save+PHBattleCatalogCountOffset,catalogCount) || !catalogCount || catalogCount > 100000 ||
            !Read(save+PHBattleCatalogPointerOffset,catalog) || !catalog || catalog > UINTPTR_MAX-840u*catalogCount)) return false;
        uint32_t number=0;
        if (drop.catalog >= catalogCount || !Read(catalog+840u*drop.catalog,number) || number != drop.catalog) return false;
        const uintptr_t card=catalog+840u*drop.catalog;
        uint8_t types[3]{}; uint16_t cardFlags=0;
        if (!Read(card+80,types[0]) || !Read(card+81,types[1]) || !Read(card+178,types[2]) ||
            !Read(card+826,cardFlags) || types[0] > 15) return false;
        bool evolution=false, material=false;
        for (uint8_t type : types) {
            if (type != UINT8_MAX && type > 15) return false;
            evolution |= type == 0;
            material |= type == 0 || type == 12 || type == 14 || type == 15;
        }
        // Native 0x10000679C: those material types stack unless card flag8
        // excludes stacking. An existing native stack key is also protected.
        // Evolution materials remain protected even with the exclusion flag.
        const uint32_t bit=uint32_t(1)<<i;
        if (evolution) sale.keptEvolution |= bit;
        if (drop.instance >= 0xffff0000u || (material && !(cardFlags&8u))) sale.keptStackable |= bit;
        if (((sale.keptEvolution|sale.keptStackable)&bit) || (drop.flags&0x3du)) continue;
        if (number == 797 || number == 3973 || (number >= 1547 && number <= 1551) ||
            number == 3891 || number == 5739 || number == 11565) continue;
        if (!SaleOwned(save,drop.instance,drop.catalog,drop.locked)) return false;
        if (!drop.locked) sale.eligible |= uint32_t(1)<<i;
    }
    if (s.result == 40) {
        uint32_t flags=0; float alpha=0, target=0; int16_t selected=0;
        if (!Read(s.impl+9964,flags) || !Read(s.impl+PHStageSaleAlphaOffset,alpha) || !Read(s.impl+PHStageSaleAlphaOffset+4,target) ||
            !std::isfinite(alpha) || !std::isfinite(target) || !Read(s.impl+10038,selected)) return false;
        sale.openReady=(flags&8u) && alpha == 1 && target == 1 && selected < 0;
    } else {
        uintptr_t definition=0, callback=0, owner=0; float target=0; uint8_t selectedCount=0;
        if (!s.window || !Range(s.window,488) || !Read(s.window+152,definition) ||
            definition != header+PHStageSaleDefinitionRVA || !Read(s.window+480,callback) ||
            callback != header+PHStageSaleCallbackRVA || !Read(s.window+192,owner) || owner != s.impl ||
            !Read(s.window+338,sale.serial) || !Read(s.window+368,target) || !std::isfinite(target) ||
            !Read(s.impl+8442,selectedCount) || selectedCount > sale.count) return false;
        sale.dialog=true; s.interactive=Window(s.window) && target == 1;
        for (unsigned i=0;i<selectedCount;++i) {
            uint32_t id=0; int8_t index=-1;
            if (!Read(s.impl+9724+4u*i,id) || !Read(s.impl+9852+i,index) || index < 0 || index >= count) return false;
            const uint32_t bit=uint32_t(1)<<index;
            if ((sale.selected&bit) || !(sale.eligible&bit) || id != sale.drops[index].instance) return false;
            sale.selected |= bit;
        }
    }
    sale.known=true; return true;
}
// cWP_PICTURE (9627) is 96 bytes, unlike cWP_BUTTON. Traverse the actual
// definition's parts and use the native grid centre, including scroll layout.
uintptr_t SaleGrid(const PHStageState &s) {
    uintptr_t part=0, grid=0;
    if (!Read(s.window+416,part)) return 0;
    std::array<uintptr_t,128> seen{};
    for (unsigned n=0;part;++n) {
        uintptr_t owner=0, vtable=0; uint16_t id=0, type=0; uint32_t kind=0;
        if (n == seen.size() || !Range(part,96)) return 0;
        for (unsigned j=0;j<n;++j) if (seen[j] == part) return 0;
        seen[n]=part;
        if (!Read(part+64,owner) || owner != s.window || !Read(part+42,id)) return 0;
        if (id == 9627) {
            if (grid || !Read(part,vtable) || vtable != s.frame.header+PHStageSaleGridVtableRVA ||
                !Read(part+40,type) || type != 55 || !Read(part+84,kind) || kind != 4) return 0;
            grid=part;
        }
        if (!Read(part+8,part)) return 0;
    }
    return grid;
}
EntryLayout SalePoint(const PHStageState &s, unsigned index, float *point, int *scrollBank=nullptr, int *scrollTo=nullptr) {
    const uintptr_t part=SaleGrid(s);
    float geometry[4]{}; int16_t clipped[4]{}; uint16_t size[2]{}; int8_t bank=-1;
    if (!part || !s.sale.count || index >= s.sale.count ||
        !PHReadMemory(part+24,geometry,sizeof(geometry)) || !Read(part+79,bank) || bank < -1 || bank > 7 ||
        !Viewport(s.frame.header,size)) return EntryLayout::Invalid;
    for (float x : geometry) if (!std::isfinite(x) || std::fabs(x)>8192) return EntryLayout::Invalid;
    const unsigned columns=std::min(5u,unsigned(s.sale.count)), rows=(s.sale.count+4u)/5u;
    if (geometry[0] != 112*columns || geometry[1] != 112*rows) return EntryLayout::Invalid;
    point[0]=float(int(geometry[2])-int(56*columns)+int(112*(index%columns))+56);
    point[1]=float(int(geometry[3])-int(56*rows)+int(112*(index/columns))+56);
    const bool visible=Calls(s.frame.header).rectangle(s.window,part,clipped,0);
    if (visible && point[0]>=clipped[0]+48 && point[0]<=clipped[0]+clipped[2]-48 &&
        point[1]>=clipped[1]+48 && point[1]<=clipped[1]+clipped[3]-48 &&
        point[0]>=48 && point[0]<=size[0]-48 && point[1]>=48 && point[1]<=size[1]-48) {
        // Geometry must include disabled buttons too. Their state cannot
        // prevent selecting the first item, and their area is never a cell.
        uintptr_t buttons[2]{};
        if (!Buttons(s.window,9625,2,buttons)) return EntryLayout::Invalid;
        for (uintptr_t button : buttons) {
            uintptr_t vtable=0; int16_t rect[4]{};
            if (!button || !Read(button,vtable) || vtable != s.frame.header+PHStageButtonVtableRVA)
                return EntryLayout::Invalid;
            if (Calls(s.frame.header).rectangle(s.window,button,rect,0) && point[0]>=rect[0]-8 &&
                point[0]<=rect[0]+rect[2]+8 && point[1]>=rect[1]-8 && point[1]<=rect[1]+rect[3]+8)
                return EntryLayout::Invalid;
        }
        return EntryLayout::Ready;
    }
    if (bank < 0 || !scrollBank || !scrollTo) return EntryLayout::Invalid;
    int32_t offset=0;
    if (!Read(s.window+28+32u*unsigned(bank),offset) || std::abs(int64_t(offset))>8192) return EntryLayout::Invalid;
    *scrollBank=bank; *scrollTo=offset+int(float(size[1])*0.5f-point[1]);
    return EntryLayout::Waiting;
}
