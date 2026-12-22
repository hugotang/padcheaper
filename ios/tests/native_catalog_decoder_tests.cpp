#include "PHNativeCatalogDecoder.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <vector>

namespace {

unsigned gFailures = 0;

void Check(bool ok, const char *message) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        ++gFailures;
    }
}

template <typename T>
void Store(std::vector<uint8_t> &buf, size_t base, size_t offset, T value) {
    std::memcpy(buf.data() + base + offset, &value, sizeof(T));
}

uint32_t AppendString(std::vector<char> &pool, const std::string &text) {
    const uint32_t offset = static_cast<uint32_t>(pool.size());
    pool.insert(pool.end(), text.begin(), text.end());
    pool.push_back('\0');
    return offset;
}

uint32_t AppendBytes(std::vector<char> &pool, const std::vector<uint8_t> &bytes) {
    const uint32_t offset = static_cast<uint32_t>(pool.size());
    for (uint8_t b : bytes) pool.push_back(static_cast<char>(b));
    return offset;
}

struct SyntheticMemory {
    std::vector<uint8_t> cards;
    std::vector<char> cardPool;
    std::vector<uint8_t> skills;
    std::vector<char> skillPool;
    uint32_t cardCount = 0;
    uint32_t skillCount = 0;

    SyntheticMemory(uint32_t cardsN, uint32_t skillsN)
        : cards(static_cast<size_t>(cardsN) * ph_native_catalog::kCardStride, 0),
          skills(static_cast<size_t>(skillsN) * ph_native_catalog::kSkillStride, 0),
          cardCount(cardsN),
          skillCount(skillsN) {
        AppendString(cardPool, "-");
        AppendString(skillPool, "-");
    }

    void SetCard(uint32_t rawID, const std::string &name, const std::string &altName,
                 int8_t a1, int8_t a2, int8_t a3,
                 int8_t t1, int8_t t2, int8_t t3,
                 uint8_t rarity, uint16_t baseMax, uint16_t limitIncr,
                 int32_t hpMin, int32_t hpMax, float hpScale,
                 int32_t atkMin, int32_t atkMax, float atkScale,
                 int32_t rcvMin, int32_t rcvMax, float rcvScale,
                 uint32_t activeSkill, uint32_t leaderSkill,
                 const std::vector<int16_t> &awakenings,
                 const std::vector<uint8_t> &supers,
                 uint16_t syncAwakening, uint16_t collabId, uint16_t flags) {
        const size_t base = static_cast<size_t>(rawID) * ph_native_catalog::kCardStride;
        Store<uint32_t>(cards, base, 0x000, rawID);
        Store<uint32_t>(cards, base, 0x004, AppendString(cardPool, name));
        Store<uint32_t>(cards, base, 0x008, altName.empty() ? 0u : AppendString(cardPool, altName));
        Store<int8_t>(cards, base, 0x00C, a1);
        Store<uint8_t>(cards, base, 0x00D, rarity);
        Store<uint16_t>(cards, base, 0x014, baseMax);
        Store<int32_t>(cards, base, 0x024, hpMin);
        Store<int32_t>(cards, base, 0x028, hpMax);
        Store<float>(cards, base, 0x02C, hpScale);
        Store<int32_t>(cards, base, 0x030, atkMin);
        Store<int32_t>(cards, base, 0x034, atkMax);
        Store<float>(cards, base, 0x038, atkScale);
        Store<int32_t>(cards, base, 0x03C, rcvMin);
        Store<int32_t>(cards, base, 0x040, rcvMax);
        Store<float>(cards, base, 0x044, rcvScale);
        Store<int8_t>(cards, base, 0x050, t1);
        Store<int8_t>(cards, base, 0x051, t2);
        Store<uint32_t>(cards, base, 0x054, activeSkill);
        Store<uint32_t>(cards, base, 0x05C, leaderSkill);
        Store<int8_t>(cards, base, 0x0B2, t3);
        Store<int8_t>(cards, base, 0x0CC, a2);
        Store<int8_t>(cards, base, 0x0D8, a3);
        for (size_t i = 0; i < awakenings.size() && i < 10; ++i) {
            Store<int16_t>(cards, base, 0x2EC + i * 2, awakenings[i]);
        }
        Store<uint16_t>(cards, base, 0x30E, static_cast<uint16_t>(supers.size()));
        Store<uint32_t>(cards, base, 0x310, supers.empty() ? 0u : AppendBytes(cardPool, supers));
        Store<uint16_t>(cards, base, 0x314, syncAwakening);
        Store<uint16_t>(cards, base, 0x338, collabId);
        Store<uint16_t>(cards, base, 0x33A, flags);
        Store<uint16_t>(cards, base, 0x340, limitIncr);
    }

    void SetSkill(uint32_t id, uint16_t type, uint16_t maxLevel, uint16_t cooldown,
                  const std::string &name, const std::string &desc,
                  const std::vector<int32_t> &params) {
        const size_t base = static_cast<size_t>(id) * ph_native_catalog::kSkillStride;
        Store<uint32_t>(skills, base, 0x00, AppendString(skillPool, name));
        Store<uint32_t>(skills, base, 0x04, AppendString(skillPool, desc));
        Store<uint16_t>(skills, base, 0x0C, type);
        Store<uint16_t>(skills, base, 0x0E, maxLevel);
        Store<uint16_t>(skills, base, 0x10, cooldown);
        Store<int16_t>(skills, base, 0x12, -1);
        for (size_t i = 0; i < params.size() && i < 8; ++i) {
            Store<int32_t>(skills, base, 0x14 + i * 4, params[i]);
        }
    }

    ph_native_catalog::MemoryView View() const {
        ph_native_catalog::MemoryView v;
        v.catalogVersion = 2370;
        v.skillVersion = 4201;
        v.cards = cards.data();
        v.cardCount = cardCount;
        v.cardPool = cardPool.data();
        v.cardPoolBytes = static_cast<uint32_t>(cardPool.size());
        v.skills = skills.data();
        v.skillCount = skillCount;
        v.skillPool = skillPool.data();
        v.skillPoolBytes = static_cast<uint32_t>(skillPool.size());
        return v;
    }
};

void TestDeltaAndEncoding() {
    SyntheticMemory mem(14700, 300);

    // Skills:
    // 10 = composite leader (138) -> [11, 12]
    mem.SetSkill(10, 138, 1, 0, "新隊長技", "合成隊長", {11, 12});
    mem.SetSkill(11, 129, 1, 0, "", "", {31, 0, 250, 250, 250});
    mem.SetSkill(12, 182, 1, 0, "", "", {0, 6, 0, 0, 50});
    // 20 = composite active (116) -> [21 (fire shield with interior 0!), 22 (transform to raw 14601)]
    mem.SetSkill(20, 116, 6, 25, "変身テスト", "火軽減＋変身", {21, 22});
    mem.SetSkill(21, 21, 1, 0, "", "", {3, 0, 50}); // attr 0 (fire) MUST be preserved!
    mem.SetSkill(22, 202, 1, 0, "", "", {14601});   // raw catalog ID 14601 -> encyclopedia #14501
    // 30 = evolved skill (232) -> [31, 32] where 32 is delayed (248) -> [1, 33]
    mem.SetSkill(30, 232, 5, 10, "進化スキル", "2段階", {31, 32});
    mem.SetSkill(31, 3, 1, 6, "第一段階", "35%軽減", {2, 35});
    mem.SetSkill(32, 248, 1, 4, "第二段階", "1T後盾", {1, 33});
    mem.SetSkill(33, 3, 1, 4, "", "", {3, 50});
    // 40 = cyclic active skill (must not hang)
    mem.SetSkill(40, 116, 1, 5, "循環測試", "自我引用", {40});
    // 50 = random transform (236) -> [500, 14601]
    mem.SetSkill(50, 236, 1, 12, "隨機變身", "", {500, 14601});

    // Card 500 (existing in bundled mask, refreshed via refreshNumbers -> buffed stats + colorless attr [6, 4])
    mem.SetCard(500, "強化済キャラ", "きょうか|バッファ", 6, 4, -1, 5, -1, -1,
                8, 99, 20, 1000, 5500, 1.0f, 500, 3200, 1.0f, 100, 600, 1.0f,
                30, 10, {116, 117, 60}, {142, 153}, 127, 42, 0x23u); // assist + enabled + 8-latent

    // Card 501 (existing in bundled mask, NOT refreshed -> should be omitted from delta)
    mem.SetCard(501, "未変更キャラ", "", 0, -1, -1, 4, -1, -1,
                6, 99, 0, 500, 2000, 1.0f, 400, 1500, 1.0f, 50, 300, 1.0f,
                0, 0, {21}, {}, 0, 0, 0x02u);

    // Card 9950 (reserved gap 9900..9999 -> MUST be ignored)
    mem.SetCard(9950, "ギャップ", "", 0, -1, -1, 4, -1, -1,
                5, 99, 0, 100, 500, 1.0f, 100, 500, 1.0f, 10, 50, 1.0f,
                0, 0, {}, {}, 0, 0, 0x02u);

    // Card 14600 (raw 14600 -> encyclopedia #14500, NEW card, transforms into raw 14601 -> #14501)
    mem.SetCard(14600, "新コラボ・変身前", "しんこらぼ|へんしん||前", 2, 4, 2, 6, 8, 5,
                9, 99, 0, 1200, 6200, 1.0f, 900, 4100, 1.5f, 80, 450, 1.0f,
                20, 10, {52, 145, 116}, {111, 70}, 0, 99, 0x22u); // enabled + 8-latent, not assist

    // Card 14601 (raw 14601 -> encyclopedia #14501, transform target, ALSO in bundledMask to test transitive inclusion!)
    mem.SetCard(14601, "新コラボ・変身後", "", 2, 4, 2, 6, 8, 5,
                9, 99, 0, 1800, 9000, 1.0f, 1200, 6500, 1.0f, 120, 700, 1.0f,
                30, 10, {144, 151}, {}, 0, 99, 0x22u);

    // Card 14602 (disabled: flags & 2 == 0 -> MUST be ignored)
    mem.SetCard(14602, "未実装", "", 0, -1, -1, 4, -1, -1,
                5, 99, 0, 100, 500, 1.0f, 100, 500, 1.0f, 10, 50, 1.0f,
                0, 0, {}, {}, 0, 0, 0x00u);

    // Card 14603 (corrupted NaN hpScale -> MUST be ignored)
    mem.SetCard(14603, "破損曲線", "", 0, -1, -1, 4, -1, -1,
                5, 99, 0, 100, 500, std::numeric_limits<float>::quiet_NaN(), 100, 500, 1.0f, 10, 50, 1.0f,
                0, 0, {}, {}, 0, 0, 0x02u);

    // Card 14604 (cyclic skill 40 + random transform skill 50 check on 14605)
    mem.SetCard(14604, "循環耐性", "", 1, -1, -1, 4, -1, -1,
                7, 99, 10, 500, 3000, 1.0f, 500, 2000, 1.0f, 50, 200, 1.0f,
                40, 0, {27}, {}, 0, 0, 0x02u);

    std::vector<uint8_t> bundledMask(8192, 0);
    auto setBundled = [&](uint16_t num) { bundledMask[num >> 3] |= static_cast<uint8_t>(1u << (num & 7u)); };
    setBundled(500);
    setBundled(501);
    setBundled(14501); // transform target of #14500

    const uint16_t refresh[] = {500};
    ph_native_catalog::Query query{};
    query.bundledMask = bundledMask.data();
    query.bundledMaskBytes = bundledMask.size();
    query.refreshNumbers = refresh;
    query.refreshCount = 1;

    ph_native_catalog::Delta delta{};
    Check(ph_native_catalog::DecodeDelta(mem.View(), query, delta), "DecodeDelta succeeds");
    Check(delta.catalogVersion == 2370 && delta.skillVersion == 4201, "Versions preserved");
    Check(delta.totalNativeCards == 5, "Counts only valid enabled non-gap cards (500, 501, 14500, 14501, 14504)");
    Check(!delta.truncated, "Delta not truncated");
    Check(delta.cards.size() == 4, "Emits 500 (refreshed), 14500 (new), 14501 (transform target), 14504 (new); omits 501");

    const ph_native_catalog::Card *c500 = nullptr, *c14500 = nullptr, *c14501 = nullptr;
    for (const auto &c : delta.cards) {
        if (c.id == 500) c500 = &c;
        if (c.id == 14500) c14500 = &c;
        if (c.id == 14501) c14501 = &c;
        Check(c.id != 501 && c.id != 9950 && c.id != 14502 && c.id != 14503, "Excludes unchanged, gap, disabled, NaN cards");
    }
    Check(c500 != nullptr && c14500 != nullptr && c14501 != nullptr, "Expected cards present");
    if (c500) {
        Check(c500->attrs == (std::vector<int>{6, 4}), "Colorless + sub attribute preserved");
        Check(c500->editorMaxLevel == 120 && c500->baseMaxLevel == 99 && c500->limitBreakIncr == 20, "Limit break expands editorMaxLevel to 120");
        Check(c500->canAssist && c500->latentSlots == 8, "Assist and 8-latent flags decoded");
        Check(c500->awakenings == (std::vector<int>{116, 117, 60}), "Raw awakening IDs 116..120 preserved without -94 folding");
        Check(c500->superAwakenings == (std::vector<int>{142, 153}) && c500->syncAwakening == 127, "Super and sync awakenings decoded");
        Check(c500->aliases == "きょうか バッファ", "Pipe-delimited altName converted to spaces");
        Check(c500->maxSkill == 5, "maxSkill pulled from active skill 30");
    }
    if (c14500) {
        Check(c14500->attrs == (std::vector<int>{2, 4, 2}), "Three attributes decoded");
        Check(c14500->types == (std::vector<int>{6, 8, 5}), "Three types decoded");
        Check(c14500->editorMaxLevel == 99 && c14500->limitBreakIncr == 0, "Non-limit-break maxLevel stays 99");
        Check(c14500->aliases == "しんこらぼ へんしん 前", "Repeated pipes collapsed");
        Check(c14500->henshinTo == (std::vector<uint16_t>{14501}), "henshinTo converts raw catalog ID 14601 to encyclopedia 14501");
        Check(c14500->collabId == 99 && c14500->rarity == 9, "Collab ID and rarity decoded");
    }

    // Verify leader skills (10, 11, 12) and trailing-zero trimming
    Check(delta.leaderSkills.size() == 3, "Collects composite leader skill 10 and children 11, 12");
    bool foundLeader12 = false;
    for (const auto &s : delta.leaderSkills) {
        if (s.id == 12) {
            foundLeader12 = true;
            Check(s.params == (std::vector<int32_t>{0, 6, 0, 0, 50}), "Leader skill preserves interior zeros and trims trailing zeros");
        }
    }
    Check(foundLeader12, "Leader skill 12 present");

    // Verify active skills (20, 21, 22, 30, 31, 32, 33, 40)
    bool found21 = false, found22 = false, found32 = false;
    for (const auto &s : delta.activeSkills) {
        if (s.id == 21) {
            found21 = true;
            Check(s.params == (std::vector<int32_t>{3, 0, 50}), "Active skill 21 keeps interior 0 (Fire) and trims trailing zeros");
        }
        if (s.id == 22) {
            found22 = true;
            Check(s.params == (std::vector<int32_t>{14501}), "Active skill 202 target converted to encyclopedia number");
        }
        if (s.id == 32) {
            found32 = true;
            Check(s.params == (std::vector<int32_t>{1, 33}) && s.name == "第二段階", "Type 248 delayed skill and UTF-8 name decoded");
        }
    }
    Check(found21 && found22 && found32, "Expected active skills collected");

    // Verify truncation cap
    ph_native_catalog::Query capped = query;
    capped.maxCards = 2;
    ph_native_catalog::Delta small{};
    Check(ph_native_catalog::DecodeDelta(mem.View(), capped, small), "Capped decode succeeds");
    Check(small.truncated && small.cards.size() == 2, "maxCards caps delta cleanly and sets truncated");

    // Verify invalid UTF-8 sanitization
    SyntheticMemory badUtf8(10, 10);
    std::string broken = "正常";
    broken.push_back(static_cast<char>(0xFF));
    broken.push_back(static_cast<char>(0xFE));
    broken += "名";
    badUtf8.SetCard(1, broken, "", 0, -1, -1, 4, -1, -1, 5, 99, 0,
                    100, 500, 1.0f, 100, 500, 1.0f, 10, 50, 1.0f, 0, 0, {}, {}, 0, 0, 0x02u);
    ph_native_catalog::Delta utfDelta{};
    Check(ph_native_catalog::DecodeDelta(badUtf8.View(), {}, utfDelta) && utfDelta.cards.size() == 1, "Invalid UTF-8 card still decoded");
    Check(utfDelta.cards[0].name == "正常??名", "Invalid UTF-8 bytes replaced cleanly");
}

}  // namespace

int main() {
    TestDeltaAndEncoding();
    if (gFailures) {
        std::fprintf(stderr, "Native catalog decoder tests: %u failures\n", gFailures);
        return 1;
    }
    std::printf("Native catalog decoder tests: passed\n");
    return 0;
}
