# iOS 23.7.0 地址遷移與資料相容性

2026-12-22。iOS JP PAD 23.7.0／108626 的單一版本宣告（[current.json](../targets/current.json)）、五份 target manifest（已整併原七份獨立指紋標頭與全部裸 RVA／結構位移）、生成器、原生實作、建置／測試腳本與資料相容入口已完成遷移及靜態複查。全部 1,679 組指紋與新版 executable 的原始 bytes 全部吻合。2026-12-23 已完成 0.5.103-orbs 編譯測試與交付，真機驗收待完成。[版本說明](release-0.5.103.md)

## 輸入身分

本機參考 IPA（`reference/パズル＆ドラゴンズ_23.7.0_decrypted.ipa`，不追蹤、不提交）解出 `Payload/pad.app/pad` 至忽略工作目錄 `build/ios-address-23.7.0/23.7.0/`。與 23.6.1 同為 `jp.gungho.pad` arm64（CPU `0x0100000c`、subtype `0`）、Mach-O executable（filetype `2`）、最低 iOS `15.0`、`cryptid=0`。下列 SHA-256 為 executable 本體雜湊，並非 IPA 雜湊。

| 項目 | 23.6.1（舊版） | 23.7.0（新版） |
|---|---|---|
| target_id | `jp.gungho.pad-ios-23.6.1-107553` | `jp.gungho.pad-ios-23.7.0-108626` |
| 版本／iOS build | 23.6.1／107553 | 23.7.0／108626 |
| executable bytes | 21,574,784 | 21,625,360 |
| UUID | `38A9F704-C562-3BDD-B510-2112DAC084B0` | `6EE82E70-9DA0-36FB-B869-6E06191511B5` |
| SHA-256 | `3ac8c5647e67694b5a3e68cf7049d3860f82f029a7e67f96477e9e2a3f490fd6` | `56faf797c17d7ba77529720e0ec7634990df927e2a491e4dfec65034cdf0d7d3` |
| `__TEXT` VA / size | `0x100000000` / `0x1110000` | `0x100000000` / `0x111c000`（`+0xc000`） |
| `__DATA_CONST` VA / size | `0x101110000` / `0xd8000` | `0x10111c000` / `0xdc000` |
| `__DATA` VA / vmsize | `0x1011e8000` / `0x1ae8000` | `0x1011f8000` / `0x1b10000` |

因 `__TEXT` 擴大至 `0x111c000`，已將 `target.text_segment_size` 收錄進 [pad-23.7.0.json](../targets/pad-23.7.0.json) 並生成 `PHTargetTextSize`，由 [PHTarget.m](../src/PHTarget.m)、五支 `ios/tools/generate_*.py`（透過 [target_config.py](../tools/target_config.py)）以及 [battle_native_tests.mm](../tests/battle_native_tests.mm)／[orb_native_tests.mm](../tests/orb_native_tests.mm) 共用，不再手寫上界常數。完整 metadata、IDA 資料庫（`pad.i64`）與分析腳本保留在本機忽略目錄 `build/ios-address-23.7.0/`，不加入版本庫或交付。

## 地址表與指紋驗證結果

由 [current.json](../targets/current.json) 與 [target_config.py](../tools/target_config.py) 作為單一版本宣告來源，驅動五支 `generate_*.py`、`generate_editor.py`、`release_metadata.py`、`build.sh`、`gui-test.sh`、[PHDataTarget.h](../src/PHDataTarget.h) 與 [team-dungeon.js](../editor/team-dungeon.js)（23.6.1 與 23.6.0 manifest 保留原樣供歷史證據引用）：

- [pad-23.7.0.json](../targets/pad-23.7.0.json)：17 組指紋，0 不符（另含 `text_segment_size`）
- [battle-23.7.0.json](../targets/battle-23.7.0.json)：42 組指紋，0 不符
- [orbs-23.7.0.json](../targets/orbs-23.7.0.json)：1,437 組指紋，0 不符（445 組核心指紋＋992 組 `extra_guards`）
- [stage-23.7.0.json](../targets/stage-23.7.0.json)：114 組指紋，0 不符
- [four-23.7.0.json](../targets/four-23.7.0.json)：69 組指紋，0 不符

原七份獨立指紋標頭（`ios/src/PHOrb{Attack,EnemyTurn,FixedNative,Four,FourRevival,Healing,Master}Guards.h`）合計 992 組指紋已全數整併入 [orbs-23.7.0.json](../targets/orbs-23.7.0.json) 的 `extra_guards`，由 [generate_orbs.py](../tools/generate_orbs.py) 驗證 SHA-256 與 `__TEXT` 上界後直接產生至 `ios/generated/PHOrbGenerated.h`，並已刪除原七份獨立標頭：

- `extra_guards.attack`（`AttackGuards`）：738 組
- `extra_guards.healing`（`HealingGuards`）：161 組
- `extra_guards.master`（`MasterGuards`）：45 組
- `extra_guards.four_conversion`（`FourConversionGuards`）：18 組
- `extra_guards.four_revival`（`FourRevivalGuards`）：12 組（`PHOrbFourRevivalSerialRVA = 0x2128e78u`／`PHOrbFourRevivalSerialKey = 0x32dcb2f3u`，另提供 `FourRevivalSerialRVA`／`FourRevivalSerialKey` 別名）
- `extra_guards.fixed`（`PHOrbFixedTextGuards`）：9 組
- `extra_guards.enemy_turn`（`EnemyTurnGuards`）：9 組

所有 459 個引用函式於 23.6.1 → 23.7.0 均建立嚴格單調對應（0 組非單調衝突）；`0x1005cdec4`（`sub_1005CDCC4` 尾部）與 `0x1003fa9a8`（`sub_1003FA9A8` 入口）兩處因函式長度變動另經 IDA 反組譯逐指令確認對應至 `0x1005d8610`、`0x1003fe1e8`。

## 關鍵全域 RVA 與結構布局變更

本次 23.7.0 存在四處非均勻結構位移，皆經 459 個映射函式的 ARM64 operand 差分與 IDA Hex-Rays 反編譯雙重確認，不可套用單一常數差值：

### 1. 隊員（Member）與原生隊伍（Team Storage）

| 欄位 | 單位／基底 | 23.6.1 | 23.7.0 | 差值／備註 |
|---|---|---|---|---|
| `PHBattleMemberStride` | bytes | `0x5f0`（1520） | `0x5f8`（1528） | `+8`；[PHBattleNative.mm](../src/PHBattleNative.mm) 改用 `PHBattleMemberStride` |
| `PHBattleChargeShadowOffset` | member offset | `0x5e8`（1512） | `0x5ec`（1516） | `+4`（XOR key `0x68fb65ce` 不變，見 `sub_100575670`） |
| 隊員前置欄位（`<= 1460`） | member offset | `+0..+1460` | 不變 | `active`/`baseID`/`assistID`/`catalogID`/`form`/`temp`/`charge`/`effectiveAssist`/`addedTypes`/`ATK`/`RCV` 均維持原偏移 |
| `PHBattleTeamHPOffset` | team storage offset | `0x6c58`（27736） | `0x6cd8`（27864） | `+0x80`（見 `sub_10000CE58`） |
| `PHBattleTeamStorageStride` | bytes | `0x6d88`（28040） | `0x6e08`（28168） | `+0x80`（見 `sub_10000CBC0`） |

### 2. Battle `impl` 結構分段位移

| Battle `impl` 區段（23.6.1 偏移） | 23.7.0 差值 | 代表欄位（23.6.1 → 23.7.0） |
|---|---|---|
| `< 0xb11f0`（`< 725488`） | `+0` | phase、wave、drag、pool、table、teamDescriptor、multi sync／network／clock、master clock `603020` 等均不變 |
| `0xb3590..0xb35fc` | `+0x30`（`+48`） | `PHBattleIntroOffset`／`HPControllerOffset`／`movement`：`0xb3590 → 0xb35c0`（734656）；`PHTimerHoldOffset`：`0xb3592 → 0xb35c2`；`PHMusicBossWaveOffset`：`0xb35bc → 0xb35ec` |
| `0xb3620..0xb3700` | `+0x50`（`+80`） | `PHOrbEnemyDispatchHookOffset`：`0xb3670 → 0xb36c0`；`PHOrbEnemyDispatchSpecialOffset`／`DamageSpecialOffset`：`0xb3678 → 0xb36c8` |
| `0xb3820..0xb3b00` | `+0x60`（`+96`） | `PHOrbSkillSpecialModeOffset`：`0xb3948 → 0xb39a8`；`PHOrbObservationCooldownOffset`：`0xb3a00 → 0xb3a60`；`PHOrbSkillLimitOffset`：`0xb3a10 → 0xb3a70` |
| `0xb3d50..0xbf000` | `+0x80`（`+128`） | 敵人陣列、待結算傷害、回血／攻擊／防禦／減傷／Combo Bonus 描述符、暫停對話框（`0xbe9e0 → 0xbea60`）、`PHOrbHealingNative.inc`／`PHOrbAttackNative.inc`／`PHOrbMasterNative.inc`／`PHOrbFixedNative.inc`／`PHOrbEnemyTurn.inc` 對應欄位全數 `+128`（`PHBattleEnemyStride` 維持 `0xba8`） |

### 3. `Save` 結構分段位移（`PHSaveRVA`：`0x1b52010 → 0x1b5ecf0`）

| `Save` 區段（23.6.1 偏移） | 23.7.0 差值 | 代表欄位（23.6.1 → 23.7.0） |
|---|---|---|
| `< 0x4e8000` | `+0` | `player_id`（`0x83d58`）、`owned_count`/`owned_records`（`0x83d70`/`0x83d74`）、徽章表（`0xa0`/`0xb0`/`0x24e8`）、`variant`（`0x88c0`）、`savedDungeon`（`0x88ca`）、`stamina` subobject（`0x8f80`）、`PHMusic.mm`（`0x8fb4`） |
| `0x4e8000..0x52b19f` | `+0x84`（`+132`） | `PHStageOwnedBucketsOffset`／`PHStageOwnedHashStateOffset`：`0x4e8d74 → 0x4e8df8`（見 `sub_10053BD00`） |
| `0x52b1a0..0xc76fff` | `+0x80`（`+128`） | `PHStageStaminaOffset`（`0x52b1b8 → 0x52b238`）、`badge_owned_bitmap`（`0x52f31c → 0x52f39c`）、`listFilter`（`5436252 → 5436380`）、decks、skin／BGM owned bitmaps、clear records／buckets、dungeon／drops（`0x5ca2fe → 0x5ca37e` = `PHStageDropCountOffset`）／catalog／parents／floors／skills／strings |
| `0xc77000..0xffffff` | `+0x1c8`（`+456`） | `skin_bgm_descriptor`（`0xc77398 → 0xc77560`）、`events`（`0xc77418/420/428/c28 → 0xc775e0/5e8/5f0/df0`）、`PHAPIContextPointerOffset`（`0xf65640 → 0xf65808`） |

`API` 結構內 `PHAPIActiveRequestOffset`（`0xe08`）與 `PHAPIErrorOffset`（`0x101748`）及 `clock` 結構內伺服器時間欄位（`+1062325`／`+1062336`／`+1062344`，經 `sub_10059C284` 確認）維持不變。

### 4. Menu `impl` 與 Monster Detail 結構（結算動畫／販售）

- Menu `impl` 前置欄位（`< 0x10000`：`3704..46036`）均維持不變（經 `sub_10022EA80`、`sub_10034CD44`、`sub_1004694AC` 確認）。
- 結算動畫／販售／首次獲得欄位（`0x2e46a8..0x2e52d0`）整體 `+744`（`+0x2e8`）：
  - 結算子頁動畫指標（[PHStageNative.mm](../src/PHStageNative.mm)）：`758344/359/369/409/419 * 4` → `758530/545/555/595/605 * 4`（經 `sub_1004694AC` 確認）
  - 升級 Skip 透明度（[PHStageResultNative.inc](../src/PHStageResultNative.inc)）：`3033396/3033400 → 3034140/3034144`
  - 販售按鈕透明度（[PHStageSaleNative.inc](../src/PHStageSaleNative.inc)）：`3035196/3035200 → 3035940/3035944`
  - 首次獲得實例與 Detail 基底：`3035848 → 3036592`、`3035856 → 3036600`
- Monster Detail 結構大幅擴充約 56 KB，使 `actor` 指標自 `impl+3038192` 移至 **`impl+3095312`**（經 `sub_10022EA80` 確認），Detail 內部欄位亦同步更新（經 `sub_1003FF4CC`、`sub_1003FF5B4`、`sub_1003FF63C`、`sub_100400038`、`sub_100402B14` 確認）：
  - `+420/+424`、`+520/+524`、`+620/+624`：不變
  - `instance`：`1144 → 1184`；`tracking`：`1316 → 1356`；`owned`：`1509 → 1549`；`mode`：`1528 → 1568`
  - `depth`：`1964 → 2468`；`flags`：`1976 → 2480`
  - `detailPhase`：`2088 → 2600`；`modal`：`2112 → 2624`；`extra`：`2120 → 2632`
  - `record`：`2264 → 58640`

### 5. 4P 與固定計畫硬編碼 RVA

- [PHFourNative.mm](../src/PHFourNative.mm)：`shared` `0x1b38890 → 0x1b45530`、`seat` `0x2acfbec → 0x2af8584`、`draftCallback` `0x13ba748 → 0x13c73e8`、`draftPhase/Step` `0x13ba78e/92 → 0x13c742e/32`、`fade` `0x13ba910 → 0x13c75b0`、`offerPosition/Target` `0x13ba924/28 → 0x13c75c4/c8`、`targetStart/currentStart` `0x13ba974/78 → 0x13c7614/18`、`display` `0x1b4efb8 → 0x1b5bc58`、`resources` `0x2c97f08 → 0x2cc08a8`、`dispatchTable` `0x12af788 → 0x12bb798`、`handler260/267/Draft` `0x2acc5a0/650/5d0 → 0x2ae72a0/350/2d0`、`vtable260/267/Draft` `0x113e230/9a8/4b0 → 0x114a558/cd0/7d8`、`lobbyCallback` `0x12ae8f8 → 0x12ba908`、`overviewCallback` `0x13bad00 → 0x13c79a0`。
- [PHOrbFixedNative.inc](../src/PHOrbFixedNative.inc)：`overlayA` `0x2ab8e60 → 0x2ac5d08`、`overlayB` `0x2abd058 → 0x2ac9f00`。

## 僅資料版本相容與可維護性整併

- `current.json` 集中宣告 `version`、`target_id`、`compatible_data_targets` 與 `historical_versions`。生成器據此產生 `PHTargetGenerated.h` 內的 `PHTargetTextSize` 與 `PHCompatibleDataTargets[]`。[版本宣告](../targets/current.json) · [生成器](../tools/generate_target.py)
- [PHDataTarget.h](../src/PHDataTarget.h) 改為走訪 `PHCompatibleDataTargets[]`（含 `23.7.0-108626`、`23.6.1-107553`、`23.6.0-106878`），新匯出與執行期驗證均嚴格使用當前 `PHTargetID`。
- [team-dungeon.js](../editor/team-dungeon.js) 在 Node 環境直接讀取 `ios/targets/current.json`，在內嵌編輯器由 [generate_editor.py](../tools/generate_editor.py) 透過 [editor.html](../editor/editor.html) 注入 `PH_COMPATIBLE_DATA_TARGETS`。
- 原本散落在 `ios/src/` 與 `ios/tests/` 的裸 RVA 與版本相關結構位移（`PHOrbFixed*`、`PHOrbAttackFixedOffset`、`PHOrbMasterSpecialOffset`、`PHOrbEnemyTurn*`、`PHOrbHealing*`（含以 `PHOrbHealingEnvelopeBeginOffset` 為基底的相對偏移）、`PHOrbFourHealGuardRVA`、`PHStageListFilterOffset`、`PHStageResultAnimBaseOffset`、`PHStageRankSkipAlphaOffset`、`PHStageSaleAlphaOffset`、`PHStageDropInstanceOffset`、`PHStageDetail*Offset`、`PHStageRevealActorOffset`、`PHStage*GuardRVA`、`PHFour*RVA`、`PHFour*Offset`）已全部收錄入對應 target JSON 並以具名生成常數替換。
- 新增兩支可重用工具與單元測試：
  - [check_target_consistency.py](../tools/check_target_consistency.py)：靜態核對 `current.json`／五份 target JSON／`ios/release.json`／生成標頭同步狀態、確認無殘留舊 guard header 或未定義符號，並提供 `--binary <pad>` 逐 byte 核對全部 1,679 組指紋與 Mach-O UUID／SHA-256／`__TEXT` 大小；已接進 [windows-tests.sh](../tools/windows-tests.sh) 與 [test.sh](../test.sh)。
  - [migrate_target.py](../tools/migrate_target.py)：純 Python 標準函式庫離線半自動遷移工具（直接解析 Mach-O `LC_FUNCTION_STARTS`、LIS 單調錨點、多層指令雜湊與 shingle 比對、跨函式短窗滑動採樣、`ADRP` 全域 RVA 投票與大偏移差分），以 `23.6.1 → 23.7.0` 實機二進位回測達 541/541 函式（0 非單調）、683/687 JSON 指紋完全命中（其餘 4 組 100% 標入 `manual_review_required`）、41/41 已解析全域 RVA 與 156/156 已解析大結構偏移 100% 準確。
  - [target_consistency_tests.py](../tests/target_consistency_tests.py)：以合成 arm64 Mach-O 驗證解析、ARM64 正規化、`ADRP`／`MOVZ+MOVK`／`ADD` 解碼、短函式跨邊界 guard 滑動與本庫一致性（7 tests OK）。

## 已完成本機檢查與待驗證項目

- 已通過本機檢查：
  - 五支 target 生成器（`generate_target.py`、`generate_battle.py`、`generate_orbs.py`、`generate_stage.py`、`generate_four.py`）、`release_metadata.py header`、`generate_editor.py`、`generate_leaders.py` 全數無錯生成。
  - 五份 JSON manifest 與五份 `ios/generated/PH*Generated.h` 內全部 1,679 組 23.7.0 指紋與 `build/ios-address-23.7.0/23.7.0/pad` 逐 byte 核對 0 不符。
  - `python3 ios/tests/release_metadata_tests.py`（7 tests OK）、`package_coverage_tests.py`（3 tests OK）、`leader_catalog_tests.py`（11 tests OK）、`editor_supplement_tests.py`（6 tests OK）、`node ios/tests/formation_tests.js`、`team_model_tests.js`（33 checks）、`team_dungeon_tests.js`（14 checks）、`solver_replay_tests.js`、`bash -n ios/build.sh`／`ios/gui-test.sh`。
  - `bash ios/tools/windows-tests.sh`（8P 模型、Orb solver／model、Assist recovery、Magnard B5、私有形狀引導、Sanitized solve、Coral B4／B5 各 24 條路徑／144 相位）全數通過。
- 2026-12-23 的 CI #311 已通過以下檢查。[驗證收據](../research/verification-0.5.103.json)
  - macOS Objective-C／Objective-C++ 編譯與原生單元測試套件（`battle_native_tests.mm`、`orb_native_tests.mm`、`stage_native_tests.mm`、`four_native_tests.mm`、`deck_persistence_tests.m`、`orb_profiles_tests.m` 等）與 ASan／UBSan。
  - iPhoneOS arm64 `PADCheaper.dylib` 編譯、簽章與 Simulator GUI（`ios/gui-test.sh`）。
- 真機仍待驗證 JP PAD 23.7.0／108626 的 UUID 與 1,679 組指紋、隊員替換與復原（新 stride `0x5f8`／shadow `+0x5ec`）、受保護 HP／ATK／RCV／轉珠輸入、結算動畫與販售（新 Monster Detail `+58640`／actor `+3095312`）、4P 選員／轉色／回血／復活與多人同步。
- `ios/tools/generate_healing_guards.py` 與 `ios/tools/generate_attack_guards.py` 為 23.6.1 歷史輔助腳本，已由 `orbs-<ver>.json` 的 `extra_guards` 與 `generate_orbs.py` 取代，保留供歷史研究檔對照。
