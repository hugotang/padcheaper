// Read current native leader records, including fixed variants. Unsupported
// clauses keep the saved goals; localized descriptions and template IDs are
// never used to authorize dropping an output shape. No damage is simulated.
struct AssistLeaderReader {
    const ObservationTables &tables;
    const PHOrbComboBonusState &providers;
    PHOrbGoalSet goals{};
    uint64_t signature;
    unsigned budget = 32;
    unsigned requiredProviders = 0;

    void mix(uint64_t value) {
        for (unsigned i = 0; i < 8; ++i) { signature ^= uint8_t(value >> (8 * i)); signature *= UINT64_C(1099511628211); }
    }
    bool add(unsigned kind, unsigned colors, unsigned count = 1, unsigned length = 0) {
        if (kind > PHOrbGoalPureColumn || colors > 63 || !count || count > 14 || length > PHOrbMaxCells) return false;
        for (unsigned i = 0; i < goals.count; ++i) {
            auto &g = goals.items[i];
            if (g.kind == kind && g.colors == colors && g.length == length) {
                g.count = uint8_t(std::max(unsigned(g.count),count)); return PHOrbGoalsValid(&goals);
            }
        }
        if (goals.count == PHOrbMaxGoals) return false;
        goals.items[goals.count++] = {uint8_t(kind),uint8_t(colors),uint8_t(count),uint8_t(length)};
        return PHOrbGoalsValid(&goals);
    }
    bool colors(unsigned mask, unsigned count) {
        if (!mask || mask > 63 || !count || count > unsigned(__builtin_popcount(mask))) return false;
        // Removing colors without an active attacker cannot prove this clause.
        if ((mask & 31u & ~providers.attackColors) != 0) return false;
        if (count == unsigned(__builtin_popcount(mask))) {
            for (unsigned c = 0; c < 6; ++c)
                if ((mask & (1u << c)) && !add(PHOrbGoalMatch,1u << c,1,3)) return false;
            return true;
        }
        return add(PHOrbGoalColors,mask,count);
    }
    bool awakening(unsigned id) {
        const unsigned ids[] = {27,48,60,78,126};
        const unsigned shapes[] = {PHOrbGoalFour,PHOrbGoalSquare,PHOrbGoalL,PHOrbGoalCross,PHOrbGoalT};
        for (unsigned i = 0; i < 5; ++i) if (id == ids[i]) {
            requiredProviders |= 1u << i;
            return providers.awakeningColors[i] && add(shapes[i],providers.awakeningColors[i]);
        }
        if (id >= 149 && id <= 153) {
            const unsigned mask = 1u << (id - 149);
            requiredProviders |= mask << 5;
            return (providers.columnColors & mask) && add(PHOrbGoalPureColumn,mask);
        }
        if (id >= 133 && id <= 135) {
            const unsigned masks[] = {3,6,5}, index = id - 133;
            requiredProviders |= 1u << (index + 10);
            return (providers.pairedAwakenings & (1u << index)) && colors(masks[index],2);
        }
        return false; // No proof of effective providers/activation for this ID.
    }
    bool skill(uint32_t id, unsigned depth = 0) {
        if (!id || depth >= 8 || !budget) return false;
        --budget;
        SkillDiagnosticRecord r{};
        if (!ObservationSkillRecord(tables,id,r)) return false;
        mix(id); mix(r.type);
        for (int32_t p : r.params) mix(uint32_t(p));
        const auto &p = r.params;
        auto tail = [&](unsigned start) {
            for (unsigned i = start; i < 8; ++i) if (p[i]) return false;
            return true;
        };
        if (r.type == 138) {
            bool ended = false; unsigned children = 0;
            for (int32_t child : p) {
                if (!child) { ended = true; continue; }
                if (ended || child < 0 || !skill(uint32_t(child),depth + 1)) return false;
                ++children;
            }
            return children > 0;
        }
        for (int32_t v : p) if (v < 0) return false;
        switch (r.type) {
            // Static stats, time/board/no-skyfall and poison immunity do not
            // add a puzzle predicate. HP, skill-use, healing-amount, team
            // composition and repeated-activation clauses are NOT passives.
            case 121: return tail(5);
            case 129: case 163: return tail(7) && p[6] <= 100;
            case 177: return tail(5); // Remaining-orb scaling is unsupported.
            case 185: return tail(6);
            case 186: return tail(5);
            case 178: return tail(1);
            case 162: case 197: return tail(0);
            case 109: case 219: case 200:
                return tail(3) && add(PHOrbGoalMatch,p[0],1,p[1]);
            case 182:
                return tail(4) && p[3] <= 100 && add(PHOrbGoalMatch,p[0],1,p[1]);
            case 192:
                if (!tail(4) || !p[0] || p[0] > 63) return false;
                for (unsigned c = 0; c < 6; ++c)
                    if ((unsigned(p[0]) & (1u << c)) && !add(PHOrbGoalMatch,1u << c,1,p[1])) return false;
                return true;
            case 194: return tail(4) && colors(p[0],p[1]);
            case 199: return tail(3) && colors(p[0],p[1]);
            case 165: return tail(4) && colors(p[0],p[1]); // No scaling stages.
            case 170: return tail(4) && p[3] <= 100 && colors(p[0],p[1]);
            case 171: case 201: case 206: {
                const unsigned n = r.type == 206 ? 5 : 4;
                if (!tail(r.type == 171 ? 7 : n + 2) || (r.type == 171 && p[6] > 100)) return false;
                unsigned counts[6]{}, groups = 0;
                for (unsigned i = 0; i < n; ++i) if (p[i]) {
                    if (p[i] > 63 || (p[i] & (p[i] - 1))) return false;
                    ++counts[unsigned(__builtin_ctz(unsigned(p[i])))]; ++groups;
                }
                if (!groups || p[n] != int(groups)) return false;
                for (unsigned c = 0; c < 6; ++c) if (counts[c] &&
                    ((c < 5 && !(providers.attackColors & (1u << c))) || !add(PHOrbGoalMatch,1u << c,counts[c],3))) return false;
                return true;
            }
            case 193: return tail(4) && p[3] <= 100 && add(PHOrbGoalL,p[0]);
            case 220: case 221: return tail(2) && add(PHOrbGoalL,p[0]);
            case 151: return tail(3) && p[2] <= 100 && add(PHOrbGoalCross,32);
            case 209: return tail(1) && add(PHOrbGoalCross,32);
            case 235:
                if (p[4] > 100 || (p[1] != 0) == (p[2] != 0)) return false;
                return p[1] ? add(PHOrbGoalMatch,p[0],1,p[1]) : add(PHOrbGoalExact,p[0],1,p[2]);
            case 271: case 285: {
                static const unsigned ids[] = {27,48,60,78,126,22,23,24,25,26,79,80,81,45,50,73,74,75,76,77,20,82,133,134,135};
                const unsigned count = r.type == 271 ? 25 : 7;
                if (!tail(6) || !p[0] || unsigned(p[0]) >> count || p[2] > 100 || p[3] > 20) return false;
                for (unsigned i = 0; i < count; ++i) if ((unsigned(p[0]) & (1u << i)) &&
                    !awakening(r.type == 271 ? ids[i] : i < 5 ? 149 + i : i == 5 ? 44 : 59)) return false;
                return true;
            }
            default: return false;
        }
    }
};

bool CollectAssistLeaderGoals(const PHOrbSnapshot &state, uint32_t key1, uint32_t key2,
    PHOrbAssistRecoveryState &out, const uintptr_t profiles[6], unsigned profilesKnown) {
    ObservationTables tables{}; PHOrbComboBonusState providers{};
    PHBattleDungeonMemberRules rules{}; uint8_t leaderFlags = 0;
    if (!state.leadersValid || !ReadObservationTables(state.identity.header,tables) ||
        !PHReadBattleDungeonMemberRules(state.identity.impl,rules) || !rules.address ||
        !PHReadU8(rules.address + 32,&leaderFlags) || (leaderFlags & 0x80u)) return false;
    // Structural pass only: discover the required provider classes and reject
    // unknown clauses before expensive awakening reads. Nothing from this pass
    // can authorize a route. The second pass uses actual current providers.
    PHOrbComboBonusState structural{};
    structural.attackColors = structural.columnColors = 31; structural.pairedAwakenings = 7;
    for (auto &colors : structural.awakeningColors) colors = 31;
    AssistLeaderReader scan{tables,structural,{},UINT64_C(14695981039346656037),32,0};
    uint32_t skills[2]{}, ids[2]{}; uintptr_t parameters[2]{};
    unsigned index = 0;
    for (unsigned slot : {0u,5u}) {
        const auto &m = state.automation.members[slot];
        const uintptr_t address = state.identity.impl + PHBattleMemberOffset + slot * PHBattleMemberStride;
        uint32_t id = 0, skill = 0; uintptr_t parameter = 0, actual = 0; uint8_t active = 0;
        if (!m.active || m.bound || m.temporaryTurns || !PHReadU8(address,&active) || active != 1 ||
            !PHReadU32(address + PHBattleCatalogIDOffset,&id) || !ObservationCard(tables,id,parameter) ||
            !PHReadPointer(address + PHBattleCardParamOffset,&actual) || actual != parameter ||
            !PHReadU32(parameter + PHOrbLeaderSkillOffset,&skill) || !scan.skill(skill)) return false;
        skills[index] = skill; ids[index] = id; parameters[index++] = parameter;
    }
    if (!CollectComboBonus(state,key1,key2,providers,scan.requiredProviders,profiles,profilesKnown)) return false;
    AssistLeaderReader reader{tables,providers,{},UINT64_C(14695981039346656037),32,0};
    for (uint32_t skill : skills) if (!reader.skill(skill)) return false;
    if (reader.signature != scan.signature) return false;
    reader.mix(providers.sourceSignature);
    reader.mix(providers.attackColors); reader.mix(providers.pairedAwakenings); reader.mix(providers.columnColors);
    for (unsigned mask : providers.awakeningColors) reader.mix(mask);
    for (unsigned i = 0; i < 2; ++i) { reader.mix(ids[i]); reader.mix(parameters[i]); }
    out.leaderGoals = reader.goals; out.leaderSignature = reader.signature;
    out.leaderGoalsKnown = true;
    return true;
}
