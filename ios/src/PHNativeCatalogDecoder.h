#pragma once

#include "PHBattleModel.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

// Pure read-only decoder for JP PAD's in-memory catalog (840-byte Card rows),
// skill table (52-byte Skill rows), and 24-byte StringPool buffers.
// Offsets match JP PAD 23.7.0 (sub_10053FCF4 / sub_1006994E0 / sub_1005407BC /
// sub_1006AC8D0 / sub_100046A10). No game memory is mutated here.
namespace ph_native_catalog {

static constexpr size_t kCardStride = 840;
static constexpr size_t kSkillStride = 52;
static constexpr uint32_t kMaxCatalogCount = 30000;
static constexpr uint32_t kMaxSkillCount = 0x20000;
static constexpr uint32_t kMaxPoolBytes = 64u * 1024u * 1024u;
static constexpr size_t kDefaultMaxDeltaCards = 4096;

struct MemoryView {
    int32_t catalogVersion = -1;
    int32_t skillVersion = -1;
    const uint8_t *cards = nullptr;
    uint32_t cardCount = 0;
    const char *cardPool = nullptr;
    uint32_t cardPoolBytes = 0;
    const uint8_t *skills = nullptr;
    uint32_t skillCount = 0;
    const char *skillPool = nullptr;
    uint32_t skillPoolBytes = 0;
};

struct Query {
    // Optional 8192-byte bitset indexed by encyclopedia number (0..65535).
    // When provided, every enabled card NOT in this mask is emitted.
    // When null, every enabled card up to maxCards is emitted.
    const uint8_t *bundledMask = nullptr;
    size_t bundledMaskBytes = 0;
    // Optional encyclopedia numbers (e.g. current library / recent cards)
    // whose records are always refreshed from native memory even when present
    // in bundledMask, so card/skill buffs take effect immediately.
    const uint16_t *refreshNumbers = nullptr;
    size_t refreshCount = 0;
    size_t maxCards = kDefaultMaxDeltaCards;
};

struct Card {
    uint16_t id = 0;           // Encyclopedia number (after PHBattleNumberForCatalogID)
    std::string name;
    std::vector<int> attrs;    // [main, sub?, third?], 0..4 or 6 (colorless)
    uint16_t editorMaxLevel = 1;
    uint16_t baseMaxLevel = 1;
    uint16_t limitBreakIncr = 0;
    uint16_t maxSkill = 1;
    std::vector<int> awakenings;
    std::vector<int> superAwakenings;
    uint16_t syncAwakening = 0;
    bool canAssist = false;
    uint8_t latentSlots = 6;
    std::string aliases;
    std::vector<int> types;
    int32_t hpMin = 0, hpMax = 0;
    float hpScale = 1.0f;
    int32_t atkMin = 0, atkMax = 0;
    float atkScale = 1.0f;
    int32_t rcvMin = 0, rcvMax = 0;
    float rcvScale = 1.0f;
    uint32_t leaderSkillId = 0;
    std::vector<uint16_t> henshinTo;
    uint8_t rarity = 0;
    uint16_t collabId = 0;
    uint32_t activeSkillId = 0;
};

struct LeaderSkill {
    uint32_t id = 0;
    uint16_t type = 0;
    std::vector<int32_t> params;
};

struct ActiveSkill {
    uint32_t id = 0;
    uint16_t type = 0;
    std::vector<int32_t> params;
    uint16_t maxLevel = 1;
    uint16_t initialCooldown = 0;
    std::string name;
    std::string description;
};

struct Delta {
    int32_t catalogVersion = -1;
    int32_t skillVersion = -1;
    uint32_t totalNativeCards = 0;
    bool truncated = false;
    std::vector<Card> cards;
    std::vector<LeaderSkill> leaderSkills;
    std::vector<ActiveSkill> activeSkills;
};

namespace detail {

template <typename T>
inline T Load(const uint8_t *base, size_t offset) {
    T value{};
    std::memcpy(&value, base + offset, sizeof(T));
    return value;
}

// Extract a NUL-terminated UTF-8 string from a StringPool, replacing invalid
// UTF-8 sequences with '?' so downstream NSString/JSON encoding never fails.
inline std::string ReadPoolString(const char *pool, uint32_t poolBytes, uint32_t offset, size_t maxBytes) {
    if (!pool || !poolBytes || offset >= poolBytes) return {};
    const size_t limit = std::min<size_t>(poolBytes - offset, maxBytes);
    const unsigned char *p = reinterpret_cast<const unsigned char *>(pool + offset);
    size_t len = 0;
    while (len < limit && p[len] != 0) ++len;
    std::string out;
    out.reserve(len);
    size_t i = 0;
    while (i < len) {
        const unsigned char c = p[i];
        if (c < 0x80) {
            if (c >= 0x20 || c == '\n' || c == '\t') out.push_back(static_cast<char>(c));
            ++i;
        } else if ((c & 0xE0) == 0xC0 && i + 1 < len && (p[i + 1] & 0xC0) == 0x80 && c >= 0xC2) {
            out.append(reinterpret_cast<const char *>(p + i), 2);
            i += 2;
        } else if ((c & 0xF0) == 0xE0 && i + 2 < len && (p[i + 1] & 0xC0) == 0x80 && (p[i + 2] & 0xC0) == 0x80 &&
                   !(c == 0xE0 && p[i + 1] < 0xA0) && !(c == 0xED && p[i + 1] >= 0xA0)) {
            out.append(reinterpret_cast<const char *>(p + i), 3);
            i += 3;
        } else if ((c & 0xF8) == 0xF0 && i + 3 < len && (p[i + 1] & 0xC0) == 0x80 && (p[i + 2] & 0xC0) == 0x80 &&
                   (p[i + 3] & 0xC0) == 0x80 && !(c == 0xF0 && p[i + 1] < 0x90) &&
                   !(c == 0xF4 && p[i + 1] >= 0x90) && c <= 0xF4) {
            out.append(reinterpret_cast<const char *>(p + i), 4);
            i += 4;
        } else {
            out.push_back('?');
            ++i;
        }
    }
    return out;
}

inline std::string FormatAliases(const std::string &raw) {
    std::string out;
    out.reserve(raw.size());
    bool prevSpace = true;
    for (char c : raw) {
        if (c == '|' || c == ' ' || c == '\t' || c == '\n') {
            if (!prevSpace) {
                out.push_back(' ');
                prevSpace = true;
            }
        } else {
            out.push_back(c);
            prevSpace = false;
        }
    }
    if (!out.empty() && out.back() == ' ') out.pop_back();
    if (out.size() > 400) {
        size_t cut = 400;
        while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0) == 0x80) --cut;
        out.resize(cut);
    }
    return out;
}

inline bool BundledContains(const Query &query, uint16_t number) {
    if (!query.bundledMask) return false;
    const size_t byteIndex = number >> 3;
    if (byteIndex >= query.bundledMaskBytes) return false;
    return (query.bundledMask[byteIndex] & (1u << (number & 7u))) != 0;
}

inline bool CardEnabledAt(const MemoryView &mem, uint32_t rawID, uint16_t *outNumber) {
    if (!rawID || rawID >= mem.cardCount) return false;
    uint16_t number = 0;
    if (!PHBattleNumberForCatalogID(rawID, &number) || !number || number > 65435) return false;
    const uint8_t *row = mem.cards + static_cast<size_t>(rawID) * kCardStride;
    if (Load<uint32_t>(row, 0x000) != rawID) return false;
    const uint16_t flags = Load<uint16_t>(row, 0x33A);
    if (!(flags & 2u)) return false;
    const uint16_t baseLevel = Load<uint16_t>(row, 0x014);
    if (!baseLevel || baseLevel > 120) return false;
    const uint32_t nameOffset = Load<uint32_t>(row, 0x004);
    if (!nameOffset || nameOffset >= mem.cardPoolBytes) return false;
    if (mem.cardPool[nameOffset] == '\0') return false;
    const float hpScale = Load<float>(row, 0x02C);
    const float atkScale = Load<float>(row, 0x038);
    const float rcvScale = Load<float>(row, 0x044);
    if (!std::isfinite(hpScale) || !std::isfinite(atkScale) || !std::isfinite(rcvScale)) return false;
    if (outNumber) *outNumber = number;
    return true;
}

inline std::vector<int32_t> ReadSkillParams(const uint8_t *skillRow) {
    int32_t raw[8];
    for (unsigned i = 0; i < 8; ++i) raw[i] = Load<int32_t>(skillRow, 0x14 + i * 4);
    size_t count = 8;
    while (count > 0 && raw[count - 1] == 0) --count;
    return std::vector<int32_t>(raw, raw + count);
}

inline std::vector<uint32_t> ActiveChildren(uint16_t type, const std::vector<int32_t> &params) {
    std::vector<uint32_t> out;
    size_t start = 0;
    if (type == 116 || type == 118 || type == 232 || type == 233) {
        start = 0;
    } else if (type == 248) {
        start = 1;
    } else {
        return out;
    }
    for (size_t i = start; i < params.size(); ++i) {
        if (params[i] > 0) out.push_back(static_cast<uint32_t>(params[i]));
    }
    return out;
}

inline void CollectTransformTargets(const MemoryView &mem, uint32_t skillID, std::vector<uint32_t> &ancestors,
                                    std::vector<uint32_t> &rawTargets) {
    if (!skillID || skillID >= mem.skillCount || ancestors.size() >= 16) return;
    if (std::find(ancestors.begin(), ancestors.end(), skillID) != ancestors.end()) return;
    const uint8_t *row = mem.skills + static_cast<size_t>(skillID) * kSkillStride;
    const uint16_t type = Load<uint16_t>(row, 0x0C);
    const auto params = ReadSkillParams(row);
    if (type == 202) {
        if (!params.empty() && params[0] > 0) {
            const uint32_t target = static_cast<uint32_t>(params[0]);
            if (std::find(rawTargets.begin(), rawTargets.end(), target) == rawTargets.end())
                rawTargets.push_back(target);
        }
        return;
    }
    if (type == 236) {
        for (int32_t value : params) {
            if (value > 0) {
                const uint32_t target = static_cast<uint32_t>(value);
                if (std::find(rawTargets.begin(), rawTargets.end(), target) == rawTargets.end())
                    rawTargets.push_back(target);
            }
        }
        return;
    }
    const auto children = ActiveChildren(type, params);
    if (children.empty()) return;
    ancestors.push_back(skillID);
    for (uint32_t child : children) CollectTransformTargets(mem, child, ancestors, rawTargets);
    ancestors.pop_back();
}

inline bool CollectLeaderSkill(const MemoryView &mem, uint32_t skillID, std::vector<uint32_t> &ancestors,
                               std::map<uint32_t, LeaderSkill> &out) {
    if (!skillID) return true;
    if (skillID >= mem.skillCount || ancestors.size() >= 12) return false;
    if (std::find(ancestors.begin(), ancestors.end(), skillID) != ancestors.end()) return false;
    if (out.find(skillID) != out.end()) return true;
    const uint8_t *row = mem.skills + static_cast<size_t>(skillID) * kSkillStride;
    LeaderSkill record;
    record.id = skillID;
    record.type = Load<uint16_t>(row, 0x0C);
    record.params = ReadSkillParams(row);
    out[skillID] = record;
    if (record.type == 138) {
        ancestors.push_back(skillID);
        for (int32_t child : record.params) {
            if (child > 0) CollectLeaderSkill(mem, static_cast<uint32_t>(child), ancestors, out);
        }
        ancestors.pop_back();
    }
    return true;
}

inline bool CollectActiveSkill(const MemoryView &mem, uint32_t skillID, std::vector<uint32_t> &ancestors,
                               std::map<uint32_t, ActiveSkill> &out) {
    if (!skillID) return true;
    if (skillID >= mem.skillCount || ancestors.size() >= 16) return false;
    if (std::find(ancestors.begin(), ancestors.end(), skillID) != ancestors.end()) return false;
    if (out.find(skillID) != out.end()) return true;
    const uint8_t *row = mem.skills + static_cast<size_t>(skillID) * kSkillStride;
    ActiveSkill record;
    record.id = skillID;
    record.type = Load<uint16_t>(row, 0x0C);
    record.params = ReadSkillParams(row);
    record.maxLevel = std::max<uint16_t>(1, Load<uint16_t>(row, 0x0E));
    record.initialCooldown = Load<uint16_t>(row, 0x10);
    record.name = ReadPoolString(mem.skillPool, mem.skillPoolBytes, Load<uint32_t>(row, 0x00), 256);
    record.description = ReadPoolString(mem.skillPool, mem.skillPoolBytes, Load<uint32_t>(row, 0x04), 1024);
    // Keep type 202 / 236 params in encyclopedia numbering to match team-catalog.json.
    if (record.type == 202 && !record.params.empty() && record.params[0] > 0) {
        uint16_t num = 0;
        if (PHBattleNumberForCatalogID(static_cast<uint32_t>(record.params[0]), &num)) record.params[0] = num;
    } else if (record.type == 236) {
        for (int32_t &value : record.params) {
            uint16_t num = 0;
            if (value > 0 && PHBattleNumberForCatalogID(static_cast<uint32_t>(value), &num)) value = num;
        }
    }
    const auto children = ActiveChildren(record.type, record.params);
    out[skillID] = std::move(record);
    if (!children.empty()) {
        ancestors.push_back(skillID);
        for (uint32_t child : children) CollectActiveSkill(mem, child, ancestors, out);
        ancestors.pop_back();
    }
    return true;
}

}  // namespace detail

inline bool DecodeDelta(const MemoryView &mem, const Query &query, Delta &out) {
    out = {};
    if (mem.catalogVersion < 0 || mem.skillVersion < 0 ||
        !mem.cards || !mem.cardCount || mem.cardCount > kMaxCatalogCount ||
        !mem.cardPool || !mem.cardPoolBytes || mem.cardPoolBytes > kMaxPoolBytes ||
        !mem.skills || !mem.skillCount || mem.skillCount > kMaxSkillCount ||
        !mem.skillPool || !mem.skillPoolBytes || mem.skillPoolBytes > kMaxPoolBytes) {
        return false;
    }
    out.catalogVersion = mem.catalogVersion;
    out.skillVersion = mem.skillVersion;

    std::set<uint16_t> refreshSet;
    if (query.refreshNumbers && query.refreshCount) {
        for (size_t i = 0; i < query.refreshCount; ++i) {
            if (query.refreshNumbers[i] > 0 && query.refreshNumbers[i] <= 65435)
                refreshSet.insert(query.refreshNumbers[i]);
        }
    }

    std::vector<uint32_t> queue;
    std::set<uint32_t> queued;
    auto enqueue = [&](uint32_t rawID) {
        if (queued.count(rawID)) return;
        if (query.maxCards && queued.size() >= query.maxCards) {
            out.truncated = true;
            return;
        }
        queued.insert(rawID);
        queue.push_back(rawID);
    };

    for (uint32_t rawID = 1; rawID < mem.cardCount; ++rawID) {
        uint16_t number = 0;
        if (!detail::CardEnabledAt(mem, rawID, &number)) continue;
        ++out.totalNativeCards;
        const bool isNew = !detail::BundledContains(query, number);
        const bool isRefresh = refreshSet.count(number) != 0;
        if (isNew || isRefresh) enqueue(rawID);
    }

    std::map<uint32_t, LeaderSkill> leaders;
    std::map<uint32_t, ActiveSkill> actives;
    std::map<uint16_t, Card> cardsByNumber;

    for (size_t qIndex = 0; qIndex < queue.size(); ++qIndex) {
        const uint32_t rawID = queue[qIndex];
        uint16_t number = 0;
        if (!detail::CardEnabledAt(mem, rawID, &number)) continue;
        const uint8_t *row = mem.cards + static_cast<size_t>(rawID) * kCardStride;

        Card card;
        card.id = number;
        card.name = detail::ReadPoolString(mem.cardPool, mem.cardPoolBytes, detail::Load<uint32_t>(row, 0x004), 256);
        if (card.name.empty()) continue;
        const uint32_t altOffset = detail::Load<uint32_t>(row, 0x008);
        if (altOffset && altOffset < mem.cardPoolBytes) {
            card.aliases = detail::FormatAliases(detail::ReadPoolString(mem.cardPool, mem.cardPoolBytes, altOffset, 512));
        }

        const int8_t rawAttrs[3] = {
            detail::Load<int8_t>(row, 0x00C),
            detail::Load<int8_t>(row, 0x0CC),
            detail::Load<int8_t>(row, 0x0D8),
        };
        auto validAttr = [](int8_t a) { return (a >= 0 && a <= 4) || a == 6; };
        int lastAttr = -1;
        for (int s = 0; s < 3; ++s) {
            if (validAttr(rawAttrs[s])) lastAttr = s;
        }
        for (int s = 0; s <= lastAttr; ++s) {
            card.attrs.push_back(validAttr(rawAttrs[s]) ? static_cast<int>(rawAttrs[s]) : -1);
        }

        const int8_t rawTypes[3] = {
            detail::Load<int8_t>(row, 0x050),
            detail::Load<int8_t>(row, 0x051),
            detail::Load<int8_t>(row, 0x0B2),
        };
        for (int8_t t : rawTypes) {
            if (t >= 0 && t <= 15) card.types.push_back(static_cast<int>(t));
        }

        card.rarity = detail::Load<uint8_t>(row, 0x00D);
        card.baseMaxLevel = detail::Load<uint16_t>(row, 0x014);
        const int16_t limitSigned = detail::Load<int16_t>(row, 0x340);
        card.limitBreakIncr = limitSigned > 0 ? static_cast<uint16_t>(limitSigned) : 0;
        card.editorMaxLevel = card.limitBreakIncr > 0 ? 120 : card.baseMaxLevel;

        card.hpMin = detail::Load<int32_t>(row, 0x024);
        card.hpMax = detail::Load<int32_t>(row, 0x028);
        card.hpScale = detail::Load<float>(row, 0x02C);
        card.atkMin = detail::Load<int32_t>(row, 0x030);
        card.atkMax = detail::Load<int32_t>(row, 0x034);
        card.atkScale = detail::Load<float>(row, 0x038);
        card.rcvMin = detail::Load<int32_t>(row, 0x03C);
        card.rcvMax = detail::Load<int32_t>(row, 0x040);
        card.rcvScale = detail::Load<float>(row, 0x044);

        const uint16_t flags = detail::Load<uint16_t>(row, 0x33A);
        card.canAssist = (flags & 1u) != 0;
        card.latentSlots = (flags & 0x20u) ? 8 : 6;
        card.collabId = detail::Load<uint16_t>(row, 0x338);
        card.syncAwakening = detail::Load<uint16_t>(row, 0x314);

        for (unsigned i = 0; i < 10; ++i) {
            const int16_t aw = detail::Load<int16_t>(row, 0x2EC + i * 2);
            if (aw < 1) break;
            if (aw <= 255) card.awakenings.push_back(static_cast<int>(aw));
        }

        const uint16_t superCount = detail::Load<uint16_t>(row, 0x30E);
        const uint32_t superOffset = detail::Load<uint32_t>(row, 0x310);
        if (superCount > 0 && superCount <= 16 && superOffset <= mem.cardPoolBytes &&
            superCount <= mem.cardPoolBytes - superOffset) {
            const uint8_t *sp = reinterpret_cast<const uint8_t *>(mem.cardPool + superOffset);
            for (unsigned i = 0; i < superCount; ++i) {
                if (sp[i] >= 1) card.superAwakenings.push_back(static_cast<int>(sp[i]));
            }
        }

        const uint32_t activeID = detail::Load<uint32_t>(row, 0x054);
        const uint32_t leaderID = detail::Load<uint32_t>(row, 0x05C);
        card.activeSkillId = activeID < mem.skillCount ? activeID : 0;
        card.leaderSkillId = leaderID < mem.skillCount ? leaderID : 0;
        if (card.activeSkillId) {
            const uint8_t *srow = mem.skills + static_cast<size_t>(card.activeSkillId) * kSkillStride;
            card.maxSkill = std::max<uint16_t>(1, detail::Load<uint16_t>(srow, 0x0E));
        }

        std::vector<uint32_t> ancestors;
        if (card.leaderSkillId) detail::CollectLeaderSkill(mem, card.leaderSkillId, ancestors, leaders);
        ancestors.clear();
        if (card.activeSkillId) {
            detail::CollectActiveSkill(mem, card.activeSkillId, ancestors, actives);
            ancestors.clear();
            std::vector<uint32_t> rawTargets;
            detail::CollectTransformTargets(mem, card.activeSkillId, ancestors, rawTargets);
            for (uint32_t rawTarget : rawTargets) {
                uint16_t targetNum = 0;
                if (!detail::CardEnabledAt(mem, rawTarget, &targetNum)) continue;
                card.henshinTo.push_back(targetNum);
                // Ensure every transform target of an emitted card is also emitted
                // so newly added or buffed transform chains remain complete.
                enqueue(rawTarget);
            }
        }

        cardsByNumber[number] = std::move(card);
    }

    out.cards.reserve(cardsByNumber.size());
    for (auto &kv : cardsByNumber) out.cards.push_back(std::move(kv.second));
    out.leaderSkills.reserve(leaders.size());
    for (auto &kv : leaders) out.leaderSkills.push_back(std::move(kv.second));
    out.activeSkills.reserve(actives.size());
    for (auto &kv : actives) out.activeSkills.push_back(std::move(kv.second));
    return true;
}

}  // namespace ph_native_catalog
