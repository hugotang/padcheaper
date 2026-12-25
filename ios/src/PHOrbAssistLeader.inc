// Composite children are independent. A readable, unsupported leaf keeps the
// saved recipe and contributes no goals. Invalid record trees invalidate the read.
struct AssistLeaderReader {
    const ObservationTables &tables;
    const PHOrbComboBonusState &providers;
    unsigned skillUses;
    bool ordinarySolo;
    PHOrbGoalSet goals{};
    PHOrbGoalSet shieldGoals{};
    PHOrbGoalSet attackGoals{};
    PHOrbGoalSet recoveryGoals{};
    unsigned attackMinimumCombo = 0;
    PHOrbAttackScale scales[4]{};
    unsigned scaleCount=0;
    unsigned scaleKinds=0;
    bool scalesKnown=true;
    bool scalingSupported=false;
    bool fixedAnyMatchColors=false;
    bool attackClausesKnown = true, hasAttackMultiplier = false;
    unsigned shieldMinimumCombo = 0;
    uint64_t signature = UINT64_C(14695981039346656037);
    unsigned budget = 32;
    unsigned requiredProviders = 0;
    unsigned minimumTotalCombo = 0, minimumSkillUses = 0, recoverySkillUses = 0;
    bool complete = true, attackFloorKnown = true, shieldComplete = true, overflow = false, shieldOverflow = false;
    bool missingProvider = false, attackUnavailable = false, shieldUnavailable = false;

    void mix(uint64_t value) {
        for (unsigned i = 0; i < 8; ++i) { signature ^= uint8_t(value >> (8 * i)); signature *= UINT64_C(1099511628211); }
    }
    bool merge(PHOrbGoalSet &set, unsigned kind, unsigned colors, unsigned count, unsigned length) {
        if (kind > PHOrbGoalPureColumn || colors > 63 || !count || count > 14 || length > PHOrbMaxCells) return false;
        for (unsigned i = 0; i < set.count; ++i) {
            auto &g = set.items[i];
            if (g.kind == kind && g.colors == colors && g.length == length) {
                g.count = uint8_t(std::max(unsigned(g.count),count)); return PHOrbGoalsValid(&set);
            }
        }
        if (set.count == PHOrbMaxGoals) return false;
        set.items[set.count++] = {uint8_t(kind),uint8_t(colors),uint8_t(count),uint8_t(length)};
        return PHOrbGoalsValid(&set);
    }
    bool add(unsigned kind, unsigned colors, unsigned count = 1, unsigned length = 0) {
        if (merge(goals,kind,colors,count,length)) return true;
        if (goals.count == PHOrbMaxGoals) overflow = true;
        return false;
    }
    // Shield fields of the supported native record layouts.
    static bool grantsShield(const SkillDiagnosticRecord &r) {
        switch (r.type) {
            case 151: case 169: case 271: case 285: return r.params[2] > 0;
            case 170: case 182: case 193: return r.params[3] > 0;
            case 171: return r.params[6] > 0;
            case 235: return r.params[4] > 0;
            default: return false;
        }
    }
    // Percent 100 is neutral. Positive Combo, follow-up or RCV fields of
    // the same record do not turn its board trigger into an ATK requirement.
    static int attackPercent(const SkillDiagnosticRecord &r) {
        const auto &p = r.params;
        switch (r.type) {
            case 98: case 166: return p[1];
            case 151: return p[0];
            case 66: case 169: case 193: case 270: case 271: case 285: return p[1];
            case 109: case 165: case 170: case 182: case 192: case 194: return p[2];
            case 164: case 171: return p[5];
            case 235: return p[3];
            // Static stat bonuses can be restricted to individual members.
            // Only a verified offensive activation can justify dropping a shield.
            case 121: case 129: case 163: case 177: case 185: case 186: return 0;
            case 162: case 178: case 197: case 199: case 200: case 201: case 206:
            case 209: case 219: case 220: case 221: case 223: return 0;
            default: return -1;
        }
    }
    bool colors(unsigned mask, unsigned count) {
        if (!mask || mask > 63 || !count || count > unsigned(__builtin_popcount(mask))) return false;
        const unsigned available = mask & (providers.attackColors | 32u);
        if (unsigned(__builtin_popcount(available)) < count) { missingProvider = true; return false; }
        if (count <= 2 && unsigned(__builtin_popcount(available)) == count) {
            for (unsigned c = 0; c < 6; ++c)
                if ((available & (1u << c)) && !add(PHOrbGoalMatch,1u << c,1,3)) return false;
            return true;
        }
        // A single colors goal also expresses "all five", leaving room for
        // heart, shape, recovery and total-Combo goals in the same plan.
        return add(PHOrbGoalColors,available,count);
    }
    bool awakening(unsigned id) {
        requiredProviders |= ComboProviderBit(id);
        auto active = [&](unsigned value) {
            if (!value) missingProvider = true;
            return value != 0;
        };
        const unsigned ids[] = {27,48,60,78,126};
        const unsigned shapes[] = {PHOrbGoalFour,PHOrbGoalSquare,PHOrbGoalL,PHOrbGoalCross,PHOrbGoalT};
        for (unsigned i = 0; i < 5; ++i) if (id == ids[i]) {
            return active(providers.awakeningColors[i]) && add(shapes[i],providers.awakeningColors[i]);
        }
        if (id >= 149 && id <= 153) {
            const unsigned mask = 1u << (id - 149);
            return active(providers.columnColors & mask) && add(PHOrbGoalPureColumn,mask);
        }
        if (id >= 133 && id <= 135) {
            const unsigned masks[] = {3,6,5}, index = id - 133;
            return active(providers.pairedAwakenings & (1u << index)) && colors(masks[index],2);
        }
        if (id >= 79 && id <= 81) {
            const unsigned count = id - 76, available = providers.attackColors & 31u;
            const unsigned owners = providers.rainbowOwnerColors[id - 79] & available;
            if (!active(owners) || !active(unsigned(__builtin_popcount(available)) >= count) || !colors(available,count)) return false;
            // If the threshold could be met entirely by other members'
            // attributes, require one attacking color of an effective holder.
            return unsigned(__builtin_popcount(available & ~owners)) < count || add(PHOrbGoalMatch,owners,1,3);
        }
        if (id >= 73 && id <= 77) {
            const unsigned color = 1u << (id - 73);
            return active(providers.colorComboColors & providers.attackColors & color) && add(PHOrbGoalMatch,color,2,3);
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
        if (r.type == 138) {
            bool ended = false; unsigned children = 0;
            for (int32_t child : p) {
                if (!child) { ended = true; continue; }
                if (ended || child < 0 || !skill(uint32_t(child),depth + 1)) return false;
                ++children;
            }
            return children > 0;
        }
        // A leaf with multiple requirements is atomic. Keep evidence for its
        // siblings even when one condition here lacks a provider or a model.
        const PHOrbGoalSet accumulated = goals;
        goals = {};
        missingProvider = false;
        const bool supported = clause(r);
        const PHOrbGoalSet additions = goals;
        goals = accumulated;
        // These native descriptors share storage within each leader. A later
        // constant/unsupported sibling can overwrite a previously read ramp.
        const unsigned scaleKind = r.type==165 || r.type==170 ? 1u :
            r.type==98 || r.type==166 || r.type==169 ? 2u : 0u;
        if (scaleKind && (scaleKinds&scaleKind)) scalesKnown=false;
        scaleKinds|=scaleKind;
        PHOrbAttackScale scale{};
        if (supported) {
            if (r.type==98) scale={p[1]/100.0,p[2]/100.0,0,uint8_t(p[0]),uint8_t(p[3])};
            if (r.type==166) scale={p[1]/100.0,p[3]/100.0,0,uint8_t(p[0]),uint8_t(p[5])};
            if (r.type==169) scale={p[1]/100.0,p[3]/100.0,0,uint8_t(p[0]),uint8_t(p[3] ? p[4] : p[0])};
            if (r.type==165) scale={p[2]/100.0,p[4]/100.0,uint8_t(p[0]),uint8_t(p[1]),uint8_t(p[1]+p[6])};
            if (r.type==170) scale={p[2]/100.0,p[4]/100.0,uint8_t(p[0]),uint8_t(p[1]),uint8_t(p[5] ? p[1]+p[5] : __builtin_popcount(unsigned(p[0])))};
            if (scale.base>=1 && scale.step>0) {
                if (scaleCount==4) scalesKnown=false;
                else scales[scaleCount++]=scale;
                if (scale.base==1) attackClausesKnown=false;
            }
        }
        const int attack = scale.step>0 && scale.maximum>scale.minimum ? 101 : attackPercent(r);
        const bool recoveryOnly = ordinarySolo && r.type == 164 && attack == 100 && p[6] > 100;
        const bool bindGrant = r.type == 213 && p[2] == 52;
        if (!bindGrant && (attack < 0 || (!supported && !(missingProvider && attack >= 0 && attack <= 100))))
            attackClausesKnown = false;
        if (supported) {
            const bool shield = grantsShield(r);
            if (attack > 100) {
                hasAttackMultiplier = true;
                if (r.type == 66 || r.type == 98 || r.type == 166 || r.type == 169)
                    attackMinimumCombo = std::max(attackMinimumCombo,unsigned(p[0])+
                        unsigned(scale.step>0 && scale.base<=1));
                for (unsigned i=0;i<additions.count;++i) {
                    const auto &g=additions.items[i];
                    if (!merge(attackGoals,g.kind,g.colors,g.count,g.length)) attackClausesKnown=false;
                }
            }
            if (shield && r.type == 169)
                shieldMinimumCombo = std::max(shieldMinimumCombo,unsigned(p[0]));
            for (unsigned i=0;i<additions.count;++i) {
                const auto &g = additions.items[i];
                // 164 and 171 share their group and ATK fields. Only 171 has
                // a shield here. A neutral-ATK 164 adds a separate RCV target.
                if (recoveryOnly) {
                    if (!merge(recoveryGoals,g.kind,g.colors,g.count,g.length)) complete = false;
                    continue;
                }
                if (!add(g.kind,g.colors,g.count,g.length)) complete = false;
                if (shield && !merge(shieldGoals,g.kind,g.colors,g.count,g.length)) shieldOverflow = true;
            }
        } else {
            complete = false;
            const bool shield = grantsShield(r);
            if (missingProvider && shield) shieldUnavailable = true;
            if (missingProvider && !shield && !recoveryOnly) attackUnavailable = true;
            // These leaves cannot change the board trigger of an independent
            // shield. Its effective providers are still read on this turn.
            const bool nonShield = r.type == 270 || r.type == 213 || (missingProvider && !shield) ||
                ((r.type == 271 || r.type == 285) && r.params[2] == 0);
            if (!nonShield) shieldComplete = false;
            // A bind-resistance grant adds no orb trigger of its own. Keep
            // the saved recipe on the first pass and use the live providers.
            if (!bindGrant && !(recoveryOnly && missingProvider)) attackFloorKnown = false;
        }
        return true;
    }
    bool clause(const SkillDiagnosticRecord &r) {
        const auto &p = r.params;
        // Fixed leaders use the native ten-orb wildcard. The same sufficient
        // six-colour subset as the catalog avoids planning poison/bomb clears.
        // Never truncate an unknown mask, or an attack-colour-count clause.
        const unsigned matchColors = fixedAnyMatchColors && p[0] == 1023 ? 63u : unsigned(p[0]);
        auto tail = [&](unsigned start) {
            for (unsigned i = start; i < 8; ++i) if (p[i]) return false;
            return true;
        };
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
            case 270:
                // The native threshold uses the same per-turn protected count
                // as the automation snapshot (23.6.1, 0x10061176C).
                if (!tail(3) || p[0] < 1 || p[0] > 255) return false;
                if (ordinarySolo && (p[1] == 0 || p[1] == 100) && p[2] > 100) {
                    recoverySkillUses = std::max(recoverySkillUses,unsigned(p[0]));
                    return true;
                }
                minimumSkillUses = std::max(minimumSkillUses,unsigned(p[0]));
                return skillUses >= unsigned(p[0]);
            case 66: case 169: case 223: {
                // The activation threshold remains mandatory. A separately
                // guarded ramp can rank additional actual Combo above it.
                if (!tail(r.type == 169 ? 5 : 2) || p[0] < 1 || p[0] > 100 ||
                    (r.type == 169 && (p[2] > 100 || (p[3] && (p[4]<p[0] || p[4]>100))))) return false;
                if (r.type==169 && (p[3] || p[4]) && !scalingSupported) return false;
                minimumTotalCombo = std::max(minimumTotalCombo,unsigned(p[0]));
                return true;
            }
            case 98: case 166: {
                const int cap=r.type==98 ? p[3] : p[5];
                if (!scalingSupported || !tail(r.type==98 ? 4 : 6) || p[0]<1 || p[0]>100 || p[1]<100 ||
                    cap<p[0] || cap>100) return false;
                minimumTotalCombo=std::max(minimumTotalCombo,unsigned(p[0]));
                return true;
            }
            case 109: case 219: case 200:
                return tail(3) && add(PHOrbGoalMatch,matchColors,1,p[1]);
            case 182:
                return tail(4) && p[3] <= 100 && add(PHOrbGoalMatch,matchColors,1,p[1]);
            case 192:
                if (!tail(4) || !p[0] || p[0] > 63) return false;
                for (unsigned c = 0; c < 6; ++c)
                    if ((unsigned(p[0]) & (1u << c)) && !add(PHOrbGoalMatch,1u << c,1,p[1])) return false;
                return true;
            case 194: return tail(4) && colors(p[0],p[1]);
            case 199: return tail(3) && colors(p[0],p[1]);
            case 165:
                if ((p[4] || p[5] || p[6]) && !scalingSupported) return false;
                return tail(7) && p[1]>=1 && p[1]<=6 && p[6]<=6-p[1] &&
                    (!p[4] || p[2]>=100) && colors(p[0],p[1]);
            case 170:
                if ((p[4] || p[5]) && !scalingSupported) return false;
                return tail(6) && p[3]<=100 && p[1]>=1 && p[1]<=6 && p[5]<=6-p[1] &&
                    (!p[4] || p[2]>=100) && colors(p[0],p[1]);
            case 164: case 171: case 201: case 206: {
                const unsigned n = r.type == 206 ? 5 : 4;
                if (!tail((r.type == 164 || r.type == 171) ? 7 : n + 2) || (r.type == 171 && p[6] > 100)) return false;
                if (r.type == 164 && (!ordinarySolo || p[5] < 100 || (p[5] == 100 && p[6] <= 100))) return false;
                unsigned counts[6]{}, groups = 0;
                for (unsigned i = 0; i < n; ++i) if (p[i]) {
                    if (p[i] > 63 || (p[i] & (p[i] - 1))) return false;
                    ++counts[unsigned(__builtin_ctz(unsigned(p[i])))]; ++groups;
                }
                if (!groups || p[n] != int(groups)) return false;
                for (unsigned c = 0; c < 6; ++c) if (counts[c]) {
                    if (c < 5 && !(providers.attackColors & (1u << c))) { missingProvider = true; return false; }
                    if (!add(PHOrbGoalMatch,1u << c,counts[c],3)) return false;
                }
                return true;
            }
            case 193: return tail(4) && p[3] <= 100 && add(PHOrbGoalL,matchColors);
            case 220: case 221: return tail(2) && add(PHOrbGoalL,matchColors);
            case 151: return tail(3) && p[2] <= 100 && add(PHOrbGoalCross,32);
            case 209: return tail(1) && add(PHOrbGoalCross,32);
            case 235:
                if (p[4] > 100 || (p[1] != 0) == (p[2] != 0)) return false;
                return p[1] ? add(PHOrbGoalMatch,matchColors,1,p[1]) : add(PHOrbGoalExact,matchColors,1,p[2]);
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
    PHOrbAssistRecoveryState &out, const uintptr_t profiles[6], unsigned profilesKnown, bool attackCodeKnown) {
    ObservationTables tables{}; PHOrbComboBonusState providers{};
    PHBattleDungeonMemberRules rules{}; uint8_t leaderFlags = 0;
    if (!state.leadersValid || !ReadObservationTables(state.identity.header,tables) ||
        !PHReadBattleDungeonMemberRules(state.identity.impl,rules) || !rules.address ||
        !PHReadU8(rules.address + 32,&leaderFlags) || (leaderFlags & 0x80u)) return false;
    // Discover provider classes and fingerprint both trees. Only the second
    // pass can publish goals, using the effective members in this capture.
    PHOrbComboBonusState structural{};
    structural.attackColors = structural.columnColors = 31; structural.pairedAwakenings = 7;
    for (auto &colors : structural.awakeningColors) colors = 31;
    structural.colorComboColors = 31;
    for (auto &colors : structural.rainbowOwnerColors) colors = 31;
    const bool ordinarySolo = state.multiplayer.kind == PHOrbMultiplayerNone && !state.leaderContext.known;
    AssistLeaderReader scan{tables,structural,state.automation.skillUses,ordinarySolo};
    scan.scalingSupported=attackCodeKnown;
    scan.fixedAnyMatchColors=state.multiplayer.kind==PHOrbMultiplayerFour && PHOrbLeaderContextReady(&state);
    uint32_t skills[2]{}, ids[2]{}; uintptr_t parameters[2]{};
    unsigned index = 0;
    for (unsigned slot : {0u,5u}) {
        // Four-player slot six is an inactive extra skill, not a helper.
        if (slot==5 && state.multiplayer.kind==PHOrbMultiplayerFour) {
            if (!PHOrbLeaderContextReady(&state) || !state.leaderContext.extraHelper) return false;
            continue;
        }
        const auto &m = state.automation.members[slot];
        const uintptr_t address = state.identity.impl + PHBattleMemberOffset + slot * PHBattleMemberStride;
        uint32_t id = 0, skill = 0; uintptr_t parameter = 0, actual = 0; uint8_t active = 0;
        if (!m.active || m.bound || m.temporaryTurns || !PHReadU8(address,&active) || active != 1 ||
            !PHReadU32(address + PHBattleCatalogIDOffset,&id) || !ObservationCard(tables,id,parameter) ||
            !PHReadPointer(address + PHBattleCardParamOffset,&actual) || actual != parameter ||
            !PHReadU32(parameter + PHOrbLeaderSkillOffset,&skill)) return false;
        if (ordinarySolo && (m.number != state.leaderNumbers[index] || id != m.nativeCatalogIDs[0])) return false;
        scan.scaleKinds=0;
        if (!scan.skill(skill)) return false;
        skills[index] = skill; ids[index] = id; parameters[index++] = parameter;
    }
    if (!CollectComboBonus(state,key1,key2,providers,scan.requiredProviders,profiles,profilesKnown)) return false;
    AssistLeaderReader reader{tables,providers,state.automation.skillUses,ordinarySolo};
    reader.scalingSupported=scan.scalingSupported;
    reader.fixedAnyMatchColors=scan.fixedAnyMatchColors;
    for (unsigned i=0;i<index;++i) {
        reader.scaleKinds=0;
        if (!reader.skill(skills[i])) return false;
    }
    if (reader.signature != scan.signature) return false;
    if (!reader.complete && !reader.goals.count && !reader.minimumTotalCombo && !reader.minimumSkillUses && !reader.overflow &&
        !reader.shieldUnavailable && !reader.attackUnavailable) return false;
    reader.mix(providers.sourceSignature);
    reader.mix(providers.attackColors); reader.mix(providers.pairedAwakenings); reader.mix(providers.columnColors);
    for (unsigned mask : providers.awakeningColors) reader.mix(mask);
    for (unsigned mask : providers.rainbowOwnerColors) reader.mix(mask);
    reader.mix(providers.colorComboColors);
    if (reader.minimumSkillUses || reader.recoverySkillUses) reader.mix(state.automation.skillUses);
    for (unsigned i = 0; i < 2; ++i) { reader.mix(ids[i]); reader.mix(parameters[i]); }
    out.leaderGoals = reader.goals; out.leaderSignature = reader.signature;
    std::memcpy(out.leaderSkillIDs,skills,sizeof(skills));
    if (reader.complete && reader.scalesKnown) {
        out.leaderAttackScaleCount=uint8_t(reader.scaleCount);
        std::memcpy(out.leaderAttackScales,reader.scales,sizeof(reader.scales));
    }
    out.leaderShieldGoals = reader.shieldGoals;
    out.leaderAttackGoals = reader.attackGoals;
    out.leaderRecoveryGoals = reader.recoveryGoals;
    out.leaderRecoverySkillUses = uint8_t(reader.recoverySkillUses);
    out.leaderAttackMinimumCombo = uint8_t(reader.attackMinimumCombo);
    out.leaderAttackGoalsKnown = reader.attackClausesKnown && reader.hasAttackMultiplier &&
        state.automation.skillUses >= reader.minimumSkillUses && providers.attackColors;
    // An attack-only turn also needs an actual attacking member/color. Shape
    // or colour goals wholly contained in the live attack mask already imply it.
    if (out.leaderAttackGoalsKnown) {
        bool hits = false;
        for (unsigned i=0;i<reader.attackGoals.count;++i) {
            const auto &g=reader.attackGoals.items[i];
            hits |= g.colors && !(g.colors & ~providers.attackColors);
        }
        if (!hits && !reader.merge(out.leaderAttackGoals,PHOrbGoalMatch,providers.attackColors,1,3))
            out.leaderAttackGoalsKnown=false;
    }
    out.leaderShieldMinimumCombo = uint8_t(reader.shieldMinimumCombo);
    out.leaderAttackFloorKnown = reader.attackFloorKnown && !reader.overflow;
    out.leaderShieldKnown = reader.shieldComplete && !reader.shieldUnavailable && !reader.shieldOverflow &&
        (reader.shieldGoals.count || reader.shieldMinimumCombo);
    out.leaderAttackUnavailable = reader.attackUnavailable || state.automation.skillUses < reader.minimumSkillUses;
    out.leaderShieldUnavailable = reader.shieldUnavailable;
    out.leaderGoalsKnown = reader.complete;
    out.leaderGoalsPartial = !reader.complete;
    out.leaderGoalOverflow = reader.overflow;
    out.leaderMinimumTotalCombo = uint8_t(reader.minimumTotalCombo);
    out.leaderMinimumSkillUses = uint8_t(reader.minimumSkillUses);
    return true;
}
