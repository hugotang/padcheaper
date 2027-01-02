# 分批開發與待驗證清單

## 2027-01-02　0.5.118-rust 單人武裝回復優先以 L 足額解除（exp/rust-ios，已交付）

### 0.5.117-rust 實機紀錄

- 日服 23.7.0／108626，iPhone XS，7838／4 B5 第 6 回合 G51，智慧「轉一次」。附件 SHA-256 前綴 `d5f564e184c5` 第 503、505、508、512 行記錄同一路徑。第 6 步進入第 5 行第 4 格取心，剩 309 幀。第 7 步交還爆彈（`leave=9`），讀回剩 306 幀、倒數 27。轉火時剩 279 幀、倒數重置為 30。交還至轉火實耗 27 幀（5,334 至 6,288 ms），在預留的 31 幀內。[換色計時](../src/PHOrbFishingTiming.h)
- G51 的首步扣減使 480 幀變為可用 450 幀。等心 157、換色 31、移動 54、穩定 12、輸入與放手 12，共預留 266 幀。C++ 和 Rust 的同代計時與六個相位比對一致。求路 79 ms，27／27 步讀回並確認放手，執行 7,937 ms。放手重播最少首消 4 Combo，未消爆彈及殘留危險珠均為 0。[Rust 計時](../src/orb-rust/src/fishing.rs) · [相位比對](../src/PHOrbRustSimulation.inc)
- 前一份 XS 紀錄 `6b9129d146cb` 第 513 行的 G36 以 28 步直接橫消四顆爆彈。另一次單人 Auto 紀錄 `1efd27cf3883` 第 1106、1112 行的 7832／1 B5 G83 依序交還水、火、木，取得三顆光，預留 379／390 幀，17 步確認放手。邪魔（`leave=6`）、毒、猛毒與同盤兩次交還危險珠仍待真機核對。現有計時參數涵蓋這次爆彈實測。[危險珠測例](../tests/orb_hazard_fishing_session_tests.inc)
- 7854／1 B17 第 21 回合 G31，`784a8e76abba` 第 774 行。武裝無效剩 5 回合，每組木或光 L 回復 4。固定木 5、光 7、心 2，交還闇取心，保留光純直、心三和一組木 L，21 步、預留 223／360 幀。舊版計入自然扣減 1，下一穩定回合實讀 0。這筆紀錄能確認狀態解除，L 單獨回復量仍未知（`lOnlyAmountConfirmed=false`）。[原盤重播案例](../tests/orb_assist_fishing_tests.inc)

### G31 的雙 L 時間下限

- 依原盤珠數與現行預留公式推算。光純直用掉 5 顆光，木 L 用掉全部 5 顆木。再加光 L 和心三至少要撈 3 光、1 心。第一取光預留 157 幀，後兩次以水轉光各 61 幀，最後闇轉心 31 幀。即使每次離格後立即再入，最少 8 步，預留合計 310＋16＋30＋12＝368 幀，超出當時的 360 幀。雙木 L 要補 5 木、1 心，六次交換至少預留 390 幀。雙光 L 需要再補 8 光、1 心，超過六次交換上限。原盤枚舉了 15 種木光和 59 種雙木供珠方案，全部超出可用幀數。求路器保留的 12 個雙 L 候選均在展開前被時限檢查排除，改用一木 L 加自然扣減。[預留公式](../src/PHOrbFishingTiming.h) · [時限測例](../tests/orb_assist_fishing_tests.inc)

### 選路與原盤驗證

- 啟用武裝回復的單人 Auto 和固定攻略會先找首消 L 足以覆蓋全部剩餘回合的路徑。每 L 回復 4 時，剩 5、6、9 回合分別優先找 2、2、3 組。只有舊效果且原生已確認回合末能扣 1 時，才保留差 1 回合的備案。至少消一組有效 L。多色 L 按各相位的可用珠數及最低回復量計算，可沿用原有多組 L，並保留隊長、回血、純直及固定單 L 限制。[回復規則](assist-recovery.md) · [分配](../src/PHOrbModel.c) · [規劃](../src/PHOrbAssistPlanning.inc)
- 一般路徑已有備案時，符合條件的轉轉入口仍可在時限內尋找足額路徑。重播核准後按實選方案寫入 `predictedTurns`、`targetLTurns` 和 `naturalTickCredit`。放手後核對同場、同代的執行紀錄，下一穩定回合實讀 0 才繼續。[連撈](../src/PHOrbAssistFishing.inc) · [選路](../src/PHOrbSession.mm) · [實讀](../src/PHOrbAssistSession.inc)
- 新增多色及跨相位分配、六項目標、固定單 L、回合末扣減失效、Combo 加算與雙 L 退回單 L 的測例。另以兩種剩餘時間覆蓋撈兩顆光和直接採用備案，保留 G31 原路徑作重播案例。[規劃測例](../tests/orb_assist_planning_tests.inc) · [單人回合測例](../tests/orb_assist_recovery_turn_session_tests.inc) · [連撈測例](../tests/orb_multi_fishing_session_tests.inc)
- Windows 初測發現 G31 的四個木 L 一撈方案和八個光 L 四撈方案均分搜尋時間。0.5.117-rust 與初版 5348cdd 在 799／1,999 ms 各重搜五次均未達標。限制一撈的對照組各五次均成功，火換心採用 24 步，預留 229 幀。調整備案的基本搜尋分配，通過時限、分隔珠預檢後，最低撈數至少四案且同屬一種 L 配置，首案可用該段一半時間，其餘候選分用另一半。最低撈數有多種配置時均分。[搜尋](../src/PHOrbAssistFishing.inc) · [預算測例](../tests/orb_fishing_budget_tests.inc)
- 修正後以 G31 原盤、完整六撈上限和原隊伍攻擊參數在 Windows 重搜。以首輪估計可用的 799 ms 和日誌重試的 1,999 ms 各跑五次，兩組達標率均由 0／5 提升至 5／5。用 800 和 2,000 ms 再各跑五次，十次均找到 24 步火換心，中位耗時 255.223 和 241.864 ms。省略攻擊參數的對照組在這兩個時限各達標 4／5、5／5。[原盤測例](../tests/orb_assist_fishing_tests.inc)
- 0.5.117-rust 手機紀錄為闇換心 21 步、預留 223 幀，首消 4、總 5 Combo。新版離線重搜火換心 24 步、預留 229 幀，首消 3、總 5 Combo。兩條路徑每個相位均有一木 L、光純直和三心，荊棘傷害上限 49,712。Rust 與 C++ 的起盤庫存、兩份交換時程和 12 個放手相位均吻合。包內可查 `verification/windows-b17-g31.json`、`verification/windows-b17-rust.json`。[重播邏輯](../src/PHOrbRustSimulation.inc)
- Windows 枚舉木、光各色珠量與每組 0 至 5 回合的回復量、剩餘 1 至 12 回合、舊效果／新掛／自然扣減未知，以及未預設 L 或已有木光擇一 L 的條件。214,200 個輸入中，193,844 種不可再減組的分配均有合格候選。這項檢查只驗供珠與回復量。[分配測例](../tests/orb_assist_planning_tests.inc)
- 本版 Windows 另重播 0.5.117-rust 的 G51、G83，合共 44 步與 12 張交換快照，兩盤放手時各 29 個固定格吻合。G51 交還爆彈後換火實耗 27 幀，預留 31 幀。G83 前兩次交還至下次取光前實耗 57、87 幀，分別預留 61、91 幀，最後交還木珠後缺少逐幀資料。兩份紀錄均缺放手瞬間的餘幀。包內 `verification/windows-device-replay.json` 保留原始行號與離線重播結果。[換色測例](../tests/orb_hazard_fishing_session_tests.inc)

### 7005d3c 編譯測試與交付

- 初版 `5348cdd` 的 CI #361 第 1 次因 GitHub macOS arm64 主機容量不足，排隊後結束，執行步驟數為 0。[CI #361](https://github.com/hugotang/padcheaper/actions/runs/53283515848/attempts/1)
- 修正後在 `macos-26` 手動執行 CI #362 第 1 次，建置提交 `7005d3c331ffc2e1c601cae9e79db371c40e9040`，`solver_only=false`、`rust_shadow=true`、`ui_tests=full`。原生、Profiles、規劃、兩輪 Session、求路器、C++ ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章、瀏覽器和模擬器測試通過。四份原始產物均核對來源、執行時間、GitHub SHA-256 及 ZIP CRC。[CI #362](https://github.com/hugotang/padcheaper/actions/runs/53285403951/attempts/1) · [版本說明](release-0.5.118.md)
- 兩輪 Session 分別使用純 C++ 和 Rust 比對。剩 5 回合、每 L 解 4 的模擬盤有 240 幀時撈兩顆光完成雙 L，90 幀時直接採用單 L 備案，均確認放手一次。受傷盤保留隊長所需光珠及心四，退回單 L 後重算 Combo 加成。`choice.predictedTurns`、`targetLTurns` 和 `naturalTickCredit` 按實際選路分別為 8、5、0 和 4、4、1。[連撈測例](../tests/orb_multi_fishing_session_tests.inc) · [回復回合](../tests/orb_assist_recovery_turn_session_tests.inc)
- Windows 以日服 23.7.0（108626）執行檔和五份生成標頭核對 1,682 項檢查，全部吻合。12 套 Python／JavaScript、MinGW 模型與求路、rustfmt、Clippy、Windows 及 aarch64-apple-ios 靜態庫編譯通過。Windows 和 macOS 各比對 62 盤共 306 個相位、76 組庫存、659 組妨礙珠色表及遮罩。Windows 另驗 15,000 盤共 187,295 個相位、3,000 盤不可消共 18,000 個相位、19 盤歷史放手共 528 步與 114 個相位。21,888 組排程的 76,608 次交換及 44,652 次妨礙珠計時均無失配。[Rust 比對](../tests/orb_rust_simulation_tests.cpp)
- Windows 以相同預算比較 `d89a297` 與本版，19 盤分 27 組，暖機後各跑五輪。兩版均達標 115／135，135 對路徑相同。舊 4P 8 Combo 盤只達 7 Combo，四轉轉荊棘原盤、換色與旋轉三例只能保證四種攻擊色。[歷史重播](../research/orb_history_probe.cpp)
- Windows 及 macOS 的 Coral B4、B5 普通搜尋各 24／24 達標，每層 144 個相位。B15 均用 44 步達成 6／6 目標。macOS 的 B4 六色四連條件式搜尋單取 0／48、連撈 0／24。光 T、心四及首消 9 Combo 組合在 800 和 2,000 ms 均達首消 6 Combo，六相位皆未達標。[Coral B4](../research/coral_b4_six_fours_probe.cpp) · [條件式搜尋](../research/orb_timed_fishing_probe.cpp)
- 7854／1 B9 G30 先交還爆彈再交還邪魔，Windows 五次重搜均用 21 步，預留 178／180 幀。macOS 兩輪 Session 模擬各完成兩次換色與一次放手，餘 107 幀。單人忽略 CD 測例也在兩輪模擬中確認小櫻分別以 1／4、3／4 充能連續兩回合開技。[危險珠測例](../tests/orb_hazard_fishing_session_tests.inc) · [技能測例](../tests/orb_ignore_skill_cooldown_session_tests.inc)
- iPhone 15、iOS 26.5 模擬器完成 Scene 及舊版視窗首次啟動和重啟，四份完整報告均為零失敗。「武裝無效時補 L」的開關及設定檔讀回由介面測例核對。目視檢查 13 張截圖，包含「忽略 CD」摘要、深入求路、自動執行緒上限、第 3／6 步預覽、4P 入口與等待本機 HOLD、停止按鈕及重啟後的隊伍 B。橫向收合畫面的紅色「錯誤」符合測例的 UUID 不符預期。瀏覽器隊伍與關卡測試分別通過 34 和 14 項，另核對 320 px 回放的三筆紀錄、放手確認及第 2／2 步。[介面測例](../tests/overlay_probe.m) · [瀏覽器回放](../tests/solver_replay_ui_tests.js)
- 2027-01-02 交付至 `E:/ipa/PADCheaper-0.5.118-rust`，回讀核對 742 份檔案雜湊、743 個 ZIP 項目、1,724 個相對連結及前版交付雜湊。dylib SHA-256 為 `194252bd70cf725385cc8d547389040bf8949c4c39768f3d2ee8704313a7204b`，ZIP SHA-256 為 `8c52068068fffc42e12c4e5369f5b932b4f310a1a1b88f58ed44b4514e5d228b`。[驗證收據](../research/verification-0.5.118.json)
- 真機待核對足額雙 L、單 L 備案、扣減未知時的處理、實際放手與下一穩定回合實讀 0。邪魔、毒、猛毒及同盤兩次危險珠交換的時鐘也待實測。求路由 C++ 執行，Rust 比對盤面、庫存與時程。`deviceVerified=false`。[實機驗收](device-testing.md)

## 2027-01-02　0.5.117-rust 單人技能忽略 CD（exp/rust-ios，已交付）

### 開關與適用範圍

- 「轉珠與技能」→「技能與回復」新增「單人技能忽略 CD（除錯）」。預設關閉，單人 Auto 開始前可調整。設定只在本次遊戲啟動期間有效，與策略和「必要技能冷卻時嘗試耐久」各自獨立。啟用時技能卡摘要標出「忽略 CD」，Stage 可開始或推進中也會提示。[轉珠面板](../src/PHOrbController.m) · [推進面板](../src/PHStageController.m) · [設定與日誌](../src/PHRuntime.m)
- 適用於普通單人 Auto 的一般技能規則、全新開場、固定攻略和 Stage 綁定的單人戰鬥。手動變身後接續開場時，仍以原生 CD 略過未就緒步驟，開場完成後的一般規則再套用開關。手動「轉一次」、3P、3P 單人續玩、4P、8P 均排除。[單人判定](../src/PHOrbSessionState.h) · [技能派發](../src/PHOrbSession.mm)
- 舊版真機紀錄中，0.5.115-rust 的 B9 G30 第 3 格小櫻 #14512 在覺醒無效時只有 1／4 充能。0.5.109-rust 第 4 格同一本體技 67884 解覺醒無效時為 3／4。另一次 0.5.111-rust G49 第 4 格 3／4 的觸發條件為光、暗不可消。鳴人範本將覺醒無效和不可消分為兩條規則，同組共用間隔。[鳴人範本](../templates/naruto-gamewith-596944/team-plan.json)

### 原生判定與回執

- 核對日服 23.7.0／108626。原生 `0x1005CEA88` 先經 `0x1005CE2D0`、`0x1004B5610` 檢查就緒，再刷新技能階段、選擇來源及判斷效果。充能不足時，`auto`、`body` 和 `body_or_assist` 暫補至本體 CD，指定 `assist` 才暫補至有效武裝的合計 CD。自然滿蓄時依原生二選一、同進化鏈及已指定的替代規則處理。進化後舊快取的 CD 較高時先刷新，再按目前階段和實際充能重新判斷。技能封印、隊員綁定、使用次數、珠數、操作窗口及技能 ID 仍須通過核對。[原生技能](../src/PHOrbNative.mm)
- 暫充僅限同一原生幀的指定隊員。先保存充能與副本，按需要提高副本，再由既有 `PHBattleSet16RVA` 寫入充能。原生判定後反序還原並讀回，僅還原可確認屬於本次操作的值。還原重試或資料衝突均取消本次施放。此處還原的是充能和副本數值，原生寫入函式會推進其保護資料的亂數狀態。[充能處理](../src/PHOrbSoloCooldown.inc) · [共用讀取](../src/PHOrbSkills.inc)
- 原生 `0x1005AA168` 優先使用正數技能 ID，負值時依充能與武裝資料重新取技。`0x1005D7820` 和 `0x1005D7464` 另用本體／武裝來源。提前開武裝或還原後預設技能會與核准來源不同時，保留已核對的原生 32 位元技能 ID。固定攻略的 `skill_ready` 及施放預檢只判定就緒。實際施放經 `0x1005D6D7C` 啟動，讀回 phase 22、隊員狀態 2，再等使用次數和盤面穩定。[固定攻略](../src/PHOrbFixedSession.inc)
- 一般規則維持間隔、輪替組、本場一次、保留樓層和同格每轉珠回合一次。原生拒絕時不產生 `bodyChargeDeficit`。啟動或還原結果不明時，停止重開、切換策略或開關仍會攔截同回合重送。使用次數已確認的明確連續攻略步驟可按序執行。診斷保留 `ignoreSkillCooldown`，並在規則判定、`skillUseHistory`、`requiredSkillStop`、`opening` 及 `fixedPlanProgress` 記錄 `cooldownDebug` 或 `lastCooldownDebug`。[單人流程](../src/PHOrbAutomationSession.inc) · [診斷](../src/PHOrbSessionDiagnostics.inc)

### 連續覺醒無效與技能回執

- macOS 原生記憶體測例使用第 3 格小櫻 #14512、本體技 67884、充能 1／4。關閉時返回未就緒。開啟時原生可用性檢查讀到 4，啟動時原充能已還原為 1，副本回到原值。另通過零充能、指定武裝、武裝消耗與禁用、進化後滿蓄、還原重試、外來更新及多人排除測例。[原生測例](../tests/orb_solo_cooldown_native_tests.inc)
- 純 C++ 與 Rust shadow 兩輪 Session 均以模擬引擎測試第 4 格小櫻。關閉時回報欠 3 回合，缺乏減傷或敵傷證據時停止。開啟後連續兩回合遇到覺醒無效，充能分別為 1／4 與 3／4，各回合皆解除狀態，每輪記錄兩筆使用確認。另通過原生拒絕、缺少回執、停止後換策略防重送、全新開場、手動變身接續、固定攻略預檢及多人限制測例。[Session 測例](../tests/orb_ignore_skill_cooldown_session_tests.inc)
- 鳴人範本的兩條小櫻規則共用輪替組 2，回合間隔 1。測試連續開技時，在「編輯自動技能規則」的進階設定選「每個符合條件的回合」。複製診斷後，核對 `skillUseHistory` 中 `battle`、`timingEpoch` 與 `slot` 相同且 `observedTurn` 相鄰的兩筆紀錄。比對 `nativeDecision.cooldownDebug`、`before` 與 `after`。必要規則停止時先確認 `requiredSkillStop.battle` 屬於本場，再查 `reason` 和 `nativeDecision.skillWindowReason`。[施放紀錄](../src/PHOrbSkillEvidence.inc) · [使用說明](release-0.5.117.md)

### d89a297 編譯測試與交付

- 手動 CI #360 第 1 次在 `macos-26` 建置 `d89a2973202d2afec7ae624271d562626b6e8dac`。`solver_only=false`、`rust_shadow=true`、`ui_tests=full`。原生、Profiles、兩輪 Session、求路器、C++ ASan／UBSan、iPhoneOS arm64 編譯及嚴格簽章、瀏覽器與模擬器全部通過。已依來源提交及本次執行時間核對四份原始產物的 SHA-256 與 ZIP CRC。[CI #360](https://github.com/hugotang/padcheaper/actions/runs/53237522158/attempts/1)
- iPhone 15、iOS 26.5 模擬器使用標準 C++ 求路器，Scene 和舊版視窗首次啟動及重啟共四份報告均為 `done`、零失敗。驗證新開關點按範圍、摘要、診斷、設定獨立性、執行中鎖定、Stage 提示和重啟後關閉。已逐張核對「忽略 CD」橙色摘要、開關與說明、第 3／6 步預覽、4P 入口、等待本機 HOLD 與停止按鈕。橫向收合畫面的紅色「錯誤」是模擬器測試預期的 UUID 不符提示。320 px 瀏覽器回放顯示三筆記錄、已確認放手及第 2／2 步。[介面測例](../tests/overlay_probe.m) · [瀏覽器](../tests/solver_replay_ui_tests.js)
- Windows 核對同版執行檔與五份生成標頭的 1,682 項檢查。12 套 Python／JavaScript 測試、MinGW 模型與求路器、rustfmt、Clippy、Windows 與 aarch64-apple-ios 靜態庫編譯通過。Windows 和 macOS 各比對 62 盤共 306 個相位、76 組庫存、659 組妨礙珠色表與遮罩。Windows 另驗 15,000 盤共 187,295 個相位、3,000 盤不可消回復共 18,000 個相位、19 盤歷史放手共 528 步與 114 個相位。21,888 組排程的 76,608 次交換和 44,652 次妨礙珠計時比對均為零失配。[Rust 對照](../tests/orb_rust_simulation_tests.cpp)
- 另驗開關關閉時的等技路徑。0.5.115-rust 的 B9 G30 原盤在 Windows 五次重搜均為 21 步，預留 178／180 幀，核對 144 組取色與放手色。兩輪 macOS Session 皆完成兩次換色並放手，殘留爆彈 0，餘 107 幀。Windows Edge 另以合成回執核對預測、完整放手、第 19 步中止和缺第二次讀回，逐例檢查 22 個畫面與五種頁寬。[G30 測例](../tests/orb_hazard_fishing_session_tests.inc)
- Windows 以相同預算比較 `6ebf677` 與本版。19 盤分 27 組，暖機後交替跑五輪，兩版均達標 115／135，135 對路徑相同。舊 4P 8 Combo 盤只達 7 Combo，四轉轉荊棘原盤、換色與旋轉三例只能保證四種攻擊色。緊時限對照 `G95-tight` 和 `light-185` 各五次均按預期未達標。Windows 及 macOS 的 Coral B4、B5 普通搜尋各達標 24／24，逐層核對 144 個相位，B15 均以 44 步達成 6／6 目標。macOS B4 條件式六色四連單取 0／48、連撈 0／24。光 T、心四與首消 9 Combo 案例在 800 和 2,000 ms 均達首消 6 Combo，六個相位均未達標。[歷史探針](../research/orb_history_probe.cpp) · [Coral B4](../research/coral_b4_six_fours_probe.cpp) · [條件式搜尋](../research/orb_timed_fishing_probe.cpp)
- 2027-01-02 交付至 `E:/ipa/PADCheaper-0.5.117-rust`。核對 733 份檔案雜湊、734 個 ZIP 項目、1,703 個相對連結和前版交付雜湊。dylib SHA-256 為 `fa21082e133696cd0cbf2f66cd3b965bd920c88819008bda29be6b6f6fbeff8a`，ZIP SHA-256 為 `d5c0f244e5b5440d8a38039ce6f451feba9650b424ec78463af4d103f414ffb5`。[驗證收據](../research/verification-0.5.117.json)
- 真機待以連續覺醒無效核對實際選技、充能還原、解除效果、原生消耗及下一回合讀回，再驗證手動接續、多人隔離與重啟後回到關閉。`deviceVerified=false`。[實機驗收](device-testing.md)

## 2027-01-01　0.5.116-rust 單人轉轉交還爆彈與妨礙珠（exp/rust-ios，已交付）

### 0.5.115-rust 實機停在 B9 G30

- 日服 23.7.0／108626、7854／1、B9（wave 8）第 15 回合。附件 `Pasted text.txt` 的 SHA-256 為 `df4553e2132459709eee3df462750919f12aaa4256fe42bffb462881074d8496`。第 820、821、826 行記錄同一次 G30 失敗。第 828 行另有 G15 三撈、G26 雙撈、G27 單撈的舊版放手確認。第 829 行的執行歷史止於 G29，G30 停在起手前。
- 6×5 斜移，逐列為 `925622 / 254222 / 532245 / 435535 / 233223`，保留十顆強化珠。從 0 起算，爆彈在 0、邪魔在 3、六色轉轉在 17。30 fps，每 30 幀換色，倒數 17 幀。原生 210 幀，首步預扣 30 幀，可用 180 幀。[原盤](../tests/orb_hazard_fishing_fixture.h)
- HP 21,357／42,714，覺醒無效，隊長 #14510、助人 #14501。第 3 格 #14512 的必要本體技 67884 充能 1／4。等技期間的減傷方案要求光三、首消心四、首消至少 4 Combo，技能加算 +2 達總 6 Combo。普通搜尋上限 800 ms、beam 512、48 步，實耗 246 ms，評估 248,889 個候選。選出的 9 步達成目標，但六種放手色都留一顆爆彈，結果為 `unsafe`。Rust v5 與 C++ 的六個相位相符。
- 舊單取預留完整色週期，舊連撈指定入口色且只接受基本色供珠。最短明確進出也要 157 幀等色、4 幀移動、12 幀穩定、12 幀放手，共 185 幀。兩者均記為 `insufficient-time`。

### 原生換色規則與單人求路

- IDA MCP 啟動後退出，改用本機 IDA Professional 9.4 的 `idat.exe` 在獨立資料庫副本核對同版反編譯及組語。執行檔 SHA-256 為 `56faf797c17d7ba77529720e0ec7634990df927e2a491e4dfec65034cdf0d7d3`。`0x1006136A8` 交換珠子後，供珠進入 motion 3，動畫約 0.125 秒。`0x1005B5F8C` 只處理 motion 0，`0x1005B6758` 排除 `0x800` 鎖珠。`0x1005B5FE8` 的預設六色把類型 5 至 9 轉為火，自訂基本色表則從妨礙珠轉到首個啟用色。`0x100605A7C` 在首消判定後處理仍未消除的類型 9，含 20% HP 傷害計算及同行、同列波及。
- 普通單人預覽執行、轉一次及 Auto 可把妨礙珠移至轉轉旁，進格取出基本色，再往妨礙珠所在格移動，把妨礙珠換進轉轉。每條路徑使用同一個轉轉格，最多交還兩顆。必要技能等候限已核實的減傷方案。多人、固定攻略、活動、特殊關卡操作、武裝回復 L、不可消回復及敵傷上限方案均排除。盤面有鎖珠或荊棘時停用此路徑。停止攻略後的新手動預覽按當前設定判定資格和總 Combo。[Session](../src/PHOrbSession.mm) · [Combo 來源](../src/PHOrbEnemyComboSession.inc)
- 優先順序為爆彈、猛毒、毒、邪魔。爆彈不足一組或當回合不可消時，合資格的盤面直接求交還路徑。按持珠格和供珠格搜尋搬運步驟，再用 beam 補齊消除目標。兩種不同供珠在優先次序仍無解時，保留該方案最後四分之一時間試逆序。若已有安全普通解，替代路徑須減少殘留妨礙珠或消毒量，並保留首消、總 Combo、心四、心組、回復及攻擊偏好。額外交還第二顆和空目標的 Combo 改善共用首解後最多 40 ms，受原搜尋時限約束。低血缺心只計入必取心的入口。[求路](../src/PHOrbHazardFishing.inc) · [品質比較](../src/PHOrbMultiFishing.h)
- C++ 從原盤重播所有允許的取色組合，逐一核對目標格的獨立放手色及其他轉轉的共用相位。按色表計算最長連續不可取色區間。G30 六色全可取時預留入口 7 幀、換色 31 幀，另計移動、每顆供珠和最終穩定、放手，總需求須嚴格小於可用幀數。Rust `ph_orb_hazard_fishing_timing_v1` 額外接收兩個取色遮罩，逐欄比對等待及總預算，失配時保留整份 C++ 結果。[計時](../src/PHOrbFishingTiming.h) · [Rust](../src/orb-rust/src/fishing.rs) · [比對](../src/PHOrbRustSimulation.inc)

### 交還、放手與重播

- 每個出口只允許當步指定的供珠。交換後先讀回同一顆原色妨礙珠，原位持珠等它穩定，確認倒數跨週期且該珠轉成色表首色，才能續走或放手。G30 從出口起最多等待 6 + 30 + 1 = 37 幀。剩餘幀數歸零、回升、逾時或讀回不符均停止。普通單人撈珠放手重試再查盤面、步數、持珠色、隊伍與 Combo 來源、玩家輸入及時計。取消先關閉轉轉入口，僅在同一回合、輸入管理器和持珠仍可核對時原位清理。[原生輸入](../src/PHOrbNative.mm) · [單步與完整重播](../src/PHOrbModel.c)
- `candidateAttempts[].hazardFishing`、`hazardFishingMS` 和 `takeColors` 記錄搜尋及可取色。`cppVerifiedPhaseCount` 計入全部取色組合，Rust v5 及相位詳表標出 `representativeTakes` 和 `takeCombinationCount`。執行以實取色和逐次 `fishEntries` 核對入口、出口、首色讀回，逾時保留 `conversionWindowFrames`。重播器要求完整步數、逐次換色及 `released`、`releaseConfirmed=true` 才顯示完整實機路徑。中止清理保留已確認進度和計畫路徑。[診斷](../src/PHOrbSessionDiagnostics.inc) · [重播](../tools/solver-replay/model.js)

### G30 原盤重搜與放手驗證

- Windows 和 macOS 正式求路測例均回報 1 ms、21 步、遮罩 63／27、預留 178 幀。Windows 從建置提交另行編譯，自由起手、允許斜移、800 ms、寬度 512、最多 48 步。五輪都找到相同路徑，外部計時 1.756～2.520 ms。第 12／13 步進出轉轉格交還爆彈，第 18／19 步交還邪魔。第一取允許六色，第二取允許火、水、光、闇。分別預留 38、68 幀，加上移動 42、穩定 18 和放手 12 幀，共 178／180 幀。[求路測例](../tests/orb_hazard_fishing_tests.inc)
- 獨立重播逐步核對兩顆供珠的身分。6 × 4 × 6 共 144 組取色及放手色都達光三、首消心四和首消至少 4 Combo，爆彈及邪魔均已交還。另驗兩條手排路徑。單換爆彈 21 步、104 幀，核對 36 組。雙換且兩次皆可取六色為 33 步、172 幀，核對 216 組。雙換逆序、缺心、毒傷、安全普通解及等幀拒絕案例均通過。[時間邊界](../tests/orb_fishing_time_bound_tests.inc)
- Windows 逐幀模擬採用 Session 計時函式和 FakeOrbEngine 的移動與換色邏輯，每秒 30 幀、每步 2 幀、穩定 6 幀。六種起始色各試倒數 1～30 幀，180 組正常時序皆可放手，餘 82～111 幀，單次換色最久 35 幀。原盤起始心色、倒數 17 幀，走完 21 步準備放手時餘 107 幀。第二步漏收一次時 180 組仍可放手，連續漏收兩次時 180 組均於第一步後停止，當時可用及所需均為 176 幀。原始數據見交付包 `verification/windows-g30.json` 與 `windows-g30.log`。[Session 計時](../src/PHOrbSession.mm) · [模擬引擎](../tests/orb_session_tests.mm)
- Apple 端純 C++ 及 Rust shadow 兩輪 Session 都從第 3 格必要本體技尚欠 3 回合充能開始，採減傷方案走完 21 步。兩輪皆記錄 `converted=2`、`phases=144`、`firstCombos=4`、`heartFours=1`、`bombs=0`、`released=1`，放手時餘 107 幀。另測最後一步交還、過早換色、時計回升或逾時、放手重試、隊伍失效、玩家接手、換場、結算和多人限制。[Session 測例](../tests/orb_hazard_fishing_session_tests.inc) · [原生測例](../tests/orb_effect_native_tests.inc) · [三人限制](../tests/orb_three_fishing_native_tests.inc)

### 6ebf677 編譯測試與交付

- 依本批「編譯測試」要求，在 `macos-26` 手動執行 CI #359 第 1 次，建置提交 `6ebf677a4a51d621427176bc5a7c38bf9e2c3d0e`。`solver_only=false`、`rust_shadow=true`、`ui_tests=full`。原生、Profiles、兩輪 Session、求路器、C++ ASan／UBSan、iPhoneOS arm64 編譯、嚴格簽章、瀏覽器及模擬器測試均通過。已核對四個原始產物的 SHA-256、ZIP CRC 和來源提交。[CI #359](https://github.com/hugotang/padcheaper/actions/runs/53147102547/attempts/1) · [版本說明](release-0.5.116.md)
- Windows 以同版執行檔及五份生成標頭核對 1,682 項目標檢查，全部相符。rustfmt、Clippy、Windows 與 aarch64-apple-ios 靜態庫編譯通過。Windows 和 macOS 各核對 659 組妨礙珠色表與遮罩、76 組庫存、62 盤共 306 個相位。Windows 另測 57 種色表、659 個單取遮罩、14,225 對雙取遮罩，逐一比較少 1 幀、同幀及多 1 幀，合計 44,652 次，零失配。另拒絕 14,884 個錯誤遮罩。[Rust 對照](../tests/orb_rust_simulation_tests.cpp)
- 一般取色抽測 21,888 組排程、76,608 次交換。另測 15,000 盤庫存和 187,295 個相位、3,000 盤不可消回復和 18,000 個相位。重播 19 盤歷史放手共 528 步、114 個相位。G260 三撈心仍為 15 步、315 幀。G95 假設扣至 390 幀時可用 28 步、334 幀完成配方，假設餘 324 幀時改求隊長攻擊為 17 步、312 幀。四條既有路徑共 720 種時序皆達到放手條件，900 個回程快照的延遲和錯過進格各觸發 120、84 次停止。[低血補心](../tests/orb_low_heart_fishing_tests.inc) · [連撈](../tests/orb_four_take_session_tests.inc)
- Windows 歷史盤比較 `2ec38a1` 與本版。19 盤按預算分為 27 組，暖機後交替五輪，兩版均達標 115／135，135 對路徑一致，`qualityLossRounds` 為空。G10、G12 雙取心在兩版分別預留 266、300 幀。舊 4P 8 Combo 盤只達 7 Combo，四轉轉荊棘的原盤、換色、旋轉三例都只能保證四種攻擊色。G30 另列於獨立測例。[歷史探針](../research/orb_history_probe.cpp)
- Windows 及 macOS 的 Coral B4、B5 普通搜尋每層各達標 24／24，逐層核對 144 個相位。B15 補搜兩平台均為 44 步、達成 6／6 目標。macOS 另測 B4 條件式六色四連，單取 0／48、連撈 0／24。光 T、心四和首消 9 Combo 案例在 800 及 2,000 ms 皆為首消 6 Combo，六個相位均未達標。[Coral B4](../research/coral_b4_six_fours_probe.cpp) · [條件式搜尋](../research/orb_timed_fishing_probe.cpp)
- iPhone 15、iOS 26.5 模擬器以標準 C++ 求路器執行 Scene 及舊版視窗的首次啟動與重啟，四份報告均為 `done`、零失敗。已逐張核對第 3／6 步預覽、4P 入口、等待本機 HOLD、執行中的開關與停止按鈕。橫向收合畫面的紅色「錯誤」為測試程式預期的 UUID 不符提示。320 px 瀏覽器截圖顯示三筆記錄、已確認放手及第 2／2 步。另用 Windows Edge 將 G30 的求路結果配合模擬換色回條，驗證預測、完整放手、第 19 步中止及缺少第二次換色讀回，逐例比對含原盤 22 個畫面及五種頁寬。[模擬器](../tests/overlay_probe.m) · [重播測例](../tests/solver_replay_tests.js) · [瀏覽器](../tests/solver_replay_ui_tests.js)
- 2027-01-01 交付至 `E:/ipa/PADCheaper-0.5.116-rust`。核對 729 份檔案雜湊、730 個 ZIP 項目和 1,693 個相對連結。dylib SHA-256 為 `ad61f8373d5f8258fe93757b381dcef4a78e39bec699a44632696107a4262ca3`，ZIP SHA-256 為 `5d83cf6f4f88e7b621dfa042a88dd7ecc277ed8bcb093e2efa885f1715b482c4`。[驗證收據](../research/verification-0.5.116.json)
- 手機待驗同類 180 幀盤面在 800 ms 內的實際求路、換色與放手時機、光三、首消心四與 4 Combo、殘留爆彈、HP 和等技後續回合。按 `generation` 核對 `hazardFishingSelected`、`fishingExchanges`、`fishEntries[].convertedColor`、`releaseConfirmed` 及 `releaseEvaluation`。[實機驗收](device-testing.md)

## 2027-01-01　0.5.115-rust 單人連續取色時間預算與 Rust 逐次比對（exp/rust-ios，已交付）

### 0.5.114-rust 實機紀錄

- 日服 23.7.0／108626、7838／3，隊長 #14501、助人 #14510。附件 `Pasted text.txt` 的 SHA-256 開頭 `0309353cbbc4`。第 754、755 行的 B3 第 5 回合（Auto 第 2 回合）G260 和 G261 起盤相同。6×5 盤固定心 1、光 10，轉轉在索引 18，六色、30 fps、每 30 幀換色。原生 420 幀，首步預扣 30 幀，可用 390 幀。
- G260 要求兩組光消除、心四、獨立光直行及首消至少 1 Combo。總 6 Combo 計入隊長、助人、徽章及技能的 +4、+3、+2、+2。三次取心以每次 157 幀計，僅進出六步也需 519 幀。16 個庫存方案保留 12 個，全部在時間預檢被擋下。G261 改求光三、心三及獨立光直行，首步後讀回 389 幀，第 7、9 步取心時分別剩 345、255 幀，倒數均為 30。第 8、10 步確認交還木、火，完成 10 步並確認放手，首消 3 Combo。當時預留 364 幀。
- 第 761 行的 B1 第 3 回合只留轉轉歷史。7×6 盤固定木 14、心 27，入口在索引 4。G253、G254 缺光 6，G255 減傷缺光 3。六次取色按最快順序也需 390 幀，與可用幀數相等時仍拒絕。三光案例使用合成盤，B1 的可行路徑待取得完整起盤後再核對。

### 交還珠色與原生時計

- 明確進出的單人路徑首取按全部色相預留。後續從上一顆交還珠沿啟用色表計至下一目標。回程移動加 6 幀進格餘量嚴格短於這段色距時，等待上限為換色次數乘週期再加 1 幀，否則回到全色相上限。移動、穩定和放手另計，總需求必須小於可用幀數。3 人及單人續玩沿用手動一次、全色相預留及原生操作窗口。[幀數計算](../src/PHOrbFishingTiming.h) · [Session](../src/PHOrbSession.mm)
- 庫存先估算最快交還順序，最後一次出口免計回程。混色方案逐一配對供珠和待取色，基本及額外形狀方案在截斷前優先保留時間足夠的選項。必要時搜尋節點按已用等待、上一出口及剩餘供珠剪枝，重播完整路徑後逐次核算。直行與四連引導另考慮同色第二組。降級診斷用 `anyPlanTimeFits` 辨識次數更多卻能較早取完的方案。[庫存與求路](../src/PHOrbAssistFishing.inc) · [形狀引導](../src/PHOrbFishingColumnGuide.inc) · [降級訊息](../src/PHOrbFailurePresentation.inc)
- 預覽、起手和拖曳按同一交換順序預留。原生確認出口珠色後，以出口剩餘幀追蹤移動時間。延遲時恢復全色相預留，珠子穩定後依現色、倒數及剩餘路程重算。每次進格仍需穩定、目標色和足夠倒數，放手前核對實際盤面、目標與安全條件。搜尋時達人覺醒的可選攻擊加成沿用全色相估算，放手時採實際經過時間。[執行紀錄](../src/PHOrbSessionDiagnostics.inc)
- 啟用 `PH_ORB_RUST_SHADOW` 時，對已重播核對的單人交換路徑呼叫 `ph_orb_fishing_timing_v1`。Rust 按色表中的順位獨立計算逐次等待、總等待、移動、穩定、總幀數及時間判定。所有欄位相符才採用 Rust 診斷摘要，拒收或失配時整份採用 C++。求路與現場輸入由 C++／Session 核對。[Rust](../src/orb-rust/src/fishing.rs) · [ABI 與比對](../src/PHOrbRustSimulation.inc) · [比對案例](../tests/orb_rust_simulation_tests.cpp)

### 原盤與時間邊界

- G260 以原盤和隊員資料自由起手，800 ms、寬度 512、最多 48 步。Windows 和 macOS 正式套件分別在 20 ms 和 24 ms 找到 15 步、315 幀的路徑。另在 Windows 從同一份提交獨立編譯，交替重搜五輪，耗時 17.368～26.690 ms。每次都搜得同一條 15 步路徑，第 9、12、14 步各取心一次，第 10、13、15 步交還光、闇、火。等色 157＋61＋31 幀，加移動 30、穩定 24 及放手 12 幀，共預留 315 幀。每輪六種放手色均首消 4 Combo，保留兩組光、獨立光直行及心四。[B3 原盤與求路](../tests/orb_fishing_time_bound_tests.inc)
- G261 的 10 步實機路徑按新模型重播，等色 157＋91 幀，總預留 298 幀。G260 另有手排 20 步交還闇、光、火及 26 步交還闇、木、火，分別預留 325 和 367 幀，三條路徑均通過六色重播。G117 完整 25 步路徑的預留由 394 降至 298 幀，原始實機紀錄僅確認第一步及中途放手。[舊紀錄與計時](../tests/orb_fishing_time_bound_tests.inc)
- G52 和 G95 缺完整 Combo 加減算資料，離線假設技能 +2、首消至少四組。Windows 自由起手各五輪，G52 全部達標，27 步、235 幀。G95 在原始 420 幀及假設首步扣至 390 幀下均達標 5／5，28 步、334 幀。假設扣至 324 幀時，完整配方的 22 個合格終局至少要移動 23 步。雙撈固定預留 278 幀，剛好 324 幀即拒絕，只容許 22 步。三撈以上最少需 327 幀。改求隊長攻擊方案後五輪皆為 17 步、312 幀。macOS 在 390 幀的完整配方為 28 步、334 幀，在 324 幀的隊長方案為 17 步、312 幀。[低血盤重播](../tests/orb_low_heart_fishing_tests.inc)
- 火＋心、水＋闇、光＋木和低血火＋心四組合成盤達標 20／20。單取光預留 185 幀，剩 190 幀時達標 5／5，剩 185 幀時五次都阻止起手。Apple 的兩輪 Session 均驗到 G95 在 390 幀保留完整配方、324 幀改求 `leader-attack`，驗至 `arming`。模擬引擎另外跑完三心 387 幀和三光 267 幀的六步交換。錯過心珠窗口時需 279 幀、剩 240 幀，交還延遲時需 286 幀、剩 286 幀，兩次都在第二次取色前取消並確認放手。[三撈與中止](../tests/orb_four_take_session_tests.inc) · [預算及換方案](../tests/orb_multi_fishing_session_tests.inc) · [低血與混色](../tests/orb_low_heart_fishing_session_tests.inc)
- Windows 另將 G260、G261、G95-debit、G95-attack 四條路徑交給 C++ Session 計時函式，結合 FakeOrbEngine 的時鐘與交換邏輯。依每秒 30 幀、走一步 2 幀、交還珠穩定 6 幀、即時確認交換，枚舉起始六色及倒數 1 至 30 幀。720 組都達到可放手條件，G260 放手時餘 121～297 幀。針對 900 個回程快照各自模擬交還延遲、錯過進格時機，分別有 120 及 84 次依時間判定中止，均與獨立逐幀核算相符。逐筆輸出見交付包的 `verification/windows-session-timing.json`。[執行時計](../src/PHOrbSession.mm) · [模擬引擎](../tests/orb_session_tests.mm)

### 2ec38a1 編譯測試與交付

- 依本批「編譯測試」要求，在 `macos-26` 手動執行 CI #358 第 1 次，建置提交 `2ec38a1e31ad4bee3e143f3fe4b55550ec5e124f`。`solver_only=false`、`rust_shadow=true`、`ui_tests=full`。原生、Profiles、純 C++ 及 Rust 兩輪 Session、求路器、C++ ASan／UBSan、arm64 iPhoneOS 編譯、嚴格簽章及瀏覽器測試通過。dylib 連結取色時間 v1、庫存 v1 和相位模擬 v5。[CI #358](https://github.com/hugotang/padcheaper/actions/runs/53103638430/attempts/1) · [版本說明](release-0.5.115.md)
- Windows 比對同版執行檔與五份生成標頭，1,682 個目標檢查全部相符。rustfmt、Clippy、Windows 與 aarch64-apple-ios 靜態庫編譯通過。時間抽測涵蓋 57 種色表、21,888 組排程及 76,608 次交換。54,720 次回程中有 30,211 次按交還色計，24,509 次採全色相。5,472 組時間相等時全數拒絕。另測 21,888 組無效輸入及 262,656 次刻意失配，整份回退至 C++ 的檢查均通過。原盤、合成及固定重播的 58 條候選路徑包含 113 次交換，共 174 次時間比對及 348 個相位全部相符。[Rust 取色時間](../src/orb-rust/src/fishing.rs)
- Windows 與 macOS 各核對 76 組庫存、62 盤共 306 個放手相位。Windows 另抽測 15,000 盤、90,000 筆色別、52,488 條條件及 187,295 個模擬相位，另測不可消回復 3,000 盤、18,000 個相位。重播六份紀錄的 19 盤完整放手，528 步、114 相位共 1,596 個值相符。G117 中途放手另計。[比對案例](../tests/orb_rust_simulation_tests.cpp)
- Windows 歷史盤面比較 `b6d2653` 和本版。19 盤分 27 組預算，各暖機一次再交替五輪，兩版均達標 115／135，125 對路徑相同，`qualityLossRounds` 為空。G10、G12 的雙撈等色從 314 幀減至 218、248 幀，整條路徑預留從 360、368 幀減至 266、300 幀。兩版都未達標的四組為舊 4P 8 Combo 盤及四轉轉荊棘盤的原盤、換色與旋轉。[歷史探針](../research/orb_history_probe.cpp)
- Windows 及 macOS 的 Coral B4、B5 普通搜尋各層均達標 24／24，逐層核對 144 個放手相位。B15 補搜在兩平台均為 44 步，滿足 6／6 目標。macOS 的額外 B4 條件式六色四連案例，單取達標 0／48、連撈 0／24。另在 6×5 光 T、心四和首消 9 Combo 的條件式搜尋中，800 和 2,000 ms 兩組都只達首消 6 Combo，六個相位均未達標。[Coral B4](../research/coral_b4_six_fours_probe.cpp) · [條件式搜尋](../research/orb_timed_fishing_probe.cpp)
- iPhone 15、iOS 26.5 模擬器以標準 C++ 求路器執行 Scene 及舊版視窗的首次啟動與重啟，四份報告均為 `done`、零失敗。已逐張核對第 3／6 步預覽、4P 入口、等待本機 HOLD、執行中的開關及停止按鈕。橫向收合時紅色「錯誤」對應模擬器測試程式的 UUID 與遊戲不符。320 px 瀏覽器重播頁正確顯示三筆紀錄、放手確認及第 2／2 步。[模擬器](../tests/overlay_probe.m) · [瀏覽器](../tests/solver_replay_ui_tests.js)
- 2027-01-01 交付至 `E:/ipa/PADCheaper-0.5.115-rust`。核對 720 份檔案雜湊、721 個 ZIP 項目和 1,681 個相對連結。dylib SHA-256 為 `501271fda3034b52f52cc7d75c0b6a9514e620bf9bdd75dc3cf204d13c16777f`，ZIP SHA-256 為 `a631643ab28f667b4e504cfa00839e0c182c9ada1ab5efa659138bde9fcbd3b8`。[驗證收據](../research/verification-0.5.115.json)
- 新版手機待驗首步實扣、每次進出格、原生倒數、隊長攻守、心四、放手確認及 HP 讀回。按 `generation` 核對 `rustFishingTiming`、`waitFramesByTake` 和 `fishEntries`，中止時查 `exitAvailableFrames`、`exitCountdown` 及 `fishingTimeFailure.nextWaitFrames`。

## 2026-12-31　0.5.114-rust 六色撈珠、隊長降級與 Rust 庫存比對（exp/rust-ios，已交付）

### 0.5.113-rust 實機與原盤

- 日服 23.7.0／108626、7854／1、隊長 #14510／#14501。診斷檔 SHA-256 開頭 `609afa706e04`。按 `generation` 去重，保留的 9 次放手共 285 步，8 次預測滿足原隊長條件。Rust 相位模擬 v5 比對及採用 54／54 相位。B8 G21 抓珠時剩 420 幀，首步預扣後可用 390 幀，首步後讀到 389 幀，單次取光完成 42／42 步。雙撈和不可消回復仍待實機紀錄。
- B19 第 27 回合 G52（第 643 行）HP 110,135／220,270，5×4 盤保底 3 心。G50～52 都在求路前被心四門檻擋住。上一版 0.5.112-rust 的 B6 第 10 回合 G95（`7c7889b5a635`，第 591 行）HP 327,207／660,810，6×5 盤保底 2 心。兩盤的原配方都要求獨立光直行兩組、木直行一組及心四。兩次停止時都缺少該回合總 6 Combo 的加減算證據。[原盤資料](../tests/orb_low_heart_fishing_fixture.h)
- B17 第 24 回合 G46（第 646 行）完成 28 步，改求減傷後有光 L、光三、心三和兩組火三，缺光直行。武裝無效由 5 回合讀回 0。G45 僅留搜尋摘要，依 G46 起盤和保留的前代攻擊條件重建，固定木 3、光 8，第 4 格隊員可用木或光 L 回復 4 回合。保留光直行需補兩木或兩光。390 幀預扣後剩 360 幀，等色、穩定及放手需 344 幀，每步 2 幀且必須留有餘量，最多走 7 步。[B17 庫存與時間案例](../tests/orb_fishing_time_bound_tests.inc)

### 六色選擇、低血心珠與隊長降級

- 一般單人 Auto 和綁定當前回合的單人智慧轉一次先合併低血要求，確認 Combo 加減算與首消範圍，再計算完整形狀下限。低血條款本身缺心時，依轉轉色表、可用入口、可交還的珠數、鎖珠、荊棘設定和首步扣時後的時鐘決定能否進入連撈搜尋。估算可交還的珠數時先扣起手持珠。低血條款已有足夠的心珠時沿用既有普通、單撈及連撈流程，例如心三已有三顆，配方另需精確心四。每次降級重新加入低血條款，保留可編輯的原配方。[條件合併](../src/PHOrbRecovery.inc) · [規劃與放手](../src/PHOrbSession.mm)
- 單次和連續取色共用當回合完整目標，按實際色表選取六色，允許一次路徑補多色。單撈按需求排序後最多選兩個顏色求路，按整輪時間預留，可在入口放手並交出手持珠。明確進出時逐次核對供珠、等色和穩定時間，重播所有放手色及其他轉轉的共相，核對心四、武裝 L、隊長目標、Combo、HP 與荊棘。一般單人可在整輪時間不足時嘗試較短的安全窗口。預檢、搜尋深度和診斷共用嚴格幀數邊界。低血補心入口限上述單人操作，排除固定步驟、活動、多人與不可消回復。[幀數上限](../src/PHOrbFishingTiming.h) · [連撈](../src/PHOrbAssistFishing.inc)
- 任選色的單組形狀會逐色計入同色固定目標的需求。武裝 L 各色均可回復足夠回合時沿用原有 L。連撈每條路徑限一個入口、六次取色，基本庫存最多 8,192 個狀態及 12 個方案。截斷前優先保留時限內的不同 L 分配和取色數量組合，再補供珠變體。固定起手的持珠排除於供珠距離排序。六色對照涵蓋火＋心、水＋闇、光＋木、低血火＋心、短時鐘取光及固定起手取火。[庫存](../src/PHOrbSolver.cpp) · [取色案例](../tests/orb_multi_fishing_tests.inc)
- 單轉轉盤若取色後恰好有四顆珠，且另一色需獨立直行，額外列舉四連與直行位置。扣除兩種形狀後僅餘一色時，先按全部放手色相檢查完整終局。沿用原方案至多三分之二的搜尋時間，考慮手持珠、待補珠、移動距離、封條及併消。診斷分開記錄終局預檢、排序、實際交換後核對及引導逾時。失敗時可在既有時限內回到普通搜尋。[直行引導](../src/PHOrbFishingColumnGuide.inc)
- `turnObjectives.recoveryInventory` 記錄保底、可能值、低血條款和完整目標的心珠下限、缺額、強制取色數及上限。`teamTurnFallback` 保留前一代的目標層級、失敗狀態、各色缺額、最低交換選項、可用幀及步數上限。搜尋受限時標記枚舉完整度及方案截斷。沒有取得交換方案時，次數及步數留空並列出已知阻因。面板和轉轉歷史可追溯前一代的降級原因。[診斷](../src/PHOrbFailurePresentation.inc) · [隊長規劃](../src/PHOrbTurnPlanning.inc) · [面板](../src/PHOrbController.m)

### Rust 庫存與原盤求路

- 啟用 `PH_ORB_RUST_SHADOW` 時，獨立庫存介面 `ph_orb_inventory_v1` 比對起盤六色的保底和最大珠數、指定形狀珠數、組數及總需求下限。考慮鎖定轉轉、共相、妨礙珠、最少消珠、形狀共用及首消限定直行。全部相符才採用 Rust 摘要，失配時整盤採用 C++ 並記下原因及色別。放手模擬使用原有 v5，求路與執行安全由 C++ 核對。[Rust](../src/orb-rust/src/inventory.rs) · [介面與比對](../src/PHOrbRustSimulation.inc) · [比對案例](../tests/orb_rust_simulation_tests.cpp)
- `rustInventory` 隨 `searchTrace`、`executionHistory[].search` 及 `spinnerHistory` 記錄同一代的起盤與目標，涵蓋進入求路前已停止的盤面。搜尋選定另一個武裝 L 或補入 L 時，使用原盤和最終目標重算。[歷史紀錄](../src/PHOrbSessionDiagnostics.inc) · [武裝 L 改選](../tests/orb_assist_session_tests.inc)
- 已核對 G52、G95、G46 三盤各 15 個 JSON 盤面欄位。獨立排出的路徑通過六色重播，G52 單取心 32 步預留 245 幀，G95 雙取心完整配方 28 步預留 400 幀，隊長攻擊加心四 21 步預留 386 幀。G95 只記錄 420 幀原始時鐘，390 幀為假設扣 1 秒。兩盤 Session 的 +2 Combo 為合成資料，另驗證缺少加算證據時會停止。[盤面重播](../tests/orb_low_heart_fishing_tests.inc) · [Session](../tests/orb_low_heart_fishing_session_tests.inc)
- Windows 開發期間以 800 ms、寬度 512、最多 48 步自由起手，假設技能 +2 及首消至少 4 Combo。加入直行引導前兩盤原配方各 0／5，加入後各 5／5。G52 搜得 27 步預留 235 幀，G95 原始時鐘搜得 28 步預留 400 幀。假設只餘 390 幀，G95 的雙取完整配方共有 22 個符合六相位的固定終局。即使手持珠可免費移動，其餘珠子放寬為最小距離配對也至少需 23 步，預留 344＋46＝390 幀，嚴格時鐘只容許 22 步。獨立測試的隊長攻擊加心四方案搜得 18 步預留 380 幀。以上為離線測量。[原盤搜尋](../tests/orb_low_heart_fishing_tests.inc)

### b6d2653 編譯測試與交付

- CI #356 在 `c578198` 編譯 PHOrbPlanning 時失敗。Apple SDK 的 `MAX` 巨集將兩個最少消珠欄位提升為 `int`，與 `unsigned` 常數比較時觸發兩處 `-Wsign-compare`。已用相同整數提升規則在本機重現，於 `b6d2653` 統一比較型別。[CI #356](https://github.com/hugotang/padcheaper/actions/runs/52961547693)
- 依六色撈珠完成後的「編譯測試」要求，以 `b6d26534d50dc969169c5f579b52f852a6c697a4` 在 `macos-26` 手動執行 CI #357 第 1 次，選用 `solver_only=false`、`rust_shadow=true`、`ui_tests=full`。原生、Profiles、兩輪 Session、求路、C++ ASan／UBSan、iPhoneOS arm64 編譯、嚴格簽章及瀏覽器測試通過。交付的 dylib 同時連結 Rust 庫存 v1 及相位模擬 v5。[CI #357](https://github.com/hugotang/padcheaper/actions/runs/52963975347/attempts/1) · [版本說明](release-0.5.114.md)
- Windows 通過 rustfmt、Clippy、主機及 iOS arm64 Rust 靜態庫編譯、1,682 個目標指紋、836 個符號、五份生成標頭、12 套 Python／JavaScript 及可攜 C／C++ 測試。Windows 與 macOS 各通過 76 組起盤庫存和 62 盤、306 個相位的 Rust／C++ 比對。Windows 另抽測 15,000 盤的 52,488 條目標、90,000 筆珠色資料及 187,295 個相位。不可消回復另測 3,000 盤、18,000 個相位。舊版實機紀錄中 19 盤完整放手共 528 步、114 個相位的離線重播均相符。[比對測試](../tests/orb_rust_simulation_tests.cpp)
- Windows 原盤五輪重搜均採用 800 ms、寬度 512、最多 48 步和合成的 +2 Combo，起手與路徑由求路器選取。G52、G95 原始時鐘與 G95 隊長攻擊方案各 5／5，三組分別走 27、28、18 步，每條重播六個放手相位。macOS 的三組求路步數及預留幀數相同，耗時分別 23、36、33 ms。G95 預扣後的原配方在 Windows 為 0／5。合成的火＋心、水＋闇、光＋木和低血火＋心共 20／20。30 fps、每 30 幀換色的案例中，兩步取光預留 185 幀，剩 190 幀時 5／5 達標，剩 185 幀時五次均未取得可用路徑。[原盤求路](../tests/orb_low_heart_fishing_tests.inc)
- macOS 的純 C++ 和啟用 Rust 兩輪 Session 均確認 G52、G95 以完整目標進入求路，缺少總 Combo 證據時會停止。假設 G95 可用 390 幀，原配方求路失敗後，自動改求 `leader-attack`，驗至 `arming`。兩次取心、心四、原隊長條件、首消至少四組及荊棘安全均通過起手前檢查。合成雙色與低血雙取心案例另用模擬引擎核對取色、交還和放手。完成最後一步後，若 HP 或 Combo 證據在放手前失效，會取消並確認放手。[Session](../tests/orb_low_heart_fishing_session_tests.inc)
- Windows 同機比較上版 `da37029` 與本版。19 個不同盤面分成 27 組預算案例，各暖機一次再交替測五輪，兩版各達標 115／135，135 對路徑相同，`qualityLossRounds` 為空。舊 4P 8 Combo 盤只達 7 Combo，四轉轉荊棘原盤、換色和旋轉盤均只消到四種攻擊色。[歷史盤面](../research/orb_history_benchmark.py)
- 兩平台的 Coral B4、B5 普通搜尋每層各四盤，24 次求路和 144 個相位都達標。B15 補搜均為 44 步、6／6。macOS 額外測 B4 條件式六色各四連，單取模式達標 0／48，其中 26 個候選曾進入轉轉格。連撈模式達標 0／24，重播的 24 個候選都只有普通移動。獨立的 6×5 光 T、心四與首消 9 Combo 測例，在 800 和 2,000 ms 下的雙取候選分別首消 5 和 6 Combo，均未達標。[Coral B4](../research/coral_b4_six_fours_probe.cpp) · [條件式搜尋](../research/orb_timed_fishing_probe.cpp)
- iOS 26.5 的 iPhone 15 模擬器以標準 C++ 求路器執行介面測試。Scene 和舊版視窗首次啟動與重啟共四份報告均為 `done`、零失敗。核對兩種視窗的第 3／6 步預覽、4P 入口、執行中開關、等待 HOLD、停止及重啟後的隊伍 B。橫向收合時只留氣泡，紅色「錯誤」對應測試程式的 UUID 與遊戲不符。320 px 瀏覽器重播頁顯示三筆紀錄、第 2／2 步及放手確認。[模擬器](../tests/overlay_probe.m) · [瀏覽器](../tests/solver_replay_ui_tests.js)
- 交付至 `E:/ipa/PADCheaper-0.5.114-rust`，核對 714 個檔案雜湊、715 個 ZIP 項目與 1,661 個相對連結。ZIP SHA-256 為 `5af1ee5ae8f3d3daadce85ee8dd31d269babf58ff9a68478f87ac9e8dac8e6d8`。實機待核對首步扣時、各色取珠與交還、心四、總 Combo、隊長攻守、放手、武裝及 HP 讀回。按 `generation` 核對 `rustInventory` 和 `rustSimulation` 的 `status`、`summarySource` 及 `comparisonMicros`。相位模擬另查 `matchedPhases` 和 `usedPhases`。[驗證收據](../research/verification-0.5.114.json)

## 2026-12-31　0.5.113-rust 首步扣時與 Rust 不可消回復（exp/rust-ios，已交付）

### 0.5.112-rust 實機紀錄

- 第二份 `Pasted text.txt`（SHA-256 開頭 `e5f9e796630a`，第 96–99、352–353、766、772、774–775 行）記錄 7854／1，B10 第 15 回合 G117。隊長 #14510、助人 #14501，HP 213,848／660,810。111 ms 內評估 48,127 個候選，所選路徑共 25 步，預定在第 15、17 步從右下角轉轉（索引 29）各取一顆光。按原始盤面重播，六種放手顏色均可首消 5 Combo，含兩條獨立光直行、木直行和心四連。原隊長條件含光直行、光與心各一組和總計 6 Combo。計入加減 Combo 後要求首消至少 1 Combo。
- 原生接受起點及 `12 → 19`。166 ms 時因後續取色及路徑時間不足而停止，已確認 1／25 步，兩次取色都未執行。`cancelled-released` 的 `releaseConfirmed=true` 確認清理放手，`releaseEvaluation` 為空。紀錄的觀察盤與第一步重播相符，只有木四和心三。將右下角轉轉窮舉六色，連同盤內落珠都沒有光消除，達不到原隊長與光心減傷條件。紀錄未包含天降或原生倍率結算。
- 兩份紀錄按 `generation` 去重後有 11 次完整放手共 301 步，G81、G84 採用減傷方案。其中 10 次完整放手的 60 個預測相位均通過 Rust v4 對照，另有 G117 完整路徑的 6 個預測相位相符。G81 的不可消回復由 C++ 處理。第一份紀錄（`7c7889b5a635`，第 591 行）的 B6 G95 因低血固定心珠只有 2 顆、合併目標需 4 顆，在規劃時已停止。

### 計時與診斷修正

- G117 在 30 fps 抓珠時讀到 420 幀，預留 50 幀移動、314 幀等色、18 幀穩定及 12 幀放手，共 394 幀。首步後仍需 392 幀，執行上限為 15,066 ms。JP 23.7.0／108626 同版程式在抓珠時設定首步旗標，首次交換才按有號十分之一秒修正剩餘幀並清除旗標。舊紀錄缺少修正值及拒絕當幀讀數。以合成的 1 秒扣時為例，可用 390 幀，兩次取色最多可排 22 步。[目標與指紋](../targets/orbs-23.7.0.json) · [原生讀取](../src/PHOrbNative.mm)
- 一般單人求路、起手及持珠等待共用扣時後的可用幀數。延長時間等原生計數器反映後才採用。若預扣後連移動一步及安全放手的時間都不足，Auto 和「轉一次」會在求路前停止。連撈規劃按取色次數限制步數，讓現有攻守方案在抓珠前重試。首步扣時生效後只用原生剩餘幀。連撈資格診斷亦會讀取本盤的荊棘設定。[幀數](../src/PHOrbModel.c) · [求路與執行](../src/PHOrbSession.mm) · [連撈預算](../src/PHOrbAssistFishing.inc)
- `timing` 保留原始幀、首步旗標、修正值和可用幀。撈珠執行另記 `dragClock`、`firstSwapClock` 及拒絕時的 `fishingTimeFailure`。同一操作窗內已確認的交換即使觸及 0.4 秒急停線，也會在當幀記下步數及時鐘再停止。`spinnerHistory` 用 `predictedOriginalLeaderMet` 保留全程預測，中止時 `originalLeaderMet` 及來源為空，正常放手則標明 `predicted-board` 來源。[時鐘欄位](../src/PHOrbDiagnosticPresentation.inc) · [執行歷史](../src/PHOrbSessionDiagnostics.inc)
- 已寫 G117 完整與首步六色重播、原生扣時與座標轉換後複核、Auto 預算歸零、改走可行隊長方案、起手前縮時、首步突降、急停及正常完成案例。五份目標檔及生成標頭的 1,682 個指紋已與同版執行檔逐一核對，差異為零。實機待核對同類兩次取色盤的首步前後讀數、可行步數、放手評估及隊長條件。[盤面重播](../tests/orb_fishing_time_bound_tests.inc) · [原生時鐘](../tests/orb_effect_native_tests.inc) · [Auto](../tests/orb_multi_fishing_session_tests.inc)

### Rust C ABI v5 不可消回復與後續連消

- v5 將 Rust 模擬擴至一般單人的多色不可消回復，以及固定隊 B2 的單色回復。C++ 先核實本回合哪些珠色的潛覺足以解除全部剩餘回合，再把色彩遮罩傳給 Rust。求路、重播和相位比對共用固定盤限制，排除首消限定活動、首消加算及撈珠。v1～v4 介面仍按原有的不可消遮罩模擬。[Rust 模擬](../src/orb-rust/src/lib.rs) · [介面](../src/PHOrbRustSimulation.h) · [求路與重播](../src/PHOrbSolver.cpp)
- Rust 從最下排起逐排向上，每排由左至右，依整個同色相連區找第一個實際消除組。相鄰的未消同色珠也會影響順序和四連是否獨立。只有首組為合資格顏色的獨立四連且四顆全消才預測解除。第二波起才可消原先受阻的顏色，首消直行和回血統計只計第一波。[相位核對](../src/PHOrbRustSimulation.inc) · [統計欄位](../src/PHOrbPhaseDiagnostics.h)
- C++ 求路並重播後，逐相位核對珠色、消除組、落珠、統計和解除預測。全部相符才採用 Rust 摘要，任一差異就整盤採用 C++。有回復策略的盤面會在 `colorPhases.phases` 記錄 `unmatchableRecoveryPredicted`、`recoveredColors` 和 `recoveryHeartFours`。後兩項只計模擬解除後消到的原受阻珠色和心四連。沒有轉轉時也會將同一 `generation` 的相位寫入 `executionHistory[].colorPhases`。轉轉盤按相同解除次序重算原隊長條件。C++ 負責選路、目標和放手安全，實際解除由下一次穩定盤的 `unmatchableRecovery.actualConfirmed` 確認。[相位診斷](../src/PHOrbDiagnosticPresentation.inc) · [執行歷史](../src/PHOrbSessionDiagnostics.inc)
- 已寫回歸案例，涵蓋掃描先後、未消鄰珠、解除後沒有相應消除組、第二波才出現的直行與心四連、舊介面、非法策略及第六個相位出錯時的整盤回退。Session 案例涵蓋必要技能冷卻、固定 B2 和雙相位原隊長條件。[Rust 對照](../tests/orb_rust_simulation_tests.cpp) · [耐久](../tests/orb_required_cooldown_session_tests.inc) · [固定 B2](../tests/orb_unmatchable_session_tests.inc) · [雙相位](../tests/orb_team_turn_session_tests.inc)

### G117 原盤求路與低血心四

- Windows 使用紀錄的盤面、強化狀態、六名隊員與 Combo 加減算，自由起步，三組條件交替各跑五次，逐條重播六種轉轉顏色。按原始 420 幀，雙撈五次重現相同的 25 步、394 幀、48,127 個候選，含 23,342 次計算和 24,785 次快取命中。完整配方達標 5／5。[撈珠時限](../src/PHOrbFishingTiming.h)
- 假設首步扣 1 秒，可用 390 幀。雙撈最多容許 22 步。五次均搜出 21 步、386 幀的候選，六色都缺第二條光直，僅達 3／4 項。Session 只接受安全且配方完整達標的連撈。每輪有 6 個方案完成搜尋，另 4 個超出幀數。首次求路在限時內完成，未觸發延長搜尋。[連撈選取](../src/PHOrbSession.mm) · [重試條件](../src/PHOrbSearchAttempt.h)
- 按紀錄第 514–515 行，HP 32.4% 需保留心四。以 `leader-attack` 的 800 ms 基礎預算獨立重搜，五次均找到同一條從 `26 → 21` 起步的 18 步普通路徑，預留 48 幀，耗時 545.150–616.112 ms。六色都首消 4 Combo，包含光直、木直及心四。這組只驗證求路器和重播。Session 的交接使用合成時鐘案例驗證，G117 當時實際扣時與新版本實機交接待驗。交付包 `verification/windows-g117-search.json` 保留逐次結果及獨立預跑紀錄。[低血條件](../src/PHOrbRecovery.inc) · [Session 案例](../tests/orb_multi_fishing_session_tests.inc)

### da37029 編譯測試與交付

- 使用者於 2026-12-31 要求「編譯測試」。以 `da37029e264fb51fe94f0372501b8fec0870ea2a` 在 `macos-26` 手動執行 CI #355 第 1 次，選用 `solver_only=false`、`rust_shadow=true`、`ui_tests=full`。原生、Profiles、Session、求路、C++ ASan／UBSan、iPhoneOS arm64 編譯、嚴格簽章和瀏覽器測試通過。iOS 26.5 的 iPhone 15 模擬器通過 Scene 和舊版視窗的初次啟動與重啟。模擬器介面使用標準 C++ 求路器，macOS Session 和交付的 dylib 啟用 Rust。[CI #355](https://github.com/hugotang/padcheaper/actions/runs/52895642770) · [版本說明](release-0.5.113.md)
- Windows 通過 rustfmt、Clippy、主機及 iOS arm64 Rust 靜態庫編譯、1,682 個目標指紋、836 個符號、五份生成標頭、12 套 Python／JavaScript 及可攜 C／C++ 測試。Windows 和 macOS 的 Rust／C++ 比對各通過 62 組輸入、306 個相位。Windows 另測一般盤 15,000 盤、187,295 個相位，回復盤 3,000 盤、18,000 個相位，與獨立驗算相符。回復盤中 2,007 盤隨相位改變觸發結果，2,027 個相位預測解除，其中 2,008 個在後續消到原受阻珠色，1,890 個出現解除後心四。[逐相位測試](../tests/orb_rust_simulation_tests.cpp)
- v5 重播六份舊版實機紀錄中已完整放手的 19 盤、528 步。114 個相位共 1,596 個共通欄位值、另有 54 個連消波數及 72 個 L／十字統計值，全部吻合。G81 六相位都預測解除，舊版實機觀察到下一盤已解除，潛覺單獨貢獻量待確認。G117 的完整預測和中止重播另列在交付包 `verification/windows-recorded-v5.json`。
- Windows 與 `09b32f7` 比較歷史盤面。兩版各暖機一次再交替測五輪，27 盤各達標 115／135 次，`qualityLossRounds` 為空。舊 4P 8C 盤仍為首消 5、共 7 Combo，四轉轉加荊棘的原盤、換色及旋轉三組也未達標。[歷史盤面](../research/orb_history_benchmark.py)
- Windows 和 macOS 的 Coral B4、B5 普通搜尋每層各通過 24 條路徑、144 個相位。macOS B5 原盤三次 800 ms 測項用時 468、387、381 ms。B4 額外診斷的條件式取色單取 0／48、連撈 0／24 達標，72 條候選均可重播。B15 補搜兩平台均以 44 步達標 6／6。[首波驗算](../tools/verify_coral_first_waves.py)
- 交付至 `E:/ipa/PADCheaper-0.5.113-rust`，核對 713 個檔案雜湊、714 個 ZIP 項目和 1,648 個相對連結。ZIP SHA-256 為 `c8cec1d1230c7227ad6e65fc5dc256a2c7f855817beae867f39dea31d5175ddd`。實機待核對首步扣時、兩次取光和隊長條件，並確認 `abiVersion=5`、`matchedPhases`、`usedPhases`、`summarySource`、耗時及下一回合的不可消回復。[驗證收據](../research/verification-0.5.113.json)

## 2026-12-30　0.5.112-rust 必要技能耐久、Rust 首消形狀與攻擊補搜（exp/rust-ios，已交付）

### 0.5.111-rust 實機紀錄

- `Pasted text.txt`（SHA-256 開頭 `72ab2dc0fdae`，第 153、821、1078 行）記錄 7854／1 B4 第 5 回合 G49。第 4 格小櫻 #14512 的本體技 67884 在第 2 回合施放，當前充能 3／4。HP 225,468／594,833，光、暗不可消剩 4 回合。減傷需要光、心各一組及總計 6 Combo，技能加 2 後仍需首消 4 Combo。盤面有 16 光、13 心、1 個轉轉及 3 顆荊棘，缺少可用的潛覺解除證據。連撈檢查 7,252 個珠量狀態，方案與求路候選均為 0，耗時 3 ms。
- 第 829–830 行的 G45～G48 共確認放手 125 步。C ABI v3 的 24 個相位均為 `match` 並採用 Rust 摘要，合計 157 組、30 波，平均每盤比對 11.917 μs。G46～G48 有完整起盤及 83 步路徑，獨立重播 18 個相位與舊版紀錄相符。G46 首消含木、光各一組 L。G47 觀察盤對應相位 3，首消 9 Combo 再連消 1。

### 攻擊補搜的實機成本

各份紀錄按 `generation` 去重，只計單人已放手的轉轉盤。0.5.110 的兩份紀錄為 `8ddfc38689a6` 第 785–786 行、`732804761290` 第 767、773–774 行。時間取自 `totalElapsedMS` 和 `stageTiming.attackAlternativeMS`。

| 版本 | 放手盤數 | 有補搜 | 提早停止 | 求路合計 | 攻擊補搜 | 佔比 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 0.5.110-rust | 23 | 19 | 15 | 9,886 ms | 7,302.604 ms | 73.87% |
| 0.5.111-rust | 4 | 4 | 3 | 2,482 ms | 1,796.818 ms | 72.39% |
| 合計 | 27 | 23 | 18 | 12,368 ms | 9,099.422 ms | 73.57% |

- 0.5.110 用保留完整路徑的 7 盤讀取選中嘗試的計數，0.5.111 的 4 盤有同代合計。當中一般單人共用預算且確有補搜的 8 盤，有 7 盤各搜兩輪，合計 1,066,753 個候選、2,614.549 ms、0 次改善。另一盤為 0.5.110 第二份 G47，3 輪、244,954 個候選、528.327 ms、1 次改善。0.5.111 G46 是武裝回復，另耗 571.697 ms。
- 0.5.110 第二份 G44 求路 784 ms，最後改善在 576.823 ms，缺少逐輪資料，改善來源待確認。保留連續兩個有候選的方向都無改善才提早停止，改善後重新計數。新紀錄用 `stageTiming.attackDirections` 逐輪列出嘗試索引、目標、候選、重評略過數、耗時和改善。若一輪停滯就收尾會省去某方向，該方向及其後各輪標記 `pastOneStallStop=true`。達標前的長連救援計入方向數，耗時填 `null`。[方向統計](../src/PHOrbDiagnosticPresentation.inc) · [時間核對案例](../tests/orb_search_attempt_session_tests.inc)

### 本批源碼

- 必要技能冷卻時，先核對當回合選定的減傷或進攻條件和必要回血。多色目標計算仍可消的不同珠色數，其他形狀和組數保留可選色。當前有效二體攻擊及潛覺能覆蓋整段不可消時，允許後續連消的條款交由求路驗證解除次序。首消回血的 HP 下限和精確顆數仍需在解除前達成。已確定衝突時記錄 `planning-blocked`、`solverStarted=false` 及 `requiredSkillWait.lastPlan.blocker=unmatchable-goal`，顯示格位、圖鑑編號、充能、不可消色、剩餘回合與衝突條款。[耐久規劃](../src/PHOrbTurnPlanning.inc) · [停止原因](../src/PHOrbRequiredCooldownSession.inc) · [G49 案例](../tests/orb_required_cooldown_session_tests.inc)
- C ABI v4 每相位增加 24 bytes，保留 v1～v3 介面。首波按六種基本色統計 L、十字、橫排、九宮格。L 和十字要求整組恰好五顆，九宮格要求完整九顆，含多條完整橫列的同一相連消除組只計一次。共享與獨立相位的分組、重力盤面和統計全部吻合才採用 Rust，任一相位有差異就整盤使用 C++ 診斷。[Rust](../src/orb-rust/src/lib.rs) · [相位核對](../src/PHOrbRustSimulation.inc) · [獨立驗算及第 100 相位差異案例](../tests/orb_rust_simulation_tests.cpp)
- 一般單人 Auto 的多相位補搜，若已保留安全達標、回血進度已滿且無待處理優先方向的路徑，並確認隊伍沒有達人計時覺醒，取該方向開始時的攻擊基準作下限。低於下限的候選省去原目標重評，仍參與後續換珠。相同或更高的基準仍核對原目標及同分順序。兩版 G47 放手盤各新增單步、單執行緒與雙執行緒對照，使用只補搜光十字的測試隊伍。[求路與停止條件](../src/PHOrbSolver.cpp) · [方向案例](../tests/orb_attack_alternatives_tests.inc)

### 09b32f7 編譯測試與交付

- 使用者於 2026-12-30 要求「編譯測試」。CI #354 第 1 次在 `macos-26` 手動執行，選用 `solver_only=false`、`rust_shadow=true` 和 `ui_tests=full`。通過原生、Profiles、Session、求路、C++ ASan／UBSan、iPhoneOS arm64 編譯、嚴格簽章與瀏覽器測試。iOS 26.5 的 iPhone 15 模擬器通過 Scene 和舊版視窗的首次啟動與重啟。模擬器介面使用標準 C++ 求路器，macOS Session 和交付的 dylib 啟用 Rust。[CI #354](https://github.com/hugotang/padcheaper/actions/runs/52753518016) · [版本說明](release-0.5.112.md)
- Windows 通過 rustfmt、Clippy、主機與 `aarch64-apple-ios` Rust 靜態庫編譯、1,679 項目標檢查、831 個符號、五份生成標頭、12 套 Python／JavaScript 測試及可攜 C／C++ 測試。Windows 與 macOS 各通過 53 組輸入、292 個相位，包含 13 條實機路徑及第 100 個相位差異的整盤回退。Windows 另抽測 15,000 盤、187,295 相位，含 5,951 盤帶獨立相位，Rust 與 C++ 及獨立驗算全部相符。[獨立驗算](../tests/orb_color_oracle.h)
- Windows 用 v4 重播四份舊版實機紀錄的 13 盤、372 步。78 個相位各 14 個共通欄位共 1,092 項，另含 0.5.111-rust 的 18 項連消波數，全部相符。L 和十字按 C++ 與獨立驗算比對。macOS Session 涵蓋 G46 首消木光雙 L、G49 耐久停止及每輪補搜計數。舊版重播收在交付包 `verification/windows-recorded-v4.json`。[Session 相位案例](../tests/orb_color_phase_session_tests.inc)
- Windows 以 `53171f0` 為基準，兩版各暖機一次再交替求路五輪。27 組歷史盤面各達標 115／135 次，`qualityLossRounds` 為空。舊 4P 8C 盤仍為首消 5、共 7 Combo，另有四轉轉加荊棘的原盤、換色及旋轉三組未達標。G19 兩版同為 27 步、首消 6 加 9 Combo，C++ 求路中位數由 580.526 降至 470.655 ms，時間只涵蓋求路呼叫。[歷史盤面比較](../research/orb_history_benchmark.py)
- Windows 和 macOS 的 Coral B4、B5 普通搜尋每層各通過 24 條路徑、144 個相位。macOS B5 原盤三次 800 ms 測項用時 463、463、484 ms。B4 另測條件式取色，單取 0／48、連撈 0／24 達標，連撈有 23 條可重播路徑。0.5.59 第 13 回合 800 ms 第三次（trial=2）為 `NoRoute`。B15 補搜兩平台皆達標 6／6、44 步。[首波驗算](../tools/verify_coral_first_waves.py)
- 交付至 `E:/ipa/PADCheaper-0.5.112-rust`，核對 707 個檔案雜湊、708 個 ZIP 項目和 1,632 個相對連結。ZIP SHA-256 為 `b354e3ae953091949b95b2500996e60a5acaab65a6a4c031d873d247473f8e9a`。實機待確認 G49 同類停止原因、v4 逐色形狀、連撈獨立相位與整盤回退，並比較重評略過數、後續改善、耗時及放手品質。[驗證收據](../research/verification-0.5.112.json)

## 2026-12-30　0.5.111-rust 逐相位 Combo、心珠與連消統計（exp/rust-ios，已交付）

### 0.5.110-rust 真機紀錄（C ABI v2）

- 特殊地下城 #7842 首份紀錄（SHA-256 開頭 `8ddfc38689a6`，第 96–97、159、776、785–786、1034–1035 行）確認 G4～G8、G11 共 6 盤放手、201 步。36 個相位全部採用 Rust 摘要。第二個子關 B2 觸發必要規則 5 時，自來也本體充能 4／5，冷卻耐久關閉。
- 第二份紀錄（`732804761290`，第 84–85、142、147、767、773–774、1020–1023 行）顯示 #7842 全部 Clear，累計 32 盤、輸入錯誤 0。冷卻耐久已開啟，`lastPlan` 為空。保留的 `requiredSkillStop` 與首份紀錄相同，`lastStopMatchesBattle=false`。第 5 個子關第 3 回合自來也本體以 5／5 充能確認施放。第 2 個子關 B2 是否靠耐久接續，仍需當回合紀錄確認。
- 第二份紀錄的 `spinnerHistory` 保留 16 盤，另有 `lastFishingSuccess` 的 G21。依 `generation` 去重後，17 盤均達標並確認放手，共 492 步，102 個相位全部 `match` 且 `summarySource=rust`，合計 610 組、108 波。C++ 參照、Rust 模擬和比對平均每盤 10.26 μs。兩份合計可核對 23 盤、138 個相位，其中 7 盤保留完整路徑，獨立重播 197 步，預測盤與放手觀察盤的珠色差異只在轉轉格。
- 第二份紀錄的 17 盤求路合計 6,927 ms，其中攻擊補搜 5,069.817 ms（73.19%）。G21 求路 59 ms，持珠執行 4,400 ms，第 4 至第 5 步撈心相隔 2,869 ms。
- 第一份紀錄的 G7、G8、G11 共 454,592 個攻擊補搜候選，改善 0 次。第二份紀錄的 G47 有 244,954 個候選、3 輪補搜、1 次改善，耗時 528.327 ms。沿用現行提前停止條件，連續兩個方向沒有改善後，仍要核對回血需求和剩餘優先目標。[提前停止條件](../src/PHOrbSolver.cpp) · [補搜方向](../src/PHOrbAttackAlternatives.inc)

### 本批源碼

- 新增 C ABI v3，保留 v1、v2 的回傳格式。Rust 每相位的統計擴充至 24 位元組，包含首消及全波 Combo、連消波數、首消四連組數與顏色遮罩、各基本色的最大消除組、心珠數、心珠組數、橫直心四消與回復係數分子。Combo 計入十種珠，連消只模擬盤內既有珠。[Rust](../src/orb-rust/src/lib.rs) · [介面](../src/PHOrbRustSimulation.h) · [統計欄位](../src/PHOrbPhaseDiagnostics.h)
- `rustSimulation.abiVersion=3`。逐波盤面、分組和全部統計都與 C++ 相符後，轉轉盤的 `colorPhases.phases` 才採用 Rust 結果，並逐相位列出 `cascadeWaves`。活動限首消時 `combos` 只計首波，單項首消目標則按該目標計分。差異、跳過或相位維度不合時整盤回退至 C++。求路、隊長條件、回血估值、危險珠及放手判定由 C++ 負責。[核對](../src/PHOrbRustSimulation.inc) · [相位診斷](../src/PHOrbDiagnosticPresentation.inc)
- `stageTiming` 的攻擊補搜耗時配上同代所有嘗試的 `attackAlternativePasses`、`attackAlternativeCandidates`、`attackAlternativeImprovements`。統計不完整時三項填 `null`。轉轉摘要隨同保留，搜尋頂層計數仍對應選中的嘗試。[Session](../src/PHOrbSession.mm) · [統計案例](../tests/orb_search_attempt_session_tests.inc)
- 新增 G7、G8、G11、G21、G45～G47 的起盤和路徑。G11 相位 4 首消 8 Combo，其餘首消 7 再連消 1。G21 是 5×4 固定起點第 5 步撈心，G45 相位 1 有兩組心四消，G46 相位 3 多一條木直行。另有回復係數分子超過 255、第 100 個相位差異觸發整盤回退，以及 G11 盤面在普通與 8P 首消限定下的預覽案例。[重播及對照](../tests/orb_rust_simulation_tests.cpp) · [Session 預覽](../tests/orb_color_phase_session_tests.inc)

### 53171f0 編譯測試與交付

- 使用者於 2026-12-30 要求「編譯測試」。手動工作流採用 `solver_only=false`、`rust_shadow=true`、`ui_tests=full`。CI #353 第 1 次在 `macos-26` 通過原生、Profiles、Session、求路、C++ ASan／UBSan、iPhoneOS arm64 編譯、嚴格簽章和瀏覽器測試。iOS 26.5 的 iPhone 15 模擬器通過 Scene 及舊版視窗的首次啟動與重啟，共四輪。模擬器介面使用標準 C++ 求路器，macOS Session 及交付的 dylib 啟用 Rust。[CI #353](https://github.com/hugotang/padcheaper/actions/runs/52722114142) · [版本說明](release-0.5.111.md)
- Windows 通過 rustfmt、Clippy、主機與 `aarch64-apple-ios` Rust 靜態庫編譯、1,679 項目標檢查、831 個符號、五份生成標頭、12 套 Python／JavaScript 測試及可攜 C／C++ 測試。Windows 與 macOS 各通過 37 組輸入、259 個相位，涵蓋 10 條實機路徑、回復係數分子 476、零消除、v2 直行相容及第 100 個相位差異回退。Windows 額外抽測 15,000 盤、187,295 個相位，其中 5,951 盤帶獨立相位，Rust 與 C++ 及獨立驗算全部相符。[獨立驗算](../tests/orb_color_oracle.h)
- Windows 將三份實機紀錄的 10 盤放手預測盤傳入 v3，逐相位與 0.5.109-rust、0.5.110-rust 留下的 12 個診斷欄位離線比對，60 個相位共 720 項全部相符。G11 合計 48 組、11 波，G21 合計 25 組、6 波。測試結果收在交付包 `verification/windows-recorded-v3.json`。
- Windows 以 `daac858` 為基準，兩版各暖機一次再交替求路五輪，27 組歷史盤面各達標 115／135 次，`qualityLossRounds` 為空。舊 4P 8C 盤仍為首消 5、共 7 Combo，另有四轉轉加荊棘的原盤、換色及旋轉三組未達標。G19 兩版求路中位數為 580.015 和 581.367 ms，均為 27 步、首消 6 加 9 Combo。[歷史盤面比較](../research/orb_history_benchmark.py)
- Windows 與 macOS 的 Coral B4、B5 普通搜尋每層各通過 24 條路徑、144 個相位。macOS B5 原盤三次 800 ms 測項用時 527、667、536 ms。B4 額外的條件式取色診斷仍為單取 0／48、連撈 0／24。B15 補搜兩平台皆達標 6／6、44 步。[首波驗算](../tools/verify_coral_first_waves.py)
- 交付至 `E:/ipa/PADCheaper-0.5.111-rust`，核對 704 個檔案雜湊、705 個 ZIP 項目與 1,620 個相對連結。ZIP SHA-256 為 `a1f1af4ed445ee3a685e5114ef2382b03e2edbfe5af390efdc07d08fc2121d7c`。新版本真機待驗 v3 各相位統計及回退、比對耗時、連撈獨立相位、放手與多人同步。[驗證收據](../research/verification-0.5.111.json)

## 2026-12-30　0.5.110-rust 逐相位消色及獨立直行診斷（exp/rust-ios，已交付）

### 0.5.109-rust 單人真機紀錄

- `Pasted text.txt`（SHA-256 開頭 `30a98dae567c`，7854／1，第 84–92、333–334、803、808–812 行）記錄 G7～G10 四次達標並確認放手，依序 21、41、26、25 步，輸入錯誤 0。G4 為手動取消。G10 的 `searchTrace` 與 `lastSpinnerSuccess.capturedSearch` 相同，去重後有一筆 Rust 對照。六相位全部 `match`，每相位一波六組，合計 36 組。
- G7 只有摘要。依 G8～G10 留下的起盤與路徑獨立重播，預測盤和三次觀察盤的差異都只在轉轉格，依序對應相位 4、2、3。逐盤六相位都消木、光、心，光獨立直行依序 1、1、2 組。四次求路合計 2,100 ms，其中攻擊方向補搜 1,660.058 ms。G10 求路 618 ms，持珠執行 1,833 ms，該版缺少獨立的對照計時。
- 第 1046–1054、1059–1060 行顯示，Auto 第 5 回合（觀察回合 8）觸發必要規則 3 解覺醒無效。第 4 格本體 `67884` 在第 2 回合由規則 4 解不可消色，至此只有 3／4 充能。第 142、147 行確認「必要技能冷卻時嘗試耐久」關閉，本回合規則 1、9 已確認施放，最終因規則 3 未完成而停止，`requiredSkillStop.deferred=false`。[冷卻耐久條件](../src/PHOrbRequiredCooldownSession.inc) · [停止判定](../src/PHOrbAutomationSession.inc)

### Rust 摘要與 C++ 核對

- 使用者於 2026-12-29 要求「編譯測試」。本批手動工作流採用 `solver_only=false`、`rust_shadow=true`、`ui_tests=full`。[版本說明](release-0.5.110.md)
- 開啟 `PH_ORB_RUST_SHADOW` 時，Rust 在分組消除時統計首波、所有波次的六色遮罩與首波各色獨立直行數。C ABI v2 每相位一次傳回盤面與 8 bytes 摘要，保留 v1 介面。C++ 每盤建立一次獨立直行目標，沿用逐波核對同步檢查三項統計。全部共享及獨立相位通過後，`colorPhases` 才採用 Rust 摘要。差異、跳過或相位維度不符時，整盤使用原有 C++ 診斷。目標、首消限定、隊長條件、危險珠、求路與放手由 C++ 判定。[Rust](../src/orb-rust/src/lib.rs) · [對照](../src/PHOrbRustSimulation.inc) · [相位摘要](../src/PHOrbPhaseDiagnostics.h) · [逐相位診斷](../src/PHOrbDiagnosticPresentation.inc)
- `searchTrace.rustSimulation` 新增 `generation`、`comparisonMicros`、`summarySource` 和 `usedPhases`。微秒數涵蓋搜尋結束後的 C++ 參照、Rust 模擬及比對，跳過填 `null`。來源為 `rust`、`cpp` 或無適用統計時的 `null`，`usedPhases` 只計實際採用的 Rust 相位。同代報告保留在最近三筆 `executionHistory[].search.rustSimulation` 及十六筆 `spinnerHistory[].rustSimulation`，依 `generation` 去重。求路中斷且沒有本代報告時，摘要填 `null`。[背景工作](../src/PHOrbSession.mm) · [診斷歷史](../src/PHOrbSessionDiagnostics.inc)
- 已核對 G8～G10 案例常數與附件。Windows（Rust 1.101.0）和 macOS（Rust 1.100.1）各通過 29 組輸入、216 個相位的比對與獨立驗算。另對 10×10 組合的最後一個相位注入差異，確認前 99 個相位即使相符也不會交出部分摘要。Session 測試涵蓋首消心珠、不可消回復、六相位預覽、連撈、形狀盤及取消後的歷史保留。[盤面與路徑案例](../tests/orb_rust_simulation_tests.cpp) · [歷史](../tests/orb_color_phase_session_tests.inc) · [連撈](../tests/orb_multi_fishing_session_tests.inc) · [首消與回復](../tests/orb_required_cooldown_session_tests.inc) · [普通形狀盤](../tests/orb_cascade_session_tests.inc)

### 模擬器相容性修正與重驗

- `0b49b8d` 在 Windows 通過 29 組輸入的 216 個相位，額外抽測 15,000 盤、187,295 個相位。CI #340、#341、#343、#344 在等候 GitHub 的 macOS 主機時結束。CI #342 的 Intel Mac 通過 Rust、Session 和 sanitizer，Coral B5 普通搜尋達標 21／24。0.5.50 原盤的三次 800 ms 求路均停在第 12～15 輪引導，六個相位都缺水四消。2,000 ms 的三次在第 17 輪達標，實耗 1,183～1,334 ms。[CI #342](https://github.com/hugotang/padcheaper/actions/runs/52530324128) · [原盤與預算](../research/coral_b5_six_fours_probe.cpp)
- 同一提交的 CI #345 在 Xcode 27 通過原生、Session、ASan／UBSan、Coral B4 和 B5 各 24 條路徑、arm64 編譯、嚴格簽章及瀏覽器。上述 B5 原盤的三次 800 ms 測試用時 497～571 ms。GUI 測試分開選了 iOS 27.1 和 iPhone 15，建立裝置時收到 `SimError 403 Incompatible device`。`daac858` 改從同一份 `simctl` 清單選取相容的系統和機型，優先使用支援標準 iPhone 的系統。三組選擇案例均通過，Xcode 27 的實際啟動待驗。[CI #345](https://github.com/hugotang/padcheaper/actions/runs/52548971079) · [機型選擇](../tools/select_gui_simulator.py) · [相容性案例](../tests/gui_simulator_tests.py)
- 修正後的 CI #346～#348、#350、#351 在排隊期間結束。CI #349 的 Intel Mac 通過 Rust、Session 和 sanitizer，B5 達標 21／24。與 #342 比對，六次 800 ms 未達標的路徑均相同。#349 的 2,000 ms 測項三次都達標，實耗 981～1,054 ms。B5 使用標準 C++ 求路器。兩次失敗的逐盤資料及先前排隊紀錄收在 `earlierRuns`。[CI #349](https://github.com/hugotang/padcheaper/actions/runs/52566982088) · [驗收入口](../test.sh) · [驗證收據](../research/verification-0.5.110.json)

### daac858 編譯測試與交付

- Windows 重新通過 rustfmt、Clippy、Windows 與 `aarch64-apple-ios` Rust 靜態庫編譯、1,679 項目標檢查、831 個符號、五份生成標頭、12 套 Python／JavaScript 測試及可攜 C/C++ 測試。以固定種子 109 抽測 5×4、6×5、7×6 各 5,000 盤，其中 5,951 盤有獨立取色相位，合計 187,295 個相位均相符。[獨立驗算](../tests/orb_color_oracle.h)
- Windows 比較前版 `2c79ef8` 與本版 `daac858`，各暖機一輪再交替跑五輪。兩版皆有 23 組全過，合計各 115／135 次達標，`qualityLossRounds` 為空。舊 4P 8C 盤仍為 7 Combo，四轉轉加荊棘的原盤、換色及旋轉仍為四色加心。計時只涵蓋 C++ 求路，另在手機看 `comparisonMicros`。[逐盤比較](../research/orb_history_benchmark.py)
- CI #352 第 1 次執行在 `macos-26` 通過原生、Profiles、Session、求路、C++ ASan／UBSan、iPhoneOS arm64 編譯、嚴格簽章及瀏覽器。Windows 與 macOS 的 Coral B4 和 B5 普通搜尋每層各驗算 24 條路徑、144 個相位。macOS 的 B5 原盤在 800 ms 測項用時 497、499、448 ms。B4 額外的條件式取色診斷仍為單取 0／48、連撈 0／24。[CI #352](https://github.com/hugotang/padcheaper/actions/runs/52579588397) · [首波驗算](../tools/verify_coral_first_waves.py)
- iOS 26.5 的 iPhone 15 模擬器使用標準 C++ 求路器。overlay、legacy 首次啟動及重啟四份報告均為 `done`、零失敗。逐張核對七張模擬器畫面，預覽停在第 3／6 步，4P 入口與執行中三個開關、等待 HOLD 和停止按鈕符合狀態。橫向收合的紅色「錯誤」對應測試程式 UUID 與遊戲不符。320 px 瀏覽器重播頁可見三筆紀錄、第 2／2 步及放手確認。[GUI 驗證](../gui-test.sh) · [重播頁](../tests/solver_replay_ui_tests.js)
- 交付 `E:/ipa/PADCheaper-0.5.110-rust`。dylib 共 15,016,352 bytes，SHA-256 `f8bed7ab525eff9efeb719cad8a5c74acfa3ac81b0af567c44001d3cf568c3ef`。已核對 Rust v2 函數與診斷標記，回讀 701 份檔案雜湊、702 個 ZIP 項目和 1,605 個本機連結，另重驗 0.5.109 交付。真機待驗每代採用相位數、額外耗時、實際放手、幀間隔、熱狀態及多人同步。[真機步驟](release-0.5.110.md) · [驗證收據](../research/verification-0.5.110.json)

## 2026-12-29　0.5.109-rust 消珠模擬對照（exp/rust-ios，已交付）

- 實驗分支從 `fa1517d` 開出。Session 在背景核對候選路徑重播後，將預測放手盤交給 Rust 及現有 C++ 評估器，逐相位比對初始珠色、每波消除組的格位及落珠後盤面。C++ 負責求路、目標、危險珠、路徑選擇和放手判定。對照發生在搜尋計時結束後。[Session](../src/PHOrbSession.mm) · [比對程式](../src/PHOrbRustSimulation.inc)
- Rust 靜態庫按 5×4、6×5、7×6 盤面處理十種珠、最少連消、最小連通組、不可消色及現有珠的連鎖。每相位透過 C ABI 傳一次固定大小的值。未鎖轉轉按自訂色表同步推進，連撈取色格獨立枚舉。首組消除會改變不可消色的回復策略列為 `skipped`，原因為 `unmatchable-recovery`。重播核對未通過時記為 `unverified-replay`。[Rust 模擬器](../src/orb-rust/src/lib.rs) · [介面](../src/PHOrbRustSimulation.h)
- 診斷 `searchTrace.rustSimulation` 的 `matchedPhases`、`waves`、`groups` 累計完整相符的相位、消除波數及組數。遇到 `mismatch` 時由 `reason`、`sharedPhase`、`independentPhase`、`wave` 定位第一處差異，索引由 0 起，未適用填 −1。這些資料描述預測盤，真機放手結果另見 `releaseEvaluation`。
- 使用者於 2026-12-29 要求「編譯測試」。實驗預設關閉，本次手動工作流選 `solver_only=false`、`rust_shadow=true` 及 `ui_tests=full`。macOS 本機需 Rust 1.77 以上及 `aarch64-apple-ios` 目標，入口為 `PH_ORB_RUST_SHADOW=1 bash ios/test.sh` 和 `PH_ORB_RUST_SHADOW=1 bash ios/build.sh`。[版本說明](release-0.5.109.md)
- Windows（Rust 1.101.0、MinGW 15.2.0）與 macOS（Rust 1.100.1）各通過 23 組輸入、95 個相位的對照，含四轉轉荊棘、Coral B15、7843 G10／G12、G19 原盤及 27 步重播，另驗證異常輸入與差異定位。macOS 的 Session 測試核對未達標預覽的六相位，以及連撈紀錄的兩個與四個相位。[逐盤案例](../tests/orb_rust_simulation_tests.cpp) · [六相位預覽](../tests/orb_color_phase_session_tests.inc) · [連撈紀錄](../tests/orb_multi_fishing_session_tests.inc)
- Windows 通過 rustfmt、Clippy、iPhoneOS arm64 Rust 靜態庫交叉編譯、五份生成標頭、可攜套件及 Python／JavaScript 測試。另以固定種子 109 生成三種尺寸各 5,000 盤，含 5,951 盤獨立取色，187,295 個相位通過 Rust／C++ 比對及獨立消除驗算。交付包的 `verification/` 目錄保留額外抽測程式 `windows-rust-sample.cpp` 與輸出 `windows-rust-sample.log`。[獨立驗算](../tests/orb_color_oracle.h) · [驗證收據](../research/verification-0.5.109.json)

### 參考 AutoDora-NEXT 的求路引導與逐盤 A/B

- 普通多色及形狀補搜、回看先前淘汰的候選時，條件進度相同才用游標到缺格或可用同色珠的距離分勝負。已拿著可用的珠時，只量到缺格。先按斜移、膠帶、轉轉及起手荊棘算出各格可達的位置。接觸其他荊棘後停用這項引導。盤面快取保存缺格與供珠，每次交換後重算游標距離，包括同色交換。多相位只採用共同的修補位置。[求路器](../src/PHOrbSolver.cpp) · [候選選取](../src/PHOrbBeamSelection.inc)
- 單一總 Combo 目標的最後一輪補搜，在現有珠子落定後，用已消組數加剩餘各色可分組數排序，最多計到要求的 Combo。分組門檻取最少連消與最小消除組大小的較大者，排除不可消色、毒、猛毒及炸彈的剩餘供應。容量相同先比實際 Combo，再看相鄰珠對，三消規則下也評估湊齊第三顆的距離。各轉轉相位分別計算再取最低值。放手依原目標與安全評估，首消限定目標沿用首消計分。[引導、快取及單／多執行緒案例](../tests/orb_recovery_guidance_tests.inc)
- 手動 A/B 涵蓋 27 組原盤與預算。兩版各自採用配套的標頭、模型與求路器，共用盤面、隊伍及獨立消珠核對。每版暖機一輪後交替量五輪，記錄路徑、逐目標命中、重播與相位、首消與總 Combo、攻擊基準、心珠回復指標及步數。任一版漏盤、重播核對失敗或輸入不同均列為比較不完整。即使兩版都達標或都失敗，`qualityLossRounds` 也列出個別指標退步的輪次。[共用原盤](../tests/orb_history_fixtures.h) · [獨立核對](../tests/orb_color_oracle.h) · [量測](../research/orb_history_probe.cpp)
- 求路耗時列中位數、P95、逐輪差值，另記首次達標與最後改善時間。舊版缺少的時間及連撈的最後改善時間記為 `null`。連撈的取色等待和總預留以幀數統計。在 MSYS2 可用 `BASELINE=5496a97 ORB_HISTORY_REPORT=build/orb-history-ab.json bash ios/tools/windows-tests.sh` 產生新報告。[逐盤比較](../research/orb_history_benchmark.py) · [比較案例](../tests/orb_history_benchmark_tests.py) · [手動入口](../tools/windows-tests.sh)
- 首次 Windows 與 CI #337 在兩個指定補搜輪次的斷言失敗。以 0.5.108 和 `12d1505` 重播，種子 82 的光 T 加心四由第 3 輪 23 步提前到第 2 輪 22 步。第一張 6×5 光九宮格由第 5 輪 27 步 4 Combo 變成第 2 輪 46 步 5 Combo。保留原盤與獨立消除驗算，新增種子 35 驗證兩次整盤搜尋落空後的有限回溯。Windows 和 CI #339 的種子 35 均在兩次回溯後解出，6×5 九宮格加心四及 7×6 九宮格均用一次專用補搜。[CI #337](https://github.com/hugotang/padcheaper/actions/runs/52492832297) · [有限回溯](../tests/orb_search_recovery_tests.inc) · [九宮格](../tests/orb_square_recovery_tests.inc)
- Windows 比較 0.5.108 的 `5496a97` 與本版 `2c79ef8`。兩版均有 23 組五輪全過，合計各 115／135 次達標。逐項檢查目標、Combo、攻擊、回復、危險珠和重播，`qualityLossRounds` 為空。時間只涵蓋 C++ 求路，Rust 對照及持珠等待另計。交付包 `verification/windows-history-ab.json` 保存每輪輸入與結果。[上版驗證收據](../research/verification-0.5.108.json)
- 四轉轉加荊棘原盤、換色、旋轉三盤使用 48 步、Beam 512、800 ms，在六相位取最低值仍為四色加心，荊棘接觸零次。原盤由 46 步增至 47 步。舊 4P 8C 盤用相同預算由 39 步縮至 28 步，首消由 4 增至 5，總計仍為 7 Combo。18 木和 16 火兩盤均達首消 8 Combo。
- G10／G12 雙取心分別用 8／12 步，保留 314 幀取色等待。G19 用兩條執行緒達 27 步、首消 6 加 9 Combo、心珠 6 顆，兩版五輪路徑一致。G10、G12、G19 的 Windows 求路中位數依序由 7.493、20.183、578.918 ms 變為 7.296、19.434、579.276 ms。B15 指定補搜由 948.238 增至 1,007.204 ms，兩版均以 44 步達 6/6。

### 編譯測試及交付

- 建置來源 `2c79ef8198b0b38af1cb45c325d49f416520f40b`。CI #338 因 GitHub macOS ARM64 主機容量不足在排隊期間結束。相同提交手動派送 CI #339，第一次執行在 `macos-26` 通過原生、Profiles、Session、求路、ASan／UBSan、iPhoneOS arm64、嚴格簽章、瀏覽器和四輪模擬器測試。[CI #338](https://github.com/hugotang/padcheaper/actions/runs/52494757943) · [CI #339](https://github.com/hugotang/padcheaper/actions/runs/52497545275) · [驗證收據](../research/verification-0.5.109.json)
- Windows 與 macOS 的 Coral B4、B5 普通搜尋各通過 24 條路徑、144 個相位。macOS 另跑 B4 條件式單取 0／48、連撈 0／24 達標。7829 光直在兩平台均為 19 步、首消至少 5 Combo。G19 的套件單次求路為 Windows 580 ms、macOS 587 ms。[驗收入口](../test.sh)
- 模擬器使用標準 C++ 求路器檢查介面。overlay 和 legacy 各首次啟動與重啟，四份報告均為 `done`、零失敗。逐張核對七張模擬器截圖和 320 px 瀏覽器重播頁。預覽停在第 3／6 步，4P 顯示配對、執行中三項開關、等待 HOLD 和停止按鈕。橫向收合時，測試程式的 UUID 不符，氣泡按預期顯示「錯誤」。重播頁顯示三筆紀錄與第 2／2 步放手盤面。[介面驗證](../tests/overlay_probe.m) · [重播頁驗證](../tests/solver_replay_ui_tests.js)
- 交付 `E:/ipa/PADCheaper-0.5.109-rust`。dylib 為 15,016,128 bytes，SHA-256 `16c59c0f08aa1b896642e0fcb97bdfd05e023c951c8f1a7d195252bc541c13bc`，已核對 Rust 函數與診斷標記。回讀 698 份檔案雜湊、699 個 ZIP 項目和 1,590 個本機連結，另重驗 0.5.108 交付。真機待驗 `rustSimulation` 相位、額外耗時、實際放手、幀間隔、發熱與多人同步。[真機步驟](release-0.5.109.md)

## 2026-12-27　0.5.108-orbs 單人 Auto 補搜時間與轉轉求路（已交付）

- 0.5.107 真機紀錄的 7843／2 首回合，G4 五色配方求路 5,550 ms，G5 隊長攻擊求路 800 ms，合計佔 14 次轉轉搜尋 8,817 ms 的 72%。G4 只留下摘要，缺少原盤和每次嘗試的時間。G19 的三個攻擊補搜方向共評估 81,693 個候選，改善次數為零。這批的實際耗時、發熱與路徑品質待量測。
- 一般單人 Auto 在同一盤沿用配方、隊長攻擊、可承傷進攻和減傷的既有降階條件。每階保留品質設定的基本時間（快速 120、均衡 350、深入 800 ms），超過基本時間的普通重試、單撈和連撈按實耗共用 2,000 ms。每次換階重新核對盤面、回合與隊長，只在求路結果回傳時仍屬當前任務才扣除額度。新盤重新計算額度。可取色且還有下一階時，為下一階預留基本時間與剩餘補搜額度中較小者的一半。深入模式的配方及隊長兩階合計最多規劃 3,600 ms，後續若再進入其他階，各自另有基本時間。這是搜尋分配值，實耗另計。[時間分配](../src/PHOrbSearchAttempt.h) · [Session](../src/PHOrbSession.mm)
- 普通重試先為通過珠量檢查的單撈色及可用連撈入口保留時間。單撈最多兩色，連撈各入口共用一輪額度。重試會從頭搜尋，因此只有上一輪受時間限制且新額度至少增加 25%（向上取整）才追加一輪。最後一項取色若餘額不足以支付一輪基本搜尋和一次延長重試，可一次用掉餘額，最多 2,000 ms。手動、多人、固定盤、活動、Stage 快速求路、必要技能等待、武裝與不可消回復各走原有專用流程。[時間邊界](../tests/orb_search_attempt_session_tests.inc) · [隊長降階](../tests/orb_team_turn_session_tests.inc) · [單人與三人取色](../tests/orb_three_fishing_session_tests.inc)
- 轉轉攻擊補搜按完整珠色布局重用原目標評分，單次求解在主搜尋和各 worker 合計最多另用 2,048 筆。各導引目標獨立評分，荊棘接觸、持珠與放手條件逐條核對。一般單人 Auto 已有安全達標路徑，連續兩個有評估候選的額外攻擊方向都沒改善，才可提早收尾。仍有 Combo 門檻、達人、長連、回血缺口、荊棘接觸或消毒時繼續比較。連撈改為穩定排序索引，同次求解重用候選、分組與去重暫存。[評分與計時](../src/PHOrbSolver.cpp) · [連撈](../src/PHOrbAssistFishing.inc) · [方向與快取案例](../tests/orb_attack_alternatives_tests.inc) · [選取順序](../tests/orb_score_policy_tests.inc)
- `slowestSpinnerFailure` 保存本場單人求路時間最長且有正毫秒數的轉轉失敗原盤、候選及現有相位證據。停止、離場和後續短失敗都會保留，綁定另一場單人戰鬥時重設。診斷匯出和離線重播均可讀取。[診斷](../src/PHOrbSessionDiagnostics.inc) · [保留案例](../tests/orb_color_phase_session_tests.inc) · [重播匯入](../tools/solver-replay/model.js)
- `stageTiming` 以單一搜尋代次為單位。普通、單撈、連撈、固定盤攻擊改善四段相加等於 `totalElapsedMS`。重試及達標後的攻擊方向時間已包含在各段內。各候選的 `firstSolutionMS` 和 `lastImprovementMS` 從該次嘗試起算，整代時間會加回前面嘗試的耗時，未達標記為 `null`。首次達標指求路器保留符合原目標與安全條件的路徑，執行仍須重播及核對原生證據。另記錄補搜餘額、降階預留、各輪分配、跳過重試原因及是否提早收尾。

### 編譯測試及交付

- 使用者於 2026-12-26 要求「編譯測試」。來源 `5496a971bbf534ffbccc91121a2ff512d58c3b91` 通過 Windows 可攜套件、五組 Python、五組 JavaScript 及五份生成標頭核對。CI #335 因主機容量不足而結束，未執行建置步驟。同源手動派送 CI #336 第一次執行，選用 `macos-26`、`solver_only=false`、`ui_tests=full`，原生、Session、Solver、ASan／UBSan、iPhoneOS arm64、嚴格簽章、瀏覽器與四輪模擬器測試均通過。[CI #335](https://github.com/hugotang/padcheaper/actions/runs/51978316986) · [CI #336](https://github.com/hugotang/padcheaper/actions/runs/51982894434) · [驗證收據](../research/verification-0.5.108.json)
- 7843／2 的 B4 G10、G12 兩個 5×4 原盤均以 8、12 步雙取心，六相位保留光直及心組。Himmel 雙轉轉的兩個入口均找到解。B5 G19 先重播真機 27 步，再按 48 步上限、Beam 512、兩條執行緒及 800 ms 重新求路。Windows／macOS 分別用 562／614 ms，首次達標為 24.415／49.165 ms，最後改善為 66.182／137.205 ms。兩平台均在兩個攻擊補搜方向未改善後提早結束，27 步、首消 6 加 9 Combo、心珠 6 顆及攻擊評分均通過驗算。[取色原盤](../tests/orb_multi_fishing_tests.inc) · [G19 原盤](../tests/orb_color_spinner_solver_tests.inc)
- 另以同一台 Windows、MinGW 15.2.0 和 `-O2` 分別編譯 0.5.107 的 `f20d34b` 及 0.5.108 的 `5496a97`，每版各暖機一次後交替測五輪。G10、G12、G19 求路中位數依序由 8.779、23.418、800.413 ms 降至 6.700、18.597、578.298 ms。30 次正式求解的路徑及六相位結果與各自原盤一致。G19 舊版每次用盡預算，新版五次均提早結束。統計只涵蓋求路呼叫，取心預留的 314 幀另計。逐輪數據見收據的 `windows.boardComparison`。
- 兩平台的 Coral B4、B5 普通搜尋各通過 24 條路徑及 144 個相位，B15 均以 44 步達 6/6。兩張 4P 偏色盤均達首消 8 Combo。其餘診斷中，四轉轉加荊棘盤仍為四色加心，舊 4P 8 Combo 盤為 7 Combo，CI #336 的 Coral B4 條件式單取及多取仍未解出。[測試範圍](../test.sh)
- 逐張檢視七張模擬器截圖及 320 px 重播頁。overlay／legacy 的預覽均保留第 3／6 步，4P 顯示配對、執行中三項開關、等待 HOLD 及停止按鈕。橫向收合後只顯示氣泡，測試程式因 UUID 不符顯示預期的「錯誤」。重播頁顯示三筆紀錄及 2／2 步的放手盤面。[模擬器案例](../tests/overlay_probe.m) · [重播頁驗證](../tests/solver_replay_ui_tests.js)
- 交付 `E:/ipa/PADCheaper-0.5.108-orbs`，回讀 688 份檔案雜湊、689 個 ZIP 項目及 1,573 個本機連結，另重驗 0.5.107 交付。dylib 為 13,582,496 bytes，SHA-256 `9b49cd1b3c4badacbd783b729abbc1ce40b904fb74ad165cb2a5495ee1c6d3b3`。[版本說明](release-0.5.108.md)
- 真機待收新紀錄，逐回合比對配方到隊長各階實耗、最慢失敗盤、首次達標、最後改善、補搜候選與放手結果。對照 iPhone XS 的幀間隔與熱狀態，另看持珠取色等待時間。

## 2026-12-26　0.5.107-orbs 浮動面板、閒置讀盤與 iPhone XS 求路（已交付）

- 0.5.106 附件的 iPhone11,2 在自動求路時峰值 4 條執行緒，最大幀間隔為 93–169 ms。轉轉補搜總耗時約 1.9–2.7 秒。使用者反映改用兩條後較流暢，轉轉補搜時仍有發熱感。兩端熱狀態均為 0。這個機型的自動上限調為 2，手動選擇 4 仍有效。[版本說明](release-0.5.107.md) · [並行測試](../tests/orb_shape_guidance_tests.cpp)
- 停止時曾出現 `monitoring=true`、`readinessMonitoring=true`。常規讀盤現依進行中的請求、求路、預覽、放手和成功後的下一盤決定。另按需追蹤開場技能、回合計數、Stage 接續、八人技能回報及多人離場。介面與八人倒數分別控制每 0.25 秒的就緒檢查。關閉總開關或離開前景時跳過被動讀取。[Session](../src/PHOrbSession.mm) · [停止及讀取次數案例](../tests/orb_readiness_stop_session_tests.inc)
- 轉珠頁的 150 ms 定時刷新避開拖曳及減速，停止滾動後更新一次。主面板在轉珠頁開啟或自身滾動期間略過重複刷新。相同盤面和路徑會保留步數，關閉最後一個讀盤介面才結束介面觀察。[面板](../src/PHOrbController.m) · [模擬器案例](../tests/overlay_probe.m)
- 手動執行後轉珠頁會自動關閉。若快捷列也已收合，或在「轉一次」途中收起最後一個介面，便取消下一盤觀察的請求。現有手勢會完成放手確認，再開介面只恢復就緒檢查。新增兩種操作的放手、讀取次數與重開案例。
- CI #333 的手動斜轉案例在三種盤面、30／60 fps 各有三項失敗。確認上一回合結算後，未收合的手動讀盤也停止了觀察，導致換層、讀取失敗及新戰鬥沿用過時診斷。改從明確讀盤開始記錄觀察請求，保留介面收合時的取消。4P 本場由外層自行追蹤下一盤，補上放手後不重複讀取的檢查。[原始案例](../tests/orb_diagonal_session_tests.inc) · [4P 讀取次數](../tests/orb_smart_once_session_tests.inc) · [CI #333](https://github.com/hugotang/padcheaper/actions/runs/51900869556)

### 編譯測試及交付

- 使用者於 2026-12-25 要求「編譯測試」。修正後的 `f20d34b86b74897ceee254461e1321df7b5eaddf` 通過 Windows 可攜套件、五組 Python、五組 JavaScript 及五份生成標頭核對。手動派送 CI #334 第一次執行，選用 `macos-15`、`solver_only=false`、`ui_tests=full`。原生測試、ASan／UBSan、iPhoneOS arm64 建置、嚴格簽章、瀏覽器及四輪 Simulator 均通過。Session 已涵蓋 #333 的三種盤面 × 兩種幀率共 18 項失敗檢查，以及 4P 放手後 20 幀的讀取次數。[CI #334](https://github.com/hugotang/padcheaper/actions/runs/51916103118) · [驗證收據](../research/verification-0.5.107.json)
- 逐張核對 overlay／legacy 的預覽、4P 入口及執行中畫面。捲動結束時保留第 3／6 步，能辨識配對、三項開關、等待 HOLD 和停止按鈕。橫向收合後只顯示氣泡，模擬器測試程式因 UUID 不符顯示預期的「錯誤」。320 px 重播頁可見匯入的 3 筆紀錄及 2／2 步盤面。[模擬器案例](../tests/overlay_probe.m) · [重播頁驗證](../tests/solver_replay_ui_tests.js)
- 7829 B1 原盤在 Windows 和 macOS 均評估 38,507 個候選，分別以 47 和 97 ms 取得相同的 19 步路徑。另在 Windows 交替執行三組對照，把 iPhone XS 自動規則算出的 2 條執行緒傳入求路器，耗時 63–65 ms，手動 4 條為 42–45 ms。六條路徑相同，36 次相位重播均達首消 5 Combo、兩組光、獨立光直行及心四。[原盤案例](../tests/orb_pure_column_tests.inc)
- 兩平台 Coral B4、B5 普通求路各通過 24 條路徑、144 個相位，B15 均以 44 步達 6/6。兩張 4P 偏色盤均達首消 8 Combo。另有診斷盤未達完整目標，四轉轉加荊棘盤為四色加心，舊 4P 8 Combo 盤為 7 Combo，CI #334 的 Coral B4 條件式單取及多取均未解出。[測試範圍](../test.sh)
- 交付 `E:/ipa/PADCheaper-0.5.107-orbs`，已回讀 685 份檔案雜湊、686 個 ZIP 項目及 1,562 個本機連結，並重驗 0.5.106。dylib 為 13,567,568 bytes，SHA-256 `282397717d10c089133fdc8aa85c7faf2a9d8d2c2adc6431cf01b6203de7529d`。真機待比較關卡外閒置、滾動、轉轉補搜幀間隔及發熱，另待確認多人同步。[真機驗收](device-testing.md)

## 2026-12-25　0.5.106-orbs 鳴人 × 卡卡西的當回合隊長條件及轉轉求路（已交付）

- 日服 23.7.0（108626）單人 7829 B1 的 0.5.105-orbs 真機附件 `Pasted text.txt`（SHA-256 `4b0f4d54f14ef913a6f32e6f1a8df6d80afcb2d127a65d646f6f5d5fb4cb5e27`）第 84–91、301–363、438–446 行記錄五次 `planning-blocked`。第 22、25、28、31 代是第 1 回合的 7×6 單次，僅保留摘要。第 34 代是第 4 回合的 6×5 連續模式，三份失敗紀錄指向同一代。當時 `goalMode=leaders`，內嵌索引缺 #14501 和 #14510，當回合雙隊長只解析出部分條件。最後一次 `solverStarted=false`，候選、求路時間和輸入幀均為零。
- 第 693 行的第 4 回合已確認鳴人 67845、卡卡西 67876、雛田 67894，原生用技次數從 0 到 3。第 694 行保留的是第 1 回合遇傷害吸收時，第 5 格自來也 67859 只有 3／5 充能的停機紀錄。策略 ID 為 `naruto-kakashi-gw596944-full-r1`。儲存庫提供的指定形狀為兩條獨立光直行、一條獨立木直行、心四及總 6 Combo。[策略原檔](../templates/naruto-gamewith-596944/team-plan.json)
- 依範本鎖定的日服資料 `0c513af1` 核對隊長技 67851、67881 與各自的子技能。有效覺醒 152 配合一條獨立光直行可同時滿足兩邊攻擊。鳴人的盾需要光心同消，卡卡西的盾需要總 6 Combo。普通單人解析 type 164 的必要色組和 type 270 的用技次數，將只影響回復的兩組光與本回合兩次用技分開記錄。條件式倍率的實際回血量待真機確認。[資料來源與雜湊](../templates/naruto-gamewith-596944/strategy.reference.json) · [當回合解析](../src/PHOrbAssistLeader.inc)
- 普通單人遇到索引缺卡時，核對同一回合的 1、6 格、原生卡號、兩棵技能樹與有效覺醒。嚴格預覽和轉一次要求完整條件。智慧單次及 Auto 在受傷時依有效覺醒加入心四，按所有轉轉相位的保證珠量嘗試第二組光。轉回攻守最低條件或獨立減傷條件時重算總 Combo，只有本盤確認的加減算才可抵扣或提高首消要求。搜尋診斷加入 `leaderSource`、`leaderSkillIDs` 及 `leaderRecovery`，保留原始隊長條件。重搜、按下、交換與放手前會重驗當回合來源。[隊長規劃](../src/PHOrbPlanning.m) · [攻守目標](../src/PHOrbTurnPlanning.inc) · [Session](../src/PHOrbSession.mm)
- 求路評分會比較保留下來的兩條獨立直行候選能否共存，檢查同色相鄰和共同供珠量。單顆轉轉搭配多項單組直線目標時，補搜會檢查各相位可連入直行或四連的已消旁枝。是否達標仍按實際消除群組逐相位判定。[求路器](../src/PHOrbSolver.cpp) · [直行評分案例](../tests/orb_shape_guidance_tests.cpp) · [轉轉評分案例](../tests/orb_color_spinner_guidance_tests.inc)
- 已寫入第 34 代原盤及強化狀態，12 光、9 木、8 心，零起算格 7 為六色轉轉，當時顯示暗。測試分別要求重播手排的 17 步候選，以及在可斜轉、48 步、beam 512、800 ms 下自行求路並核對六相位。測試中的光直行加算 +4／+3 為模擬的已確認來源，手機當時停在加算核對之前。[原盤案例](../tests/orb_pure_column_tests.inc) · [原生資料案例](../tests/orb_assist_recovery_turn_native_tests.inc) · [規劃案例](../tests/orb_team_turn_planning_tests.inc) · [流程案例](../tests/orb_team_turn_session_tests.inc)

### 編譯測試及交付

- 使用者於 2026-12-25 要求「編譯測試」。手動派送 `solver_only=false`、`ui_tests=full`，來源 `1de2c25bfcff56b50855cc976d023ed1da2d7737` 在 macOS 15 Apple Silicon 通過完整測試，包含隊長讀取、規劃、Session、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章。瀏覽器及四輪 Simulator 報告通過。已核對 320 px 求路重播畫面及 overlay／legacy 的入口與執行中四張截圖，配對、三項設定、等待 HOLD 與停止按鈕均可辨識。[CI #331](https://github.com/hugotang/padcheaper/actions/runs/51768350282) · [驗證收據](../research/verification-0.5.106.json)
- 原盤手排 17 步六相位均為首消 3 Combo。求路器獨立搜尋 38,507 個候選，Windows 40 ms、macOS 70 ms 取得同一條 19 步路徑。六相位均為首消 5 Combo、兩組光、最右獨立光直行及心四。Windows 再以嚴格、智慧及手動模板三組目標搭配首消門檻 1 和 6，逐相位驗算 36 次。直接給定相同目標時，0.5.105 與 0.5.106 的六條路徑一致。手動模板在首消門檻 6 時以 31 步、72 ms 排出雙光直、木直及心四。這次真機阻塞發生在組裝目標時。
- `8bc61be` 因 macOS 主機容量不足在分配前結束首次建置。Intel 重試完成原盤重播，並行搜尋的中途取消測試失敗。舊判定合併取消狀態、路徑及包含排程的總時間，無法區分原因。改用相同 7×6 盤及四執行緒，讓工作執行緒在展開候選時發出取消，逐項核對請求、回傳狀態、清空路徑及從取消起 500 ms 內返回。Windows 連續 32 次通過，最慢 0.214 ms。CI #331 一般及 ASan／UBSan 兩次分別為 0.035 和 0.176 ms。[CI #328](https://github.com/hugotang/padcheaper/actions/runs/51761441186) · [CI #329](https://github.com/hugotang/padcheaper/actions/runs/51763489956) · [取消測試](../tests/orb_shape_guidance_tests.cpp)
- 同一交付來源在 Intel 的四個 4P 限時案例未達標。Albert 第 13 盤完整條件的路徑重播為火八連、首消 3 Combo、缺心組。0.5.100 run 2 第 6／13 盤只保留未達標狀態，第 12 盤有木八連但缺心四。兩版於 Windows 按 306／396 ms、1／2／4 執行緒交替重跑，含攻擊備案共 90 條路徑均通過獨立驗算。CI #331 的完整條件盤及 run 2 三盤均達首消 5 Combo，第 12／13 盤均有心四。主機限時結果有波動。[CI #330](https://github.com/hugotang/padcheaper/actions/runs/51766630836) · [4P 原盤](../tests/orb_four_heart_solver_tests.inc)
- Windows 可攜回歸、上版基準、五組 Python 和五組 JavaScript 測試通過。兩平台 Coral B4、B5 普通求路各 24 條路徑、144 個相位通過，B15 達 6/6、44 步。另有診斷盤仍未完全達標，四轉轉加荊棘盤為四色加心，舊 4P 8 Combo 盤為 7 Combo，CI #331 的 Coral B4 條件式單取 48 次及多取 24 次均未解出。[測試範圍](../test.sh)
- 新交付 `E:\ipa\PADCheaper-0.5.106-orbs` 已回讀 686 份檔案雜湊、687 個 ZIP 項目和 1,554 個本機連結。dylib 為 13,566,032 bytes，SHA-256 `911c23b9dad328c2d339f4744779d3e24885be2dc5f8c73c63c1e6667ce4cead`。已重驗 0.5.104 交付。真機待核對 `leaderSource=current-team`、`leaderSkillIDs=[67851,67881]`、加減 Combo、放手與實際減傷／回血。[版本說明](release-0.5.106.md)

## 2026-12-25　0.5.105-orbs 鳴人 × 卡卡西推薦隊

- 依 [GameWith 596944 推薦隊](https://xn--0ck4aw2h.gamewith.jp/article/show/596944#basic) 新增日服 23.7.0（108626）單人[完整策略](../templates/naruto-gamewith-596944/team-plan.json)、[手動八步後策略](../templates/naruto-gamewith-596944/post-opening.json)及兩套編隊與分享連結。珊瑚挑戰版採獨立徽章與潛覺，按文章手動處理 B1 兩盤 1 Combo、B6 耐久與亂入。目錄已列入下次打包清單。[匯入與操作](../templates/naruto-gamewith-596944/README.md)
- 推薦隊以 20 SB 依序使用第 5、4、1、6、3、5、1、2 格，第六步確認卷軸消耗。首盤接卡卡西、雛田，第二盤起雙鳴人同組交替。小櫻解除覺醒無效及基本色不可消，自來也與卡卡西依就緒循環並處理傷吸、傷害無效，雛田按 HP ≤ 50% 供珠。攻擊目標為兩組獨立光直行、一組獨立木直行、心四連及總計 6 Combo。自來也正常第三盤才可解傷吸。
- 已完成 JSON、攻略欄位、分享內容、20 SB 八步充能與 12 盤無延遲輪替的[靜態核對](../templates/naruto-gamewith-596944/validation.json)。兩種匯入、一次性卷軸及前三盤技能次序的 [Session 回歸案例](../tests/orb_plan_session_tests.inc) 隨 b2cd68e 通過 [CI #327](https://github.com/hugotang/padcheaper/actions/runs/51739297371)。7829 B1 真機記錄見上方 0.5.106 分析。

## 2026-12-25　0.5.105-orbs 整直行、縱列覺醒及同色珠量預檢

- 日服 PAD 23.7.0 的形狀分類器 `0x100602580`、直線標記 `0x1006036D0` 和消除主流程 `0x1006071FC` 顯示，原生直行旗標 `+601619` 要求實際消除群組滿足 `minX == maxX && count >= height`。整橫排旗標 `+601618` 可包含已消除的同色旁枝。四連、L、T、十字和 3×3 按實際消除群組判定，未消除的同色鄰珠可保留。[原生規則紀錄](solver-native-rules-2026-11-07.md)
- 舊配方的普通 `column` 仍允許旁枝。`pure_column` 和 `bonusFirstWave` 下的直行採用獨立整列，範本篩選、外緣評分、放手與重播共用判定。單獨限制首消 Combo 數時仍接受普通直行。最短直線超過盤寬時提前排除橫排與普通直行，超過盤高時排除獨立整直行。允許盤內掉落的普通單人盤按各波次的實際消除群組計算形狀。[求路器](../src/PHOrbSolver.cpp) · [條件說明](orb-goals.md)
- 隊長目錄內覺醒 149～153 改用 `pure_column`，共 22 個技能、23 條條件，包含羅半 #14242 的木直行及 #14381 的火、木直行。當回合合併按顏色與組數檢查涵蓋關係，保留兩組普通直行與一組獨立直行的不同要求。混合直行達六項上限時，可把單一攻擊色各一組三連合併為指定顏色全部消除，保留心珠獨立條件與原配方。計算加算 Combo 時，全部指定色各能證明一組三連。[目錄生成器](../tools/update_leader_catalog.py) · [回合規劃](../src/PHOrbAssistPlanning.inc) · [加算判定](../src/PHOrbComboBonusModel.inc)
- 同色珠量和 Combo 上限會計入形狀、精確顆數與至少連消可否共用。在 6×5，獨立直行加六連至少需 11 顆，同色 12 顆最多提供兩組。在 5×4，直向四連可共用整直行。整橫排與獨立直行必定交叉，盤內既有珠無法靠後續掉落補回，求路、撈珠、輸出補搜及 4P 轉色評估會提前排除。武裝回復先套用最終首消要求，共用多色 L 須逐一核對所有轉轉相位，每相位可由不同的合資格顏色供珠。[珠量下界](../src/PHOrbModel.c) · [Combo 上限](../src/PHOrbInventory.h) · [4P 評估](../src/PHOrbFourRecovery.h)
- 已寫入回歸案例，涵蓋三種盤面和六種基本珠色、未消與已消旁枝、一手修復重播、掉落後成形、隊長條件與六項合併、回復 L、4P、撈珠及停止原因。[規則矩陣](../tests/orb_native_rule_matrix_tests.inc) · [珠量](../tests/orb_inventory_solver_tests.inc) · [規劃](../tests/orb_team_turn_planning_tests.inc) · [回復](../tests/orb_assist_planning_tests.inc)
- 本批與推薦隊合併建置。macOS 測試、iPhoneOS arm64 編譯及簽章、瀏覽器與 Simulator UI 通過。真機直行效果待驗證。[CI #327](https://github.com/hugotang/padcheaper/actions/runs/51739297371)

## 2026-12-24　0.5.104-orbs 編譯測試完成並交付

- 使用者於 2026-12-23 要求「編譯測試」，並於 2026-12-24 要求修復 CI 錯誤、推送並交付。本批採 C++17，交付來源 `dced6f2183499736a1285f41bbd29ebc97059ade`，目標為日服 PAD 23.7.0（108626）。手動完整 CI 採 `solver_only=false`、`ui_tests=full`。[版本說明](release-0.5.104.md)
- Windows 可攜回歸（含 `BASELINE=HEAD` 對照）、五組 Python 及五組 JavaScript 測試通過。Coral B4、B5 各重播 24 條路徑、144 相位，B15 達成 6/6、44 步。Windows 的公開求路 API 煙霧測試採一般 `-O2` 編譯。
- 先前 [CI #312](https://github.com/hugotang/padcheaper/actions/runs/51328540340) 至 [#319](https://github.com/hugotang/padcheaper/actions/runs/51356643958)、[#321](https://github.com/hugotang/padcheaper/actions/runs/51365260763)、[#322](https://github.com/hugotang/padcheaper/actions/runs/51369367281) 及 [#325](https://github.com/hugotang/padcheaper/actions/runs/51501104998) 因 GitHub macOS ARM64 容量受限在排隊期間取消；[#320](https://github.com/hugotang/padcheaper/actions/runs/51362350259/job/158685672071)（`macos-15-intel`）與 [#323](https://github.com/hugotang/padcheaper/actions/runs/51373889905/job/158725635006)（`macos-26-intel`）於 `orb-solver-tests` 限時盤失敗；[#324](https://github.com/hugotang/padcheaper/actions/runs/51375857130/job/158732576370)（`macos-15-intel`）通過所有回歸、dylib 建置與瀏覽器測試，但在 `Verify floating GUI in iOS Simulator` 首次 `xcrun simctl install` 逾時 45 秒失敗。
- 2026-12-24 修正（`dced6f2`）：
  - [gui-test.sh](../gui-test.sh)：將首次 `simctl install` 上限放寬至 180 秒並失敗重試一次（120 秒），`restart_probe` 改為 `skip-install` 避免重複安裝相同 App；同步放寬 `simctl create`/`boot`/`bootstatus`/`launch`/`terminate`/清理逾時與探針輪詢上限（240 秒），並將 `simctl status_bar` 改為 120 秒有界非致命警告。
  - [ios-dylib.yml](../../.github/workflows/ios-dylib.yml)：將 Simulator GUI 步驟逾時由 20 分鐘調至 30 分鐘，`build` 工作逾時由 60 分鐘調至 75 分鐘，並保留手動派送與 `xcode-27`／`macos-26-intel` 選項。
  - [test.sh](../test.sh)：為 `PHInputModel`/`PHBattleModel`/`PHBattlePreset`/`PHOrbModel` 編譯補上 `-O2`，與 `build.sh`、`windows-tests.sh` 及獨立 solver 工作一致。
  - [PHOrbSolver.cpp](../src/PHOrbSolver.cpp)：`EvaluateStatic` 的 `PHOrbGoalMatch`/`PHOrbGoalExact` 連通塊啟發式改用既有 `Neighbours()` 位元遮罩擴張，`Solve` 的 `expandMove` 改查預先建好的 `nextCell` 鄰接表，消除熱迴圈跨檔案 `PHOrbAdjacent`/`PHOrbMoveAdjacent` 呼叫；不放寬任何測試時限或評分規則。
- [CI #326](https://github.com/hugotang/padcheaper/actions/runs/51501609024) 於 `macos-15-intel` 完整通過（50m04s），含全套 macOS 原生、Session、Solver、ASan／UBSan、Coral B4／B5（各 24 路徑、144 相位）、B15（6/6、44 步）、4P 偏色尾盤（18 木 362 ms／32 步、16 火 395 ms／22 步、首消 8C）、iPhoneOS arm64 編譯與嚴格簽章、Playwright 瀏覽器與四輪 Simulator UI（Scene 首啟 213s／重啟 20s、Legacy 首啟 167s／重啟 25s）。
- 已驗證四份原始 artifact ZIP 的來源、建立時間、大小、GitHub API SHA-256 摘要及 CRC，逐一核對四份 GUI 報告（皆 `done`、`success=1`、`failures=[]`、`scope=full`）並目視檢視 Scene／Legacy 的 4P 入口／執行中與離線重播器截圖。交付目錄 `E:\ipa\PADCheaper-0.5.104-orbs` 與同名 ZIP（`b9abfb52a3817363a5f33521ca3b2b00c20a5f739401f9878996c3837427c41e`）已獨立核對 593 個檔案雜湊、594 個 ZIP 項目、918 個包內 Markdown 連結及前版 `0.5.103-orbs` 不可變雜湊。真機驗收待完成。[版本說明](release-0.5.104.md) · [驗證收據](../research/verification-0.5.104.json)

## 2026-12-23　4P 最後一盤倒數與 Special 挑戰定位（源碼待編譯測試）

- 0.5.103-orbs 真機紀錄 `b5c28b53f75e` 第 657 行，4P 第 2 場 8030-2，隊長 9014198。本場 13 盤全部確認放手，連同上一場的 8 盤，轉珠計數累計 21。預測盤都達原隊長條件，首消 6～8C，求路 138～361 ms。第 368 行保留的第 11～13 盤逐步交換均吻合預測盤，首消分別為 7、7、8C，五連分別為光、火、光。第 8、13 盤第 2 格的 43740 都有技能回執，HP 分別由 1395 增至 3395、1095 增至 3095，重讀心珠分別由 3、6 顆降至 0。
- 第 13 盤消除後，原生 phase 2 只剩 0.56955 秒，尚未送出下一盤手勢。[4P 場次控制](../src/PHFourSession.mm)核實本場身份及名單後，按[共用時間預算](../src/PHOrbSessionState.h)預留 50 ms 求路、350 ms 起手、至少一步及 400 ms 放手餘量，30 fps 時合計約 0.867 秒。低於門檻時進入 `awaitResults`，略過新一盤選技及求路，將當時的剩餘秒數、門檻、幀率與已放手盤數存入 `resultWait`。若在[第二次讀盤](../src/PHOrbAutoLifecycle.inc)才跌穿門檻，立即回傳該次讀值並進入同一等待狀態。倒數回升也不再起手。只有同場原生結果才能完成，等候上限 45 秒。本盤移動時間不足及盤面／隊伍不符各有獨立原因。
- 同版紀錄 `8bdb5e62332b` 第 547 行，Special 3686-2 在選層及自用助人後停於 menu 77，體力 521／530，入場需 50。已送出「挑戰」按下動作，放開前未取得原生確認。JP 23.7.0（108626）的繪圖與點擊共用 `0x1002EC864` 計算縱座標。[定位程式](../src/PHStageNative.mm)改讀圖像 1779 的高度，配合原生錨點及圖像 167 的按鈕尺寸。再次核對版面、隊伍、體力與按下確認碼 16390 才放開。確認失敗時記下 tracking 及按鈕範圍。舊紀錄缺少實際 tracking 和座標，修正效果待真機核對。
- 已寫入[13 盤後等待結算、接管及逾時](../tests/four_session_tests.mm)、[兩次讀盤間耗時](../tests/orb_four_wait_session_tests.inc)、[倒數回升](../tests/orb_four_handoff_tests.inc)與[挑戰定位及回執](../tests/stage_entry_native_fixtures.inc)案例。已用 C++17、C++20 對 solver、相關測試源碼及 Android 預覽作語法檢查，Objective-C++ 僅以簡化平台宣告作 libclang 語法解析。專案建置標準為 C++17。
- 待「編譯測試」後使用 Apple SDK 建置及執行回歸，核對復活後剩 1.15485 秒仍能求路、末段時間不足只等原生結算、手動停止後結束本場。真機待核對 Special 進場只送一次手勢，收到 16390 後進入同一樓層並啟動 Auto，以及 4P 匯出保留最後一盤與結算原因。

## 2026-12-23　轉轉盤求路紀錄、相位驗算與補搜（源碼待編譯測試）

- 0.5.103-orbs 真機紀錄 `957865b66caa`（SHA-256 前 12 碼）第 595 行為 4P 8030-5，隊長 9005892。8 盤均確認放手，預測盤均達原隊長四色，首消依次為 8、8、7、8、7、7、8、7C，求路 157～297 ms，執行緒峰值均為 6，皆在時限內。第 6 盤第 4 格隊員發動 36057，有回執及重讀，心珠由 0 增至 3 顆。第 306 行只保留最後 3 盤的完整執行紀錄，三盤轉轉遮罩均為 0，放手回報為 `metadata-only`。前 5 盤的轉轉狀態未知。
- 同版單人紀錄 `740a6456bf49` 第 980 行為 7613-2 第 9 回合，技能 66006 前的 6×5 盤有六格轉轉，遮罩 `201461772`，只有第 2、5 列完全避開轉轉。當回合求路盤與路徑已超出歷史範圍。下列六格案例沿用遮罩，珠色和目標為合成資料。
- [Session 紀錄](../src/PHOrbSessionDiagnostics.inc) 在本次工作階段保留 `lastSpinnerSuccess`、`lastSpinnerFailure` 及最近 16 個轉轉求路代次的 `spinnerHistory`。普通避開、撈珠均納入。預覽在同代次由放手結果更新，只有正常放手獲得原生確認才記為成功，取消後的清理放手仍計失敗。執行紀錄附同代次原盤、候選、路徑及預測，後續核對到的武裝、不可消及固定攻略結果回填同一筆。規劃受阻、未達標及改用減傷目標前的失敗可獨立回看。摘要以 `null` 標示未取得的步數、相位與放手評估。
- [各相位驗算](../src/PHOrbDiagnosticPresentation.inc) 在求路執行緒重播所選路徑，核對求路結果後，逐相位記錄原隊長、選用目標、首消和求路範圍內 Combo、獨立縱列、四消、橫排、3×3、最大連珠與首消心珠。多次撈珠按取色格獨立相位配對其餘格共用相位。原隊長條件或回血估算證據不足時記為 `null`。`colorPhases.source` 為 `predicted-board`，放手前重讀另見 `releaseEvaluation`。實際 HP 及傷害仍須真機回讀。[離線重播器](../tools/solver-replay/index.html) 可載入兩份完整紀錄及同代次求路，亦可讀舊版匯出。
- [4P 診斷](../src/PHOrbFourSession.inc) 更新至 schema 17。每盤 `released` 事件的 `search` 依最後採用的求路代次記錄轉轉遮罩、色表、格數、共用相位數、首消顏色與心珠數，方便追查已超出三盤執行歷史的放手。
- [普通補搜](../src/PHOrbSolver.cpp) 在多格動態轉轉且每項形狀各需一組縱列或四消時，以固定珠估算共用位置，分配不同供珠，按可同時變成目標色的轉轉格計算黏連，並比較多個形狀的空間衝突。多轉轉加荊棘且傷害預算未知時，若起手持有某顆荊棘可讓必需顏色有新的固定連線，主搜未達標時預留原時限最後三分之一給補搜與回溯。按起手格及最弱顏色保留候選，容許連鎖的三消另看同相位、同一波下落後的三珠距離。採用路徑仍須通過逐相位目標、合法交換及荊棘安全校驗。`spinnerGuide` 記錄補搜方向、下落引導色、候選數及該輪有否取得安全解。
- 已寫入[六格同步及錯相](../tests/orb_color_spinner_guidance_tests.inc)、[荊棘起手與盤內掉落](../tests/orb_thorn_color_guidance_tests.inc)、[原盤、換色及旋轉](../tests/orb_reported_color_spinner_tests.inc)、[紀錄保留與取消](../tests/orb_color_phase_session_tests.inc)、[攻擊轉減傷](../tests/orb_smart_once_session_tests.inc)、[撈珠](../tests/orb_multi_fishing_session_tests.inc)、[4P 等候後重讀](../tests/orb_four_wait_session_tests.inc)及[重播匯入](../tests/solver_replay_tests.js)案例。已做 C++、JavaScript 語法及差異空白檢查。兩組 Session 與案例及匯出迴圈以簡化 Foundation 宣告作 libclang 語法解析。
- 待「編譯測試」後以 Apple SDK 編譯、執行回歸及重播。0.5.103 CI #311 的四轉轉加荊棘三個變體均為四攻擊色加心。需核對 800 ms、48 步、Beam 512、斜移下的零荊棘接觸、原有四攻擊色加心及能否提升至五色加心。另待真機驗收六格轉轉的各相位達標、實際求路耗時、放手及通關後匯出。

## 2026-12-23　0.5.103-orbs 編譯測試完成並交付

- 本批合併以下偏色補搜、回血轉色、平行求路、執行緒選擇與浮動介面測試修正。Windows 可攜回歸、四組 Python 及五組 JavaScript 測試通過。抽出 4P 選員與回復策略以原 C 模型執行，分別通過 51 與 156 項檢查。Coral B4、B5 各重播 24 條路徑、144 相位，B15 達成 6/6。
- Windows 首輪重播的 18 木盤在 362 ms 預算內用 195 ms、32 步，16 火盤在 395 ms 預算內用 220 ms、22 步。兩盤均在第一次偏色補搜達成首消 8C 並通過獨立驗算。
- 兩盤在 Windows 上交錯測試 1／2／4／6 條執行緒，每種上限各五次，40 次都達到指定峰值和首消 8C。18 木中位數依序為 353／269／193／159 ms，16 火為 395／328／225／177 ms。另以相同測試程式重建 CI #309 與本版，在四條與六條各跑五次。原版木盤攻擊層為 6C、火盤 7C，本版均為 8C。詳細紀錄見交付包的 `verification/worker_trials.json`、`verification/matched.json`。
- 建置來源 `c3ffd9473d067cda34fd4c9aeec7291a9cb2389b`，日服 PAD 23.7.0（108626）。CI #310 在 `macos-26` 排隊期間取消，同一來源改派 `macos-15`，`solver_only=false`、`ui_tests=full`。CI #311 第一次執行完整通過，含 macOS 原生、Profiles、Session、Solver、ASan／UBSan、iPhoneOS arm64 編譯、嚴格簽章、瀏覽器與四輪 Simulator UI。[CI #311](https://github.com/hugotang/padcheaper/actions/runs/51130729534)
- macOS 的 18 木盤為 325／362 ms、32 步，16 火盤為 322／395 ms、22 步。兩者均在第一次補搜達成首消 8C。Coral B4、B5 各重播 24 條路徑、144 相位，B15 達成 6/6、44 步，Windows 867 ms、macOS 1,099 ms。
- 已驗證四份原始 artifact ZIP 的來源、建立時段、SHA-256 及 CRC，逐一核對四份 GUI 報告並檢視兩種啟動模式下的 4P 入口及執行中截圖。交付目錄 `E:\ipa\PADCheaper-0.5.103-orbs` 與同名 ZIP 核對 671 個檔案雜湊、672 個 ZIP 項目與 1,485 個包內連結。真機驗收待完成。[版本說明](release-0.5.103.md) · [驗證收據](../research/verification-0.5.103.json)

## 2026-12-23　4P 偏色盤補搜、首消上限及回血轉色

- [首消上限](../src/PHOrbInventory.h) 用於本場 4P 自動轉珠的普通 6×5 三消盤。只計六種基本珠，排除轉轉、不可消、荊棘、釘及 Combo 珠。五組同色三連必須交錯佔用每行的一半，額外同色只可落在首尾行外側共四格。20 顆起同色最多四組。計算五組時一併扣除額外同色佔用的半行，另保留四組排法的可能性。與原有形狀上限取較小值，供首消目標、技能前及已知轉色數量使用。一般連鎖 Combo 及未知隨機分佈仍分別使用原有連鎖上限與供珠估算。普通包第 7 盤的 22 光盤上限為首消 5C，可提前進入原有缺珠處理。
- [偏色補搜](../src/PHOrbFiveGroupGuide.inc) 在[主搜尋](../src/PHOrbSolver.cpp)達到原預算一半時預留時間，或在主搜尋提早完成時開始。單色 15～19 顆、首消上限至少 6C、至少 12 步、開啟補搜，且只含 Combo、顏色、最少或恰好三消條件時，若未達標或首消仍可改善，按供珠移動距離探索兩種交錯方向，每向最多四個目標，寬度上限 256。使用餘下時間的三分之二，為一般補搜保留時間。已有合法解且低血量須優先消心時，預留時間交給原有心珠搜尋。長連攻擊及指定回血量另循原策略。路徑按原起點、膠帶、移動方向、步數、取消及時限求解，從原盤重播並通過安全、原目標、首消上限及原評分比較才能採用。
- [回血選擇](../src/PHOrbFourRecovery.h) 先比較危急回血、隊長條件收益及實際可補 HP 估算。相同時依序比較保留三心、有效四心、隊長條件下的首消上限、最大單色數較少及較短 CD。兩份紀錄的尾盤各僅一個符合條件的回血技能，預期仍會選用。操作沿用本場本機來源、每盤一次嘗試、回執、實際 HP 及重讀校驗。
- [4P 診斷](../src/PHOrbFourSession.inc) 更新至 schema 16。`inventoryBefore`、`projectedInventory`、`actualInventory` 對照技能前、預估及確認回報後實際重讀的心珠、最大單色數、首消上限與四心相容性，以同一組隊長和覺醒條件比較。`wouldLoseHearts` 表示預估心珠數減少，未知分佈為 `null`，原先低血量長連保護另記於候選的 `linkBlockedByHeartLoss`。實際盤只在回報及重讀後寫入，選定技能的三份資料亦存入 [skillHistory](../src/PHFourSession.mm)。
- [Session](../src/PHOrbSession.mm) 的 `fiveGroupGuide` 記錄首消目標、補搜輪數、比較次數及有否改善。`fourLeaderOutcome` 以重播盤和同一搜尋代次的加減算證據重算原隊長條件，分列所選層級的 `tierGoalsMet`、原隊長的 `originalLeaderMet`、原目標及實需首消數。證據不足時以 `null` 和原因標示。兩項診斷寫入搜尋、執行紀錄和每盤放手事件，供比對預測結果。
- [回歸案例](../tests/orb_four_combo_solver_tests.inc) 包括獨立枚舉 38 個橫直三連位置、分組上限、固定起點及膠帶、22 光缺珠及下列兩張尾盤。驗收要求從原盤獨立求路，普通包 395 ms、LiveContainer 原攻擊條件 362 ms，均為 48 步、斜移、Beam 512，在放寬條件前取得首消 8C 並通過重播。另寫入相同回血量的選技、預估與實際不同、隨機分佈、原生技能資格、受限盤首消 7C 備案及首消 5C 加已確認 3C 的案例。
- 兩張尾盤的真機限時求解率、舊機耗時、放手及技能回報待驗。

## 2026-12-23　CI #309 浮動介面失敗與 4P 真機對照（CI #311 四輪 UI 通過，真機待驗）

- [CI #309](https://github.com/hugotang/padcheaper/actions/runs/51085358032) 使用 `4c90f33`，iPhoneOS arm64 建置、簽章檢查與上傳完成。Simulator 的 `overlay-probe.json` 到達 `done`，五個失敗為盤內掉落開關、4P 入口及三個 4P 開關。兩張截圖可見展開的卡片與目標開關或入口。[測試](../tests/overlay_probe.m) 原先在 0.20 秒展開動畫開始的同一個回呼測點擊，本批僅在測試中同步完成展開，再做捲動與原有點擊斷言，另檢查求路執行緒選項可點擊。CI #311 的 Scene／Legacy 首啟與重啟均通過五項原點擊檢查和新增的執行緒選項檢查。
- [Session](../src/PHOrbSession.mm) 在 `solveWindow.machine` 記錄自動上限採用的機型代號。[4P 每盤放手事件](../src/PHOrbFourSession.inc) 加入同一搜尋代次的路徑步數、首消、策略層級、時間與執行緒摘要。待以實機對照 `boardHistory[].progress.events[]` 的 `released.search` 和最近三筆完整執行紀錄。0.5.102 兩份舊紀錄缺少機型及實際執行緒數。
- 兩份 0.5.102 的 4P 記錄均為 schema 15、runID 1。普通包 `d75f8f07`（第 388、652 行）12 盤及 LiveContainer `b8e6377c`（第 308、572 行）8 盤均確認放手，合共五次技能完成回執及重讀。兩場最後三盤的交換重播與預測盤面、首消組數一致。以下以左上 0、逐列編號、允許斜移、上限 48 步獨立重播替代路徑，僅作後續求路驗收對照。
  - 普通包第 12 盤，代次 50，`403300/242040/030004/020300/220040`。原路徑 16 步首消 7C、隊長要求 6C、395 ms。25 步可首消 8C，`11,17,23,28,27,26,19,14,8,3,9,2,7,6,12,13,8,15,14,9,16,22,15,9,2,7`。
  - LiveContainer 第 8 盤，代次 39、40，`312442/222222/123222/222342/112214`。攻擊條件搜尋 41／362 ms 找到首消 6C，備案 76／682 ms 放手 21 步首消 7C，隊長要求 8C。28 步可首消 8C，`0,7,1,2,3,10,4,9,14,7,13,14,21,28,23,29,28,27,26,25,20,15,10,9,14,21,15,16,11`。驗收需從原盤在原時間內自行找到 8C，並核對隊長及安全條件。
  - 兩盤的 8C 都用五組同色三連，五行左右交錯。普通包第 7 盤（第 384 行，代次 31）22 光加其餘顏色最多一組三連，逐一填入七顆額外光珠都會破壞五組分隔，首消 6C 無法達成。
- 兩場尾盤第 4 格均收到回復技能回執。普通包技能 43734 將 HP 由 1851 回復至 3851，心珠由 8 顆變 0 顆。LiveContainer 技能 43740 將 HP 由 4044 回復至 6044，心珠由 6 顆變 0 顆。schema 15 的 `wouldLoseHearts` 均為 false，該欄當時只記錄等容量長連轉色的低血量保護。schema 16 起另有三階段供珠紀錄。

## 2026-12-22　平行求路首解、補搜時限與 iPhone 17 Pro 六執行緒（0.5.103 已交付）

- [PHOrbSolver.cpp](../src/PHOrbSolver.cpp) 的通用 Beam 以連續父節點分區，每區找到首個安全解後只結束該區，再照父節點及移動方向的原順序選首解。到達預留補搜時間時，求路端檢查該層已產生的候選與可行攻擊方向。若主搜尋可繼續，各區從下一個未處理方向恢復，保留區內去重及評分，再按順序合併。總時限、取消與放手條件仍適用，超時時各分區實際完成的候選可能有別。
- 自動上限取可用 CPU 數與機型上限的較小值。iPhone 17 Pro（`iPhone18,1`）上限 6，其餘機型上限 4，取不到 CPU 數時用 1。每層按每 8 個父節點分配一條，至少 1 條，48 個起可用 6 條（求路端加 5 條輔助執行緒）。共用執行緒池忙碌時用求路端單獨處理。C++ 呼叫端可明確指定 1 至 8。
- [轉珠頁](../src/PHOrbController.m) 的「盤面與求路」增加「求路執行緒上限（本次啟動）」，可選自動、1、2、4、6，僅保留在當前 Session。讀盤、求路、執行手勢或自動流程中鎖定選項。預覽時切換上限會撤銷舊路徑及執行憑證，需重新讀盤。
- [搜尋診斷](../src/PHOrbSession.mm) 在每次嘗試、選定候選及執行紀錄保留 `beamExpansion`，包含上限、峰值、執行緒池忙碌、平行層數、恢復層數、跨區重複候選及平行展開耗時（微秒，扣除合併及篩選）。`evaluationCallsIncludingExtras` 與 `cacheHitsIncludingExtras` 加計合併時捨棄的評分及快取命中。未進行通用展開時標示 `known=false`。獨立使用 [PHOrbRoute](../src/PHOrbModel.h) 的程式需以新標頭重建。
- `searchTrace.solveWindow` 涵蓋這次排隊求路至結果回傳，含重試。記錄要求上限（0 為自動）、畫面回呼取樣數、最大相鄰回呼間距（少於兩次為 `null`）與起訖系統熱狀態（`NSProcessInfo.thermalState`）。兩個指標用於對照流暢度與熱負載，實際掉幀及功耗需另行量測。
- 已在 [CMake](../../core/CMakeLists.txt) 補上私有形狀測試的 `Threads::Threads`。已撰寫光 L 多起點首解、同層續搜與切換補搜、總時限、普通盤與轉轉盤的單／多執行緒對照、額外評分、機型與共用池回退、Session 預覽失效、歷史診斷及 Simulator 選項切換案例。
- 真機待以 iPhone XS、iPad Pro、iPhone 17 Pro 的同盤同預算對照 1／2／4／6，核對實際執行緒數、達標率、Combo、攻擊與回復、步數、耗時、時限、回呼間距和熱狀態。
- 現有 `LayoutKey` 已納入起點與終點區域。舊增量雜湊實驗的收益因盤面而異，Zobrist 與額外多樣性配額留待同條件對照後評估。

## 2026-12-22　隊伍編輯器本機 `.BC` 頭像解碼與 `WKURLSchemeHandler` 離線載入（0.5.103 已交付）

- 來源變更
  - [PHBCTexture.h](../src/PHBCTexture.h)／[PHBCTexture.c](../src/PHBCTexture.c)：新增可攜 C11 唯讀紋理解碼器（零遊戲記憶體偏移依賴），支援 JP PAD 23.7.0 `IOSC` 外層容器（XOR 混淆＋去頭 gzip 解壓＋CRC-16-CCITT 驗證，含 `method=0` 純 XOR 與未壓縮 `TEX1`/`TEX2`）以及內層 `TEX1`/`TEX2` 多種像素格式（`RGBA4444` 含透明像素 RGB 清零、`RGBA8888`、`RGB888`、`RGB565`、`RGBA5551`、`L8`/`A8`/`LA88`、平面 `RGBA8888` 與 `JPEG` 直出）。
  - [PHFormationController.m](../src/PHFormationController.m)：新增獨立生命週期之 `PHCardSchemeHandler`（`WKURLSchemeHandler`），為 `WKWebViewConfiguration` 註冊 `padcard://cards/<page>.png` 處理器；於背景串列佇列讀取 `Documents/mon2/cards_%03lu.bc`、轉成 PNG（或 JPEG）並依檔案大小與 `mtime` 做 `NSCache` 快取（24 頁／24 MiB 上限），同時於主執行緒追蹤 `activeTasks` 防止 `stopURLSchemeTask:` 後回呼崩潰，並於 `ready` 握手傳入 `localCards: @YES`。
  - [editor.html](../editor/editor.html)／[editor.js](../editor/editor.js)：CSP 擴充 `img-src padcard: https://mapaler.github.io data:`；原生 `localCards` 啟用時優先載入 `padcard://cards/XXX.png`，該頁尚未下載或環境無 `mon2/` 時由 `onerror` 自動退回線上圖床，離線時顯示 `#id` 佔位（不影響既有 Playwright 瀏覽器測試與獨立 HTML 預覽）。
  - [build.sh](../build.sh)／[gui-test.sh](../gui-test.sh)／[test.sh](../test.sh)／[windows-tests.sh](../tools/windows-tests.sh)／[bc_texture_tests.c](../tests/bc_texture_tests.c)：將 `PHBCTexture.c` 與系統內建 `-lz` 納入 iPhoneOS、Simulator、macOS 與 Windows 測試建置。
- 已完成本機驗證：`generate_editor.py`、`bash -n ios/build.sh ios/gui-test.sh ios/test.sh ios/tools/windows-tests.sh`、`node ios/tests/formation_tests.js`、`node ios/tests/team_model_tests.js`、`bash ios/tools/windows-tests.sh`（含 `bc_texture_tests.c` 與全部可攜回歸），以及以 JP PAD 23.7.0 IPA 實檔（`cardFrame2.btex`、`block2.btex`、`font.btex`）驗證 `PHBCDecodeTexture` 真實紋理解碼。
- CI #311 通過 BC 解碼測試。待真機登入下載 `Documents/mon2/cards_*.bc` 後在飛航離線模式驗證新舊角色頭像顯示、熱更新覆寫快取失效與快速開關編輯器取消任務無崩潰。

## 2026-12-22　隊伍編輯器執行期原生圖鑑增量注入（0.5.103 已交付）

- 來源變更
  - [battle-23.7.0.json](../targets/battle-23.7.0.json)：新增經 JP PAD 23.7.0 反編譯確認的四個 `Save` 唯讀偏移（`PHBattleCatalogVersionOffset = 0x5ef1dc`、`PHBattleSkillVersionOffset = 0xc76238`、`PHBattleSkillCountOffset = 0xc7623c`、`PHBattleSkillPoolOffset = 0xc76250`）。
  - [PHNativeCatalogDecoder.h](../src/PHNativeCatalogDecoder.h)：新增可攜 C++17 唯讀解碼器，解析遊戲記憶體中 840-byte `Card`、52-byte `Skill` 與 24-byte `StringPool`（含 `PHBattleNumberForCatalogID` 圖鑑編號換算、跳過 `9900..9999` 與未啟用／NaN 異常列、保留原始覺醒 ID `116..120`、裁切技能 `params` 尾零並保留中間 `0`、遞迴展開 `138` 隊長技與 `116/118/232/233/248` 主動技、由 `202/236` 推導 `henshinTo` 並傳遞補齊變身目標、UTF-8 清洗與 `altName` 管線轉空白）。
  - [PHBattleSession.h](../src/PHBattleSession.h)／[PHBattleNative.mm](../src/PHBattleNative.mm)：新增 `PHReadNativeCatalogDelta`，驗證 `PHValidateGuest`、`PHBattleTextGuards` 與四段 `VM_PROT_READ` 記憶體保護，採前後版本／指標雙重讀取確保一致性並以 `(catalogVersion, skillVersion, refreshNumbers)` 雜湊快取；未處於已載入的目標遊戲時安全回傳 `nil`。
  - [generate_editor.py](../tools/generate_editor.py)／[PHFormationController.m](../src/PHFormationController.m)：於 `PHFormationGenerated.h` 輸出 8 KB `PHFormationBundledCardMask` 位元遮罩；編輯器 `ready` 握手時自動讀取原生增量（所有內建底圖缺漏之新卡＋使用者隊伍庫／最近使用之強化卡）並注入 `initial[@"nativeCatalog"]`（仍支援測試 fixture 由 `snapshot[@"nativeCatalog"]` 注入）。
  - [formation.js](../editor/formation.js)／[team-skills.js](../editor/team-skills.js)／[team-model.js](../editor/team-model.js)／[team-view.js](../editor/team-view.js)／[editor.js](../editor/editor.js)：新增原子驗證之 `mergeCatalog` 合併接口，於 `PHFormationUI.receive()` 正規化隊伍庫前先合併原生圖鑑（保留內建社群別名、清除過期 `publicFacts`、重置 `PHTeamModel`/`PHTeamSkills` 快取並更新稀有度表）；格式異常時安全略過並退回內建底圖。
  - [native_catalog_decoder_tests.cpp](../tests/native_catalog_decoder_tests.cpp)、[formation_tests.js](../tests/formation_tests.js)、[team_model_tests.js](../tests/team_model_tests.js)、[windows-tests.sh](../tools/windows-tests.sh)、[test.sh](../test.sh)：新增 C++17 與 Node.js 回歸案例並接入雙平台測試腳本。
- 已完成本機驗證：`generate_battle.py`、`generate_editor.py`、`check_target_consistency.py --require-generated --binary build/ios-address-23.7.0/23.7.0/pad`、`node ios/tests/formation_tests.js`、`node ios/tests/team_model_tests.js`、`node ios/tests/team_dungeon_tests.js`、`node ios/tests/catalog_update_tests.js`、`bash -n ios/test.sh ios/tools/windows-tests.sh`，以及 `bash ios/tools/windows-tests.sh`（含 `native_catalog_decoder_tests.cpp` 與全套 Solver／8P／一致性回歸）。
- CI #311 通過圖鑑解碼及原生套件。待 JP PAD 23.7.0 真機登入載入 `data021.bin`／`data036.bin` 後於編輯器實際驗證新卡搜尋、三圍／技能試算、變身鏈與隊員強化即時反映。

## 2026-12-22　轉珠頁軌跡漸層繪製與設定頁單展開手風琴收合（0.5.103 已交付）

- 來源變更
  - [PHOrbController.m](../src/PHOrbController.m)：
    - **盤面軌跡漸層繪製（`PHOrbBoardView::drawRect:`）**：由原本單一白線改為兩階段繪製（底層暗色光暈＋表層高對比綠→黃→橘→玫紅光譜漸層線段），依節點進度套用漸進位移 `((step / drawSteps) - 0.5) * cell * 0.14` 保持折角連續並拉開來回重疊線段；每段中點加繪方向箭頭、斜轉步驟加標白點；起點標示綠色「起」、終點標示玫紅「終」（拖曳步數滑桿檢視中途時改標青色「現」，步數為 0 時直接顯示完整規劃軌跡）。
    - **設定頁手風琴收合（`PHOrbAccordionCard`）**：保留最常用之「本場」、「策略選用」與「單人未通關推進」常駐展開；將「4 人オートマッチ · 一場」、「8 人自動開始 · 全域」、「盤面與求路」、「技能與回復」、「關卡資料」與「說明與診斷」六張卡片收合為單展開互斥手風琴（預設皆收合），標題列含 44pt+ 點擊區、展開／收合狀態無障礙標籤、展開邊框高亮及即時摘要徽章（`padcheaper.orbsSectionSummary-<key>`，於 `-refresh` 與 `-toggleHelp` 同步顯示設定摘要、執行中狀態與儲存錯誤提示）。
  - [overlay_probe.m](../tests/overlay_probe.m)：新增手風琴預設收合、摘要徽章、點擊展開、單展開互斥收合與 4P 執行中摘要更新檢查，並在需驗證展開區段捲動／點擊／截圖的步驟前透過 `PHProbeExpandOrbSection` 展開對應卡片。
- 已完成本機檢查：原始碼審查（確認純 Objective-C `-std=gnu11 -fobjc-arc -Wall -Wextra -Werror` 相容性、`<math.h>` 匯入、步數與陣列邊界保護）與 Windows 可攜回歸（`bash ios/tools/windows-tests.sh`）。
- CI #311 四輪手風琴操作檢查通過。已檢視 5×4、6×5、7×6 預覽截圖，起點、目前位置和漸層方向均可辨識。「盤面與求路」展開後可見五個執行緒選項及盤內掉落開關。iPad Pro、iPhone XS 和 iPhone 17 Pro 的觸控及動畫流暢度待驗。

## 2026-12-22　iOS 23.7.0（108626）目標遷移與單一來源地址／指紋整併（0.5.103 已交付）

- 目標及指紋來源已整併。[23.7.0 地址遷移紀錄](address-update-23.7.0.md)
  - 新增單一版本宣告 [current.json](../targets/current.json) 與共用載入工具 [target_config.py](../tools/target_config.py)，統一提供 `version`、`target_id`、`compatible_data_targets` 與 `historical_versions` 給五支 target 生成器、`generate_editor.py`、`release_metadata.py`、`build.sh`、`gui-test.sh`、[PHDataTarget.h](../src/PHDataTarget.h) 與 [team-dungeon.js](../editor/team-dungeon.js)（由 [editor.html](../editor/editor.html) 注入 `PH_COMPATIBLE_DATA_TARGETS`）。
  - 新增五份 23.7.0 target manifest（`target_id = jp.gungho.pad-ios-23.7.0-108626`，UUID `6EE82E70-9DA0-36FB-B869-6E06191511B5`，executable SHA-256 `56faf797c17d7ba77529720e0ec7634990df927e2a491e4dfec65034cdf0d7d3`，`text_segment_size = 0x111c000`）：[pad-23.7.0.json](../targets/pad-23.7.0.json)、[battle-23.7.0.json](../targets/battle-23.7.0.json)、[orbs-23.7.0.json](../targets/orbs-23.7.0.json)、[stage-23.7.0.json](../targets/stage-23.7.0.json)、[four-23.7.0.json](../targets/four-23.7.0.json)，並保留 23.6.1／23.6.0 歷史 manifest。
  - 將原七份獨立指紋標頭（`ios/src/PHOrb{Attack,EnemyTurn,FixedNative,Four,FourRevival,Healing,Master}Guards.h`，共 992 組指紋）全數整併入 [orbs-23.7.0.json](../targets/orbs-23.7.0.json) 的 `extra_guards`，由 [generate_orbs.py](../tools/generate_orbs.py) 驗證 SHA-256 與 `PHTargetTextSize` 後直接產生至 `ios/generated/PHOrbGenerated.h`，並刪除原七份獨立標頭。五份 JSON 與五份生成標頭內全部 1,679 組指紋對照 23.7.0 Mach-O 原始 bytes 逐 byte 核對 0 不符。
  - 將散落於 `ios/src/` 與 `ios/tests/` 的裸 RVA、`__TEXT` 上界與結構位移全數收進對應 target JSON 並改用生成常數，同時反映 23.7.0 四項經 IDA Hex-Rays 與指令差分確認的非均勻結構位移：
    1. [PHTarget.m](../src/PHTarget.m)（改用 `PHTargetTextSize`）、[PHDataTarget.h](../src/PHDataTarget.h)（改走訪 `PHCompatibleDataTargets`）。
    2. [PHBattleNative.mm](../src/PHBattleNative.mm)（`PHBattleMemberStride` `0x5f0 → 0x5f8`、`PHBattleChargeShadowOffset` `0x5e8 → 0x5ec`、`PHBattleTeamHPOffset`／`StorageStride` `+0x80`）。
    3. Battle `impl` 分段位移（`+0`／`+0x30`／`+0x50`／`+0x60`／`+0x80`）：[PHOrbFixedNative.inc](../src/PHOrbFixedNative.inc)、[PHOrbHealingNative.inc](../src/PHOrbHealingNative.inc)（envelope 改為相對 `PHOrbHealingEnvelopeBeginOffset`）、[PHOrbAttackNative.inc](../src/PHOrbAttackNative.inc)、[PHOrbMasterNative.inc](../src/PHOrbMasterNative.inc)、[PHOrbEnemyTurn.inc](../src/PHOrbEnemyTurn.inc)、[PHOrbFourNative.inc](../src/PHOrbFourNative.inc)、[PHOrbNative.mm](../src/PHOrbNative.mm)。
    4. `Save` 分段位移（`+0`／`+0x84`／`+0x80`／`+0x1c8`）及 Menu `impl`／Monster Detail 擴充（`+744`、`actor 3038192 → 3095312`、detail 欄位 `+40/+504/+512` 與 `record 2264 → 58640`）：[PHStageNative.mm](../src/PHStageNative.mm)、[PHStageSaleNative.inc](../src/PHStageSaleNative.inc)、[PHStageResultNative.inc](../src/PHStageResultNative.inc)、[PHFourNative.mm](../src/PHFourNative.mm)、[PHFourDraftNative.inc](../src/PHFourDraftNative.inc)。
  - 更新建置／包裝／編輯器／測試：`ios/build.sh`（同步改為依 `current.json` 複製歷史與當前 `address-update-*.md`）、`ios/gui-test.sh`、`ios/tools/release_metadata.py`、`ios/tools/generate_editor.py`、`ios/release.json`（不改 `dylib_version`）、`ios/editor/editor.html`、`ios/editor/team-dungeon.js`，以及 `ios/tests/` 對應測試檔案（全數改用生成常數，移除裸 RVA／偏移）。
  - 新增可維護性工具與靜態保護：[check_target_consistency.py](../tools/check_target_consistency.py)（核對 manifest／`current.json`／`release.json`／生成標頭／符號參照與可選 `--binary` 1,679 組逐 byte 驗證，已接入 `ios/tools/windows-tests.sh` 與 `ios/test.sh`）、[migrate_target.py](../tools/migrate_target.py)（純 Python 標準函式庫離線半自動遷移與審查報告工具，以 23.6.1 → 23.7.0 Mach-O 回測 0 非單調、683/687 指紋精準命中且其餘 4 組全數列入 `manual_review_required`、41/41 data RVA 與 156/156 大偏移 100% 準確），以及 [target_consistency_tests.py](../tests/target_consistency_tests.py)（7 tests OK）。
- 已完成本機驗證：五支 target 生成器＋`release_metadata.py header`＋`generate_editor.py`＋`generate_leaders.py`、`check_target_consistency.py --require-generated --binary build/ios-address-23.7.0/23.7.0/pad`（1,679 組 JSON 與 1,679 組生成標頭指紋雙重核對 0 不符）、`target_consistency_tests.py`（7 tests OK）、`release_metadata_tests.py`（7 tests OK）、`package_coverage_tests.py`（3 tests OK）、`leader_catalog_tests.py`（11 tests OK）、`editor_supplement_tests.py`（6 tests OK）、`formation_tests.js`、`team_model_tests.js`（33 checks）、`team_dungeon_tests.js`（14 checks）、`solver_replay_tests.js`、`bash -n ios/build.sh ios/test.sh ios/gui-test.sh ios/tools/windows-tests.sh`，以及 `bash ios/tools/windows-tests.sh`（一致性檢查＋8P／Solver／Assist recovery／Magnard B5／形狀引導／Sanitized／Coral B4 & B5 全數通過）。
- JP PAD 23.7.0／108626 真機待驗項目包含 UUID、指紋、隊員替換及復原、手勢、技能、結算、販售與 4P 同步。

## 2026-12-22　PHOrbSolver 確定性多執行緒 Beam 展開（0.5.103 已交付）

- `3853a22` 加入父節點分區，本版再補齊首解順序和軟時限後的續搜。
  - [PHOrbSolver.h](../src/PHOrbSolver.h)：在 `PHOrbSolveOptions` 新增 `unsigned threads = 0`（`0`＝自動，iPhone 17 Pro 上限 6 條，其他機型上限 4 條、`1`＝強制單執行緒、`> 8` 拒絕為 `PHOrbSolveStatus::Invalid`）。
  - [PHOrbSolver.cpp](../src/PHOrbSolver.cpp)：
    - 新增匿名命名空間的 `SolverThreadPool`（延遲啟動背景 worker，最多建立 `workers - 1` 條輔助執行緒，由 `std::atomic_bool` 租約保護；若同時有第二個執行緒呼叫 `PHOrbSolve`，自動平滑退回單執行緒執行，避免競爭與死鎖）。
    - 在 `search()` 的 beam 展開階段，當 `maxWorkers > 1 && beam.size() >= 16` 時以 `min(maxWorkers, beam.size() / 8)` 條 worker 平行展開父節點、於每 worker 獨立執行 local `VisitedSet` 去重、獨立 `EvaluationCache`（2048 格）與 `canonicalScore` 預估，並在合併階段嚴格按 `tid = 0..workers-1` 順序去重、更新 `best` 與記帳（只計算採納候選，維持 `evaluationCalls + evaluationCacheHits == evaluated` 契約及無超時下的確定性）。
    - 保留 `cancel`、`deadline`、`pass.deadline`、`twoThirds`、`heartGuideStart` 與 `attackGuideStart` 的層中檢查與主執行緒觸發。
  - [core/CMakeLists.txt](../../core/CMakeLists.txt)：補齊 `find_package(Threads REQUIRED)` 與 `Threads::Threads` 連結以維持跨平台 CMake 相容。
  - [orb_solver_tests.cpp](../tests/orb_solver_tests.cpp)：新增執行緒上限檢核、普通盤／6 相位轉轉盤 `threads=1` 與 `threads=4` 確定性及快取記帳比對、3 執行緒同時呼叫 `PHOrbSolve` 的租約／退回測試，以及平行搜尋中途取消測試。
- 已完成本機 Windows 可攜回歸（`BASELINE=HEAD bash ios/tools/windows-tests.sh`）：8P 模型、`orb_solver_tests`、`verify_assist_recovery.py`、私有形狀引導、O2 公開 API 煙霧及 Coral B4／B5（各 24 條路徑／144 相位）全部通過、零退化；對照 `HEAD` 實測：`4P 0.5.100 run2` 第 12 盤 `396 ms / atk 20,416.7 → 321 ms / atk 81,729.2`、第 13 盤 `4C / atk 11,200.0 → 5C / atk 27,250.0`、`Reported single spinner stage take=0/2` 由 `goals-unmet (4/5)` 提升為 `Solved (5/5)`、`Stage double-spinner L` 由 `112 ms → 51 ms`、`Magnard B5` 由 `408/205 ms → 152/85 ms`。
- Windows 與 macOS 建置及測試詳見本頁 0.5.103 交付紀錄。真機的功耗、掉幀及限時表現待驗。

## 2026-12-22　0.5.101 4P 長連供珠補搜、低血四心聯合引導與形狀保留四心（已交付）

- [CI #300](https://github.com/hugotang/padcheaper/actions/runs/50959079148) 第 1 次以 `0526804a5cb6c14b5663d90c9da71edd2b79fd1a` 通過完整 native／Session／solver、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章、瀏覽器及四輪 Simulator UI（`ui_tests=full`）。已查看 overlay 與 legacy 的入口及進行中四張截圖，配對入口、三項設定、等待 HOLD 及停止按鈕均可辨識。[版本說明](release-0.5.101.md) · [驗證收據](../research/verification-0.5.101.json)
- 註：前兩次 [CI #298](https://github.com/hugotang/padcheaper/actions/runs/50650745576)（`5faccdc`）與 [CI #299](https://github.com/hugotang/padcheaper/actions/runs/50653635294)（`bd5a296`）在較慢的 `macos-26` Runner 上，run 2 第 6／13 盤於 `396 ms` 內因主搜尋未預留補搜預算、以及 `beam=512` 補搜耗盡深度餘裕而逾時。已於 `bd5a296` 與 `0526804` 調整為：對具供珠色的 8 連以上目標於半程讓出剩餘預算，補搜先執行低開銷的 `beam=128` 橫排模板補搜、未達標再執行完整 `options.beam` 的供珠色長連補搜，並於 `preferHeartFour` 聯合搜尋加補 `joint.guideHeartMatch = true` 備援；Windows 全套件 0 退化且 macOS CI #300 全數通過（run 2 第 6 盤 `5C / L8 / 48st`、第 12 盤 `5C / h4=1 / L9 / 34st`、第 13 盤 `4C / h4=1 / L8 / 39st`）。
- 新不可變交付 `E:\ipa\PADCheaper-0.5.101-orbs` 已回讀核對 578 份檔案雜湊、579 個 ZIP 項目及前版 0.5.100 交付目錄關鍵檔案（`PADCheaper.dylib`、`PACKAGE_SHA256SUMS`、`verification.json`）未變動。dylib SHA-256 為 `747e2ba3cb631a0100ebd4ba7e6c20ecacb1f96c70dae5e2b659aac24246b768`（13,380,832 bytes），ZIP SHA-256 為 `82f47f00017c9945a4e4c25e2e13579a49335333ec3904c92047244953a2c374`。`deviceVerified=false`，真機仍待核對長連補搜實盤命中率、低血四心實盤穩定度、形狀留心輸出，以及先前未觸發的第六格額外技能施放、type 176 固定圖案轉色與多人同步。
- 依 `0.5.100-orbs` 兩場真機實測紀錄（`8030/5` run 1 零敗北通關剩 90.92s；`8030/4` run 2 固定隊長アルバート `9006657` 共 13 盤，確認 Offer 2 正反門檻、13 盤完整保留、房主開戰與原生復活扣時歸零停機），修正 run 2 暴露的三項 Solver 缺口：
  1. **長連目標供珠橫排與供珠色補搜**（[PHOrbSolver.cpp](../src/PHOrbSolver.cpp)）：在 `Context` 新增 `matchSupplyColors` 記錄無轉轉盤／無取色下庫存達標（`count >= goal.length`）的珠色；對存在供珠色 8 連目標預留半程預算，當主搜尋未達標（`!met()`）且未啟用 `longMatchColors` 補搜時，先以 `beam=128` 補跑一次 `{PHOrbGoalRow, suppliedLinkColors, 1, 0}` 橫排模板補搜，若仍未達標再以完整 `options.beam` 執行單次評估的供珠色長連補搜，不改動一般主搜尋與 8P 評估規則。實錄 run 2 第 6 盤（`[8火,3水,5木,4光,3暗,7心]`）由原本 168 ms `goals-unmet` 修正為 `status=0 / firstCombo=5 / link=8 / 48 steps`（396 ms 內，雙平台通過）。
  2. **低血量四心聯合搜尋不受 `heartMatches >= 2` 門檻限制**（[PHOrbSolver.cpp](../src/PHOrbSolver.cpp)）：在 `preferHeartFour && missingHeartGroup()` 階段，先以 `{PHOrbGoalFour, 32, 1, 0}`（`firstWaveHearts=true`、`beam=128`）進行全起點聯合搜尋（`heartMatches < 2` 時以 `PHOrbMaxGoals` 兼顧隊長條件與四心），若仍缺四心且尚有餘時再補跑一次 `joint.guideHeartMatch = true` 與既有純心起點 `guided` 備援。實錄 run 2 第 13 盤（HP 794/10000、`[8火,5水,4木,4光,3暗,6心]`）由 `heartFours=0` 修正為 `status=0 / firstCombo=4 / heartFour=1 / link=8 / 39 steps`。
  3. **保留四心套用至全部 `AttackAlternatives` 形狀分支並調整長連首方向預算**（[PHOrbAttackAlternatives.inc](../src/PHOrbAttackAlternatives.inc)、[PHOrbSolver.cpp](../src/PHOrbSolver.cpp)）：`preferHeartFour && retained.heartFours > 0` 時，將 `{PHOrbGoalFour, 32, 1, 0}`（`firstWaveHearts=true`）配對至所有攻擊替代方向（含 `longMatchShape` 如 3×3 方塊與橫排，不再只限 `comboRefinement`）；並於 `AttackAlternatives` 給予首個 `longMatchShape` 最多一半剩餘時間，且當已保留路徑超過步數上限 3/4 時縮減延續種子比例為 1/4。實錄 run 2 第 12 盤（HP 2920、`[4火,2水,9木,2光,8暗,5心]`）維持 `heartFour=1` 並由 `4C / atk 14,736.5` 提升至 `5C / atk 20,416.7`。
- 新增回歸案例於 [orb_attack_alternatives_tests.inc](../tests/orb_attack_alternatives_tests.inc)（run 2 第 12 盤長連形狀保留四心篩選）與 [orb_four_heart_solver_tests.inc](../tests/orb_four_heart_solver_tests.inc)（run 2 第 6／12／13 盤完整重播驗證）。
- 備註：4P 傷害吸收對策技（type `173`）目前原生已讀取 `enemyEffects`／`playerBypass` 且 4P 技能解碼已支援 type `173`，但依 `AGENTS.md` 既有邊界（4P 自動開技僅授權隊長轉色補救與固定／百分比回血），[PHOrbFourSession.inc](../src/PHOrbFourSession.inc) 仍將 type `173` 歸類為 `support-only` 不自動施放；若需擴充至 4P 傷害吸收對策技，須先明確授權。

## 2026-12-20　0.5.100 4P Offer 2 提前收尾、首消替代搜尋與結算歸檔（已交付）

- [CI #297](https://github.com/hugotang/padcheaper/actions/runs/50616783422) 第 1 次以 `f164c3e2154ca07d3df0808e5b5bdd765d99e8cc` 通過完整 native／Session／solver、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章、瀏覽器及四輪 Simulator UI（`ui_tests=full`）。已查看 overlay 與 legacy 的入口及進行中四張截圖，配對入口、三項設定、等待 HOLD 及停止按鈕均可辨識。[版本說明](release-0.5.100.md) · [驗證收據](../research/verification-0.5.100.json)
- 註：前一次 [CI #296](https://github.com/hugotang/padcheaper/actions/runs/50616403435)（`a33df57`）於 `four_revival_session_tests.inc` 的 15 盤參考案例因舊斷言假設 8 盤上限會擠掉第 1 盤而失敗；已隨 16 盤上限改為核對 15 盤完整保留（並在 34 盤案例核對第 19..34 盤捲動淘汰與第 34 盤歸檔），隨即於 CI #297 全數通過。
- 新不可變交付 `E:\ipa\PADCheaper-0.5.100-orbs` 已回讀核對 577 份檔案雜湊、578 個 ZIP 項目及前版 0.5.99 交付雜湊未變動。dylib SHA-256 為 `277afd6c2fe0e800dd7696fb4f9d756b3e44eccfe892973fb555dfd99a93980b`（13,380,832 bytes），ZIP SHA-256 為 `940eacc50453251149aed430a8baced995630c385031acc82a1fe49d0ba25cc9`。`deviceVerified=false`，真機仍待核對 Offer 2 提前選滿 4 人之原生 OK／確認流程、第六格額外技能實際施放、type 176 固定圖案開技、敗北復活後短倒數路線及多人同步。
- 依 0.5.99 兩場 `8030/3`（固定隊長グラビス `9012803`、run 2 共 9 盤與 run 3 共 10 盤、皆零敗北通關）真機診斷紀錄修正三項缺口：
  1. **Offer 2 選滿 3 人改採高門檻提前收尾**（[PHFourPolicy.h](../src/PHFourPolicy.h)）：移除 `offerIndex == 1 && selected == 3` 的無條件 `-2` 換批上限，改以邊際增益門檻 `2.5`（或補齊隊長必要 provider／三色以上隊伍補滿四色覆蓋）決定是否在第二批直接選滿 4 人進入原生 OK／確認視窗；低於門檻仍換批至第三批。重播 run 3 第二批可保留第二張 CD5 20% 回血 `10002238`（`+3.74`），run 2 第二批可保留 CD5 六色洗版 `10002594`（`+2.60`），既有ダイン與アルバート三批案例維持原選擇。
  2. **4P 攻擊替代搜尋首消 Combo 保護與一般隊長精煉**（[PHOrbAttackAlternatives.inc](../src/PHOrbAttackAlternatives.inc)、[PHOrbSolver.cpp](../src/PHOrbSolver.cpp)）：
     - 在 `preferFirstWaveCombos && !preferLongMatchAttack` 下放寬 `comboRefinement` 至所有無轉轉盤 4P 盤面（不限精確珠數或 `preferHeartRecovery`），並於 `preferHeartFour` 已達標時一併保留首消四心目標與四心後的 Combo 上限。
     - 一般形狀替代方向（非 `comboRefinement`）於篩選與啟動前帶入 `minimumFirstWaveCombos = retained.firstWaveCombos`，直接略過會降低首消 Combo 上限的無效形狀（例如 7 木盤面的木橫排／木 T），避免將 70%–83% 預算耗於不可能翻盤的替代方向。實盤對照 run 3 第 10 盤由 `335 ms / altPasses 2 / altImp 0` 降至 `203 ms / altPasses 1 / altImp 1` 且輸出提升（`32578.1 → 33099.0`）；run 3 第 9 盤輸出同步提升（`24744.8 → 25057.3`）。
  3. **4P 結算歸檔致勝末盤、擴充 `boardHistory` 上限與精簡 `lastRun` 文字輸出**（[PHFourSession.mm](../src/PHFourSession.mm)、[PHRuntime.m](../src/PHRuntime.m)）：
     - `PHOrbBattleEnded`／`multiplayer.finished` 結算前補呼叫 `[self archiveBoard]`，將致勝末盤寫入 `boardHistory` 與 `skillHistory`；並將 `boardHistory` 滾動上限由 8 盤擴充至 16 盤，涵蓋一般 9–12 盤 4P 完整對局。
     - 保留 `PHFourSession.snapshot[@"lastRun"]` 完整不可變結構不變；於 [PHRuntime.m](../src/PHRuntime.m) 輸出文字診斷時，若場次已結束且 `lastRun` 與頂層欄位完全相同，則以 `{"sameAsCurrent": true, "runID": ..., "phase": ...}` 避免整包 JSON 重複兩倍體積。
- Windows 本機可攜回歸（`ios/tools/windows-tests.sh`）、202 項 C++17 選員／補救政策測試與九組 Python／JavaScript 套件全部通過，Coral B4／B5 於雙平台皆獨立驗證 24 條路徑／144 個相位。

## 2026-12-20　0.5.99 4P 六格主動技、外周轉色、短倒數與 Solver 審查修正（已交付）

- [CI #295](https://github.com/hugotang/padcheaper/actions/runs/50602699434) 第 1 次以 `971a582fe8f48fa584b165d14abbdc4fcb88f76c` 通過完整 native／Session／solver、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章、瀏覽器及四輪 Simulator UI（`ui_tests=full`）。已查看 overlay 與 legacy 的入口及進行中四張截圖，配對入口、三項設定、等待 HOLD 及停止按鈕均可辨識。[版本說明](release-0.5.99.md) · [驗證收據](../research/verification-0.5.99.json)
- Windows 本機可攜回歸（`ios/tools/windows-tests.sh`）與九組 Python／JavaScript 套件全部通過，Coral B4／B5 於雙平台皆獨立驗證 24 條路徑／144 個相位。
- 新不可變交付 `E:\ipa\PADCheaper-0.5.99-orbs` 已回讀核對 577 份檔案雜湊、578 個 ZIP 項目及前版 0.5.98 交付雜湊未變動。dylib SHA-256 為 `5fb63b7f9ad9842c5fe63531d12bcce886b6c2b3ff396857f0f690d6f5a3dbab`（13,380,832 bytes），ZIP SHA-256 為 `a3b48a8b024f53ae2b9752bffb69af484e7e67c9989593ae6a72b70853700939`。`deviceVerified=false`，真機仍待核對隊長與第六格充能、敵技結算後施放、實際轉色與 HP、短倒數放珠及多人同步。

### 2026-12-20　Solver 審查修正與結構整理（已隨 0.5.99 交付）

- 修正 `PHOrbSolver.cpp`、`PHOrbModel.c`、`PHOrbSixFourGuide.inc`、`PHOrbAttackAlternatives.inc`、`PHOrbAssistFishing.inc` 與 `PHOrbTimedFishing.inc` 審查發現的正確性與一致度缺陷：
  1. `PHOrbSolve` 提早中斷檢查（`targetColors && missingRecoveryFour()`）補上 `!noContacts && !scoring.guideHeartMatch`，避免 `noContacts` 備援搜尋在首顆候選即被中止。
  2. 單次取色於 `PHOrbSolve` 追蹤 `Node::locked` 並在 `PHOrbReplay` 禁止將鎖珠移入或留在 `fishCell`，避免 `fishCell` 凍結為靜態珠而使求路與重播評估不一致。
  3. 轉轉盤形狀補搜更改 `borderRepairWeight` 或 `stableHints` 時同步啟用 `alternateShapeHints`，避免放寬引導權重墊高未達標分數而蓋過原候選。
  4. `AttackAlternatives` 與回復四消／長連補搜的衍生 `MakeContext` 呼叫改以 `DerivedCascadeShapes` 保留驗證無天降的 `cascadeShapes` 設定；`comboRefinement` 改用 `firstWaveComboUpper`。
  5. `SixFourGuide::color` 於膠帶隔絕或供珠不足時略過不可達模板，不再以低距離權重誤導。
  6. `PHOrbPlanFishing` 補齊 `ActivityValid`／`FixedBoardValid` 與參數傳遞；多次取色補搜於 `heartPending` 納入 `allowPoisonWithHeartFour`；離線計時取色列舉略過 `take == leave` 空交換。
- 結構整理：於 [PHOrbSolver.cpp](../src/PHOrbSolver.cpp) 與 [PHOrbAttackAlternatives.inc](../src/PHOrbAttackAlternatives.inc) 抽出 `MakeContextFromOptions`、`MakeDerivedContext` 與具名 `SearchPass` 結構取代 11 參數 `search` lambda 與重複的 12 參數 `MakeContext` 呼叫，並由 `search()` 自動比對形狀引導權重差異以強制套用原盤評分，不改變任何外部 API 與搜尋語意。
- 新增白箱與公開回歸案例於 [orb_shape_guidance_tests.cpp](../tests/orb_shape_guidance_tests.cpp) 與 [orb_solver_tests.cpp](../tests/orb_solver_tests.cpp)，皆已通過 Windows 本機可攜回歸與 macOS [CI #295](https://github.com/hugotang/padcheaper/actions/runs/50602699434)（含 ASan／UBSan）。

### 2026-12-15　0.5.99 4P 六格主動技、外周轉色與短倒數（已隨 0.5.99 交付）

- [CI #293](https://github.com/hugotang/padcheaper/actions/runs/49502618104) 的 `0d87423` 通過 4P、求路、ASan／UBSan 及 Orb native，Orb Session 的求路統計總數檢查失敗，該次略過 iPhoneOS 編譯。原檢查合併多個欄位，日誌未列出失配欄位。核對程式發現 `fishingRetries` 僅累計單次取色的重試，多次取色在同一輪重試的各格共用時限，逐筆有 `soloRetry` 卻未列入總數。改為依所有候選的取色請求及重試標記累計，另列重試次數與耗時檢查，待完整複驗。[統計來源](../src/PHOrbSession.mm) · [Session 回歸](../tests/orb_search_attempt_session_tests.inc)
- 手機附件 `Pasted text.txt` 的 SHA-256 為 `63bd441483f7ac6f3b8b1a7696fd365198cf531ae09a219bd00966ff60c8ba76`。第 572 行為 0.5.98、schema 14、run 1、8030／4，固定隊長妖精王アルバート `9006657`。12 盤共 3 次原生判定及 3 次確認，第 5、10 盤為 `43746`，第 7 盤為 `43558`，三次皆有實盤重讀與放手回報。第 303、304、308 行的 `leaderContext` 記錄第六格選擇與資料列 `10000041`、本體 catalog `10000000`、參數首字 `1`、主動技 `45539`（CD12，火暗心洗版）及隊長技 `0`。舊候選清單只有中間四格，隊長和第六格的逐盤充能未知。
- 本場 Auto 在敵方結算後評估固定隊長、四名已選隊員及本機第六格。第六格以專屬資料列、技能、來源格和本體 catalog 核對身分，攻擊、覺醒及隊長條件仍取自前五格。第六格充能或技能階段讀取失敗時只略過該技能，記錄 `skill-state-unavailable`。開技前後重讀來源與本機窗口，phase 22 只觀察，須收到相符的格位、本體、技能、來源及使用次數加一，動畫結束後再重讀實盤。六格的轉色與回血合計每盤一次原生嘗試。[原生資料](../src/PHOrbFourNative.inc) · [施放與回報](../src/PHOrbFourNativeMethods.inc) · [選技](../src/PHOrbFourSession.inc)
- 隊長技 `43618` 需要任意色八連與 4 Combo。第 8 盤等敵技約 3.365 秒，火水木光暗心各 `3/7/4/3/7/6`，第 9 盤為 `7/4/5/6/4/4`。若隊長 `43628` 已充滿且無鎖，生成九木後分別可有 13、14 木。兩盤第 3 格 `46322` 均為 6／6，舊版因 type 176 略過。新來源按 6×5 的五列遮罩逐格推算，外周共 18 個光珠目標，保留鎖珠，先解鎖則可覆蓋。隨機洗版後的位置未知時略過後續圖案。第 5、8、9 盤案例採實錄珠量與合成排列，假設不同充能，另設第 9 盤外周技也差一回合時由 `45539` 接手。ダイン的 `52011` 生成 15 光、15 心，只能保留五消攻擊，原盤可達三攻色減傷時不選它。[珠量評估](../src/PHOrbFourRecovery.h) · [回歸案例](../tests/orb_four_recovery_session_tests.inc)
- 選員將固定隊長能用的轉色和回血計入隊伍。依各類技能效益由高至低計 100%、75%、其後各 25%，讓第二個來源可在隊長充能時接手。本場三批 15 人在手機上實選 `10004413、20004013、10003509、10002239`。以預設開關重播，新版依序選出 `20004013、10004413、10002236、10003747`，取得五攻色、外周轉光、CD5 回復 20% 與四心回復覺醒。首批外周轉光隊員的邊際分數為 3.15，包含約 1.29 分轉色效益。[選員評分](../src/PHFourPolicy.h) · [三批候選](../tests/four_recorded_draft_tests.inc)
- schema 15 記錄候選及施放來源的 `role`、`extraRecord`，分開記錄估計 HP 增量 `projectedHPGain` 和低 HP 選技效益 `healingBenefit`。第 5 盤 `43746` 用於轉色，HP 8,437 → 10,000，原預估為 0。按正常回復倍率及缺血上限，兩個欄位預期分別為 1,563 和 0。第 10 盤實際 HP 3,700 → 5,700。[整場技能歷程](../src/PHFourSession.mm)
- 第 12 盤原生復活後剩 1.426 秒，讀到新盤時剩 1.379 秒，generation 47 求路時剩 1.154846 秒、30 fps、移動時計 480 幀。原 Combo 備案分配 310 ms、實際搜尋記為 0 ms，步數上限 1，放珠路徑 `14 → 15`。本場 Auto 扣除起手 350 ms、放手餘量 400 ms 後，以可用時間四分之一限制共用搜尋預算，保留 50 ms 的最低門檻及至少一步的時間。代入實錄預估搜尋上限 101 ms，最多 4 步，實際出手仍核對原生時計與重播結果。[時間分配](../src/PHOrbSession.mm)
- 已靜態核對 JP 23.6.1／107553 的 18 處程式碼片段。Windows 從 `9beb68f` 匯出原始碼，核對 386 份求路相關檔案，通過 44 項選員、151 項補救政策、求路與模型、形狀引導、一般 O2 API 及九組 Python 和 JavaScript 測試。ダイン依序選出 `10002239、10002393、10005991、10002237`，兩組隊伍均湊齊五攻色。另抽取 Session 的統計分支，將字典讀取換成相同欄位的 C++ 結構，以七筆合成紀錄驗得取色重試 3 次，普通求路另計搜尋 5 輪、回溯 3 次。
- Windows 以實錄珠量、合成珠位和假設充能執行六格選技。第 5 盤選 `43746`，預估 HP 增量 1,563、回復效益 0。第 8 盤假設隊長 6／6 時選 `43628`。第 9 盤假設隊長 5／6 時選實錄已充滿的 `46322`，將其充能也降為 5／6，則選第六格的 `45539`。四例均假設第六格 12／12。真機待驗隊長與第六格充能、敵技結算後施放、實際轉色與 HP、短倒數放珠及多人同步。[原生案例](../tests/orb_four_recovery_native_tests.inc) · [效果案例](../tests/orb_four_recovery_policy_tests.inc)

## 2026-12-15　0.5.98 4P ダイン選員與技能紀錄（已交付）

- [CI #292](https://github.com/hugotang/padcheaper/actions/runs/49478774612) 第 1 次以 `b64eedbc4f13a79485b6ae3f1c9227b31076ecc2` 通過 native／Profiles／Session／solver、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章、瀏覽器及四輪 Simulator UI。已查看 scene 和 legacy 的四張截圖，配對入口、三項設定、等待 HOLD 及停止按鈕均可辨識。[版本說明](release-0.5.98.md) · [驗證收據](../research/verification-0.5.98.json)
- `E:\ipa\PADCheaper-0.5.98-orbs` 已回讀核對 659 份檔案雜湊、660 個 ZIP 項目、1,418 個本機連結及前版 0.5.97 的交付雜湊。ZIP SHA-256 為 `d9c44126e2ca5d784bec71b9a3faf64e7fc9cfb483a4926af439f7ed98833714`。

### 0.5.97 手機紀錄及 0.5.98 選員與開技案例

- 手機附件 `Pasted text.txt` 的 SHA-256 為 `72adf0e02980d63162b35af4d00ad95fcd19261def407277eb260490d65f4bf7`。第 582 行為 0.5.97、schema 13、run 1、8030／2、固定ダイン `9014198`。13 盤共 1 次原生技能判定、1 次確認。第 7、12 盤均觀察到 phase 8 及結算，分別在 1.268、3.096 秒後重讀，前者盤面改變、後者 HP 改變。第 10 盤開技的三次檢查都讀到敵方待行動遮罩 0、結算完畢，`43746` 充能 5／5，實際 HP 4,682 → 6,682，技能回報及重讀後完成 40 步放珠。仍需同盤先等待敵技再開技的真機紀錄。
- 第 318 行保留第 11–13 盤（generation 30／35／37）。逐步重播 24／35／22 步均符合 `predictedBoard`，首消各 7 Combo，唯一五消依序為光 T、暗 T、光 T，均達三攻色。心珠分組為 4＋3、無（盤上僅一心）、3。第 313 行的最後一盤 HP 1,890，`43746` 充能 3／5，`52015` 轉火會讓頂排一心消失且隊長珠量條件原已足夠。`36050` 解除雙吸收，`36048` 半減兼光屬增傷。第 13 盤放手後原生敗北，phase 33 → 26 → 27 → 0，復活序號 0 → 1，剩餘 14.07 秒扣至 0。日誌的放手後讀取只含操作狀態，實際心珠回復量未知。
- 三批實選ペルセポネ、ワインベア、ポロネ、イザナミ。末批イザナミ光水 L 和十字原各得 4 分，總分 9.33，另有 20% 回復兼火心轉木的アルテミス得 3.54 分。恰好五消且隊長未另指定 L 或十字時，現在按隊員相符屬性佔可選顏色的比例計入最強一種形狀。多色洗版沿用戰鬥端每色三顆的保守估算，恰好消除四顆或以上時只計入手動洗版效益。按本場 15 名候選、預設開關與逐批 HOLD 手算，預期首批保留ペルセポネ、イズン＆イズーナ，第二批以ポロネ補火，最後選アルテミス，兼有五攻色、四心覺醒及兩個 CD5 回復技。[選員評分](../src/PHFourPolicy.h) · [三批候選](../tests/four_recorded_draft_tests.inc)
- 技能案例對照原隊與上述預期隊伍。第 10 盤只保留珠量，依火水木光暗心 `5/4/4/7/3/7` 合成排列，預期有有效四心時先留技。第 13 盤採原始 30 格，若 `43740` 已充滿且 `43746` 仍為 3／5，火心轉木後珠量為 `0/6/13/6/5/0`，預計可回 2,000 且保有五消與三攻色。兩盤各自設定原紀錄的 HP，換隊後實際開技、充能及存活結果待真機確認。
- schema 14 的選員紀錄加入恰好消除數及攻色條件。技能紀錄保留選定來源的盤面預估 `projectedTier` 與轉色效益 `benefitTier`，第 10 盤應為 2 與 0。已識別的純輔助技 `36050` 會標為 `support-only`。`skillHistory` 保存原生可用性判定前後的敵方狀態，方便查閱已移出最後八盤的技能。轉色與回血共用每盤一次原生嘗試。[技能判定](../src/PHOrbFourSession.inc) · [本場紀錄](../src/PHFourSession.mm)
- Windows 實跑選員 37 項、補救政策 140 項均通過。三批 15 人依序選出 `10002239`、`10002393`、`10005991`、`10002237`，每次選擇的邊際分數為 20,004.25、4.14、2.28、3.54。可攜 solver／模型、形狀引導、O2 API、九組 Python／JavaScript 測試通過。Windows 和 macOS 的 Coral B4、B5 每層各驗證 24 條路徑、144 相位。真機待驗收選員順序、有效四心、回血技交替、敵技後開技與多人同步。[技能案例](../tests/orb_four_recovery_session_tests.inc) · [歷程案例](../tests/four_session_tests.mm)

### ダイン第 11 盤的回復評分

- [CI #291](https://github.com/hugotang/padcheaper/actions/runs/49476364920) 的 `7857e66` 通過 4P Session 和 native，求路回歸在第 11 盤失敗。396 ms 內的 32 步路徑符合恰好五消和三攻色，首消 6 Combo、兩組三心，回復評分為 `(6+2)×(6+3)=72`，低於實錄的 80。[原盤測試](../tests/orb_four_heart_solver_tests.inc)
- 低血量普通心群回復與首消 Combo 一起補搜、盤上至少六心且仍可回溯時，第一輪每層最多保留 64 條路徑，讓中段回溯有時間以 256 條候選繼續搜尋。放珠仍按原隊長條件、危險珠及回復評分選擇，共用 48 步、最多兩次回溯及原時限。[求路器](../src/PHOrbSolver.cpp)
- Windows 以第 11 盤交替比較修正前後，每個時限各五次，獨立重播全部 60 條路徑。100、156、196、260、330、396 ms 下達到 80 的次數，修正前各為 1、0、3、5、5、5，修正後各為 4、4、5、5、5、5。
- 完整套件的第 10–12 盤逐步重播均達隊長要求。Windows 首消為 7／7／7 Combo，回復評分 40／80／60。macOS 首消為 7／7／6 Combo，回復評分 40／80／54。第 11 盤兩邊都以 40 步消除兩組三心，Windows 用時 350 ms，macOS 用時 396 ms。另核對妖精王第 13 盤，macOS 完整條件與攻擊備案在 306 ms 內分別首消 4、6 Combo，皆有火八連橫排和三心。

## 2026-12-15　0.5.97 4P 妖精王的開技時機、選員與八連求路（已交付）

- [CI #290](https://github.com/hugotang/padcheaper/actions/runs/49464738142) 第 1 次以 `9eca992b22d5c177007ecb46463d6507b601239a` 通過 macOS native／Session／solver、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章、瀏覽器和完整四輪 Simulator UI。已查看 scene／legacy 的入口及進行中畫面。4P 配對、三項技能及備案設定、HOLD 狀態與停止按鈕可辨識。[版本說明](release-0.5.97.md) · [驗證收據](../research/verification-0.5.97.json)
- 第 13 盤 macOS 在 306 ms、48 步內找到完整條件 31 步、首消 4 Combo，攻擊備案 45 步、首消 6 Combo，逐步獨立重播皆有火八連橫排及三心。Windows 與 macOS 的 Coral B4／B5 每層各驗證 24 條路徑、144 個相位。
- 新交付 `E:\ipa\PADCheaper-0.5.97-orbs` 已核對 658 份檔案雜湊、659 個 ZIP 項目、1,410 個本機連結及 0.5.96 的交付雜湊。ZIP SHA-256 為 `3575099c19e99528445c69ebd134436592e81605eea60b83a3f0c7e457f9ef0d`。真機仍待核對敵技結算後開技、轉版後放珠、實際 HP 變化及多人同步。

### 第 13 盤 CI 失敗與修正

- [CI #289](https://github.com/hugotang/padcheaper/actions/runs/49462490732) 的 `6389eb6` 通過 4P Session 和 native。第 13 盤完整條件與攻擊備案在 306 ms 都找到火八連橫排，分別首消 6、5 Combo，兩條路徑都把三心分隔在橫排兩側。兩次心珠引導結束時仍未消心，求路測試失敗。
- 修正後，重建長橫排與三心時先按心珠距離從全部合法起點搜尋，每層最多保留 64 條候選，再用剩餘時間按原寬度改善結果。兩段共用原期限並按原目標核對放珠。Windows 可攜套件通過。原盤兩種目標各跑五次，完整條件 41 步、5 Combo，攻擊備案 45 步、6 Combo。另測水平翻轉、垂直翻轉、旋轉 180 度及原盤縮短至 100 ms，合計 18 條路徑經獨立重播皆有火八連橫排及三心。[求路器](../src/PHOrbSolver.cpp) · [第 13 盤驗收](../tests/orb_four_heart_solver_tests.inc)

### 0.5.96 手機紀錄及 0.5.97 第一版來源

- 手機附件 `Pasted text.txt` 的 SHA-256 為 `a85ec6841d8aa87fa83ef9403341379bf4d335aa54fa64271652088ea7d8db00`。第 715 行為 0.5.96、schema 12、run 1、8030／4、固定隊長妖精王アルバート `9006657`。14 盤共 1 次原生可用性判定、1 次精確技能回報。只保留第 7–14 盤，這八盤皆無嘗試，第 712 行一般技能歷程為空。`46319` 是唯一可自動補條件的技能，第 7、8 盤充能 2／4、3／4。可推測前六盤用過它，確切盤號及與敵技的先後順序已無逐盤紀錄。第 14 盤放珠後原生敗北，剩餘 19.90 秒，復活序號 0→1、扣時歸零。
- 第 7 盤 phase 2 提交，約 0.001 秒後進 phase 8，3.053 秒才重新讀盤。舊版在敵方行動前判斷技能，恢復後只重新求路。用 IDA MCP 核對 JP 23.6.1／107553，`0x10060DDC0` 呼叫 `0x100562870` 判斷普通敵人的存活旗標、行動倒數與阻擋狀態，先進 phase 8 執行敵方動作。返回 phase 2 仍須在 `0x10060E194` 檢查 `impl+601616`，完成結算才可開技。已核對相符執行檔的 39 段敵方調度與 16 段技能校驗碼。[原生讀取](../src/PHOrbSkills.inc) · [開技檢查](../src/PHOrbFourNativeMethods.inc)
- 本場 Auto 在第一步前遇到敵人即將行動、動畫或尚待結算時，取消舊求路並保留原場次、回合、隊員、輸入、時鐘與期限。首次成對讀取及重新評估前再次出現敵方動作也會等待。恢復後重讀實際盤面、HP、隊長條件、隊員來源與充能。時機未知時略過技能，原生判定之後再驗一次，已嘗試過的盤只重算路徑。手動單次只轉珠。[交接](../src/PHOrbFourSession.inc) · [敵方動畫案例](../tests/orb_four_handoff_tests.inc) · [成對讀取案例](../tests/orb_four_wait_session_tests.inc)
- 原選 `10004740／10001346／10002393／10002392`。後三人的 `36062／36061／36060` 為雙屬增傷加隊員加速，原生效果 90／146，滿充能仍缺轉色與回血。舊評分把任一色八連當作各色均能充分發揮方形與橫排。新評分按可選顏色分攤，計入生成上限、洗版能否保證長連、冷卻與低 HP 回復，第一、第二、其餘回血技的相對權重為 100%／75%／25%。按三批 15 名候選及預設開關手算，預期依次選フレイヤ `10001346`、メタトロン `10004740`、アルテミス `10002237`、アポロン `10002238`。前兩人提供四心覺醒及光暗生成，後兩人各有 CD5、20% 回復兼轉色。[選人評分](../src/PHFourPolicy.h) · [三批候選](../tests/four_recorded_draft_tests.inc)
- 第 10、13 盤 HP 為 2,167、1,886／10,000。按原盤、無鎖及正常回復倍率推算，若 `43740` 或 `43743` 已充滿，可回 2,000 HP 並保留八連與 4 Combo 的珠量。`46319` 會讓其餘色合計最多剩兩顆。新來源在原盤求路失敗且 Combo 容量相同時，會比較新增的可攻擊八連色，低 HP 時保護原有三心或可預留的有效四心。其他修正包括跳過技能選擇已被覆蓋的隊員、只開回血也能在完整求路失敗後重新評估，以及核對回血兼轉色的實際 HP 增幅。每盤轉色與回血合計一次原生嘗試。[技能效益](../src/PHOrbFourRecovery.h) · [原盤推算](../tests/orb_four_recovery_policy_tests.inc) · [回血交接案例](../tests/orb_four_recovery_session_tests.inc)
- 第 447、451 行的第 13 盤，火水木光闇心各 `8/7/2/7/3/3`。generation 39 攻擊備案未達標，40 實際放珠為首消 8 Combo、最大火群 4 顆。獨立逐步核對另一條 37 步路徑，可得含橫排的火八連、光四、水三、心三，共首消 4 Combo。4P 長連搜尋現在只追蹤珠量足夠的顏色，按連通珠數與實際消除群評估進度，在原有四個輸出方向及時限內提前試一次合適的形狀。回歸從原盤獨立求路，完整與攻擊目標均採用有紀錄的攻擊階段 306 ms、48 步、beam 512。原完整階段時限未保留，37 步解只作可行性對照。[搜尋](../src/PHOrbSolver.cpp) · [原盤與兩條路徑](../tests/orb_four_heart_solver_tests.inc)
- schema 13 的 `skillHistory` 獨立保存首次及最近 31 次技能紀錄，超額計入 `skillHistoryDropped`。`seconds` 從本場開始計，`boardEvents.seconds` 從本盤第一次提交計。`enemyWait`、`resubmitted`、原生判定與啟動、技能回報、HP 前後、讀盤、放手及復活序號可交叉比對，快速停止也會讀取已完成的放手回報。[本場紀錄](../src/PHFourSession.mm) · [紀錄案例](../tests/four_session_tests.mm)
- 第一次 Windows 原盤測試兩層都找到火八連橫排和首消 5 Combo，均漏消三心。若保留的長連橫排缺三心，現在會在原回血搜尋時限內從所有合法起點一起搜尋橫排和心珠，依原隊長條件重新評分。第二次完整條件 41 步、攻擊備案 40 步，均在 306 ms 內得到首消火八連橫排、三心與 5 Combo。[共同引導](../src/PHOrbAttackAlternatives.inc)
- `6389eb6` 的 Windows 選員 28 項、補技 140 項、可攜 solver／模型、形狀引導、普通 O2 API 檢查、Coral B4／B5、九組 Python／JavaScript 測試通過。三批實際選擇與上方推算相符。

## 2026-12-13　0.5.96 編譯測試完成並交付

- Solver 將盤內總 Combo 與首消 Combo 下限分開保存、估算、重播及診斷；普通單一 Combo 搜尋未達標時，才在原期限、步數及 beam 內進行有限多樣性回搜。九／六珠組、回復色、形狀、吸收與不同首消門檻案例均納入回歸。雙方格指引仍只作搜尋提示，不作可行性證明。
- CI #288 attempt 2 以來源 `27d19f38fbd0fb3e72f0bb974f8f4531baafa679` 通過 macOS native／Session／solver、ASan／UBSan、arm64 iPhoneOS 編譯與嚴格簽章、瀏覽器及完整四輪 Simulator UI。[CI #288](https://github.com/hugotang/padcheaper/actions/runs/49104019809) · [驗證收據](../research/verification-0.5.96.json)
- 同一 CI 獨立驗證 Coral B4／B5 各 24 條路徑、144 個 spinner phase，全部重播成功。attempt 1 在 Simulator probe 尚未到達 `done` 前失敗；保留該失敗證據，attempt 2 的成功 artifacts 才作為交付來源。
- 已查看 attempt 2 的手機版入口／進行中截圖；本批不改 UI。4P 說明區資訊偏密，需要捲動，但主要開始、停止及單次操作控制清楚，沒有阻擋本次驗收的版面問題。完整瀏覽器 UI 與四份 Simulator 報告均通過。
- 新不可變交付 `E:\ipa\PADCheaper-0.5.96-orbs` 與 ZIP 共核對 638 份檔案雜湊、639 個 ZIP 項目，ZIP SHA-256 為 `f317fc64780621739fb2cc5202dc8c5415d30ee2c3c7312fe70b64ed9cf639ed`。0.5.95 交付保持不變；CI 維持手動觸發。
- `deviceVerified=false`。真機路徑品質、實際輸入時序與戰鬥效果仍待裝置驗收。

## 2026-12-13　solver 缺口補強來源與前次 CI

- 搜尋的規劃、合成、庫存上限、候選排序、路徑重播及 Session 診斷均分開處理盤內總 Combo 和首消 Combo 下限。必要首消形狀會先佔組數；允許後續消除的形狀不會誤算作首消容量。
- 未達單一普通 Combo 目標時，回搜沿用原 beam、步數與截止時間；主要搜尋視條件預留約 5% 時限。雙方格作為排序方向而不是可行性證明。
- 早期已記錄不同首消／總 Combo 門檻、Exact 九／六珠組、回復珠色及形狀＋吸收案例。generation93 門檻斷言移至相符盤面後通過；Windows 可攜 solver／model 與 Playwright 編隊及回放頁面亦完成。
- CI #286 在 Combo planning 測試停止：該案例沒有保存 Combo 條件，敵方吸收新增的 Combo 目標卻已由 `enemyComboFirstWave` 限定首消，舊斷言仍要求冗餘的 `minimumFirstWaveCombos` 欄位。後續改為驗證首消範圍及總 Combo 目標維持 5。
- CI #287 更新 solver 後，Session 測試沿用錯誤的舊契約：恢復路徑不應把普通 Combo 設為首消限制，而隊長 Combo 加算仍限首消。修正該測試契約後，CI #288 attempt 2 完成精確來源的完整驗收；以上兩次失敗均不作交付依據。

## 2026-12-10　0.5.95 編譯測試完成並交付

- Windows 可攜 solver、九組資料／模型與 4P policy 通過。macOS 完整 native／Session／solver、ASan／UBSan、iPhoneOS arm64 嚴格簽章、瀏覽器與四輪模擬器 UI 通過。來源 `cd45f8373cf1f300456c3d846d6e40dfee57c1a1`，第 1 次執行通過。[CI #285](https://github.com/hugotang/padcheaper/actions/runs/48357483758) · [版本說明](release-0.5.95.md)
- 妖精王第 6、7 盤都使用實錄珠數與隊員。Session 各選擇第 3 格 `43558` 一次，精確回報後讀到生效的 +3 Combo 並讀回實際提供給測試的新盤。另驗選員回血、來源／充能拒絕、心八連佔用四心珠量、跨盤技能次數與復活扣時剩 0.37 秒停止。
- 首次本機回歸找到水八連與兩組三心。修正後，若仍有兩組以上首消心卻欠四心，第二次引導可從所有合法起點一起搜尋隊長條件與四心。第 13 盤直接用原盤、396 ms／48 步／beam 512 求解。Windows 與 macOS 都用 47 步、396 ms 找到水八連、首消四心及 4 Combo。兩條路徑都用附件中的盤面逐步重建首消。
- 共用 solver 的八連庫存上限、形狀共用、六色單撈上限、獨立與共享轉轉相位，以及第二波心珠無法滿足首消回血的停止案例均已執行。另以三種尺寸的 12,318 組首消配置核對 Combo 上限，全部容許盤上可見的消除結果。兩個平台各自完成 Coral B4／B5 回放，各層 24 條路徑、144 個相位。
- CI #283 未交付。原生測試編譯時在匿名命名空間內載入 PHOrbFourRecovery.h，間接將 libc++ <numeric> 宣告置於錯誤的 std 命名空間。已將該標頭移到 PHOrbNative.mm 頂層。
- CI #284 未交付。ダイン第 10 盤在 396 ms 內只得 4 Combo，低於原紀錄 5 Combo。已將恰好珠數隊長的首消 Combo 搜尋提前，並縮窄這個可選搜尋方向的 beam。
- 交付目錄及 ZIP 已逐檔核對。共 655 份檔案雜湊、656 個 ZIP 項目與 1392 個包內文件連結。Windows API smoke 使用普通 O2，sanitizer 由 macOS 執行。[交付收據](../research/verification-0.5.95.json)
- `deviceVerified=false`。手機實際開技、洗版後新盤與放珠、HP 回復及多人同步仍待真機紀錄。下列日期保留兩批來源階段的紀錄。

## 2026-12-10　共用 solver 的 Combo 上限、首消回血與轉轉相位（來源完成，待編譯測試）

- 普通求路、單撈及多次撈珠現在用同一套珠量上限。6×5 各色為 `9/6/6/3/3/3` 時，單算三消有 10 Combo，保留任一色八連後最多 8。九顆火排成方形可以同時滿足八連、恰好九顆及方形三條目標。不同色的必要珠組分開預留，可共用的條件取較嚴者。達到庫存上限後，實際路徑仍須通過形狀、危險珠及放珠重播。[共用上限](../src/PHOrbInventory.h) · [兩張邊界盤](../tests/orb_inventory_solver_tests.inc)
- 光 T＋心四＋9 Combo 的舊實錄保留原目標。固定一顆換回的珠、逐個放手色序計算，六種單撈色的上限依火水木光闇心為 `6/7/6/7/7/6`。普通 Combo 和要保留形狀的 Combo 使用各自的驗收值。4P 缺色補技也以保留隊長珠組後的容量比較原盤與轉色盤，預留回血四心時會再檢查剩餘各色及所需 Combo。[單撈案例](../tests/orb_effect_session_tests.inc) · [4P 補技與四心案例](../tests/orb_four_recovery_policy_tests.inc)
- 單人耐久要求首消心時，缺色診斷與搜尋引導現在會標出只在第二波消除的心珠。同盤的一般顏色條款仍可採計後續消除。重試的進度比對、撈珠快取及路徑重播均核對 `firstWaveHearts`。新增受限盤面案例，讓首波只消火、第二波消水心，檢查水盾成立、首消缺心、沒有輸入。[搜尋引導](../tests/orb_color_spinner_guidance_tests.inc) · [耐久 Session](../tests/orb_required_cooldown_session_tests.inc)
- 普通轉轉、獨立取色格及離線限色放手共用跨相位評估。首消橫排、方形、長連及最大群逐色取最小值，後續消除波數取最大值。回歸盤包含只在取色格為火時成立的方形、橫排及十二連。多人撈珠仍限既有授權的 3P 手動單次。[相位合併](../src/PHOrbSolver.cpp) · [獨立取色格案例](../tests/orb_multi_fishing_tests.inc)
- 本批已做 C11／C++17 語法、回放工具 JavaScript 語法、來源差異及文件連結檢查。下一次「編譯測試」需執行普通與撈珠 solver、4P policy、Session、回放工具回歸並建置 iOS。手機驗收需比對妖精王第 6／7 盤同類缺色情況下 `43558` 的原生技能回報、洗版後的新盤與放珠結果。目前交付版本為 0.5.94。

## 2026-12-09　4P 妖精王選員與缺八連時的技能補救（來源完成，待編譯測試）

- 手機紀錄 `8831d8f0` 為 0.5.93、關卡 8030／4、run 1。妖精王アルバート `9006657` 的技能 `43618` 要求任一基本色八連及 4 Combo。本場完成 13 盤，保留的第 6–13 盤均有放珠回報，沒有原生開技嘗試紀錄。舊格式缺少前五盤的逐盤決策與全場技能計數。
- 第 6、7 盤各色最多 7 顆，火心洗版加 3 Combo 的 `43558` 皆已充滿 6／6，原判定卻是 `projectedTier=0`。30 格全盤只有火、心時至少一色有 15 顆。來源現在以剩餘珠可能出現的顏色計算「任一色至少八顆」的庫存下限，開技後仍以實際洗出的盤面求路。指定色、恰好珠數及不同攻擊色的條件各自檢查。補救與回血共用每盤一次嘗試。[技能庫存判定](../src/PHOrbFourRecovery.h)
- 三批各有一個回最大 HP 20% 的本體轉色技，分別是 `43746`、`43734`、`43743`。三者均已解析，卻因消耗了任一色八連遮罩中的兩色，得到 `healingSkillFit=0`。選員現在按每條隊長條件實際需要的顏色數評分。第 11 盤只有心珠達八顆，留四心就無法滿足八連。這種盤面會評估就緒的回血技。若隊上缺回血技，求路會保留八心連，並以普通心群與 Combo 評估回復量。[選員](../src/PHFourPolicy.h) · [三批回血候選案例](../tests/four_recorded_draft_tests.inc) · [開技與求路交接案例](../tests/orb_four_recovery_session_tests.inc)
- 第 13 盤 HP 1,427／10,000，四名隊員均已充好。`36062`、`36063` 是屬性攻擊提升加其他隊員加速，`43558` 是洗版加 Combo，`46319` 是吸收無效加光暗生成。四人都沒有直接回血技。盤上已有八水，實錄路徑首消八水、兩組三心、4 Combo。低 HP 檢查現在只會為已有足夠珠數的盤面選用有益回血技，同一盤實際求路失敗後可再評估轉色。四心引導會區分三連旁有可移入的心珠、仍需搬珠，以及四顆黏在大群內的情況。紀錄新增 `heartFourGuidePasses`，可與放珠時是否首消四心分別核對。[Session](../src/PHOrbFourSession.inc) · [四心引導案例](../tests/orb_shape_guidance_tests.cpp) · [原盤求解案例](../tests/orb_four_heart_solver_tests.inc)
- 放珠後出現原生敗北，序號 0→1，剩餘 30.40→0.37 秒。原紀錄將停止歸為 `revival-source-or-input-changed`。修正後，若同場、輸入、完成數、復活階段、序號及扣時相符，會記 `revival-insufficient-time` 並停止。schema 12 另記本場 `nativeSkillAttempts`（呼叫原生可用性判定）及 `confirmedSkills`（精確本體技回報）；詳細盤歷程淘汰後仍可查詢。[復活案例](../tests/four_revival_session_tests.inc) · [技能回報案例](../tests/orb_four_handoff_tests.inc)
- 本批只完成來源審查、C++ 語法、紀錄對照及文件檢查。待下次「編譯測試」執行原盤 396 ms／48 步／beam 512（水八連、首消四心及至少 4 Combo）、選員／技能／Session／復活回歸、Apple 建置與 CI。實機另驗選員、`43558` 的實際技能回報及新盤，回血技另核對實際 HP 增加。目前交付為 0.5.94。

## 2026-12-09　0.5.94 編譯測試完成並交付

- 本版低血量三心／普通心群回復、ダイン固定技能與 Combo／心群複合引導，由 [CI #282](https://github.com/hugotang/padcheaper/actions/runs/48252723491) 第 1 次以 `f7b8119f352a2212b38334a12faf08d7e7e563ee` 通過完整 native／Session／solver、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章。[版本範圍](release-0.5.94.md)
- Windows 可攜 solver／私有形狀／API smoke、九組資料模型及選員／補救 policy 通過；Windows／macOS Coral B4／B5 各 24 路線／144 相位、武裝回復與 Magnard B5 獨立回放通過。Windows API smoke 為普通 O2，sanitizer 證據來自 macOS。
- 三張實錄盤均從原盤開始求解，沒有已知路徑種子。原紀錄因子 32／80／40；Windows 為 7／7／6 Combo、心消 4／6／5 顆、因子 50／80／54。macOS 第 10 盤：7 Combo、4 心／1 組、因子 50；第 11 盤：7 Combo、6 心／2 組、因子 80；第 12 盤：6 Combo、5 心／1 組、因子 54。每盤各 396 ms／48 步／beam 512，最多兩次回溯，所有路徑獨立重建首消並確認恰好五連與三攻擊色。因子不是實際 HP 或存活證據。
- Session 已執行低 HP、多心、健康／未知 HP／手動單次隔離、無法改善時仍出手合格路線、HP 改變時在輸入前撤銷，以及固定技能解析回歸。普通心珠偏好不啟動技能。
- 首次 Windows 回歸第 11 盤只有 5 Combo、因子 64，低於原紀錄 80。保留失敗紀錄後，在既有最多四個可選方向內加入 Combo／心群引導，使用同一截止時間及既有最多兩次回溯改善路線；修正後完整套件通過，未放寬驗收值。
- CI #279、#280 在第 11 盤只取得 6 Combo、回復因子 72。修正重複評分並調整原時限內的搜尋時間分配後，#281 達到 80，其後在新 Session 案例發現第 28、29 格仍帶舊膠帶旗標。Windows 完整套件的來源為 `dd96916`，#282 的建置來源 `f7b8119` 補正了該測試資料。三次失敗的來源與日誌雜湊均收錄於驗證收據。
- `ui_tests=full`：瀏覽器與 scene／legacy 首次啟動／重開四輪通過，四張 4P 入口／進行中畫面已檢視。巴マミ × なぎさ六份模板逐檔保持原樣。
- 新交付 `E:\ipa\PADCheaper-0.5.94-orbs` 與 ZIP 已核對來源／attempt／GitHub digest、Mach-O arm64／iPhoneOS 15.0／簽章、655 份檔案雜湊、656 個 ZIP 項目及 1384 個本機文件連結。0.5.93 保持不變，CI 維持手動。[驗證收據](../research/verification-0.5.94.json)
- `deviceVerified=false`：手機實際選路、HP 回復及完整本場結果仍待驗。包內保留建置時文件快照，START-HERE／verification.json 記錄交付完成；下方保留來源階段歷史狀態。

## 2026-12-09　4P ダイン低血量普通心珠回復（來源完成，未編譯測試）

- 使用者提供 `1f972f73` 的 0.5.93 紀錄並要求「動手，好像這個隊長特別容易出錯」。本場為 run 2、完成 12 盤；累計 `completed=22` 包含前場。第 12 盤放手後原生敗北，剩餘 26.71 秒，復活序號 `0→1` 後時計歸零，停止原因為 `revival-clock-exhausted`。保留的三盤均有放手確認且符合隊長條件，未見缺色停止或輸入故障。[來源證據與待驗](../research/four-player-dain-hearts-20261209.json)
- 固定隊長 `9014198`【ダイヤK】の王者・ダイン（顯示編號 `14098`、來源圖鑑 `14198`）使用原生技能 `52001`：首批任一基本色恰好五顆的一組，加三個攻擊色。心五可滿足前項，但心珠不算攻擊色；六連不能替代恰好五連。紀錄已正確解析，普通版技能 `65153` 的光連／T 條件不能套入這個固定隊長。[固定技能資料](../data/fixed-leader-skills.json) · [解析回歸](../tests/orb_planning_tests.m)
- 第 10／11／12 盤出手前 HP 為 6,837／2,370／1,256（上限 10,000），盤上有 6／6／5 心，首消 5／7／7 Combo、心消 3／6／3 顆，全部沒有有效四心回復覺醒。原政策只有「恰好三心」或「有有效覺醒的四心」偏好，低 HP 多心落在空缺。現在本場 4P Auto、已知 HP 不高於 50%、一般 6×5 盤至少四心且無已確認有效四心持有者時，啟用普通心珠回復排序；有效四心與恰好三心保留各自政策。[盤面條件](../src/PHOrbFourRecovery.h)
- 符合必要目標的路線以 `(首消心珠顆數 + 首消心珠組數) × (首消 Combo + 3)` 比較普通回復因子，排在額外 Combo／輸出之前。此值是普通心群與 Combo 因子的 16 倍，不是 HP；不加入 RCV、強化珠、加 Combo、後續掉落或存活保證。危險珠、必要目標及原有傷害限制仍在偏好之前。搜尋沿用原預算，只在已有合格路線時用剩餘時間改善心群；找不到改善仍保留合格路線。出手前沿用 HP、有效覺醒及來源核對。[搜尋](../src/PHOrbSolver.cpp) · [Session](../src/PHOrbSession.mm)
- 新增 `fourPreferHeartRecovery`、`heartRecoveryGuidePasses`、`firstWaveHeartOrbs`、`heartRecoveryUnits` 及計分範圍診斷。新增案例涵蓋兩組三心與一組六心、必要條件優先、六連拒絕、心五與三攻擊色分開計算、後續心消不計首消、健康／未知 HP／手動單次隔離、無法改善時出手，以及 arming 前 HP 改變時停止；普通回復偏好不進入轉轉 planner。[排序案例](../tests/orb_four_ordinary_heart_tests.inc) · [Session 案例](../tests/orb_four_recovery_session_tests.inc)
- 三個實錄盤保留原盤、路徑、隊員輸出與 HP；正式求解從原盤開始，不把已知路徑作為種子。**尚未執行的驗收目標**：396 ms／48 步／beam 512 下全部保留恰好五連與三攻擊色；第 10 盤至少 5 Combo，第 11 盤回復因子至少 80，第 12 盤高於原來的 40。寫入案例不代表已達標。[原盤資料](../tests/orb_four_dain_fixture.h) · [待跑回歸](../tests/orb_four_heart_solver_tests.inc)
- 本批僅做 C／C++ `-fsyntax-only`、來源／JSON／文件連結檢查；Objective-C Session、實際 solver、完整測試套件、iPhoneOS、CI 及手機驗收均待新的「編譯測試」授權。先前 CI #278 不驗證本批；未調整版本、未建置或交付。

## 2026-12-08　4P Auto 低血量首消三心與四心搜尋

- 0.5.93 實機第 15 盤（generation 88）出手前 HP 2,711／10,000，盤上九火、三心。原始 24 步路徑為火 8 連、首消 5 Combo、零心消。從同一條路再走 12 步可達火 8 連、三心和首消 6 Combo。第 13、14 盤（generation 83、85）各有首消四心。第 15 盤放珠後，原生敗北時剩 17.8 秒，復活序號從 0 變成 1 後時計歸零，實機已記錄 `revival-clock-exhausted`。
- 本場 4P Auto 以準備完成後的盤面及 HP 決定偏好。HP 不高於 50%、可消盤面恰有三心時，必要條件與危險珠檢查排在首消三心之前。找到合格路線後，solver 可在同一截止時間內從已保留的路徑延伸，再從合法起點搜尋。候選只有在原本的放珠排序較佳時才會取代已保留路線。技能準備仍獨立檢查本場來源與就緒回報。[盤面條件](../src/PHOrbFourRecovery.h) · [搜尋](../src/PHOrbSolver.cpp)
- 三盤回歸使用原盤、HP、隊員覺醒與搜尋時限。第 15 盤要求 solver 自行在 396 ms、48 步、beam 512 內找到火 8 連、首消三心及至少 6 Combo。第 13、14 盤分別以 396／398 ms 驗收水／暗 8 連、首消四心及至少 4 Combo。Session 另涵蓋手動單次、三心無法相連時仍使用合格路線，以及出手前 HP 改變時撤銷路線。`fourPreferHeartThree`、`heartThreeGuidePasses`、`releaseEvaluation.heartMatches` 分別記錄本盤偏好、三心搜尋次數及首消結果。[原盤案例](../tests/orb_four_heart_solver_tests.inc) · [Session 案例](../tests/orb_four_recovery_session_tests.inc)
- [CI #277](https://github.com/hugotang/padcheaper/actions/runs/48077490476) 在原盤 solver 回歸失敗。第 13 盤雖有水 8 連、4 Combo 及一組心，卻沒有四心。第 15 盤有火 8 連和 5 Combo，但零心消。兩項均在 Windows 重現。
- 修正後，已有安全合格路線時，可從本盤預算的一半起用剩餘時間改善心消。三心按到直線的距離、四心按直線尚缺的格數引導，並保留容易接成 Combo 的相鄰或隔一格同色珠。除延伸既有路徑，也可從合法心珠起手；固定起點仍受盤面限制。放手依原有目標、危險及首消結果評定。
- Windows 可攜套件通過，三盤另各獨立求解五次。逐步回放三條路徑並重算首消，結果為水 8 連＋四心＋6 Combo（39 步）、暗 8 連＋四心＋4 Combo（38 步）、火 8 連＋三心＋6 Combo（47 步）。
- 修正提交 `4cd3aa3` 於 macOS 26 手動重跑完整 CI，第一次即通過。三盤結果與 Windows 相同，實際耗時 396／398／396 ms。Session、ASan／UBSan、iPhoneOS arm64 編譯與簽章、瀏覽器及 iOS 模擬器 UI 均通過。手機實際選路與 HP 變化仍待驗證。[CI #278](https://github.com/hugotang/padcheaper/actions/runs/48080813060)

## 2026-12-08　0.5.93 編譯測試完成並交付

- 本批長連珠橫排／3×3／12 連偏好、一般形狀診斷與復活耗時停止原因，由 [CI #276](https://github.com/hugotang/padcheaper/actions/runs/48027238625) 第 1 次以 `a27f6b2d9c7b91ba24b807f94541d5df4f19c9f5` 通過完整 native／policy／Session／真實交接／solver、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章。[版本範圍](release-0.5.93.md)
- 已執行原盤庫存下的方形與額外 Combo 排序、八珠不足九珠、必要目標／危險／四心優先序、缺少有效來源、長連珠候選保留、搜尋不提前結束、一般與跨相位形狀、Session／手動單次隔離與復活扣時歸零正負案例。既有同場復活、換盤及停止交接完整重驗。
- Windows 九組資料／模型、可攜 solver 與選員／補救 policy 通過；Windows／macOS Coral B4／B5 各 24 路線／144 相位、武裝回復及 Magnard B5 獨立回放通過。Windows API smoke 未用 sanitizer，ASan／UBSan 由 macOS 執行。
- 兩個原始長連珠盤以記錄的 396ms／48 步、beam512 各開關三次：generation147 開啟偏好皆找到合法水方形＋5 Combo，關閉皆為 8＋3、6 Combo；generation142 同預算仍為五 Combo 不規則群。12 條比較路徑獨立重建首消與幾何；另以原設定回放全部九個保留盤面，必要條件均通過，四個四心偏好案例皆有首消四心，一般隊長沒有啟用長連珠偏好；輸出估值不是最終傷害或原生得分，不宣稱必定找到形狀或手機時間相同。
- `ui_tests=full`：瀏覽器及 scene／legacy 首次啟動／重開四輪通過，兩種視窗的 4P 畫面已檢視；巴マミ × なぎさ六份模板逐檔保持原樣。
- CI #275 因新增手動單次案例誤沿用 CommonTurnSettings 的火四消／水直列必要目標而失敗，未交付。已修正測試設定，並新增保留不相容必要目標時必須停止的負例；產品程式未變，完整 Session 已由 CI #276 重驗通過。原失敗紀錄保留於收據與交付驗證目錄。
- 新交付 `E:\ipa\PADCheaper-0.5.93-orbs` 與 ZIP 已核對 source／attempt／GitHub digest、Mach-O arm64／iPhoneOS 15.0、版本與簽章、646 份檔案雜湊、647 個 ZIP 項目及 1368 個本機文件連結。0.5.92 保持不變，CI 維持手動。[驗證收據](../research/verification-0.5.93.json)
- `deviceVerified=false`：手機實際形狀、必要 Combo、低 HP 四心取捨與復活耗時停止另待驗。包內保留建置時文件快照，START-HERE／verification.json 記錄最終結果；下方保留來源階段歷史狀態。

## 2026-12-08　0.5.92 三場回報：長連珠形狀與復活耗時診斷（來源完成，未編譯測試）

- 使用者提供 `8c4e61f0`、`0ce191a7`、`04cfd9d1` 並要求「8個以上的還是沒偏向橫排或者3x3 etc，以及修你發現的」。三場本場完成數為 17／14／13；第 1、3 場正常結束，第 2 場於原生復活扣時後歸零而停止。第 3 場可見 `43.47→13.44` 秒後恢復、重新讀盤及後續放手。保留九條路徑的獨立交換重建與首消群檢視是既有 log 分析，不是新 solver 執行。[來源證據與待驗](../research/four-player-long-match-20261208.json)
- 第 1 場 generation142 的 9 暗是不規則群；generation147 的 11 水拆成 8＋3，均滿足「任一色 8 連＋4 Combo」，但沒有橫排或方形。舊政策硬性把額外首消 Combo 放在隊員輸出之前，且僅有四個可選搜尋方向，長連珠形狀還會與小形狀、Combo 覺醒競爭。現在本場 4P Auto 的必要條件含 8 顆以上、當前盤有足夠對應攻擊色且有效隊員有橫排／3×3／12 連覺醒時，保留危險珠、必要條件、額外傷害與低血量四心後，先比較已有隊員輸出基準，再比較額外首消 Combo。必要 Combo 不放寬；沒有有效來源、珠數不足、一般隊長及純 Combo 備案維持原政策。3×3 必須有九顆且為獨立九珠群。
- 有效長連珠的橫排／3×3／12 連方向在原有最多四個方向內優先；每個方向先用至多一半既有時間延伸已保留的合法路徑，再從原起點搜尋。全部共用本盤原有 deadline／步數／原生時計；仍以原始目標重評才可取代路線。六顆橫排不會取代八連條件，八連＋橫排須同時成立。這是搜尋與輸出偏好，不是保證找到路線、原生傷害或 4P 得分模型。
- 修正一般模式的形狀診斷：`rowGroups`、`linkGroups`、`largestGroups` 現在都記首消，新增 `squareGroups`，轉轉採每色跨相位最小值。舊 `rowGroups=0` 在一般 4P 不能單獨證明沒有橫排；本次結論來自實際盤面。執行歷程加入本次四項 4P 偏好，避免後一盤覆蓋前盤的判讀。schema11 保留這批政策與停止原因。
- 第 2 場保留原生 phase33→26→27、復活序號 0→1、剩餘 `11.34→0` 秒、本場身份／本機席位／輸入來源一致。新增嚴格的「復活扣時後時間已耗盡」終止診斷，仍停止、不送出新盤、不宣稱已觀察原生結果頁；未知來源／序號／輸入／完成數不套用這個原因。原本正數時計的復活續行守衛保持不變。
- 三份 log 保留的低 HP 候選沒有可用、已完整解析的回血效果；若干技因 type90 副效果而拒絕，沒有實際技能回報。這不證明已驗到回血技，也不授權放寬未知效果或一般 buff。
- 已撰寫同庫存 6 Combo 不規則群／5 Combo 方形評分、八珠不足九珠、原必要 Combo／危險／四心／未知來源、長連珠候選保留、一般／跨轉轉形狀診斷、受限步數的 solver 回放、真實 Session 政策／手動單次隔離與耗時復活正負案例。**尚未執行測試套件或 solver**；同庫存方形是比較用構造盤，不是原始盤的可執行路徑證明。
- 依 [AGENTS.md](../../AGENTS.md)「Implement and review source changes first」，本批只做 C11／C++17 `-fsyntax-only`、JSON／文件／結構與差異檢查，記錄於 `build/four-long-match-20261208/source-static.json`；不代表 Objective-C／Apple SDK 編譯或功能通過。未升版、未執行套件／solver、未編譯 iOS、未 dispatch CI、未打包。下一次明確「編譯測試」需執行 solver／policy／Session／同場交接／sanitizer、iPhoneOS／簽章與完整 UI，再於手機確認實際形狀、必要 Combo、低 HP 四心取捨及復活耗時終止。交付仍是 0.5.92。

## 2026-12-08　0.5.92 編譯測試完成並交付

- 本批選員權重、首消 Combo、固定／最大 HP 比例回血與有效四心偏好，由 [CI #274](https://github.com/hugotang/padcheaper/actions/runs/47998088049) 第 1 次以 `6b50f739e5347d61c9c9e83657382292b5f63599` 通過完整 native／policy／Session／真實交接／solver、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章。[版本範圍](release-0.5.92.md)
- 已執行低 HP／滿血／未知 HP、回復倍率、有效回血門檻、未充能、破壞隊長條件／未知效果、原生拒絕／來源變動、精確回報與實際 HP 增加、不重送、危急回血與轉色取捨、四心及 Combo 排序、搜尋不提前結束、第三個開關的持久化／UI 案例。既有同場復活、換盤與停止交接也由完整套件重驗。
- Windows 九組資料／模型、可攜 solver 與當前選員／補救 policy 通過；Windows／macOS Coral B4／B5 各 24 路線／144 相位、武裝回復及 Magnard B5 獨立回放通過。Windows API smoke 未用 sanitizer，ASan／UBSan 由 macOS 執行。
- `ui_tests=full`：瀏覽器及 scene／legacy 首次啟動／重開四輪通過，兩種視窗的 4P 畫面已檢視；巴マミ × なぎさ六份模板逐檔保持原樣。
- 初次本機選員案例仍要求第一個 HOLD 為轉色隊員，與新增四心回復效用不符；現核對先保留有效回復隊員、第二個 HOLD 仍保留相容轉色，並在移除該覺醒時恢復轉色優先。原失敗與修正證據保留。首次 Windows 啟動缺少 MSYS 工具 PATH，補正環境後由完整可攜套件重跑。
- CI #273 的四心排序案例失敗：比較的兩條候選路線都繼承了四心標記，修正測試基準後由 CI #274 完整重驗通過；同時補入建置包缺少的回血研究收據。原失敗紀錄保留於收據與交付驗證目錄。
- 新交付 `E:\ipa\PADCheaper-0.5.92-orbs` 與 ZIP 已核對 source／attempt／GitHub digest、Mach-O arm64／iPhoneOS 15.0、版本及簽章、634 份檔案雜湊、635 個 ZIP 項目及 1353 個本機文件連結。0.5.91 交付保持不變，CI 維持手動。[驗證收據](../research/verification-0.5.92.json)
- `deviceVerified=false`：0.5.91 的 12 盤 log 只確認其原生復活後接續，沒有保留技能嘗試；本版回血原生回報、實際 HP、四心及低 HP 技能取捨另待手機驗收。包內保留建置時文件快照，START-HERE／verification.json 記錄最終結果；下方保留來源階段歷史狀態。

## 2026-12-08　0.5.91 回報：選員權重、首消 Combo 與低血量回復（來源完成，未編譯測試）

- 使用者以「動手，要是回復 HP 的技能也能用一下」及「帶 4 心消能增加回復力的隊員……HP 低下……優先 4 心消」授權本批來源。附件 `3f42738d` 的 0.5.91 本場完成 12 盤並於計時歸零、phase68 結束；第 11 盤敗北後原生復活序號 `0→1`、剩餘約 `33.94→3.91` 秒，第 12 盤確有首次輸入及放手。保留的第 4–12 盤均為 `inventory-sufficient`、未嘗試開技；前三盤已被歷程上限淘汰，不能推定其理由。這份證據確認本場復活後接續，沒有驗證任何技能啟動。[研究與待驗收據](../research/four-player-healing-20261208.json)
- 記錄隊長 `9014198` ダイン需要基本色中任一色恰好五連及三種攻擊色。舊選員在最低屬性已齊後，仍讓第五色的 `+8` 超過候選覺醒優勢；已保留必要提供者的最高優先序，將額外顏色改為遞減備援加分，並加入完整解析回血技及第一位四心回復覺醒持有者的效用，重複功能降權。記錄中的 `3511` 雙色洗版仍因破壞三色要求扣分；新評分不是原生 4P 得分或全局最優隊伍模型。
- 本場 Auto 在危險珠、必要隊長目標及傷害限制相同時，改為先比較低血量四心偏好、首消 Combo，再比較可選隊員輸出；關閉這兩項偏好下的「找到第一條可行路就結束」捷徑，仍受原有搜尋與原生時計預算限制。盤內既有珠掉落後的必要形狀／Combo 判定保留。log 最近三盤的預測首消 `3／6／5`、盤內合計 `5／6／5` 不當作遊戲實際得分或 Combo。
- 新增獨立、預設開啟的 **「4P 本場 Auto 低血量使用回復技」**（`fourHPRecovery`）；舊設定缺欄位時採開啟，本場進行中不可變更。HP 不高於 50%、預估實際回復至少最大 HP 的 10% 才有資格；HP 不高於 25% 先比較有益回血技，其餘低血量先保留可修復隊長條件的轉色。HP 高於 25% 且有有效四心回復覺醒及至少四心時，先保留技能並以四心路線為偏好。轉色／回血共用每盤一次嘗試，原生拒絕亦不換技重送；手動「轉一次」不開技。
- 回血只接受本場四位所選隊員的就緒本體技：已完整解析的固定 HP（type8）或固定／最大 HP 比例（type117；無回復力倍率、解綁等未支援分支），可含現有已理解的轉色／解鎖／加速／吸收無效／加 Combo 副效果。讀取原生 `regendn:` 關卡回復量修正、配對重讀來源，估值保守取整並扣掉溢補；回血複合轉色不得降低既有隊長層級或破壞已滿足的個別條件。仍核對本機窗口、名單、技能來源、CD、充能及至少 8 秒時間。完成須有精確本體技能回報、使用次數恰好加一、動畫結束及實盤重讀；回血用途另外要求最大 HP 相同且實際 HP 增加，否則停止且不重送。沒有直接寫入 HP、時計或發送復活操作。
- 四心消使用當前實際有效的回復強化覺醒 `29／104`，排除被綁／覺醒失效來源；HP 不高於 50%、正常可處理的 6×5 盤已有至少四心才啟用。偏好首消恰好四顆的心珠群，包含彎形；三心、五心或掉落後才成四心不計此偏好。這是**可選路線偏好**，必要隊長條件優先；找不到四心路線仍可使用原條件合格路線，本批沒有加入求路後再補開回血技。四心偏好不受「使用回復技」開關影響，不套用單人模式的數值回血估算，也不宣稱足以承受敵方下一擊。
- schema10 加入 HP／最大 HP、有效四心來源、回血或轉色用途、預估與實際 HP 增加、原生回復倍率及路線偏好。已撰寫固定／比例回血、回復量修正、滿血／未知 HP／未充能／未知效果／破壞隊長條件拒絕、原生回報與實際 HP、不重送、四心與 Combo 排序、記錄選員及第三個設定的持久化／UI 案例；**案例尚未執行**。
- 本機僅執行當前來源 C11／C++17 `-fsyntax-only`、結構／JSON／文件連結／原生指紋及 `git diff --check`；不代表 Objective-C／Apple SDK 編譯或功能驗證。來源靜態檢查記錄於 `build/four-hp-20261208/source-static.json`。依 [AGENTS.md](../../AGENTS.md)「Implement and review source changes first」，本批**未升版、未執行測試套件或 solver、未編譯 iOS、未 dispatch CI、未打包**；既有交付仍為 0.5.91。下一次明確「編譯測試」需執行完整 native／policy／Session／真實交接、solver／sanitizer、iPhoneOS／簽章及完整 UI，手機另驗回血實際回報、四心偏好、低 HP 技能取捨與單場結算。

## 2026-12-08　0.5.91 編譯測試完成並交付

- 本批首次技能選擇、兩盤間原生復活、求路失敗後普通轉色補救與 schema9 診斷，由 [CI #272](https://github.com/hugotang/padcheaper/actions/runs/47985709225) 第 1 次以 `48c0caa754f31e63e996332910d0258243f5d92f` 通過完整 native／Session／真實交接／solver、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章。[版本範圍](release-0.5.91.md)
- 已執行初始選擇 `0/-1`／拒絕覆寫、來源與原生呼叫邊界、原因保留、不重送、同盤求路失敗後容量正負例與實盤回報；兩盤間歸檔／等隊員／敗北／原生復活／新手勢及停止／輸入／名單變更案例通過。含實際 `PHFourSession`＋`PHOrbSession` 串接與不重複歸檔。
- 補上放手後原生回合已前進的名單核對：只使用敗北前已觀察的新回合，保留原隊員／隊長來源與扣時守衛；復活期間回合再次前進必須停止。本機 10 項比較與負例通過，完整控制器交接由上述 CI 驗證。
- Windows 九組資料／模型、可攜 solver 與當前選員／補救 policy 通過；Windows／macOS Coral B4／B5 各 24 路線／144 相位、武裝回復及 Magnard B5 獨立回放通過。Windows API smoke 未用 sanitizer，ASan／UBSan 由 macOS 執行。
- `ui_tests=full`：瀏覽器及 scene／legacy 首次啟動／重開四輪通過，兩種視窗的 4P 畫面已檢視；巴マミ × なぎさ六份模板逐檔核對保持原樣。
- 先前失敗紀錄保留於收據與交付驗證目錄：CI #270：Session 測試漏引入補救判定標頭，已補齊；CI #271：復活名單比較仍使用上一盤回合序號，已改綁敗北前已確認的新回合；最終來源已由成功 CI 完整重驗。
- 新交付 `E:\ipa\PADCheaper-0.5.91-orbs` 與 ZIP 已核對 source／attempt／GitHub digest、Mach-O arm64／iPhoneOS 15.0、版本及簽章、636 份檔案雜湊、637 個 ZIP 項目及 1339 個本機文件連結。0.5.90 交付保持不變，CI 維持手動。[驗證收據](../research/verification-0.5.91.json)
- `deviceVerified=false`：0.5.90 三場沒有開技；本版初次技能原生回報、實盤求路、兩盤間復活及手機同步仍待驗。包內保留建置時文件快照，START-HERE／verification.json 記錄最終結果；下方保留來源階段歷史狀態。

## 2026-12-08　0.5.90 三場回報：首次開技與兩盤間復活修正（來源完成，未編譯測試）

- 使用者檢視三份 log 後以「動手」授權本批來源修改。三場分別完成 9／11／13 盤；9 盤場正常 phase28 結算，另兩場在上一盤歸檔後、下一盤等待隊員資料時遇到 phase33 而停止。三場技能紀錄皆空；前兩場已選中蓄滿且有益的 43644／43561，卻只記 `native-unavailable`。[研究與待驗收據](../research/four-player-recovery-fixes-20261208.json)
- 對照 JP23.6.1 原生解析器 `0x10059FB74`：無武裝的固定隊員，選擇值 `0` 與 `-1` 均解析本體；舊入口只接受 `-1`。已接受這兩個預設值並加入解析器指紋，保留原生可用性判定後的本體技／CD／來源零及同盤重讀，不寫選擇欄位。**舊 log 沒有 selection 或原生呼叫證據，不能斷言每次實機拒絕都由此造成。** 每次嘗試現在保存具體 `reasonCode`、selection／state／charge／CD、原生 can-use 是否呼叫及結果、selectedSource、是否送出 start；連同原因保存至本盤歷程，原生拒絕亦不重送。
- 外層獨立保留已歸檔盤面的完成數與新盤來源，使兩盤間等候也能辨認本場敗北；仍要求內層 complete、完成數未增加、無輸入／待送技能、同場及原等待期限。復活序號、原生扣 30 秒、新時計、原名單與新盤全部確認才重新求路。44.90 秒場存在續行餘裕；28.91 秒場低於扣時，不承諾能再轉。schema9 增加 `betweenBoards`／`releasedCompleted` 及復活完成數診斷。
- 第三場第 8 盤的 20 光盤，珠數容量 7 不等於有 6 Combo 路線；已記錄求路失敗但普通轉色仍被排除。現在只在同一盤、未出手且隊長 Combo 求路失敗後，容許保守容量嚴格提高、隊長層級不降、所需實消 Combo 不增加的已解析轉色。容量相同／下降、損失必要色、較低加算覆蓋、未知效果或純 Combo 均不可因此開技。每盤一次；精確回報後重讀實盤重新求路，未知隨機位置與天降不作承諾。
- 已寫入初始選擇 `0/-1`、正數／`-2` 拒絕、原生呼叫／不重送、同盤授權、容量正負案例、實盤回報、低時間、原因保留及兩盤間復活案例。實際 `PHFourSession`＋`PHOrbSession` 串接案例涵蓋 release→resolve→新盤歸檔／等隊員→phase33→原生復活→新手勢，並核對停止／輸入／名單變更及不重複歸檔。另有累積完成數／額外完成／已停內層／待送技能／首次提交窗口變動案例。記錄盤的 Session 案例注入已知求路失敗邊界，沒有把該盤當成數學無解。**所有新案例尚未執行。**
- 已通過 C11／抽取 C++17 的 `-fsyntax-only`、三份 shell 語法、修改來源結構／include／selector、JSON／文件連結／原始 log 雜湊／原生指紋及 `git diff --check`。結果保存在 `build/four-recovery-fixes-20261208/source-static.json`；不代表 Objective-C／Apple SDK 編譯、套件或手機驗證。未升版、未執行 solver／測試套件、未編譯 iOS、未 dispatch CI、未打包。現有交付仍是 0.5.90，以下成功 CI 屬上一批。
- 下一次明確「編譯測試」需執行完整 native／policy／Session／真實交接、solver／sanitizer、iPhoneOS 編譯簽章及完整 UI；手機另驗初次可用技能的原生回報與實盤求路、時間足夠的兩盤間復活、手動停止後不接續、單次技能及正常結算。

## 2026-12-08　0.5.90 編譯測試完成並交付

- 本批 Combo 複合技補救、未出手求路失敗交接、同場原生復活接續與 schema8 診斷，由 [CI #269](https://github.com/hugotang/padcheaper/actions/runs/47814928184) 第 1 次以 `e9629f30a5e128d32fb284ce87883c7812d201aa` 通過完整非 UI／4P native／Session／solver、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章。[版本範圍](release-0.5.90.md)
- 已執行原記錄七組／8 Combo、加算覆蓋／減算、精確複合技回報、未蓄滿／原生拒絕後備案、嚴格條件與停止／來源／期限撤銷；復活計數、原生扣 30 秒、重新核對名單及 15 盤結算案例通過。包括真實 `PHFourSession`＋`PHOrbSession` 的技能與復活交接。
- Windows 九組資料／模型、可攜 solver 與抽取當前來源的選員／補救 policy 通過；Windows／macOS Coral B4／B5 各 24 路線／144 相位，武裝回復與 Magnard B5 獨立回放通過。Windows API smoke 未使用 sanitizer，ASan／UBSan 由 macOS 執行。
- `ui_tests=full` 的瀏覽器、scene／legacy 首次啟動／重開四輪通過；兩種視窗的 4P 畫面已檢視。巴マミ × なぎさ六份模板逐檔核對保持原樣。
- 先前失敗紀錄保留於收據與交付驗證目錄：CI #268：復活銜接 fixture 以 0.04 秒模擬扣除 30.34 秒，觸發時計守衛；將經過時間對齊 0.34 秒，補入原錯誤時間的拒絕斷言與失敗狀態輸出，產品守衛保持原樣；最終來源由成功 CI 完整重驗。
- 新交付 `E:\ipa\PADCheaper-0.5.90-orbs` 與 ZIP 已核對 source／attempt／GitHub digest、Mach-O arm64／iPhoneOS 15.0、版本、簽章、630 份檔案雜湊、631 個 ZIP 項目及 1325 個本機文件連結。0.5.89 交付保持不變，CI 維持手動。[驗證收據](../research/verification-0.5.90.json)
- `deviceVerified=false`：0.5.89 的 15 盤成功場只證明既有正常流程。本版手機複合技原生回報、復活後新路徑、停止後不恢復及同步仍待驗。包內文件保留建置時快照，START-HERE／verification.json 記錄最終結果；下方來源階段保留歷史狀態。

## 2026-12-07　0.5.89 回報：Combo 技能補救與原生復活接續（未編譯測試）

- 使用者「下一步」授權本批來源修改。附件 `52e11be4` 的 Auto 共 9 盤，復活後第 10 盤是手動；隊長メニット＆チャオリン的 8 Combo 門檻沒有納入轉色判斷，而アンドロメダ的水心陣＋3 Combo 複合技因 type160 被整技排除。另確認原生 4P 復活會恢復時計並扣 30 秒，原本要求時計起點不變因而停止。[研究與待驗收據](../research/four-player-combo-revival-20261207.json)
- 補上隊長完整／攻擊 Combo 門檻、已生效加算／減算與保守珠數判斷。type160 按原生覆蓋現有加算，複合技最後一個效果生效；選員與開技共用可解析效果。固定隊長及額外角色仍不開技，純加 Combo 也不在轉色範圍。逐員診斷分開記來源錯誤、未蓄滿、不支援效果、無法預測、無改善及原生拒絕。
- 珠數足夠時先正常求路；尚未出手但完整／攻擊 Combo 求路失敗，可交回本場 owner 檢查一次能降低實消要求的複合技。沒有合適技能則沿用剩餘求路預算進入原備案，重新規劃時才開始計算該剩餘時間；原生確認技能後才以實際新盤及加算重新規劃。一次嘗試不重送、不連續洗版，開技至少剩 8 秒，回報最多等 8 秒。補救交接保留原盤等待期限，逾時即停止；未知天降不納入預測。
- 原生復活接續僅由仍活躍的同場 owner 觀察：phase32／33 開始、phase27 已增一次復活計數、暫停時計恢復且扣時吻合，再於 phase2 核對隊長／隊員／技能來源及新盤。最多等待 20 秒。只取消未出手路徑或退休已確認放手；持珠、未知回報、手動停止、換席／換場／網路／計數／時計不符均停止。沒有按復活、消耗道具或修改時計。schema8 增加復活歷程及同場核對差異。
- 新附件 `54663472`（SHA256 `3310ab39…bd08ef`）確認 **0.5.89 本場 Auto 15 盤後在 phase28 結算**，三批、兩次換批、OK／確認完整；保留的第 8／10／12 盤有 phase8 等待後出手。內層 `completed=35` 是累積數，不是本場盤數；技能紀錄為空。此成功參考支持既有逐盤／結算流程，不能作為本批開技或復活驗證。
- 已寫入實錄七組／8 Combo、隨機盤保守數量、加算覆蓋與減算、精確加算回報、求路失敗後的一次補救、原生讀取競態，以及復活成功／停止／逾時／來源變更案例；含真實 `PHFourSession`＋`PHOrbSession` 的補救／未蓄滿／原生拒絕／嚴格模式／停止／來源變更／原期限逾時交接及 15 盤結算回歸。**案例尚未執行，未升版、未編譯 dylib、未 dispatch CI 或打包。** 靜態檢查結果記於 `build/four-combo-revival-20261207/source-static.json`；它不代替 Apple SDK 編譯、套件或真機驗收。
- 下一次明確「編譯測試」需執行 4P policy／draft native／Orb native／Session／真實交接、完整非 UI／solver／sanitizer、iPhoneOS 編譯與完整 UI。真機驗收須確認實際隊員複合技的原生回報、同場復活後新路徑、正常結算及停止後不接續。交付仍為原有 0.5.89，`E:\ipa` 既有版本未改動。

## 2026-12-07　0.5.89 編譯測試完成並交付

- 本批首次觸控前的動畫等待、重新讀盤交接、隊長相容選員與 schema7 診斷，由 [CI #267](https://github.com/hugotang/padcheaper/actions/runs/47790729643) 第 1 次以 `6b6cc2eaedbe7e91f0453606cbf7d3ff68775e70` 通過完整非 UI／4P native／Session／solver、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章。[版本範圍](release-0.5.89.md)
- 新增三批真機記錄卡 ID 的選員案例、Reading／Solving／Arming 等待邊界、恢復後重新讀盤及單次放手、期限不續期、停止／換場／輸入／席位／來源撤銷與首觸控後禁止重播均已執行。真實 `PHFourSession`＋`PHOrbSession` 串接測試覆蓋外層與盤面控制器交接；原生快照測試核對讀取途中輸入／阻擋變化。
- Windows 九組資料／模型、可攜 solver 與抽取當前來源的記錄選員 policy 通過；Windows／macOS Coral B4／B5 各 24 路線／144 相位，武裝回復與 Magnard B5 獨立回放通過。Windows API smoke 未使用 sanitizer，ASan／UBSan 由 macOS 執行。
- `ui_tests=full`：瀏覽器、scene／legacy 首次啟動／重開四輪通過，兩種視窗的 4P 畫面已檢視。巴マミ × なぎさ六份模板逐檔核對保持原樣。
- CI #266 因新增等待測試以 `auto` 接 `mutableCopy`，觸發 Apple clang 的 `-Wauto-var-id`／`-Werror` 而失敗。改用明確 `NSMutableDictionary *` 型別後，由 #267 完整重驗通過；產品守衛與測試斷言維持原樣，失敗 log 及產物雜湊保留於收據與交付驗證目錄。
- 新交付 `E:\ipa\PADCheaper-0.5.89-orbs` 與 ZIP 已核對 source／attempt／GitHub digest、Mach-O arm64／iPhoneOS 15.0、版本、簽章、623 份檔案雜湊、624 個 ZIP 項目及 1312 個本機文件連結。0.5.88 交付保持不變，CI 維持手動。[驗證收據](../research/verification-0.5.89.json)
- `deviceVerified=false`：真機首盤自動出手、動畫恢復、選員效果、原生轉色／回報、停止／背景取消與完整一場仍待驗；0.5.88 後續手動轉珠不作為 Auto 成功。包內來源文件保留建置時快照，由根目錄 START-HERE／verification.json 記錄最終結果；下方來源階段保留歷史狀態。

## 2026-12-07　0.5.88 真機回報：首盤動畫等待與選員修正（來源完成，未編譯測試）

- 附件 `76e0c0bc`（SHA256 `d115f63e…dc5e6d`）完成三批候選、兩次換批及原生 OK／確認；client 第四席無需 host Start。進戰鬥約 5.684 秒後停在原生 phase8，`submittedBoard=true`、`boards=0`、`moves=0`、`releaseConfirmed=false`。原先只在提交前等待窗口；提交後的一次性盤面控制遇到敵方動畫便停止，外層因此結束流程。提交任務不代表已送出觸控；舊 log 沒有保留首觸控紀錄，後續手動「轉一次」不作為 Auto 成功證據。[研究收據](../research/four-player-handoff-20261207.json)
- 明確啟動的本場 4P Auto，在**尚未送出首次觸控**時可被動等待原生 phase8／10／11／0；綁定同場、同回合、本機席位、輸入、前景及時計，禁止持珠、已移動、同步結算、未知階段或彈窗等阻擋。等待時取消工作並廢棄舊路徑；phase2、隊伍與盤面恢復可確認後重讀、重新規劃。首盤沿用進場起 45 秒上限，後續盤面自提交起最多 45 秒，反覆等待不續期；不重開技能，也不重播已開始的手勢。
- 選員加入固定隊長主屬性及有效 Combo 覺醒的相容度權重；會清掉主攻色的洗版、滿盤生成及轉色扣分。手動加 Combo／延時／增傷技的收益降低，只有現行轉色補救能處理且隊長有珠色／形狀缺口的情況才給 Auto 可用收益，關閉設定時不給。ネレ的純 Combo 條件不因此自動開技。必要屬性／覺醒提供者仍優先，HOLD 改看綜合收益，重複轉色補救的收益遞減，保持三批及每批保留上限。分數不代表精確傷害或全候選最優。
- schema7 新增本盤「提交、等待、恢復、首次觸控、放手／停止」事件及內層階段／原因，保留最近八筆已交接盤面摘要；停止時凍結，後續手動操作與新一場選員停止不再混入舊資料。原始動畫讀取對阻擋、移動、持珠及輸入補成對核對。
- 已寫入記錄中三批完整固定卡 ID 的選員案例、Reading／Solving／Arming 邊界、等待→重讀→單次放手、期限不續期、手動停止、換場／換席、網路／前景／輸入改變、隊伍／技能來源改變及首觸控後禁止重播；另以真實 `PHFourSession`＋`PHOrbSession` 串接測試補上舊假 driver 未覆蓋的交接。**案例尚未執行**。
- 已通過 Windows C／抽取 C++ 的 `-fsyntax-only`、三份 shell 腳本語法、修改來源的括號／本機 include、JSON／文件連結及 `git diff --check`；log／原生分析檔案雜湊已核對。紀錄：`build/review-four-0588-20261207/source-static.json`。這不包含 Objective-C／Apple SDK 編譯、測試套件或真機驗證。
- 本次「動手」只授權來源批次：未升版、未編譯 iOS、未執行 solver／套件、未 dispatch CI、未打包。下方 0.5.88／CI #265 成功屬於上一批；本批等待下一次明確「編譯測試」，真機仍需驗首盤自動觸控、動畫恢復、停止及本場結算。

## 2026-12-07　0.5.88 編譯測試完成並交付

- 本批選員 OK／確認、選員相容度、戰鬥交接、隊員轉色補救及攻擊／高 Combo 備案，已由 [CI #265](https://github.com/hugotang/padcheaper/actions/runs/47770168903) 第 1 次以 `2185f47123692dbce6fd7703c5772bc7b140c60a` 通過完整非 UI／4P native／Session／solver、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章。[版本範圍](release-0.5.88.md)
- 新轉色 policy／native／Session 案例涵蓋完全解析效果、未知／破壞色拒絕、鎖珠、來源／CD 改變、精確回報、逾時、額外使用、停止及換場；手動單次不開技、硬目標／嚴格設定保留、下一盤恢復完整條件及共用搜尋期限亦已執行。這些是程式及模擬測試，不是原生技能效果驗收。
- Windows 九組資料／模型與可攜 solver 通過；Windows／macOS Coral B4／B5 各 24 路線／144 相位、Magnard B5 與武裝回復獨立回放通過。Windows API smoke 未使用 sanitizer，ASan／UBSan 由 macOS 執行。
- 附件 13 火／17 闇盤在原 800ms／48 步／斜轉設定下，完整四色與攻擊三色均正確判為缺珠；Combo 備案找到首消 9 Combo、16 步、實測 91ms。獨立合法路徑／首消群組檢查通過，9 Combo 同時達該盤珠數上界。回放未帶隊員輸出基準，僅證明獨立 solver 結果，不是 Session 或真機 Auto 成功。
- `ui_tests=full`：瀏覽器及 scene／legacy 首次啟動／重開四輪通過，兩項預設開啟、獨立儲存、失敗回退、進行中禁用與點擊可達性有覆蓋；兩種視窗的 4P 畫面已檢視。巴マミ × なぎさ六份模板資料逐檔核對保持原樣。
- CI #264 在新增 4P 原生 fixture 失敗：共用 helper 重設圖鑑範圍，令剛加入的固定版本列超出範圍。修正建立順序並拆開診斷斷言後，由 #265 完整重驗通過；原失敗 log 與產物雜湊保留於收據及交付驗證目錄。
- 新交付 `E:\ipa\PADCheaper-0.5.88-orbs` 及 ZIP 已核對 source／attempt／GitHub digest、Mach-O arm64／iPhoneOS 15.0、版本、簽章、622 份檔案雜湊、623 個 ZIP 項目及 1301 個本機文件連結。0.5.87 交付保持不變，CI 維持手動。[驗證收據](../research/verification-0.5.88.json)
- `deviceVerified=false`：真機選員／OK、host／client 交接、原生轉色／回報、停止／背景取消與完整一場結算仍待驗。包內來源文件保留建置時快照，由根目錄 START-HERE／verification.json 記錄最終交付；下方來源階段文字保留歷史狀態。

## 2026-12-07　4P 選員確認、轉色補救與 Combo 備案（來源完成，未編譯測試）

- 0.5.87 附件 `d811124d` 已確認完成三批候選、兩次換批及 host Start，但 Auto 的 `boards=0`；使用者確認進戰鬥後是手動按「轉一次」。選滿後沒有 OK 操作，約 20 秒後才由原生倒數推進。舊 schema5 未留戰鬥停止當刻的讀取子項，**不能斷言首幀或某一個窗口檢查是根因**。[本批研究收據](../research/four-player-recovery-20261207.json)
- 選滿四名後按原生 `9720` OK；僅接受本流程擁有的確認視窗 39／40，分別按 `9721`／`9722`，等原生 phase8／9 回報後才接 host 開始。點擊不重送，名單、視窗、席位及輸入仍逐次重讀。多色選員提高第五種攻擊屬性覆蓋的價值，計入通用 Combo 覺醒，降低非必要大形狀的權重；部分解析技能仍保留已知破壞珠色的扣分，正收益折半，不宣稱全候選最佳隊伍。
- 新增兩個獨立、預設開啟的全域選項：「4P 本場 Auto 缺色先用合適轉色技」與「4P 條件不足時改求攻擊／高 Combo」。只有明確啟動的這一場 Auto，可在珠數不足時先檢查四位所選隊員的可用本體轉色技，每盤最多嘗試一次。完全解析且保守預測能改善隊長所需珠數，才以原生正常技能入口啟動；需原生可用、充能、來源、同場本機窗口及至少 8 秒餘裕。獨立校驗不符或效果未知時不開技。沒有領隊／額外技能／武裝、任意規則或連續洗版。
- 技能必須在 8 秒內收到精確 slot／catalog／skill／本體來源及使用次數加一的回報，再重新讀取真實盤面、隊長與隊員後求路；預測不代替落珠結果。原生拒絕則按原盤求路，不重試技能；模糊回報、停止、手動接管、換場或來源變動撤銷後續操作。支援的轉色與副效果範圍見[功能文件](four-player-auto.md)。
- 求路先完整隊長條件，再保留可達攻擊條件，仍不足時優先首消 Combo、同 Combo 再比較輸出。記錄中的イデアル即為四色完整／三色攻擊／高 Combo；原 13 火、17 闇盤可直接判定缺色。所有必要手動目標與危險珠檢查保留；手動智慧單次只用備案、不開技，嚴格設定維持指定條件。新盤重新評估完整隊長；同盤各層共用原先最多 1 秒且受原生時計限制的搜尋期限，找不到路線不當作數學上無解。
- 戰鬥交接對同場未開窗口／暫時無隊員資料作有界等待；schema6 保存戰鬥 phase、盤面過渡、輸入、本機網路／同步／時計、隊員可讀性及提交狀態，技能與求路優先序另有診斷。沒有把手動成功路徑計為 Auto 驗收。
- 已撰寫選員 OK／兩種確認視窗、三批評分、入場等待、轉色來源／未知效果／鎖珠／回報與取消、手動／嚴格／備案、下一盤恢復、共用期限、Combo 排序、設定儲存與 UI 開關案例。**案例未執行，未跑測試套件或 solver，未編譯 iOS、派 CI、升版或打包。** 僅 C11／C++17 syntax-only、JSON、shell、差異／來源檢查；Objective-C SDK 型別與執行驗證仍待進行。0.5.87 CI 不涵蓋本批。
- 下一次明確「編譯測試」需完整非 UI、4P native／Session、轉色／規劃／solver、ASan／UBSan、iPhoneOS arm64／簽章及 `ui_tests=full`（本批新增兩個控制項）。真機須驗 OK／確認、選員相容性、host／client 交接、原生轉色與回報、缺色備案、停止／背景取消及一場結算。版本維持 0.5.87，未 commit／push，CI 保持手動，既有 `E:\ipa` 交付不變。

## 2026-12-07　0.5.87 編譯測試完成並交付

- 本批固定隊長與額外技能角色來源修正、大廳 category 及 schema5 停止記錄，已由 [CI #263](https://github.com/hugotang/padcheaper/actions/runs/47750537626) 第 1 次以 `b46532b78736b13b40bded5a62154bc35f3e11cf` 通過完整非 UI／4P native／Session／solver、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章。[版本範圍](release-0.5.87.md)
- 4P host/client 首次選員、獨立／未選額外技能角色、錯誤隊長來源拒絕、輸入撤銷、拒絕重啟保留記錄及實際 `PHOrbSession.fourRosterMatches` 回歸均由本次來源執行。舊 schema4 無法還原精確失敗子項，這些結果仍需真機確認原問題解除。
- Windows 九組資料／模型與可攜 solver 通過；Windows／macOS Coral B4／B5 各 24 路線／144 相位、Magnard B5 與武裝回復獨立回放通過。Windows API smoke 未使用 sanitizer，ASan／UBSan 由 macOS 執行。
- `ui_tests=none`：沒有面板控制項或佈局改動，四個 UI 步驟按計畫省略，沒有記為通過。
- 新交付 `E:\ipa\PADCheaper-0.5.87-orbs` 及 ZIP 已核對 exact source／attempt／GitHub digest、Mach-O arm64／iPhoneOS 15.0、版本、簽章、465 份檔案雜湊、466 個 ZIP 項目及 1286 個本機文件連結。0.5.86 交付保持不變，CI 維持手動。[驗證收據](../research/verification-0.5.87.json)
- `deviceVerified=false`：真機首次選員、三批 HOLD／兩次換批、host 開始、戰鬥同步及完整一場結算停止仍待驗。包內來源文件保留建置時快照，由根目錄 START-HERE／verification.json 記錄最終交付；下方來源階段文字保留歷史狀態。

## 2026-12-07　4P 選員誤停、大廳誤拒與停止記錄保留（來源完成，未編譯測試）

- 0.5.86 回報在選員時停止；使用者確認複製 log 前有再次按「4P 配對打一場」。附件最後只留下 `menu260/variant16/category5` 的啟動拒絕，選員決策、回報及歷程全空。舊 `start` 在驗證新啟動前清空紀錄，因此本份 log **無法還原前一次選員中斷原因**。手動單次轉珠紀錄不當作本次 4P Auto 成功。[去識別研究收據](../research/four-player-stop-20261207.json)
- 後續附件 `c849a76c` 保留開頁／尋找／確認三個回報及 24 筆原生歷程。第 92.772 秒仍在 phase6／step5 且讀取成功；第 92.810 秒首次進入 phase7／step3 就讀取失敗，尚未選員、換批或轉珠。schema4 的頂層 `leader=0`／`draftSourceKnown=false` 來自尚未綁定的 Session，不能指認失敗的讀取子項；後續手動單次紀錄讀到固定隊長 `9010744`／skill46290，額外技能選擇則是 `10000051`／skill48674。
- IDA 核對 `0x10052FE6C`、`0x1005A1588`、`0x1004C8054`，確認 `save+0x5cc200` 是獨立額外技能角色選擇，並非關卡的固定隊長。0.5.86 在 `abcb04cc` 新增要求它等於 `4vslc` 的錯誤比對，會拒絕這種合法組合；原測試 fixture 把兩者設為相同，掩蓋了回歸。已刪除這個比對，仍按原生 shuffled floor／`4vslc`／完整 catalog ID 取得隊長及技能，保留輸入重讀與進戰鬥名單核對。這是確認的來源錯誤；舊 schema4 未記讀取檢查點，仍不能排除同次讀取有更早失敗項，真機修復尚待確認。
- 原生 `0x100342D80` 大廳建構只設定 variant16，沒有把 category 設為 11；`0x100343370` 的 Auto Match 9627 才同時設定 requested menu267、variant23、category11。修正大廳過早要求 category11 的誤拒；仍須核對原生 dispatch、handler、視窗擁有者／callback、按鈕及成對輸入來源。概覽、配對和兩個選員入口仍要求 category11，Room Match 不接受。
- 診斷升為 schema 5：`lastRun` 保留最近一次已接受流程的停止／完成快照，不被後續拒絕啟動或停止覆蓋；新明確啟動採新 runID 及全新執行狀態，直到停止／完成才替換這一份快照，沒有巢狀歷史或意圖恢復。記錄停止前 phase、等待回報／放開狀態、HOLD 四格、候選 ID、可讀／可選遮罩、時鐘及原生讀取階段／列索引；`nativePage` 另記本次實際讀到的隊長、隊長資料是否完整及關卡來源，避免和未綁定的 Session 混淆。短按拒絕也區分重讀、時間、位置／tracking 和輸入發布。
- 已補寫不同／未選額外技能時的 host/client phase6→7 首次選員、正確隊長偏好、無效關卡隊長拒絕、關卡隊長變更撤銷輸入；另有 category5 大廳／轉換、非大廳 category5 拒絕、讀取檢查點、連續拒絕重啟、再次明確啟動隔離、結果保留及 JSON 可序列化案例。**案例未執行，未跑 solver／套件、未編譯 Objective-C／iOS、未派 CI 或打包；0.5.86 的成功 CI 不涵蓋本批。** 目前只做抽取 C++ syntax-only、shell 語法／差異、JSON、C++／Objective-C 文字括號、文件連結及兩份附件去識別欄位核對；IDA 重驗原始檔雜湊與既有 69 個入口校驗皆相符。最新結果見 `build/review-four-stop-20261207/static-review.json`；文字檢查不代替 Objective-C SDK 型別檢查或執行驗證。
- 「下一步」來源複審追查選員、HOLD／換批、host 開始與實際 `PHOrbSession.fourRosterMatches` 交接，未發現另一處把額外技能選擇當固定隊長的比對。補寫實際戰鬥名單核對案例，使用記錄中的獨立隊長／額外技能 ID 及合成四格隊員，覆蓋 helper 冒用隊長、同顯示編號但不同完整 ID、HOLD 位置交換、失效隊員及席位改變；核對本身不能發出手勢或技能。這些新增案例仍未執行。
- 下一次明確「編譯測試」須包含 4P native／Session、完整非 UI、ASan／UBSan、iPhoneOS arm64／簽章；沒有新增面板控制項，可選 `ui_tests=none`。真機需驗首次選員讀取、三批 HOLD／換批、host 開始、戰鬥及結算；若仍停止，檢查 schema5 的讀取檢查點。版本維持 0.5.86；未 commit／push，CI 保持手動，既有 `E:\ipa` 交付不變。

## 2026-12-06　0.5.86 編譯測試完成並交付

- 本批三次選員機會／HOLD／兩次換批、依隊長與技能覺醒選人、host 原生開始、首盤等候起點及首消 Combo 摘要，已由 [CI #262](https://github.com/hugotang/padcheaper/actions/runs/47630798082) 第 1 次以 `abcb04cc457fcad1dd4aa6c20f6c0871ff43a01a` 通過完整非 UI／4P native／Session／solver、ASan／UBSan、iPhoneOS arm64 編譯及嚴格簽章。[版本範圍](release-0.5.86.md)
- Windows 9 組資料／模型及可攜回歸通過；Windows／macOS Coral B4／B5 各 24 路線、144 相位與 Magnard B5 記錄路徑獨立回放通過。這些結果不代替真機選人或同步驗收。
- `ui_tests=none`：沒有面板佈局或控制項變更，瀏覽器與模擬器 UI 明確省略；沒有記為通過。
- 新交付 `E:\ipa\PADCheaper-0.5.86-orbs` 與 ZIP 已核對來源、attempt、GitHub digest、Mach-O、版本、簽章、463 份檔案雜湊及 464 個 ZIP 項目。全部 1277 個交付文件本機連結確認存在；歷史 Android 文件連結轉為相同建置提交的原始碼連結，二進位不變。
- 0.5.85 交付保持不可覆寫，CI 維持手動。下方及包內來源完成段落保留建置時快照，交付根目錄 START-HERE／verification.json 記錄最終狀態。[驗證收據](../research/verification-0.5.86.json)
- `deviceVerified=false`；真機兩次換批 HOLD、動畫／觸控幾何、host 開始、首盤到結算的完整一場同步仍待驗。

## 2026-12-06　4P 三批選人、host 開始與首盤等待（來源完成，未編譯測試）

- 0.5.85 真機 log 顯示固定隊長 `9012829`（メニット＆チャオリン，8 Combo），首批約 0.27 秒已選滿四名隊員；加上固定隊長即畫面上的五人。沒有換批或 host 開始操作，進戰鬥後 `boards=0`，因沿用末次選人時間而報本機操作窗口逾時。[去識別證據與原生研究收據](../research/four-player-draft-20261206.json)
- 新選人策略使用初始批加兩次原生換批：首批最多保留兩名、第二批累計最多三名，沒有合適候選可直接換批，第三批比較剩餘組合補滿。每次保留都看隊長的屬性提供者、Combo／形狀條件與覺醒相容度；技能的加 Combo、操作時間、供珠／洗版與屬性增傷只作手動使用價值的次要評分，不自動開 4P 技能。未解析效果不給假定加成；保留其他已解析的隊長子條件。
- HOLD 從獨立原生名單與完整 catalog ID 重讀，換批必須回報批號恰好加一、HOLD 不變、新計時起點與動畫完成。修正換批卡片持續 state 1 的判斷，不再等不存在的 state 1→0；不重送未知結果的點擊。
- host 在原生 phase 9、至少兩名玩家在場、每名在場玩家皆選滿四人、本機 host／未開始旗標和倒數餘裕完整時，按原生 Start 一次；client 或尚未就緒時繼續等待。換批 `9720` 與開始 `9708` 使用原生自繪按鈕幾何、tracking 及成對短觸控，沒有呼叫網路、計時器或隊伍變更函式。
- 首盤等待改從首次觀察戰鬥 scene 起算：未能讀取戰鬥來源 30 秒、等待本機可操作窗口 45 秒；這個起點只建立一次，畫面更新不能延長。配對 120 秒、選滿後開戰 90 秒及整次 15 分鐘界線維持。
- 診斷 schema 4 增加批次、剩餘換批、候選評分、技能可解析性、host 開始資格／回報與首盤起點。新增 10 個獨立 64-byte 原生入口校驗，共 69 個；同步更新打包清單。
- 同份 log 後續手動單次的「未達 8 Combo（7／8）」與「預計 8 Combo」採用了不同範圍：首消 7、含既有珠掉落後共 8。首消 Combo 目標的預覽摘要改為顯示首消數，不改求解與驗收條件；這筆手動搜尋不是 4P Auto 首盤成功證據。
- 已撰寫三批 HOLD／換批回報、原生換批動畫、8 Combo 評分、錯色／12 連誤加分、技能洗版衝突、host／client／就緒／相鄰按鈕與資料改變，以及 43 秒進場延遲後首盤可操作／期限不續期案例。**尚未執行套件、solver、Objective-C SDK／iOS 編譯、CI、UI 或真機驗證。** 僅來源審查、抽取 C++ syntax-only、JSON／Python AST／shell／連結與差異檢查；不沿用 0.5.85 的成功 CI 作本批驗證。
- 下次明確「編譯測試」須執行 4P native／Session、既有完整非 UI、ASan／UBSan、iPhoneOS arm64／簽章。沒有新增或改動面板控制項，可選 `ui_tests=none`；原生選隊／開始按鈕的裝置幾何、動畫、同步與完整一場仍需真機確認。版本維持 0.5.85，未 commit／push、派 CI、打包或修改既有 `E:\ipa` 交付。

## 2026-12-06　0.5.85 編譯測試完成並交付

- 本批授權涵蓋有效達人多色、一般盤內堆疊、智慧單次必要目標與 4P 隨機隊長後 262 選人頁修正。[CI #261](https://github.com/hugotang/padcheaper/actions/runs/47617511815) 第 1 次以 `6f6117a6a286ecb0a73742ee77abaf26afbcb4fb` 通過完整非 UI／原生／Session／Profiles／規劃／solver、ASan／UBSan、iPhoneOS arm64 及嚴格簽章。
- `ui_tests=full`：瀏覽器與 scene／legacy 首次啟動／重開四輪通過。盤內掉落提示、儲存／回退／忙碌狀態及點擊可達性有覆蓋，兩種視窗畫面已檢視。巴マミ × なぎさ的六份模板資料保持原樣。
- CI #260 因測試 fixture 清空目標後仍保留 manual mode，以及智慧單次的最低總 Combo 被 fallback 放寬而失敗；兩項皆已修正並由 #261 重驗通過，原失敗 log 與產物雜湊仍保留。
- Windows／macOS Coral B4／B5 各 24 路線／144 相位及 Magnard B5 回復路徑獨立回放通過；合成疊珠方塊及十顆合併排除通過。原三方塊盤 macOS：800ms：水 1／火 1 方塊、43 步、實際 800ms；2000ms：水 1／火 1 方塊、46 步、實際 1445ms。仍未達三方塊；回歸通過不代表該盤已解出。
- 新交付 `E:\ipa\PADCheaper-0.5.85-orbs` 與 ZIP 已核對來源、attempt、GitHub digest、Mach-O、版本、dylib 及 606 份檔案雜湊／607 個 ZIP 項目；0.5.84 交付不變，CI 保持手動。[版本說明](release-0.5.85.md) · [完整收據](../research/verification-0.5.85.json)
- 離線連結檢查發現 CI 原始產物漏帶巴マミ × なぎさ模板；最終交付由同一建置提交補齊七份檔案並逐檔記錄來源／交付雜湊，六份 JSON／TXT 未變。完成紀錄另補 `build.sh` 的模板複製清單，已做 shell 語法與實際複製核對；這項打包修正晚於二進位來源，不冒充已重跑 CI。
- `deviceVerified=false`；真機達人多色發動／追加傷害、堆疊形狀與 4P 四次選人／完整一場同步仍待驗。下方來源完成段落與交付內文件保留建置時快照；交付根目錄 START-HERE／verification.json 記錄最終狀態。

## 2026-12-06　達人多色求路（來源完成，未編譯測試）

- 使用者要求支援巴マミ × なぎさ隊的實際有效達人多色，並明確選擇保留編隊。第 2–6 格的超覺醒 142、隊伍 JSON 與分享內容不變；目前圖鑑中變身なぎさ #14452 有一個本體 141，實際持有數仍取當回合原生來源。[功能與範圍](master-rainbow.md)
- 有效覺醒逐持有者計入 `50^count`，四色／五色按各相位既有珠消除與重力掉落累計，不合併不同相位的缺色、不預測隨機天降。五色追加比例獨立記錄，作為攻擊基準相同時的偏好；硬性目標、妨礙與回血不退讓。
- 讀取原生 141 上限與 HUD 操作時鐘，候選逐路徑計入拖珠、轉轉等待、穩定及放手餘裕；盤面快取不存路徑時效。四色／五色可使用既有攻擊補搜預算，並依原生時間限制步數。放手前以實際盤面與時鐘重評；額外加成過期只撤除預測，不中斷已合法路徑。預覽／放手診斷明列預測與原生證據界線。
- IDA read-only 核對 JP23.6.1 的限時初始化、HUD／放手計時、累計四色／五色、50 倍持有者輸出及五色 `500×count`／10000 上限；新增 45 組原始碼位元組校驗。[研究收據](../research/master-rainbow-20261206.json)
- 已撰寫模型／快取／時間／原生讀取及真實模板設定的 Session 回歸來源。**尚未執行測試套件、solver、iOS 編譯、UI、CI 或真機驗證；未升版、commit／push、打包或修改交付。** 本輪僅來源審查與 C/C++ syntax-only、JSON、AST、shell、引用／差異靜態檢查；Objective-C SDK 檢查待下一次明確「編譯測試」。前一批 4P／疊珠修正同樣保留待驗狀態。

## 2026-12-06　0.5.84 真機回報修正（來源完成，未編譯測試）

- 三份新 log 的[去識別證據及研究收據](../research/device-regressions-20261206.json)確認兩個問題：4P 停在原生 `267→262`／phase 17；智慧單次 generation 36 的水方塊 ×2、火方塊 ×1 失敗後，generation 37 退到 `leader-attack`，執行目標只剩火連消。原始方塊目標仍在 `teamTurnOriginalGoals`，使用者亦確認未刪設定，因此不改動目標編輯器。
- 4P 接受原生共用 draft handler 的 261／262 入口，但綁定實際 menu 與初始化旗標：261 的 bit 2 必須有，262 必須無。已綁定的過場／選人不可跨角色；同場、席位、視窗、輸入、候選、HOLD 回報、時鐘與逾時條件維持。IDA 核對 `0x100669EEC→0x1004B18F8` 的 262 目的頁及兩者新增 64-byte 入口校驗，完整清單為 59 項。
- 智慧手動單次跨 recipe／leader-attack／shield／unshielded-attack 保留必要形狀、組數及手動總 Combo。沿用智慧模式對單組四連／縱列的輸出偏好處理；一般 Auto 的攻守退讓不變。必要目標未達成就不執行，沒有改寫使用者設定；停止診斷亦保留手動總 Combo 目標。
- 嚴格設定附件 generation 3 保留水方塊 ×2、火方塊 ×1，兩輪只達各一個方塊，未出手；`requested=true/effective=false/no-skyfall-unconfirmed` 證實盤內堆疊被無天降閘門停用。使用者指出一般盤也應計算既有珠掉落；現在普通單人盤可啟用同一套盤內消除／重力模擬，不生成新珠，不再要求無天降或與補珠區完全隔離。診斷／面板明示「既有珠預測」，新天降仍可能連接或改變實際形狀。已確認無天降的路徑仍綁定原生證據，來源失效會撤銷；首消回復、加算、固定攻略、多人及撈珠合約不放寬。
- 已撰寫兩種 draft 角色的過場／原生點擊／四次選人到結算、錯誤角色／dispatch／來源撤銷、手動方塊／T／總 Combo 不可退讓、一般補珠及未知無天降的疊珠預測／放手、UI 提示案例。**這些案例尚未執行**；本批只作來源審查、C/C++ 語法、Python AST、JSON、shell、連結與差異靜態檢查，不是 Objective-C SDK 或真機驗證。
- 上一輪 0.5.84 的編譯測試授權已履行，本批未升版、未執行 suites／solver、未建置／派 CI／打包，`E:\ipa` 交付不動。下次明確「編譯測試」需完整非 UI、native／Session／planning／solver、ASan／UBSan、iPhoneOS 與更新提示的完整 UI；需原盤同預算回放並如實記錄是否達三方塊，不以測試通過代替成功路徑。4P 真機選人及完整一場、實際疊珠形狀仍待驗，CI 維持手動。

## 2026-12-06　0.5.84 編譯測試完成並交付

- 本批明確「編譯測試」授權涵蓋盤內疊珠與 4P loading／隨機隊長過場修正。[CI #258](https://github.com/hugotang/padcheaper/actions/runs/47536206738) 第 1 次以 `78c4b1d60f4bf5687575e4cb38bccd548ab1a4ed` 通過完整非 UI、4P／既有 native、Session、Profiles、規劃、solver、ASan／UBSan、iPhoneOS arm64 建置及嚴格簽章。
- `ui_tests=full`：兩組瀏覽器與 scene／legacy 首次開啟／重開四輪 GUI 全過，新增開關儲存、失敗回退、忙碌禁用與點擊可達性有覆蓋，兩種視窗的新開關畫面已檢視。
- CI #257 在既有編隊輸入框穩定檢查逾時，保留失敗報告與產物雜湊；修正測試的慢速模擬器等待上限後，以本次成功來源重新通過完整 CI，未放寬可見性／點擊／連續穩定要求。
- Windows／macOS Coral B4／B5 各 24 路線／144 相位及 Magnard B5 回復路徑獨立回放通過。新合成疊珠方塊與十顆合併排除通過；原三方塊盤 macOS：800ms：水 0／火 1 方塊、44 步、實際 800ms；2000ms：水 1／火 1 方塊、46 步、實際 1446ms。仍未達三方塊；測試通過不代表此盤已解出。
- 下載產物核對本次 source／attempt／建立時間／GitHub ZIP digest、release snapshot、Mach-O、版本及 dylib 雜湊。新建 `E:\ipa\PADCheaper-0.5.84-orbs` 與 ZIP，核對 592 份檔案雜湊／593 個 ZIP 項目；0.5.83 交付不動，CI 保持手動。[版本說明](release-0.5.84.md) · [完整收據](../research/verification-0.5.84.json)
- `deviceVerified=false`。真機疊珠波次、4P loading／隨機隊長、四次選人、同步與結算停止仍待驗。以下來源完成段落保留當時狀態；交付內文件為建置時快照，START-HERE／verification.json 記錄最終驗證。

## 2026-12-05　盤內疊珠形狀開關（來源完成，待編譯測試）

- 使用者確認指的是盤內既有珠子的掉落，並選擇加開關、預設關閉。新增 `allowCascadeShapes`，涵蓋面板、目前策略、儲存／匯入／匯出與切換品質；舊設定缺值維持關閉。[功能與限制](solver-cascade-shapes.md)
- 只有單人普通盤且原生旗標／技能回合確認無天降時才計入後續形狀及 Exact。未知、多人、轉轉、活動／固定合約及首消回復／加算保留原規則；拖珠及完成放手的原生邊界重查證據，撤銷後仍能清理持珠。
- 新增最多兩輪實際重力盤面的形狀引導，共用原搜尋截止時間；方塊補救不再只選 count=1，改優先缺組數最多的目標。所有結果仍按完整目標、危險珠及重播驗證，未新增隨機補珠預測。
- 已保存原 log 的 28 水／14 火、三方塊目標與失敗路徑，並撰寫 solver、native、session、設定及策略分享案例。尚未證明原盤面有 48 步內的成功解，也未量測成功率或效能。[研究收據](../research/orb-cascade-shapes-20261205.json)
- 來源審查、C++17 solver／測試翻譯單元、C11 model、抽取的原生無天降讀取 helper 語法檢查，以及 JSON／Python AST／機器碼比對均通過；Objective-C 部分僅做來源與括號檢查。測試套件、solver 執行、iOS 編譯、UI／裝置驗證及交付仍待下一次「編譯測試」；本次不重用已完成的 0.5.83 建置授權。

## 2026-12-05　4P loading／隨機隊長過場誤停（來源完成，待編譯測試）

- 0.5.83 附件 `124cc53b` 顯示已正確經 `260/16→267/23` 完成開頁、尋找對手與確認，隨後在 `261/23`、native phase 18、`blocked=true` 停止，尚未選人或轉珠。舊診斷沒有 modalKind／draftPhase 等細節，不能斷言這次究竟是哪個遮罩；使用者另述隨機隊長動畫中斷，沒有第二份 log。[研究與附件收據](../research/four-player-auto-loading-20261205.json)
- IDA MCP 核對原生配對等待視窗 `24/25/26`、建立時的 owner／callback、phase 1 自動關閉、phase 2–6 抽選／選人前動畫，以及真正的連線錯誤視窗。新增被動等待：只接受同活動、首輪、主視窗／席位／輸入身份完整的這些過場，不點擊遮罩。未知視窗、全域遮罩、斷線／離開旗標、讀取失敗和手動接管仍停止。
- 將「活動來源」與「已抽定的關卡／隊長」分階段驗證；原生 message 47 在 phase 0/1 可更新 provisional seed／list，進入 phase 2 之後即固定。只在 phase 7 且原生 shuffled floor、隊長與候選資料一致、動畫及選人時鐘可操作時選人。已選人後回退到入場過場立即撤銷。自確認點擊起共用 120 秒上限，切換視窗或動畫不續期。
- 診斷 schema 3 增加 draftPhase／draftStep、modalKind／owner、hostFlags／implFlags、全域遮罩、等待分類與最近 24 筆變化；部分讀取失敗保留觀察值。新增 5 個原生入口校驗，共 57 個，建置清單包含本次研究收據。
- 已撰寫三種等待視窗、淡入淡出、抽選未定關卡、原生種子更新、動畫後只選一次、逾時不重送、未知視窗／接管／來源改變等回歸案例。**測試套件、solver、Objective-C++／iOS 編譯、CI、打包及真機皆未執行。** 本批只做來源、抽取 C++ 語法、JSON／Python AST、shell 語法、引用與差異靜態檢查；不沿用 0.5.83 CI 當作本批驗證。
- 下一次明確「編譯測試」需跑 4P native／Session 及既有完整非 UI／sanitizer／iPhoneOS 檢查；沒有佈局或控制項改動，可選 `ui_tests=none`。真機需覆蓋 loading、隨機隊長動畫、四次選人、整場同步及結算停止；本次未升版或變更 `E:\ipa`，CI 保持手動。

## 2026-12-05　百江なぎさ × 巴マミ獨立模板（免重編）

- 使用者於 0.5.83 編譯期間要求依 [GameWith 565705](https://xn--0ck4aw2h.gamewith.jp/article/show/565705)製作模板。新增[完整十步開場、手動開場後策略、編隊及分享連結](../templates/mami-gamewith-565705/README.md)，使用現有 0.5.81–0.5.83 JSON 契約；沒有修改 solver、native、圖鑑或觸發另一次編譯。
- 原生格式的 `reserveUntil` 會保留整個位置。使用者選擇美樹さやか前 5 層也可解吸收／無效、之後按敵人狀態使用，因此不設定 B6 保留，也不宣稱等同攻略「B6 起無條件三破循環」。必要解除技冷卻等待維持預設關閉。
- 文章本體／武裝／十步順序與現有圖鑑、即時 Sanbon 技能及覺醒資料一致。採文章文字建議的全能力強化＋超覺醒；エース武裝於第 2 步消耗，第 7 步核對空武裝，最後一步先轉首盤再進供珠輪替。
- 編隊 JSON 匯入／分享往返、JSON 欄位與位置來源、19 SB 十步充能及 12 回合無延遲輪替算術已檢查；資料見[獨立驗證](../templates/mami-gamewith-565705/validation.json)。這些檔案晚於 CI #256 啟動，不能以該 CI 宣稱已跑新模板的原生 parser／Session。真機匯入、開場效果、循環、解除及接續仍待驗。
- 已獨立交付 `E:\ipa\PADCheaper-template-mami-gw565705-r1` 及同名 ZIP，核對 7 份檔案雜湊／8 個 ZIP 項目，ZIP SHA256 `ba7b802ae536ea8d3b05485f31b6846c09b7796341aa816898d0af0942061ded`；不混入 0.5.83 二進位來源快照，既有版本交付不變。

## 2026-12-05　0.5.83 編譯測試完成並交付

- 使用者要求「編譯測試」。[CI #256](https://github.com/hugotang/padcheaper/actions/runs/47518632241) 第 1 次執行以 `ff2051412a7423b974e378a2abb4875669ae6c26` 通過完整非 UI、4P 與既有 native／Session／Profiles／規劃／solver、ASan／UBSan、iPhoneOS arm64 建置及嚴格簽章。4P native／Session 均為零失敗，包含相鄰 Auto／Room 按鈕、錯誤 tracking／dispatch、`16→23` 過渡、錯誤目的頁拒絕與診斷保留。
- 沒有控制項／佈局／瀏覽器程式變更，選擇 `ui_tests=none`，核對四個預期 UI 步驟確實省略；UI 不列為通過。原 0.5.82 CI 成功不當成本次修正證據。
- 下載產物綁定本次 source／attempt／建立時間及 GitHub ZIP digest，核對 release snapshot、Mach-O、版本、最低 iOS 15.0 與 dylib 雜湊；本機版本資料／交付範圍的 10 項測試通過。Coral B4／B5 各 24 路線／144 相位獨立回放與 Magnard B5 回復核對通過。B15 實際 6/6、44 步、2000ms；沒有新增手機效能主張。
- 新建 `E:\ipa\PADCheaper-0.5.83-orbs` 與 ZIP，核對 439 份檔案雜湊及 440 個 ZIP 項目，保留來源及 CI 文件快照；交付狀態由 START-HERE／verification.json 提供。0.5.82 既有交付未更動，CI 仍只有手動 dispatch。[版本說明](release-0.5.83.md) · [完整收據](../research/verification-0.5.83.json)
- `deviceVerified=false`。真機仍需驗正確進入 Auto Match、配對等待、四次選人、原生倒數、完整一場同步及結算停止。下列「來源完成」段落保留當時尚未建置的歷史狀態。

## 2026-12-05　4P 誤入 Room Match 修正（來源完成，待編譯測試）

- 使用者的 0.5.82 附件 `5f00650e` 回報「4P 配對打一場」點了 Room Match；log 停在「原生頁面或操作來源未確認」，receipts 為空、選人及轉珠皆未開始。舊 log 沒有按鈕／頁碼，不能單靠它重建每次點擊。[原生路由更正與附件雜湊](../research/four-player-auto-route-20261205.json)
- IDA MCP 重新核對 action `9625→menu266/variant16` 是 Room Match，`9627→menu267/variant23` 才是 Auto Match。原 native dispatch table 的 `266` 指向 `0x102ACC638`，`267` 才指向原本 reader 使用的 `0x102ACC650`；這也是舊版在點錯後讀取失敗的原因。修正入口、目的頁、允許的 `16→23` 過渡、配對／選人／戰鬥模式及網路等待條件；每次讀取另核對原生 dispatch table。原生矩形的寬高解讀沒有問題，不更改座標換算。
- 診斷 schema 2 增加 `nativePage`／`nativeReadOK`／`lastAttempt`，保留讀取失敗的部分觀察值、嘗試按鈕與前後頁面 receipt。Room Match 有明確停止原因；下一次啟動清掉舊嘗試資料。保留同場來源、按下／放開配對、逐張 HOLD 回報、結算停止及禁止重配限制。
- 已撰寫相鄰 Auto／Room／練習按鈕不同座標、錯誤 tracking、缺少 Auto 禁止回退、dispatch table 不符、`260/16→267/23→261/23`、錯誤模式／頁面、網路等待與診斷保留案例；**尚未執行**。完成來源／原生證據／C++ 抽取語法、JSON、shell 語法與差異靜態檢查；尚未驗 Objective-C SDK、iOS 建置或真機。
- 0.5.82 的 CI #255 已履行上一輪「編譯測試」；其 fixture 同樣使用錯誤路由，舊成功收據不代表本修正已驗證。這次沒有升版、編譯、測試套件、派 CI、打包或修改 `E:\ipa` 交付。下次明確要求編譯測試時，需跑新 4P native／Session、相關既有完整非 UI／sanitizer／iPhoneOS；沒有控制項／佈局變更，可選 `ui_tests=none`。真機入口、配對、選人、整場同步與結果停止仍待驗，CI 保持手動。

## 2026-12-05　0.5.82 已完整驗證並交付

- 使用者明確要求「編譯測試」。[CI #255](https://github.com/hugotang/padcheaper/actions/runs/47512614142) 第 1 次執行，以 `3811488bc622626db47936e9a3a043adb64e42b4` 通過完整非 UI／原生／Session／Profiles／規劃／solver、ASan／UBSan、iPhoneOS arm64 與簽章；`ui_tests=full` 的兩組瀏覽器及 scene／legacy 首開、重啟四輪 GUI 全部通過。CI 保持 `workflow_dispatch`。
- 新 4P native／Session 零失敗，涵蓋配對、逐張 HOLD 回報、候選變更撤銷、四人選滿後資料退役、放手及新盤交接、結果停止與禁止重配；新按鈕的捲動／命中案例通過，scene／legacy 的入口與執行中截圖已逐張目視檢查。這些是 fixture／模擬器驗證，真機仍未驗。
- Windows 可攜套件、九組 Python／JavaScript 模型、兩組本機瀏覽器及前版比較通過。Windows 和 macOS 的 Coral B4／B5 各 24 條路線／144 相位完成獨立回放；Magnard B5 保留有效回血與水四消。macOS Coral B15 實際 6/6、44 步、2000ms，八 Combo 記錄盤實際 7 Combo、39 步、138ms；後者仍未達標，不降低要求或出手。Windows API smoke 沒有 sanitizer runtime，ASan／UBSan 由 macOS 執行。
- 三個同盤同預算形狀案例、前版／本版各兩次，共 12 條路線獨立回放皆滿足原必要條件。兩個合成隊員案例的首消輸出估值提高，並增加步數／搜尋時間；模型估值不代表實際傷害、最高分、手機速度或全域最優。舊八 Combo 失敗盤與這三個案例分開記錄。
- 以全新 `E:\ipa\PADCheaper-0.5.82-orbs` 及同名 ZIP 交付，核對來源／執行次數、artifact digest、Mach-O／版本／簽章、全部檔案雜湊／ZIP CRC／操作連結；0.5.81 既有交付保持不變。套件保留建置時文件快照，以 `START-HERE-0.5.82.md` 與根目錄 `verification.json` 為交付結論。[版本說明](release-0.5.82.md) · [完整收據](../research/verification-0.5.82.json)
- 真機配對等待、選人動畫／短按／幾何、原生倒數、整場逐盤同步、取消／背景及結算後停止仍待驗；`deviceVerified=false`。來源階段紀錄保留如下，不作為當前驗證狀態。
- CI #253 通過 4P Session（零失敗），於 4P 原生測試編譯發現測試輔助函式 `Rect` 與 macOS SDK 型別撞名；改為 `FourFixtureRectangle`，不改產品邏輯或斷言。失敗 log 保留，最終修正提交已由 CI #255 完整重跑通過。本機前版比較、Coral B4／B5 各 24 路線／144 相位及兩組瀏覽器測試已通過。
- CI #254 編譯通過後，選人原生 fixture 暴露配置錯誤：字串物件 `+600` 與視窗 `+256..+743` 重疊，指標覆寫透明度而正確拒絕輸入。把字串區搬到獨立的 `+3000/+3200`，加入視窗完整及已發布 down／等待 up 斷言；產品安全條件不放寬。失敗證據保留，CI #255 已驗證修正來源。

## 2026-12-05　4P オートマッチ打一場（來源完成，未編譯測試）

- 依 `reference/IMG_0422..0425.PNG` 及使用者明確選擇「自動配對、選隊員並打一場」，新增轉珠面板的「4P 配對打一場」。流程涵蓋原生大廳／Auto Match、尋找對手與確認、選四人、等待倒數、本機逐盤轉珠及本場結束停止。啟動意圖不保存或重啟；沒有再配對、重抽、補體、4P 技能／撈珠。[操作與範圍](four-player-auto.md) · [研究收據](../research/four-player-auto-20261205.json)
- IDA MCP 核對 JP 23.6.1 / 107553 的 menu 260／266／261、variant 16、原生按鈕／卡片中心、HOLD 名單、選人時間及關卡抽選。隊列 floor 1 與真正抽選 floor 分別保留，必須核對原生活動、首輪與 shuffled list 才能交接。獨立校驗表已接入生成與建置流程；沒有寫入封包、計時器或多人隊伍。
- 有界選人組合優先考慮固定隊長的屬性／覺醒來源及支援的消法偏好；未知偏好明示回退。每一張選人都必須收到恰好新增該卡的回報。戰鬥使用實際固定隊長及所選四名隊員，不繼承單人面板目標／總 Combo／技能配方，也不修改保存設定。仍不宣稱最高傷害、4P 分數或通關率。
- 已補配對長等待、禁止不確定點擊重送、設定變更撤銷、手動停止／前景／帳號／輸入來源檢查；下一盤要求已確認放手及消除後回到可操作狀態。同一幀放手加 wave／turn 前進只接受同場回報，結算不依賴仍有效的場次時鐘。
- 已撰寫 4P Session／原生 fixtures、候選名單變更拒絕／選滿後資料撤回、智慧單盤隔離與同幀放手換層、面板啟動拒絕／成功關閉／重複啟動／停止案例；UI probe 加入新列捲動、命中及截圖，模擬器腳本補齊 4P 模組。補齊交付文件的 4P 目標連結及既有連結案例。**未執行任何新增測試或 solver、未編譯 iOS、未派 CI、未升版、未打包。** 原生執行檔 SHA256 與 52 個入口校驗已透過 IDA MCP 核對；另有源碼審查、C++ 抽取語法、JSON／Python AST／引用／差異靜態檢查，不能視為功能通過。
- 下一次明確「編譯測試」須包含既有形狀補搜批次及 4P native／Session／完整非 UI／solver／ASan／UBSan／iPhoneOS 建置；新增控制項需 `ui_tests=full`。真機同步、時序、選人動畫／點擊、異常停止與完整一場後不再配對仍待驗。0.5.81 的舊驗證不涵蓋本批，CI 保持手動。

## 2026-12-05　固定隊長解析與攻擊形狀補搜（來源完成，未編譯測試）

- 接續「動手補你發現的缺口」及追加的 0.5.81 log。達因固定版的 `235[1023,0,5,250]` 原先被智慧單次的六色遮罩驗證擋住；現在僅在已確認的 4P 固定隊長，把已知任意珠種 `1023` 轉成與圖鑑一致的六種基本珠充分條件。一般隊長、未知混合／危險珠遮罩及攻擊色數條件不截斷。4P 提示分清隊長來源未確認、條件未完整解析和不適用單人層級；隊員輸出估值仍可選。
- 原生研究補齊橫排：全隊有效等價覺醒按攻擊屬性加成，普通每個 0.9、4P 每個 0.6；`116..120` 各算一個 `22..26`，不是按名稱猜倍數。首消一個連通消除組包含完整橫排便算一組；相連兩排不重複計，附加分支可成立。失效／綁定／未生效第六格不計入；覺醒無效時歸零，動態授予仍停用估值。新欄位納入持珠來源比較和診斷。新增原生函式位元組校驗，舊 0.5.81 驗證收據不回寫。[新增研究與 log 紀錄](../research/attack-shapes-20261205.json)
- 已有完整可執行路線後，在原時間與步數內最多試四個輸出方向，按目前隊員倍率、珠量及盤面形狀接近度排序。L／T／十字／二體／九宮格／橫排／獨立縱列／12 連、Combo／多色／雙色都可參與；「剛好五顆」可細化成同色五顆形狀，「八顆以上」可試九宮格、保留八連要求的橫排或 12 連。六項已滿只准替換被新條件充分涵蓋的一項；不刪必要條件。每個候選重新套回原隊長、指定目標、危險珠、回血及輸出排序，保留原路線。暫時的 Combo／色數／連消方向只以首消達成判斷。診斷加入補搜輪數、候選數及改善數；不宣稱最大傷害或搜尋成功率提升。
- 新附件 `1688b8c1` 最新 generation 93 是嚴格單次成功：26 步、49ms 求路、1833ms 手勢，首消 5 組及盤內連鎖 3 組共 8 Combo，放手已確認。保留的 generation 91 是 8 Combo 目標、火水木光闇心數量 `5/5/4/5/6/5`，數量上限 7，零候選拒絕正確；不降低目標、不賭新天降。累計完成 18 不當成本場次數，`metadata-only` 不代表已驗實際消除／關卡分數。
- 追加附件 `e21be95c` 的達因嚴格單次 generation 118／119／120 均放手確認、無輸入錯誤；分別為 21／15／18 步、86／84／84ms 求路，獨立回放得到首消／總 Combo `5/7`、`5/7`、`4/8`。前兩次木 T、最後闇 L 皆為原嚴格搜尋產生，`baselineKnown=false`，不能當作已按隊員覺醒選形。保留失敗 generation 102 來自不同場次與隊長，盤面 12 火、18 闇，要求四攻擊色而上限只有二色；仍有約 108 秒，零候選拒絕正確。累計完成 39 跨場，`metadata-only` 只支持操作紀錄，沒有實際傷害／特殊分數證明。
- 修正這份 log 暴露的優先順序診斷：4P 嚴格單次不再列出未啟用的 `member-attack-baseline`；智慧單次列為 `optional-attack-quality`，並以 `four-player-no-solo-healing` 說明不使用單人回血估值。這項修改只更正診斷，不改嚴格／智慧求路或輸入政策。
- 接續「下一步」的來源審查再修三處：首消多色的缺色提示改用與精確判定相同的首消範圍，不忽略只在連鎖出現的顏色；可選多色方向先排除不可消／禁止攻擊色，保留所需色數及指定雙色的完整要求；補搜的 Context 建立、庫存／原路評估與形狀篩選之間重查取消／期限，逐候選檢查引導與原始雙重評分的時間，各方向準備耗時納入自己的份額。未延長搜尋預算，不能據此宣稱手機不會超時。
- 已寫原生任意珠種及拒絕邊界、橫排等價／非同屬提供者／無效／綁定／額外技能格、來源改變撤回、形狀細化／六項上限／首消與連鎖／取消期限／完整路線保留、嚴格／智慧優先順序及四個記錄盤面案例。**測試案例尚未執行，未編譯 iOS、未派 CI、未升版或打包。** C／C++ 語法、Python AST／JSON、原生雜湊及差異檢查屬靜態驗證，不能代替上述案例通過；附件舊版路徑的獨立回放也不算新來源的執行驗證。
- 下一次明確「編譯測試」需跑 native／Session／規劃／solver／完整非 UI、ASan／UBSan、iPhoneOS 建置；同盤同預算比較形狀補搜及既有 Coral／Magnard 回歸，量測包含新增原生校驗的讀取成本。此形狀補搜批次本身沒有頁面／控制項變更，可選 `ui_tests=none`；若包含後續 4P 配對面板則須 `ui_tests=full`。真機仍須確認達因智慧單次、4P 窗口與取消、覺醒發動及同步。此形狀批次未擴張多人 Auto／技能／撈珠；後續明確授權的 4P 單場流程範圍見上節，CI 仍保持手動。

## 2026-12-05　0.5.81 已完整驗證並交付

- [CI #252](https://github.com/hugotang/padcheaper/actions/runs/47492266313) 第 1 次執行，以 `e69c16b6c121e00749ba87e0b88aeca7526b6d51` 通過完整非 UI／原生／Session／Profiles／規劃／求解器、ASan／UBSan、iPhoneOS arm64 與簽章，以及 `ui_tests=full` 的兩組瀏覽器與 scene／legacy 首開、重啟四輪 GUI。
- 新增預設關閉、隨策略儲存的必要技能冷卻耐久，支援必要解傷害／屬性吸收、傷害無效、Combo 吸收、覺醒無效與不可消本體技。31 個 Session 情境、原生獨立 Combo／雨龍光心盾與失效覺醒提供者、策略匯出入及原子儲存失敗均執行。每回合重查技能與有效減傷／回血；已知不可消殘留重新規劃而不寫成功，未知或無解仍停止。Magnard 火水覺醒盾在覺醒無效時不可用。減傷發動不等於通用存活證明，真機仍待驗。
- 六色四消引導以輕量索引排序及暫存重用保留原路徑與工作量；Windows 48 條 Coral B4／B5 路徑與修正前一致，舊 B5 六次耗時由 352–440ms 變為 295–332ms。這是本機樣本，沒有手機或統計效能結論；macOS 仍使用原 800ms／2000ms、48 輪與相位驗收。
- 新增的 ATK／主副第三屬性／覺醒／隊長遞增與填補差異案例、3P／4P／ThreeSolo 智慧單次、時鐘更新、來源改變、持珠取消、一次即停與多人技能／Auto 拒絕均隨上述套件執行。真機仍待本機窗口、同步、原生讀取／操作耗時、發動與傷害確認。
- 首輪 Windows 測試抓到選擇器仍忽略純 Combo 前沿，已修正並保留失敗日誌。4P 原盤在 macOS 得到 **7 Combo、39 步、89ms、2 次回溯**；Windows 為 7 Combo、39 步、53ms。C++ 與獨立 Python 回放一致，仍未達原訂 8 Combo，維持 `goals-unmet` 與停止，不宣稱此盤修好。48 步、800ms 及最多兩次回溯不變。
- 另兩份 0.5.80 紀錄皆 `input fault=0`，最後三次手勢均已放手確認。單人保留失敗的木闇五連＋雙獨立縱列已搜尋 6 個單轉轉取色方案，419ms／800ms，最近路線缺闇縱列。4P 保留失敗要求四攻擊色，但木僅 2、光僅 1、無轉轉，最多三色三連，因此零候選拒絕符合盤面；保留失敗不等同最新手勢或目前仍在戰鬥。
- Windows 與前版 `419b7d2` 求解器皆通過，九組 Python／JavaScript 模型測試通過。MSYS2 PATH／缺少 diff 的包裝中斷已保留，改以 Python 比較完成日誌後接續 Coral 驗收。Windows API smoke 不含 sanitizer，macOS ASan／UBSan 另有通過證據。
- Coral B4／B5 在兩平台各 24 條路線、144 相位通過獨立回放；Magnard B5 兩種缺血量及武裝回復通過。macOS B15 為 6/6、44 步、2000ms。小型兩隊員估值耗時比較保留原始 12 筆資料，不當作手機效能證明。
- 已建立不可覆寫的 `E:\ipa\PADCheaper-0.5.81-orbs` 與 ZIP／雜湊，核對 588 份檔案雜湊及 589 個 ZIP 項目。新增攻擊模型說明、研究收據與離線回放資源均來自同一建置提交；套件保留建置快照，完成狀態由 START-HERE／verification.json 提供。舊版 0.5.80 交付未改動。
- 交付連結檢查補上 CI 產物未附的 37 份研究／歷史驗證快照，全部取自建置提交並逐份記錄來源與交付雜湊；dylib 與原始 CI ZIP 不變。
- CI 仍只有手動 `workflow_dispatch`，`deviceVerified=false`。[版本說明](release-0.5.81.md) · [完整收據](../research/verification-0.5.81.json)

- 早期 CI 證據均保留：#250 通過原生／Session／sanitizer，但舊 B5 的 800ms 驗收超時，未建置 dylib；#251 在規劃套件通過、原生套件執行中主動取消，以納入追加的雨龍光心盾及覺醒無效下禁光／禁心案例。兩輪均不計作完整成功。
- 已目視核對瀏覽器編隊／編輯／試算與 scene／legacy 盤面預覽、輸入焦點截圖；新冷卻等待開關位於截圖外的「技能與回復」區，預設值、切換與儲存由原生 probe 驗證，未宣稱已目視核對其捲動後位置。範圍記於交付的 `verification/visual-inspection.json`。

## 2026-12-04　逐隊員輸出與 3／4 人智慧單次（來源審查完成，未編譯測試）

- 接續使用者「動手」及 4 人 log：以目前 ATK、主副第三屬性、有效覺醒和支援的隊長 Combo／多色遞增比較首批輸出；必要目標、危險珠、額外毒／荊棘損失和有用回血仍優先。數值不包含完整傷害、擊殺／存活證明或 4 人特殊消珠分數。[模型及範圍](member-attack-planning.md) · [原生研究](../research/attack-planning-20261204.json)
- 3 人及原生單人續玩可使用手動智慧單次的攻守回血規劃；無盾敵傷證明仍限普通單人。4 人只用本機單邊隊長與五位實際隊員，不加入單人 HP 配方，也不把額外主動技當助人。新讀取入口不授予開技或 Auto；本機回合、輸入、持珠及操作窗口於求路和原生輸入前重驗。持珠中隊伍讀取失敗會保留原始所有權供取消放手。
- 0.5.80 附件 `616b5c4b`：完成 11 次、`input fault=0`，最後 8 Combo 目標只找到 6 Combo；51ms／800ms、零回溯、本機仍剩約 27.93 秒。已保存盤面，讓 Combo 目標接入原有最多兩次前沿回溯；步數、時間和完整目標不變。新增案例核對合法交換與獨立消除結果，尚未執行，沒有宣稱此盤已求得 8 Combo。
- 本輪來源審查修正攻擊資料整體 `memcmp`：改為欄位比較，避免 C／C++ 填補位元引起誤取消。隊伍讀取完成後採用新讀到的多人時鐘與盤面狀態；同一隊長內共用原生欄位的固定／遞增倍率不錯誤合成。案例區分填補差異與真實 ATK／覺醒／隊長倍率／來源改變，並涵蓋時鐘更新、原生 3P／4P／ThreeSolo、單邊隊長、Combo 來源撤回與一次即停。
- C 模型、C++ 求解器及兩個可攜測試翻譯單元、原生讀取 C++ 片段通過 `-fsyntax-only -Wall -Wextra -Werror`。原生 binary／函式 SHA-256 與完整 attack guard header 比對通過；34 個 Objective-C／Objective-C++／標頭片段詞法括號、314 個文件連結、JSON／Python 語法、案例註冊及附件盤面一致性通過靜態檢查。Objective-C／Objective-C++ 仍需 Apple SDK 編譯；寫好的測試並未執行。CI 保持只有 `workflow_dispatch`，未編譯、派送、打包、升版或修改已交付的 0.5.80。
- 待明確「編譯測試」後執行完整非 UI、sanitizers、iPhoneOS 及對應 UI 驗證，包含原 800ms 記錄盤面、單人既有回血／解除／轉轉／固定攻略回歸與新評分效能。真機仍需 3／4 人本機窗口、單人續玩、來源切換、持珠取消與操作耗時驗收。

## 2026-12-04　0.5.80 已完整驗證並交付

- [CI #249](https://github.com/hugotang/padcheaper/actions/runs/47301286281) 第 1 次執行，以 `ab46224d3663f09c15ebbec632bf9f2b4f9fa249` 通過全部非 UI 原生／Battle／OrbSession／Stage／Profiles／規劃／求解器回歸、ASan／UBSan，以及 iPhoneOS arm64 編譯與簽章。智慧單次的技能封印、來源改變、持珠取消、轉轉等待、一次即停及多人拒絕均在 Session 案例內執行。
- `ui_tests=full` 的編隊／回放瀏覽器與 scene／legacy 首開、重啟四輪 GUI 均通過，包含四鍵快捷列、忙碌時收合、原生載入遮罩／關閉／重試／過期回呼，以及內嵌屬性框、圖鑑星數、變身／武裝改屬、320–844px、離線回退與儲存契約。卡框來源、固定版本、SHA-256 與授權隨包保留。
- Windows 與 `010cd5e` 比較已完成。macOS B15 實際結果為 6/6、44 步、2000 ms；Magnard B5 兩個缺血條件及 Coral B4／B5 各 24 路線、144 相位均經獨立回放。單次耗時差不作為統計速度提升證據。
- 保留 #248 的失敗：相同 solver 在舊 B5 盤面的 800ms 三次測試中兩次逾時，2 秒三次均成功，當輪其他原生／Session 套件通過。完整重跑維持原來源與所有時間／驗收標準，沒有刪除失敗或放寬搜尋；這項效能波動仍需在手機確認。#246 的鍵盤取樣與載入標題問題已修正，#247 主動取消的證據亦隨包保留。
- 已建立不可覆寫的 `E:\ipa\PADCheaper-0.5.80-orbs`、同名 ZIP 與雜湊，核對 553 份檔案雜湊及 554 個 ZIP 項目。建置快照與交付完成紀錄分開保存；手機驗證仍為 false。[版本說明](release-0.5.80.md) · [完整收據](../research/verification-0.5.80.json)
- 交付前連結檢查發現 CI 產物漏附離線回放四個工具檔與說明，已從同一建置提交補齊並記錄來源／交付雜湊。`ios/build.sh` 同步補上兩項複製步驟，供下次建置使用；Bash 語法檢查與實際兩項複製命令已通過，五個輸出檔與來源逐位元組相同。這項封裝清單修正晚於 CI，不冒充新的 iOS 編譯。現有 dylib、原始 CI ZIP 及工具來源內容不變，交付版已核對所有工具位元組及 HTML 相對資源。
- iPhone XS／iOS 16.6 首次及反覆開隊伍的耗時、真機觸控、隊長發動、傷害與回血仍待確認。本次不擴張多人操作範圍。

## 2026-12-04　0.5.80：已授權完整編譯測試

- 使用者明確要求「編譯測試」。此批包含尚未交付的普通搜尋／診斷回放、原生與 Web UI、編隊屬性與載入改善、智慧單次，以及四鍵快捷列／屬性精簡。新版本為 `0.5.80-orbs`，採完整非 UI、sanitizers、iPhoneOS 建置與簽章及 `ui_tests=full`；CI 仍僅手動 dispatch。[版本範圍](release-0.5.80.md)
- 已重新產生內嵌頁面，本機編隊與回放頁瀏覽器測試通過，涵蓋新增載入與屬性案例。九組 Python／JS 模型及 Windows 可攜套件、記錄盤面與 `010cd5e` 基線比較已通過。B15 與基線均 6/6、44 步、2000 ms；Magnard B5 原缺血與 33,885 缺血對照分別保有 40／15 步及 48,242／33,885 回血估值，Coral B4／B5 各 24 路線、144 相位通過。這些不是手機速度或傷害驗證。追加原生卡框後已重新產生頁面，完整編隊瀏覽器測試再次通過（320–844px、遠端圖片阻塞／失敗／恢復、內嵌卡框解碼與縮放、圖鑑／變身星數、無障礙及儲存契約）；release metadata／package coverage 的 10 個案例也再次通過。macOS／原生 GUI／交付仍待完成。
- 已保存前輪 CI #242 的失敗 log 與 GUI 證據：唯一錯誤為 `stageFloorSelect` 轉換到視窗座標後高度 `43.99999999999997pt`，實際可見、未裁切且命中本按鈕；Stage probe 的尺寸比較加入 `1e-6pt` 浮點容差，保留 44pt 目標、可見範圍及命中斷言。前輪非 UI 約 27 分鐘，總工作時限調為 60 分鐘，讓其與原有 20 分鐘 GUI 上限、建置／上傳能完整執行；不改各功能或測試步驟期限。
- CI #243（`f582a02`）通過前段模型、input、battle、rules、profiles，於低血心珠規劃的舊提示文字斷言停止：產品改稱「嚴格求路」，測試仍尋找「手動」。已更新提示斷言並明確驗證 `recoveryActive=false`，保留原目標相等與無 HP 資料仍可預覽的檢查；沒有改動規劃邏輯。該失敗輪不作為完整通過證據，待修正提交重跑。
- 同步掃描發現 Session 案例也保留舊提示斷言，已更新並核對實際目標仍等於設定值。為避免等待已知會失敗的提交，主動取消剛啟動的 CI #244（`8051fa5`），改用包含兩處修正的新提交完整重跑。
- CI #245（`a639c39`）通過規劃、求解器、Coral B4／B5 普通路線、原生記憶體／敵傷／輸入校驗，於 Session 測試編譯發現智慧單次案例誤寫未定義的 `UntilMultiFishingWait`。改用現有 `MultiFishingSessionWait`，沿真實測試狀態前進到持珠等待，再撤回隊長證據；該工具未到等待即會報錯，沒有放寬取消／放手斷言。Session 尚未執行，修正提交需完整重跑。
- CI #246（`8082852`）通過完整非 UI／Session、sanitizers、iPhoneOS 編譯與簽章及兩組瀏覽器；首次 scene GUI 在鍵盤焦點固定 0.8 秒取樣時讀到返回按鈕 top=-3px，隨後截圖已復位，其他 GUI 斷言通過。修正 probe 為最多 3 秒內觀察至少三幀、200ms 穩定且完整可見的幾何，保留原縮放、邊界與命中條件；不修改頁面位置、焦點、捲動或產品樣式。新增報告中的焦點座標與取樣時間，持續裁切仍會失敗。此輪為失敗證據，尚未完成四輪 GUI／交付；修正測試來源須完整重跑。
- 檢視 #246 的原生載入截圖另發現標題被無固有寬度的多行狀態壓窄為「隊伍編…」。載入區新增 360pt 的偏好寬度，窄螢幕仍依安全區兩側 24pt 邊距縮小，保留原高度與關閉命中要求；GUI 追加完整標題不可截斷斷言。已主動取消前段執行中的 #247（`fd5a7d7`），以包含這項修正的來源重新完整驗證；尚未交付。

## 2026-12-04　四鍵快捷列與精簡角色屬性（來源完成，未編譯）

- 浮動膠囊採方案 B：移除常駐向下箭頭，寬度從 300pt 縮至 252pt，維持「轉一次／自動／推進／設定」四個至少 44pt 的觸控區。閒置時主球展開／收合、齒輪開設定；執行中齒輪位置切換為收合圖示，只收合而不中斷工作，主球仍立即停止。保留快捷列間隙穿透、狀態刷新不自動展開，以及狹窄視窗／中央位置的上下排列。390pt 螢幕主球靠邊時可同列；不承諾任意拖曳位置都能同列。
- 共用按鈕依畫面所示意圖處理：收合圖示顯示後才完成工作，該次點擊仍只收合；舊齒輪點擊遇到新工作則刷新為收合，不開設定、不停止。設定呈現共用一次已讀快照，避免第二次讀取意外走入停止分支。其他入口的既有停止行為保留。
- 使用者提供 PADDashFormation 及 Chrome 目前分頁後，實際核對其卡片：`CARDS_*.PNG` 僅有角色圖，另用 `CARDFRAME2.png` 疊主／副／第三屬性。已以固定上游版本及 SHA-256 引入原樣素材，替換暫定底部色條與自繪文字角標；712×412 圖集的 100px 格、102px 橫距／104px 縱距按比例裁切，原生圖示位置為左上／右下／左下，無屬性使用銀框。框圖內嵌而不依賴網路，離線仍保留編號與屬性；完整描述保留於 aria-label／title。附來源與授權於 assets/NOTICE.md。
- 參考其編號與星數資訊層次：六欄及最近使用把完整編號、金色 `7★` 等圖鑑星數放在頭像下方，搜尋／選取放於文字區，避免小圖遮擋；稀有度只讀現有 team-catalog，不為此建立試算模型或變更儲存結構。試算頁採所選形態星數，並維持變身／武裝改色後的屬性。
- 搜尋與選取摘要改顯示「木／闇／木」等短文字；搜尋按鈕的 `aria-label`／`title` 與選取摘要的螢幕閱讀器文字保留完整角色與屬性角色描述。圖片失敗後成功載入會清除過期失敗提示。黏著頂欄、戰力摘要、單格編輯抽屜、原生載入遮罩、背景解碼及延後建立試算索引均沿用。
- 已更新原生 probe 的四鍵寬度／觸控、靠邊同列、閒置主球收合、各忙碌階段共用收合及狀態切換案例；瀏覽器案例涵蓋 320–844px 原生卡框／編號／星數與套用角標不重疊、圖片載入前後、短文字與完整無障礙描述、有效屬性及零額外儲存／套用。**案例僅撰寫，尚未執行。** 下一次明確「編譯測試」須連同前兩批重新產生內嵌頁面，以 `ui_tests=full` 跑瀏覽器、原生 probe、既有非 UI 回歸及 iPhoneOS 編譯；XS／iOS 16.6 的實際排版、切換與載入耗時仍待實機確認。
- 靜態檢查完成：兩個 JavaScript 檔案 `node --check`、CSS 的 317 條規則／1172 個宣告解析、178 個唯一 HTML ID、兩個 Objective-C 檔案的詞法括號、文件相對連結及 `git diff --check`。這些不代表 Objective-C 型別編譯或 UI 測試通過；未執行套件／瀏覽器／GUI、未建置／派 CI／升版／打包，這批尚未 commit 或 push。

## 2026-12-04　單人智慧轉一次（來源完成，未編譯）

- 使用者確認加入單次攻守規劃，但排除自動敵方對策與解除要求。轉珠頁提供「嚴格設定／智慧攻守／跟隨模板」，以全域策略庫的可選 Boolean 原子儲存；舊設定沿用原模式，需選智慧攻守才啟用，不改已存目標、策略或編隊。
- 普通單人智慧單次接上共用隊長發動、有效攻擊覺醒、HP、首批有用回血排序及明訂低血心珠。配方未達成時依適用來源改求雙隊長攻擊＋盾、具獨立生存證明的無盾進攻、最低盾；沿用現有搜尋品質與撈珠流程。只執行本次盤面，不開技、不選敵、不接下回合，不新增吸收、武裝 L 或不可消回復目標。指定／隊長總 Combo 仍核對加減來源，無盾進攻才讀敵傷上限。[行為與限制](team-turn-planning.md)
- 按下時綁定當前回合、隊伍與 HP，求路、等待、出手及放手前重驗隊長、有效覺醒、技能來源／次數與所用敵傷證據。來源失效、手動停止或背景切換會撤回工作；已持珠走原有清理放手。技能封印／用技限制不會誤當成不能轉珠。智慧選項在已確認的多人／續玩場景停用單次按鈕，實際點擊仍以新讀數拒絕，既有嚴格多人單次範圍不變。
- 已補 Session 案例：嚴格／智慧差異、一次即停、不開技及不追加解除／吸收、明訂心珠與進攻權重、總 Combo 來源、601／600 與首消回血邊界、求路中／出手前／持珠後來源改變、取消的晚到結果、技能封印、模式切換、殘留固定攻略、轉轉取色與持珠等待撤回、多種不支援模式與未知資料。儲存／UI 案例涵蓋真 Boolean、互斥、舊資料、失敗回復及三個選項的顯示。**以上案例僅撰寫，尚未執行。**
- 本批已完成來源檢視、18 個 Objective-C／Objective-C++ 與 fixture 檔案的詞法括號檢查、Session 註冊／include 順序、文件相對連結、工作流程 YAML 及 `git diff --check`；不代表 Objective-C++ 型別編譯或功能通過。CI 仍只有 `workflow_dispatch`。未執行 solver／套件／瀏覽器／GUI、未編譯或打包，未升版。
- 下一次明確「編譯測試」需跑 Session 與原生資料／輸入／放手校驗、profiles／儲存、共用 planner／solver、完整非 UI 回歸及 `ui_tests=full`，並連同下節編隊 UI 重新產生內嵌頁面與執行 GUI／瀏覽器測試。實機需確認單次三種來源、技能封印、轉轉等待與取消、普通單人生命週期，以及 XS／iOS 16.6 的選項排版、求路耗時和隊伍頁載入。

## 2026-12-04　角色屬性框與隊伍頁載入改善（未編譯）

- 已檢視最新 `3a40529` 及 `01c3635`／`b37f9df` 的 UI 修改，保留 Lv.99／Lv.120 超覺醒預設與原生分區定位修正。角色頭像新增主屬性色框，左上／右下／左下分別標示主／副／第三屬性；每個標記包含文字，重複屬性與明確「無屬性」均保留，空格不加框。編隊、本體／武裝編輯、搜尋、最近使用採圖鑑屬性，試算頁採所選變身與武裝改屬性後的結果。標記也保留在離線編號佔位上；使用覆蓋層，維持原本 100px 圖片裁切／102px 圖集間距與外層選取框。
- 使用者回報 **iPhone XS／iOS 16.6，每次開啟隊伍約黑屏 1–2 秒**。源碼顯示每次會載入約 8.5 MB 內嵌頁面，提前建立完整試算索引，並先試算空白隊伍再收取儲存內容；此為可能的等待來源，尚無該裝置的效能量測。新增原生載入文字、轉圈與可立即關閉按鈕，內嵌 UTF-8 解碼移到背景；收到這次文件的 `rendered` 確認後才移除遮罩，不以遠端圖片或完整網頁 load 事件判斷就緒。
- 正常開啟先呈現儲存隊伍，經兩次動畫幀讓頁面有繪製機會後，再建立試算模型與更新戰力摘要；切換試算／關卡頁或讀取試算 API 時仍同步取得目前結果。主動技能索引改為首次解讀技能才建立，僅投影既有技能效果的 view 不再另建同一份大索引。直接由關卡比較開啟仍先完成使用者要求的比較內容。未縮減圖鑑，也沒有快取或重用上次未儲存的頁面。
- 載入失敗與 WebKit 內容程序中斷可明確重試；載入超過 12 秒提供繼續等待／重試選擇，正常載入沒有額外定時等待。重試換新 WebView，移除舊 handler，配合文件 ID、目前 WebView 與關閉狀態拒絕舊回呼；程序中斷後提示重新載入會回到已儲存資料。保留原本獨立 key window、關閉後回到遊戲、儲存確認及單人套隊限制。
- 已補瀏覽器案例：延後初始化、遠端圖片懸而未決仍可呈現、僅建一次試算索引、零額外儲存／套用、屬性順序與離線回退、單／雙／三／無屬性、變身與武裝改色；模型案例涵蓋索引延後／重用。原生 GUI probe 補上載入中立即關閉、失敗重試、過期回呼／取消導航、程序中斷後手動復原，以及重開後內容顯示與操作恢復，並加入載入／失敗畫面截圖。**案例僅撰寫，尚未執行。**
- **驗證邊界：** 本批完成 JavaScript `node --check`、CSS 規則與宣告解析、178 個唯一 HTML ID／view 引用、14 個組裝標記、兩個 Objective-C 檔案的詞法括號及 `git diff --check`。未編譯 iOS、執行測試套件、派 CI、升版或打包。下一次明確「編譯測試」需先重新產生內嵌頁面，執行編隊／技能模型、瀏覽器 320–844px 與鍵盤視窗、完整 native GUI probe（`ui_tests=full`）、既有非 UI 回歸與 iPhoneOS 編譯。手機須確認 XS／16.6 首次及反覆開啟、離線、載入中關閉、重試與鍵盤焦點，並量測可見內容及可操作時間；目前不宣稱已消除實機延遲。

## 2026-12-04　搜尋候選保留、輕量排序與診斷回放，來源待編譯測試

- 已檢視 `b37f9df`、`01c3635` 的原生及編隊 Web UI 重構，診斷回放頁沿用深青石板、薄荷綠與暖金配色；獨立放在 `ios/tools/solver-replay/`，不接入遊戲操作。
- 通用 beam 選取改排索引並重用每次 Solve 的暫存空間。既有普通補搜／回溯保留四分之三主要候選，在其餘配額中額外保留最多六條對未達成目標有更高進展的路線。原目標、轉轉相位、最終攻守／回血排序及輸入／放手驗收不變，沒有增加搜尋輪次或預算。效能與命中率尚未量測。
- 新增 `beamSelection` 累計選取／複製／耗時及最後 16 輪記錄，範圍不含專用引導／多次取色。候選與已選結果分別保存；執行記錄補齊取色格與顏色，供離線回放。
- 回放頁接受完整 runtime JSON、搜尋 JSON、執行歷史或複製診斷文字，可逐步看珠路、目標、攻守層級、各轉轉相位缺色與候選淘汰。缺資料明示未知，不借用另一候選評估，也不重新推算傷害或生存。
- 已撰寫 C++ 選取、Session 診斷、JS 資料及瀏覽器回歸案例，**均未執行**；C／C++ `-fsyntax-only`、JS `node --check`、HTML／DOM 對照、Objective-C 詞法括號與差異空白檢查完成。未編譯 iOS、執行 solver／測試、派 CI、升版或打包。下一次明確「編譯測試」須比較 `010cd5e` 與本批在 B5、Coral B4／B5／B15 的同盤同預算結果，連同下列 UI 重構跑 `ui_tests=full`、完整非 UI、sanitizers 與 iPhoneOS。流程仍只接受手動 dispatch。[設計、使用及驗收範圍](solver-search-replay.md)

## 2026-12-03　原生懸浮控制面板與編隊 Web 工作台現代化重構，來源待編譯測試

- 統一原生與 Web 的深青石板＋薄荷綠＋暖金設計系統（`PHOrbEditorUI.h`、`PHOverlay.m`、`PHFormationController.m`、`editor.html`）。原生懸浮球與快捷列保留 44pt 以上無重疊觸控區；`PC` 主面板導入頂部黏著的四分區快速跳轉列（總覽／戰鬥／外觀／診斷）、即時隊伍與轉珠策略摘要橫幅、Bento 三欄工作台啟動卡（含 SF Symbols 與即時副標），橫向介面放寬為 428pt。
- 編隊 Web 工作台（`editor.html`、`editor.js`、`team-view.js`）改為黏著毛玻璃頂欄與獨立隊伍識別卡，於「編隊總覽」新增四格即時戰力摘要列（等效 SB、最終總 HP、基礎減傷、滿耐性項）及一鍵跳轉試算按鈕；單格編輯抽屜維持 390×390 鍵盤視窗可達預算，新增本體／武裝一鍵育成預設（Lv120／Lv99／武裝滿覺醒／保留 CD，整合撤銷紀錄）、搜尋一鍵清除、結果副資訊，以及徽章與潛覺即時關鍵字篩選；試算頁補上五屬色點與滿耐性高亮。
- 已同步擴充 `ios/tests/overlay_probe.m`（分區導覽與摘要橫幅斷言）與 `ios/tests/editor_ui_tests.js`（即時戰力摘要、一鍵育成預設、搜尋清除、徽章／潛覺篩選斷言）。
- 依來源優先工作流程，目前已完成 JavaScript `node --check`、HTML 14 個組裝標記與 178 個 DOM ID 對照、Objective-C 括號／識別字靜態檢查與 `git diff --check`；**尚未編譯 iOS、尚未執行瀏覽器或模擬器測試套件、尚未派送 CI 或打包 dylib**。待使用者明確要求「編譯測試」時，需以 `ui_tests=full` 執行完整瀏覽器（320–844px 視窗與鍵盤視窗）、iOS 模擬器雙生命週期 probe、非 UI 原生／求解器回歸、ASan／UBSan 及 iPhoneOS arm64 建置，並於實機確認觸控與轉珠面板切換體驗。
- **2026-12-04 CI #240（`47151345425`，提交 `7e51804`）修正紀錄：** 該輪通過完整非 UI 原生／Battle／OrbSession／Stage／Profiles／求解器回歸（`ios/test.sh`）、Coral 驗收與 iPhoneOS arm64 dylib 嚴格編譯（`ios/build.sh`），於瀏覽器測試 `ios/tests/editor_ui_tests.js:424` 失敗——超界限突破角色（`#14442`）點擊 `#preset-max-99` 降為 Lv.99 時仍保留自動超覺醒（`-1`），觸發 `validateCard` 的 Lv.100 限制而未套用變更。已於 `ios/editor/editor.js` 讓 `#preset-max-99` 在角色具超覺醒時同步設為不啟用（`superAwakening: 0`），並讓 `#preset-max-120` 在超覺醒未手動指定時恢復自動（`-1`）；另於 `ios/src/PHOverlay.m` 的 `jumpToSection:` 補上 `[self.panel layoutIfNeeded]` 確保初次展開即跳轉時的內容尺寸同步，並在 `editor_ui_tests.js` 補齊錯誤隱藏與超覺醒狀態斷言。已在本機完成 `generate_editor.py`、Playwright 完整瀏覽器測試（`editor_ui_tests.js`、`solver_replay_ui_tests.js`）及 Python／Node 模型回歸；iOS 模擬器 GUI probe（`ios/gui-test.sh`）與完整 CI 重跑待新提交派送驗證。

## 2026-12-02　0.5.79 一般單人攻守與敵傷預判已交付

- 手動 CI #239 第一次執行在 `5478358a125ae567b0b92ed55ff6f42c7df95365` 通過原生來源、Battle、OrbSession、Stage、Profiles、規劃與求解器的完整非 UI 回歸，亦通過 ASan／UBSan 及 iPhoneOS arm64 建置與簽章。本次略過瀏覽器與模擬器 UI。[CI #239](https://github.com/hugotang/padcheaper/actions/runs/46834657463)
- 九份內建模板的實際技能資料，在每回合開技兩次、三次的 18 個案例均通過。單人 Auto 同盤驗證了無盾攻擊、需要首消回血、致死退守及敵傷未知退守。當回合盾缺少發動來源時，601 HP 對 600 敵傷可進攻，剛好 600 HP 且沒有可確認回血或敵傷未知時會在落手前停止。持珠前後改變資料的案例也已通過。[共用回合規劃](team-turn-planning.md)
- Windows 逐一求解並獨立回放普通 6×5 自由起點、無障礙的 27 光 3 心盤，4,060 種排列全部首消光心。附件 7833-1 B5 的武裝無效盤在 macOS 以原 800 ms 預算找到 40 步路線，三個轉轉相位均有水 L、獨立水四、心四與首批 6 Combo，最低回血估值 48,242。明訂測試水屬二體攻擊權重為 1。Coral B4 與 B5 各自通過 24 條路線及 144 個相位的獨立回放，B15 達成六色四消。[版本說明](release-0.5.79.md)
- 交付資料夾為 `E:\ipa\PADCheaper-0.5.79-orbs`，另附同名 ZIP 及 SHA-256。已核對 390 個檔案雜湊、391 個 ZIP 項目及 CI 附件的來源。敵傷預判目前涵蓋無天降終層的普通敵人與已辨識招式，實機隊長發動、回血、解除時點與承傷待驗。[完整收據](../research/verification-0.5.79.json)

## 2026-12-02 一般單人攻守衝突的敵傷預判

九份一般單人模板與自訂模板共用同一判斷。先求同時進攻與減傷的路線。兩者衝突時，若放手後的 HP 下限嚴格大於本回合所有敵人的合計傷害上限，才選無盾進攻。需要回血時，所有可能的盤面相位都必須有首消心珠，並在實際放手前重算。證據不足會改求最低隊長盾。[敵傷預判範圍](enemy-countermeasures.md)

中間版已通過完整非 UI 回歸及 arm64 建置。此節加入的敵傷、首消心回血下限與輸入邊界尚待新提交的完整 CI 及手機實測。[中間版 CI #237](https://github.com/hugotang/padcheaper/actions/runs/46823356499)

CI #238 通過原生敵傷及輸入邊界測試。單人 Auto 在隊長盾缺少發動來源時提前丟棄隊長資料，601 HP 面對 600 傷害的案例因此停在求路前。已讓規劃器保留資料進入敵傷判斷，同盤覆蓋可承受、敵傷未知、剛好致死三種結果。完整重測待執行。[CI #238](https://github.com/hugotang/padcheaper/actions/runs/46832299536)

## 2026-12-02 一般單人模板進攻與退守，已授權編譯測試

- 一般單人 Auto 依當回合的雙隊長、可用攻擊屬性、有效覺醒及用技次數，先求進攻，再求已確認的減傷盤。模板額外要求的消法或總 Combo 做不到時，先保留仍可發動的隊長攻擊。每次重新求路都套用當回合的必要解除、危險珠、低血設定及敵方 Combo 對策。
- 新增九份內建一般單人配方及一個自訂 Combo 盾的回歸。雨龍兩份配方均涵蓋完整進攻、三心仍能做 T、27 光 3 心退守與只剩兩心的停止，並核對退守時的加 Combo 來源。手動 CI #233 驗證了較早提交的水四與隊長條款。本次攻守切換需在新提交執行完整非 UI 回歸與 iPhoneOS 建置。實機隊長發動、傷害、回血量與敵人下一擊仍待驗證。[共用規劃](team-turn-planning.md)
- 另以自由起點、三心分散的原盤測試，發現分開表示的兩個三消條件曾漏掉可行路線。現有多色補搜已接入這種同消條件，測試同時使用光心及火水兩種配色，並獨立回放首消。
- CI #236 已通過九份一般單人配方與自訂 Combo 盾的攻守整合測試。Coral B4 的 0.5.59 第 12 回合在 800 ms 的三次搜尋均只找到五色四消，建置因此停止。修正後，持其他色時先補庫存較少的顏色，搬運距離表只在稀有珠位置改變時重算索引。Windows 在原 48 步、800 ms 內三次找到同一條六色四消，B4、B5 各 24 條路線與 144 個相位通過獨立回放。修正後的完整 macOS 回歸與 iPhoneOS 建置待驗。[CI #236](https://github.com/hugotang/padcheaper/actions/runs/46817809729)

## 2026-12-02 0.5.79 共用隊長條件與解除回合，已授權編譯測試

- Windows 可攜求解器、模型、形狀與 API 回歸，以及 Coral B4、B5 驗收已通過。附件 7833-1 B5 按原設定 48 步、beam 512、800 ms 自行求解。原缺血 115,533 時找到 40 步路徑，三相位均有獨立水四及首批 6 Combo，最低回血估值 48,242。缺血上限設為 33,885 的對照案例用 15 步達標，同樣保有水四。兩條路線均經 Python 獨立回放。
- 此批改動集中在求解器、回合規劃與複製診斷。手動 CI 選 macos-15，執行完整非 UI 回歸、ASan／UBSan 及 iPhoneOS arm64 建置與簽章，略過瀏覽器及模擬器 UI。本節記錄派送前的狀態。手機上的隊長發動、解除時點、實際回血與傷害待驗。[版本說明](release-0.5.79.md)

## 2026-12-02 一般單人模板的隊長攻擊與減傷，來源待編譯測試

- 修正複合隊長技的讀取。可獨立確認的減傷、攻擊消法及總 Combo 會個別進入求解，未支援的效果會保留原配方。覺醒、隊長來源和用技次數會隨回合重新核對。
- Himmel 的四色減傷與五色攻擊、萬聖 CIEL 的暗兩組與三次開技、猫猫推薦助人的暗縱列及 15 總 Combo 均接入共用規劃。加 Combo 依實際有效覺醒和首批目標取證。日版 23.6.1 的回復倍率處理函式 `0x10061176C` 使用當回合原生用技次數，附件也記錄同層下一回合的計數由零重新開始。[各模板的發動條件](team-turn-planning.md)
- 已寫入原生讀取、必要目標合併、首消加算及一般 Auto 入口的回歸案例。C 模型、可攜 C++ 求解器、相關原生 C++ 片段與求解器案例通過語法檢查。iOS 建置、實際執行回歸及手機上的倍率和減傷驗證均待完成。

## 2026-12-02 單人 Auto 解除回合的水四、隊長發動與回血，來源待編譯測試

- 0.5.78 附件 `c99116b4` 的 7833-1 B5、第 11 回合是武裝無效。舊路線已做到火水、心四與水 L，下一穩定回合實讀武裝無效為零。保證 13 水的原盤有一條 17 步替代路線，獨立回放在水、暗、心三個轉轉相位都能多取得獨立水四，保有首批 6 Combo 和同等最低回血估值 33,885。舊路線共 11 步，只在水相位有水四，放手當時為心相位。B8、第 17 回合僅 6 水、2 光，能用來回復的 L 必須消耗 5 水。
- 一般單人 Auto 將已確認的雙隊長條件與解除、回血列為必要目標。達標後依序比較額外荊棘與毒損、缺血範圍內的首批回血、有效攻擊覺醒與步數。不同 L 配色共用原時限。若尚缺可行的攻擊四消，可沿已保留的手勢繼續搜尋或更換起點，最後按原回合條件評分。
- 潛覺先解除不可消後，原禁消屬性在盤內確定連鎖產生的四消及獨立縱列可計入進攻。原本可消的首批心珠可依有效回復資料計入回血。新增 `lastUnmatchableRecoverySuccess`，下次通過放手及原生讀數確認後可回查該回合的盤面、路徑與權重。
- 17 步路線來自附件的手工延伸與獨立回放。新求解器在原 48 步、beam 512、800 ms 下的自行搜尋、傷害與回血排序、禁消解除後連鎖及手機實際發動均待驗證。舊版未保留 B5 的逐色攻擊權重，回歸案例使用明訂的水屬性權重。[共用回合規劃](team-turn-planning.md)
- 已核對附件與案例中的原盤、強化珠、轉轉、路徑、搜尋設定及回復係數。C 模型、C++ 求解器與兩組可攜案例通過嚴格語法檢查。Objective-C／Objective-C++ 部分完成詞法括號檢查，本批尚未執行測試或建置 dylib。

## 2026-12-02 0.5.78 共用隊伍規劃、不可消與回血已交付

- 手動 CI #232 第 1 次執行在 `c361dfe0683fdfcb1e4749c817fcaaa238593352` 通過原生、Battle、OrbSession、Stage、Profiles、planner 與 solver 的完整非 UI 回歸，亦通過 ASan／UBSan、iPhoneOS arm64 編譯與簽章。此批選用 `ui_tests=none`，略過瀏覽器與模擬器 UI。[CI #232](https://github.com/hugotang/padcheaper/actions/runs/46664089063) · [驗證收據](../research/verification-0.5.78.json)
- 本輪執行了技能充能不足、剩餘禁消回合變動、解除後盤內連鎖、首批回血估值及低血目標合併等案例。CI #231 揭露的低血回歸已修正，儲存配方與當回合的臨時回血目標可分別讀回。先前 CI #229–231 的排隊與失敗紀錄見下方 12 月 1 日的開發紀錄。
- Windows 與 macOS 都在 2000 ms 內找出 Coral B15 原盤的 **6/6、44 步**解，且六個轉轉相位皆通過獨立回放。B4、B5 各通過 24 條路線、144 個相位的回放，武裝 L 的滿血與受傷盤也已重播。
- 已核對兩份 GitHub artifact 的來源提交、建立時間與 ZIP 雜湊。`E:\ipa\PADCheaper-0.5.78-orbs` 及同名 ZIP 通過 401 個檔案雜湊、402 個 ZIP 項目與 CRC，以及 24 個操作文件連結檢查。安裝及交付狀態見套件內的 `START-HERE-0.5.78.md` 與 `verification.json`。
- 手機仍待驗證實際解除、隊長倍率與減傷、回血量及持珠耗時。附件 B6 缺少該回合的完整盤面與有效潛覺資料，待取得新紀錄才能重播。七點改善的本版範圍與後續項目見 [版本說明](release-0.5.78.md)。

## 2026-12-01 0.5.78：共用隊伍規劃與回血，已授權編譯測試

- [CI #231](https://github.com/hugotang/padcheaper/actions/runs/46658764015) attempt 1（`fe2fc3a7c9a91b6ad1bfcc2d77b6bcd157b2c412`）新增共用 Session 案例已執行，既有低血回血的三個斷言失敗：共用追加的心三被當成可編輯基礎配方，明訂心四也保留了冗餘的心三在首項。修正來源讓 `baseGoals` 保留原配方、求路仍使用完整臨時目標；心四只在完全覆蓋組數／長度時合併普通心連，較多組或較長要求保留。保留既有斷言，另補 planner 組合案例；該輪未建置 dylib，失敗證據已保存，修正提交重跑。
- [CI #230](https://github.com/hugotang/padcheaper/actions/runs/46656975518) attempt 1（`5cc963bf172ba7e89cc73acd6222f48c926dc46e`）通過 solver、ASan／UBSan 與原生來源測試，B15 在 macOS 也求得6/6、44步／2000ms；新增 Session 案例四個 `auto=[... mutableCopy]` 被 Clang `-Wauto-var-id` 擋下。改用明確 `NSMutableDictionary *`，保留嚴格警告與所有斷言；該輪未建置 dylib，失敗 log／artifact 已保存，修正提交另跑完整範圍。前一輪 #229 在 macos-26 排隊超過13分鐘仍無 runner，確認未執行後取消；#230 起使用既有支援的 macos-15。
- 使用者明確要求將已實作的七點改善範圍納入編譯測試。七點是分階段方向，本版包含首批回血估值、共用隊長／機制與目標優先級、有效四消／縱列偏好、B15 搜尋及回合診斷；完整傷害／敵人階段模型、短期技能安排、獨立周回速度設定及完整入場前能力總覽仍未完成。詳見 [本版範圍表](release-0.5.78.md)。
- 本機 MinGW 可攜模型／solver、形狀引導、API smoke、B4／B5 原盤驗收通過。B15 原盤於 2000 ms 預算內求得 **6/6、44 步**，六個共享相位獨立回放通過；B4／B5 各 24 條路線、144 相位獨立重播通過。此結果不代表手機效能或實際通關。
- 待執行完整 macOS 原生／planner／Session／solver、ASan／UBSan、iPhoneOS arm64 建置與簽章。手動 workflow 選 `runner=macos-26`、`solver_only=false`、`ui_tests=none`；本批無 UI 修改，瀏覽器與模擬器測試列為略過。此節首次寫入時尚未派 CI 或交付。下方「未編譯」保留為來源階段歷史。

## 2026-12-01 共用隊伍條件、不可消回復與回血排序：來源已改，未編譯

- 依使用者「適用於所有隊伍 template」接到一般單人 Auto 的共用規劃，依目前雙隊長、有效覺醒、潛覺與 HP 產生臨時目標。單組四消／一般直行可改為輸出偏好，必要隊長條件、方塊／十字／精確／獨立直行／多組等要求保留；機制回合優先隊長、解除、回血與較短路線。固定攻略保留各步契約。詳見[共用回合說明](team-turn-planning.md)。
- 補不可消潛覺 41：任一當前可消攻擊屬性之有效 TPA 四消，單組足以覆蓋全部剩餘回合時，先解除、再核對盤內後續連鎖；不把禁消珠當首批，也不借自然扣回合。必要解禁消本體技能因原生充能不足遭拒、且為唯一未完成必要規則時可嘗試該路線，不冒充開技收據。未知或殘留效果停止；未要求解除且沒有提供者時仍保留普通禁消規則。現階段不支援該分支的撈珠、特殊／傷害珠或首批加 Combo 證明組合。
- 附件 `3717186d` 是 7833-1 B6／turn12，禁消水暗心 mask50，HP 736584／1155576，第 2 格 #14408 技能 67077 充能1／CD2而停在規則判斷；保留的搜尋是上一回合 B5，不能當成本盤。#14360 的覺醒133隊長條件為火**與**水，火四解除後仍需實際消水。紀錄不含本盤完整搜尋與當前潛覺41來源，不能宣稱本盤已找到解。
- 新增可用時的首批回血估值：每人原生 RCV、靜態隊長倍率、全隊回復、本人心四覺醒、現行回復增減。未支援減益／條件／弱化等停用估值；不計入危險珠生存預算。輸出四消／縱列為有效覺醒形狀權重，不是完整傷害計算。共用隊員 profile 單次讀取避免來源競態，完成放手前另加原生證據重查。指紋與來源見[研究紀錄](../research/healing-planning-20261201.json)。
- 後續源碼審查補上既有模板 `source=body, skill=0` 的原生充能不足回報，附帶武裝未蓄滿仍可核對當前本體；錯誤 ID、武裝／自動來源、充能已足不借此替代。回血追加不再綁定隊長／輸出條件能否簡化，固定相容步驟也共用，禁止四消／嚴格單組契約保留；超過目標容量明確停止。新增直接設定、任意名稱的手選／自選 profile、未知隊長、固定回血與 inactive descriptor 案例，仍未執行。
- 收尾審查修正組合規劃與拒絕來源：已加入的不可消潛覺四連不再被武裝回復的第二次簡化移除；同盤兩種潛覺解除目前明確停止，保留完整目標與專屬停因。原生／Auto 狀態比對加入已知禁消剩餘回合；必要規則的拒絕另綁定規則索引，不讓後來的非必要規則拒絕更新舊證據。新增回合數改變、先必要後非必要拒絕、相同狀態可繼續及雙重機制案例，均待執行。
- Coral B15 六色四消的面板引導新增特殊珠索引及移動荊棘傷害處理，最多分配原預算一半；獨立段修復與 transport 保留原限制。普通補搜保留較佳安全候選與各目標進度。原盤案例保留，未執行求解，不能宣稱 6/6 或加速。
- 已撰寫 planner／native／Session／solver 案例，**均未執行**。C 模型、C++ solver／可攜案例及原生讀取純 C++ 區段通過嚴格語法檢查；Objective-C／Objective-C++ 僅作詞法括號檢查。未編譯 iOS、執行測試套件／solver、派 CI、升版、打包、commit 或 push；0.5.77 的成功不涵蓋本批。下次明確「編譯測試」需跑完整非 UI、ASan／UBSan、iPhoneOS，workflow 可選 `ui_tests=none`（本批無 UI 修改，略過不算通過），另檢查 B15 實際完成度及獨立相位重播；手機驗解除、隊長／回血與讀取耗時。

## 2026-12-01 0.5.77：武裝回復與 HP 回血，完整編譯測試及交付完成

- [CI #228](https://github.com/hugotang/padcheaper/actions/runs/46616843121) attempt 1 在 `e1a6a1145eabd274c4758f74e2993655b995e7aa` 通過完整非 UI 原生／Battle／OrbSession／Stage／Profiles／求解器、ASan／UBSan、iPhoneOS arm64 編譯／簽章、瀏覽器及 scene／legacy 各首次開啟與重啟共四輪模擬器 UI。新增 planner／native／Session／固定攻略／fishing／solver／面板案例已執行，詳見 [收據](../research/verification-0.5.77.json)。
- macOS CI 附件原盤：滿血 15 步／258 ms；受傷心四 12 步／300 ms，均在原 800 ms 預算內完成；獨立重播兩條路線、共 6 個共享轉轉相位，確認首消火水、回復 L、受傷心四及危險珠規則。這是離線路徑證據，不能推定手機傷害／回血量或持珠耗時。
- CI #227 揭露新增回血讀取與潛覺各自讀取 profile，可能掩蓋收集中途來源變更；改為同次收集共用單一 profile 讀取，保留雙次證據比對，並保留失敗 log。修正後另開新提交執行完整 CI。
- 已建立 `E:\ipa\PADCheaper-0.5.77-orbs`、同名 ZIP 與 SHA-256；核對 523 個檔案雜湊、524 個 ZIP 項目／CRC、18 個目前操作文件連結。artifact 的來源提交、attempt、建立時間及 GitHub ZIP digest 一致，0.5.76 交付保留原樣。套件保留建置當時文件快照，最終狀態以 `START-HERE-0.5.77.md` 和根目錄 `verification.json` 為準。
- 手機待驗：水／光兩種 L、實際隊長倍率／盾、正常回合扣減與解除、受傷心四、下一回合恢復原目標、固定攻略及持珠讀取耗時。`device_verified=false`；下方「未編譯」為歷史來源階段紀錄。

## 2026-12-01 0.5.77：共用武裝回復回合，已授權編譯測試

- [CI #227](https://github.com/hugotang/padcheaper/actions/runs/46615214195) attempt 1（`00bb85ae645f06df8bb9ec3a7d37f87c089dd4ad`）附件求解／獨立重播、solver／sanitizer 已通過，原生資料變動案例失敗。新增心四讀取先取一次 profile，稍後潛覺再取一次，可能讓第一次收集中途變更的來源被吸收，兩次結果同為無潛覺。改為每格每次收集共用同一個 profile 讀取，讓回血／潛覺來源一致，保留雙次收集比對；案例另記變更編號並確認變更已觸發。該輪未建置 dylib，失敗 log 保留，修正後由新提交重跑完整範圍。
- 使用者明確要求「編譯測試」，本批升為 `0.5.77-orbs`，手動 workflow 選 `runner=macos-26`、`solver_only=false`、`ui_tests=full`。此節首次寫入時尚未派 CI；下方來源階段紀錄保留為歷史，完成後補本版收據。見 [版本說明](release-0.5.77.md)。
- 本機 MinGW 可攜模型／solver、形狀引導、API smoke、B4／B5 原盤驗收通過。新增附件原盤實際求解：滿血 15 步／174 ms，受傷心四 12 步／189 ms，預算均為 800 ms；Python 獨立重播兩條路線、共 6 個共享轉轉相位，確認首消火水、有效 L、受傷心四及危險珠規則。這些是本機結果，不是 iPhone 實測；macOS 同來源重跑列為 CI 必要門檻。
- Windows 首次腳本因 MSYS `PATH` 缺少 `dirname`／`mkdir` 未執行，補齊工具路徑後成功；紀錄保留。Objective-C／Objective-C++、sanitizer、iPhoneOS 與完整 UI 尚待本版 CI。

## 2026-12-01 共用武裝回復回合與 HP 回血：來源已改，待編譯測試

- 依使用者補充，改為所有啟用 `assistRecoveryL` 的單人模板共用，不再以 Magnard 隊伍／技能編號判斷。求路前讀取雙隊長當前原生技能、有效覺醒與攻擊屬性；只有完整可辨識的條件才臨時簡化一般輸出的單組四消／T／橫排／直行／L／三連，再補回實際隊長條件。方塊、十字、精確消珠、獨立直行、多組、顏色與 Combo 等額外條件保留；不改已儲存模板。未支援的 HP、用技次數、回血量、隊伍組成、遞增倍率與重複發動等條件保留原目標。詳見 [機制與限制](assist-recovery.md)、[原生與附件證據](../research/assist-recovery-turn-20261201.json)。
- 附件 `6d53eefc` 保存的失敗是 0.5.74、7833-1 B4／Auto turn10：HP 462134／462134、武裝無效 5 回合且 `fresh=false`，第 2 格 #14408 的水／光各有 4 回合 L 回復量。原目標為水直行＋火四＋心四，舊配置要求 L 獨自回復 5 回合。現在本隊的臨時條件可為 **水 L5＋火3** 或 **光 L5＋火3＋水3**；水 L 同時滿足水條件。其他隊依各自條件和有效 L 顏色產生目標，不能一律套火水配方。
- 已知 HP 低於當前上限便安排回血；有當下有效的心四增回復覺醒 29／104 時加心四，否則以一般心連消回復。滿血可省略純回血用途的單組心目標，但隊長需要的心、原定多組回血及使用者較強的低血設定仍保留。封覺醒、綁定、被解除的武裝不提供額外回復覺醒；未知隊員不抹掉其他已確認的心四提供者。不估算回血量或下一擊存活。
- 固定攻略接入同一 HP 判斷，但保留所有階段目標、留珠與敵人對策；禁止四消的蓄技步驟使用一般心連消，嚴格一 Combo／僅一組 L 的步驟保留其原定單組限制。普通模板在變更基礎目標後重新計算敵方與總 Combo；簡化後的隊長條件要求首批消除，普通求路及多次取珠使用同一份目標與回復證據。
- IDA 核對 23.6.1：`0x1006075E8` 才是正常回合扣減（舊研究所提 `0x1005F5C68` 為快照回復）；正回合且非 fresh 時另計 1 回合，L 目標至少仍為 1。故本例可用 L4＋正常扣減1，兩者分開記錄。新增 3 個 64-byte guard 與原始程式碼一致，4 個函式完整 hash 與本機 Mach-O 核對。結束後仍須在同場下一穩定回合實讀武裝無效為 0；殘留、重施或未知狀態停止。HP、上限、隊長技能／提供者或回合證據改變會撤銷待執行路徑。
- 新增 planner／native／Session／固定攻略／solver／fishing／overlay 案例，包含不同隊長與 L 顏色、無加 Combo 的覺醒條件、固定版本、滿血／受傷／未知、來源改變、放手清理與恢復原目標，**均尚未執行**。模型、求解器及其案例、原生純 C++ 讀取區段通過 `-fsyntax-only -Wall -Wextra -Werror`；Objective-C／Objective-C++ 僅完成詞法括號檢查，不能代替 SDK 編譯。JSON／Python 語法、案例接入、文件連結、guard 位元組與差異空白已檢查。
- 本批未編譯 iOS、執行測試套件或求解器、派 CI、升版或打包；0.5.76 的先前驗證不涵蓋本批。下次明確要求編譯測試時，需跑完整非 UI／sanitizer／iPhoneOS 建置，並實際求解附件雙轉轉盤與獨立重播；轉珠面板說明有變更，CI 選 `ui_tests=full`（Stage 專項不涵蓋此面板）。手機仍待驗兩種 L、受傷心四、回合扣減／實際解除、原目標恢復、固定攻略與持珠讀取耗時。

## 2026-12-01 0.5.76：Special 選關／單關周回，編譯測試及交付完成

- [CI #226](https://github.com/hugotang/padcheaper/actions/runs/46593862986) attempt 1 在 `7e43da9f4fafa8c3cf6f8c6af5d87e21914f475b` 通過完整非 UI 原生／Battle／OrbSession／Stage／Profiles／求解器、ASan／UBSan、iPhoneOS arm64 編譯及簽章、Stage 專項模擬器 UI。瀏覽器及完整四輪 GUI 矩陣按 `ui_tests=stage` 略過，未列為通過。新增的起點／周回／新套隊／新開場／結果計次／返回同一地城／體力與停止案例已在本次來源執行；詳見 [收據](../research/verification-0.5.76.json)。
- 先前 #224 attempt 1 的兩個失敗來自尾關測試未等待結算點擊；修正時序並明確檢查 Next。#225 完整非 UI／編譯通過，但 UI 發現模式切換鈕只有 32pt，已提高最低高度優先級；另將 Start 點擊檢查移至選好關卡、正確啟用後。從新提交重新跑完整選定範圍，失敗 log／artifact 與來源保留於交付證據，沒有放寬產品等待、原生輸入或成功收據條件。
- 已建立 `E:\ipa\PADCheaper-0.5.76-orbs`、同名 ZIP 與 SHA-256。核對 405 個檔案雜湊、406 個 ZIP 項目／CRC 及 38 個目前操作文件連結；GitHub artifact 的提交、attempt、建立時間與 ZIP digest 一致。交付物內保留建置當時文件快照；最終狀態以 `START-HERE-0.5.76.md` 及根目錄 `verification.json` 為準。以下「未編譯」條目為當時歷史，已由本節完成狀態接續。
- 手機待驗：Special 實際關卡名稱／起點、助人／挑戰、每場套隊與變身開場、同關兩場結算、總清單返回、出售／Next／Clear、指定次數停止、首通免費轉收費及手動中斷。自動測試不證明手機技能、傷害、生存或全關卡通關，`device_verified=false`。

## 2026-12-01 0.5.76：Special 選關／周回，已授權編譯測試

- [CI #225](https://github.com/hugotang/padcheaper/actions/runs/46589244649) attempt 1（`0b2a7a36d1cc9735c48de9136e30a3c658a9b732`）完整非 UI 回歸、sanitizer、iPhoneOS arm64 建置與簽章通過；Stage 模擬器面板有 3 個點擊目標斷言失敗。報告確認模式切換鈕實際高 32pt，原 44pt 限制與 UIKit 內建高度偏好同優先級；提高為 999，顯示時保留 44pt、隱藏時仍讓 stack 的 1000 級零高度生效。另兩項是尚未選關的 Start 正確停用、hitTest 落在容器，測試改為選好關卡與次數後再核對同一按鈕的尺寸／遮切／點擊，不改停用條件。新增選關與周回就緒畫面；失敗 artifact／報告已保存，未交付此輪 dylib，修正後另開新 run。
- [CI #224](https://github.com/hugotang/padcheaper/actions/runs/46588976626) attempt 1（`749ee3f8d7f7375c71245e8211efe28e2689b248`）在 Stage Session 測試的兩個斷言失敗：指定尾關案例只觀察結算 t=6，t=7 已切回清單，卻預期完成原本需等待一秒的 Next 點擊。修正案例為 t=7.2 仍在結算、明確確認 `PHStageResult`，再於 t=8 返回清單；後續 Start 時間同步順延。保留原斷言與產品等待／收據條件，沒有放寬保護。該輪未執行之後的原生／求解器／iOS／UI 步驟，失敗 log 已保存；修正後提交另開新 run。
- 使用者本次明確要求「編譯測試」。將下方兩批 Special 改動升為 `0.5.76-orbs`，手動 workflow 選 `runner=macos-26`、`solver_only=false`、`ui_tests=stage`，驗證完整非 UI 回歸、sanitizer、iPhoneOS 建置與簽章及 Stage 面板。此項寫入時尚未派送新 CI；下方「未編譯」條目保留實作當時紀錄，完成後另補本版收據。
- 已確認既有 [CI #223](https://github.com/hugotang/padcheaper/actions/runs/46423545371) attempt 1 在 `e9cad39d229c01ce7a16d95e4cde0d79298d3da2` 通過，僅涵蓋 0.5.75 及此前來源，不涵蓋本次未提交改動，也不代表已交付 0.5.75。新版將依自己的提交與 CI 結果驗證。
- 發佈說明與手機待驗流程見 [0.5.76](release-0.5.76.md)。既有 `E:\ipa` 交付保持原樣，新版通過全部選定步驟後再建立獨立交付。

## 2026-12-01 Special：固定單關周回（未編譯）

- 在 Special 子關卡清單開啟「轉珠 → 推進」，選「單關周回」、固定子關卡與次數，再按「開始周回」。已 Clear 的關卡也可選；次數預設 5，可選 1／3／5／10／20／50／100。模式、關卡與次數僅存在本次面板／執行中，不保存為下次啟動設定。關卡明確綁定地下城＋子關卡，不輪流打整個地下城的所有難度。詳見 [操作說明](stage-progression.md)。
- 每場核對新的非空入場 hash、目前選用策略、獨立套隊成功紀錄，以及與該場相符的原生 phase81 通關結算；返回原清單並重新讀到 Clear 後才計一次。既有 Clear、失敗退出、舊場結算、同一入場重播均不能計次。完成指定次數即停止，其他關卡不會被選取，也不把周回次數算成完成整個地下城。
- 原生返回總清單時只重新開啟綁定地下城的可操作列；不走下一個未 Clear 地下城，也不使用結算頁「再戰」。新增獨立周回選關／地下城動作，沿用既有原生列、捲動、單人路由與按下／放開校驗。Special 已 Clear 列也讀原生有效體力；首通免費、後續恢復收費或折扣改變時重新計算，體力不足即停止，不補體力。BOX、未知視窗、活動關閉、手動輸入／Stop、背景、帳號／隊伍／篩選／策略變更沿用停止規則。
- 已補 [周回 Session 案例](../tests/stage_special_repeat_tests.inc)、[原生案例](../tests/stage_special_repeat_native_fixtures.inc)、[面板案例](../tests/stage_panel_probe.inc)與 [真實 OrbSession 開場案例](../tests/orb_stage_start_tests.inc)：已 Clear／首通、連續兩場、指定次數、返回上層仍選同一地下城、新套隊與開場收據、過期入場／結算拒絕、每場出售重置、首通免費轉收費及停止條件。**案例已撰寫，尚未執行。**
- **驗證邊界：** 已完成源碼審查；政策／資料宣告及有界名稱讀取通過 C++ `-fsyntax-only -Wall -Wextra -Werror`，16 個變更的 Objective-C／C++ 與案例檔完成詞法括號核對，案例註冊、文件連結、版本 JSON、手動 workflow 及差異空白已確認。未編譯 iOS、執行套件、派 CI、升版或打包。下一次明確「編譯測試」需跑 Stage Session／原生、OrbSession／Battle／求解器回歸及 iPhoneOS 建置，手動 workflow 至少選 `solver_only=false`、`ui_tests=stage`。手機仍須驗同一已 Clear 關卡連跑、首通免費轉收費、總清單返回、套隊／變身開場重置、出售／Next、計次停止及中斷；舊版本驗證不涵蓋本批。

## 2026-12-01 Special 子關卡清單：選擇起始關卡推進（未編譯）

- 推進面板新增 Special 專用「起始關卡」選單，顯示原生關卡名稱、體力及 Clear／未開放狀態。預設仍自動選第一個未 Clear；也可指定後面的可入場未通關關卡。使用目前儲存並選用的策略，策略只適用後面一關時可直接選該關，不再先被前一關的適用範圍擋住。操作見 [推進說明](stage-progression.md)。
- 所選範圍只含本地下城、由該關起的原生資料順序；每關讀到新的 Clear 才繼續，不回頭補前面的關卡、不跨地下城。只完成後段時不把整座地下城計為已完成。面板選擇不儲存；換頁／換帳號／隊伍／篩選／關卡順序後必須重選，已 Clear、未開放、體力不足或下一關策略不適用時停止。
- 原生指定選關新增獨立動作，沿用實際列、捲動及按下／放開校驗；一般推進仍要求第一個未 Clear。IDA 重查日服 23.6.1／107553 的 `0x1002A273C` 與 `0x1002A0994`：可選列為反向顯示清單，action `9626 + index` 讀取 `impl+43072` 的關卡 ID。名稱依 `0x1002A1EB0` → `0x10023DF24`／`0x10023D8AC`，使用 floor 記錄 +0 的共用字串 offset、跳過 `#…#`／`$…$` 前綴；採有界唯讀，名稱讀不到時用序號／ID 顯示。
- 已補 [Session 案例](../tests/stage_special_selection_tests.inc)、[原生選關案例](../tests/stage_special_selection_native_fixtures.inc)及 [面板案例](../tests/stage_panel_probe.inc)：中途起點、反向列與非連續 ID、套隊收據／Auto、策略限定單關、Clear 延遲／倒退、完成後段、過期選單、名稱回退、體力／活動到期及手動 Stop。**案例尚未執行。**
- **靜態核對：** Stage 資料宣告、選關政策及有界名稱讀取以 C++ `-fsyntax-only -Wall -Wextra -Werror` 檢查；13 個修改的 Objective-C／C++ 與案例檔完成詞法括號核對。已確認案例註冊、文件連結、差異空白及原始執行檔 SHA-256，既有 114 個 Stage guard 全數吻合。Foundation／UIKit／完整 Objective-C++ 未編譯，以上不是執行測試或手機成功證據。
- **待驗證：** 下一次明確「編譯測試」需跑 Stage Session／原生、既有 Orb／Battle／求解器回歸與 iPhoneOS 編譯；有面板改動，手動 workflow 至少選 `solver_only=false`、`ui_tests=stage`。手機須驗 Special 實際名稱與選關、助人→挑戰→套隊／Auto→結算→新 Clear→下一關，以及後段完成不回頭。此批未升版、未派 CI、未編譯／執行套件或打包，既有版本的 CI 結果不涵蓋本批。

## 2026-11-30 0.5.75：珊瑚 B8 武裝無效確認、B15 面板六色四連補搜（待手動 workflow）

- **B8 不是求路失敗。** `7801-1` 的 0.5.74 手機紀錄停在 `parts / target-and-recover`、Auto 第 21 回合的 `turnWaiting`：已放手，固定攻略在下一個穩定盤面讀了敵人，卻沒有讀武裝無效剩餘回合。這份 log 無法分辨當時是已解除、仍有殘留，還是敵人再次施加。
- 現在放手紀錄、回合、戰鬥身分、輸入及樓層相符後，才在同層或緊接的下一層重新讀取。只有實讀 `0` 才確認這盤；正數或讀不到都停，不重點部位、不重放技能，也不把自然消退算作 L 的回復量。`fixedPlanProgress.lastStop` 保留出手前回合數及結果：`assist-void-remaining` 帶實讀數字，`assist-void-unreadable` 的 `observedTurns` 為 `null`，不會被稍後的手動轉珠歷史洗掉。[Session 案例](../tests/orb_fixed_diagnostics_session_tests.inc) 涵蓋同層、跨一層、殘留、讀取失敗、換場與手動停止。
- **B15 是面板「轉一次」，不是模板步驟。** `wave=14`、`scope=once`、`onceFollowsTemplate=false`；六色各一組四連，普通 800 ms 達 3/6，延長 2,000 ms 達 5/6（缺暗）。後者 41 步、碰一次荊棘（傷害上限 15,925）、最多消 3 毒；含撈珠共 5,550 ms，沒有可執行解。已將 [7×6 原盤及兩條路徑](../tests/orb_coral_b15_solver_tests.inc) 收為案例。只有單人面板、單個動態轉轉、六色各一組四連的既有普通補搜，才優先探索上一輪缺少、盤上非轉轉珠剛好四顆且最分散的一色；此盤為暗，補搜紀錄可見 `focusFourColors=16`。不加時，不改模板、撈珠或危險珠門檻，5/6 仍不能出手。
- **本批只做靜態核對。** 已逐格對照日誌、兩條手機路徑及測試資料，檢查 C++ 語法、Objective-C++ 詞法括號及版本 JSON；未執行 solver／Session 套件、編譯、打包或派 workflow。[#222](https://github.com/hugotang/padcheaper/actions/runs/46372223087) 的成功只適用 0.5.74。請在本批提交上手動選 `solver_only=false`、`ui_tests=none` 跑非 UI 回歸及 iPhoneOS 建置；UI 未改，略過不算通過。仍須驗 B8 真機回合數與進度、B15 原盤在原預算能否達 6/6 及耗時；未交付新 dylib。

## 2026-11-30 0.5.74：修正 workflow #221 的手動轉一次測試資料

- [CI #221](https://github.com/hugotang/padcheaper/actions/runs/46368965292)（`21378b2`，attempt 1）：Stage Session／原生、Orb solver/model 及 Orb 原生測試已通過；`orb-session-tests` 在手動轉一次案例報出 19 個失敗斷言。之後的 iPhoneOS dylib 編譯及 UI 步驟未執行。
- 兩組案例從 `PHOrbSession.snapshot` 取 `profiles`，但完整策略庫只在 `PHRuntime` 組裝 UI 狀態時加入。傳給 `configureProfiles:` 的是 `nil`，因此案例沒有切換至所要求的來源。現改為保留啟動測試時傳入的策略庫，只修改全域旗標；先核對 Session 回報的來源，再檢查模板 L、過期步驟拒絕、持珠時撤銷及求路未達標後再試。不變更產品求解器、設定驗證或出手條件。
- **驗證範圍：** 修正後僅靜態核對兩組測試的設定來源、Objective-C++ 詞法括號及 diff 空白；未執行套件、編譯或打包。請從修正後的分支 HEAD 手動開新 workflow，選 `solver_only=false`、`ui_tests=full`，不要重跑仍綁定舊提交的 #221。

## 2026-11-30 0.5.74：珊瑚 B9 等效 L、手動轉一次的目標來源（待手動 workflow）

- 珊瑚 `7801-1` B9 部位步驟的 0.5.73 手機紀錄：普通求路在光／木／火之間分割 800 ms，最深 9／9／10 步；延長撈珠的候選做到五色及心四連，沒有 L。已將該 [7×6 盤面](../tests/orb_coral_b9_fixture.h) 留作回歸，不含帳號與原生日誌。當原本已要求一個多色 L，且每一色都有已確認提供者、可消、單獨足以回復，普通及撈珠共用這個原目標。否則仍枚舉足量的指定色組合。不放寬首消、危險珠、所有色序重播或出手門檻；無解時另列各輪最接近原目標的安全候選進度，不把它當作可執行路線。
- [手動轉一次](../templates/coral-fixed-gamewith-585607/README.md)：新增全域「目前盤面設定／跟隨模板」選擇，舊設定維持前者。後者只使用本次原生單人固定攻略完成前置動作、尚未出手的盤面步驟；須重新核對策略、回合、盤面、隊員、敵人／目標及該步所需效果。不能從樓層猜步驟、重播技能、延續 Auto 或套用到多人。普通讀盤／預覽仍用面板目標。
- **靜態核對：** 已將 42 格珠色、轉轉位置／色表、強弱化值及原停機候選的 9 步路徑逐項與日誌比對。C 模型、C++ solver 及可攜案例通過 `-fsyntax-only`；版本清單及差異空白已檢查。未執行求路或量測加速。
- **待驗證：** 新增 B9 規劃、撈珠重播、模板與自訂來源、過期或拖珠中狀態改變、設定儲存與 UI 案例，未執行。此版本亦包含下方兩批 Stage 變更。手動 workflow 請選 `solver_only=false` 及 `ui_tests=full`；手機需驗證 B9 原盤在原時限能否找到完整解、模板模式只轉一次及 Special 真實入場。未派 CI、未產生 dylib、未變更已交付版本。

## 2026-11-30 Special Dungeon：用目前策略的隊伍推進（未編譯）

- [使用方式](stage-progression.md)：從 Special 總清單按目前篩選推進，或從子清單只完成該地下城。JP 23.6.1／107553 的 `0x100289FB8` 將分類 1 導向 menu 29；原生選單表 `0x1012AF788` 的 29 與 23／81／289 共用清單 handler。`0x10028379C`、`0x10029BE98`、`0x100299FC4` 分別界定分類、實際顯示列和點選路由。只接有效的 kind 1／3、route 0 原生清單列；不把排程按鈕當一般列，不走 kind 4 改分類或 menu 288 跳轉。子清單、助人及挑戰重查父記錄仍在分類 1；`0x1002A0994` 的多樓層額外確認分支不自動點。保留結果身分、新 Clear、體力、BOX、手動 Stop 及單人檢查。
- 固定使用「隊伍／關卡策略」當前已儲存的選項，不受 Stage 攻略選隊／自動配對開關影響。完整策略讀綁定的隊伍配裝，保留培養／武裝，暫用配方逐關綁定入口分類、地城、樓層及帳號；不改編隊庫。套隊未啟用、連結失效或沒有本次入場套隊成功紀錄時，不會用其他隊伍啟動 Auto。純角色條件及固定隊伍策略則沿用原生隊伍核對。
- **本輪靜態核對：** 已核對本版原生執行檔 SHA-256 與清單路由、原始碼括號、文件連結及 diff 空白。未做 iOS 編譯，也未執行回歸或真機操作。
- **待驗證：** 已補 [Special session](../tests/stage_special_session_tests.inc)、[原生父／子清單](../tests/stage_parent_native_fixtures.inc)、[挑戰](../tests/stage_entry_native_fixtures.inc)、[跨地下城](../tests/stage_progression_followup_tests.inc)、[真實策略綁定](../tests/orb_stage_start_tests.inc)、[入場交易](../tests/battle_entry_receipt_tests.inc)、[結算／出售](../tests/stage_sale_native_fixtures.inc)及面板說明案例，均未執行。下一次「編譯測試」需跑相關套件及 Stage 專項 UI；手機需覆蓋 Special 兩種起點、關卡更替／活動到期、實際套隊及首通返回。未派 CI、未升版或打包；已交付 0.5.73 不含本批。

## 2026-11-29 Stage 光 L：解屬性吸收差一回合與停因保留（未編譯）

- 0.5.73 手機紀錄 `57dc96a3`：Stage 5-6-1（3145-1）B4 已用第 2 格 #10436 的 38610 解傷害吸收；B6 敵人吸水 5 回合，第 2 格只有充能 2／CD 3。#831 有水副屬，不能因主攻是光就略過。當時停在必要技能判斷，保留的搜尋盤面是 **B5**；這份紀錄也沒有 B6 的原生無天降證據，不能斷言新分支可在該場出手。
- 僅「按 Stage 自動選隊」的內建單人光 L 隊可嘗試替代路線。仍先嘗試正確的本體技；其餘技能有機會產珠／加速後重判。只有這條屬性吸收規則仍需要處理、原生拒絕恰差 1 充能、無天降有效、有可攻擊的光屬隊員，且各存活敵人合計的吸收顏色不含光時，才在普通無轉轉盤搜尋光 L。不得首消或以盤內既有珠連鎖消到任何吸收色；照常核對 Combo 和危險珠。不能確定、同時有未解除的傷害吸收／無效、或沒有安全路徑均停止。不自動空轉、不冒充開技成功，不保證傷害、生存或過層。
- 求路後、按下、拖珠與正常放手前重驗顏色、隊員／充能及無天降。已持珠時撤銷只清理本次觸控，不把放手記為完成。Stage 面板保留本場樓層與真正停因，一般求路設定重載或接續未就緒不會覆蓋；換入場不挪用舊原因。
- **本輪只做靜態檢查：** C 模型、C++ 求解器及可攜回歸檔通過 `-fsyntax-only`；目標 JSON 可解析，兩個無天降指紋各 64 bytes 均與 23.6.1／107553 原始執行檔相符。這不驗證 Objective-C++ 編譯或手機行為。
- **待驗證：** 已寫入首消無水但第二批消水、求路後吸收色或充能改變、持珠時撤銷、放手前失去無天降、拒絕接續仍保留停因等案例；尚未執行。下一次「編譯測試」需跑求解器、原生／OrbSession／Stage、sanitizer、iPhoneOS 編譯及 Stage 專項 UI。手機需重看 B6 能否取得無天降、實際路徑是否避水，以及停止後面板的原因。未升版、未派 CI、未打包；已交付的 0.5.73 不包含此批。

## 2026-11-29 0.5.73：手動過層續跑、雙轉轉光 L 與特殊等級入場，編譯測試及交付完成

- [CI 219](https://github.com/hugotang/padcheaper/actions/runs/46266922646)、attempt 1在`e8dbfc131e170d4f0365d2b1314e83dfabd00306`通過完整非UI原生／Session、求解器、ASan/UBSan、iPhoneOS arm64編譯及簽章、Stage專項模擬器UI。瀏覽器與完整四輪GUI矩陣按`ui_tests=stage`略過，不列為通過。
- 16項真OrbSession續跑案例、12項外層Stage案例、20項特殊等級入場案例及面板標籤／按鈕命中已執行。涵蓋開場收據、手動回合、輪替保留、明確續跑、身分／來源拒絕、出售設定／素材保留、結算／Clear／下一關、整隊預檢及失敗回復。詳細結果與本輪失敗保留見 [驗證收據](../research/verification-0.5.73.json)。
- 首次Windows求解器回歸發現單一L修復仍失敗；提高單一L修復對會合併的已標記邊珠的分離權重，保留原限額及其他策略。修正後完整Windows可攜套件通過，附件盤面145ms／32交換／兩輪搜尋、六色相L及Combo獨立重播通過；macOS同盤及完整回歸亦通過。Windows的solve smoke未使用sanitizer，ASan/UBSan由macOSCI執行。
- Windows及macOS各自Coral B4／B5各24/24、合計48路線／288色相獨立重播通過。42個Battle guards及6個原生完整函式hash的既有來源證據保留。版本資料7項及打包coverage3項通過；來源、attempt、artifact時間與GitHub ZIP digest一致。
- 已交付`E:\ipa\PADCheaper-0.5.73-orbs`及ZIP，核對400項檔案雜湊、401項ZIP內容及43個目前文件連結。0.5.72交付完整保留。
- **手機尚未驗證：** Stop→手動過層→Auto／接續→原結算出售／素材保留→Clear／下一關、Stage5-5-6原生type11／EXP0／Lv.1／SB／開場，以及雙轉轉光L時序。舊log沒有特殊等級type／EXP；Stage5-2-5 B4解吸收充能2／CD3空檔仍未修復。測試不證明手機技能、傷害、生存或全關卡通關。

## 2026-11-29 0.5.73：手動過層續跑、雙轉轉光 L 與特殊等級入場，編譯測試中

- [CI218](https://github.com/hugotang/padcheaper/actions/runs/46266021814)／attempt1在`c895ce4`通過Stage原生／外層Session、完整求解器與sanitizer，真OrbSession新增案例的設定重載斷言失敗：fixture漏給必填`quality`與`goals`，canonicalizer正確拒絕無效設定。改用完整一般設定，保留實際重載、手動回合、技能輪替及所有拒絕斷言；產品邏輯未為此放寬。原始log及artifact保留；後續原生Battle、dylib與UI尚未執行，需新來源完整重跑。
- 使用者明確要求「編譯測試」，本輪升為0.5.73-orbs。執行完整非UI／sanitizer／iPhoneOS編譯及簽章，並選`ui_tests=stage`驗證新增接續按鈕文字及操作；瀏覽器與完整GUI矩陣略過，不算通過。
- 本機首次執行抓到附件雙轉轉盤仍未解出：原有低邊界修復權重會追逐仍會合併的片段。僅單一L穩定布局的既有修復改為強調已標記邊珠分離，保留350ms／32步／256beam與完整驗收；失敗log保留，全部必要回歸重新執行。
- 新案例涵蓋真OrbSession開場／手動回合／技能輪替／明確接續、外層Stage結果與原範圍續關、特殊等級預檢／嚴格欄位／回復及面板標籤。通過才建立新版本`E:\ipa\PADCheaper-0.5.73-orbs`與ZIP；0.5.72交付保持原樣。
- 手機驗收與Stage5-2-5 B4解吸收CD空檔仍待處理。下方來源階段未編譯紀錄保留為歷史。

## 2026-11-29 Stage 停止後續跑、雙轉轉光 L 與特殊等級入場：來源已改，待編譯測試

- 依「動手，而且停了之後手動解決一層，下一層就不能繼續auto」完成來源修改。Stage 自動選隊使用臨時攻略策略；停止後的一般 Auto 原先只查已儲存策略，而推進只接受清單起跑。現在浮動 Auto 和推進面板的「接續本場推進」可明確接回同一場已停止的 Stage run，保留原推進範圍、出售設定、完成計數、開場收據及技能循環；不重新入場或套隊。停止期間只觀察手動回合，不自行重啟。完整證據及待驗證案例見 [本批研究](../research/stage-resume-special-level-20261129.json)。
- 續跑要求新讀取的單人盤面、原帳號／入場 hash／輸入來源／儲存隊伍、完整相同攻略與原始隊員來源，以及已完成且確認的開場紀錄。保留手動消珠解算→待命的回合觀察，重新核對當前技能及盤面；換場、改設定、換隊員來源、倒退樓層、未完成開場或輸入故障均不能接回舊 run。原生操作仍走既有開技、敵方對策及觸控前重驗。
- 附件 `7bc390d2` 的 Stage5-4-2／3143-2 B4 已確認解吸收38610及供光56827，沒有必要技能停止；固定光珠10顆、轉轉格18／20，Balanced 350ms搜尋在98ms完成兩輪仍為0/1光L。修正將單一L目標納入既有穩定布局修復，改用供珠距離與邊界修復排序。多次取珠的首輪布局方案有逾時／未搜尋，而舊重試只保留零次取珠基線；現在零缺珠情況的重試保留未完成布局方案，仍共用原有一次2000ms重試及原生轉珠時間限制。**附件盤面是否解出仍待執行測試，沒有提高目標容錯或放寬Combo／不可消／危險珠檢查。**
- 新附件 `91d64f23` 的 Stage5-5-6／3144-6 在入場套隊時讀回Lv.1，與配方Lv.120不符而回復，本場尚未啟動Auto；所附轉轉失敗是舊場紀錄。IDA確認23.6.1原生特殊等級規則：地下城type11、無暫時變身時，依受保護的場內EXP從Lv.1重算。只在首次入場、原隊員Lv.1、三份EXP一致為0及圖鑑Lv.2門檻正確時接受有效Lv.1；配方仍保留原等級上限，其他培養／技能／武裝欄位嚴格比對。先預檢全部選定隊員，逐格寫入前後再讀規則；非零EXP與中途套隊仍不支援此例外。舊log未記type／EXP，須由新版本現場讀取確認。
- 已加入原生特殊等級與整隊回復、真OrbSession手動過層續跑、Stage續跑後結算／素材保留／Clear／下一關、附件盤面六色相獨立L／Combo重播、重試配置及面板按鈕案例，**均尚未執行**。完成六個C++翻譯單元的`-fsyntax-only -Wall -Wextra -Werror`；Battle target新增7個guard，合計42個與IDA原始位元組一致。Objective-C++尚待編譯，詞法檢查不能代替編譯或執行。
- **待驗證：** 完整求解器／OrbSession／Stage／Battle原生及session、既有必要取珠與多形狀回歸、sanitizer、iPhoneOS編譯／簽章；因面板按鈕文字有改動，下次CI至少選`ui_tests=stage`。手機驗雙轉轉光L、Stop→手動過層→按Auto／接續→原結算出售及推進，以及特殊等級新入場套隊／SB／開場。此批未升版、未執行套件、未派CI、未產生dylib或交付；0.5.72及以前`E:\ipa`交付保持原樣。Stage5-2-5 B4解吸收CD2/3空檔仍未處理。

## 2026-11-29 0.5.72：光 L 快速推進與報酬／蛋長按，編譯測試及交付完成

- [CI 217](https://github.com/hugotang/padcheaper/actions/runs/46256035550)、attempt 1在`6b59c981ad0ce4501e7b1d70bc37babf2d6fcaa2`通過完整非UI原生／Stage／BattleSession／OrbSession、求解器、ASan/UBSan、iPhoneOS arm64編譯與簽章。瀏覽器及全部GUI按`ui_tests=none`略過，不列為通過。
- 新增首解求路與真OrbSession的10個光L案例已執行，核對原生不可消、額外Combo、內建scope、觸控前狀態突變及Stop；報酬／稀有蛋原生與Session案例已執行，涵蓋時間／幀上限、獨立確認、連續兩顆蛋、Next／Clear、輸入owner、換頁及還原故障清理。完整結果及本輪失敗紀錄（若有）見 [驗證收據](../research/verification-0.5.72.json)。
- 另以附件7c35e2fc保留的非轉轉B1／B3盤面，在同份Windows求解器比較首解開／關：交換數30→2、16→1，完整光L、危險珠與獨立Combo重播通過。B3首解為2Combo，非嚴格恰好1Combo；B2有轉轉故未套快速模式。結果只驗路徑，不推論手機耗時、傷害或必殺。
- 114個Stage guards與原始Mach-O一致，12個完整函式hash相符；來源、attempt、artifact時間與GitHub ZIP digest一致。歷史Coral B4／B5各24/24，合計48路線／288色相由本輪macOS及獨立重播核對。本機7項版本資料、3項打包coverage及新增首解求路定向案例通過；Windows完整求解器套件未重跑。
- 已交付`E:\ipa\PADCheaper-0.5.72-orbs`及ZIP，核對385項檔案雜湊、386項ZIP內容及40個目前文件連結。0.5.71交付保留。
- **已知限制仍在：** Stage5-2-5 B4的38610解吸收充能2／CD3，B2使用後的2回合效果不足以連續覆蓋；吸收顏色未保留，本版不聲稱修復。手機仍須驗短光L、火不可消、Combo吸收及EXP／連續蛋長按到Next／Clear與停止；套件成功不證明手機動畫、技能、傷害、生存或通關。

## 2026-11-29 0.5.72：光 L 快速推進與報酬／蛋長按，編譯測試中

- 使用者詢問「是時候編譯測試還是？」；本輪按編譯測試里程碑執行，版本升為0.5.72-orbs。範圍為下方已審查的光L r3、報酬長按、稀有蛋長按與Stop／還原故障清理。
- 執行完整原生／Stage／BattleSession／OrbSession、求解器及sanitizer，並建置及核對iPhoneOS arm64與簽章。沒有overlay或編隊UI變更，手動workflow選擇`ui_tests=none`；瀏覽器與全部GUI略過，不算通過。
- 新增已知限制：附件7c35e2fc的0.5.71在Stage5-2-5／3141-5 B4因第2格38610充能2／CD3停止；B2已成功施放、雙吸收無效持續2回合。停止快照缺吸收顏色，因此本批不聲稱修復冷卻空檔。原始附件雜湊及選取證據保存在本批研究。
- 驗證通過才建立新的`E:\ipa\PADCheaper-0.5.72-orbs`與ZIP；保留0.5.71及以前交付。手機仍需驗短L／火不可消與Combo對策、EXP／連續蛋長按→Skip／展示→出售／Next→Clear及Stop。下方來源階段的未編譯紀錄保留為歷史。

## 2026-11-29 Stage 光 L 快速推進、報酬與蛋動畫長按：來源已改，待編譯測試

- 使用者確認手動重選徽章後可推進；最新 `d2fc9ca7` 的0.5.71診斷已完成11個子關卡、2個地下城並出售9個掉落。新停止點是Stage4-5-2／3134-2 B3：只有火不可消，光珠11顆，第3格進化技56846充能2／CD4，舊r2「任意珠色不可消」必要規則4阻止轉珠。不能把上一層B2的37ms／24交換舊搜尋當作本層已求路。完整來源與限制見 [本批研究](../research/stage-light-result-20261129.json)。
- 內建光 L 配方更新為 `stage-gw549596-light-r3`，不可消必要解除限定光／心（mask40）。火水木暗仍保留原生不可消限制，但不單獨要求等待解除技。光／心不可消、傷害無效、覺醒無效及其他原有必要技能判斷仍有效；未確認珠色仍停止。前段固定傷害配方保留r2。
- 僅由Stage自動選隊啟動、完整內容符合內建光 L 配方，且本次新讀取的Combo對策只要求一個光 L／至多1個實際Combo時，啟用 `stopAtFirstSolution`：找到符合完整目標及危險珠檢查的路線便結束搜尋，不再為額外Combo延長路徑。不是嚴格「只能1Combo」，也不保證全域最短路徑、必殺或生存。有額外Combo需求、轉轉或荊棘時使用原有搜尋；敵方狀態不明仍停止，觸控前／途中仍重新核對。一般手動Auto、保存的自訂策略與高階專用plan不自動取得此模式。
- 同批加入報酬數字滾動長按：僅本場單人結算phase81的子階段6／8／9／10，沿用既有私有輸入，首幀began、後續held，原生 `0x100069D14`／`0x10006A124` 自行計算真實按住時間，`0x10045D86C` 使用0.25秒門檻加速。每次最多1.25秒／90幀，每個觀察到的子頁只送一次；換頁丟棄舊手勢，不向新頁補down/up，Stop／手動觸碰／輸入來源、身分、隊伍、版面變更均撤銷。若同頁達上限則放開並等待，沒有循環重送。
- 長按直接隨「開始推進」生效，不另增開關；多次升級的Skip、首次取得展示、可選出售、Next及新讀取Clear仍各走原有確認。把結算180秒總期限檢查移至持續輸入之前，長按不能延後總期限。診斷新增 `rewardHeld`（本子頁已送出，非即時按住狀態）、`rewardHolds`及搜尋 `stageLightSearch`／每次attempt旗標。
- 後續依「蛋的動畫也可以longpress加速」加入本場首次取得phase117/1的稀有蛋長按。IDA確認 `0x1003DE734` 將held傳給 `0x1003DE99C`，後者在演出期間把每幀進度由1份增為3份；只使用原生觸控，不改演出時計。綁定return87、掉落index／instance／catalog、actor及singleton owner，每顆最多一次、4秒／240幀；演出完成即撤銷舊手勢，等原生最終延遲結束後另送一次began確認，再交給既有展示關閉。一般蛋沿用原本就緒點擊。新增 `heldEggs`、`eggHolds`、`nativeRevealHoldReady` 診斷；倍率是程式分支分析，不是手機整段動畫耗時保證。
- 本輪來源審查修正Stop／輸入指標還原失敗的清理：清除私有raw及frame兩份觸控與frame+219前次held標記，避免還原重試的native draw把殘留held轉成下一頁的up；只保留指標還原所需配置與記憶體。新增還原讀取／寫入失敗、取消、轉換座標時到期、連續兩顆蛋、最終延遲、換頁及owner變更案例，均尚未執行。
- 已撰寫求解器、真OrbSession、Stage session與原生輸入案例，涵蓋短L、額外Combo、危險珠、不可消、冷卻不足、未知狀態、scope／Stop清理、Combo突變、長按時限／幀數上限、換頁、身分／來源／版面變更及超時。**案例尚未執行**。本批完成C++語法檢查、JSON／Stage target結構檢查及來源審查；後續補驗114個Stage guards與12個IDA函式完整hash，皆與原始Mach-O一致。Objective-C++僅做詞法括號核對，不能視為編譯通過。
- **待驗證：** 求解器／OrbSession／Stage原生與session套件、sanitizer、iPhoneOS編譯／簽章，以及手機Stage4-5-2火不可消繼續、低難度光L路徑／實際轉珠耗時、Combo吸收切回正常對策、EXP長按→多次升級Skip→連續蛋長按／就緒點擊／展示關閉→出售／Next→Clear，及Stop／還原故障。未執行套件、未派送CI、未產生dylib，0.5.71已交付物不包含本批，`E:\ipa`歷史交付保持原樣。

## 2026-11-29 0.5.71：推進快捷面板、素材保留與延遲抗性，編譯測試及交付完成

- [CI 216](https://github.com/hugotang/padcheaper/actions/runs/46241968731)、attempt 1 在 `0b02e23821b870a36f5040eef20f9c3b9e782d2b` 通過完整原生／Stage／BattleSession／OrbSession、求解器、ASan/UBSan、iPhoneOS arm64編譯及簽章、瀏覽器與scene／legacy首次啟動及重啟四輪GUI。
- 新面板實際快捷入口、固定Start、範圍／條件、保存失敗回復、過期事件、設定返回、開始接受／拒絕與全域Stop通過。橫向面板及浮動列命中亦通過。Stage預覽不改run、換頁重讀、素材類型／堆疊／混合／全保留與回報、內建每格六抗性loadout皆已執行驗證；手機效果仍待驗。
- 固定傷害同層續開的真OrbSession案例通過：重現4次清層→第5技B5未清→第6技接續，並核對演出／窗口等待、六個來源各一次、缺少／多餘記錄、錯來源、身分／隊員／輸入變更及停止。使用者Stage2-10、3-1第5子關卡B5的手機補刀與傷害仍待驗，0.5.70診斷僅是舊版失敗證據。
- 首輪CI212的GUI失敗保留為歷史證據；本輪確認開關原生尺寸／44pt列／裁切／hit-test，以及8P非同步開技→Stop→收據→Auto續跑與即時可見標題。沒有放寬一次開技、停止禁止輸入或續跑不重複施放條件。
- CI213的Coral B4 23/24時限敏感失敗也保留；求解器來源、800ms預算與驗收條件均未變更，本輪完整重跑的結果另行核對。通過仍不代表所有裝置負載下都能在相同時限找到路徑。
- CI214僅有兩個Stage開關的frame／alignment尺寸斷言失敗；本輪以UIKit alignment rect驗列內排版，實際frame完整可見、祖先裁切、hit-test、原生尺寸及44pt列仍全部要求通過，新增alignment／insets證據。CI214失敗不列為完整GUI成功。
- CI215的手動觸控fixture漏設原生active mask，修正後本輪16項B5逐案例施放數／次序全部符合預期；產品的原生輸入門檻未改。原始失敗與未執行的後續gate保留，不算成功來源。
- 112個Stage guard與原始Mach-O一致；來源、attempt、artifact建立時間與GitHub ZIP digest相符。歷史Coral B4／B5各24/24、合計48路線／288色相由本次macOS測試及獨立重播通過；本機7項版本資料、3項打包coverage及原生輸入解碼套件通過，Windows求解器未重跑。
- 已交付 `E:\ipa\PADCheaper-0.5.71-orbs` 及ZIP，核對521項檔案雜湊、522項ZIP內容及34個目前文件連結。0.5.70交付未改寫；見 [驗證收據](../research/verification-0.5.71.json)。
- 手機仍須驗Stage2-3第2子關卡B3原生技能延遲抗性、混合素材／普通掉落及全素材結算、Skip／首次獲得演出至Next／Clear／下一關，以及停止。測試不證明手機技能、傷害、生存或全關卡通關；下方來源階段與建置紀錄保留歷史狀態。

## 2026-11-29 0.5.71：推進快捷面板、素材保留與延遲抗性，編譯測試中

- 新增兩份0.5.70診斷的固定傷害續開修正：Stage2-10／dungeon3119及Stage3-1／dungeon3120，第5子關卡B5均是第5格已確認施放、wave4→4，第6格充能仍6；後者最新只讀觀察仍有一敵HP27,070,000。舊流程要求每技都換層而提早停止，並非第6格技能未就緒。來源改為確認原生使用記錄、演出完成及穩定一般操作後，同層可接下一個未使用且就緒的本體；保留跨層已用位置，每格最多一次，沒有剩餘技能或身分／隊伍／輸入／使用記錄不符即停，仍不轉珠。詳見 [診斷與修正](../research/stage-breath-followup-20261129.json)。
- [CI215](https://github.com/hugotang/padcheaper/actions/runs/46241112619)／attempt1在`7a1b305`的新補刀測試出現一次預期次序不符，未編譯dylib或跑GUI。來源審查確認手動觸控fixture只寫rawFlags卻漏了原生decoder同時設定的rawActiveMask；安靜輸入判斷讀active mask，導致該fixture並未模擬真正觸控。修正fixture兩者同設，新增逐案例實際施放數／次序／停止訊息；不改產品輸入條件或放寬預期。失敗log及artifact保留，全部案例待下一輪完整CI重驗。
- [CI214](https://github.com/hugotang/padcheaper/actions/runs/46238543006)／attempt1在`0304ee3`通過完整非UI、Coral B4／B5各24/24、iPhoneOS編譯／簽章與瀏覽器，scene GUI的8P非同步開技／Stop／續跑及標題可見已通過。僅兩個Stage開關尺寸斷言失敗：實際frame63×28、intrinsic61×28，外框右側比44pt高的排版列多2pt，仍unclipped／ownsHit均true。修正probe改以UIKit alignment rect核對列內排版，保留實際frame完整可見、祖先裁切、點擊歸屬及原生intrinsic／44pt列要求，新增alignment／insets診斷。未跑legacy及重啟，未交付；原始失敗log／4份artifact保存。下一輪同時驗補刀來源與此probe修正。
- 已撰寫真OrbSession的4次清層→第5技同層→第6技清層案例，以及六格用盡、充能仍就緒也不重複、缺少／多餘記錄、跳層／倒退、冷卻不足／錯技能、手動Stop／觸控／入場／隊員／輸入owner變更、忙碌／改盤／窗口等待與終局停止。尚待包含本次來源的完整CI；CI214來源`0304ee3`不含補刀修正，不能作為最終版本驗證。
- [CI213](https://github.com/hugotang/padcheaper/actions/runs/46236484167)／attempt1（`0304ee398fc61324d0dab42d766188dd86a8d5db`）Stage原生／Session、其餘原生／Session、求解器基礎及sanitizer通過，但Coral B4普通路徑驗收23/24：0.5.59 fixture的turn12／800ms／trial0於804ms停止，僅五色四消；同fixture後兩次800ms分別785／703ms通過，2000ms三次均通過。求解器及驗收來源相對CI212未改，保留原始失敗與artifact，按同來源／同預算／同門檻重跑完整CI；本次未編譯dylib及未進GUI，不能算通過。
- 首輪 [CI212](https://github.com/hugotang/padcheaper/actions/runs/46233475710)／attempt1（`297a6fc429f59447127ea2a668542d6f13430e25`）通過完整非UI、sanitizer、iPhoneOS編譯／簽章與瀏覽器；首次scene GUI失敗，未驗legacy／重啟，未交付。原始log與四份artifact ZIP按GitHub digest保存。
- GUI修正：Stage開關檢查改核對當前原生intrinsic尺寸、至少44pt容器列、裁切與實際hit-test，記錄具體幾何；iOS26開關不再硬套31pt高度。新Stage測試從主佇列回呼接入舊8P同步等待，使求路的主佇列完成回呼無法執行；改用有界非同步步驟，保留一次開技、停止只讀收據與續跑不重複開技全部判斷，追加每步Session與按鈕證據。Auto／停止使用自訂按鈕，避免系統文字淡入淡出在狀態切換時出現空白，並核對即時標題可見。以上修正待下一輪完整CI，不以首輪部分成功代替。
- 使用者要求「完成之後看看還有什麽值得修的，沒有的話就編譯測試」。完成快捷入口與源碼審查後，本批升為0.5.71-orbs；包含下方尚未建置的r2潛在、出售素材保留，以及新推進面板。
- 新增浮動「推進」及同一面板的舊設定入口。開始／停止固定於底部；目前原生範圍、缺少條件、兩個獨立開關集中顯示，長說明收起。缺少設定可前往總開關／套隊、編隊或策略，關閉後返回推進。浮動狀態顯示Stage及已完成數。
- 源碼審查補上輸入fault禁止重新開始、過期UI事件重新讀取、儲存拒絕提示保留至下一次修改、浮動列上下邊界留在畫面內；舊頁改為共用入口，避免兩套控制分歧。預覽不送手勢、不預備隊伍、不覆寫上次run；新開始仍讀取原生頁面。
- 新增預覽不變性、換頁、ALL／Stage篩選、全Clear、缺少策略／設定、輸入租用與活動run；GUI涵蓋真正快捷入口、固定Start、兩個開關與失敗、設定返回、拒絕留頁、成功關頁及全域停止。內建隊伍案例核對六格各六個抗性。案例尚待本輪執行，不以撰寫視為通過。
- 採手動 `ui_tests=full`，要求完整非UI、sanitizer、iPhoneOS／簽章、瀏覽器及四輪GUI。通過後才建立新的E:\ipa交付；0.5.70及以前不改寫。手機仍待驗抗性效果、混合／全素材出售流程、連續通關與停止。

## 2026-11-29 推進出售保留進化素材與堆疊怪物：來源已改，待編譯測試

- 依使用者要求，既有「推進時出售本場掉落」改為一律保留進化素材及可堆疊怪物，無須另開設定。其餘本場原生允許出售的掉落照常出售；整場均需保留時直接 Next。只讀本場結果及候選對應擁有記錄，不清理舊 BOX，也不讀總堆疊數量決定出售數。
- IDA 在相同日服23.6.1／107553原始執行檔確認 `0x10000679C`：圖鑑類型位於+80／+81／+178，類型0為進化素材；類型0／12／14／15且+826旗標未含8時可堆疊。另保留原生 instance≥0xffff0000 的全部結果列，含同堆疊多列與合併列。進化素材即使有堆疊排除旗標也保留；這不是所有曾被列入進化配方的一般角色。資料未知／無法讀取時停止出售，不把未知項目當一般怪物。
- 原生出售按下、座標換算與放開均重新核對保留條件；籃子混入保留項目、分類或入場身分改變即撤銷。新增 `saleKeptEvolution`／`saleKeptStackable` 診斷mask；成功只要求選定一般掉落的sold回報，保留項目不計入出售數。沿用原本鎖定、禁止、單次提交與新的Clear確認。
- 已撰寫原生類型三欄位／堆疊排除旗標、原生堆疊識別／合併列、無擁有記錄時全素材保留、混合掉落、全素材直接Next、分類改變／未知／不可讀及按下至放開變更案例，**尚未執行**。新增一個原生函式guard並保留既有111個，共112個。研究與靜態證據見 [素材保留研究](../research/stage-sale-preservation-20261129.json)；舊版出售研究與收據保留為歷史紀錄。
- 本批僅做來源審查、JSON／Python語法、詞法括號、圖鑑資料、生成器、文件連結及原始Mach-O guard靜態核對；**未編譯、未執行套件、未派CI、未升版、未commit／push或產生交付**。0.5.70不含本批與前一批r2潛在修正。下次明確「編譯測試」須跑原生／Stage及既有回歸、sanitizer、iPhoneOS編譯／簽章；出售說明文字有更新，需Stage GUI可達性／換行驗證。手機仍須驗普通掉落混合素材與全素材兩種結算可接續推進。

## 2026-11-29 Stage 內建隊伍補技能延遲耐性：來源已改，待編譯測試

- 使用者提供的 0.5.70 診斷（附件 `018dcc92`，SHA256 `f92f0d291f3f6b9ed5ee401ee5ba8595d123582d9852eeeec57bb3ae0dbd2fc4`）停在 Stage 2-3 第 2 個子關卡的 B3（dungeon3112／floor2／wave2）。第 2 格技能清層後，尚未施放的第 3～6 格充能均由 6 降到 5，本體技能9533需要 CD6，因此原生未就緒停止正確。此現象符合 1 回合技能延遲；診斷沒有敵方行動 ID 或即時潛在讀回，不能據此確認確切敵方機制或新版抗性效果。
- [內建配方](../src/PHStageTeams.h)升為 `stage-gw549596-breath-r2`／`stage-gw549596-light-r2`：六隻 #4070 帕蘭及後段第 4 格 #831 ドロイドラゴン的空白潛在，均補上 6 個技能延遲耐性（ID11）。固定版圖鑑確認兩種角色均有 6 格，每個抗性成本 1；其餘位置既有的 6 個抗性保留。只改 Stage 暫用配方，使用者保存的隊伍／高階專用 plan 不變。
- 來源審查確認 `PHStageGuideProfile` → `PHFormationReadTeam` → `prepareStageLoadouts` 傳遞本體潛在；既有 `PHBattleBuildProfile` 按實際角色容量編碼，沿用單人入場套隊回報及原生技能就緒檢查。沒有改充能、跳過冷卻或新增自動蓄技。使用者本次 run 已記錄 26 次完成、5 個地下城完成與 43 個出售掉落，不能把這些舊配方結果當作 r2 驗證。
- 本批僅做源碼、圖鑑容量、文件連結與 diff 空白靜態核對；**未編譯、未執行測試套件、未派 CI、未升版或產生交付包**。既有 0.5.70 不含本批修正。下次明確「編譯測試」須執行既有編隊／Stage／BattleSession／OrbSession 套件及 iPhoneOS 建置；手機需確認入場套用 6 個抗性後，Stage 2-3 第 2 個子關卡 B3 的未施放隊員仍有足夠原生充能並可繼續。本批無 overlay 版面變更。

## 2026-11-29 0.5.70：升級 Skip 與首次獲得演出，編譯測試及交付完成

- [CI 211](https://github.com/hugotang/padcheaper/actions/runs/46226511015)、attempt 1 在 `7a38f19db91bf6a131466bfbfd0a89d7ea4bc72c` 通過完整非 UI 原生／Stage／BattleSession／OrbSession、求解器、ASan/UBSan、iPhoneOS arm64編譯及簽章。
- 新增原生與Session案例已執行通過，涵蓋Skip顯示／按下／放開與原生成功旗標、不重送、一般與稀有演出、兩隻新怪物、展示就緒／關閉、來源／版面／掉落變更、Stop與期限，以及「Skip→首次獲得→出售→Next→Clear→下一關」。原有出售與套隊回歸亦通過。
- 沒有overlay版面變更，`ui_tests=none`；瀏覽器及全部GUI略過，不列為通過。來源、attempt、artifact建立時間及GitHub ZIP digest一致；111個Stage guard與原始Mach-O一致。
- 歷史Coral B4／B5本次macOS各24/24，合計48路線／288色相由獨立重播核對通過；共享800ms B5真正Session預覽回歸亦通過。本機7項版本資料及3項打包coverage測試通過，Windows求解器未重跑。
- 已交付 `E:\ipa\PADCheaper-0.5.70-orbs` 及ZIP，核對374項檔案雜湊、375項ZIP內容及27個當前文件連結。0.5.69交付保持原樣；見 [驗證收據](../research/verification-0.5.70.json)。
- 手機仍須驗證「TIPS OK→升級 Skip→首次獲得→展示關閉→出售→Next→Clear→下一關」、連續多隻新怪物與手動停止。0.5.69影片／診斷沒有驗證新版手勢、展示關閉或出售成功；自動測試不證明手機原生計時、技能、傷害或通關。

## 2026-11-29 0.5.70：升級 Skip 與首次獲得演出，編譯測試中

- 使用者明確要求「編譯測試」，本批升為0.5.70-orbs。來源審查後執行完整原生／Stage／BattleSession／OrbSession、求解器、ASan/UBSan、iPhoneOS編譯與簽章。
- 本批沒有 overlay 控制或版面變更，手動 CI 使用 `ui_tests=none`；瀏覽器及 GUI 略過，不列為通過。保留0.5.69交付目錄與ZIP，驗證通過後才建立新交付。
- 手機待驗「TIPS OK→升級 Skip→首次獲得→展示關閉→出售→Next→Clear→下一關」及停止。下方來源階段的未編譯狀態保留為歷史紀錄。

## 2026-11-29 結算升級 Skip 與首次獲得怪物：來源已改，待編譯測試

- 使用者提供兩份0.5.69診斷與 `level_up&new_mon.mp4`。影片約8–24秒可見多次Rank Up與右上Skip，約26–30秒停在首次獲得演出；兩份診斷均記錄scene0／phase117／subphase1。停止原因分別為手動輸入、離開前景，不能稱為已在真機重現自動點擊失敗；影片也沒有展示首次獲得後的詳細頁關閉或出售成功。
- 原生IDA確認phase117為首次獲得流程，結算呼叫時return phase為87，完成後回到81／37並繼續掉落清單。新增本場drop index／instance／catalog與完整入場識別的綁定；等待一般／稀有演出原生時鐘就緒後單次確認，再對已完成開啟的原生怪物展示頁送出單次關閉手勢。新獲得的第二隻怪物即使略過中間頁也分別處理；額外獎勵／換珠外觀或其他子頁停止供手動處理。
- 原生升級子階段15／16／17／21／24優先按已完整顯示的右上Skip。座標沿用遊戲viewport／layout的104×80原生區域，按下與放開核對flags7→1，之後只以0x1000標記確認成功；5秒未確認即停止，不重送，也不把相同位置的出售按鈕當Skip。沒有Skip時保留原有逐頁確認。
- 手動輸入、停止、背景、帳號／隊伍／入場或掉落變更仍撤銷。保留單頁30秒與整場結算180秒期限；新增展示頁不延長總期限。接回原有本場出售、Next與新鮮Clear核對，Clear之前不計完成或選下一關。診斷新增Skip提交／確認、演出來源與就緒、詳細頁狀態及已處理掉落mask。
- 已撰寫 [原生記憶體案例](../tests/stage_result_animation_native_fixtures.inc)與 [Session案例](../tests/stage_result_animation_session_tests.inc)，含影片所示低稀有度演出、稀有演出等待、按下確認／釋放、兩隻新怪物、身份／版面變更、未知控制、逾時、停止、出售與下一關。**案例尚未執行；本批尚未編譯、派CI、升版或產生交付包，手機未驗證。** 上一批「編譯測試」已完成於0.5.69，該版CI210不涵蓋本批修正。
- 本批僅做來源審查、JSON／Python／詞法／生成器／連結／shell語法與原始Mach-O guard靜態核對；保留0.5.69全部81個guard，新增30個，共111個。詳見 [研究與待驗](../research/stage-result-animations-20261129.json)。下次明確「編譯測試」須執行原生／Stage Session與既有套件、sanitizer、iPhoneOS編譯／簽章；本批未改overlay版面，可採 `ui_tests=none`。手機仍須驗「TIPS OK→升級Skip→首次獲得→展示關閉→出售→Next→Clear→下一關」。

## 2026-11-29 0.5.69：Stage 自動選隊與結算出售，編譯測試及交付完成

- [CI 210](https://github.com/hugotang/padcheaper/actions/runs/46219758073)、attempt 1 在 `ecb3ac8e49deea1d9298c756a86a85ceb750b3ea` 通過完整原生／Stage／BattleSession／OrbSession、求解器、ASan/UBSan、iPhoneOS arm64編譯及簽章、編隊瀏覽器及scene／legacy首次啟動與重啟四輪GUI。
- 新增出售原生／Session、Stage映射與隊伍取消、實際套隊回報、真正OrbSession固定傷害跨層及光L開場案例已執行通過。兩個開關的GUI可達性、保存回報、失敗回復及執行中禁止修改通過；設定序列化另由配置測試覆蓋。
- 同一來源、attempt、artifact建立時間與GitHub ZIP digest一致；81個Stage guard維持原始Mach-O指紋。歷史Coral B4／B5各24/24、合計48路線／288色相由本次macOS測試及獨立重播通過。
- 已交付 `E:\ipa\PADCheaper-0.5.69-orbs` 及ZIP，核對502項檔案雜湊、503項ZIP內容及22個當前文件連結。0.5.68交付未改寫；見 [驗證收據](../research/verification-0.5.69.json)。失敗CI與修正另保留於下方建置紀錄及收據。
- 手機仍須驗證兩關出售／Next／Clear、跨Stage換隊、4-2-5十層、徽章與初始技能充能、原生入場限制及中斷。自動測試不證明手機技能效果、傷害、生存或全關卡通關。

## 2026-11-29 0.5.69：Stage 自動選隊與結算出售，編譯測試中

- [CI209](https://github.com/hugotang/padcheaper/actions/runs/46219616313) 首輪在新Stage測試編譯時因 `teamConfig` 與既有案例同名而失敗，未產生dylib。已將兩組新include放入各自區塊，避免局部變數外洩；失敗log及原始artifact已保留，待完整重驗。
- 使用者明確要求「編譯測試」，本批升為0.5.69-orbs；兩個開關預設關閉，沿用單人限制與本場出售範圍。
- 執行完整原生／Stage／BattleSession／OrbSession、求解器、ASan/UBSan、iPhoneOS編譯／簽章及 `ui_tests=full`：編隊瀏覽器、scene／legacy 首次啟動與重啟四輪 GUI。
- 通過後才交付新的版本目錄；既有0.5.68目錄及ZIP保持原樣。下方來源階段紀錄保留為歷史狀態，手機仍待驗證連續出售、跨Stage換隊、徽章／技能、原生限制與停止。

## 2026-11-29 推進出售與 Stage 自動選隊：來源完成，待編譯測試

- 新增預設關閉、分別儲存的「推進時出售本場掉落」與「按 Stage 自動選隊」。出售接在本場原生結果40與 Next 之間，核對最多32列掉落及原生鎖定／排除條件，逐項勾選、單次提交，僅以本次完整成功標記繼續；不把關窗當作成功，不重送。
- 自動選隊依 GameWith 549596 的原生 Stage 編號及子關卡順序，至4-2-4使用六帕蘭固定傷害隊，4-2-5至5-10使用四之宮光 L 隊；其餘 Stage／闘技場要求已儲存且指定本地城的完整 team plan。4-2-5有10層且攻略前後範圍重疊，因此從該關切光 L，不假定純技能擊殺會恢復冷卻。
- 每次入場只暫存相符完整配方與策略，真正成功套隊及新鮮隊員來源確認後才開始 Auto。前段只允許已確認技能清層，不退回轉珠；後段包含第3格技能進化開場及吸收／無效／解狀態／產光規則。停止撤銷待入場配方，避免改套保存隊伍，亦處理前一場快取成功記錄與取消後不同地城的手動入場。
- 最後來源審查修正出售格子避讓按鈕的判斷：停用的確認按鈕仍提供位置，讓首項可正常勾選；確認出售仍必須是原生可操作按鈕。補上停用狀態勾選、重疊與禁止提交案例，尚未執行。
- 已撰寫原生／Stage session／BattleSession／真正 OrbSession、設定及 GUI 案例；**尚未執行**。本批只允許來源審查與 JSON、生成器、語法／詞法、連結及原始 Mach-O guard 靜態核對。來源現有81個 Stage guard，保留0.5.68的60個，新增17個出售及4個 Stage 標籤函式。
- **本批尚未編譯、執行套件、派 CI、升版、commit／push 或產生交付包，手機未驗證。** 0.5.68的成功 CI 不涵蓋本批。下一次明確編譯測試須跑本批全部案例、sanitizer、iPhoneOS與GUI；其後手機驗證連續兩關、Stage切換、原生限制／技能就緒、出售成功及停止。CI仍只接受手動觸發，既有交付包保持原樣。
- 詳見 [使用方式與配方](stage-teams.md)、[選隊研究](../research/stage-teams-20261129.json)與 [出售研究](../research/stage-result-sale-20261129.json)。

## 2026-11-29 0.5.68：通關 TIPS OK，編譯測試及交付完成

- [CI 208](https://github.com/hugotang/padcheaper/actions/runs/46171767471)、attempt 1 在 `1839c01fd97e9e1de363ca37aed201b02b79bb4b` 通過完整非 UI 原生／Stage／BattleSession／OrbSession、求解器、ASan/UBSan、arm64 iPhoneOS 編譯及簽章。
- 新增 TIPS 原生及 session 案例已執行通過：確切 phase29／子階段14、原生按鈕、動畫／輸入清理等待、關閉但保留的視窗、回收序號／身分變更、原生按下確認、成對釋放、取消、逾時、不重送、輸入恢復、結算交接、新 Clear 及第二次獨立入場。60 個函式 guard 與原始 Mach-O 一致。
- 沒有 overlay 控制或版面變更，採 `ui_tests=none`；網頁與 GUI 略過，不列為通過。來源、attempt、artifact 建立時間與 GitHub ZIP digest 均一致。
- 歷史 Coral B4／B5 本次 macOS 各24/24，合計48路線／288色相，獨立重播核對通過；B5 共享800ms真正 Session 預覽回歸通過。Windows 求解器未重跑；本機7項版本 metadata及3項打包 coverage測試通過。
- 已交付 `E:\ipa\PADCheaper-0.5.68-orbs` 及 ZIP，核對 368 項檔案雜湊、369 項 ZIP 內容及 16 個當前文件連結；見 [驗證收據](../research/verification-0.5.68.json)。0.5.67 交付未改寫。
- 手機尚未驗證本版 TIPS 到下一關流程。0.5.67 log 已建立挑戰、套隊、Auto及CLEAR；本版須確認「CLEAR → TIPS OK → 結算 → Clear 更新 → 下一關」及手動停止不續點。模擬資料不證明手機計時、技能、傷害或通關。

## 2026-11-29 0.5.68：通關 TIPS OK，編譯測試中

- 第一輪 [CI207](https://github.com/hugotang/padcheaper/actions/runs/46171427398) 的 Stage session 通過，TIPS 原生案例失敗而停止，未產出 dylib。原因是新 fixture 用零金鑰編碼 phase，但原生 key2 與已設為42的 player ID 共用欄位；已修正 fixture 依實際金鑰編碼，保留原生一致性檢查與失敗紀錄，待重跑完整 CI。
- 使用者明確要求「編譯測試」，將下方 TIPS 修正升為 0.5.68-orbs。執行完整非 UI 原生／Stage／Session、求解器、ASan/UBSan 及 iPhoneOS 編譯／簽章；通過後交付新的版本目錄。
- 本批沒有 overlay 控制或版面變更，手動 CI 使用 `ui_tests=none`；網頁與 GUI 略過，不列為通過。0.5.67 交付保持原樣。
- 手機仍須驗證「CLEAR → TIPS OK → 結算 → Clear 更新 → 下一關」及手動停止不續點；下方來源階段的未驗狀態保留為歷史紀錄。

## 2026-11-29 通關 TIPS「OK」推進：來源已改，待編譯測試

- `668c5393` 的 0.5.67 真機 log 與截圖確認總清單 → 地下城 3100／子關卡 1 → 自用助人 → 挑戰 → 本場套隊確認 → Auto → Dungeon CLEAR。`taps=4`、`clearSeen=true`、`completed=0`；TIPS「覚醒」仍在戰鬥 phase29。貼出的診斷在手動停止後取得，尚未觀察離場、Clear 更新或下一關。
- 舊 Stage 在 scene1 看到通關便等待離場，只對 scene0／phase81 結算提交點擊；IDA 確認 TIPS 在 phase29／子階段14 等原生按鈕9669，按完才進 phase30，因此少了戰鬥內這個確認。舊 log 的 `nativePhase=0` 是選單欄位預設值；子階段14與視窗定義來自本版原生分析，並非舊 log 已直接記錄。見 [本次研究](../research/stage-clear-tips-20261129.json)。
- 補上明確的 TIPS 動作，核對本場完整入場身分、單人模式、受保護 phase、子階段、視窗定義／callback／pool serial與實際 OK 按鈕。等待視窗動畫及戰鬥輸入清理；按下／放開前重讀，放開須看到原生已接受9669按下。沿用既有私有輸入租用／恢復，不呼叫結算 handler。
- 每場只確認一次；TIPS 單頁限30秒，沿用結算總限180秒，不因暫候重設。未知提示、視窗／身分改變、手動觸碰／Stop 或背景中斷撤銷；已關閉但保留的原生延遲視窗不誤作阻擋。OK 後仍須走結算並重新讀到 Clear，才計入完成或進下一關。
- 診斷增加戰鬥 phase／子階段、TIPS 識別與確認旗標。新增 [原生案例](../tests/stage_clear_tips_native_fixtures.inc)及 [session 案例](../tests/stage_clear_tips_session_tests.inc)，涵蓋兩次入場、Clear 延遲、動畫／清理等待、取消、視窗回收、身分改變、逾時與輸入恢復；接入既有測試目標並補上所需 model 連結。Stage target 新增8個原生 guard，共60個。
- **僅完成來源 review 與靜態檢查；未編譯、未執行測試套件、未派 CI、未升版或打包，本批未經手機驗證。** 0.5.67 CI 不代表這批來源通過。下一次明確「編譯測試」再跑原生／Stage／Session 等非 UI 回歸、sanitizer及 iPhoneOS 編譯／簽章；本批沒有 overlay 控制或版面變更，可採 `ui_tests=none`。手機重點是「CLEAR → TIPS OK → 結算 → Clear 更新 → 下一關」，以及手動停止不續點。

## 2026-11-29 0.5.67：潛入確認原生挑戰點擊，編譯測試及交付完成

- [CI 206](https://github.com/hugotang/padcheaper/actions/runs/46165823115)、attempt 1 在 `76bee3929f4f317f4f0957f63d4dc05a5a42c94b` 通過完整非 UI 原生／Stage／BattleSession／OrbSession、求解器、ASan/UBSan、arm64 iPhoneOS 編譯與簽章。
- 與原生一致的無普通挑戰按鈕版面、不同畫面尺寸、未繪製／動畫等待、壞資源／越界、版面及體力變更、原生按下確認、成對釋放、不重送及原 60 秒期限全部通過。52 個函式 guard 與原始 Mach-O 一致；真正套隊交易與 OrbSession 綁定／開場回歸亦通過。
- 本批沒有 UI 變更，明確採 `ui_tests=none`；編隊網頁與全部 GUI 略過，不列為通過。必要原生／編譯／簽章 gate 全數成功，來源、attempt、artifact 建立時間與 GitHub ZIP digest 均一致。
- 歷史 Coral B4／B5 本次 macOS 各 24/24，合計 48 路線／288 色相，獨立重播核對通過；B5 共享 800ms 真正 Session 預覽回歸通過。Windows 求解器未重跑；本機 7 項版本 metadata 及 3 項打包 coverage 測試通過。
- 已交付 `E:\ipa\PADCheaper-0.5.67-orbs` 及 ZIP，核對 363 項檔案雜湊、364 項 ZIP 內容及 13 個當前文件連結；見 [驗證收據](../research/verification-0.5.67.json)。0.5.66 交付未改寫。
- 手機尚未驗證。由原先未 Clear Stage 清單重試「潛入確認 → 挑戰 → 本場套隊成功 → Auto／變身」，再驗結算與下一關。0.5.66 log 只證明已到潛入確認；模擬資料不證明手機計時、技能、傷害或通關。

## 2026-11-29 0.5.67：潛入確認原生挑戰點擊，編譯測試中

- 使用者明確要求「編譯測試」，將下方入場修正升為 0.5.67-orbs；待完整非 UI 回歸、Stage 原生／session、求解器、ASan/UBSan 及 iPhoneOS 編譯／簽章通過後，交付到新的版本目錄。
- 這批沒有 overlay UI 變更，手動 CI 使用 `ui_tests=none`；編隊網頁與 GUI 略過，不列為通過。原有必要檢查、手動 CI 及舊交付不可改寫規則保留。
- 手機須確認挑戰、每次入場的套隊成功紀錄及 Auto／變身，再驗結算與下一關；0.5.66 的 log 尚未建立這些結果。

## 2026-11-29 潛入確認「挑戰」原生點擊修正：來源已改，待編譯測試

- `9cc5276f` 的 0.5.66 真機 log 確認總清單 → 地下城 3100 → 子關卡 1 → 自用助人 → menu77 潛入確認；`taps=3`，尚未送出挑戰、套隊或啟動 Auto。停止訊息為「原生操作條件已改變，推進已停止」，最後觀察到的頁面 stable／interactive／inputQuiet 均為 true、blocked 為 false。舊 log 沒有逐項拒絕原因，不能唯一認定當次第一個失敗條件。
- IDA 確認 menu77 的版面定義只有裝飾元件 16389；挑戰 16390 由原生繪製程式與直接 hit-test 處理。舊實作錯誤要求存在 `cWP_BUTTON16390`；舊 fixture 人造了此物件，所以 CI 未抓到真實版面的缺陷。已依原生 sprite 尺寸、已繪製 anchor、螢幕與 layout 計算挑戰區域，未繪製／入場動畫暫候，沿用原 60 秒期限。
- 按下與放開前重新核對版面、原生 tracking、頁面、樓層、體力與原有隊伍／助人限制；放開還須看到原生收到 16390 按下。只提交原生觸控，不直接呼叫入場 handler。補上具體拒絕原因及體力診斷欄位。詳見 [本次 log 與原生證據](../research/stage-entry-20261129.json)。
- 已改寫 [原生入場 fixture](../tests/stage_entry_native_fixtures.inc)，覆蓋沒有普通挑戰物件、不同原生版面、未繪製／動畫、壞資源／超界、按下及放開前版面／體力變更、未收到原生按下、成對釋放及不重送；session 補寫暫候後單次入場與逾時。新增 7 個原生 guard，保留原 45 個。
- **尚未編譯、未執行測試套件、未派 CI、未升版或交付；本批修正未經手機驗證。** 靜態檢查結果記於研究檔，0.5.66 CI 不能作為這批來源的測試通過證據。下次明確「編譯測試」須驗 Stage 原生／session 與 iPhoneOS 建置；本批未改 overlay UI，可選 `ui_tests=none`。手機仍需驗「挑戰 → 套隊 → Auto」及後續結算／推進。

## 2026-11-29 0.5.66：Stage 推進與套用隊伍，編譯測試及交付完成

- [CI 205](https://github.com/hugotang/padcheaper/actions/runs/46160535795)、attempt 1 在 `783ec91d5e8de751ad5c1052863ae3c97e3a62c3` 通過完整原生／Stage／BattleSession／OrbSession、求解器、ASan/UBSan、arm64 iPhoneOS 編譯與簽章，以及 Stage 專項 GUI。
- 直接未 Clear Stage 子關卡、category 12／technical kind 5、總清單跨兩個地下城、ALL／Stage 篩選、返回與新 Clear、每次套隊入場識別／配方／原生來源、失敗停止及診斷案例通過。真正 OrbSession 的既有策略綁定／開場回歸亦通過。
- UI 只驗 Stage 狀態與隊伍／完成數、捲動可達及命中、重複開始禁用與 Stop。編隊網頁及完整四輪 GUI 本次依改動範圍略過，沒有列為通過；手動 CI 的 full／stage／none 選擇及打包收據一致。
- 歷史 Coral B4／B5 本次 macOS 各 24/24，合計 48 路線／288 色相，獨立重播核對通過。Windows 求解器未重跑；可攜來源未改，不把前版結果冒充本版新測試。
- 已交付 `E:\ipa\PADCheaper-0.5.66-orbs` 及 ZIP，核對 365 項檔案雜湊、366 項 ZIP 內容及 10 個當前文件連結。來源、attempt、artifact ZIP digest 及簽章一致；見 [驗證收據](../research/verification-0.5.66.json)。0.5.65 交付未改寫。
- 手機尚未驗證。先重試原失敗的未 Clear Stage 子關卡，再驗總清單跨兩個地下城、每關套隊及變身、相同篩選、原生返回／結算與停止。舊 log 不足以唯一確認原故障原因；模擬資料不證明真機技能、傷害或通關。

## 2026-11-28 0.5.66：Stage 推進與套用隊伍，編譯測試中

- 使用者明確要求「編譯測試」，納入下方 Stage 子關卡、總清單及已儲存隊伍的修正，升為 0.5.66-orbs。
- 執行完整原生／Stage／BattleSession／OrbSession、求解器、sanitizer 及 iPhoneOS 編譯／簽章。UI 按實際改動範圍驗 Stage 文字、可達／命中、重複開始及 Stop；未改動的編隊網頁與完整 scene／legacy 首次／重啟巡檢本次略過，不列為通過。
- 手動 CI 新增 full／stage／none 範圍，預設 full；打包必須核對選擇與 artifact，仍拒絕必要步驟失敗或意外略過。這次使用 stage。
- 建置通過前不交付；手機須由使用者原本失敗的未 Clear 子關卡，以及總清單分別驗證，不能由模擬資料推定已修復。

## 2026-11-28 Stage 子關卡開始修正、總清單推進與套用隊伍：來源已改，待編譯測試

- 使用者澄清 `8a53a1b7` 的 0.5.65 log 是在**未 Clear 的子關卡清單**嘗試；不能由後來的總清單截圖認定當時頁面錯誤。舊開始提示來自畫面條件檢查，尚未到自動套隊拒絕；而失敗時未保存 native state，`nativeMenu: 0` 不是原生頁面證據。舊版只接受 category 0／2，漏掉原生 Stage category 12，且 technical category 2 可包含 kind5。已按日服原生分類補齊，但舊 log 不足以唯一確認當次阻擋條件。
- 支援直接從 Stage 未 Clear 子關卡開始；另可從 Stage／普通／技術總清單開始，自動選當前 ALL／Stage 篩選內可進入的未 Clear 地下城，完成其子關卡後回同一分類繼續。從子關卡開始仍只處理該地下城。遵守原生可見列與資料順序，捲動使用實際列；未知資料、錯頁、篩選變更、Clear 倒退及逾時停止，不重送選關／入場／返回。
- 入場自動套隊不再一律阻擋推進。綁定已儲存且選用的隊伍，沿用既有單人入場交易；挑戰前檢查開關、登入、隊伍配方與允許入口，進場後核對本次完整入場識別、成功交易與仍有效的原生隊員來源，再啟動既有策略／開場 Auto。config 與舊版獨立已儲存隊伍庫均使用和自動套隊相同的選擇，草稿不作為入場配方。
- 開始失敗保留實際選單、分類、場景、可操作與觸控狀態；按開始時若觸控尚未放開，在原清單最多等 3 秒，沒有送出手勢。這是防止按鈕事件時序誤擋的修正，**不是已由該 log 證實的故障原因**。狀態增加套用隊伍名稱與完成子關卡／地下城數。
- 補寫直接 Stage 子關卡、總清單跨兩個地下城、原生自動返回、單次 Back、ALL 篩選、長清單捲動、循環／重複列、延遲 Clear、套隊新舊入場識別、原生還原／失敗及 GUI 文字案例。原生路由與入場欄位以 IDA 核對，新增 15 個 guard，見 [本批研究及待驗收](../research/stage-progression-followup-20261128.json)。
- **未編譯、未執行測試套件、未派 CI、未升版或產生交付包，手機未驗證。** 本批僅做來源審查、JSON／Python／shell／詞法／連結與原始 Mach-O guard 靜態檢查；0.5.65 的 CI 不代表本批已通過。下一次明確「編譯測試」須涵蓋 Stage 原生／session、真正 OrbSession、套隊與 GUI，手機須從使用者原本失敗的未 Clear 子關卡及總清單分別驗證。使用方式見 [推進說明](stage-progression.md)。

## 2026-11-28 0.5.65：求解器與未通關推進編譯測試及交付完成

- [CI 204](https://github.com/hugotang/padcheaper/actions/runs/46151921196)、attempt 1 在 `38c8c6edafb6027873bf7a6c97801f8b5c64df97` 完整通過原生／Profiles／Session、Stage、求解器、ASan/UBSan、arm64 iPhoneOS／簽章、瀏覽器及四份 iPhone 首次／重啟 GUI。
- B5 雙轉轉、零固定心的原盤在 Windows 兩入口找到 27／17 步路線，macOS 求路驗收亦通過；獨立 oracle 核對成功候選全部 36 色相及原生時間預留。真正 OrbSession 的三次預覽均在兩入口共享 800ms、四次取色、最多 39 步且無單人延長重試下可執行，預覽未提交手勢。手機撈珠計時與傷害／通關仍待驗。
- Stage 外層流程、原生記憶體與真正 OrbSession 橋接全部通過，包括兩次獨立入場、新 Clear、全部 Clear 返回上層、停止／身份與設定變更、輸入指標恢復，以及武裝無效時的手選／自動配對與錯誤證據拒絕。GUI 四輪涵蓋新區段的可達／命中、重複開始禁用與全域 Stop。
- Windows 可攜與資料／編隊套件通過。歷史 Coral B4／B5 兩平台各 24/24，合計 96 路線／576 色相，原搜尋限額與動作條件不變。
- CI203 曾因 Stage 測試 helper `Rect` 與 Apple SDK 型別重名而失敗，已改為專用名稱並提前執行相同 Stage 案例；失敗日誌及原始 artifact 已保留。Windows／資料驗證沿用本輪未改動的產品與測試輸入，Apple 原生測試以本節完整成功來源為準。
- 新交付 `E:\ipa\PADCheaper-0.5.65-orbs` 與 ZIP 已核對 510 項檔案雜湊、511 項 ZIP 內容及 9 個目前文件連結；四類 artifact 的來源、attempt、建立時間及 GitHub ZIP digest 一致，詳見 [verification-0.5.65.json](../research/verification-0.5.65.json)。
- 安裝後確認 0.5.65-orbs，在目前普通／技術樓層清單選好原生隊伍、自用助人及適用策略，關閉入場自動套隊，再按「開始未通關推進」。手機仍需驗證連續兩關、全部 Clear、原生入場／rank-up／結算、首通零體力及各中斷條件；實際隊伍／開場不符時體力可能已消耗。B9 安全蓄技與技能保留政策尚未實作。

## 2026-11-28 0.5.65：求解器與未通關推進編譯測試中

- CI203 的求解器／ASan/UBSan、真正 OrbSession（含三次 B5 共享 800ms 預覽與 Stage 策略橋接）及 Stage session 通過；原生 Stage 測試的 `Rect` helper 與 Apple SDK `MacTypes.h` 型別重名而編譯失敗。已改為 `StageTestRectangle`，並把同樣的 Stage 案例移到長時間求解器／Session 之前，測試內容及旗標未放寬。完整失敗日誌及兩份 artifact 已保存；修正後須重新完整 CI，當次失敗不能當作建置成功。
- 使用者明確要求「編譯測試」，合併下方求解器優化與單人未通關推進，版本升為 0.5.65-orbs。
- 執行 Windows 可攜回歸及歷史 B4／B5，再以手動 CI 執行原生／Profiles／Session、Stage、sanitizer、iPhoneOS 建置／簽章、瀏覽器與四份 iPhone GUI。新 B5 需通過原限額求路及共享 800ms 預覽門檻。
- 本節記錄開始驗證，尚非成功收據；全數通過後才建立新的 E:\ipa 交付。真機入場／結算、連續兩關、技能、時間及通關仍待驗證。

## 2026-11-28 單人未通關推進：來源已改，待編譯測試

- 新增「開始未通關推進」，明確從目前普通／技術地下城的原生樓層清單開始，只處理該地城可入場的未 Clear 關卡。按原生清單順序選關，選目前隊伍的自用助人，經原生挑戰入場，確認實際隊伍與所選／自動配對策略後啟動既有 Auto。要求關閉入場自動套隊，避免消耗體力後變成另一隊。詳見 [使用與驗證說明](stage-progression.md)。
- 本場成功後結束 Auto，處理已分析的結算頁；回到原清單後重新讀到本場 Clear 才計數／推進。全部 Clear 返回原上層地城清單也可完成。死亡、Auto 停止、策略不符、體力不足、BOX 滿、未知視窗及逾時都中止；不重送入場、不補體力、不重試失敗、不跨地城。
- 手動輸入逐幀撤銷；停止、背景、帳號／epoch、原生隊伍、助人與設定改變均撤銷。本場完整 entry hash 綁定結算；輸入採每 frame 恢復的私有 manager，恢復失敗隔離其他自動操作，保留記憶體與還原重試。共享原 BGM 的唯讀 Clear reader，不改 Clear／帳號資料。
- 後續來源審查修正入場後的策略綁定順序：推進入口原先在讀取專用武裝無效資料前就判定隊伍不符，可能拒絕正確保留武裝的隊伍。現在由既有 Auto 綁定器補讀已啟用的武裝回復證據後再配對；只有非空策略完成綁定才交回推進。補寫手選／自動配對、讀取失敗與錯誤來源武裝四種案例，尚未執行。
- 已寫外層流程、原生記憶體／指標、真實 OrbSession 策略橋接、GUI 及打包連結回歸案例，已接入後續建置腳本。版本位址與函式指紋來自日服 23.6.1／107553 的唯讀 IDA 分析，見 [證據](../research/stage-progression-20261128.json)。
- 本批只做來源審查、Python／JSON／shell 語法與 Objective-C++ 詞法／括號檢查。**未編譯、未執行新增或既有測試套件、未派 CI、未更新版本或交付包，真機未驗證。** 新選單／結算／rank-up 與連續兩關必須在下次「編譯測試」及手機驗收確認；既有 0.5.64 的 CI 不能驗證這批來源。

## 2026-11-28 求解器優化：來源已改，待編譯測試

- B5 雙轉轉、零固定心的 T＋異色四連：[四次同色取珠引導](../src/PHOrbFourTakeGuide.inc) 在單一方案原分片的前 2/3，以最多 128 個候選保留部分直線、取珠進度及返回入口的距離；其餘時間保留一般 beam。只在普通基本色、無荊棘／鎖珠、至多兩個轉轉且色表有非目標色時啟用。不硬編碼入口或路線。中途形狀不算命中；完成交換並符合非目標色相後仍須核對所有色相、原生時鐘和重播。診斷分列引導候選與送交全色相檢查的數量。
- 相同入口與完整目標共用評分環境及有界快取；不同目標分隔，路徑、交換及荊棘狀態不共用。普通不撈珠轉轉盤沿用逐相位 Combo 容量上限；精確形狀沒有任何符合最小連線／消除群規則的模板時直接報規則不相容，不因缺少跨相位穩定模板而拒絕。
- [B5 求路驗收](../tests/orb_fishing_time_bound_tests.inc) 不再只要求進入搜尋：兩個入口至少一個須在原限額內找到四次取心、最多 39 步的路線，獨立逐一核對 36 種放手色相。[Session 預覽驗收](../tests/orb_four_take_session_tests.inc) 另要求三次都能在兩入口共用的 800 ms 內得到可執行預覽，不以單人延長重試或提交手勢代替。
- 已核對 B5 的 30 格、入口、色表及強化值與舊 fixture 相同。C++ 來源及案例的 `-fsyntax-only -Wall -Wextra -Werror`、來源括號與空白檢查通過；Objective-C++ 僅詞法檢查。待明確「編譯測試」才執行上述驗收、既有 5×4／6×5 回歸、Session／sanitizer 及 iOS 建置。未執行求路、派 CI 或交付，不能宣稱 B5 已解、加速幅度或真機效果。

## 2026-11-28 0.5.64：三批修改編譯測試與交付完成

- [CI 202](https://github.com/hugotang/padcheaper/actions/runs/46124349352)、attempt 1 在 `14b7d3fbfb0e00ec714207ff0d96118fdd724231` 完整通過原生／Profiles／Session、求解器、ASan/UBSan、arm64 iPhoneOS／簽章、瀏覽器與四份 iPhone 首次／重啟 GUI。
- Windows 與 macOS 均通過雨龍 6×5 分隔珠原盤、B4 5×4 原盤的完整搜尋與獨立六色相重播，保留原 800ms／48 步和時間／荊棘門檻。歷史 Coral B4／B5 兩平台各 24/24，合計 96 路線／576 色相。
- 另外保留本機原盤路線：雨龍 6×5 為 20 步／取心 3 次、時間預留 346/570 frames；B4 5×4 為 28 步／取心 2 次、250/570 frames。兩者均獨立重播六色相；這不是手機實測時間或通關證明。
- 猫猫 r2 完整九步開場、原盤總 Combo、缺徽章／未知加算停止、手動預覽／一次資料變更撤銷、設定及 GUI 保存通過。四次取色時間 oracle／Session，B9 確認施放／必要停止歷史及換隊差異回復也通過。
- 新 B5 四次取心原盤在 Windows 與最終 macOS CI 兩入口已進入搜尋但仍未解；本輪不宣稱 B5 已解。B9 只補追查證據，安全蓄技／技能保留政策尚未實作。
- CI201 曾在橫向轉場後浮動快捷列命中檢查失敗，已保留完整失敗日誌及原始 artifact。GUI 測試新增限時等待旋轉與實際互動恢復，再執行全部原有位置／命中檢查；最終通過來源與執行見本節。成功執行首次互動檢查即就緒，沒有重現前次延遲，延遲恢復穩定性仍未證明。
- 新交付 `E:\ipa\PADCheaper-0.5.64-orbs` 與 ZIP 已核對 504 項檔案雜湊、505 項 ZIP 內容與 27 個當前文件連結。成功 artifact 來源、attempt、建立時間及 ZIP digest 一致，詳見 [verification-0.5.64.json](../research/verification-0.5.64.json)。
- 先換入 0.5.64 引擎，再匯入／儲存／選用猫猫主推薦 r2；更換引擎不會更新既有策略。舊版與本次已交付內容不再改寫。真機技能／徽章、加速與 CD、撈珠計時、傷害、回血、生存及通關仍待驗證。

## 2026-11-28 0.5.64：三批來源修改合併編譯測試中

- CI201 的原生／Session、ASan/UBSan、iPhoneOS 編譯／簽章與瀏覽器通過；第一份 GUI 在橫向旋轉後全部快捷列命中為 nil，幾何更新同時保留 timeout。原始日誌與四類 artifact ZIP 已保存。測試改為在橫向尺寸出現後，限時等待 UIKit 轉場及實際按鈕命中恢復，再做全部七位置的原有檢查；持續不可點仍失敗，不強制開啟互動或改產品行為。修正後須重新完整 CI。
- 使用者明確要求「編譯測試」，納入下方雨龍分隔珠／猫猫總 Combo、B5 時間上界／換隊診斷、B4 小盤／B9 技能證據三批修改，候選版本升為 0.5.64-orbs。
- 首輪 Windows 可攜套件通過，包括雨龍 6×5 與 B4 5×4 精確原盤在原 800ms／48 步限額內求解、獨立六色相重播、時間上界、取消及荊棘權限；歷史 Coral B4／B5 各 24/24。圖鑑／編隊／資料回歸也通過。
- 新 B5 四次取心原盤兩入口已進入搜尋，但首輪均未找到完整路線；這項只確認時間預檢修正，不當作解盤成功。B9 仍只補診斷，未加入安全蓄技或技能保留政策。
- 正在核對並執行原生／Profiles／Session、ASan/UBSan、iPhoneOS／簽章、瀏覽器及四份 iPhone GUI。通過前不交付；手動 CI、舊版交付不可改寫及真機待驗界線保留。詳見 [0.5.64 說明](release-0.5.64.md)。

## 2026-11-28 新 B4／B9 log：5×4 分隔色候選與救援停止證據，來源已修改、尚未編譯測試

- 按本輪「動手」處理附件 `4ba3450d`：失敗搜尋 generation 10 為 dungeon 7823／子關卡 2／wave 3（B4）的 5×4、13 光／6 心／1 轉轉、兩枚 4% 荊棘。370ms 未逾時，但只保留 5 個方案；此前的 6×5 分隔珠修正不涵蓋此盤。B9 的 Auto 第 15 回合則因卯之花充能 4／CD5、必要解覺醒未完成而停止；最新 generation 28「轉一次」成功，不能與 B4 或技能停止混為一談。
- 分隔珠必要下限擴至 5×4；小盤光 T＋異色四消的額外候選按取色類別分開，保留只取目標色與只取非目標分隔色的 +1／+2 方案，混合方案使用餘額。原盤已知靜態布局需要兩顆非光非心珠；既有排序容易把名額花在補心或一心一分隔色。這是候選覆蓋修正，布局不是拖珠路線，未宣稱原盤已解。
- 5×4 這類雙形狀的連續撈珠 beam，除前半最佳候選外，在取色進度／進出轉轉分組內保留不同目標布局、起點及終點區域，最後補滿原 beam；6×5、其他目標及武裝回復搜尋保留原排序。步數 48、beam512、800ms、最多六次取色／四個額外方案／512 擴充狀態均未增加；全色相、荊棘 HP、時間預檢與原生輸入核對仍適用。
- B9 新增 `skillUseHistory`／`requiredSkillStop`：保留最近 24 次普通單人循環的確認施放，以及各位置最近確認紀錄；必要規則停止時凍結觸發條件、原生拒絕當時資料、前後六格充能／異常及同一計數世代內的已觀察回合差。手動轉一次、一般 log 截短和離場不覆寫停止紀錄；新戰鬥清空當前歷史並明確區分舊停點。只記錄已確認循環，不將手動／開場／未知啟動冒充確認施放，也不由充能推測技能延遲或未來安全回合。
- **B9 的技能保留／安全蓄技尚未完成**：現有 log 缺少前次救援施放及可驗證的下一擊／回血／盾資料，不能選出可靠的保留時機或安全耐久路線；本批先補追查證據，必要救援未完成仍停止。沒有改雨龍模板或增加自動耗回合政策。
- 已撰寫精確 B4 原盤、兩顆分隔色靜態布局／六色相獨立 oracle、候選保留／色表／荊棘權限／取消，以及 B9 原生 CD 不足、確認施放／未知回報、手動轉珠和換場歷史案例；**均未執行**。C++ `-fsyntax-only -Wall -Wextra -Werror` 通過；8 份 JSON、41 份來源詞法、15 個文件連結及 diff 空白檢查通過，並逐項比對新原盤 fixture／附件。Objective-C 僅詞法檢查，未作編譯或型別驗證；完整求路、Session、iPhoneOS 編譯／GUI 與真機驗證待明確「編譯測試」。詳見 [來源修正與待驗證](orb-0563-source-fixes.md)。

## 2026-11-28 新 B5 log：四次撈心的時間上界與換隊差異診斷，來源已修改、尚未編譯測試

- 按本輪「動手」處理附件 `b7fc6eac` 的 generation 120：dungeon 7820／子關卡 8／wave 4（B5），手動轉一次、光 T＋心四消，25 秒、兩個六色轉轉、固定心珠 0。舊算法四次各預留整圈，最少 778 frames 超過 750，因此兩入口共 24 個候選沒有進入路徑搜尋。
- 新共享等待上界為 `(色數−1)×週期＋進格最低倒數＋1`，涵蓋目前不是目標色及目標色已錯過安全進格窗口；不依賴預覽相位或未來交換的捐珠推算。每次穩定、輸入及放手餘量照計。此盤每次等待 157 frames、四次取色最短 686 frames，最多容納 39 步；這是時間預檢算術，不是已找到完整路線。
- 求路、出手前、執行上限及持珠後續預留使用相同上界；只有已到下一入口且目標珠已穩定時，才依實際色與倒數縮短當次等待。原生進格最低倒數共用同一常數，保留色表／週期、token、回合、原生時鐘及全色相放手核對。舊離線呼叫不提供新窗口欄位時仍預留整圈，未擴張多人授權。
- 換隊失敗在回復前保留位置、等級／技能等級、加值／覺醒／潛覺／超覺醒及有效武裝差異，連同關卡武裝限制旗標；使用原有有效武裝正規化，不改接受條件、回復流程或單人限制。本 log 尚不足以證明具體哪個欄位有問題。
- 已撰寫獨立逐幀色表／倒數上界案例、原始 B5 兩入口搜尋門檻及成功候選 36 色相 oracle、四次取色 Session 小圖／時鐘不足／週期改變／停止，以及換隊欄位錯誤回復案例，**均未執行**。C++ `-fsyntax-only`、JSON／來源與文件靜態檢查通過，沒有執行產品求解器、測試套件、CI、升版或打包；Objective-C 目前只有詞法檢查，編譯與真機效果仍待下次明確「編譯測試」。詳見 [本批修正](orb-0563-source-fixes.md)。

## 2026-11-28 0.5.63 新 log：雨龍分隔珠與猫猫總 Combo，來源已修改、尚未編譯測試

- 使用者「動手」後完成兩份新 log 的修正。雨龍保留失敗盤為 25 光／4 心／1 轉轉、光 T＋心四消；光色相下至少要 7 顆非光分隔珠，舊 +1／+2 補搜不足。新增按全部形狀位置計算的保守下限，只在證明缺口時擴充幾何候選，總取色仍最多 6 次；不可能的珠量／原生時鐘候選不占搜尋配額，保留原預算、取消、全色相及荊棘檢查。診斷新增必要交換下限與略過數。
- 猫猫已確認九步開場後的 10 木／14 闇／6 心盤，原四項形狀下最多實際 6 Combo，固定 7 是模板錯誤。主推薦改 r2、`minimumTotalCombo: 15`，按新鮮原生隊長／助人／徽章／技能加減算換算首消門檻，保留更強的原實際 Combo／敵人目標。沒有徽章加算或資料未知仍會停止，無視吸收不取消總目標。編隊、開場及循環不變。
- 接通普通策略／完整 plan／config 保存往返、品質切換保留、UI 顯示與診斷。單人預覽／轉一次也使用專用隊伍讀取，並於求路／預覽、出手及持珠期間重新核對來源；變更撤銷舊候選。固定樓層與活動策略拒絕非零總目標，未擴張多人動作範圍。
- 已撰寫雨龍原盤 800ms／48 步、獨立六色相重播／荊棘／取消，以及猫猫完整九步開場搭配原盤、合成加算／缺徽章／未知、手動專用讀取與來源變更、設定往返及 GUI 原子保存案例；**尚未執行**。本批只作 C++ 語法、JSON、來源與文件靜態檢查，不代表已找到原盤路線或已解決真機故障。
- **未執行測試套件、CI、iOS 編譯、升版或打包。** 0.5.63 不支援 r2 新欄位，待下一次明確「編譯測試」後以相容新引擎交付，再匯入／選用 r2；既有 CI200 只驗證舊來源。詳細診斷及待驗事項見 [本批修正](orb-0563-source-fixes.md)。

## 2026-11-28 0.5.63：Combo 修正、猫猫模板及圖鑑，編譯測試與交付完成

- [CI 200](https://github.com/hugotang/padcheaper/actions/runs/46045588634) 在 `c62a236ef399dd50fc628f6a415c65ca61862f87` 完整通過原生／Profiles／Session、求解器、ASan/UBSan、arm64 iPhoneOS／簽章、瀏覽器及四份 iPhone 首次／重啟 GUI。
- 猫猫兩份完整 plan 的實際匯入／匯出、九／十一步開場、首盤保留、雙階段交接、停止恢復與拒絕重播通過；兩份手動開場後策略也通過普通策略匯入。獨立直列與左列外保心、雙色覺醒 Combo、一般單人無視 Combo 吸收及保存／UI 案例一併通過。
- Windows 完整可攜回歸及 Edge 編隊介面通過；Windows／macOS 歷史 B4、B5 各 24/24，獨立合計 96 路線／576 色相通過。這不涵蓋最新荊棘盤失敗，也不證明手機傷害與通關。
- 本輪 CI197 揭露兩份普通策略多帶不支援的 source 欄位，已修正；本機瀏覽器舊測試仍在「其他技能」尋找已補齊的マグナード HP 技能，已改為核對可計算區的 HP ×2／兩回合。CI198 被新候選取代；CI199 的舊 Himmel fixture 比較未補預設值與已正規化規則，已讓兩者都經實際匯入流程。失敗與取消紀錄保留，均未當作通過。
- CI200 第一次完整原生／Session 通過，但 B4 一次 800ms 試跑在截止前未找到解（23/24）。同一盤先前 CI199 三次需 408／408／439ms；CI200 第一次為 574／576／800ms，最後一次停止於第 25 次引導，成功需第 26 次。第二次完整執行為 615／610／498ms，三次皆通過。保留失敗，原提交、預算與門檻未變；最終以本節列出的成功完整執行為建置證據，並保留搜尋對裝置速度敏感的限制。
- 成功執行為第 2 次 attempt；逐一核對四類 artifact 的建立時間屬於該次執行、來源提交及 GitHub ZIP digest。第一次失敗的兩份同名 artifact 已先保存原始 ZIP／SHA-256，再釋放上傳名稱；失敗日誌與驗收資料均納入交付證據。
- 新交付 `E:\ipa\PADCheaper-0.5.63-orbs` 與 ZIP 已核對 501 項檔案雜湊、502 項 ZIP 內容及 22 個當前文件連結。來源、版本、平台及模板／圖鑑一致，詳見 [verification-0.5.63.json](../research/verification-0.5.63.json)。
- 先換入引擎並確認診斷 0.5.63，再匯入／儲存／選用猫猫完整 plan；木縱列徽章在遊戲內選用。已交付內容不改寫；真機效果、加速／冷卻、傷害、回血、生存及完整通關仍待驗證。

## 2026-11-28 0.5.63：Combo 修正、猫猫模板及圖鑑，編譯測試中

- 使用者明確要求「編譯測試」，納入下方兩批尚未建置內容，升為 0.5.63-orbs。
- 執行本機 C／C++ 求解器、歷史 B4／B5 原盤及圖鑑／編隊回歸，再以手動 CI 執行原生／Profiles／Session、ASan/UBSan、arm64 iPhoneOS／簽章、瀏覽器及四輪 iPhone GUI。
- 本節記錄授權及執行中的候選，尚不代表通過。全數通過後才建立新的 `E:\ipa\PADCheaper-0.5.63-orbs`；0.5.62 與其他已交付版本保持不變。真機技能、冷卻、傷害、同步與通關仍待裝置驗證。

## 2026-11-28 猫猫雙模板與圖鑑更新：源碼完成，尚未編譯測試

- 依 GameWith 584352 建立猫猫 × ノスフェラード推薦隊，以及猫猫 × 猫猫＆壬氏另一隊；各有編隊 JSON／分享連結、完整 plan、手動完整開場且首盤未轉的普通策略。完整開場分別 9／11 步，原生技能 ID、進化階段、六件保留武裝及相同角色的槽位安排均有來源記錄；沒有虛構地下城樓層表。詳見[模板](../templates/maomao-gamewith-584352/README.md)。
- 兩隻猫猫＆壬氏依精確階段 66001／66006 分成供珠與增益兩個必要組，第二盤起每盤各一隻；首盤保留開場供珠。新增可選開場布林 `requireReceipt`，沿用已存在的開場紀錄／停止恢復檢查，避免只從形態猜測多次進化技已完成。
- 新形狀 `pure_column` 要求首批實際消除群組剛好是一整列，接上被消除的同色橫枝或兩列相黏都不算；接通搜尋、重播、目標編輯與既有直列 Combo 證明，原 `column` 語意保留。兩模板要求木直列、兩組闇直列、心四消及木至少五連；主推薦另要求實際 7 Combo，未預扣徽章加算。徽章圖片號碼未當作遊戲 ID，須於遊戲內選木縱列徽章。
- 技能規則新增 `boardSize` 及嚴格布林 `excludeLeftColumn`，預設不限制；壬氏只在 6×5 且最左列外保證有心珠時使用，轉轉按全部相位保守計數。匯入／匯出、預覽與規則編輯保留這些條件。完整策略需要本批的新引擎，已交付 0.5.62 不支援；沒有修改已交付內容。
- 依追加的「順便更新圖鑒」，以 PADDashFormation `a453f90b6565cb2a314975459d6cc7a9fe75285d` 重建四份資料，圖鑑 14,383 → 14,411、最高 #14464，新增 28 筆、保留全部舊卡；先前 89 筆簡略卡補齊數值曲線、技能／隊長 ID 與參數。來源與界線見[圖鑑更新](catalog-update-2026-11-28.md)。
- 已撰寫解析回讀、九／十一步 Session、首盤保留／雙階段交接／停止恢復、保心與縮盤、獨立直列及缺資料退回案例；它們尚未執行。僅做 JSON／來源一致性、C／C++／JS／腳本語法、文件連結及差異靜態檢查；未執行產品測試套件、求解器、CI、iOS 編譯、升版或打包。匯入／Session／求路及手機技能效果、傷害、耐久與通關均待本批驗證；上一批 Combo 修正仍保留未建置狀態。

## 2026-11-27 0.5.62 新 log：雙色覺醒加 Combo 與無視吸收選項，源碼完成、尚未編譯測試

- 新附件的 Auto 失敗是 dungeon 7819／子關卡 2／wave 1（B2）、generation 90：原目標火／水／心各四消，敵人對策扣抵前要求 14 Combo；兩邊 #14360 的原生描述均為 condition `0x400000`／+3，舊模型不支援其覺醒 133，故只計徽章 +2，追加首消 12 Combo 後因 6×5 容量上限停止。這是加算證明缺項，不能歸因於搜尋時限。generation 92／93 是另行「轉一次」完成；取色／L 回復成功紀錄分別來自地下城 7824／7803。附件匯出時已不在可讀戰鬥中，不以保留紀錄證明本場自動開場或通關。
- 核對同版 23.6.1/107553 原生函式與 `0x100F18522` 的雙色表後，補入覺醒 133 火水／134 水木／135 火木。只有有效、未綁定且未封覺醒的原生供應者、兩種可攻擊屬性及原目標保證的首消兩色齊備才計入；支援 conjunction 與直接覺醒描述，每效果只計一次。加上四段原生碼指紋，失配不給 bonus；沒有寫入遊戲效果。這份門檻在新證明成立時應為 `14 - 3 - 3 - 2 = 6`，實際盤面解、傷害與通關仍待驗證。
- 自動轉珠 →「盤面與求路」新增預設關閉的「無視 Combo 吸收」，設定鍵 `ignoreComboAbsorb`。只對一般單人 Auto 略過敵人 Combo 額外條件、上下限及專用讀取阻擋；保留原形狀、自訂 Combo、技能規則與其他操作檢查。敵人仍會按遊戲規則吸收傷害；固定樓層計畫及多人不適用。完整開場策略在七步完成後的普通循環可用。
- 接通 config／策略／完整 plan 匯入匯出、嚴格 Boolean、原子保存失敗回復、品質切換保留與改設定清除舊預覽。診斷增加 `ignoredBySetting`、`pairedAwakenings`，每次執行紀錄保存自己的 Combo 對策，區分選擇略過與已證明門檻。
- 已寫回歸案例：雙色各種編碼／缺色／無供應者／綁定封覺醒／指紋失配與輸入前失效，14→6 規劃與 Session 首消六 Combo，選項開關／原 Combo 不刪除／L 回復保留／使用者輸入停止／8P 不套用，舊設定／匯入匯出／UI／原子儲存失敗。**案例尚未執行**。
- 本批只做 JSON／Python 語法、manifest 與生成標頭一致性、22 段 Combo 指紋對原始 Mach-O、C 模型與 C++ solver 案例 `-fsyntax-only`、來源差異檢查。**未編譯 dylib、未跑產品測試／CI、未升版或交付**；等待下次明確「編譯測試」。證據見 [本次診斷與原生判定](../research/magnard-combo-20261127.json)。

## 2026-11-25 0.5.62：マグナード七步開場，編譯測試與交付完成

- [CI 196](https://github.com/hugotang/padcheaper/actions/runs/44758693522) 在 `3cd63be3c57bc77cdd1256a0042bcd379d48e29b` 完整通過 Profiles／config 匯入、原生／Session、solver、ASan/UBSan、iPhoneOS arm64／嚴格簽章、瀏覽器及四份 iPhone 首次／重啟 GUI。
- 新完整 plan `magnard-gw589197-full-r1` 的實際檔案匯入／匯出、七步先技能後轉珠、原生本體 ID 綁定、缺資料／變更／武裝拒絕、停止接續、不明結果不重播、未記錄手動操作拒絕，以及第 3／5 盤輪替案例通過。測試使用合成原生記憶體與 Session 引擎，不代表真機技能效果或 CD 已驗證。
- Windows 與 macOS 的歷史 B4／B5 各 24/24，獨立每平台核對 48 路線／288 色相；不涵蓋最新荊棘盤失敗。Windows 首次因 shell PATH 缺少工具而未開始編譯，補齊後完整回歸通過，失敗日誌保留。
- 產物來源、0.5.62 版本、arm64／iPhoneOS15、七步 config 與 SHA-256 已核對。新交付 `E:\ipa\PADCheaper-0.5.62-orbs` 及 ZIP，核對 459 項檔案雜湊與 460 項 ZIP 內容；完整證據見 [verification-0.5.62.json](../research/verification-0.5.62.json)。
- 先更新引擎並確認診斷 0.5.62，再到策略頁匯入新 `team-plan.json`、儲存並選用；從未操作的新場首層開始。普通多四消排序與新卡完整數值試算未新增，真機技能、冷卻、傷害及通關仍待驗證。交付內文件保留建置時快照，完成狀態以頂層 verification.json 為準。

## 2026-11-20 0.5.62：七步自動開場與匯入提示，編譯測試中

- 使用者明確要求「直接編譯新版測試」，本批升為 0.5.62-orbs，包含下方完整開場、必要原生技能綁定與保留進度檢查。
- 最新 0.5.61 log 選用通用設定、開場 0 步；未變身角色跳過變身後規則，再因火珠 3 顆不足四消而停止，沒有拖曳。隨後回報匯入錯誤，舊解析器確實不接受新 plan 第 6 步的 bindBodySkill 與 skill 0。
- 新版分別回報 schema／target／formation／盤面循環與開場步數錯誤；新增實際檔案匯入入口與原因傳遞案例。既有拒絕條件、隊伍及來源限制不變。
- 執行本批 Profiles／原生／Session、既有 solver 與 sanitizer、iPhoneOS arm64／簽章、編隊瀏覽器及四份 iPhone GUI 驗證。完成前不宣稱測試或交付通過；真機技能效果、時序與通關仍待驗證。

## 2026-11-20 マグナード七步自動開場：來源已完成、尚未編譯測試

- 使用者要求「動手」後新增 [完整 team-plan](../templates/magnard-gamewith-589197/team-plan.json)，ID `magnard-gw589197-full-r1`，包含原編隊、5→1→3→4→2→1→6 七步開場與原十條循環。六次變身採 0.5.61 log 讀到的固定技能 ID；第 6 步從原生讀取並綁定 #14360 本體技能。保留原 post-opening 與編隊檔，不覆蓋已存策略。
- 新 `bindBodySkill: true` 僅限明確本體、skill 0、無變身／消耗武裝的開場步驟。必要讀取重新核對單人身分、原生角色／參數表、有效操作窗口、非暫時形態、原生與快取階段 0、非進化／循環根技能；兩次原生表格與技能紀錄一致才取得非零 ID，之後仍由既有精確來源／ID、冷卻與使用條件施放器處理。可選診斷快取不能授權技能。
- 綁定保留到該步確認完成，未就緒後停止重開也不能換成另一 ID；開場紀錄保存實際技能、使用次數及確認時的 wave。含綁定步驟的完整計畫不推測手動開場進度；停止後即使形態相同，額外技能或已觀察到的轉珠回合也會拒絕接續，避免重放中間本體技。原有完整計畫及多人範圍不擴張。
- 已撰寫格式／匯出往返、完整七步／第三與第五盤輪替、停止中原生完成、缺回覆不重播、換 ID／武裝拒絕、原生資料缺失／進化階段／讀取競態等案例。**案例尚未執行；本輪只做來源審查、JSON、來源括號／include、shell 語法及差異靜態檢查，未跑產品測試、編譯、CI、升版或交付。** 0.5.61 無法匯入新完整 plan；下一次明確「編譯測試」再驗證並產出新版本。真機開場效果、CD、循環與通關仍待驗證。

## 2026-11-20 0.5.61 新 log：マグナード未變身，啟動提示來源已修、尚未編譯

- 目前六格原生觀察仍為 `[14359,14407,14422,14389,14383,14359]`，選用的開場後普通策略要求 `[14360,14408,14423,14390,14384,14360]`；策略無地下城限制，停止原因為形態不符。本場搜尋／候選／起手／技能均為 0；保留的三次完成紀錄明確屬於較早場次的單次轉珠，不能視為本場 Auto 進度。
- 普通策略的拒絕訊息新增各格目前／要求編號、無有效隊員及地下城／子關卡差異。保留原匹配結果與完整開場／固定計畫各自的形態判定，不讓變身前隊伍通過開場後策略。手動七步完成後、首盤未轉時才適用現有循環。
- 新 log 取得五種變身前本體技能 ID，涵蓋七步中的六次變身動作；第 6 步 #14360 本體技能 ID 仍未知，完整自動開場未實作。詳見 [本場診斷、七步操作與原生技能證據](magnard-start-2026-11-20.md)。
- 本批只作來源審查、附件／模板 JSON 核對與差異檢查，**未跑產品測試、編譯、派 CI、升版或打包**。下一次明確「編譯測試」再驗證本批；0.5.61 既有交付與通過收據不代表本次來源已驗證。

## 2026-11-20 0.5.61：全部已公開新角色與マグナード編隊，編譯測試並交付

- [CI 195](https://github.com/hugotang/padcheaper/actions/runs/44739078074) 在 `b90e0f3202ea258cfe67a9d94f1784f9cee15179` 完整通過 schema／Profiles、原生／Session、solver、ASan/UBSan、iPhoneOS arm64／嚴格簽章、編隊瀏覽器及四份 iPhone 首次／重啟 GUI；四份報告均 done／success=1／零 failures。CI192 因補充來源換行一致性修正而主動取消，不列為成功。
- CI193 的兩次執行通過圖鑑／Profiles／原生／Session，但歷史 0.5.50 B5 的 800ms 搜尋分別兩次／三次失敗（22/24、21/24），均未編譯。查明斜轉引導在 2/3 預算被提前截斷後，來源 `b5f554c` 改為保留原整體截止時間，再由本次 CI 驗證；兩次失敗仍記入收據，沒有放寬總預算、步數或出手門檻。
- CI194 已通過編譯、原生／Session、搜尋、瀏覽器及簽章，但第一份 GUI 在鍵盤延後移動時量到返回按鈕越界，後三份未執行。`b90e0f3` 加入輸入期間的 viewport 同步；舊來源重現／新來源通過的本機案例及本次四份 GUI 均保留，CI194 不列為完整通過。
- 新增 154 筆（149 個較舊圖鑑上限之後的公開編號，加上 5 個上游新啟用的較早編號），14,383 筆、最高 #14442；最新 89 筆全量查找、分享、變身、未知數值拒算及マグナード編隊保存／CD 回歸通過。編輯器實測 #14442／#14359、匯入／儲存／重載與技能原文。本機資料模型及來源驗證通過。
- 下載 artifact 已核對來源 SHA、圖鑑／補充來源／模板內容、Mach-O arm64／iPhoneOS15 和簽章；建立 `E:\ipa\PADCheaper-0.5.61-orbs` 及 ZIP，逐檔核對 324 項雜湊與 325 項 ZIP 內容。dylib SHA-256 `4bced54a94ec926308a4ebdf59c26f9a0dbeead89c7fe294f87e23c747aba0d6`，ZIP SHA-256 `5966249293a69cfcd2f1f0ae108bf8d8b7f015af51726d72b09e1728c0dac378`。完整證據見 [verification-0.5.61.json](../research/verification-0.5.61.json)。
- 修正後 Windows 與 macOS 的歷史珊瑚 B4／B5 各 24/24 通過，兩平台分別獨立核對 48 路線／288 色相；這不涵蓋最新 0.5.60 荊棘盤失敗，荊棘資格和固定計畫手動後續跑未改。六份現有編隊模板匯入／分享往返亦通過。マグナード仍需手動七步開場，沒有最大四消排序；最新補充卡的 HP／回復／減傷試算仍未完整。真機套隊、技能效果與通關均未驗證。
- 交付內原始文件保留建置時快照；完成狀態以頂層 `verification.json` 與 `START-HERE-0.5.61.md` 為準。

## 2026-11-20 0.5.61 CI194：編譯與 B4／B5 通過，鍵盤視窗同步修正待驗

- `b5f554c` 的完整原生／Session、sanitizer、圖鑑／模板、B4／B5 各 24/24、iPhoneOS arm64 編譯、簽章及瀏覽器通過。先前失敗的 B5 斜轉盤三次 800ms 為 620／682／798ms；仍需真機時間驗證。
- 第一份 iPhone GUI 在搜尋框取得焦點後量到返回按鈕 top=-10px，後續截圖已完整可見；報告為 success=0，後三份未執行，CI194 不列為完整通過，也未建立交付。
- 編輯器原只在 viewport 事件當下同步。改為輸入框聚焦期間逐幀核對鍵盤可視範圍，只在數值改變時寫樣式；維持縮放、焦點和捲動，離開輸入框後停止。補上無後續事件的延遲 viewport 移動回歸；舊來源 top=25／可視頂部=35 重現越界，修正後 top=60 通過。本機完整瀏覽器回歸已通過，新來源待完整 CI。

## 2026-11-20 0.5.61 CI193：新圖鑑／原生通過，既有 B5 時限失敗後修正

- CI193 兩次在相同來源 `d193011` 通過圖鑑、模板 Profiles、原生與 Session，但歷史 0.5.50 B5 的 800ms 案例分別兩次／三次失敗，B5 為 22/24、21/24；B4 都 24/24。兩次均未編譯 dylib，也未跑瀏覽器／GUI，不列為交付成功。Windows 相同來源 B5 24/24，獨立 24 路線／144 色相通過；macOS 的 2000ms 同盤 6 次全部找到解。
- 查到嚴格六色四消的斜轉盤仍在 2/3 預算（533ms）時截斷引導，改由較弱後備繼續。原 800ms 總限內可完成的較後色彩焦點輪次因此失去機會。現讓符合既有 six-four eligibility 的斜轉盤與稀缺四色正交盤一樣使用原整體截止時間；其餘盤面保留分段。48 步、800/2000ms、完整重播及六色四消條件不變。
- 此追加來源修正的 Windows 模型／solver／公開 API smoke 已通過，歷史 B4／B5 各 24/24 並獨立核對 48 路線／288 色相；完整 macOS 編譯／原生／GUI 待新 CI，不以本機或較早版本結果代替。荊棘盤資格仍未改，最新 0.5.60 B4 回報不列入已修範圍。

## 2026-11-20 0.5.61：全部已公開新角色、マグナード編隊；編譯測試中

- 使用者明確要求「更新並編譯測試」，並擴大為所有新角色。組隊圖鑑新增 154 筆、由 14,229 至 14,383，更新既有 157 筆；PADDashFormation `4b7f486` 加上完整 SANBON #14354–14442 共 89 筆公開補充。來源及缺號說明見 [圖鑑更新](catalog-update-2026-11-20.md)。
- 新卡可編號查找、編隊、變身及讀技能原文；缺失的原生技能 ID、曲線、隊長參數保留未知，含補充本體／武裝的 HP、回復及減傷試算不產出已知總數。組隊和試算 supplement 雜湊綁定。
- マグナード新增 `formation.json` 和分享連結，既有 `post-opening.json` 同包交付；SLv.1 武裝／同步 138／潛覺 48、41 保留。完整自動七步開場與最大四消排序仍未完成。
- 本機編隊／隊伍數值 32 項／地城 14 項、89 筆公開清單及模板回歸、6 項補充來源／跨平台換行與實際 Edge 編輯器查找／匯入／保存／重載已通過。原生 Profiles／Session、iPhoneOS／簽章、sanitizer 與四份 iPhone GUI 仍待本次手動 CI；不以 0.5.60 的結果替代。
- CI192 在 protocol tests 階段因交付前發現 Windows／macOS 換行會改變 supplement manifest digest 而主動取消；改以 canonical JSON 與原始 response bytes 綁定，新增 LF／CRLF 一致性案例，再派完整 CI。該取消建置不列為通過。
- 珊瑚最新 0.5.60 回報在 B4 首攻搜尋前失敗：新盤含兩顆荊棘，六色四消補搜資格未啟用。此版更新圖鑑與模板，未變更該搜尋／同場繼續機制，歷史 B4 測試不能代表此新盤已解決；真機仍未驗證。

## 2026-11-20 マグナード GameWith 589197：手動開場後策略，未編譯測試

- 依 [GameWith 589197](https://xn--0ck4aw2h.gamewith.jp/article/show/589197#basic) 建立 [マグナード模板](../templates/magnard-gamewith-589197/README.md)，主檔為 `post-opening.json`。適用單人、手動完成明列七步且首盤未轉；沒有指定地城，也不選關、套隊或重打。
- 十條普通規則先處理キャンティ洗版／淨化，再判斷マグナード、ラピア、ヴォルケン，最後リップル供珠。雙隊長使用同組 `accepted/every:2/startAfter:2`：保留手動技能前兩盤，預期第 3 盤先第 1 格、第 5 盤第 6 格。火／水／心各要求首批直線四連，啟用有原生資格才補 L 的武裝無效回復。普通求路達標後仍以 Combo 排序，沒有宣稱最大四消或傷害。
- 網頁圖片與 SANBON 公開角色回應交叉核對六格本體／武裝、變身、CD、技能文字、同步覺醒 138 及兩個潛覺 48／41；來源與配裝假設保存在不可執行的 `strategy.reference.json`。內建圖鑑上限 #14257，查到的上游 revision `4b7f486ed3d98c4088e95c3ac64c4a29886db6b9` 亦僅到 #14337；都缺新卡，公開回應沒有原生技能 ID。**完整自動開場及可編輯的編隊整包尚未完成**；普通循環使用既有 `skill:0`、固定變身後角色與本體來源，未放寬開場或原生檢查。
- 加入未來交付清單及匯入／時序案例；本輪僅作來源、JSON、腳本語法與差異靜態檢查，**未執行產品解析器、Session、求解器、測試套件、CI 或編譯打包，也未升版本**。0.5.60 的通過紀錄不驗證此新模板。後續需核對實際開場銜接、條件效果／CD、五回合淨化限制、L 回復、搜尋、傷害與耐久。

## 2026-11-20 0.5.60 編譯測試與交付完成：B4／B5 兩平台各 24/24

- [CI 191](https://github.com/hugotang/padcheaper/actions/runs/44690242863) 在來源 `71a0e32e14bee22682f1a523803312186cf166f7` 完整通過原生／Session、schema／solver、ASan/UBSan、iPhoneOS arm64／嚴格簽章、瀏覽器與四份 iPhone 首次／重啟 GUI。舊計畫開場拒絕、未操作 B1 換 r7 可開始，以及 consumed 同場防重播案例均通過。CI189 在完成前因搜尋排程改善主動取消；CI190 的分段截止及布林測試資料失敗已修正，兩者不列為成功。
- Windows 與 macOS 各自 B4 四盤 24/24、B5 四盤 24/24 成功，仍是原 48 步、800/2000ms；獨立 Python 各核對 48 路線／288 色相，共 96 路線／576 色相。普通搜尋無須取色或追加回合；條件式 fishing 的未成功結果另保留，不混作普通驗收。
- 已建立新的 `E:\ipa\PADCheaper-0.5.60-orbs` 與 ZIP，核對 440 項套件雜湊、441 項 ZIP CRC／逐檔內容及 CI artifact 一致性。dylib 12,170,928 bytes，SHA-256 `ee85b9bb1a5249df4000fef20709eec8022541b9c8527a07d6412b7d43b635d9`；ZIP SHA-256 `9cf0c2eee9df4fd7cc2436cca2d8935a121ccebed09f8ee08d69ad00fb2ed24b`。完整證據見 [verification-0.5.60.json](../research/verification-0.5.60.json)。
- 更新引擎後匯入並選用 `coral-fixed-585607-v90-r7`，從自行開始且未操作的新場 B1 啟動；已消耗且停止的同場不可重啟。這次確認搜尋、編譯與模擬測試，手機原生時間、B4／B5 擊殺、B6→B7 冷卻及全程通關仍待真機，`device_verified=false`。交付內文件保留建置時快照，完成狀態以頂層 `verification.json` 為準。

## 2026-11-20 0.5.60 CI190 失敗後修正，待重驗

- [CI190](https://github.com/hugotang/padcheaper/actions/runs/44688754463) 的 schema／Profiles、solver、原生及 ASan/UBSan 通過；B5 24/24。B4 22/24，0.5.59 首盤的兩次 800ms 在引導的 533ms 分段截止時未完成，2000ms 案例找到解只需 583–649ms。改讓恰好四顆可搬運稀有色的引導使用原 800/2000ms 整體預算，建表仍計入、取消仍有效；其餘盤面保留原分段。
- 新 Session 案例以 `@(unsigned)` 建了數值 autoSelect，違反布林 schema；改成真正布林值。CI190 未通過這些案例、未建置 dylib／GUI／交付，不能列為完成驗證。待後續完整 CI 實測。

## 2026-11-20 0.5.60 B4 搜尋修正：本機驗收通過，完整 CI 待驗

- 明確「修 B4 搜尋，編譯測試」後，四盤基線只有 6/24 通過。新增恰好四顆稀有色的連續拖曳距離表，分開手持該色／其他色；保留不同端點及稀有色候選。所有建表、取消、搜尋都計入原預算，沒有原盤辨識、預存路線或額外回合。
- Windows B4 四盤 24/24、B5 四盤 24/24 通過，保持 48 步與 800/2000ms；獨立 Python 核對共 48 路線／288 色相。可攜 solver/model、私有幾何／搬運與公開 API smoke 通過；新增搬運測試最初使用不支援尺寸的失敗已修正，保留初次日誌。Windows smoke 無 sanitizer。
- B4 普通原盤驗收改為正式建置門檻，任一未過即阻止 dylib 建置；單次／連續取色另作條件式診斷。新增 7,260 個小盤狀態的合法拖曳距離核對、取消／到期案例及 B4 sanitizer 輸入。
- 先完成較小的手持稀有色距離表之全色焦點輪次，再按需建另一表；本機最慢的舊 B4 盤由約 438ms 降至約 200ms。CI189 在完成前主動取消以建置此調整，不列為驗證成功；最後 Windows 完整回歸與 B4／B5 各 24/24 重驗通過。
- 一併納入下方舊計畫開場檢查與可見計畫 ID。runtime 候選 0.5.60-orbs，計畫維持 r7；Objective-C／Session、ASan/UBSan、iPhoneOS arm64／簽章與四份 iPhone GUI 仍待本次手動 CI，尚未交付。手機時間、傷害、B6→B7 冷卻及全程通關未驗證。

## 2026-11-20 0.5.59 新 log：仍用 r5，B4 啟動內容檢查待驗證

- 本場引擎 0.5.59、計畫 r5，完成 13 盤、輸入故障 0；B4 兩盤確認 28／47 步，首消四顆組只有 4／3，最後第一敵剩 19.44%。出手前吸收已覆蓋，兩次都沒有木吸收敵人。六色四消引導／改寫次數均為 0；本場沒有啟用 r7 的嚴格條件。
- 新增已知珊瑚關卡／隊伍的開場內容檢查：B4 兩步與 B5 收尾缺少六色各四消、效果覆蓋，或 B4 敵人名單／技能後木吸收目標時，在第一個動作前拒絕並說明缺少項目。保存／匯入／匯出不改寫，複製與改名不繞過檢查，原同場 consumed 防重播優先保留。策略頁顯示當前計畫 ID 與待驗狀態。
- 兩張新 B4 盤加入共同四盤探針及舊路線拒絕案例，保留版本、原盤／路線、強化珠與轉轉位置。已撰寫 Profiles／Session／GUI 案例，尚未執行；詳見 [本場調查與剩餘問題](coral-b4-2026-11-20.md)。
- **只有來源修改與靜態檢查，未執行測試套件／求解器、派 CI、升 runtime 版或建立新 dylib／交付包。** C++ 探針及 solver 案例 `-fsyntax-only -Wall -Wextra -Werror`、JSON／來源雜湊與四盤資料一致性、shell 語法、來源括號及差異檢查通過；未作 Objective-C／Session／GUI 編譯。B4 搜尋仍未完成驗收；0.5.59 的既有 CI 與 B5 通過不驗證本批修改，也不證明完整計畫修好。

## 2026-11-20 0.5.59 編譯測試完成：B5 兩平台 24/24，B4 尚未完整通過

- [CI 188](https://github.com/hugotang/padcheaper/actions/runs/44671512108) 在來源 `c08eb628f35d51b543d35a635231687fb0af4d30` 完整通過原生／Session、schema／solver、ASan/UBSan、iPhoneOS arm64／嚴格簽章、瀏覽器與四份 iPhone 首次／重啟 GUI。Windows 可攜回歸、私有快取／改寫／取消案例、版本資料、目錄、編隊／隊伍／地城與 Edge 編輯器亦通過；Windows smoke 無 sanitizer。
- B5 四份歷史原盤於 Windows 及 macOS 各 24/24 次搜尋成功，全部在原 48 步、800/2000ms 預算下找到並重播六色各四消。Windows 首輪只有 6/24 的失敗也保留於收據。獨立 Python 分別核對兩平台各 24 條路線／144 色相，首消計數全部一致。
- **B4 仍未完整通過**：Windows、macOS 的第二張普通搜尋各 6/6，第一張普通搜尋及單次／連續取色仍失敗。CI 的編譯／回歸成功不代表 B4 或完整 plan 修好，沒有建立 E:/ipa 新資料夾或 ZIP，最新正式交付仍為 0.5.57。
- CI 候選 dylib `12,171,632` bytes，SHA-256 `bf0920fa20cb6579ef5aeabb070c9caa15ebe05dee590791d23f0604d51a2dd6`。核對來源 commit、r7 plan、iPhoneOS／arm64／iOS15 metadata、簽章及四份 GUI 收據；完整證據見 [verification-0.5.59.json](../research/verification-0.5.59.json)。真機 B5 傷害、手機預算、B6→B7 冷卻及全程通關仍未驗證，`device_verified=false`。

## 2026-11-20 0.5.59 編譯測試中：B5 原盤 24/24，B4 仍未完整通過

- [CI 187](https://github.com/hugotang/padcheaper/actions/runs/44669188727) 原生／Session、schema／solver、ASan/UBSan 及其他模型回歸已通過；最後 B5 探針編譯缺少 macOS SDK root，`string.h` 找不到。補上 `xcrun --sdk macosx --show-sdk-path` 的 `-isysroot`，重派完整 CI。該失敗 CI 尚未執行 B5 探針、iPhoneOS 建置、瀏覽器或 GUI，這些不列為通過。
- 使用者已明確要求編譯測試。第一輪區段改寫只有 6/24 次 B5 搜尋成功；此結果未列為修復。新增只用於嚴格普通六色四消的逐色快取引導，交換只更新兩色、不同布局保留候選，所有解仍以原有完整色相與路線重播驗證。
- 最終 Windows 可攜回歸、私有引導／改寫幾何、公開 API smoke 已通過；四份 B5 原盤在 800/2000ms、48 步各三次全部通過（24/24），最新 0.5.58 原盤取得 42 步六色四消。Windows smoke 沒有 sanitizer；macOS ASan/UBSan 尚待本次 CI。
- B4 第二張原盤普通搜尋 6/6 通過，第一張仍 0/6；單次／連續取色另行記錄。不能以 B5 成功宣稱完整 plan 已修復，**不建立正式 E:/ipa 交付**。
- runtime 候選為 0.5.59-orbs／r7。macOS 原生／Session、iPhoneOS／簽章、瀏覽器及四份 iPhone GUI 仍待本次手動 CI；完成後另記實際結果。真機傷害、B6→B7 冷卻與全程通關仍未驗證。

## 2026-11-20 珊瑚 B5 重複收尾失敗：r7 來源修改，尚未編譯測試

- 0.5.58／r5 新 log 的 B5 存技盤首消 0 四消，收尾盤首消 4 四消、6 Combo，放手前吸收／無效覆蓋，結算後剩 10.46%。連同 0.5.50、0.5.52、0.5.54 的失敗盤，整理為四份固定驗收資料；這些是歷史證據，不是新搜尋結果。
- 保留 B5 技序與存技盤來接上 B7 Solomon CD4；r7 只把 B5 收尾補上六色各四消及新鮮效果覆蓋。所有轉珠上限與技能順序未增改。r5／r6 已儲存策略保留，新 ID 必須自行匯入選用，不解除同場 consumed 防重播。
- 普通嚴格六色四消新增完整路線區段改寫，包含早期／中段，使用相同兩端點的新路段後重新重播尾段。主搜尋保留原預算最後三分之一給最多兩輪、每輪八個來源；候選始終受原步數、固定起點、膠帶、轉轉、完整色相及放手條件限制。新增執行輪數／候選診斷。
- 四份 B5 原盤的 800／2000ms、48 步驗收探針已接入明確建置測試入口；任一搜尋不合格即 exit 2、測試失敗，不能用一般回歸或 CI 綠燈代替。B4 同用此搜尋，仍須重驗其原盤與真機銜接。
- **只有來源修改、案例撰寫與靜態檢查；未執行測試、求解器、CI、dylib 建置或打包，也未升 runtime 版。** C/C++ `-fsyntax-only -Wall -Wextra -Werror`、JSON／產生器、Python AST、shell 語法及差異檢查是靜態證據，不代表新路線、原生／Session 或通關成功。下一次明確「編譯測試」再執行驗收；目前不能說已修好。詳見 [B5 調查與待驗收事項](coral-b5-2026-11-20.md)。

## 2026-11-19 0.5.58 編譯回歸完成；B4 原盤驗收未過，未交付

- [CI 186](https://github.com/hugotang/padcheaper/actions/runs/44551918880) 在來源 `1c4003ecff14bbdb331a29ba7a2178e6d6dfb7bb` 完整通過原生／Session、schema／solver、ASan/UBSan、iPhoneOS arm64／嚴格簽章、瀏覽器與四份 iPhone 首次／重啟 GUI。CI185 的 Bash 空陣列問題已修正；它未到達的項目不曾列為通過。
- 本機 Windows 模型與求解器、版本資料 7 項、隊長目錄 11 項、隊伍模型 32 項、地城 14 項、編隊及 Edge 編輯器通過。Windows smoke 沒有 sanitizer；sanitizer 由本次 macOS CI 執行。
- **B4 功能驗收仍失敗**：Windows 原盤普通 12、單次取色 24、連續取色 12 次全部未取得六色四消；macOS 本次 48 次中 0 次合格。探針 exit 2 被明確標示為驗收失敗，CI 繼續檢查編譯與原生程式，沒有把搜尋失敗改成成功。獨立 Python 核對 36 條路線／216 色相的首消計數均相符。
- CI 候選 dylib `12,134,912` bytes，SHA-256 `177b08162188459cda59dff938dfef30e6acb664c94f6ce8452b4043f28a7724`；已核對來源 commit、r6 plan、iPhoneOS／arm64／iOS15 metadata、簽章及四份 GUI 收據。詳見 [驗證紀錄](../research/verification-0.5.58.json)。**未建立 E:/ipa 的新資料夾或 ZIP，最新正式交付仍為 0.5.57。**
- r6 的契約／目標／診斷修正可以阻止弱攻擊，但仍未解決有界步數與時間內的搜尋。下一步需先讓兩張原盤及其他盤面取得合格路線，再驗證真機 B4 目標／傷害、B5 技能銜接與全程通關；`device_verified=false`。下方為此次建置前及失敗 CI 的歷史紀錄。

## 2026-11-19 0.5.58 編譯測試：B4 搜尋驗收未通過

- 使用者明確要求「編譯測試」。一般 Windows solver/model、8P、形狀引導及公開 API smoke 已通過；兩張實際 B4 原盤以 beam512、48 步、800／2000ms 各三次均未找到六色四消。無解候選不會被視為成功攻擊；庫存足夠不代表限定步數／預算下能找到路線。
- 曾測試稀缺色優先、共用形狀提示、供珠去重、整體布局及分段補搜，仍未通過兩張原盤。這些實驗未納入 runtime；保留原 r6 契約與診斷修正。單次／連續撈珠另以相同來源重測，結果將收入研究收據。
- runtime 候選升為 `0.5.58-orbs`，接續完整原生／Session、sanitizer、iPhoneOS／簽章、瀏覽器及四份 iPhone GUI。此段為 CI 前快照，不能推定上述檢查已通過。
- **B4 功能驗收失敗，不建立正式 E:/ipa 交付。** r6 目前是防止弱攻擊的修正，尚非已驗證的 B4 解法；原盤搜尋、真機傷害／目標、B5 冷卻銜接及全程通關仍未解決。
- [CI 185](https://github.com/hugotang/padcheaper/actions/runs/44549231794) 的 schema／solver／ASan/UBSan 通過；新增探針腳本在 macOS Bash 3.2 的 `set -u` 空陣列展開失敗。改用明確無參數／有參數分支後重派完整 CI；尚未到達的原生／Session／iPhoneOS／GUI 不列為通過。

2026-10-28，使用者要求先累積功能，等明確說「編譯測試」才一起建置與驗證。iOS GitHub Actions 已改為只有 `workflow_dispatch`；推送與 PR 不自動建置。

一般開發先修改程式、補測試案例並檢查差異、語法與設定格式。收到編譯測試指示後，再執行測試、iPhoneOS 編譯、模擬器檢查及打包；若失敗則修正後重跑需要的項目。交付檔必須來自通過檢查的同一 commit。

## 2026-11-19 0.5.57 新 log：B4 弱攻擊契約，r6 來源未建置

- 13 盤／22 技能、輸入故障 0，停於 B4，第三敵剩 33.49% HP。兩盤送出的 34／43 步皆確認放手，求路及放手前吸收已覆蓋；結算後效果到期不能反推上一盤被吸收。最後三盤紀錄不足以驗證本場 B2 潛覺分支。CI184 不證明通關。
- B4 首消四顆組只有 2／3，舊 `six_colors_fours` 只強制六色＋心四。專用 Atori 每組四顆的雙隊長倍率比為 9；此次補入 AppMedia 基本六色各四顆的明確出手條件。新 `requireSixColorFours` 在求路、取色與重播每個相關相位都核對，缺色四消不可回退成弱攻擊；這不是傷害保證。
- r6 保留原技能及 B4 兩盤上限，加入完整敵人名單、技能後效果覆蓋，以及依新鮮吸收色選木吸收敵人的條件目標。已知不存在才略過，未知／變動／缺少點選回覆即停止；技能後重查，原生輸入仍受單人、來源、身份與窗口約束。`targetSlot=0` 代表未指定，診斷已明列，並保存個別吸收色／回合數。
- 已撰寫 schema、原盤、色相、Session、原生及 GUI 儲存案例；**案例未執行，沒有編譯新 dylib、派 CI、升 runtime 版本或打包**。C 模型、C++ 求解器及 solver 案例 `-fsyntax-only -Wall -Wextra -Werror` 通過；另作 JSON／Python AST／產生器／來源差異檢查。這不是 Objective-C++ 編譯或新路線驗證。
- 新 ID `coral-fixed-585607-v90-r6` 需下一次包含本批來源的建置，0.5.57 不支援新欄位。待明確「編譯測試」再驗證原盤在 48 步及手機同級預算下的實際解、原生／Session／sanitizer／iPhoneOS／GUI。B4 擊殺、B5 技能銜接與全程實機仍待驗證；其他樓層的傷害假設已列入[完整檢查與限制](coral-b4-2026-11-19.md)。

## 2026-11-19 0.5.57-orbs 編譯測試與交付完成

- [CI 184](https://github.com/hugotang/padcheaper/actions/runs/44531845996) 在來源 `3d1077eeb5c19f27743be60f6f770831fabde739` 完整通過：原生記憶體／輸入、Session（含 B2 新案例）、schema、solver、ASan/UBSan、iPhoneOS arm64／嚴格簽章、瀏覽器及四份 iPhone 首次／重啟 GUI。先前 CI183 的 Session 案例型別警告已修正。Windows 可攜模型、版本資料、隊伍／地城及 Edge 編輯器亦通過；MinGW smoke 未使用 sanitizer。
- B2 原盤以六個共用轉轉相位、48 步／beam512，800ms 與 2000ms 各三次均找到並重播通過 47 步路線，最低首消五色、三組四連、6 Combo，後續闇珠消除共 7 Combo。這仍以新鮮原生火／木資格為前提，不是手機預算或回復時序的驗證。
- 已交付新的 `E:/ipa/PADCheaper-0.5.57-orbs` 與同名 ZIP，獨立核對 431 項套件雜湊、432 項 ZIP CRC／逐檔內容及 artifact 一致性。dylib 12,134,688 bytes，SHA-256 `c52c446d5643039050b52416d0e09a3cdd18b8cc57d94acb12965af803167f21`；ZIP SHA-256 `2b6c5c65e851a8e46acfa09d829a3db06b2dc5532d13c486db1d2fa2e22128a5`。詳見 [驗證收據](../research/verification-0.5.57.json)。
- 本段更新下方歷史待驗狀態；immutable 交付保留建置時說明快照，完成證據由頂層 `verification.json` 提供。更新引擎後匯入並選用 `coral-fixed-585607-v90-r5`，從自行開始且未操作的新場 B1 啟動；已消耗且停止的同場不可重啟。裝置回復時序、傷害、耐久與全程通關未驗證，`device_verified=false`。

## 2026-11-19 0.5.57 編譯測試已獲授權

- 使用者明確要求「編譯測試」，開始驗證本批 r5 來源。Windows 可攜 solver/model、8P、形狀引導與公開求解器 smoke 已執行通過；MinGW smoke 未使用 sanitizer。
- Windows 以新 log 的 42 格 B2 原盤、轉轉39及六個共用色相、48 步／beam512 搜尋：800ms 與 2000ms 各三次，全部找到並重播通過 47 步路線，最少首消五色／三組四顆／6 Combo，後續既有珠消除闇色後共 7 Combo。這以原生核准火／木提供者為前提；不代表手機預算、回復時序或傷害已驗證。版本資料、目錄、隊伍／地城模型及 Edge 編輯器亦通過。
- runtime 升為 `0.5.57-orbs`，須搭配 `coral-fixed-585607-v90-r5`。本段為建置前快照：macOS 原生／Session、ASan/UBSan、iPhoneOS／簽章、瀏覽器及四份 GUI 仍待本次手動 CI。完成結果將記於交付包頂層 `verification.json`，不能由下方歷史成功推定。
- 新版交付使用獨立資料夾與 ZIP。裝置時序、搜尋預算、傷害、耐久及全程通關仍待實機資料。
- [CI 183](https://github.com/hugotang/padcheaper/actions/runs/44530860692) 的可攜／sanitizer 及原生記憶體／輸入案例通過；Session 案例編譯被 `-Wauto-var-id` 擋下。將新增案例的字典變數改成明確 `NSMutableDictionary *`，並更新入口版本說明；完整 CI 重新驗證後才交付。

## 2026-11-19 珊瑚 v90-r5：B2 不可消潛覺回復（來源修改，未建置）

- 使用者指示「下一步」後，完成 B2 `finish` 的 `unmatchableRecovery` 明確開關。保留 GameWith 技序與原一盤收尾上限，補入 AppMedia 的火／木四連回復條件；沒有另加 Solomon、存技或技能回合。已產生 `coral-fixed-585607-v90-r5`，0.5.56 不支援新欄位，既有交付及使用者保存的 r4 不改寫。
- 以 23.6.1／107553 原始程式確認潛覺 41、有效 TPA 27／96、屬性去重、動畫期間扣減不可消及後續落下匹配。32 段政策專用 64-byte 指紋與兩次一致的唯讀來源收集，綁定隊員、catalog、金鑰、輸入、空佇列與戰鬥；詳見[原生依據](unmatchable-recovery.md)及[分析收據](../research/unmatchable-recovery-20261119.json)。
- 僅支援單人 B2、唯一存活普通敵人 `200974`、一個基本色不可消一回合、正常消除規則及普通珠盤面。要求原生掃描的第一組為孤立的合資格火／木四顆；清除模型遮罩後，以既有珠連鎖補受阻色，其餘五色首消。後續心四不混入首消回復計數。所有普通轉轉相位須通過；此分支的單次／連續 fishing、特殊珠、荊棘、釘珠、Combo 珠及首批 Combo 加算契約均拒絕。
- 求路／預覽定時覆核，起手／持珠及原生座標轉換後再次核對；來源或效果改變會撤銷路線並清理持珠。放手後只在相同 generation、turn、戰鬥的穩定回覆觀察不可消清零才前進；紀錄明確區分預測與清除樣本，不能將自然倒數或敵人重施歸因為潛覺回復量。停止及同場 consumed 防重播保留。
- 已撰寫固定落下盤面、單／多轉轉相位、來源與指紋失配、讀取競態、輸入邊界、回合後未清／未知、schema 與 r4/r5 並存及 GUI 匯入案例。**案例尚未執行，未編譯 dylib、派 CI、升 runtime 版或打包**。已做 GCC 的 C 模型與 C++ 求解器／案例 `-fsyntax-only -Wall -Wextra -Werror`；這不驗證 Objective-C++ 或實際執行。
- 靜態審查完成：7 份 JSON 無重複鍵、27 份來源／案例詞法括號、2 份 Python AST、213 個 Markdown 本地連結；產生器輸出與目前標頭／plan 相符。r5 資料相對 r4 僅新增 B2 開關及改 ID／名稱，原技能與上限逐項一致；32 段新指紋雜湊及全 manifest 重疊位元組一致。Git 差異檢查、log 目錄忽略、手動 CI 觸發及新文件／研究資料的未來打包清單均核對完成。
- 待下次明確「編譯測試」：原生／Session／solver／profiles 回歸、ASan/UBSan、iPhoneOS／簽章與 GUI。裝置仍需核對 B2 回復時序、原盤手機搜尋預算、實際傷害及後續全程通關；任意混合原生特效的佇列容量尚未證明。CI182 只驗證下方已交付的 0.5.56／r4。

## 2026-11-19 0.5.56 新裝置 log：B2 不可消阻擋（前一步來源修改，未建置）

- 新紀錄使用 `v90-r4`，本場完成 8 盤、15 次技能，輸入故障 0，停在 B2 `finish`；尚未到 B7。前一盤 `six-triples` 的首消及確定連鎖均沒有四顆組，但原生敵人 `200974` 從 3300 億降至 `139369497786` HP（約 42.23%），隨後觀察到闇不可消。兩站敵人資料均列 HP≤50% 的隨機一色不可消機制；不能把這次跨血線歸因於已被證明的四連違規或未知天降。
- 盤上已有 6 顆闇珠，`unmatchableColors=16` 卻與六色要求 `63` 衝突。普通搜尋立即返回 `insufficient-orbs`；撈珠枚舉 8192 個 inventory 狀態仍無可保留方案，沒有進入路徑搜尋、也沒有逾時。原停止訊息突出搜尋截斷與手動撈珠，掩蓋了不可消限制。
- `fixedBoardConditionsAllowed` 新增六色政策的不可消檢查，於本盤指定技能確認後、求路前執行，並在求路／拖珠期間持續覆核。真實技能淨化後可繼續；仍受阻或狀態未知則停止，`lastStop` 凍結顏色、回合數、政策、階段及當時可讀敵人證據。停止後閒置讀盤及同場拒絕重啟不覆寫原原因。未增加技能、轉珠回合或改動固定計畫 JSON。
- AppMedia 明列火／木四連解不可消，當時引擎尚未建模潛覺資格與解除時序；Solomon 在這份 log 還差 2 回合，不能直接加一個必要施放便宣稱解決 B2。**此步只修正前置阻擋與診斷；後續 r5 回復實作見上段，仍未建置**。最小化紀錄與來源見 [B2 不可消分析](../research/coral-b2-unmatchable-20261119.json)。
- 已補 Session 案例：三種六色政策、全色／未知／無關特殊珠不可消、技能實際淨化、普通非六色步驟、停止紀錄凍結與同場防重播，以及求路／持珠期間撤銷。**案例尚未執行；本輪未編譯、派 CI、升版或打包**。下一次編譯測試需驗證新增 Session 與既有原生回歸；下方 CI182 及 0.5.56 交付不驗證本批新來源，既有交付保持不變。
- 靜態檢查完成：三份來源／案例詞法括號、兩份 JSON 無重複鍵、變更 Markdown 的本地連結、分析摘要對照 log、固定計畫 SHA-256 未變及 Git 差異空白。`/log/`、`/logs/` 仍受忽略且無追蹤檔案，CI 仍限手動觸發。這些檢查不代表 Objective-C++ 編譯或案例執行通過。

## 2026-11-19 0.5.56-orbs 編譯測試與交付完成

- [CI 182](https://github.com/hugotang/padcheaper/actions/runs/44512518697) 在來源 `ddb65d2da2a06ce98c1fc5b25c20ccb310004c71` 完整通過：macOS 原生／Session（含 r4 新增狀態分支及診斷案例）、ASan/UBSan、iPhoneOS arm64／嚴格簽章、瀏覽器及四份 iPhone 首次／重啟 GUI。Windows 可攜模型／求解器／公開 API smoke、版本資料 7 項、隊長目錄 11 項、編隊、隊伍模型 32 項、地下城 14 項與 Edge 編輯器檢查亦通過；Windows smoke 沒有 sanitizer runtime。
- 本機測試完成後，已核對 328 份 LF 正規化來源／案例與送往 CI 的 commit 一致。交付文件攤平後發現產生器連結失效，修正打包連結整理並重跑 7 項 metadata 測試；兩份 Markdown 的原／新雜湊寫入 `documentation_link_rewrites`。此後改動只有交付工具、對應 Python 案例與驗證說明，未更動 iOS runtime、r4 JSON 或已編譯 dylib。
- 新交付 `E:/ipa/PADCheaper-0.5.56-orbs` 與同名 ZIP。427 份套件雜湊、ZIP CRC／428 項及逐檔內容獨立核對通過，CI artifact 的非 Markdown 檔案全部一致。dylib 12,116,496 bytes，SHA-256 `b624184674b058b8dfc3ff335e846d54b9707d454e1d969b4572e951a59d56dd`；ZIP SHA-256 `ffa6e9ad6c7d0b1e48945d82a193af0293c41c6face0072bee35ca34687afc00`。完整收據見 [verification-0.5.56.json](../research/verification-0.5.56.json)。
- 本段取代下方本批「未建置／未執行」狀態。更新後重新匯入並選用 `coral-fixed-585607-v90-r4`，從自行開始且未操作的新場 B1 啟動；同場 consumed 防重播保留。實機 B7 補刀、B12–B15 冷卻／傷害／耐久及完整通關仍待新 log，`device_verified=false`。

## 2026-11-19 0.5.56-orbs 編譯測試開始

- 使用者明確要求「編譯測試」，本輪驗證累積的 v90-r4 parser／Session／診斷與範本修正，執行 Windows 可攜模型、macOS 原生回歸與 sanitizers、完整 iPhoneOS arm64／簽章、瀏覽器及四份 iPhone GUI。結果完成後另記；下方「未建置」是開發時的歷史狀態。
- 版本定為 `0.5.56-orbs`；r4 新欄位需此版或更新引擎。交付加入攻略比較文件，工作流程保持手動；既有 `E:/ipa` 版本不可覆寫。實機 B7 補刀、B12–B15 冷卻／傷害／耐久及全程通關仍待新的裝置紀錄。

## 2026-11-19 珊瑚 v90-r4 狀態分支與後段技序（來源修改，未建置）

- 使用者指示「動手修正」後，新增 `coral-fixed-585607-v90-r4`。B7 原兩次攻擊合併為最多兩盤的狀態階段；每次行動前核對完整敵人名單 `200038/210524`，首盤技能後再確認目標。只有新鮮原生讀數確認 `200038` 已死、`210524` 存活且 HP≤50%，才進入最多一盤的補刀；兩敵全清則正常換層。未知、額外／不同敵人、超過血線或上限均不增加攻擊。補刀及原攻擊求路前須確認吸收／無效已覆蓋，規劃與拖珠期間繼續核對。這不把 cached opcode 52／40 當成復活事件證明。
- B12 破盾後改讀本體 HP≤50% 的完成條件，提早到達便直接施放 Solomon，不再多打一個固定階段。B13 保留 Keisy 至 B14 縮盤後；吸收無效已過期時實際嘗試就緒 Solomon，必須觀察到 bypass 才進入 Atori→Diena→Riku→Atori 收尾，保留一盤上限。
- B14／B15 採 AppMedia 的銜接方式：B14 首盤暫停 Keisy 循環，第二盤必要施放 Keisy 擴盤；其後以六色無四顆、有界存技確認 Solomon 就緒再收尾。B15 有不可消時必要施放 Solomon，確認不可消已清除才求路，接 Riku／Atori。沒有宣稱求路器已模擬火／木四連的潛覺回復時序；最終 Riku 階段仍最多兩盤，存技也計入。
- schema 1 新增嚴格欄位 `requireEnemyState`、`requireEffectsClear`、`holdLoops`、`enemy_state_or_floor_change`，以及循環動作的 `requireReady`。缺省維持舊計畫行為；新鍵需要下一次包含本批來源的建置，已交付 0.5.55 不能直接匯入 r4。舊策略不自動改寫，同場已消耗的固定流程仍不可重新開始。
- 每盤的求路前、放手前資料新增敵人身分／64-bit HP／存活／選取；原生放手及下一個穩定回合確認後，將 `fixedPlanAfterTurn` 綁定同一 generation、turn 與戰鬥身分，只寫一次。停止後的閒置讀盤與後續盤不能改寫舊結果。
- 已撰寫 schema／純條件、B7 一或兩盤後分支與上限、敵人改變撤銷手勢、B12 提早門檻、B13 效果回覆、Keisy 保留與必要施放、B15 不可消未知／未清除、逐盤診斷凍結等案例。**案例尚未執行**；本輪只產生 JSON、做 Python AST／JSON 格式與來源差異檢查，未編譯、執行測試、派 CI 或打包。待使用者明確要求「編譯測試」後驗證 parser／Session、原生回歸及 iPhoneOS；B7 實際補刀、B12–B15 冷卻／傷害／耐久與全程通關仍需新裝置紀錄。

## 2026-11-19 珊瑚 B7 雙 log 與最新攻略審查（未改程式）

- 兩份 `0.5.55-orbs`／`v90-r3` 紀錄本場均完成 20 盤、33 次技能，B7 兩盤放手確認、輸入故障 0；停止時 `200038` HP 0、`210524` 恰為 1800 億／3600 億。保留的複合動作 `90746`、opcode 52／40 及 Clammy HP 快照 0 支持復活機制的調查方向，但尚無完整事件時間線。B7 現行一次準備盤加一次收尾盤，缺少敵人階段及復活分支；待補每盤前後 HP／選取診斷與原生效果核對。
- 重新讀取兩站後建議以 GameWith 為主、AppMedia 補充機制與冷卻約束。新版 GameWith 相較 11-17 快照新增 B12 提早超根性處理、修改 B13 技能順序與吸收無效分支、補明 B15 火／木四連解不可消；現有 plan 與求路器尚未完整支援。詳見[攻略與 log 審查](coral-plan-review-2026-11-19.md)。
- 本輪只解析紀錄、比對文章及靜態審查；未修改程式或 plan，未編譯、執行產品測試、派 CI 或打包。第一份收尾用 800＋2000 ms 取得五四連，第二份普通補搜將一四連提高為三四連，均不能據此保證擊殺或全程通關。

## 2026-11-19 Git 忽略規則整理

- 根目錄 `.gitignore` 新增 `/log/`、`/logs/`，涵蓋裝置紀錄及診斷匯出的所有副檔名；原有 `*.log` 只涵蓋該副檔名，未涵蓋 `log/log_1.txt`、`log/log_2.txt`。
- 按用途整理規則，補上 CMake 建置目錄、原生物件／靜態庫／除錯符號、Android App Bundle／原生建置快取、Python bytecode／虛擬環境、JavaScript 相依套件、Xcode 使用者狀態及 Windows 資料夾中繼資料。
- 本次僅調整版本控制規則與文件；驗證範圍為 Git 忽略規則及差異檢查，未執行建置或產品測試，既有待驗證項目仍依下列紀錄。

## 2026-11-18 珊瑚 B5 收尾與 0.5.55 求解器驗證

- `0.5.54-orbs` 真機走了 17 盤、用了 29 次技能。B5 `finish` 確認了全部 48 步和放手，輸入故障為 0。六個共用轉轉相位的首消下限是六色、心四、五組四連和 7 Combo。求路前及放手前的敵方效果遮罩均為 6，我方貫通均為 7。下一個穩定回合我方遮罩為 0，敵人剩 38,299,089,084／340,000,000,000 HP（11.26%），觸及本步一盤上限。單次傷害仍缺少實測。
- 主搜尋用了 800 ms。舊版用 533 ms 從第 36 步補搜，未找到第六組四連。新版從第 32 步分岔。四連持平時，每個相位都須保留每組消除的顏色、原珠和形狀，包含強化與弱化珠。新增組限普通色，逐相位檢查毒珠、猛毒珠的消除量，並核對荊棘接觸及傷害上限。搜尋額外四連的結果與原目標的重播結果分別記錄。
- Windows 三次從零求解同一張 B5 原盤。每次使用 beam 512、最多 48 步、主搜 800 ms、普通補搜 533 ms，均得到 45 步、至少 8 首消 Combo、五組四連和心四。三次均通過保留原珠的選路條件。另一條同為 8 Combo 卻換掉原珠的候選被拒絕。舊 B5、B7 盤面、三種盤面尺寸、最多十個轉轉相位、形狀引導、求解器邊界及七項版本資料測試通過。
- CI 175 已編譯並建立靜態庫。Xcode 16.4 的 `lipo` 把放在 `-verify_arch` 後面的檔名當成架構，導致架構核對失敗。已把檔名移到選項前面。Windows 亦以之前兩張原盤各重搜三次，舊 B5 每次由四組四連提升至五組，B7 每次由三組提升至四組。[CI 175](https://github.com/hugotang/padcheaper/actions/runs/44327409622)
- 手動 CI 176 在 `macos-15` 完成，對應來源 `483ff493b5601e6256277754aa19fef9083eddc9`。iPhoneOS arm64 求解器靜態庫、macOS 模型及模擬輸入的 Session 回歸全部通過。本輪交付範圍為 `solver_only`。實機傷害、手機時間預算內的選路及 B5 通關仍待驗證。[CI 176](https://github.com/hugotang/padcheaper/actions/runs/44329604218)
- 交付 `PADCheaper-OrbSolver-0.5.55-ci176.zip`，已逐檔核對 17 個項目、九個標頭與建置 commit，以及靜態庫內四個 arm64 Mach-O 物件。ZIP 的 SHA-256 為 `a495132fff1a29c8cd1b7e3b509f58a0853ad955c44a44438a4963817c84fd6b`，`libOrbSolver.a` 為 `8a8e6bb1ca9b896a970592d7cc37ec437392cb659d40c113f5e77976a4822159`。

- 在 Windows 以 `a9bc65d` 重新產生含 14,229 張卡的離線編輯器，編隊匯入與隊庫測試、32 項隊伍模型檢查、14 項地下城比對均通過。Playwright 1.64.1 使用 Edge 和模擬的原生介面，通過五種視窗大小、編輯、儲存失敗與過期回覆等檢查。
- `0.5.55-orbs` 完整 dylib 的連結、簽章和 iOS 模擬器載入仍待驗證。珊瑚 B5 修正及 B1–B15 全程通關仍待真機紀錄。

## 2026-11-18 0.5.54 交付紀錄

- `0.5.53` 的 CI 173 排隊後以零個步驟結束。`0.5.54` 的手動 CI 174 驗證來源 `9691ea52172e64af9cd2c060864deda9555a1db7`，14 個步驟及四份 iPhone GUI 報告通過。[CI 173](https://github.com/hugotang/padcheaper/actions/runs/44310146753) · [CI 174](https://github.com/hugotang/padcheaper/actions/runs/44312785220)
- 已核對上版交付清單 415 項及 ZIP 416 項。`0.5.54` dylib 的 SHA-256 是 `11ad2a164118f8ffc165c1a2ee2fc809da48b04fe0b574abb9aa6eca7f42e4ef`，ZIP 是 `7e1f766c6ca0324b4dbdc6ce02f3266a1a83a1e7d3e33d7757f0cf88221944e1`。

## 2026-11-18 珊瑚 B7 真機停止與 0.5.54 驗證

- `0.5.53-orbs` 搭配 `v90-r3` 已走過 B5、B6，本場完成 20 盤、33 次技能，輸入故障 0。B7 的 `target-clammy` 和 `finish` 分別確認放手 44／44、19／19 步，首消均為六色、心四、6 Combo，四連分別為 4、3 組。兩次放手前觀察到敵方效果遮罩 0、我方貫通遮罩 7。下一個穩定回合兩敵 `200038`、`210524` 分別剩 73.98%、23.14% HP，收尾盤達 `1/1` 上限。每次攻擊的實際傷害及各自命中對象仍待裝置資料。
- B7 收尾的主搜尋用滿 800 ms。額外普通補搜用 533 ms，舊版保留了全部 19 步，只能從原終點延伸。改為保留途中的 18 步後，Windows 三次從頭以同一預算求路，均找到 48 步、4 組首消四連。用回原目標重播，六個相位均有首消六色、心四及至少 6 Combo。舊 B5 原盤採同一規則保留 32 步，三次均找到 44 步、5 組四連。原解持續保留到更高四連候選通過重播。本機 solver/model 回歸及 7 項版本資料測試通過。
- 執行歷史增加 `search.selectedBudgetMS`。B7 首盤的歷史同時出現初始設定 800 ms 和所選路線耗時 2000 ms，新欄位可辨別延長重試的預算。B7 殺敵、後續樓層及手機時間預算內的選路待真機驗證，`v90-r3` 可沿用。
- `0.5.53` 的手動 CI 172 通過原生回歸、arm64 編譯及嚴格簽章。其 GUI 在 `simctl bootstatus` 等待系統 App 時逾時，未進入探測程式。已啟動同一來源的 CI 173。`0.5.54` 把模擬器初次開機的等待調為 360 秒，仍須通過四次 iPhone GUI 測試才交付。新來源的正式驗證待本輪 CI。[CI 172](https://github.com/hugotang/padcheaper/actions/runs/44302442992) · [CI 173](https://github.com/hugotang/padcheaper/actions/runs/44310146753)

## 2026-11-18 珊瑚 B5 補搜審查與 0.5.53 本機測試

- 審查修正了額外搜尋最後一輪的選路。期限控制何時可再開始搜尋，已找到的候選會完成原條件重播，取消則撤銷結果。接續搜尋依剩餘步數保存回溯位置，單次取色在規劃、求解、重播均檢查膠帶。求路前、放手前及回合上限的效果各自讀取，吸收與貫通資料的有效性以原生讀取結果判定。
- Windows 使用裝置 B5 的 42 格原盤、六個轉轉相位、48 步上限及 512 beam。三次從頭以 800 ms 求解，均重現手機的 33 步、4 組四消、首消 8 Combo。額外 800 ms 中，普通接續先用 533 ms，三次都找到 45 步、5 組四消、首消 6 Combo，滿足首消六色及至少一組心四。另三次直接從手機路線接續得到相同結果。實際傷害與 B5 擊殺待真機確認。
- Windows 核心四組回歸、輸入與戰鬥模型、7 項版本資料、11 項隊長目錄、編隊與隊伍／地城模型、Edge 手機尺寸編輯器測試均通過。另以 Windows x64 Clang 21 執行 ASan 與 UBSan trap 模式的公開求解器測試，包含 48 步陣列邊界、無效前段、取消，結果 0 failures。單轉轉 Session 案例的盤面在獨立 C++ 驗證中觸發普通補搜、兩個單取色及一個連續取色來源，均保留原解。
- 目前工作區版本為 `0.5.53-orbs`，策略為 `coral-fixed-585607-v90-r3`。Windows 已執行 `ios/test.sh` 和 `ios/build.sh`，均停在缺少 Xcode 的 `xcrun`。macOS Session、iPhoneOS arm64、嚴格簽章及 iPhone 模擬器仍待手動 CI。遠端分支 `codex/entry-teams-041` 現時指向 `cb3d9b9`，須先推送本輪來源才能驗證及打包。

## 2026-11-18：0.5.52 裝機 log，珊瑚 B5 有轉轉時的四消補搜（來源修改，未建置）

- `v90-r3` 本場完成 17 盤、29 次技能。B5 `finish` 第 17 盤放手已確認 33／33 步，輸入故障 0；放手前六個共同相位重播均符合首消六色、心四，最少 8 Combo、4 組四消。下一個穩定回合原生敵人 HP 為 `9,759,643,302 / 340,000,000,000`（2.87%），屬性吸收及傷害無效仍在、我方對策為 0，達 `1/1` 上限停止。這是**結算後**的效果，不證明上一盤攻擊時沒有解吸收，也不是傷害回覆。
- 主搜尋已用滿 800 ms，並非沒有普通搜尋。漏掉的是**額外**的普通補搜：`attackQuality.ordinary=false`，兩次單取色及一次多取色各獲 266／266／267 ms、深度 7／7／5，皆未改善。有取色選項時，現在先在同一額外預算內用約三分之二，從原解的路徑接續普通搜尋；至少保留四分之一總步數給新走法（本盤保留 33 步，最多再走 15 步）。剩餘實際時間才分給單次／多次取色；沒有取色選項時仍作一次完整預算的普通補搜。
- 路徑前段須從原盤重播，沿用原起點、前一步、已移動的荊棘與所耗 HP，所有步數共用原手勢上限。只有原目標在相關相位重播達標、危險珠合格、荊棘傷害不增加且首消四消數嚴格改善才替換；否則沿用已確認可執行的路線。只改單人固定攻擊品質搜尋，沒有改技序、B5 上限、同場防重播、多人或原生時鐘。
- 固定計畫的 `executionHistory` 分別保留求路前 `fixedPlanBeforeMove` 與放手檢查 `fixedPlanBeforeRelease` 的效果，不與下一回合的 `fixedPlanProgress.lastStop` 混用。即時讀數不完整時，複製診斷顯示 `unknown`，不再把未讀取顯示為 0。這些欄位不授權補刀或推算傷害。
- 已補本次 7×6 原盤／33 步路徑、合成盤面接續提高四消、步數及荊棘邊界、普通／取色預算與失敗保留原解、跨回合效果診斷案例。這輪只作 C++ `-fsyntax-only` 與靜態差異檢查；未跑測試套件、建置 dylib、派 CI 或打包，使用中的 0.5.52 不包含修正。下次「編譯測試」才跑回歸及 B5 原盤 800 ms 搜尋對照；手機是否找到第五組、實際傷害與通關仍待驗證。

## 2026-11-17：0.5.52-orbs 修正審查問題並開始編譯測試

- 使用者要求「動手修正然後編譯測試」。本輪修正先前尚未建置的 v90-r3，執行 Windows 核心、macOS 原生／Session、ASan/UBSan、iPhoneOS／簽章、瀏覽器及四份 iPhone GUI；完成證據另行追加。來源、案例與下列能力目前仍待本輪驗證。
- 固定計畫每次已綁定停止保存原因及階段，同場 consumed 重啟拒絕不覆寫原始原因，既有上限停止保留完整 HP／效果證據。0.5.51 B1 log 停在 `attack-2`、第五盤放手但未確認回合；原停止原因未知，不能視為收尾上限停止已修復。
- 取消全樓層收尾一律兩盤。只有 B1 `buff-and-finish` 新增第二盤，透過 `retryRequiresBypass` 在技能完成後核對新鮮傷害吸收／屬性吸收／傷害無效覆蓋，未知或未覆蓋即停止；求路、預覽與持珠期間再次檢查，效果改變會撤銷舊路線。B5 的 Solomon 兩回合已用於準備盤和原收尾盤，B10 部分敵人首動新增吸收，B13 涉及 HP 時序，均維持一盤；B12／B14／B15 原上限不變。
- B1 第一個 Atori 每盤仍必要；只有第二個重複動作帶 `optionalAfterFirst`。略過必須同階段已有一盤、同一盤已取得相同宣告來源／技能的原生完成回覆，並通過補盤效果檢查。首盤、前一盤的回覆、只有成功求路或未知技能回覆均不能授權略過。匯入驗證拒絕無前置必要動作、變身／武裝／不同來源及缺少補盤效果檢查的宣告。
- 普通補搜改為單次使用完整額外預算，保留主搜尋及原路線。`fishing-unavailable` 只代表額外 fishing 階段未啟動；原 B1 盤已有 4 次搜尋、2 次回溯、800 ms，不能據此聲稱舊引擎沒有四消補強。更強四消目標仍須原契約重播成功才能替換。
- CI168 在來源審查發現需補強「求路後效果改變撤銷路線」時主動取消，未作為通過證據；加入回歸後以新 commit 重跑完整 CI。
- CI169 的新增效果撤銷案例失敗：前盤 `_releaseComplete` 仍保留 true，讓新盤求路時跳過效果檢查。改以目前 phase 決定檢查範圍，僅 Releasing／TurnWaiting 不查；未放寬案例，修正後重跑。
- 新增真實 Session 狀態機案例：必要技能未就緒、前回合回覆不得沿用、重複動作略過、首盤兩次仍必要、原生回覆缺失、三種未覆蓋效果與未知狀態阻擋、完整覆蓋放行；普通補搜一次完整預算及失敗保留原解。案例執行結果待本輪測試，不沿用 0.5.51 成績。
- 範本 ID `coral-fixed-585607-v90-r3`、名稱「珊瑚挑戰・固定 Atori・v90 受控補盤」，需 0.5.52 或更新引擎匯入。私人 log 不提交，既有 E:/ipa 交付不改動，工作流程保持手動。新增補盤效果檢查不是敵方傷害／存活模型；全程真機時序、傷害與通關仍待驗證。

## 2026-11-17：0.5.51-orbs 編譯測試與交付完成

- [CI 167](https://github.com/hugotang/padcheaper/actions/runs/44024491484) 在來源 `e2d3f5e5f1470a497a748a6a3eebf689ade982a0` 完整通過：macOS 原生／Session 與新增固定策略／診斷／品質回歸、ASan/UBSan、iPhoneOS arm64／嚴格簽章、瀏覽器與四份 iPhone 首次／重啟 GUI。產品測試失敗、編譯 warning/error、sanitizer error 均為 0；工具提示另列於[驗證收據](../research/verification-0.5.51.json)。
- Windows 8P、solver/model、private guidance、public solve smoke 與 metadata 7 項測試通過；首次不合法轉轉 fixture 已修正，保留首輪失敗與成功重跑證據。295 份來源／案例的 LF 正規化 SHA-256 與 CI commit 完全一致，成功測試期間無來源變動。Windows 沒有 sanitizer runtime。
- 已建立新的 `E:/ipa/PADCheaper-0.5.51-orbs` 與 ZIP；434 份套件雜湊、ZIP CRC／435 項及逐檔內容獨立核對通過。dylib 12,081,280 bytes，SHA-256 `14e97c312207cc57f8ede8cab64be28cf800c58fedf122fd7687e8a3f38b7214`；ZIP SHA-256 `94ecbdaab9b8c3c6369d16108536a7ade29816b15666d9a8048e48ca9d7b6bc3`。
- B5 原盤離線對照確認完整主搜尋預算可保住六色／心四合格路線，額外 fishing 確實嘗試；三次仍為三組四消，尚未證明更高火力。CI166 因發現主搜尋預算切分問題主動取消，修正後由本次成功 CI 重驗；詳見收據的離線報告。
- 新模板 `coral-fixed-585607-v90-r2` 需匯入並選用；已停止且 consumed 的同場不能重啟。此段取代下方本批待編譯狀態，但不表示 B2/B5/B7 真機已驗收，也不保證增加四消即可擊殺。未提高 B5 上限／新增補刀，`device_verified=false`，全程通關與 fishing 時序待裝置確認。既有交付及私人 log 不變。

## 2026-11-17：0.5.51-orbs 編譯測試開始

- 使用者明確要求「編譯測試」，本輪將所有已累積珊瑚來源／模板修正一起驗證，包括 v90 技能、B7 精確目標、B15 兩盤上限、首消缺色引導與診斷、達標後四消改善及有界 fishing、固定步驟上限診斷。Windows 核心回歸與 macOS 完整原生／Session、ASan/UBSan、iPhoneOS arm64、簽章、瀏覽器及四份 iPhone GUI 均須通過，才建立新交付。
- 版本定為 0.5.51-orbs；工作流程保持手動。既有 E:/ipa 交付和私人 log 不修改或納入提交；真機全程通關、傷害及 fishing 時序仍待裝置驗證。
- Windows 首輪 8P／solver-model 通過，但新增 locked-spinner 容量案例失敗：移除 spinnerMask 時未清除 spinnerColors，產生不合法比較盤面。已修正 fixture 並加合法性斷言，保留首輪失敗紀錄後重跑；沒有放寬產品判定。

- B5 原盤離線對照發現主搜尋的 2/3 預算切分會受速度／保存前沿成本影響，在取得最低可行路線前切去補搜。已取消尚未完成的 [CI 166](https://github.com/hugotang/padcheaper/actions/runs/44022996693)，固定攻擊改為先保留完整原始主搜尋機會，完成有限深度後才用剩餘時間改善；不增加總預算。最終驗證會在新來源重新派發。

## 2026-11-17：固定攻擊達標後繼續改善四消，來源修正待編譯測試

- 依使用者「動手修正此類 bug」實作。`FourAttack` 不再把最低六色／心四連達標視為補搜終點；主搜尋保持原有機會，完成後以原先剩餘時間、既有補搜及最多兩個回溯前沿尋找更多首消四顆組。臨時多一組四消條款只引導探索，候選以原合約重新評估後才能取代保留解；普通、存技與其他盤面模式不因此延長。
- 單人固定攻擊的普通路徑已成功時，現在仍可進入有界的取色品質階段。單次取色顏色與連續取色來源共用一個額外截止時間，最多一份原設定搜尋預算，且與此前搜尋合計不超過既有 2000 ms 單人上限；本階段不重試。這是 CPU 搜尋時間，原生操作／等色時鐘、B3 的 `maxGestureMS` 及交換上限均維持原規則。
- 品質取色要求比現有候選多至少一組首消四顆。每個成功候選仍按原始完整目標、固定首消限制與危險珠規則重播，且不增加荊棘接觸傷害，才可替換；同品質、失敗或逾時保留既有解，取消不發布。連續取色連零交換候選也保留 selected-source 獨立相位驗證與 plan 身分；臨時條款不流入執行目標。武裝回復搜尋與多人不進入這個新增品質階段。
- 診斷新增 `searchTrace.attackQuality` 與各 attempt 的原目標評估／是否採用；回合上限停止改為列出樓層、步驟、已用／上限、新鮮原生敵人 HP 與當前未覆蓋效果，並在 `fixedPlanProgress.lastStop` 固定保存停止當刻證據。未知 HP／效果不推成零，不用未填入的敵人 countdown 授權行動，亦不臨時查詢技能或以預測傷害代替實際存活狀態。
- **沒有提高 B5 或其他樓層回合上限，也未新增自動補刀。** 本份 B5 停止快照仍有屬性吸收、Solomon 差一回合；重放 Atori 無法解除屬性吸收，目前又無完整減傷剩餘期／回血與下一擊上限證據。更高四消是搜尋品質改善，不是擊殺保證。同場 consumed 防重播保持有效。
- 已撰寫 B5 三四消保留、上限剪枝、原模式／取消、強化條款與候選比較、零交換連續取色原合約重播、普通成功後品質失敗回退，以及七種回合上限／HP／未知／技能條件診斷案例。**本批未進行產品建置或執行測試套件、未派 CI、未升版或打包**；需下次明確「編譯測試」後的新 dylib 才生效。來源審查與靜態檢查不代表求路品質、原生時序或實機通關驗證。
- 靜態核對通過：8 份 JSON、產生器 AST、16 份來源／案例詞法括號、模板完整差異／文件連結及 Git 空白檢查；26 份來源雜湊記錄於範本 `validation.json`。另以 `g++ -std=c++17 -fsyntax-only -Wall -Wextra -Werror -Iios/src` 檢查 `PHOrbSolver.cpp`、`orb_solver_tests.cpp`、`orb_shape_guidance_tests.cpp` 通過，沒有產生或執行測試程式；Objective-C++ Session 尚未編譯。交叉審查修正了上限診斷案例缺少終結樓層階段的 schema 問題，仍須實際執行回歸驗證。

## 2026-11-17：珊瑚 B5 收尾回數耗盡，傷害與搜尋品質缺口

- 新 log 使用 `coral-fixed-585607-v90`，本場完成 17 次轉珠、29 次技能、input fault 0；B5 `finish` 已完成一盤並確認放手 46／46 步，敵人仍存活，觸發 `maximumPuzzles=1` 上限。這與先前 B2 首消缺色、B7 目標 ID 不符是不同停止原因。B5 上限在 v90、v90-b7 與 v90-r2 相同，不能宣稱匯入最新模板即可修好。
- 最後一盤重播預測首消六色、心四連、7 Combo、3 組四顆，固定條件已達成；但敵人原生剩餘 HP `135342484374／340000000000`，約 39.81%。預測 `nativeScoreKnown=false`，缺少實際傷害／消除回覆，不把 3 組四顆當成傷害不足的唯一已證原因。攻略的「全力 Combo／多組四顆」目前只是求路偏好，沒有最低火力或擊殺保證；用攻略預期回數作硬上限，會在實際未擊殺時反覆停下。
- 本次取色資格為 eligible，原生剩餘 `810／30=27` 秒；未取色原因是 `ordinary-route-satisfied`，不是不足時間。普通候選 496／800 ms 已達標，補搜與 fishing 目前主要作未達標後的備援，沒有為已達最低六色／心四連但四顆組數偏少的攻擊繼續最佳化。上一批 B2 缺色引導與診斷不能解決此火力／回數問題。
- 當時建議補有界攻擊品質搜尋，以及由逐層原生 HP、吸收／無效、技能就緒與防護條件支持的補刀流程。後續已依使用者指示實作上節的品質搜尋與停止診斷；補刀仍缺少本場安全證據，未擴大回合上限。

## 2026-11-17：珊瑚 B2 求路與雙攻略核對，來源修正待編譯測試

- 最新 log 是 `coral-fixed-585607-v90-b7` 新場，本場 8 次轉珠／15 次技能，停在 B2 `finish` 的 Atori 確認後、轉珠前。累計 completed 26 包含先前 18 盤，不是本場進度，亦沒有新的 B7 點選驗證。候選六色＋心四連一般目標 2／2，但首消 mask `62` 缺火，只有後續確定連鎖才消火；固定政策要求 `63`，所以拒絕。原始私人 log 不入庫，最小摘要見 [b2-search-reference.json](../templates/coral-fixed-gamewith-585607/b2-search-reference.json)。
- 保留既有首消六色門檻；修正 `PHOrbSolver.cpp` 固定計畫的既有補搜／回溯引導，按首消顏色缺口處理需要的顏色，避免一般連鎖顏色已齊就不再引導補火。適用於明確全色條款覆蓋固定首消色、非取色／活動／荊棘盤的情況；主搜尋、精確評估與放行條件、一般形狀目標、搜尋次數及時間預算不放寬。這只是來源修正，尚未證明最新盤面可求出合格解。
- 診斷新增獨立 `fixedConstraints`，保留一般 `colorPhases` 語義，分別列出首消缺色、心四連、禁止四顆或單組精確消除限制。一般目標已齊時不再說「僅達成 2／2」；最新樣本應說明「盤面目標已達成 2／2，但固定步驟限制未達成；首批缺少火」。訊息只使用重播後證據，不改執行權限。取色不足來自完整色循環約 6 秒大於原生 128 frames／30 fps 約 4.27 秒；未改計時或為取色增加操作時間。
- 重新讀取 [GameWith](https://xn--0ck4aw2h.gamewith.jp/article/show/585607#Kote) 與 [AppMedia](https://appmedia.jp/pazudora/80564326#party)。兩站皆要求六色及攻擊時心四連，但未明訂首消限定，也未說明確定連鎖計入條件；目前首消限制明確記為工具保守政策，待原生連鎖／效果證據再決定是否調整。B1／B3／B13 時序不同，保留 GameWith 完整冷卻路線；B8／B10 的多盤建議牽涉傷害與後續吸收，不直接增加最大回合。B14 第二回 Solomon 已覆蓋另一攻略提到的 5×4 缺心補救。逐層比對、短引文及快照雜湊見 [guide-comparison.json](../templates/coral-fixed-gamewith-585607/guide-comparison.json)。
- B15 最後 Riku 階段由最多 8 盤收緊為 2 盤，包含該階段的吸收存技；依 AppMedia 增攻後兩回內完成的說明，到上限仍未離層即停止，不作存活／傷害保證。新策略 ID `coral-fixed-585607-v90-r2`，名稱「珊瑚挑戰・固定 Atori・v90 綜合修正」，保留專用技能及 B7 `210524`。JSON 相容 0.5.50，但 B2 求路／診斷修正必須下次建置的新 dylib；匯入資料不能更新引擎。目前 B2 場次 `consumed=true`，不能原地重啟固定 Auto。
- 補寫本次 B2 候選及六個轉轉相位的引導／精確結果不變案例、普通／子集／取色／荊棘邊界、五種固定條件 Session 診斷（含首消全六色缺失）、B15 上限與四版策略並存／保存／匯出案例。**未編譯、執行任何測試套件、派 CI、升版或打包**；既有 0.5.50 交付不變。下次明確「編譯測試」再執行新增與既有回歸、原生／Session、ASan/UBSan、iPhoneOS 及 GUI；B2 實際求路、B7 點選與全程通關仍待真機驗收。
- 靜態檢查完成：7 份 JSON 無重複鍵、產生器 AST、11 份來源／案例詞法括號、文件連結、完整模板對照、資料來源雜湊及 Git 差異空白；模板 70,674 bytes，15 層／49 階段／86 動作（83 技能）不變。交叉審查已修正全六色缺失被誤叫「任意珠色」的診斷，改為逐色列出；最終記錄與 20 份檔案雜湊見範本 `validation.json`。這些均不是編譯或功能測試結果。

## 2026-11-17：0.5.50 珊瑚已到 B7，專用敵人目標範本修正待驗證

- 新真機 log 使用前次 `coral-fixed-585607-v90`，完成 18 次轉珠、確認 30 次技能、input fault 0，已走過 B1～B6。當前 wave 6／B7，停在 `target-clammy` 第一個動作「找不到固定計畫指定的存活目標」，尚未執行 B7 技能或轉珠。第一／六格 Atori `90008477／66706`、第三格 Keisy `90013845／66740`、第五格 Solomon `90013928／66718` 與第二／四格武裝消耗已有裝置證據；這不代表後續通關驗證。
- B7 實際兩隻存活非部位敵人為 `200038` 與 `210524`，各 HP 3600 億。釘選 `Mapaler/PADDashFormation@4b7f486ed3d98c4088e95c3ac64c4a29886db6b9` 原始卡表確認 `10524` 與 `210524` 同為「浮標の鍵の継承者・クラミィ」，攻略亦指定 Clammy；前版誤用普通 ID `10524`。最小化 log 摘要、原始卡片與來源雜湊見 [enemy-reference.json](../templates/coral-fixed-gamewith-585607/enemy-reference.json)，歷史原始表索引與裝置索引分開記錄；完整私人 log 未入庫。
- 範本／產生器改為精確目標 `210524`，新 ID `coral-fixed-585607-v90-b7`、名稱「珊瑚挑戰・固定 Atori・v90 B7 修正」。格式既有 `INT32_MAX` 目標範圍與原生 uint32 讀取已支援此值，無須重建 0.5.50 dylib。原生查鏈後仍核對完整 ID／參數指標；Session 仍要求唯一存活非部位目標及選取回覆，不放寬為模糊 ID、任意敵人或跳過動作。B8／B9 部位目標和其他流程不變。
- 目前這場 `consumed=true`，不可藉由停止重開、匯入或切換策略重播固定計畫；需手動完成。新模板供使用者之後自行開始的新場 B1 使用。新增 ID 可與原版和前次 v90 並存，匯入後須選中新版；不自動替換舊策略。
- 新增實際模板 B7 完整 ID／B8～B9 部位條件、新舊三版並存與 JSON roundtrip／GUI 案例；Session 涵蓋 `210524` 精確選第二隻、`10524`／其他版本／重複／死亡／部位／未知資料拒絕、選取回覆才放技能；native 涵蓋完整 ID 查鏈及參數／身分變更拒絕。**案例尚未編譯或執行**，修正後 B7 點選與 B7～B15 待真機驗收。本輪僅做資料、語法與來源檢查；未執行測試套件、CI、升版或打包，既有 `E:/ipa` 交付不變。
- 靜態核對完成：5 份 JSON 無重複鍵、generator AST、釘選敵人原始記錄、15／49／86 流程、三項目標 `210524／0／0`、文件連結、四份案例詞法括號及差異空白。完整 plan 與交付來源比較，只有已審核的技能／策略綁定與 B7 目標差異；匯入檔 70,671 bytes，低於 128 KiB。兩份獨立來源審查無阻擋問題；逐檔雜湊見範本 `validation.json`。這些不代表產品解析器、案例執行或實機通關已通過。

## 2026-11-17：0.5.50 珊瑚 B1 專用技能 ID 確認，範本修正待驗證

- 新真機 log 已讀到位置 2 本體／武裝 `66724／66752`，原範本預期武裝 `61754`，充能 14、合計 CD14；B1 第一步因此被精確技能核對拒絕，技能／轉珠均為 0、固定計畫未 consumed。隊長 ready、專用武裝技能／CD／覺醒診斷正常。本次停止原因已定位為範本採用普通技能 ID；不把資料修正等同真機施放／通關驗證。
- 以 `Mapaler/PADDashFormation@4b7f486ed3d98c4088e95c3ac64c4a29886db6b9` 的技能表核對 11 對普通／專用技能，遞迴效果、CD、階段與非引用參數相同。專用值為 Atori `66700／66706`、Solomon 根 `66715` 與可執行 `66716／66718`、Diena `66724`、Riku `66729`、Poppy／Keisy `66735／66740`、便當盒 `66752`、蛋包飯 `66755`。原始來源、選定記錄、裝置摘要及原生變身證據保存在範本 [skill-reference.json](../templates/coral-fixed-gamewith-585607/skill-reference.json)；完整私人 log 未入庫。
- 全部 83 個技能動作、隊員宣告及 B13 就緒條件同步修正；15 層／49 階段／86 動作與盤面政策未變。鎖定 log 直接記錄的原生 dungeon `7801`、子關卡 `1`，後者與逐層 wave 分開。新策略 ID `coral-fixed-585607-v90`，名稱「珊瑚挑戰・固定 Atori・專用技能 v90」，可與舊策略並存；舊策略不會自動更新，須匯入並選中新版。
- 這是相容 0.5.50 既有格式的 JSON 修正，未改產品引擎、精確技能 gate、計時或多人範圍，無須為替換技能 ID 重建 dylib。新增原生 66752／32-bit 保真與舊 ID 拒絕、真模板全部技能、B13、關卡限制、新舊策略匯入／保存／匯出及 GUI 案例；**案例尚未執行，修正版尚未由產品解析器或真機驗證**。這輪未編譯、執行套件、派 CI、升版或重打包；0.5.50 既有交付保持不動，下方 CI165 不驗證本批新資料／案例。下次明確「編譯測試」再執行新增回歸。

- 靜態核對完成：4 份範本 JSON 無重複鍵、generator AST、全部技能與釘選來源記錄、83 個技能動作及 B13 條件、15／49／86 流程不變、文件連結、三份新增案例的詞法括號及差異空白；逐檔雜湊見範本 `validation.json`。匯入檔 70,670 bytes，低於既有 128 KiB 上限。這些不是產品解析器執行或實機驗證。

## 2026-11-17：0.5.50-orbs 編譯測試與交付完成

- [CI 165](https://github.com/hugotang/padcheaper/actions/runs/43929572460) 於來源 `a2561ab038b092d0e47c6e72bb286b7d14f807e0` 完整通過：固定版本隊長／武裝技能／CD／覺醒、L 解武裝及 Combo 提供者、完整版本身分、技能拒絕明細與固定計畫進度、既有 macOS 原生／Session 回歸、ASan/UBSan、iPhoneOS arm64／嚴格簽章、瀏覽器及四份 iPhone 首次／重啟 GUI。產品失敗、編譯 warning／error 與 sanitizer error 均為 0；工具提示詳見[驗證收據](../research/verification-0.5.50.json)。
- Windows 8P model、solver/model、private guidance 與 public solver smoke 通過，測試期間來源未變；246 份來源以 LF 正規化 SHA-256 與 CI commit 逐份核對一致。Windows 未使用 sanitizer runtime；ASan/UBSan 結果來自本輪 macOS CI。獨立來源審查與本輪畫面檢視收據分別保留。
- 已建立 `E:/ipa/PADCheaper-0.5.50-orbs` 與同名 ZIP；415 份檔案雜湊及 ZIP CRC／416 項內容獨立核對通過。dylib 12,063,680 bytes，SHA-256 `2ad0d8f24ad6992777da10a88264733fb69ee4f84f456c195b287533295964c7`；ZIP SHA-256 `bde7c068187173fa735b0a00a32acac8f94da463983f48c17fab1522b6d8293e`。
- `device_verified=false`。0.5.49 B1 紀錄缺少實際原生技能 ID，這版改善專用版本讀取與拒絕診斷，不能宣稱原停轉已修好；固定技能來源、B1 實際差異、時序、傷害／回血、15 層通關及多人同步仍待真機確認。
- 本段取代下方本批待編譯狀態。交付保留建置時文件快照，完成結果見包內 `verification.json`；私人 log 與所有舊版交付未改動，CI 維持手動觸發。本次收尾僅更新完成收據與文件，未重建 dylib。

## 2026-11-17：0.5.50-orbs 編譯測試開始

- 使用者引用前一聊天並明確要求「編譯測試」。本輪包含固定隊伍專用版本的隊長／武裝／技能／CD／覺醒讀取、L 解武裝與 Combo 提供者、完整版本身分，以及 B1 技能不符與固定計畫進度診斷。
- 來源升為 0.5.50-orbs，執行 Windows 核心回歸、手動 macOS 完整原生／Session 與 ASan/UBSan、iPhoneOS arm64／嚴格簽章、瀏覽器及四份 iPhone GUI。全部成功才建立新交付與 ZIP；結果完成後追加。本輪不宣稱 B1 停轉或真機通關已修復，仍需新版實際技能 ID。

## 2026-11-17：0.5.49 珊瑚 B1 技能不符調查，待編譯測試

- 新裝置 log 顯示固定計畫在 B1 第一步就緒探查停止，技能／轉珠均為 0。第一步是位置 2 Diena 的武裝技能 `61754`；log 沒有記錄 getter 實際返回的技能 ID，不能據此判定範本 ID 寫錯或宣稱已修好這次停轉。關卡為 `7801`／floor `1`，隊長使用 `90013928` 等專用圖鑑版本；完整私人 log 未加入 repo。
- 修正單人隊長讀取只接受普通圖鑑 ID 的問題。固定版本改查有界原生記錄鏈，核對參數指標、原始角色／變身／來源位置、實際隊長技，雙讀並覆核表格與密鑰；同號不同版本或技能變化會作廢舊決策。單人規劃使用已確認的實際隊長技，未知技能不借用普通角色資料。一般單人舊路徑與多人操作限制保留。
- 修正只讀診斷把所有武裝版本判定不支援的問題。依 `0x100482FF4` 原始指令使用 `assist + variant × 1000000`，由實際記錄讀技能／進化階段／CD／覺醒；L 解武裝及 Combo 加算的提供者共用相同版本查詢，不借用普通武裝覺醒。自動化快照新增本體／武裝完整版本 ID，防止同號換版本後仍接受舊技能意圖。普通圖鑑讀取不因可選的版本容量未知而失效。
- 固定技能不符訊息增加位置、預期／實際技能、本體／武裝技能、階段／快取、充能／CD、完整圖鑑 ID；「複製診斷」補匯出 `fixedPlanProgress`，保留被拒絕的樓層／階段／pending action。精確技能核對仍生效，沒有自動接受未知技能、改動範本 ID 或呼叫技能作為診斷。原生指令與調查限制見[研究紀錄](../research/coral-fixed-variants-20261117.json)。
- 已寫單人 variant 90、錯指標／來源／容量／循環鏈／中途變動、專用技能／CD／覺醒、L／徽章提供者、未知版本拒絕、技能不符明細、停止後 pending 與複製診斷案例；**案例未執行，本批未編譯、派發 CI、升版或打包**。下方 CI 164 僅驗證舊版來源。待下次明確「編譯測試」集中執行完整原生／Session／GUI 及建置；B1 實際技能差異與通關仍需新真機診斷。
- 靜態檢查完成：C model、C++ solver／測試入口的 `-fsyntax-only -Wall -Wextra -Werror`；18 份變更來源的詞法括號／本地 include；研究 JSON／三段原始指令雜湊與差異空白。沒有產生執行檔或執行案例，這些不代表 Objective-C++ 編譯或實機修復已通過。CI 仍只有手動觸發，既有交付檔未改。

## 2026-11-17：0.5.49-orbs 編譯測試與交付完成

- [CI 164](https://github.com/hugotang/padcheaper/actions/runs/43917933225) 於來源 `a5b16c603617dcc216e9aeefcb4765d3d217facf` 完整通過：實際珊瑚 JSON 解析／保存／匯出、固定盤面政策、原生 HP／目標／就緒、Session 回覆／防重播／隊長交換／備選技能、既有回歸、ASan/UBSan、iPhoneOS arm64／簽章、瀏覽器及四份 iPhone 首次／重啟 GUI。最終成功 run 的產品失敗、編譯 warning／error、sanitizer error 均為 0；先前修正與工具提示詳見[收據](../research/verification-0.5.49.json)。
- Windows 8P model、solver/model、private guidance 與 public solver smoke 通過；本機指紋與最終 CI 來源核對結果見收據。首輪新增連鎖案例的盤面擺法已修正，保留原斷言與失敗紀錄。Windows 沒有 sanitizer runtime，ASan/UBSan 結果來自 macOS。
- 已建立 `E:/ipa/PADCheaper-0.5.49-orbs` 與同名 ZIP；417 份雜湊及 ZIP CRC／418 項內容獨立核對通過。dylib 12,063,600 bytes，SHA-256 `78471b1b34ab680882f94b7bf2ce6bf8ac7db85df189d3fc76dc00bec6c414eb`；ZIP SHA-256 `12dc99750debc81915390e1d2df52f14f9d59f6bfac32092d1a4994c338c67ac`。
- 匯入包內 `templates/coral-fixed-gamewith-585607/fixed-plan.json`，選用後在普通單人固定隊伍 B1 尚未操作時手動開始 Auto。已發出行動的同場固定計畫停止後不可重播。`device_verified=false`；固定隊員來源、目標座標、部位破壞回覆、B3 時限、15 層傷害／回血及完整通關仍待實機核對。
- 本段取代下方本批待編譯狀態。交付保留建置當時文件快照，完成結果以 `verification.json` 為準；私人 log 與所有舊版交付未改動。

## 2026-11-17：0.5.49-orbs 編譯測試開始

- CI 163 的實際範本解析、solver 及 ASan/UBSan 通過；新增 native 固定版本成功案例漏填原始本體 ID，嚴格讀取正確拒絕了來源 0。已補上本體 100，保留錯指標／變更來源的拒絕斷言，並補失敗場景明細。這是案例初始化修正，產品來源核對未放寬；將重新手動執行完整 CI。
- 使用者已明確要求「編譯測試」，本輪包含珊瑚固定隊伍 plan、逐層 Session、原生目標／HP／技能就緒及固定盤面政策。依序執行本機回歸、手動 macOS 完整測試／ASan/UBSan、iPhoneOS arm64 建置／簽章、瀏覽器及四份 iPhone GUI。全部通過才建立新的 `E:/ipa/PADCheaper-0.5.49-orbs` 與 ZIP。
- 本機首輪發現新增「一 Combo 連鎖」案例擺法不正確：下方珠子擋住落下位置，沒有預期的第二組。已修正測試盤面並保留首輪失敗紀錄；不以刪除斷言或放寬政策處理。補充實際珊瑚範本的 GUI 設定寫入／匯出／來源綁定案例。結果完成後追加收據；實機通關仍待驗證。

- 修正案例後，Windows 8P model、solver/model、private shape guidance 與 public solve smoke 全部通過；Windows 沒有 sanitizer runtime。已保留 246 份 C／C++／header／inc 來源指紋，待與 CI commit 核對。metadata 7 項測試通過。接續手動 macOS CI，尚未交付。

## 2026-11-17：珊瑚固定隊伍逐層 Auto，待編譯測試

- 使用者要求 GameWith 585607 的固定隊伍 plan，並選擇擴充引擎做完整逐層 Auto。新增[範本與逐層說明](../templates/coral-fixed-gamewith-585607/README.md)及 `padcheaper-fixed-plan` 格式：15 層、B8／B9 一般及部位亂入分支、開場武裝消耗／Atori 隊長交換、原生技能就緒輪替、B12 額外一盤、B13 等 Solomon、B15 HP 50%／25% 與吸收存技。未施放且文章未給精確編號的武裝在 B1 綁定原生來源，未猜填。
- Session 逐一確認技能次數、形態、換位、消耗與目標選取；觀察轉珠結算及下一回合才計盤數。分支進層選一次，部位破壞後不切分支；準備階段提前換層、證據不明或超過有限盤數均停止。已發出原生行動的同場固定計畫，停止後不可重開，避免不確定技能重播。只允許普通單人，不改隊、不入場、不接關、不重打。
- 求路器新增精確 1C、六色無四顆、六色心四連並偏好更多四顆、單 L 與附加 L 政策，傳遞至普通、單次／多次及時序取色與重播。B3 最多 4.5 秒同時限制求路步數、取色等待、輸入啟動及執行；不改原生計時。這些政策不模擬傷害、回血或隨機天降。
- 新增[原生證據](../research/fixed-plan-23.6.1.json)：受保護敵人 HP／最大 HP、存活部位、原生目標窗口與單幀輸入。9 份新增 guard 已與 IDA 原始未修補 bytes 核對。普通敵人需原生圖鑑鏈與記錄指標吻合；點選前完整雙讀，轉珠期間只比較敵人、HP 與選取身分，避免圖像動畫／點選窗口改變造成誤停。固定版本角色仍核對實際記錄及精確技能，未擴張多人操作範圍。
- 已補 schema／實際範本、solver／形狀、Session 技能回覆／防重播／備選施放者／隊長交換／目標確認／首階段武裝條件、native HP／目標租借還原／來源與窗口變動案例。**案例尚未執行；未編譯 dylib、派發 CI、升版或打包**。C model、C++ solver 及兩份測試入口的 syntax-only 通過，不代表 Objective-C／Objective-C++ 或執行結果。產品匯入、完整回歸、ASan/UBSan、iPhoneOS／GUI 及實機 15 層通關待明確「編譯測試」。
- 目前交付仍是 0.5.48，不能匯入新格式；先前 CI 162 不驗證本批來源。原生關卡 ID、固定隊伍來源／技能版本、部位破壞到換層的回覆、目標座標、五秒條件及傷害／回血均待真機確認。私人 `log/` 與既有 `E:/ipa` 交付保持不動。
- 靜態核對另確認：49 階段／86 動作的 JSON 與技能目錄宣告、產生器 AST、33 份變更來源的詞法括號與本地 include、文件連結、建置腳本 `bash -n` 及差異空白。修正摘要字串缺少閉合括號，以及未蓄滿武裝就緒探查被誤分類為技能身分不符。詳細來源雜湊見範本 `validation.json`；產品解析器和所有案例仍未執行。

## 2026-11-15：0.5.48-orbs 編譯測試與交付完成

- [CI 162](https://github.com/hugotang/padcheaper/actions/runs/43677924009) 在來源 `97190229160e69776a9ce34d488c27247e222e61` 一輪完整通過：荊棘取色與逐步撤銷、單人 Auto／多人排除、徽章加算證據、設定／策略／磁碟保存及既有原生與 Session 回歸、ASan/UBSan、iPhoneOS arm64／嚴格簽章、瀏覽器及四份 iPhone 首次／重啟 GUI。產品測試失敗 0；編譯 warning／error 0。工具層提示另列於[收據](../research/verification-0.5.48.json)。
- Windows 8P model、solver/model、private guidance 與 public solver smoke 通過；235 份 C／C++／header／inc 來源與 CI commit 經 CRLF／LF 正規化後一致，保留實際檔案雜湊。Windows 沒有 sanitizer runtime；metadata 7 項測試通過。
- 原荊棘盤 12 組獨立逐珠／傷害／六相位消除重播全部一致，8 組求解成功、4 組預設心四連搜尋未達目標。未知歷史 HP 找到 29 步、8 Combo、零接觸普通路，取色診斷找到 20 步、一次取色、零接觸路；假設最大 HP 1000、當前 HP 1000 或 81 且心三連政策時，普通搜尋找到 17 步、8 Combo、傷害 80。假設 HP、離線取色診斷與真實 Session retry 分開標示，不宣稱歷史 HP、手機速度或實際回血已驗證。
- 已建立新交付 `E:/ipa/PADCheaper-0.5.48-orbs` 及同名 ZIP；410 份檔案雜湊、ZIP CRC／411 項及逐份內容獨立核對通過。dylib 11,992,752 bytes，SHA-256 `a145c01732c2431d2e9f568859dd5aef7279a2a3c0e0768973090d0cbfd66104`；ZIP SHA-256 `3ddc6914409d3269f7a6733c4d57fd24f3608727bc60d600489ba11241733233`。
- `device_verified=false`。荊棘開關與「心三連即可」依隊伍手動選擇，仍要求途中 HP 不致死；真機時序、傷害／回血與多人同步待驗證。消 T 徽章歷史加算讀為 0 的根因仍待新版 log。本段取代下方本批「待編譯」的狀態；包內來源說明保留建置快照，完成結果在 `verification.json`，舊交付與私人 log 不改。

## 2026-11-15：0.5.48-orbs 編譯測試開始

- 使用者明確要求「編譯測試」，本輪包含單人荊棘取色、逐步 HP 預算與消 T 徽章加算診斷。Windows 8P model、solver/model、private guidance 及 public solver smoke 全部通過（Windows 無 sanitizer runtime）；接續手動派發 macOS 完整原生／Session、ASan/UBSan、iPhoneOS arm64／簽章、瀏覽器與四份 iPhone GUI。結果待完成後追加。
- 全部通過後才建立新的 `E:/ipa/PADCheaper-0.5.48-orbs` 與 ZIP。真機取色／實際回血、原盤成功率與徽章漏算根因仍需新裝置資料；本批不宣稱已修復歷史徽章停轉。私人 log 不納入提交，既有交付不改。

## 2026-11-15：單人荊棘取色選項，待編譯測試

- 使用者要求荊棘珠多、隊伍可充分回血時也能選擇 fishing。新增可保存的 `allowThornFishing`／「荊棘盤允許取色」，預設 false，只接受 JSON Boolean；目前設定、策略切換、自動選隊、整包匯入匯出與保存失敗保全均接入。只在普通單人生效，包含既有單次與 Auto；3P／ThreeSolo 的荊棘取色及 4／8P fishing 未開放。
- 荊棘盤改由共用最多六次的連續取色搜尋處理，涵蓋只需取一次的方案。搜尋隨珠交換荊棘百分比，逐次累計目標珠接觸傷害；相同顏色但不同荊棘分布／傷害保留不同路徑身分。顏色評估快取不保存接觸相關回復門檻。沿用荊棘 Combo 偏好、所有終盤相位的心四連／已選「心三連即可」、毒與必要目標；不估算回血、不預支回復，未知 HP 僅可選零傷害接觸路線。
- 補齊連續取色路線的傷害／接觸次數及 C 重播契約；求路結果同時重播色、荊棘附帶資料及傷害。執行前核對全路徑，等待／移動／放手前按已確認位置與最新 HP／上限／待結算傷害重算剩餘成本，避免把已受傷接觸再加一次；逐步原生輸入仍有當步 HP 門檻。匯出執行紀錄增加當時 HP 與剩餘傷害證據。
- 只讀核對 JP 23.6.1 原生交換、同格輸入返回及基本色轉色分支：等待不新增荊棘交換；基本色轉色保留荊棘旗標與百分比。沿用現有 float32 百分比／有效 HP 的保守傷害上限，不計荊棘抗性。詳見[設計與證據](orb-thorn-fishing-2026-11-15.md)。
- 已寫獨立逐珠重播、移入轉轉後重複碰刺、致死／待結算／未知預算、三心／四心／不可消／相位、等待與中途撤銷、單人 Auto、多人禁止、保存及 UI 案例。**案例尚未執行，未編譯產品、派發 CI、升版或打包**；當前 C model、C++ solver／測試入口 syntax-only 通過。Objective-C++、完整回歸、ASan/UBSan、原盤成功率／手機耗時、實際回血及取色時序待下次明確「編譯測試」。既有消 T 徽章漏算根因仍待新版真機明細，本批沒有宣稱已修好。

- 最終靜態核對：32 份變更來源／案例的詞法括號、180 個本地文件連結及差異空白通過；不代替 Objective-C++ 編譯或測試執行。

## 2026-11-15：消 T 徽章加算診斷，停轉根因待實機明細

- 使用者確認 0.5.47 停轉隊伍的徽章是消 T +2。log 已計入隊長 2＋4，徽章卻為 0，因此要求首消 9，拒絕完成光 T／心四連的 7 Combo 路徑。若徽章當回合有效，7＋6＋2＝15 應通過；舊 log 沒有徽章原生條件／加算值，尚不能定位或宣稱修好漏算根因。
- 核對 23.6.1 原生徽章套用、觸發及結算，三份描述位址及 18 個 Combo guards 正確；現有模型已支援 conjunction T bit16 與 repeated T awakening126。新增保留零值徽章描述及逐效果 `bonusEvidence`，區分未套入加算、空條件及未證明觸發；不硬加 2、不改徽章或多人範圍。
- 修正取色診斷把「未找到最少次數」的 sentinel 7 匯出為 null；本次 8192 狀態截斷不再容易被讀成必須取七次。搜尋／取色上限不變。
- 已補 native、planning、原盤路徑、Session 7＋8 與空值診斷案例；**案例尚未執行，本批未編譯、派發 CI、升版或打包**。C model／solver 測試入口的語法檢查及差異審查通過；Objective-C++、完整回歸與新真機 log 待明確「編譯測試」。[調查與後續](orb-combo-badge-2026-11-15.md)、[原生證據](../research/orb-combo-badge-20261115.json)。
- 靜態補核對：11 份變更 C／Objective-C 來源詞法括號、文件相對連結、研究 JSON、原生輸入 21,574,784 bytes／SHA-256 與差異空白通過。這些不代替 Objective-C++ 編譯或案例執行。

## 2026-11-13：0.5.47-orbs 編譯測試與交付完成

- [CI 161](https://github.com/hugotang/padcheaper/actions/runs/43249947290) 在來源 `263887d8cb804e6ee29ff50cc22f2e072ecec0b6` 全部通過：原生武裝滿蓄替代、Session 本體／武裝完成分離與後續回合、荊棘三心與傷害限制、策略保存／失敗保全及既有完整回歸、ASan/UBSan、iPhoneOS arm64／嚴格簽章、瀏覽器及四份 iPhone 首次／重啟 GUI。一輪通過，產品測試失敗 0，編譯 warning／error 0；上傳工具另有 6 則 Node 廢棄 API 提示，未影響結果。
- Windows 8P model、solver/model、private guidance 與 public solver smoke 通過，279 份相關來源逐份與 CI 提交核對一致；Windows 沒有 sanitizer runtime。版本 metadata 7 項測試通過。檢視瀏覽器窄螢幕、兩張原生轉珠頁及規則編輯器；轉珠頁截圖是頂部視窗，新荊棘開關以功能探針驗證，未宣稱截圖目視驗證該開關。詳見[完整收據](../research/verification-0.5.47.json)。
- 新交付為 `E:/ipa/PADCheaper-0.5.47-orbs` 及同名 ZIP。394 份檔案雜湊、ZIP CRC／395 項及逐份內容獨立核對通過。dylib 11,975,344 bytes，SHA-256 `088cd0ef0b6cbed75b909c2c32aaa2ef8c2fa8c8af296673659c59ebcbbd93bb`；ZIP SHA-256 `f39102e2d441a118ae01c0ba3b8f1d8fc096fb0016d318f4b138a44e2f612949`。
- `device_verified=false`：實際武裝效果、回復量、原荊棘盤可解性及多人同步仍待真機驗收。舊裝置策略須重匯入雨龍範本或手動選「本體優先，滿蓄改用武裝」；荊棘「心三連即可」預設關閉，需為回復足夠的隊伍開啟。包內來源文件是建置快照，完成結果見 `verification.json`；本次只補收據，不重建或改寫交付。

## 2026-11-12：0.5.47-orbs 編譯測試開始紀錄

- 使用者明確要求「編譯測試」，本輪包含武裝滿蓄替代施放、荊棘心三連政策及診斷修正。Windows 8P model、solver/model、private guidance 與 public solver smoke 已通過；Windows 未使用 sanitizer runtime。準備手動派發 macOS 完整回歸／ASan/UBSan、iPhoneOS arm64／簽章、瀏覽器及四份 iPhone GUI。
- 全部通過後才交付新版本 `E:/ipa/PADCheaper-0.5.47-orbs` 與 ZIP。CI 維持手動，私人 log 及既有版本不改；真機武裝效果、回復量與多人同步不由離線測試代替。

## 2026-11-12：荊棘盤心三連政策與求路傷害紀錄，待編譯測試

- 使用者提供 0.5.46 單次轉珠 log，並明確選擇新增可保存的「心三連即可」。本次是關卡 7820、floor 10、雙隊長 13922、五色＋三心目標、四顆 4% 荊棘及一格轉轉。普通求路及重試各只達成一項目標；舊荊棘接觸政策另要求首消心四連，取色搜尋則因荊棘珠不適用。log 沒有實際回復量及當次完整 HP 預算，不能宣稱已證實回復足夠、這是唯一失敗原因或新政策一定能解出該盤。
- 新增 `allowThornsWithHeartMatch`，預設 false；開啟只把荊棘回復條件放寬成每個轉轉相位都有首消有效心珠組。消除計數遵守不可消、最短橫直連線及最少連通顆數；連鎖後才消到的心珠不算。求路候選、重播及放手前核對共用條件，快取與相位合併同步保存 `heartMatches`。精確心四連目標與毒／猛毒心四連條件維持獨立。
- 畫面開關、目前設定、所選策略原子儲存、普通策略／整包匯入匯出及自動選隊策略均接入新欄位。只接受 JSON Boolean；舊設定維持心四政策。目前 HP 仍須嚴格大於待結算傷害加整條路徑的傷害上限，原生每次交換的 HP 檢查不變；不預支回血，不放寬多人荊棘或取色範圍。
- 修正手動求路診斷缺口：`searchTrace.thorns` 與執行紀錄保存當次 HP／上限／待結算傷害／最多額外傷害及回復政策。未知值用 null，不能用離場後的 HP 0 回推失敗時狀態；不以 Auto 的 HP 讀取代替單次轉珠傷害預算。貼上內容中的舊雨龍技能／取色紀錄不屬於這次隊伍，不混作本盤證據。
- 已補 solver、Session、策略保存／匯入匯出、真實儲存失敗及介面案例，涵蓋三心／五心／L、僅連鎖回心、轉轉最差相位、不可消／最少消珠、致死與待結算傷害、獨立消毒／心四目標、設定切換、單次執行紀錄及多人拒絕。**案例尚未執行；本批尚未編譯、派發 CI、升版或打包**。後續明確要求「編譯測試」才執行完整測試；真機回復量及本盤可解性仍未驗證。私人 log 及既有交付不改。
- 靜態檢查：solver、model、solver 案例與 private guidance 案例的四份入口通過 `-fsyntax-only -Wall -Wextra -Werror`，沒有產生或執行二進位檔。5 份變更 JSON 格式／重複鍵、generator AST／target scope、31 份變更來源括號與本地 include、差異空白檢查通過。這些不是 Objective-C++ 編譯、回歸案例執行或真機驗證；先前 0.5.46 CI 不代表本批通過。

## 2026-11-12：敵方加速後武裝滿蓄，待編譯測試

- 0.5.46 新 log 第 9 回合位置 6 白哉充能 20，原生判定不同進化鏈武裝滿蓄，固定本體規則因此略過；最後 Auto 停止由手動操作觸發。這次沒有蓄技副本讀取失敗證據，其他冷卻拒絕符合當次數值。詳見[調查與限制](orb-assist-overcharge-2026-11-12.md)。
- 新增循環來源 `body_or_assist`（本體優先，滿蓄改用武裝），保留嚴格來源及本體 ID 約束、原生 can-use／來源與最後核對；同鏈可選本體時仍用本體，原生未允許不能強放。滿蓄武裝回傳獨立結果，不冒充本體／同組必要技能、不更新本體間隔與一次紀錄；每位置本回合仍只用一次，同組其他位置可接續。必要效果與盤面重查後才轉珠。
- 原生滿蓄拒絕補足兩種技能 ID／CD，替代施放保存實際武裝原因。雨龍兩份整包循環及兩份手動開場後策略更新；後者補齊本體 ID，避免舊自動來源把無關武裝算成必要救援。開場六步保持精確來源，8P 固定來源不接受替代。既有裝置策略須在新版建置後重匯入或手動選新來源。
- 新增原生、規則、模板與 Session 回歸案例，仍待執行。**本批尚未編譯、執行測試、派發 CI 或打包**，未升版；既有 0.5.46 交付及私人 log 不變。來源／格式檢查不能取代本批 macOS／iPhoneOS、介面及真機驗收。
- 靜態檢查完成：4 份 JSON 格式／重複鍵、15 份來源括號結構與本地 include、generator Python AST／target scope 一致、建置腳本 `bash -n`、27 個文件連結與差異空白。逐份核對整包只改循環來源，手動開場後策略只改來源與本體 ID；原生位址、offset、指紋及多人範圍未變。這些未執行產品或回歸測試。

## 2026-11-12：0.5.46-orbs 編譯測試與交付完成

- [CI 160](https://github.com/hugotang/padcheaper/actions/runs/43170341092) 在來源 `2e7c4c3608fcb7d204010c243a5018f678fa3d1c` 完整通過 macOS 原生／Session 等全部回歸、ASan/UBSan、iPhoneOS arm64／嚴格簽章、瀏覽器與四份 iPhone 首次／重啟 GUI。一輪通過，沒有產品測試失敗或編譯 warning／error。原生蓄技副本案例及 phase 8→補 L→恢復後下一回合案例均已執行通過。
- Windows 同一來源的 8P 模型、solver/model、private guidance 與 public solver smoke 通過；Windows smoke 不含 sanitizer runtime。303 份相關來源逐份與提交核對一致。已檢視本輪瀏覽器窄螢幕及兩張原生介面圖，詳見[完整收據](../research/verification-0.5.46.json)。
- 新交付為 `E:/ipa/PADCheaper-0.5.46-orbs` 及同名 ZIP。394 份檔案雜湊、ZIP CRC／395 項及逐份內容獨立核對通過。dylib 11,957,856 bytes，SHA-256 `31172ac4ea352c751daabd763ef284d129e239ca171dda5f640f9c7384590e90`；ZIP SHA-256 `ab7ffb33fb9d52f7bfbd58c61840de2916c859e18ff28e55ccd99571e95938c4`。
- `device_verified=false`：原 log 未保存失敗蓄技原值，不能宣稱精確重播裝置事故；真機武裝失效、恢復後繼續 Auto 與多人同步仍待驗收。包內來源文件保留建置快照，完成狀態見 `verification.json` 及 `verification/ci-run.json`；本次收尾只補文件，不重建或改寫交付。下列「待測」段落為來源準備時的歷史紀錄。

## 2026-11-12：0.5.46-orbs 編譯測試開始紀錄

- 使用者明確要求「編譯測試」，以 `1e498fe` 的武裝失效修正準備 0.5.46-orbs。開始 Windows 共用核心、macOS 完整原生／Session 回歸及 ASan/UBSan、iPhoneOS arm64／簽章、瀏覽器和四份 iPhone GUI；結果待完成後追加。
- 成功後才建立新的 `E:/ipa/PADCheaper-0.5.46-orbs` 與 ZIP。既有交付及私人 log 不改，CI 仍僅手動派發；真機結果不以替身引擎回歸代替。

## 2026-11-12：武裝失效後 Auto 讀取誤停，來源準備紀錄

- 使用者提供 `assist_invalid` log 要求修正。log 的停止點是 phase 8 的技能／敵人資料校驗，盤面仍有效，輸入故障 0；未記錄失敗欄位及蓄技原值，不能宣稱已精確重播當次事故。
- JP 23.6.1 / 107553 原生核對發現：武裝失效會把受保護蓄技壓到本體 CD，卻沒有同步較高的舊副本；武裝恢復及後續加蓄技也可能保留差額。單人 Auto reader 改為接受原本相等，或 `protectedCharge < decodedCopy <= 9999`，只以受保護蓄技判斷技能。保留 protected 三份解碼值一致、原生 can-use、技能來源及操作前後核對，不修改原生蓄技／副本；8P 及換隊讀取仍要求完全相等。
- 讀取失敗現在指出資料類別與隊員位置，副本不一致時記錄目前蓄技／副本；刷新失敗不殘留有效標記。新增原生 clamp、恢復後技能、補 L 雙讀、損壞／途中變動、8P 隔離及 Session 等待→補 L→下一回合案例。詳見[調查](orb-assist-charge-2026-11-12.md)及[原生證據](../research/orb-assist-charge-20261112.json)。
- 來源審查、六份來源括號平衡、include／文件連結、研究 JSON、原始二進位 SHA-256、打包腳本 `bash -n` 及差異空白檢查完成。這些不是 Objective-C++ 編譯或行為驗證。**尚未編譯或執行新案例**；macOS native／Session、完整回歸、iPhoneOS 及真機失效／恢復循環待明確「編譯測試」。本批不升版、不派發 CI、不打包；工作流程仍手動，0.5.45 交付與私人 log 不改。

## 2026-11-12：0.5.45-orbs 編譯測試與交付完成

- [CI 159](https://github.com/hugotang/padcheaper/actions/runs/43010616337) 在來源 `c656b969430a490c79d21f527706467952e35c02` 完整通過 macOS 回歸（含九宮格補搜、快取及 Session）、ASan/UBSan、iPhoneOS arm64／嚴格簽章、瀏覽器與四份 iPhone GUI；2026-11-11 完成，一輪通過。Windows 本批及完整基準 5d4448f 皆通過，保留不同來源各自的 model/header 版型。
- 2026-11-12 打包到 `E:/ipa/PADCheaper-0.5.45-orbs` 及同名 ZIP。389 份檔案雜湊、ZIP CRC／390 項獨立核對通過；dylib SHA-256 `a438d3cbddbb2c8bd221260bb21798f222facf5a1269c0361b7717ca1ba57479`，ZIP SHA-256 `e0293b4213629d86096cc26fd3950b200d9b7fab05560d4c8c4a7768b09fcb2a`。
- 九宮格獨立 800 ms 樣本共補回 41 盤、原成功的 185 條路徑完全相同；不是所有盤面可解或真機速度保證。交付附同來源 Windows／CI 日誌及逐盤證據；`device_verified=false`，真機時序與多人同步待驗證。既有 0.5.44 交付不變。

## 2026-11-11：0.5.45：solver 排序、連續取色快取與九宮格補搜，來源與測試準備

- 接續使用者「全都要，除了 T 之外的其他形狀呢？」：普通求路在安全、必要目標、Combo、荊棘／毒政策同等時，先選步數少的路線，再比較清珠數。Beam 引導保留原排序；8P activity 仍按既有分數及 stepCost。提早停止同步改為所有排在步數前的條件已達上限時停止，完整處理同層候選。這不是最短路徑保證。
- 連續取色共用既有 4096 格評分快取；完整比較色盤防止 hash 碰撞誤用，每個 inventory plan 重置有效世代，取色完成與否只標記候選副本，不污染快取。取色交換、供珠、原生時序及最後完整重播驗收沿用原規則。Session 轉接與診斷補上 evaluationCalls／evaluationCacheHits，包含沒有留下路徑的嘗試；失敗或非法輸入不宣称有完整計數。
- Windows 隔離快取開關比較：Himmel 雙轉轉盤兩入口各五次，路徑、交換、候選数與結果完全相同；完整評估分別減少 40.4%／38.9%，耗時中位數 306→188 ms／289→178 ms（此桌機約快 39%，不是 iPhone 效能結論）。
- 形狀比較涵蓋 T、L、十字、九宮格、橫排、直列、四連、多組及混合目標；補測 exact 五顆。保留 Claude 已完成的每情境 96 盤資料，並更正「不設時限」為「最大允許時間額度，記錄未逾時」。一般 L 平均 38.4→29.6 步、十字 39.2→34.4、九宮格 42.6→40.5；各情境結果與限制見 [審查報告](solver-policy-cache-2026-11-11.md) 與 [測量資料](../research/solver-policy-cache-20261111.json)。這是九宮格補搜前的比較；珠量足夠不保證盤面可解，彙總成功數相同也不代表逐盤都未退步。
- 本批 Windows `BASELINE=HEAD bash ios/tools/windows-tests.sh` 通過當前來源及舊版回歸；新增早停案例後再跑 private guidance 套件通過。新增測試覆蓋排序、安全優先、快取碰撞與方案隔離、取色完成標記、錄製盤計數。Windows baseline 工具改為各自取完整來源／測試／model，避免舊 cpp 混新 inc 或 C struct 版型；摘要不同不再誤報為測試失敗，也不稱摘要相同為完整路徑相同。
- 使用者要求九宮格也最佳化後再測試：保留原 beam／recovery／回溯，只在仍未解出時以剩餘期限追加最多兩輪九宮格供珠／填格引導；精確九顆、目標與安全驗收不變。只用於無轉轉／荊棘、非 activity 的普通單組九宮格條件。
- 獨立 800 ms／48 步／beam 512 樣本每情境 96 盤：6×5 九宮格 88→94、九宮格＋心四連 53→71、7×6 九宮格 44→61。41 盤新解，原成功 185 條路徑逐條相同；正式来源 226 條成功路徑通過獨立 oracle，三版均未逾時。耗時增加但未加預算，桌機資料不等於真機表現，詳見 [九宮格證據](../research/solver-square-recovery-20261111.json)。
- 使用者已明確授權「編譯測試」，來源升為 0.5.45-orbs。Windows 核心回歸已通過；當時安排 Objective-C++ Session、macOS ASan/UBSan、iPhoneOS arm64、簽章、瀏覽器及四份 iPhone GUI；最終通過及交付見上方 2026-11-12 收據。現有 0.5.44 交付不覆寫，真機驗證待完成。

## 2026-11-08：0.5.44-orbs 編譯測試與交付完成

- [CI 158](https://github.com/hugotang/padcheaper/actions/runs/42490096263) 在來源 `6cafc28b58814b0e7f2f2a6262d00721664a4205` 完整通過 macOS 全部回歸（含錄製雙轉轉盤及重試條件案例）、iPhoneOS arm64 建置／嚴格簽章、瀏覽器編輯器及四份 iPhone GUI。Windows `windows-tests.sh` 在同一來源通過。
- 已交付 `E:/ipa/PADCheaper-0.5.44-orbs` 及同名 ZIP，含 CI 157 失敗 log。381 份校驗清單、ZIP CRC／382 項重新核對通過。dylib SHA-256 `d260cf1d7d110366a4cc64403b77274b2e4b11791d6da6b14cd4e796d4b1571a`；ZIP SHA-256 `ca8b30f18f93eb8e46719a56d4c5d3ee3002cf6f4e8506620e433e5ff1e25c40`。`device_verified=false`；真機上的重試等待時間與成功率仍待確認。

## 2026-11-08：0.5.44-orbs 編譯測試過程

- 使用者決定保留 Himmel 規則 4（辛美爾就緒即用），模板不改，並要求編譯測試單人連續取色重試。升版 0.5.44-orbs 後派發手動 CI；結果完成後補記。
- 第一輪 [CI 157](https://github.com/hugotang/padcheaper/actions/runs/42487331729)（來源 `1967e4542e309abdb87325e764c2466ce24dd6a7`）在 solver 測試失敗 1 條，未建置 dylib：新加的錄製盤回歸以每入口 1000 ms、含位置改善方案的設定執行，在 macOS runner 上有一個入口沒有解出。Windows 量測顯示第一個基本方案需搜到第 27–29 層、約 230 ms。含位置改善時每入口需約 800–1000 ms，不含時 500–600 ms 即可。保留 1/3 給位置改善方案，加上同配置多方案的時間分配，使第一方案在 1000 ms 下只分到約 330 ms，較慢的機器不夠用；真機約比 Windows 慢 1.5 倍。修正：重試這一輪不再搜尋第一輪已試過的位置改善方案，第一方案改為約 440 ms。回歸改以最大預算、無位置改善方案斷言此盤可解，不再斷言與機器速度相關的門檻。

## 2026-11-08：Himmel log 2——單人連續取色逾時重試，待編譯測試

- 0.5.43 真機 log（dungeon 7803）：非必要的迦梨輪替運作正常，規則 7 施放，同組另兩體略過，連續模式跑了 5 回合。停止原因是必要規則 1：敵人出現傷害吸收，但辛美爾 3 回合前已由一般循環（規則 4）施放，3 回合無效貫通剛結束，CD10 只充到 6。這正是模板 README 列明的對策空窗，屬設計行為，本批未改模板；是否保留規則 4 由使用者決定。
- 同一份 log 第 3 波有一次求路失敗：雙轉轉（第 13、16 格，色表只有水／暗／心）、固定心珠 2 顆，目標是五色＋心三連。普通搜尋因珠量不足跳過，連續取色兩個入口各分到約 400 ms。每個入口的 5 個基本方案加 4 個位置改善方案平分時間，第一方案只有約 125 ms，9 個方案全部用完分配時間而失敗。Windows 離線重播同一盤：每入口 400 ms 時重現失敗；1000 ms 時，兩個入口都在約 250 ms 內以一次取心完成，並通過重播與時間預留檢查。
- 修正：新增 `PHOrbShouldRetryMultiFishing`，Session 的連續取色加入單人限定的一次重試。條件是沒有解出、任一入口受時間限制（方案時間用完、因時間略過方案、搜尋或規劃達到期限），且未取消、預算低於 2000 ms；符合時以既有的單人重試預算 2000 ms 重新嘗試全部入口一次。單人移動計時從拿起珠子才開始，這與普通／單次取色的既有單人重試政策一致。多人（含 3 人手動取色）維持共用期限，不重試。重試的嘗試標記 `soloRetry`，coverage 新增 `soloRetry` 與 `finalPassBudgetMS`；失敗訊息改為計算不重複的入口數，並註明已延長重試。最壞情況下出手前多等約 2 秒。
- 測試：`orb_multi_fishing_tests.inc` 新增此盤的離線回歸（兩個入口各給 1000 ms 必須解出並通過重播），以及重試條件的六種組合。**Windows `windows-tests.sh` 已通過**，含此新案例。Session 的重試迴圈與訊息屬 Objective-C++，尚未編譯或執行，待明確「編譯測試」。

## 2026-11-08：0.5.43-orbs 編譯測試與交付完成

- [CI 156](https://github.com/hugotang/padcheaper/actions/runs/42472664547) 在來源 `c79f6789de95ae020f58645ac3b52de393eab205` 完整通過：macOS 全部回歸（`Orb profiles tests` 與 Session 測試，含改寫的 Himmel 迦梨案例）、iPhoneOS arm64 建置／嚴格簽章、瀏覽器編輯器及四份 iPhone GUI，一輪通過。Windows `windows-tests.sh` 在同一來源通過。
- 已交付 `E:/ipa/PADCheaper-0.5.43-orbs` 及同名 ZIP；379 份校驗清單、ZIP CRC／380 項重新核對通過，交付內模板第 7–9 條為 `required: false`。dylib SHA-256 `5278783e83c54786287da6c4547496b63d92406d4ae4cc5828be57b123cd2e6f`；ZIP SHA-256 `8b56175ceaa4b0bf493f97042f3db3b8d39b61a3efe6a076cff2724dd9e2f8c8`。`device_verified=false`；已匯入的舊策略需重新匯入或手動改規則 7–9。

## 2026-11-08：0.5.43-orbs 編譯測試過程

- 使用者要求 commit、push 並編譯測試 Himmel 模板變更（`8118c58`）。升版 0.5.43-orbs 後派發手動 CI；結果完成後補記。

## 2026-11-08：Himmel 真機 log——迦梨輪替改為非必要，待編譯測試

- 0.5.42 真機 log（單人 dungeon 7803，Himmel 整包策略）：連續模式在第 1 回合因「必要規則 7 未完成」停止。第 5／4／6 格迦梨充能為 2／1／0（CD3），三體都未就緒。分組最後一次由 Auto 施放是 17 個已觀察回合之前，期間手動「轉一次」，可能還有手動施放或技能延遲，所以輪替已經錯開。停止後玩家按「轉一次」，六色照樣達成，可見這次停止並非必要。
- 只修改模板，不改程式：`team-plan.json` 和 `post-opening.json` 的三條迦梨規則改為 `required: false`，順序 5→4→6、`startAfter: 1`、accepted every 1 都不變。現在三體都沒就緒就略過，照常以六色目標求路；盤面消不出六色或心珠不可消時，求路失敗仍會停止。覺醒無效期間不會再因迦梨未就緒而停止。辛美爾三條敵方對策維持必要。README、`strategy.reference.json` 已同步更新，`validation.json` 的五個檔案雜湊已重算。**已匯入的策略不會自動變更**，需重新匯入，或在策略編輯器把規則 7–9 改為非必要。
- 測試：方案測試改為斷言迦梨規則非必要；Session 測試「三體都不可用」由「停止」改為「略過迦梨後第二盤照常轉珠」。兩者都**尚未執行**（Objective-C，Windows 無法跑）。
- 求路：同一份 log 的三盤（兩盤一般、一盤單轉轉）以 Windows 離線重播，Thorough 的評估數、步數與真機完全相同，三盤都達成六色。轉轉盤 Thorough 為 42 步、清 26 顆、7 Combo；Balanced 為 29 步、清 22 顆、7 Combo。排序依序比較 Combo、清珠數、步數，所以選了較長的路線，屬於設計行為，不是 bug。真機執行 3.0 秒，在 4 秒上限內，本批不改求路器。Fast 有兩盤未達標；這套策略使用 Thorough。

## 2026-11-08：0.5.42-orbs 編譯測試與交付完成

- [CI 155](https://github.com/hugotang/padcheaper/actions/runs/42460893938) 在來源 `38342e45966f49d684d393798e6b868ac80c457f` 完整通過 macOS 全部回歸（`Codec tests: 0 failures`、Session 測試、sanitizer 版 `PHOrbSolve` 0 失敗）、iPhoneOS arm64 建置／嚴格簽章、瀏覽器編輯器測試及四份 iPhone GUI。11/07 三批與 11/08 六項一併驗證；本批先前標為「尚未執行」的案例以此為準。
- Windows `windows-tests.sh` 在同一來源通過；資料／JS／發版中繼資料測試於 `fde4cae` 通過；Android arm64-v8a／x86_64 共用核心於 `58bb11d` 編譯通過，之後未改共用求路來源。
- 已交付 `E:/ipa/PADCheaper-0.5.42-orbs` 及同名 ZIP；379 份校驗清單、ZIP CRC／380 項重新核對通過，含 CI 154 失敗 log。dylib 11,957,440 bytes，SHA-256 `b700485fdcde5d573d1da998b5e27d714cb3e0859fce1ef0737fcb1c866d70bf`；ZIP SHA-256 `f3ff0f148ee858c7a2764ced6e0f424a4eb66a6a59ca7049e240c951a9ba9dcb`。
- `device_verified=false`。待真機確認：關閉 Skin／BGM 後實際送出的內容與隊伍 BGM ID 對應、8 人倒數期間是否持續讀到 `countdownReady=0`、多人同步。既有版本未更動，CI 保持手動。

## 2026-11-08：0.5.42-orbs 編譯測試過程

- 使用者要求 commit 並編譯測試，涵蓋 11/07 三批與下列 11/08 六項。來源提交 `fde4cae` 的本機資料／JS／發版中繼資料測試、`windows-tests.sh` 及 Edge 瀏覽器編輯器測試（含新增載入鎖定案例）通過。升版 0.5.42-orbs 後派發手動 CI；結果完成後補記。
- 第一輪 [CI 154](https://github.com/hugotang/padcheaper/actions/runs/42459189569)（來源 `58bb11dc590d889ea98babe0a1e80197a1bbc171`）在 Session 測試失敗，未建置 dylib。sanitizer 版 `PHOrbSolve` 0 失敗，前面的套件通過。失敗的 4 條斷言全在 `AutoLifecycleSessionTests`：`manual=false` 三條、`manual=true` 一條。該固定資料一開始就已過倒數，下一場也只增加 `clockStart`，沒有經過倒數，依 11/08 新語意不應自動開始。改為讓固定資料經過原生倒數，原斷言內容未放寬；產品來源未改。修正仍待新一輪 CI。

## 2026-11-08：唯讀審查六項修正（帳號安全、資料保全、8P 自動開始），待編譯測試

- 使用者同意依建議順序修正 11/08 唯讀審查的六項問題，並把 8P 倒數自動開始改為邊緣觸發。本批只修改來源與測試案例；未升版、未派發 CI、未打包，0.5.41 交付不變。
- **Skin／BGM 未擁有 ID 外洩**：此前關閉功能後，回蓋寫進隊伍記憶體的未擁有 ID 會在 `save_decks` 直通時原樣送出。新增 `PHRewriteDeckBodyGuarded`：本程序中曾啟用、目前未涵蓋的 Skin／BGM 欄位，只要非零且不屬原生擁有就改回 0。原生擁有＝擁有位圖扣除本 dylib 尚未還原的位元；位圖讀不到時一律視為未擁有。打包 BGM 兩半任一未擁有即整欄改 0。功能未啟用、請求不符設定、本地快照寫入失敗等直通路徑，以及正常改寫路徑都會套用。從未啟用過的功能維持逐位元組直通；未知欄位、徽章及本地選擇快照不變。BGM 隊伍欄位沿用擁有位圖的 ID≥10000 對應，**尚待真機確認**。
- **編輯器載入失敗後清空隊伍庫**：隊伍庫無法以內建圖鑑解析（例如超出 #14257 的新卡）時，編輯器改為鎖定儲存、新增／複製／刪除、切換隊伍與套隊，並持續顯示原因；「完成」只關閉、不儲存。原生端儲存若會移除任何既有隊伍 ID，會先把整份舊隊伍庫寫到 `formations.previous.json`，備份失敗就不儲存。策略匯入（`PHConfiguration.m`）仍無圖鑑檢查，因為原生端沒有圖鑑資料，改由編輯器端擋住寫入。
- **config.json 驗證失敗被預設值覆蓋**：檔案存在但未通過驗證時，第一次寫入前會先把原始位元組另存為 `config.invalid-<epoch>.json`（相同內容只存一次）。檔案存在卻讀不到或無法另存時拒絕寫入。設定值本身無效改為回報「設定值無效，未儲存」，不再設 `PHStorageReady = NO` 而停用全部功能；只有實際寫入失敗才停用。
- **8P 倒數自動開始改為邊緣觸發**：只有在設定開啟時觀察到本機席位的原生倒數（`countdownReady != 1`，失敗讀取也算），倒數結束後的第一盤才可自動開始。若第一次看到這場時已經在進行（中途開啟設定、或 app 中途接上），或第一盤已被手動轉過，這場直接記為已處理、不自動開始。關閉設定、出現非 8P 戰鬥或換席位都會解除待命。裝置 log 確認倒數期間 `clockStart` 為 0 且盤面不可讀，所以待命只比對席位，不比對對戰時鐘。仍維持每場最多一次、停止後不重新啟動，也不排隊或重新配對。
- **泛用 8P Auto 後單人 HP／異常保護失效**：抽出 `refreshPlayerStateWatch`，每次單人 Auto 開始都依目前規則重算；8P Auto 只在自己那一場清除。診斷快照新增 `watchPlayerState`。
- **Sanitizer 涵蓋 PHOrbSolve**：新增 `orb_solve_sanitized_tests.cpp`，`ios/test.sh` 以 ASan＋UBSan 編譯 solver 後執行。案例涵蓋三種盤面尺寸、六色／五色＋Combo（完成色保留分桶）、三種品質預設、9 種形狀／Exact／Match、四轉轉、單轉轉取色、荊棘已知／未知、膠帶／鎖／盲／毒／炸彈、斜向、固定起點、29 同色＋轉轉、活動與準備盤、無效輸入及預先取消。因 sanitizer 會拖慢有時限的搜尋，這裡只斷言 API 有效性（狀態、路徑在界內且相鄰），不斷言路線品質。
- 新增測試：codec 守衛 8 項、編輯器載入鎖定（Playwright）、Session 8P→單人保護恢復、8P 倒數自動開始的中途開啟與手動先轉案例、latch 模型 15 項。**Windows 本機 `ios/tools/windows-tests.sh` 已通過**：8P 模型、solver／model、形狀引導（含新 latch 模型案例），以及以 MinGW -O2 執行、沒有 sanitizer 的新冒煙測試，0 失敗。`editor.js` 通過 `node --check`，兩份 shell 通過 `bash -n`。Objective-C（PHRuntime、PHCodec、Session）、codec／Session 測試、Playwright 編輯器測試及 sanitizer 實跑都**尚未編譯或執行**，待明確「編譯測試」。真機需驗證：關閉 Skin／BGM 後儲存隊伍送出的 body、8P 倒數期間的讀取是否持續觀察到 `countdownReady=0`。

## 2026-11-07：兩次求路閃退與色彩候選分桶越界修正，待編譯測試

- 使用者提供 21:24 與 21:54 兩份閃退並要求修正。兩份均核對為 0.5.41-orbs（`dde438dc09a41bf98d7b46033014b52376ddee04`），出錯執行緒為 `jp.padcheaper.orbs.solver`；21 層堆疊的模組 UUID、偏移及函式內位移全部相同。系統在 `SelectBeam` 釋放記憶體時發現 free-list 損壞而 `SIGABRT`。交付副本的 IDA 核對確認 `0xd5444` 是 `layouts` 桶陣列釋放呼叫後的返回位置，不是已觀察到的首次越界指令；詳見[調查](solver-beam-crash-2026-11-07.md)及[匿名證據](../research/solver-beam-crash-20261107.json)。
- 確認 `ColorGuidance` 的「沒有缺色」保留值 6 會產生桶索引 384；原 `head`／`tail` 只有 384 格，後續 `link[tail[bucket]]` 亦可能帶來堆積記憶體錯寫。顏色條件已滿但 Combo 未滿、或完整達標後繼續改善的候選皆可能抵達此分支。來源修正將目標桶與色彩桶容量分開推導，色彩桶涵蓋 6 種珠色及保留值，合計 448 格；保留既有分桶鍵、排序、保留比例與輪流選取方式。
- 新增直接進入 `SelectBeam` 的合成回歸案例：六色／五色＋心已滿、只有 Combo 未滿、四轉轉六相位、不同候選保留數、排名及多樣性、丟棄集合與重複呼叫，**尚未執行**。既有手動 `ios/test.sh` 新增 ASan＋UBSan 內部引導套件，三份 C 模型與 C++ 套件一併檢查記憶體，失敗即停止；本輪沒有執行該入口或 sanitizer。
- solver、主 solver 案例及內部引導案例的 C++17 `-Wall -Wextra -Werror -fsyntax-only`、兩份 shell 語法、匿名研究 JSON、來源指紋／堆疊對照與差異檢查通過，屬來源驗證，未產生物件檔或執行求路。新案例已接入既有 iOS、Windows 及 core 的內部引導套件，調查與匿名證據已加入未來交付清單。
- 本批不修改遊戲記憶體操作、求路目標、安全條件、多人授權或搜尋上限；既有手動 CI 與 0.5.41 交付保持不變。沒有兩次閃退的原盤或現場索引，不能宣稱已重現原始事故或排除其他首次記憶體損壞來源。實際回歸、記憶體檢查、iPhoneOS 建置及新版真機驗證仍待明確「編譯測試」，與下列兩批未建變更一併處理。

## 2026-11-07：Himmel／傑拉德／因陀羅／三迦梨模板，待編譯測試

- 使用者指定 [GameWith 545672](https://xn--0ck4aw2h.gamewith.jp/article/show/545672#basic) 最上方推薦隊。新增[六格編隊、完整 team plan 與手動開場後策略](../templates/himmel-gamewith-545672/README.md)，核對六本體／六武裝、等級、超／同步覺醒、技能來源及五色徽章 89；本體 +891、武裝 +297、滿技與普通覺醒全開屬明列模板假設，原文未列潛覺故留空。徽章仍需在遊戲內選擇，未新增原生修改。
- 七步開場依原文先後，包含五件消耗武裝及 Himmel 變身；第六步的迦梨原文未指定位置，依 CD3 與前後加速推導為第 4 格。每步沿用既有來源、原生施放、變身及消耗確認。首盤保留已生成的六色，其他就緒規則仍可施放；第二盤起第 5 → 4 → 6 格迦梨必要輪替，使用既有 accepted 間隔及 startAfter。普通策略只供手動完成同七步且首盤尚未轉時開始。
- 盤面為五屬＋心三連。九條循環涵蓋 Himmel 三項獨立必要對策及一般上限循環、傑拉德原生進化階段、因陀羅就緒施放與三迦梨供珠。Himmel 的 3 回合吸收／無效對策有冷卻空窗，必要時未就緒便停止；因陀羅只提供 1 回合 80% 盾及轉轉，沒有宣稱常駐盾。未加入地下城通關假設或擴大多人權限。
- 新增整包／普通策略匯入匯出、七步身分及五件消耗、必要救援、首盤銜接、輪替、技能進化與停止恢復案例，**均尚未執行**。替身排程案例僅模擬列明加速、CD 門檻與五屬技能充能前提，不驗證原生儲存上限、生成盤、實際技能效果、傷害或生存。
- 已完成攻略與固定圖鑑的獨立 JSON／資料核對及交叉來源審查；[靜態核對紀錄](../templates/himmel-gamewith-545672/validation.json) 保存模板雜湊、25 SB 算式、七步最終身分及未套儲存上限的充能算式。5 份 JSON、打包腳本語法、4 份 Objective-C／Objective-C++ 來源括號、51 個本地 include、15 個文件連結及差異空白檢查通過；括號檢查不代表編譯通過。新增目錄已接入未來打包清單。本批未執行產品解析器、求路器、測試套件、編譯、CI 或打包，仍與下列 29＋1 變更一起待明確「編譯測試」；0.5.41 已交付物保持不變。

## 2026-11-07：29 同色＋單轉轉的形狀下界判斷，待編譯測試

- 使用者要求動手處理 0.5.41 新 log 的固定盤型。該失敗紀錄是 29 心＋單轉轉、光 T＋心四連、13 秒；最初的五／六取模板設想經獨立來源審查推翻。首消四連必須是恰好四顆的消除群，不能接入旁邊已標記的同色珠。投影下界證明：在轉轉為供珠色的相位，T 五顆加至多一顆分隔珠無法隔出四連，現有起手／交換契約下至少要七次取色。七次是必要條件，尚未證明足夠或能在 13 秒完成；詳見[盤型證明與時序限制](orb-monochrome-pattern.md)。
- 新增線性盤型識別；普通單人符合嚴格條件時，在啟動搜尋前直接回報現有六次上限不足，省去普通、單取及連撈嘗試。共用連撈入口也在原有參數／時間有效性與取消檢查之後辨識下界；多人仍經原有模式及本次手動授權檢查。額外目標、武裝回復候選、其他尺寸、鎖珠／荊棘及其他限制均不套用這個窄範圍判斷。
- 畫面及 log 明示幾何下界；`minimumExchangesLowerBound` 與已找到的庫存方案最小數分開。Session 提前停止時記錄未啟動 solver、無候選／路徑、未評估時間可行性；連撈診斷另標 `timeReservationKnown`，不將空預留的零幀說成可執行。沒有加入未能成功的五／六取搬珠模板，也沒有接入以未確認穩定時間縮短等待的草稿。
- 新增 6,048 個靜態布局反證案例，以及供珠／目標色、轉轉位置、限制條件、取消、連撈提前停止與 Session 公開操作流程案例，**均尚未執行**。既有六次取色上限、全終色檢查、等待／交換／放手保護保持不變，未新增指定顏色放手或七次以上取色。
- 共用 solver 與主 solver 案例的嚴格 C++17 `-fsyntax-only` 已通過，屬語法檢查，未執行產品或測試。另已檢查打包腳本語法、5 個新文件引用、4 份 Objective-C++／include 來源括號與 62 個本地／generated include 及差異空白。Objective-C++／Foundation 編譯、Session 行為、新案例、iPhoneOS 建置及裝置驗證仍待明確「編譯測試」。本批不升版、不派發 CI、不打包；0.5.41 交付與私人原始 log 未更動。

## 2026-11-07：0.5.41-orbs 編譯測試與交付完成

- [CI 153](https://github.com/hugotang/padcheaper/actions/runs/42361324288) 在來源 `dde438dc09a41bf98d7b46033014b52376ddee04` 完整通過 macOS solver／形狀／原生／Session／規劃／規則／設定及策略回歸、iPhoneOS arm64 建置／嚴格簽章、瀏覽器及四份 iPhone 首次／重啟 GUI。詳見[版本說明](release-0.5.41.md)及[驗證收據](../research/verification-0.5.41.json)。
- Windows 八套核心測試重新編譯與執行通過；資料／編隊／隊伍／關卡／瀏覽器通過，Android arm64-v8a／x86_64 共用核心重新編譯通過。核對 111 份本機實際來源依賴與最終 CI；沿用來源未變的資料／瀏覽器結果保留原提交及執行時間，沒有宣稱重跑。原始 IPA 的 456 組指紋相符，已檢視 7 張本輪原生／瀏覽器畫面。
- 四轉轉原盤 3 次 800 ms 搜尋均為四色＋心，仍缺水，五色未達標；步數 47／47／47，實際 400.3–436.4 ms。未知荊棘傷害預算下均零接觸，失敗候選不執行。
- 單轉轉原盤普通 800 ms 的 3 次皆達五色＋心，步數 48／48／48，實際 444.4–562.0 ms；共用 800 ms 流程的 3 次均在普通 400 ms 階段達標，步數 40／33／33，全流程 400.2–400.2 ms，沒有使用後續取色。
- 原盤、攻擊色輪換、180 度旋轉共 27 次量測。單轉轉旋轉盤的共用 800 ms 流程為 0/3 達標，保留 4／4／3 色＋心，不能把原盤成功推廣到所有變體。色名輪換保留原生色序、旋轉保留下落方向，兩者是替代輸入，不是假定等價的盤面。 36 條完整／部分候選與 1 條舊參考路線經獨立身分、附帶資料、荊棘及所有轉轉相位重播，錯誤數 0。
- 3 人協力及原生單人續玩 `ThreeSolo` 的取色僅限重新明確按下的本機「轉一次」。連線 3 人持續核對原生移動鐘及本機回合鐘；續玩在同伴回合鐘退役後只用原生移動鐘。規劃、準備等待、每次交換、座標轉換及放手都重驗本機隊伍、續玩持有者／恢復來源、輸入與持珠身分；模式或持有者改變會撤銷舊操作。3 人／續玩 Auto、4／8 人取色、鎖珠／荊棘連撈未開放；換隊仍限單人，沒有修改計時、封包、自動配對或重賽。
- [CI 152](https://github.com/hugotang/padcheaper/actions/runs/42360290544) 在來源 `257da24420033a272e9f870bbe10c05406179def` 的 Session 續玩案例失敗：開始觸控前的 0.35 秒準備等待未即時撤銷縮短至 0.3 秒的原生移動鐘。修正為每幀等待之前先核對路徑剩餘時間，下一幀撤銷操作、持珠授權與忙碌狀態；原失敗斷言及新增撤銷檢查已由 [CI 153](https://github.com/hugotang/padcheaper/actions/runs/42361324288) 通過。CI 152 的正式 dylib 編譯階段跳過，不是可交付建置；失敗狀態與完整 log 已納入交付。
- 第一輪八套核心回歸通過，但專門量測發現四轉轉只剩三色＋心。逐相位重播及快取開／關比較把原因定位到過度使用依起手限制荊棘的提示。正式修正保留原有完整補搜方向，把較嚴格提示留給原有分支回訪；仍維持 800 ms、48 步、512 寬度、四輪及兩次回訪上限。獨立實驗的編譯警告、未採用方案和中間原盤結果保留於本機；哪些收據已納包逐項標於驗證收據，不把所有本機實驗說成已隨包交付。
- 已交付 `E:/ipa/PADCheaper-0.5.41-orbs` 及同名 ZIP；來源固定為 `dde438dc09a41bf98d7b46033014b52376ddee04`。455 份交付檔案、ZIP CRC／456 項及逐份 bytes/hash 校驗通過，原始 CI 產物、GUI／瀏覽器證據保持一致。dylib 11,939,472 bytes，SHA-256 `a370411fc670c18853e253d6e3adb12c8fee5e15ca16a59daeace45df9306bae`；ZIP SHA-256 `9118af9dcc113e0d336b4b32f4b8d9983fe4968dbd6f765681e2bc19b8c735e5`。
- `device_verified=false`：上述為本機離線求路、模型／記憶體／替身引擎回歸及 iPhone 模擬器驗證；真機等待、交換、放手、效能及多人同步仍待驗收。包內來源文件保留建置快照，完成狀態另見 verification/completion.md；本次收尾僅更新文件與收據，不重建或改寫交付，CI 保持手動。

## 2026-11-07：0.5.41-orbs 編譯測試過程（以下保留當時狀態）

- 使用者明確要求「編譯測試」，從 `e90a0d6` 開始驗證四轉轉／單轉轉修正與 `ThreeSolo` 本次手動取色，升版為 0.5.41-orbs。執行本機完整共用核心、兩份原盤專門量測、Android 兩種 ABI、資料／瀏覽器，以及 macOS 完整回歸、iPhoneOS arm64 建置／簽章與 iPhone GUI。
- 發現失敗先保留紀錄並修正，交付來源須與通過驗證的來源一致。完成後才建立新的 `E:/ipa/PADCheaper-0.5.41-orbs` 及 ZIP；既有版本不覆寫。CI 保持手動，裝置取色及多人同步不以離線測試代替。
- 第一輪 [CI 152](https://github.com/hugotang/padcheaper/actions/runs/42360290544)（來源 `257da24420033a272e9f870bbe10c05406179def`）在 Session 續玩案例失敗，尚未建置 dylib。原生輸入測試通過；Session 在開始觸控前的 0.35 秒準備等待中未即時撤銷縮短至 0.3 秒的原生移動鐘。現已把路徑剩餘時間檢查移到每幀等待之前，並要求下一幀撤銷本次操作、持珠授權與忙碌狀態；修正仍待新一輪 CI。
- 本機第一輪八組核心套件通過，但兩份原盤的專門量測發現四轉轉搜尋退步：新起手荊棘提示只找到三色＋心，舊紀錄路線有四色＋心。獨立六相位／逐珠重播確認候選有效、零荊棘接觸，退步發生在搜尋分支而非消色或最終評分。單轉轉原盤則在普通搜尋階段已達成五色＋心。這些仍是中間測量，最終原盤結果將在調整後重新測量。
- 修正方式是保留完整補搜的既有提示，把依起手限制荊棘的提示留給原有兩次分支回訪；不增加 800 ms、48 步、512 寬度或四輪上限。首消模板不能代表所有連鎖，故不以較嚴格提示取代全部探索。原盤／換色／旋轉的中間比較恢復四色＋心，尚未找到五色全達標；增加完整搜尋不得退回三色的案例，最終結果仍待新版完整回歸。

## 2026-11-07：四轉轉／單轉轉失敗修正與單人續玩取色（以下保留編譯前狀態）

- 0.5.40 交付後收到兩份新紀錄，使用者要求先修普通求路，再接入 `ThreeSolo` 手動取色，並繼續處理單轉轉失敗。這批來源尚未執行產品求路器、測試套件或新 CI，沒有升版及新 dylib；下方 CI 151 僅驗證既有 0.5.40，不驗證本批改動。
- 四轉轉原盤是 3 人協力的原生單人續玩，含 8 顆荊棘且轉珠 HP 未知。普通搜尋已跑完 800 ms／4 輪／2 次回訪，六個相位皆缺水；取色因舊版模式限制跳過。補搜提示改按起始持珠建立零接觸可走距離，其他荊棘仍固定，原地同色荊棘可留在消除模板，但不能當自由供珠。合法交換、傷害限制與六相位精確評估不變，亦不以首消提示推論連鎖無解。詳見[四轉轉調查](solver-four-spinners-2026-11-07.md)。
- 單轉轉原盤仍在連線 3 人本機回合，普通／取火／取木／連撈分別耗用 400／133／133／127 ms。普通與取火均為四色＋心，後來取木只有三色＋心卻覆蓋較佳候選。已修正相同目標及首消政策下的子目標進度比較，命中數以需求封頂；安全／完整達標優先，同進度保留後來嘗試。這修正診斷候選選擇，不代表找到新解。詳見[單轉轉調查](solver-single-spinner-2026-11-07.md)。
- 多相位評估快取新增普通多色補搜與單次取色的多色目標，維持原 4096 格容量及每次搜尋時間。換補搜輪次清除舊評分；依起手變動的荊棘提示在取出共通評估後重算；實際取色狀態、持珠及荊棘接觸仍由路線獨立核對。配置與荊棘距離建立會占原預算，尚未量測效益。
- `ThreeSolo` 只允許重新明確按下的「轉一次」取色。規劃、等待、交換與放開仍核對續玩持有者／恢復來源、本機隊伍、輸入及持珠；模式或持有者改變即撤銷舊操作。續玩只採仍有效的原生移動鐘；線上 3 人繼續採移動／本機回合雙時鐘。Auto、4／8 人取色、帶鎖或荊棘的連撈、改計時及套隊均未擴充，四轉轉原盤仍受荊棘限制而不能取色。
- 保留兩份匿名原盤及全部附加資料；四轉轉與單轉轉各有原盤、色名輪換、180 度旋轉案例，另有單轉轉 400／133／133 ms 原階段案例。來源案例涵蓋精確六相位結果、獨立逐珠交換、附加資料、零荊棘接觸、跨輪快取、指定取色及續玩中途撤銷。案例已寫入不等於已通過；成功率、候選數、耗時、兩盤是否達標及手機取色／多人同步仍待實跑。
- 本批已完成交叉來源審查，C++17 solver／主案例／形狀引導及候選比較標頭、C11 model 的 `-Wall -Wextra -Werror -fsyntax-only` 均通過；`build.sh` shell 語法與內嵌 Python、兩份 JSON、156 個本地文件引用及差異檢查通過。兩份 C++ 原盤的全部複製陣列與轉轉罩亦逐項對上匿名 JSON。Windows 無 Foundation／iOS SDK，12 份修改的 Objective-C++／include 檔僅做來源及括號檢查，不能視為已編譯或測試通過；Session／Native 須由後續 macOS／iOS 建置與測試驗證。打包清單已加入兩份匿名調查，私人附件與 `log/` 不納入來源或交付。`E:/ipa` 的 0.5.40 目錄與壓縮檔維持原樣。

## 2026-11-07：0.5.40-orbs 編譯測試與交付完成

- [CI 151](https://github.com/hugotang/padcheaper/actions/runs/42350207036) 在來源 `97f83c25c0d241910acc863878cca5c1ef464213` 完整通過 macOS solver／形狀／原生／Session／規劃／規則／設定及策略回歸、iPhoneOS arm64 建置與嚴格簽章、瀏覽器及四份 iPhone 首次／重啟 GUI。本版含五色＋心／轉轉補搜、3 人手動 fishing 與每隊徽章保存；詳見 [版本說明](release-0.5.40.md) 及 [驗證收據](../research/verification-0.5.40.json)。
- Windows 完整 solver、形狀引導、8 人模型及五組 C 模型回歸通過，版本資料 7／隊長資料 11 項、編隊模型、隊伍 32／關卡 14 項及徽章瀏覽器測試通過。按編譯器依賴清單核對 75 個核心來源，合計資料／介面 110 份實際依賴與最終 CI 來源相符；保留 22534c9 的原執行時間，沒有把未改來源標成重跑。Android arm64-v8a／x86_64 共用核心 NDK 27／API 26 編譯通過，未重建 APK 或跑裝置。
- 原始 23.6.1／107553 IPA 的 456 組指紋、版本、UUID、bytes／hash 全符合。本機已檢視 320／390 寬度徽章區與圖示選單，以及本輪 iPhone 模擬器畫面。徽章切隊、保存失敗、晚到回覆、撤銷與分享均納入測試；實際徽章仍須在遊戲內選用，套隊不自動切換，試算未計其效果。
- 原五色＋心／轉轉盤與兩個變體在本機完整回歸分別 44／44／45 步、752／770／752 ms 全解；另做原盤三次 800 ms 普通求路皆解，26／44／26 步、約 664–736 ms。按 3 人的 400 ms 普通＋共用剩餘取色預算離線呼叫，三次皆以一次取暗、21 步達標，兩段搜尋合計約 533 ms；九條完整／部分候選的身分、附帶資料與六種終色全部經獨立重播核對，其中六條達標。234／480 frames＝7.8／16 秒是保守操作算式，並非 iPhone 效能、時序或原生 Session 執行結果。
- CI 149 的原生與 solver 通過後，四項 Session 診斷斷言失敗；修正連撈摘要覆蓋未達目標、無交換紀錄誤帶預設火色。CI 150 因共用測試仍要求舊單色欄位而提早取消，修正測試語意後由上述完整 CI 驗證，原失敗斷言保留並增加檢查。兩輪未產出 dylib，完整 log 附入交付。本機補充 probe 的一次格式警告編譯失敗亦保留，修正量測工具後已通過。
- 已交付 `E:/ipa/PADCheaper-0.5.40-orbs` 及同名 ZIP。427 份交付檔案雜湊、ZIP CRC／428 個項目逐份核對通過；原 CI 產物保持一致。dylib 11,938,576 bytes，SHA-256 `5b5d5e1068c15b9bff72e608cf5855ec52bd3e8be21edf23ceb3dbfbe2ca2e08`；ZIP SHA-256 `bba50020c8ec259bb8d47ca94911074d4c0301c5ce51982eaefe37c81f53fc0e`。
- `device_verified=false`：真機等待、交換、放手與多人同步仍待驗收。3 人取色只限明確點擊的本次本機操作；3 人 Auto、4／8 人 fishing 與 ThreeSolo fishing 未開放，換隊仍限單人。包內來源文件保留建置快照，完成結果另見 verification/completion.md；收尾僅更新文件與收據，不重建或改寫交付，CI 保持手動。

## 2026-11-07：0.5.40-orbs 編譯測試過程（以下保留當時狀態）

- 使用者在新對話引用「Chat thread繼續」並明確要求「編譯測試」。合併 `477ccd8` 的五色／轉轉補搜與 3 人手動 fishing，以及 `79da04d` 的每隊徽章保存，升版 0.5.40-orbs；功能與限制見 [版本說明](release-0.5.40.md)。
- 本輪執行新來源的 Windows 共用核心／模型、資料／編隊／瀏覽器、完整 macOS 原生／Session 回歸、iPhoneOS arm64 建置／簽章及 iPhone GUI；共用核心亦檢查 Android 兩種 ABI 編譯。各項完成前不記為通過，原盤是否改善須以本輪實際結果為準。
- CI 保持手動觸發，交付必須來自通過完整驗證的同一 commit；使用新的 `E:/ipa/PADCheaper-0.5.40-orbs` 目錄與 ZIP。既有版本不覆寫，真機等待／交換／放手與多人同步仍未驗證。
- [CI 149](https://github.com/hugotang/padcheaper/actions/runs/42348866062) 的 solver／原生案例通過，Session 四項診斷檢查失敗：穩定動作 fixture 啟用連撈後，總結覆蓋保留候選的未達目標；未保留交換的連撈紀錄亦誤帶單次取色預設火色。修正為在原候選說明後附連撈結果，沒有實際交換便不列單色；保留原失敗斷言並補明確案例。此輪沒有產出 dylib，完整 log 保留，修正來源須另跑完整 CI。
- CI 150 開始後的來源核對發現共用診斷測試仍要求每個連撈 inventory 都有單色，與修正後的資料語意相衝突；及早取消此輪，改為明確區分單次指定色、未保留交換的連撈、及有交換的首個實際取色。取消不記為通過或執行失敗，後續重新派发完整 CI。

## 2026-11-07：隊伍編成保存徽章，待編譯測試

- 使用者確認要「每隊選擇並保存徽章」。六人編隊下方新增隊伍徽章區、下拉選擇及離線圖示瀏覽；與既有草稿、撤銷、切隊、複製、儲存回執及完整策略同步共用同一份隊伍資料。原全域開關改名「解鎖徽章」，避免與每隊保存選擇混淆。
- `team.badge` 是可選的 0–255 整數，缺欄位代表沿用遊戲選擇、0 代表不使用徽章。舊隊伍不自動加欄位；未收錄的合法編號保留為原 ID，不套用另一枚預設徽章。布林、null、非整數及超界值拒絕。重選策略使用最新已連結隊伍快照，徽章隨角色及潛覺一起保存。
- PADDash v2／v3 依已確認的舊選單映射，v4 的月卡 50 轉為 129，v5 保留原選擇；129 是分享月卡標記，不能直接當作原生 ID 寫入。分享可保留缺省／0／具體編號；經外部編輯器另存時，0 可能被省略。選單含 121 項，加上「沿用遊戲內徽章」，圖示與來源授權詳見[徽章資料](formation-badges.md)。
- IDA 確認有效徽章會依模式、關卡固定／禁止條件及遊戲已選隊伍而變動，現有套隊沒有獨立徽章寫入介面，且多個效果會持續讀取該來源。本批完成選擇／保存／分享；UI 明示仍需在遊戲隊伍畫面選用，套用本格／整隊及入場自動套隊不自動切換，隊伍試算亦未計徽章效果。沒有新增原生讀寫或以「已儲存」宣稱戰鬥生效。詳見[原生來源核對](formation-badges-native.md)。
- 新增格式、匯入匯出、切隊／複製、舊資料、JSON 重載、策略同步及瀏覽器儲存失敗／撤銷／圖示／手機寬度案例，**尚未執行**。晚到的儲存回覆保留新草稿；等待期間再改徽章會明示正在儲存先前版本，移除徽章選擇亦顯示待儲存。包裝來源清單加入徽章圖示／研究及上批 solver 文件，並修正包內圖鑑連結。
- 本批完成來源交叉審查、四份 JavaScript 語法、三份 Python AST、build.sh 語法、三份 JSON、121 個徽章編號／圖集範圍、PNG 雜湊／尺寸及 HTML 唯一 ID 檢查。Objective-C 尚未編譯；新增案例、編輯器產生器、完整測試與真機操作均未執行。未派發 CI、升版或打包，與上批 solver 變更一起待下次明確「編譯測試」。

## 2026-11-07：五色＋心／轉轉補搜、3 人手動 fishing 與原生規則對照，待編譯測試

- 使用者要求動手改善求路與 fishing，並明確確認「包含 3 人手動轉一次；不開 3 人 Auto」。來源已接入單人一次／連續及真正 3 人協力的本次手動取色；3 人 Auto、4／8 人 fishing 及斷線後單人續玩 `ThreeSolo` 不在本批範圍。隊伍替換等戰鬥修改限制及手動 CI 保持原政策，授權範圍已記入根目錄 AGENTS.md。
- 普通多色補搜可接受附帶單色、一次、長度不超過原生最短連線的 Match；有轉轉也能使用固定珠搬運提示、缺色焦點及保留分支。轉轉仍是普通路徑的阻擋格，提示排除其瞬時色及模板。先彙總所有相位的精確命中最低值，再用共通消色引導未達項；不同相位以不同顏色滿足的可選色目標仍算達標，不額外要求全部顏色。
- 共用 solver 補搜只花該次呼叫原期限的餘額。3 人且具備取色資格時，Session 普通求路最多先用設定預算一半，單次各色及連撈候選分配其餘共用期限，避免普通補搜吃光取色機會；提早完成可讓出餘時。這會減少普通路線的搜尋時間，尚未量測整體成功率或原盤是否改善。單人原有逾時重試及有界連撈回退政策保留。
- 3 人預留取 native 移動鐘與本機回合鐘的較小值。每次等待、持續按住、交換與放手皆核對本次授權、回合／隊伍／輸入及持珠身分；座標轉換的原生呼叫之後再驗一次。單次與連撈都要求來源珠動作狀態已知、穩定且為所需實際色，色表／速度／fps 不可中途改變；剩餘路徑／後續等待不足便停止，清理僅對本次持珠執行。已完成且穩定的終盤不再重複預留已花掉的穩定時間。
- 診斷新增取色資格、未嘗試原因、普通搜尋總輪次／回訪及 3 人各階段預算。重播後逐相位列出 Colors／最低一組單色 Match 的缺色與尚需顏色數，連撈按來源獨立相位、其他格共同相位列出；缺色集合不代表可選色全數必須補齊。失敗候選仍禁止執行，詳見[本盤調查與接入](solver-colors-spinner-2026-11-07.md)。
- 以 IDA 只讀核對 23.6.1 原生消珠主鏈、L／T／十字／四珠／3×3／橫排／直行、門檻與掉落呼叫，未找到標準穩定盤下現有形狀判定的確切反例。對照與 12 個函式證據見[原生規則矩陣](solver-native-rules-2026-11-07.md)。普通 Column 允許群內滿柱、加成 Column 要求純單柱的既有區別保留；首消形狀限制屬產品政策，天降生成、特殊動畫與所有角色效果並未完整模擬。
- 新案例涵蓋原失敗盤及換色／旋轉、完整珠子附帶資料、三尺寸與指定色表／多轉轉、跨相位可選色、心珠連鎖與首消差異；另以幾何構造覆蓋三尺寸、六色、全部形狀及最短連線／群大小。Session／Native 案例包括單人一次／連續、3 人一次兩次取心、雙鐘不足與縮短、換手／隊伍／輸入／持珠變更、原生座標轉換中變色與時間變動、穩定終盤放手及缺暗相位診斷。**全部新增／調整案例尚未執行，沒有新的原盤解答或效能結果。**
- 本輪已做來源交叉審查及 C++17 solver／主案例／形狀引導三份嚴格 syntax-only 檢查，152 個本地文件引用、兩份研究 JSON 格式及差異檢查通過。Windows 無 Foundation／iOS SDK，Objective-C++ 僅做來源與七份檔案的括號檢查，不能視為編譯通過。後續仍需本批完整測試、原盤與系統矩陣量測、iOS 建置，以及真機取色／多人同步驗證。未執行產品、求路模擬或測試套件、派發 CI、升版或打包；既有 0.5.39 交付及 `E:/ipa` 不變。

## 2026-11-07：0.5.39 五色＋心三連／轉轉 log 調查（以下為實作前紀錄）

- 使用者詢問「轉一次」的優化空間。新 log 實際為 3 人協力；固定火／水／木／光／暗／心為 7／5／4／7／3／3，六相位終盤均缺暗，非缺珠或操作時間不足的證據。搜尋完成 48 層只用 454／800 ms，沒有補搜或回溯。詳見[調查與優先方向](solver-colors-spinner-2026-11-07.md)及[匿名證據](../research/solver-colors-spinner-20261107.json)。
- 現有多色補搜同時排除轉轉及 Match 子目標，因此「五色＋心三連」未受之前純五色改善涵蓋。多人模式另在 Session／原生層關閉 fishing，不是「轉一次」本身禁止；本輪先建議改善避開轉轉的缺色引導、分支保留及剩餘預算利用，完整目標與全相位驗證不放寬。
- 僅解析 log、來源審查及對既有路徑做獨立交換／消除算式，未執行產品求路器、修改產品、跑套件、編譯、派發 CI、升版或打包；沒有新的原盤解答。多人取色未放寬，0.5.39 已交付物保持不變。

## 2026-11-07：0.5.39-orbs 編譯測試與交付完成

- [CI 148](https://github.com/hugotang/padcheaper/actions/runs/42337957516) 在來源 `4adb2cd1537f49bdb90e4acfe32419740f5883b2` 完整通過 macOS solver／形狀／Session／原生讀盤／規劃／規則／設定及策略回歸、iPhoneOS arm64 建置及嚴格簽章、瀏覽器及四份 iPhone 首次／重啟 GUI。連續多色取珠、多轉轉逐次確認、額外取色、去循環及成功證據已編入本版。詳見 [版本說明](release-0.5.39.md) 與 [驗證收據](../research/verification-0.5.39.json)。
- 本機核心在搜尋分配修正後全部重新編譯及執行，11 個命令通過；版本資料 7 項、隊長資料 11 項、編隊／隊伍／關卡與瀏覽器回歸亦通過。核心 214 份來源、資料／介面的實際依賴合計 247 份 Git blobs 與 CI commit 相符；沿用未變的資料／介面結果保留原執行時間，沒有標成重跑。PAD 23.6.1／107553 的 456 組原始 IPA 指紋全數符合。
- 原 turn 11 缺心盤首輪在 350／800 ms 各三次均未達標，較長診斷預算卻於首案約 143.5 ms 找到解。修正十二個同類方案的平均切片後，同樣 350 ms／beam 256 各三次全解，約 75.6–89.4 ms；800 ms／beam 512 各三次全解，約 146.2–150.0 ms。兩次取心、十一個移動，六種終色皆保留心四連及光 T，不消猛毒。232／390 frames＝約 7.73／13 秒是保守操作預留算式，並非 iPhone 時序或效能量測。
- 修正保留總預算、所有候選與額外取色階段；同一 L 配額且至少四案時，首案最多分得原方案階段一半時間，其餘均分另一半。不同配額仍沿用原均分。這解決本盤，不能推論所有盤面速度或成功率增加。第二輪十九次固定實驗共十六條完整或部分候選通過獨立身分／附帶資料／全相位 oracle，僅七條是達標解。
- 人工三轉轉格 `2／5／29` 在本次十二個呼叫仍未解，部分路線不允許執行；原第二層的完整盤面未保留，不能說已重現。多轉轉每條路線仍只選一格取色；同路徑跨來源、完整幾何搜尋、含非普通珠的色表及三光三心耐久均未開放；只含部分普通色的指定色表已支援。
- CI 147 因本機實跑暴露切片問題，由本次工作在完整測試進行中取消，未產出 dylib，不作為測試通過或失敗結論；修正後另派上述完整 CI。兩輪本機原始結果、來源核對與取消記錄附在交付 verification/。
- 新交付為 `E:/ipa/PADCheaper-0.5.39-orbs` 及同名 ZIP。425 份交付檔案雜湊、ZIP CRC／426 個項目逐份核對通過；其中原 CI 產物保持逐份一致，新增本機證據另核對原紀錄。dylib 10,829,504 bytes，SHA-256 `e4f66de7e3da63cf34aba7d81ea949675df7afd10eaef068382081c4999778b5`；ZIP SHA-256 `e97ddabe476f35555da9c32c307f1ae1a52d5796f71683cbd0d828695d74bac7`。
- 已檢視本次瀏覽器及 iPhone 模擬器截圖。真機等待、交換、放手與多人同步仍待驗收，`device_verified=false`。下列「待驗證」保留開發當時狀態；包內來源文件是建置快照，完成狀態另見 verification/completion.md。收尾只提交文件／收據，不重建或改寫已交付物，CI 保持手動。

## 2026-11-07：珠量足夠後的額外取色候選，待編譯測試

- 使用者要求「下一步」，本批處理珠量已夠、珠子位置仍難排的部分情況：一般／回復連撈入口可從已選中的合格珠量方案，再增加最多兩次交換，總取色仍不超過六次。Session 開啟這項延伸；共用入口預設零次延伸，既有離線呼叫保留原行為。完整目標、回復 L 資格、實際色表、危險珠條件與逐次手機確認不變。詳見[目前能力與限制](solver-native-fishing-2026-11-07.md)。
- 原補珠方案先完成枚舉與選取，保留相同順序及所有已選名額，包括五／六次缺珠方案；新方案只用十二案之內的空位，最多四案。延伸最多訪問 512 個新狀態，與原規劃合計不超過 8,192；每個起始方案各自計算多一／兩次，不用全盤最小交換數截斷其他 L 配置。沒有餘額就略過，未替換原方案。
- 候選先考慮完整目標的顏色與附近可犧牲珠，再兼顧 Combo 珠量；多一次及多兩次的候選交替保留，僅剩一個名額時優先多兩次。這是位置改善的搜尋方向，不是可達性證明；仍只允許一色單向取入或犧牲、每條路線使用一格轉轉，並非窮盡所有靠轉轉重排的解法。
- 延伸與原規劃共用同一珠量規劃截止時間，候選格也維持共用一次連撈回退額度。只有至少一個保留的延伸案，以每次交換最少兩步計算後能通過步數及剩餘操作時間預留檢查，剩餘路徑搜尋時間才固定分為原方案先用約三分之二、延伸案保留約三分之一；原方案提前結束可把餘時交給延伸案。沒有延伸案或全部未通過最低操作時間預檢，原方案沿用完整搜尋時間。**原候選得以保留，但規劃成本與搜尋時間會重新分配，不能保證原五／六次路線的搜尋覆蓋、速度或成功率不受影響。**
- 診斷區分延伸請求、狀態／候選數、名額／狀態／時間截斷、操作時間拒絕及已搜尋數，另補各方案用完時間與因階段／總時間用盡而略過的計數。Session 記錄候選入口、已嘗試數、未搜尋入口、結束原因及共用預算／實際耗時，不把部分嘗試說成全格已查。珠量最小值標明是否已發現、是否在受限枚舉範圍內確定；沒有方案時的 sentinel 不解讀為需要七次。這些紀錄仍不是窮盡所有路線的證據。
- 已寫一個「盤內有四心、四心全在封條格」的小圖案例：普通可移動區域全是木珠，按可移動區域不變量，零／一次取心不能滿足全相位心四連；另提供 `7→14→8→14→15` 四步、兩次木換心的手算路線，以及獨立交換／消除群組核對。案例亦涵蓋預設相容、六色色表仍保留兩次取心、延伸／總次數上限、五／六次缺珠方案完整前綴保留及取消；另有公開 Session 讀盤至放手流程、逐次確認與成功紀錄保留案例。**案例尚未執行，不是新求路器已解出的結果**。
- 本輪完成獨立來源審查；最後來源調整後，C++17 solver、含新案例的主 solver 及形狀引導來源三項嚴格 syntax-only 檢查通過，138 個本地文件連結及差異檢查通過。**未編譯產品、跑測試／求路模擬、派發 CI、操作裝置、升版或打包**；上述語法檢查不含 Objective-C++，Session 接入、完整回歸、原失敗盤重跑及真機效能／時序仍待明確「編譯測試」。下節能力限制保留上輪歷史，本批僅處理其中有界子集；0.5.38-orbs 交付與 `E:/ipa` 既有檔案不變，CI 保持手動。

## 2026-11-07：按目標連續取色與多轉轉接入來源完成，待編譯測試

- 使用者要求依當前隊伍需要改善 fishing，並授權查閱網路資料。已交叉核對官方／日文攻略與原版 PAD 23.6.1 的轉轉、持珠、移動及匹配流程，詳見[原生依據與公開來源](solver-native-fishing-2026-11-07.md)及[精簡證據](../research/orb-multifishing-native-20261107.json)。多格與連續多色取珠沒有原生單次限制；手機原先只撈一次是接入限制，沒有 iPhone CPU 量測支持。下方「產品來源未改」段落保留同日較早的調查狀態。
- 新增一般目標／武裝回復共用的連撈入口，保留完整手動／隊長／當回合對策目標，按各色缺口與可犧牲庫存規劃同色連撈或多色交換，最多六次；回復僅加入當前有資格角色可觸發的 L 配置。取色及犧牲色均須在實際轉轉色表內，缺少必要顏色會拒絕該庫存方案，等待更久不能補出色表外的珠。
- 多轉轉盤每條路線選一格連續取色，其餘轉轉格避開；目標格經交換後的色相獨立於未觸碰格的共同相位，終盤最多檢查 6×6＝36 組，不能沿用起始相位關係。仍限色表只含普通色、無鎖／荊棘的支援盤面；妨礙、毒、猛毒、炸彈等非普通珠保留身分與附帶資料，依既有危險珠消除規則評估，不作犧牲珠，也不持入所選轉轉，未實作特殊珠轉色／欄位清理。
- 手機來源已接上多次交換列表：利用既有 token-pool 同次讀取補出逐珠動作狀態，沒有新增原生讀取呼叫；每次進格等待目標珠狀態 0、實際所需色及足夠倒數，進出格逐次核對真實取色、犧牲色、身分與盤面。累計等待、移動、穩定及輸入餘量，取消、使用者接手、狀態不符或時間不足會停止並走既有持珠放手流程；正常最後放手前等待非持珠穩定並重評全部相位。等待餘量仍待真機量測，既有單次回退保留，未擴大多人 fishing。
- 一次連撈回退的候選格、庫存方案、搜尋及最後檢查共用有限時間額度，不為每格／每色重開完整預算。診斷新增逐次交換與失敗原因，並保留本次 Session 最近一次成功 fishing 與已確認武裝回復，避免被三筆歷史擠走；Runtime 一併匯出，沒有跨重啟落盤保存。
- 保留的求路能力限制：某珠量首次通過理論預檢後，不繼續展開更多交換的超集。因此珠量本已足夠、但位置難排的盤可能只留下零次交換方案；本批主要處理連續補足缺珠，尚未完整搜尋靠額外取色改善幾何布局的解法。
- 普通路線新增最終身分去循環：以不同珠子身分排列及持珠位置相同判定，再核對完整重播、盤面與全相位評估不變；僅用原搜尋剩餘時間，逾時／不符便保留原路線，取消則不發布路徑。排除 fishing、活動模式、特殊珠及有旗標／暗闇／荊棘資料的路線。log 的 42→36 步、約省 0.4 秒仍是原算式估計，未以新來源執行。
- 已補多色連撈／多轉轉相位、C 重播與逐步確認、取消／時間、非普通珠保留、去循環及成功證據案例，另有三種盤面尺寸的原生動作狀態／指標交換／越界值拒絕案例，**案例尚未執行**。本輪完成來源審查；C11 model、C++17 solver、主 solver 案例及形狀引導案例的 `-Wall -Wextra -Werror -fsyntax-only` 四項檢查通過，另完成 JSON／文件連結及差異檢查。Objective-C++ 接入、完整回歸、iPhoneOS／macOS 編譯及真機等待／交換／放手均待下一次明確「編譯測試」。舊版 CI 不作為本批驗證。
- **未建置產品、跑測試／求路模擬、派發 CI、操作裝置、升版或打包。** 原 turn 11 缺心盤未用新來源重跑，沒有原盤已解或速度／成功率改善的實測證據；第二層三轉轉盤仍缺完整歷史。已交付 0.5.38-orbs 仍是舊執行器，CI 保持手動，`E:/ipa` 既有交付保持不變。

## 2026-11-07：0.5.38 真機通關 log 調查，產品來源未改

- 使用者詢問是否已完善及可優化處。新 log 顯示開場 6／6、完成七次轉珠、輸入錯誤 0 並正常通關；保留三盤皆確認放手、六色原目標通過，且沒有進入轉轉格。詳見[路徑調查](solver-route-review-2026-11-07.md)及[匿名盤面／算式證據](../research/solver-route-review-20261107.json)。
- 第六回合有 `11→17→16→11→17→16→11` 六步完整身分循環。獨立交換算式確認 42→36 步後，每顆珠及附加欄位、起終點、六色光 T／心四連及最低 6 Combo 相同；按 30 fps 估計省 0.4 秒，縮短路徑未在真機執行。第一優先建議為受限制的最終路徑去循環，尚未修改產品。
- 三盤均搜到 48 層、389～544 ms。前兩盤達到未撈珠全相位模型的 6 Combo 上限，但消珠量尚未達上限，不能只按 Combo 停止；建議先增加首次達標／最後改善時點，再研究完整排序的安全上限。回復 `3→0` 已被程式確認，原回復盤已超出三筆歷史，不能單獨歸因於 L 或當作連續 fishing 驗證。
- 第二份 log 保留 turn 11 缺心失敗：13 秒、固定兩心／九光／四猛毒、單轉轉，取一次心後仍只有三心，單次庫存檢查淘汰、零候選／零逾時。詳見[失敗盤證據](../research/solver-fishing-gap-20261107.json)。多轉轉被 Session／solver 明確禁用 fishing，第二層三格的完整盤面已不在歷史。離線模型另拒絕猛毒，六次入口也限非零武裝無效；因此不是接上六次入口便涵蓋這盤。
- 使用者指出多轉轉與 iPhone 連撈應可行。單次上限是手機執行器未接完，沒有 CPU 量測支持；待實作優先改為一般／回復共用連撈、非普通珠狀態與毒消除條件、逐次手機確認及多轉轉相位，與去循環／成功證據保留一起規劃。兩次撈心的珠量／時數可行不等於原盤路線已解。
- 使用者要求按目前隊伍／目標需要取色。現有候選已按 goals 列出多色，本 log 有心、光兩案；但每案只有一取，最多兩色各自求路，不能在一條路線串接。後續應保留手動目標或當下隊長需求，合併回復與對策後按每色缺口／可犧牲庫存共同規劃同色連撈與多色交換，不把全隊所有屬性一律當必要色。
- 本次僅既有 log 的獨立算式分析及文件／JSON 格式檢查，未執行產品求路器或測試套件、編譯、派發 CI、操作裝置、升版或打包；原始私人 log 未加入版本控制，既有交付不變。去循環、量測、連撈接入與成功證據保留均為待實作建議。

## 2026-11-07：0.5.38-orbs 編譯測試與交付完成

- 使用者要求編譯測試，合併潛覺／完整策略配裝同步、最近失敗證據及六次交換離線回復模型。[CI 146](https://github.com/hugotang/padcheaper/actions/runs/42260667556) 在來源 `5e3921d55bdc4700e608f9dd0eb96565c5779f0b` 通過完整 solver／形狀引導／Session／原生／規劃／規則／設定及策略回歸、iPhoneOS arm64 編譯與嚴格簽章、瀏覽器及四份 iPhone GUI 首次／重啟報告。詳見 [版本說明](release-0.5.38.md) 與 [驗證收據](../research/verification-0.5.38.json)；下列未測段落保留為開發當時狀態。
- 本機 GCC 15.2.0／C++17／O2 完整 solver、形狀引導及六組 C 模型回歸通過；版本資料 7 項、隊長資料 11 項、編隊、隊伍 32 項、關卡 14 項與瀏覽器回歸通過。原執行紀錄保留當時 HEAD，四個階段各有 312 份來源／測試／建置輸入逐檔與本次 CI commit 相符；沒有把先前測試改標成新執行。
- 人工 6×5 五次撈光盤在 Windows 800 ms 預算內，兩色與六色色表都找到十步五次木換光，各評估 152 個候選、搜尋一案；耗時整數輸出為 0 ms（少於 1 ms，非零成本）。獨立交換、珠子身分及六色首消分組核對保留光 T、光 L 與心四。兩色／六色預留 221／521 frames 來自人工假設；這不是遺失的使用者失敗盤，也不代表手機時序或原盤已解。
- 本次設定／Runtime／GUI 覆蓋潛覺 `[48,11]` 保存、重選策略、JSON 重載、同名隊伍選取、舊頁面和寫檔失敗。已有同名項仍保留，請在隊伍編成確認配裝，再於策略「使用的隊伍」選回修改版。最近失敗證據只在本次 Session 記憶體保留，重開遊戲不還原。
- PAD 23.6.1／107553 原始 IPA 的 456 組指紋、UUID 及 bytes／hash 全數吻合。Android NDK 27／API 26／Clang 18.0.1 的 arm64-v8a／x86_64 共用核心編譯通過，未重建 APK 或執行 Android 裝置測試。
- CI 145 在 macos-26 排隊約十分鐘仍未取得執行機，於任何測試開始前取消，改派既有 macos-15 選項跑本次完整 CI；這是排隊取消，非程式測試失敗。實際環境為 macOS 15.8.2／Xcode 16.4（16F6）／iPhoneOS SDK 18.5，GUI 用 iPhone 15／iOS 18.5；CI 沒有編譯器 warning／error。本版沒有失敗的產品測試；執行記錄附在交付 verification/。
- 已檢視本次 CI 窄螢幕、儲存失敗與 iPhone 模擬器策略／編隊截圖。新交付為 `E:/ipa/PADCheaper-0.5.38-orbs` 及同名 ZIP；365 份檔案雜湊及 ZIP CRC／366 個檔案逐份核對通過。dylib 10,757,024 bytes，SHA-256：`2a96eb96079ad8cb6edc6e7bac2d692b5a06b940c2f93a60b4c562ae01f80b7a`。ZIP SHA-256：`cba18b0480eef702f7b109a549ed66bb92e595bd29ecc360873e125dbcca9636`。
- 六次 fishing 仍是離線入口，手機的回復缺珠停止條件及單次交換執行器未改接；三光三心耐久未啟用。真機等待／交換／放手與多人同步未驗證，`device_verified=false`。CI 保持手動；舊交付不覆寫。
- 包內文件保留建置時快照，完成狀態與一處歷史原始碼連結勘誤在 verification/completion.md。來源文件的該連結已更正；本次收尾只提交文件／收據，不重建或改寫 CI 產物及已交付物。

## 2026-11-07：六次交換的武裝回復離線模型，待編譯測試

- 使用者要求「下一步」。新增獨立回復 fishing 規劃／求路／重播入口，最多六次真實交換，保留原有 T／心四等全部目標並補足有效 L；要求每一種轉轉顏色都達標。詳見 [回復撈珠實作與限制](solver-assist-fishing-2026-11-06.md)。
- 按缺色及可犧牲珠枚舉淨庫存，先試較少交換。不同 L 配置共用 8,192 個狀態，最多保留十二案，優先附近可搬珠並保留不同回復屬性。枚舉／選取／時間截斷分開記錄；不涵蓋全部路徑，缺少結果不宣稱盤面無解。
- 庫存、全部候選與最終重播共用一次毫秒預算；每次預留完整轉轉週期、移動、穩定與輸入餘量，總 frames 必須嚴格少於剩餘時間。即使只取路徑片段也先核對全程交換，最後用目前回復資料重建目標並檢查全部轉轉顏色。時間值仍是離線假設，不是原生可執行證據。
- 已寫人工十步連撈五光、鏡像／旋轉／換色、某一色連壞 L、五光加一心、跨屬性回復、目標／珠子身分／時間／封條／狀態上限／取消案例，**尚未執行**。原失敗盤未保留，人工盤與 521 frames 等算式不能當作原盤解答或實測。
- 共用 solver、完整 C++ 案例及形狀引導來源的 GCC C++17 嚴格 syntax-only 檢查通過，差異與文件連結已檢查。未建置產品、跑套件／模擬、派發 CI、升版或打包；前兩批潛覺保存與失敗紀錄也仍待集中驗證。CI 保持手動，`E:/ipa` 既有 0.5.37 交付不變。
- 手機端仍只支援一次撈珠，沒有把六次離線路線交給原生手勢；Session 的回復缺珠停止條件仍在。後續需接逐次等待／交換確認和停止放手，再做真機驗證。三光三心耐久未啟用，未知敵方行動不當作安全。

## 2026-11-06：武裝回復撈珠調查與失敗紀錄保留，待編譯測試

- 使用者已更正 `fishing_for_assist_recovery_test_board`，並確認所指是較早停止、手動處理後才繼續通關的一盤。更新檔只保留三次武裝無效為 0 的後續成功，最後一次為撈心、42 步、執行 3,201 ms；無法還原較早失敗的珠數／回復需求／轉珠時間。不能沿用先前誤提供九 Combo 盤的 19 秒等數值。詳見 [回復 L 撈珠與耐久分析](solver-assist-fishing-2026-11-06.md)。
- 確認回復 L 在求路前只按固定保證珠數分配，缺珠便停止；Session 有 L 候選時也關閉現有撈珠入口。光 T＋獨立光 L 至少需十光，連續補五光要核對五次真實犧牲／取色及時間；手機仍只取一次，雙次離線入口沒有改接，五次執行尚未實作。
- 新增 Session `lastFailedSearch`，保留最近一次失敗的盤面、目標、回復狀態／庫存及時間資料，後續成功／重載設定／通關不抹除；僅本次 Session 記憶體保留。加入當前 HP／最大 HP／狀態與明確未知的消珠後 HP／存活標記，不新增原生讀取。Runtime 複製診斷一併輸出，轉轉缺珠訊息說明尚未嘗試撈珠。
- 使用者補充敵人下一回合可承受時允許三光三心耐久。已核對現有敵人候選與傷害分析仍沒有完整消珠後分支、回血、逐段減傷或換層證據；可朝所有可能分支最壞情況都安全的方式評估，未知維持未知。本批尚未放寬 T／心四／L 或開放耐久自動執行。
- 已補失敗後繼續成功／通關的保留案例、時間／HP 語意及缺珠訊息案例，**尚未執行**。本輪僅來源審查、JSON／語法及差異檢查；與潛覺保存修正合併待下次「編譯測試」，未建置、跑套件、派發 CI、操作裝置或打包，既有 0.5.37 交付不變。

## 2026-11-06：潛覺保存／完整策略選隊修正，待編譯測試

- 使用者回報手動潛覺儲存後看似消失，只剩匯入 JSON 配裝，並確認可能曾儲存／切換完整策略。靜態追查發現隊伍編輯僅更新隊伍庫，完整策略仍保留原配裝；再次「儲存並選用」會按整份快照相等選回／新增原隊伍。修改版未被該路徑刪除，但同名選單不易辨認；下一次入場也會使用原配裝。詳見 [調查與觸發序列](formation-profile-persistence-2026-11-06.md)。
- 這段選隊邏輯自 0.5.6 即存在，23.6.1 遷移及 0.5.37 未修改；有效設定下單純重開會讀回最後選取，沒有版本更新後自動重灌策略的路徑。尚未取得使用者容器檔案，不能宣稱其修改版一定仍在。
- 使用者確認同名 config 後已修正來源：完整策略以本機 `formationID` 記住隊伍；隊伍保存同步相容策略的配裝，策略保存採最新隊伍、保留開場，兩者一起原子寫入設定。每次策略寫入新增 request ID 回執及編輯起點檢查，失敗不發布新設定，舊編輯頁不蓋掉新的配裝。
- 新增／複製策略預設建立獨立配裝；同名既有隊伍保留並加區分，策略可明確選回修改版。舊資料只做無歧義遷移；刪除或更換本體／武裝後須重新選擇相容隊伍。匯出帶更新後配裝、不帶本機連結；8 人活動不接受隊伍連結，匯入保留既有倒數自動開始設定。
- 已補設定交易／JSON 重啟／匯出、舊頁面保存、切換／複製／刪除、同名歧義、容量／多人隔離、Runtime 寫檔失敗及 GUI 選隊案例，**尚未執行**。本輪僅來源審查、差異空白和 JavaScript 語法檢查；未編譯產品、跑套件、派發 CI、操作裝置或打包。Objective-C／UIKit 及完整回歸待下次「編譯測試」，現有 0.5.37 交付不變。

## 2026-11-06：0.5.37-orbs 編譯測試與交付完成

- 使用者明確要求「編譯測試」，合併三批撈珠來源並升版 0.5.37-orbs，詳見 [版本說明](release-0.5.37.md)。[CI 144](https://github.com/hugotang/padcheaper/actions/runs/42230267439) 在來源 8fe243dd6f4aa93e00a74d536eeb8d08240ca6b4 通過完整 solver／model／形狀引導／Session／原生／規劃／規則／設定／策略回歸、iPhoneOS arm64 編譯與嚴格簽章、瀏覽器及四份 iPhone GUI 首次／重啟報告。下列未測段落保留為開發當時狀態。
- 本機 GCC 15.2.0／C++17／O2 的完整 solver／model、內部形狀引導與六組 C 模型回歸通過，包含新雙次取色、條件形狀、重播及時限案例；版本／隊長資料及編隊／隊伍 32／關卡 14 項模型亦通過。本機原始紀錄保留 b99486c 來源，後續只改 Session 測試括號；逐檔核對產品與 C++ 回歸來源未變，沒有把先前量測改標成新執行。
- 匿名九 Combo 原盤在 Windows 800／2000 ms 都回報條件目標未達；珠量有 12 案、保留八案，各搜尋 572,503 候選、到 48 層，621／645 ms、零逾時。保留的 25 步雙交換路線在光色判定下完成光 T＋心四連、首消六 Combo；**尚未找到九 Combo 路線**。
- 同盤 macOS 本輪 800／2000 ms 分別 775／1070 ms、418,545／572,503 候選，方案耗額 8／0 次，搜尋總額耗盡 1／0、整體逾時 0／0，同樣只達首消六 Combo。Windows／macOS 兩次路線都經獨立逐步交換、珠子身分與六色首消 oracle 核對。有限搜尋未解出不代表盤面無解。
- 本機重播先前 7×6 撈光失敗盤：800 ms 只達心四連並逾時，2000 ms 重試找到 48 步、光 T＋心四連與盤內連鎖合計 10 Combo，1993 ms；獨立六色序 oracle 與公開重播評估一致。這是一次電腦端量測，不代表 iPhone 搜尋耗時或真機交換驗證。
- [CI 143](https://github.com/hugotang/padcheaper/actions/runs/42229693521) 的 macOS solver／原生測試通過後，新增 Session 案例因少一個右括號編譯失敗；8fe243d 修正測試語法後重新跑完整 CI，產品來源未改，沒有關閉或降低測試要求。原失敗輸出附入交付。
- PAD 23.6.1／107553 原始 IPA 的 456 組指紋、UUID、bytes／hash 全數吻合；Android arm64-v8a／x86_64 共用核心以 NDK 27／API 26／Clang 18.0.1 編譯通過，未重建 APK 或執行 Android 裝置／ABI runtime 測試。
- 已檢視瀏覽器窄螢幕與 iPhone 模擬器截圖。新交付為 E:/ipa/PADCheaper-0.5.37-orbs 及同名 ZIP；367 份檔案雜湊、ZIP CRC／368 個檔案逐份比對通過。dylib 10,699,408 bytes，SHA-256：94f25a5d7ef179bb0f738a6d0dac1c3f1f95b4f3fcbc1d3fddc0a95b8911a9af。完整 [驗證收據](../research/verification-0.5.37.json) 與交付 verification/ 保存測試、原盤量測、截圖及失敗紀錄。
- 雙次取色入口仍只用於離線模型，沒有 Session／原生手勢呼叫者；手機端維持單次撈珠。原生等待／交換／放手與多人同步未驗證，device_verified=false。資料更新調查維持擱置，CI 保持手動觸發，既有 E:/ipa 交付不變。包內文件保留建置時快照，完成紀錄另在 verification/completion.md；本次收尾只提交文件／收據，不重建或改寫已交付物。

## 2026-11-06：雙次取色與判定色序離線模型，待編譯測試

- 使用者要求「下一步」，新增獨立 `PHOrbTimedFishingRoute`／求路入口：枚舉零至兩次真實扣加交換，最多保留八案，再做有步數／beam／同一總時限的搜尋與完整重播。只評估明列的消除判定色；全色序的既有 Session／執行器沒有改接這些結果。詳見 [離線模型、原生證據與待驗證](solver-fishing-2026-11-06.md)。
- 已讀原版 23.6.1 的轉轉更新、交換動畫、輸入放手與匹配前等待，發現放手後仍可能因動畫延遲到下一時點才匹配。現有全盤 settled 不足以支援持珠中的最後時序校驗；尚未建立可執行窗口。沒有 reader／native 修改、裝置操作或放寬多人限制。
- 新增每次取色／最後選色的一圈等待與移動、穩定、輸入餘量算式；這只是明確假設下的離線估算，不能證明真機可行。搜尋預留最終重播額度，區分方案耗額／總搜尋耗額／整體逾時及已驗證色罩，未完成珠量檢查不誤報缺珠。
- 補原盤必要雙交換、可手算的四步雙取色、獨立消除 oracle、條件 T／全色序差異、重播錯誤與限制／取消／時間案例，並寫好匿名原盤 800／2000 ms probe，**尚未執行**。四份 C++ 來源的 GCC C++17 `-fsyntax-only -Wall -Wextra -Werror` 通過；首輪新增案例函式名誤植已修正。沒有產生二進位，原盤九 Combo 仍未取得搜尋成功證據。
- **本批未跑測試或模擬、未建置產品、派發 CI 或打包**。與前兩批撈珠源碼一起等明確「編譯測試」；iOS／core／Android 均需驗證新共用來源，既有版本與交付保持。原生最後色序控制仍待下一階段研究及裝置驗證。

## 2026-11-06：單次撈珠選色與珠量檢查，待編譯測試

- 使用者要求擱置資料更新調查，回到 `final_board` 的 fishing 優化。此盤光 T＋心四連＋首消 9 Combo，普通／撈光／撈心均在珠量階段拒絕，0 候選／0 pass／0 ms；與前批 7×6 的撈光逾時不同。匿名珠數分析顯示，單顆交換且全部放手相位達標的 Combo 上限最多 8，不能增加時間或減低目標宣稱修復。詳見 [分析與來源修改](solver-fishing-2026-11-06.md)。
- 共用 solver 的去重與布局 key 區分尚未／已用掉撈珠入口；普通 key 保持原值。新增單顆交換必要檢查，扣除留回轉轉的珠，要求同一犧牲色跨全部相位通過所有目標，保留普通不取色分支。Combo 選色涵蓋整份色表，先排除庫存不足再排序最多兩色，補上原本純 Combo 沒有 colors mask、混合目標漏看水／暗的缺口。
- Session 在普通搜尋失敗後於 worker 規劃選色，`fishingPlan` 分開記錄庫存拒絕及兩色限制，不虛增 `candidateAttempts`。前批候選保留／逾時重試繼續套用；完整重播、安全、單人與時間限制維持，沒有擴大實際取色次數或加入放手相位控制。新必要檢查及保留不同狀態有成本，成功率／耗時尚未量測。
- 已補匿名九 Combo 六色上限、純 Combo、受限色表、交換衝突、普通分支及不同入口歷史的回歸案例，並同步 Session 失敗／預覽診斷案例，**尚未執行**。solver、完整 C++ 案例及內部引導來源的 GCC `-fsyntax-only` 通過；Objective-C++ Session 尚待 macOS 驗證。
- **本批未建置產品、跑測試、dispatch CI、操作裝置或打包**。與前批撈珠重試合併待明確「編譯測試」；共用 core／Android 也需重新驗證，舊 CI 與 0.5.36 不能代表本批通過。CI 手動觸發，版本及 `E:/ipa` 已交付物不變。

## 2026-11-06：重開後反覆下載資料調查，依使用者回報擱置

- 使用者後續表示其他玩家亦回報此 app 問題，要求先擱置。本調查已停止，下列原生保存行為與當時未確認的因果分析保留為歷史，不再安排對照、追加診斷或修改產品。

- 使用者回報載入 tweak 更新完資料後，下次重開仍下載約 25 MB；LiveContainer 停用整個 tweak 並清理除 `048.bin` 以外的 bin 後正常，再載入 tweak 又復發。當時至少一項 Skin／BGM／徽章解鎖開啟，尚未逐項隔離；這是首次帶著 tweak 跨遊戲版本更新，沒有舊版同類對照。詳見 [調查與待驗證步驟](data-update-investigation-2026-11-06.md)。
- 靜態確認三份解鎖擁有位圖與本地隊伍選擇可被原生 writer 保存至 `data056.bin`。目前來源未找到直接操作 Documents bin 或修改資源下載內容的 hook；GET 下載在 save_decks 攔截器直接放行。記憶體變更可保存，不等於 checksum／格式損壞。
- 原生資源檢查依 `data031`／`032` 清單、`mon2/` 檔案大小／時間及 catalog 版本；已查解鎖地址不與其重疊，也沒有確認 descriptor flags 被寫回資源檔。一般資源更新在登入前，而解鎖已要求登入成功；不能僅新增「登入後才啟用」就宣稱修復。另確認部分原生保存路徑不回報實際寫檔／mtime 失敗，但裝置是否發生此情況仍未知。
- 當時建議同容器、保留檔案及逐項解鎖對照，現依要求擱置。**未實作診斷或修復、未操作裝置、未跑測試、未建置／派發 CI／打包**。之前撈珠來源修正仍待編譯測試，既有交付不變。

## 2026-11-06：撈珠逾時重試與失敗診斷修正，待編譯測試

- 使用者提供 `log/uryu_t_board_fail_1.txt` 並要求先修正。0.5.36 的失敗盤面為 7×6、光 T＋心四連、固定光珠 4 顆及一格六色轉轉。普通搜尋立即返回缺珠；撈光珠已搜尋 800 ms／60,558 個候選、最深 16 步後逾時未達標；撈心珠仍缺光而未進入搜尋。選中候選卻保留最初的缺珠／0 ms，沒有呈現真正的撈珠嘗試。本段只保留匿名摘要，不把私人原始 log 納入來源。
- 每種撈珠顏色的初次搜尋，若有保留路徑且 `GoalsUnmet`／`Unsafe` 明確逾時，沿用單人重試條件追加一次 2000 ms 搜尋。已完成、無候選、取消、多人及武裝回復多候選不取得重試；原有最多兩種取色、步數、等待完整轉轉週期及執行時間限制不變。這會增加失敗盤面的求路等待時間，尚不能保證本次光 T 盤面可解。
- 未達標的撈珠路徑可成為診斷候選，優先保留安全及達成較多目標者，同進度保留較後嘗試；後續缺珠／無候選不蓋掉已有路徑的結果。選中路徑、狀態、索引與完整 options 同步，繼續經過重播與既有 `goalsMet && hazardsSafe` 執行門檻。Auto／轉一次的失敗結果仍停止，手動預覽不可執行未達標路徑。
- 每個 attempt 區分要求撈珠及候選實際是否進入轉轉；只有有保留路徑時才記錄 path、逐項 goalHits、安全與達標結果。主訊息列出未完成目標與撈珠重試次數，保留選中候選預算／統計及全程總數，較差重試不會掩蓋原有較佳候選。
- 補入可控制 solver 回傳的逾時／重試／取消／選擇案例，以及限制可走格子的 Session 失敗預覽與停止案例，**尚未執行**。待下次明確「編譯測試」執行完整 Session／solver 回歸及 iPhoneOS 建置，再用本次盤面驗證結果及耗時；真機等待顏色、讀盤變更後取消、停止放手仍需裝置確認。
- C++17 `-Wall -Wextra -Werror -fsyntax-only` 已核對新 helper 的模板實例及回歸案例中的純 C++ policy 部分，未產生二進位或執行案例；差異空白及獨立來源審查完成。Objective-C++ Session 與完整案例仍待 macOS 編譯驗證。
- **本批未建置產品、未執行測試、未 dispatch CI、未操作裝置或打包**；0.5.36 的已通過結果不驗證這些新來源。版本號及 `E:/ipa` 已交付檔保持原樣，CI 維持手動觸發。

## 2026-11-06：0.5.36-orbs 編譯測試及交付完成

- 使用者明確要求「編譯測試 iOS 的」，本輪合併 PAD 23.6.1／107553 位址、舊資料相容、五色補搜／Session 統計及普通形狀 recovery，交付 0.5.36-orbs。詳見 [版本說明](release-0.5.36.md) 及 [交付驗證紀錄](../research/verification-0.5.36.json)。
- 建置前同步原生技能測試的四個貫通欄位，以及不可消／轉轉 duration，使用新版生成常數；原有案例的地址落後於來源。版本描述、測試及包內文件連結同批提交為 `063f51a22c9c3e61a70681ac4e227f4ab5b333d1`，下列來源批次的「未編譯」保留為當時紀錄。
- Windows GCC 15.2.0／C++17／O2 的完整 solver、shape guidance、六組 C 模型，以及版本資料 7／隊長資料 11 個案例、編隊模型、隊伍 32／關卡 14 個檢查全部通過。三個五色案例皆 5／5 色，40／38／43 步，171／172／197 ms、兩個 pass、零 backtrack／deadline；這是電腦端功能結果，不換算成手機耗時。
- [CI 42188317616／142](https://github.com/hugotang/padcheaper/actions/runs/42188317616) 一次全部通過，job 用時 24 分 04 秒：Xcode 26.6、完整 macOS 原生／Session／solver／設定／策略及編隊回歸、iPhoneOS arm64 編譯與嚴格簽章、瀏覽器及四輪 iPhone Scene／legacy 首次與重開。macOS 五色三變體同樣 5／5 色且未逾時。四份 GUI 報告均 `phase=done`、`success=1`、零失敗，四份 status 皆顯示 0.5.36-orbs；另檢視窄螢幕編隊、輸入、關卡對比、載入介面、舊策略與 8 人盤面截圖。
- 直接從 23.6.1 IPA 解出 executable，重新核對本次 commit 的 PAD 17／Battle 35／Orb 404 共 456 組指紋，全數一致。artifact 中三份 target 與 Git 來源逐 byte 相同，舊三份 target 亦保持原樣。UUID、版本、來源、release 副本及 dylib 雜湊一致；本機證據在 `build/verify-0.5.36/`，交付包附本次紀錄。
- 已交付 `E:/ipa/PADCheaper-0.5.36-orbs` 及同名 ZIP（62,892,338 bytes）。dylib 10,660,128 bytes，SHA-256 `7ac97cf060d17e70f32a2d72c1f08fa7e04442c3e3502a9fa2b3eaeabb32a83a`；ZIP SHA-256 `4606ea102191c622b547e171e7d3329961db3269059829c504e658ddd06dd6f8`。345 份內容雜湊、ZIP 346 個項目的 CRC 與逐檔內容全部核對通過，既有交付不變。
- 包內文件保留建置時快照，最終結果以 verification.json／本次 CI log 為準；此後僅補完成紀錄，不變更已測來源或交付檔。`device_verified=false`：新版登入、讀盤、技能、單人換隊、停止後放手及 8 人同步仍需真機驗證。CI 仍只有手動觸發，本輪未操作實際遊戲裝置。

## 2026-11-06：iOS 23.6.1 地址遷移與舊資料相容，來源完成、待編譯測試

- 已完成 iOS 23.6.0／106878 → 23.6.1／107553 的三份地址表與來源整合，詳見 [地址遷移與資料相容性](address-update-23.6.1.md) 及 [靜態證據](../research/address-update-23.6.1.json)。新版 UUID 為 `38A9F704-C562-3BDD-B510-2112DAC084B0`；PAD 17／Battle 35／Orb 404 共 456 組指紋與原版 bytes／SHA-256 全部吻合。304 組完整函式匯出核對覆蓋與 bytes，237 項欄位／全域位址中 139 項改變，100 項小欄位具基底／寬度或局部資料流證據；118 組 callee 未遞迴認證，不能推論所有原生行為不變。
- Save、GameMain、輸入／隊伍 storage、save 欄位與部分 impl 欄位分別移動，未套用固定差值；原生隊伍 stride 改為 `0x6d88`，隊員 pool `0xb11f0`／stride `0x5f0` 保持不變。補齊 API／network、徽章、timer、動畫與貫通的生成常數，荊棘說明欄與正式欄位一致；build／test／GUI 選用新版表。原生徽章條件改用有效 kind，reader 繼續讀原生有效結果。
- `PHDataTarget.h` 只對 schema-1 資料接受當前 target 及確切的舊版 `jp.gungho.pad-ios-23.6.0-106878`。策略／整包計畫保留完整欄位與內容校驗；帳號只沿用九數字語意記錄，要求同一 player、bank／index／count、五卡片加 extra 身分及現有 epoch／功能／資源／回讀檢查。舊原生地址、未知版本、Android target 及其他 schema 不因這次相容而放行。
- 九份範本保留舊 target 來源；新匯出／新保存帳號用當前 target，離線關卡報告保留原來源版本。遊戲 runtime 的版本／build／UUID／指令 guards 仍只接受當前版本，既有單人／8 人授權邊界不變。
- 已新增舊資料、九份範本、錯誤 target／schema／型別／範圍、重複 ID、bank count 與 extra 身分不符的案例，**尚未執行**。待明確「編譯測試」後完整跑原生／Session／solver／設定／編隊回歸、iPhoneOS／GUI 與生成資料一致性；新版登入、回復、讀盤、技能及多人同步仍需裝置驗證。這些新來源不能引用舊 CI、舊版交付或先前 solver 測試當作通過。
- 已完成三份地址標頭／編輯器來源生成、Python／GUI 內嵌 Python AST、三份 JavaScript syntax-only、三個 shell 入口 `-n`、JSON 重複鍵／跨表欄位、九份範本原 target、相容 helper 引用位置、差異空白及新說明連結檢查。受檢舊位址常數無來源殘留；Objective-C／Objective-C++ 尚未做型別或編譯驗證。舊 target 文件保留，未升 dylib 版本；未來交付來源已接上本次說明與證據，但尚未產生新包。
- **本輪未編譯、未跑測試套件、未 dispatch CI、未安裝裝置及未打包**。CI 仍只有手動觸發；`E:/ipa` 既有交付不變。下面各批紀錄保留其當時狀態。

## 2026-11-06：Android 盤面局部研究與預覽來源，待編譯測試

- 使用者繼續分批開發，Android 以已保存程式擷取核對尺寸、impl／索引表／物件池、原始色碼與動作欄位；`block+0x12` 已確認為動作／狀態，不能當作色碼。新增離線布局解讀與普通六色純資料預覽來源，raw native 與 solver 正規化資料尚未橋接，詳見 [Android 盤面布局研究](../../android/docs/board-layout-2026-11-06.md)。
- 本輪沒有 live 擷取、裝置操作、新產品建置、測試套件執行、CI 或打包。兩層新 C++ 來源及案例的 Windows GCC、NDK 27 arm64／x86_64 syntax-only 通過，案例仍待跑；iOS／共用 solver 產品來源未因本批 Android 接口修改，既有測試不驗證新接口。live 全域／phase／受保護資料、逐格畫面及 JNI／UI 尚待驗證，Android 能力旗標仍 false，`E:/ipa` 既有交付不變。

## 2026-11-06：形狀補搜優化，本機編譯與模擬通過

- 使用者繼續授權本機優化與編譯模擬，不打包、不派發 CI。共用 solver 的普通形狀 recovery 改用供珠距離／缺格兩種引導，saved frontier 採缺格引導；只套用無轉轉、非撈珠、非活動情況。主搜尋排序、既有形狀 2／3 時限分配、pass／beam／步數／總時限上限保留，跨 pass 最佳候選按主搜尋尺度比較。重新評分有成本，`evaluationCalls` 可以大於 `evaluated`，詳見 [形狀補搜修正與驗證](solver-shape-recovery-2026-11-06.md)。
- 原 828 盤於 48 步／beam 128／120 ms 的七個漏解全部補出，821／828 → 828／828，零 deadline、單盤最大 55 ms；此 48 步壓力設定不是產品 Fast。先生成、未參考 solver 結果的新 360 盤在相同設定由 358／360 → 359／360；心 T＋十字仍未解且 deadline，另有暗 L＋T 已達標但 deadline，不能宣稱耗時全面不退步。
- Thorough 48／512／800 的兩批共 1,188／1,188 全部達標、零 deadline，獨立 oracle 核對通過；原 648 盤固定起點也全過。Fast／Balanced 僅在 witness 不超過 24／32 步的 45／306 盤子集通過，這些子集不能另計獨立盤數。七個漏解另以窄 beam 重跑三輪，21／21 達標、零 deadline。最終 Windows 入口的 8P model、完整 solver（含七例）、內部引導分數測試，以及 core CMake／CTest 2／2 全過；五色三變體仍找到 5／5。以上是構造資料及本機測試，不能當作實戰成功率。
- 本批產品 solver 來源已修改並在 Windows 驗證；Objective-C++ Session、iPhoneOS dylib、Android APK／ABI 與手機／多人同步仍未驗證。本輪沒有 CI、打包、裝置操作或變更 `E:/ipa`。以下「產品來源未改」及「待編譯測試」保留為各批當時狀態，最新共用 C／C++ 驗證以本節為準。

## 2026-11-06：形狀本機模擬完成，產品來源未改

- 使用者明確授權本機編譯模擬，不打包、不派發 CI。共用來源 `084f2c7` 的 Windows model／solver 整套回歸通過；五色三變體實際找到 5／5，40／38／43 步、173／160／179 ms。Objective-C++ Session、macOS／真機仍未驗證，不能用此結果涵蓋上批 Session 修改。
- 新增 828 個可重播已知解構造盤面：48 步／beam 512／800 ms 全過；648 個混合／雙形狀加固定起點也全過。窄 beam 隔離測試（48／128／120，非 Fast）有 7 個未逾時漏解，增加時間至 2000 ms 仍同路徑、同搜尋量；較寬候選或允許斜移皆解出。產品 Fast／Balanced 僅在 witness 分別不超過 24／32 步的 45／306 盤子集驗證通過。
- 已確認普通單條形狀 recovery 可重複完整搜尋；同色雙形狀前六布局與貪心也有評分不足。但暫存副本改成最佳相容子集仍未改善漏解，**沒有改產品演算法**。詳見 [形狀模擬報告](solver-shapes-2026-11-06.md) 與可重跑研究工具／資料。構造資料不代表實戰成功率。
- 本輪沒有 CI、打包、裝置操作或變更 `E:/ipa`。以下五色「待驗證」為當時歷史；共用 C/C++ 的本機驗證以上述新結果為準，Session／裝置待驗證繼續保留。

## 2026-11-06：五色求路補搜與逐次統計，待編譯測試

- 使用者要求回到 solver，分析 `log/five_color_fail_log_1.txt` 並優化。0.5.35 的 6×5／斜移／48 步／beam 512、`colors=31,count=5` 候選只有四個攻擊色、缺暗；113 ms／800 ms 後又用 77 ms／2000 ms 重試，總 191 ms，但所選候選 `deadline=false`、一個 pass、零 backtrack。只保留匿名盤面與統計摘要，詳見 [五色求路分析](solver-colors-2026-11-06.md)。
- 原純多色目標未使用 recovery／多樣性保留，二缺一的 NearColor 不區分補珠距離。來源新增無轉轉、非撈珠、非活動盤面的普通 colors（可加 Combo）專用距離引導、缺色／布局多樣性與最多一次 recovery／兩份淘汰 frontier；明確要求 `!board.spinnerMask && fishCell < 0`，所有轉轉都排除。普通無荊棘最多四輪，有荊棘時既有 no-contact 可能是第五輪，不新增其他 pass。主搜尋保留原排序、完整 beam／deadline，只使用剩餘時間補搜，不把顏色當 shape；距離表預處理、逐候選時鐘檢查及淘汰候選尾部排序仍有成本，不能宣稱效能不變。最終五色交集、安全、取消、48 步／512／800 ms 原額度不放寬。
- Session 只對有保留候選且明確逾時的 `GoalsUnmet`／`Unsafe` 單人失敗延長重試；未逾時的完整搜尋不再重做。診斷分開記錄每個 attempt、選中 attempt、總統計與實際預算／wall elapsed，缺少候選統計時標示不完整。原 NearColor／主搜尋首消提示保持原樣，只有新增 ColorGuidance 的已達顏色依首消限定選用 firstColors。
- 已新增匿名原盤面、攻擊色重新編號、左右鏡像與獨立 oracle、語意／限制及 Session 統計案例，**尚未執行，不能宣稱已找到五色路徑**。下次需完整跨平台 solver／iOS Session 回歸、三變體驗收、耗時與既有模式回歸及真機核對。
- GCC C++17 `-Wall -Wextra -Werror -fsyntax-only` 對 Solver.cpp、完整 orb_solver_tests.cpp 與新 policy header 均 exit 0；僅語法檢查，未產生二進位或執行測試。Objective-C++ Session 仍待下次明確「編譯測試」於 macOS 驗證。
- **本輪尚未建置產品、跑測試套件、派發 CI 或打包**。共用 solver 新來源尚未建置；先前 iOS 0.5.35／Android 0.1.1 通過結果不驗證本批，`E:/ipa` 既有交付不變，CI 仍只有手動觸發。

## 2026-11-06：Android 0.1.1-probe 編譯測試及交付完成

- 使用者明確要求「編譯測試」，合併 Android 第四批固定程式區段擷取與第五批離線分析。雙 ABI APK、Java 13 個案例、Python 27 個案例、模擬器 x86_64 兩個原生測試執行檔及 Windows GCC 15.2.0／`-O2` 共用求路器回歸全部通過；版本 0.1.1-probe／versionCode 2，詳見 [Android 驗證紀錄](../../android/docs/release-0.1.1-probe.md)。
- 已在 emulator-5568 安裝並成功擷取接入診斷、固定不可寫程式區段及匯出。APK SHA-256 `359bd6d5a1ac7aee8638ee8f40e13b8a872acc92b6b03240dac131b2a4f74834`，產品指紋 `08a5f75987f833921fac55b14b83cb88c683648d628badcb3ca01d9cb7151dcc`；17,295,152-byte 擷取 SHA-256 `43d41b01f7252f269bb3f9728688c12a6c0889a3bb51b71d09f0a81a09248109`，來源／程序／payload 核對一致。
- 離線分析使用封存的最終裝置時鐘重驗成功，與原版對應區段有 12,457,407 bytes／3,443 頁不同。這是研究候選，Android 盤面、讀盤與操作仍未接通，全部能力／完整裝置驗證旗標維持 false。
- IDA AArch64 raw 匯入的完整 hash／範圍核對通過；初始自動 CODE／函式標記已移除，最終資料庫為單一唯讀 DATA／unknown，未補入 RW／BSS。開始前取消、返回前景與完整重開、三次一致擷取及第四次容量拒絕通過；嚴格一秒時效、重開未擷取及容量失敗的電腦端結果均不接受 binary。
- 本輪驗證與 0.1.1-probe 交付完成，來源 `8b36733a135e869fbcaa565033eb93a2c402a066`、117 份產品輸入與 APK 指紋吻合。`E:/ipa/PADCheaper-Android-0.1.1-probe` 及同名 ZIP 的 70 份檔案校驗／71 項 ZIP CRC 與逐檔 hash 全部通過；ZIP 673,978 bytes，SHA-256 `7843b72567a859f0a1b1b4bdc0eff6be345534f1c3a8008b2de01f25f7baef82`，詳見 [交付收據](../../android/research/verification-0.1.1-probe.json)。包內文件保持封裝前快照，本段為交付後補記。
- 裝置保留三份已匯出檔案、容量已滿，未清理。擷取途中背景中斷、程序內 Activity 重建及實際保存 I/O 故障尚未裝機實測，不能用上述成功及容量拒絕取代。iOS 產品來源與手動 CI 不變，`E:/ipa` 既有交付檔不修改。以下第四、五批的「待編譯測試」段落保留為開發當時歷史狀態。

## 2026-11-06：Android 第五批離線核對與分析，待編譯測試

- 使用者要求「繼續」，補上程式擷取後的離線來源／時效／hash 核對、位元組差異與原版 section metadata，以及不補齊未擷取區域的 raw IDA 匯入規格。Collector 保存最終實際裝置時鐘供離線重驗，詳見 [分析說明](../../android/docs/runtime-code-analysis.md)。
- 本批僅電腦端 Python 工具、案例與文件，iOS／Android 產品來源不變。沒有執行工具、案例、建置或裝置操作，第四批的產品來源仍未編譯；盤面與操作尚未接通，既有交付不變。
- 新增九組分析與兩組 collector 最終時鐘案例，尚未執行。七份 Python AST、JSON／28 個文件連結、原版 ELF metadata 及差異檢查完成；這些靜態結果不代表實際擷取或 IDA 匯入成功。

## 2026-11-06：Android 第四批程式區段擷取，待編譯測試

- 使用者要求「繼續」，新增固定不可寫程式區段的明確手動擷取、雙次內容／映射核對、前景／程序／時限及成對匯出，為 IDA 定位 Android 只讀盤面準備證據。詳見 [Android 開發紀錄](../../android/docs/development.md) 與 [擷取說明](../../android/docs/runtime-code-capture.md)。
- 本批尚未編譯、跑測試、安裝或取得 runtime code；新增案例不代表已通過。只讀查詢時 PAD 主程序未執行，沒有啟動或停止遊戲。盤面 layout／操作旗標仍為 false；既有 0.1.0-probe 驗證與交付不涵蓋本批，iOS 產品來源與手動 CI 不變。
- 已完成 Java parse／type analysis、兩種 ABI 的 C++ syntax-only、Python AST、JSON／文件連結、原版 512-byte metadata 與差異檢查。這些是靜態檢查，尚未產生或交付新 APK。

## 2026-11-06：Android 0.1.0-probe 接入編譯測試完成

- 延續使用者明確的 Android「編譯測試」與中斷聊天；雙 ABI APK、Java 12 個案例、Python 7 個案例、Windows 共用求路器回歸及模擬器 x86_64 原生解析器均通過。最後產品來源、APK、首次擷取／返回前景／完整重開三份紀錄一致，詳見 [Android 版本驗證紀錄](../../android/docs/release-0.1.0-probe.md)。
- 裝機修正有限 header 讀取令程序退出的問題，改以 `process_vm_readv` 讀取已核對範圍的 20 bytes；擷取工具補上同名子程序樹辨識。這些修正已包含在最後通過的 APK 及測試中。本次接續只整理文件、身分證據及交付，沒有未測的新產品來源。
- LSPosed 日服 PAD 入口、x86_64 payload、約 30 fps callback 與前背景／完整重開已驗證。Android 盤面 layout、讀盤及操作仍未接通，arm64 真機、兩種渲染方式分別驗證及完整生命週期／隔離回歸仍待進行；所有功能／完整裝置驗證旗標維持 false。首次 GCC `-O3` 警告仍列限制，通過配置為 `-O2`。
- iOS 產品來源、手動 CI 與 0.5.35 既有交付檔不變。以下 Android 三批未建置描述保留為歷史狀態。
- Android 來源已保存為 `5c61e85f52de885f9ea43a1b6119e7af44aea5f9`；114 份產品輸入、APK 及目前安裝檔吻合。新交付 `E:/ipa/PADCheaper-Android-0.1.0-probe` 與同名 ZIP 已完成 40 份校驗及 41 項 ZIP 逐檔／CRC 核對，詳見 [交付收據](../../android/research/verification-0.1.0-probe.json)。此後只補文件，不重新建置或修改已交付包。

## 2026-11-06：Android root 接入第一批，當時待編譯測試

- 使用者要求開始 Android 版，指定 emulator-5568／KernelSU。已核對現有 Zygisk Next／LSPosed API 102 及 x86_64 → Houdini arm64 遊戲環境；採 LSPosed Java 入口加獨立 JNI／C++ 診斷。詳見 [Android 開發紀錄](../../android/docs/development.md)。
- 新增 Android 原型與 core CMake 入口，直接引用現有求路器來源。iOS 產品源碼、工作流程與 0.5.35 交付物不變。本輪沒有新建置／測試／安裝，Android live board／技能／輸入尚未接通，舊 iOS CI 不作為 Android 驗證。
- Android 主程式與測試案例已完成 Java 靜態型別分析、兩種 ABI 的 C++ syntax-only、JSON／XML／連結／wrapper 雜湊及差異檢查，未產生產品二進位或執行案例。Activity 重建、衍生程序、原生載入與 API 102／SDK 36 的完整建置相容性仍待集中驗證。
- 使用者「繼續」的第二批已核對 OpenGL／Vulkan 共用的 Java frame caller，新增精確 caller 的內聯處理、過期影格／新世代診斷、成功及失敗紀錄 schema 2，以及實際 payload ELF 架構核對。Java 主程式／案例型別與研究證據格式檢查完成；仍未編譯、跑測試或安裝，與第一批合併待驗證，沒有變更 iOS 來源或交付物。
- 第三批新增建置來源識別、schema 3 的程序／boot／載入 payload 身分，以及核對指定 APK／目前程序的只讀擷取工具。Java 型別、Python AST、Groovy 語法與文件／設定檢查完成；新增案例未執行，Gradle task／APK assets 未建置，三批一起待集中「編譯測試」。

## 2026-11-06：0.5.35-orbs 編譯測試及交付完成

- 使用者明確要求「編譯測試」，本輪合併 Assist 無效單人換隊及三批可維護性變更。release.json 升至 0.5.35-orbs，新增 [版本說明](release-0.5.35.md)；0.5.34 交付檔保持不變。
- Windows 求路器／8 人模型與 release metadata 的 6 個測試已通過。本機首次啟動因 MSYS2 工具不在 PATH 而未進入編譯，補入工具路徑後成功，不涉及產品源碼修正。
- 目標／版本／編輯器／隊長資料生成、leader catalog、編隊／隊伍／關卡 JavaScript 回歸，以及 input／battle／preset／badge／timer 的 C 模型測試通過。輸出保存於 build/verify-0.5.35，交付時附上。
- [CI 42063773816／141](https://github.com/hugotang/padcheaper/actions/runs/42063773816) 一次全部通過，用時 25 分 52 秒；來源 `bb7062b70d4c9d7762a0702d17afc41f73545de7`。涵蓋完整 macOS 原生／Session／模型／設定回歸、iPhoneOS arm64 編譯及嚴格簽章、編隊瀏覽器、四輪 iPhone Scene／legacy 初次與重開。下方各批「尚未執行」描述是當時的歷史狀態，最終本版結果以本節與 verification.json 為準。
- 原版 PAD 23.6.0／106878 的 35 組 Battle 與 404 組 Orb 指紋全部吻合，包含新增 Assist 禁用位置；目標檔雜湊與逐項结果已保存。四份 GUI 報告皆 `phase=done`、`success=1`、零失敗，四份 status 的 dylibVersion 皆為 0.5.35-orbs；另檢視策略開關、Auto 盤面、窄螢幕與鍵盤狀態截圖。
- 已交付 `E:/ipa/PADCheaper-0.5.35-orbs` 與同名 ZIP（62,392,536 bytes）。dylib 10,658,432 bytes，SHA-256 `eb19f8c8bff91d5a4bef599678c42b19b1d704c2e1789c6e4501bfb9a757617c`；ZIP SHA-256 `ccc3505c3c5f0eb5fe475421bedf801489f21417e894d583be6200b84c3b6613`。交付工具與独立核對確認來源／版本／build-info／SHA256SUMS 一致，326 份內容校驗全部通過，ZIP 327 個項目與交付目錄逐檔相同且 CRC 完整。
- 包內附完整 CI log、四份 iPhone GUI 報告／截圖、本地回歸、生成器及原版指紋核對。包內 development／release 文件保留建置時快照，最終結果以包內 verification.json 為準；本次後續提交只補完成紀錄，不變更二進位來源或已交付包。
- `device_verified=false`。Assist 無效實際入場、變身／技能、停止後放手與多人同步仍待真機驗證。CI 維持 workflow_dispatch，不啟用 push／PR 自動建置。

## 2026-11-06：可維護性第三批——診斷輸出與版本資料，待編譯測試

- 使用者要求「繼續」。新增 [診斷輸出與版本資料](diagnostics-release.md)：`PHOrbDiagnosticPresentation.inc` 集中無 engine 呼叫的 trace／說明 helpers；`PHOrbSessionDiagnostics.inc` 集中 snapshot、搜尋／執行歷史與 8 人進度輸出。三處讀取失敗／改盤等待改用共用 `ReadIssueTrace`，保留原因、capture-time 狀態、原有 JSON 欄位及選擇性 multiplayer detail；歷史上限與 UI gate 判斷未改。
- 新增 `ios/release.json` 與 `release_metadata.py`，版本顯示、build-info 與 CI 摘要共用資料。既有 82 個功能欄位全部保留，另補三批可維護性描述；修正已過時的圖形邊界、浮動 UI、8 人倒數／遠端退出及 B6 得分等待回合／B3 排序權重文字。CI 不再重複輸出歷代能力描述或以固定文案宣稱測試通過。
- build／test／GUI 入口生成同一版本標頭，GUI probe 補 generated include 路徑。build-info 記錄實際傳入編譯器的最低 iOS；artifact 保存 release.json 副本。交付工具核對副本與 build-info，並同時核對 build-info／SHA256SUMS／實際 dylib 雜湊；舊包相容與已交付目錄不可覆寫限制保留。版本號仍為 0.5.34-orbs，沒有以本輪源碼變更冒充已交付版本。
- 新增 `release_metadata_tests.py` 及 `orb_diagnostics_session_tests.inc`，接入既有手動 macOS 測試入口。涵蓋版本／特徵保留欄位、最低 iOS 覆寫、artifact 快照一致性、讀取失敗／改盤診斷、JSON 序列化及 snapshot 不增加原生讀取或操作。**案例僅已寫入，尚未執行。**
- 靜態檢查：74 個既有方法／helper 中 72 個搬移前後 token 相同，另外兩個只把三處 `_lastReadIssue` 組裝改成共用入口；原有三組欄位集合核對保留。Python AST、release JSON 重複鍵／引用、workflow YAML、shell `-n` 與 7 份 C 系列原始碼的括號／include 檢查完成；版本 header 已生成。Objective-C++ 型別、實際建置／metadata finalization／交付仍待驗證。
- **未編譯、未跑測試、未 dispatch CI、未升版或打包。** 前兩批共用隊員狀態、Assist 無效換隊、Auto 生命週期與本批一起列入下次「編譯測試」；CI 仍只接受 workflow_dispatch，GUI 仍為四輪 iPhone，`E:/ipa` 交付檔未變更。

## 2026-11-05：可維護性第二批——Auto 狀態與生命週期，待編譯測試

- 使用者要求「下一步」，接續第一批共用隊員狀態整理。新增 [Auto 執行狀態與生命週期](auto-session-state.md)：`PHOrbSessionState.h` 定義 19 個明確 phase，對外仍輸出原有文字；`PHOrbAutoRunState` 用單一模式取代 `_automatic`／`_eightAutomatic`，集中身分、計數、等待時間與消除證據。
- 新增 `PHOrbAutoLifecycle.inc`，集中啟停、前背景中斷、等待盤面與倒數啟動；`PHOrbAutomationSession.inc` 收納單人策略綁定、規則／開場／回合推進及原生幀技能派發。Session 主檔保留求路、預覽、輸入所有權、放手及快照；`.inc` 仍屬同一 implementation，未引入額外執行緒或非同步切換。
- 明確區分單人重新開始、新 8 人場次與同場接續：Stop 保留已確認證據，只撤銷執行模式與 engine 資格。8 人倒數使用紀錄獨立於 run，設定重載與 Stop 不重置；原生 arm 拒絕亦不會觸發同場自動重試。取消後的放手仍可執行，重複前背景通知保留原停止原因。單人／多人限制與逐次來源、操作窗口校驗維持。
- 新增純模型 `orb_session_state_model_tests.inc` 及 `orb_auto_lifecycle_session_tests.inc`，接入既有測試入口；涵蓋狀態保留／清除、phase 字串相容、倒數條件、原生 arm 失敗、設定切換後不重試、下一場與持珠中停止。**案例僅已寫入，尚未執行。**
- 共用狀態 header 及含新案例的 C++ solver 測試原始碼通過 `-fsyntax-only -Wall -Wextra -Werror`。搬移前後 65 個既有方法中，57 個在還原型別／欄位更名後的程式 token 相同；8 個啟停／調度方法逐項覆核，另核對抽出的原生幀技能派發與原本分支一致（包含提前返回）。10 份相關原始碼通過括號／include 檢查，舊狀態變數與文字比較已移除，文件連結及 Git 差異檢查通過。這些不替代 Foundation／Objective-C++ 編譯；第一批隊員狀態與 Assist 無效換隊修正仍一併待驗證。
- **未執行測試套件、iPhoneOS／macOS 編譯、GUI、CI 或打包，未升版或修改已交付包。** 下次「編譯測試」須驗證完整 Session／原生／模型回歸與 iPhone GUI。診斷序列化及版本說明整理留待下一批。

## 2026-11-05：可維護性第一批——共用隊員狀態與關卡限制，待編譯測試

- 使用者同意開始整理可維護性。本批先完成最優先的來源／當前形態／有效武裝分離，詳見 [共用隊員狀態](member-state.md)。新增純 C 的 `PHBattleMemberIdentity` 與 `PHBattleDungeonMemberRules`，並以同一唯讀 decoder 支援 Battle 整塊快照及 Orb 逐欄位讀取；不新增常駐鏡像狀態。
- 換隊、技能、入場 SB、戰況診斷、覺醒／武裝 L 回復與 Combo 觀察改用共用規則；移除只在 `PHOrbSkillChoice.inc` 內可見的 `SkillSourceState`／`ReadSkillSource`。武裝欄位與禁止覺醒／武裝／潛覺的旗標具名化，生成器檢查 PAD 23.6.0 的版面，Battle／Orb 關卡指標以 static_assert 核對一致。
- 保留現有 public snapshot／保存 JSON／UI。當前角色仍決定可用技能，底層身分只用於暫時變身下的策略連續性；保留並擴充暫時變身的再次讀取核對。空規則物件與讀取失敗分開；換隊／SB 仍要求非空關卡，技能仍保留原本可接受空規則物件的行為。多人操作政策、原生資格、指紋、失敗還原皆維持。
- 新增 `battle_member_model_tests.inc`、`battle_member_reader_tests.inc`、`orb_member_state_native_tests.inc`，已接入既有入口。涵蓋一般／持續／暫時變身、固定角色大 ID、空有效武裝、禁用／未知規則、padding、損壞 protected 欄位、短快照、讀取失敗不發布部分結果、零寫入及本體／武裝技能選擇。
- 已完成 C 模型與純模型測試原始碼、C++ solver 的 `-fsyntax-only -Wall -Wextra -Werror`，未輸出二進位或執行案例。已重新產生忽略追蹤的 battle header，並檢查 Python AST、target JSON、指紋宣告與跨模組關卡指標。**尚未執行測試套件、macOS／iPhoneOS 編譯、GUI、CI、打包或真機驗證**；舊版通過紀錄不涵蓋本批。Auto 狀態機拆分與版本說明集中化留待獨立批次。
- 共用 C++ reader 另以只有記憶體函式宣告的 Windows 語法適配檔實例化兩種讀取入口，通過 `-fsyntax-only`；此檢查不涵蓋 Foundation／Objective-C。已檢查 23 份變更／新增 C 系列原始碼的括號與本地 include、架構文件相對連結及 Git 差異空白。

## 2026-11-05：Assist 無效關卡的單人換隊修正，待編譯測試

- 使用者回報單人 Assist 無效關卡不能自動換隊。源碼與 PAD 23.6.0 原生重建流程確認：`dungeon+33 & 0x08` 會清空有效武裝描述（member+1438），但來源武裝 ID（member+1458）仍保留。0.5.34 將有效描述與保存配裝直接比較，帶武裝的隊伍會在「套用後的培養或武裝欄位不符」處失敗並還原。現有 log 未包含這次失敗入場，故這是已確認的程式缺陷，尚未有本關的實機重現紀錄。
- `PHBattleProvider.inc` 套用前後讀取並核對相同的關卡指標與限制旗標；確認關卡禁用武裝時，要求有效描述為原生的空武裝格式。來源 ID、保存配裝、provider 所有權與本體培養仍逐項核對，不修改關卡旗標，也不讓武裝技能、覺醒或 SB 生效。入場自動套隊與手動配裝共用此修正；還原流程仍核對原始隊員快照。
- 補上原生 `0x1005a1c94` 的 64-byte 指紋及生成器必要項。已對照 IDA 中 `0x1005a1ca4` 的限制讀取與清空分支，並核對指紋位元組；詳見 [入場數值與套用時機](entry-derived-state.md)。
- 新增原生 fixture 案例：六格自動／手動套隊、來源武裝保留而有效武裝清空、SB 排除被禁用武裝、每場只套一次、完整還原、第四格失敗後整隊還原、有效描述損壞、普通關卡意外失去武裝、關卡限制無法讀取時零寫入。fixture 的 SB 計數改讀有效武裝 ID，符合原生規則。
- 靜態檢查完成：生成器 Python AST、target JSON 重複鍵／格式、35 個指紋名稱集合與長度／SHA-256／RVA 一致性、新案例 include／入口及 Git 差異空白。CI 仍只有手動 dispatch。
- **未執行測試套件、iPhoneOS 編譯、GUI、CI 或打包。** 本批案例僅已寫入，待下次明確要求「編譯測試」後驗證；0.5.34 的成功 CI 不涵蓋此修正。已交付版本未變更，真機仍需核對 Assist 無效關卡的實際入場、SB／技能與退出還原。

## 2026-11-05：0.5.34-orbs 已交付，完整編譯測試通過

- 使用者明確要求「編譯測試」，集中驗證下列 UI、角色／潛覺圖示、Auto 可選缺珠、Combo 加算及敵人部位技能修正。版本升為 0.5.34，與已交付 0.5.33 區分。
- Windows 求解／模型、編隊回歸及手動 macOS CI（完整原生／session 回歸、arm64 編譯簽章、編隊瀏覽器、iPhone Scene／legacy 初次與重開四輪）全部通過。以下源碼階段的未驗證記錄保留為沿革。
- workflow 仍只接受手動 dispatch；GUI 只驗 iPhone。實機驗證仍未完成。
- 本地生成器／11 個隊長資料案例、編隊模型、32 個隊伍試算及 13 個關卡對比檢查通過；Windows 求解／模型／8 人 inventory 回歸通過。編隊瀏覽器首次失敗於圖示 fixture 只等 decode、未等 load 更新 class；改成明確等待載入事件，原斷言不變，完整重跑通過。
- 第一輪 CI 42026331772（`2deed92`）在策略案例失敗：既有雨龍首轉案例仍預期可選缺珠跨轉轉時回傳 Unknown，與本輪略過可選技能並繼續求路的要求相反。更新為 No，並另驗證同一條件改成必要規則仍回傳 Unknown；未執行後續編譯／GUI。另修正關卡頁「調整消珠／HP／技能條件」先切至試算頁再定位，補上往返後條件／關卡／隊伍不變的瀏覽器案例。
- 第二輪 CI 42026816117（`348ff42`）規則／策略／求路模型通過；原生測試編譯發現武裝 L 回復仍呼叫更名前的 `ObservationLAwakenings`。改用共用 `ObservationAwakenings` 的預設 L 權重，原 L 回復判斷不變。分頁修正的完整本地瀏覽器回歸已通過；原生／iPhone 編譯及 GUI 仍待重跑。
- 交付複查同步更新 README 來源版本與 build-info 功能描述：移除舊版「不計正 Combo 加算／不撈珠」文字，記錄新 UI、已驗證部位條件及撈珠限制。第三輪 42027162168（`dfb87da`）由包含這些交付說明的來源取代；只採用最終來源的完整成功 CI 交付。
- 第四輪 CI 42027960219（`f6c8d45`）完整原生／session／模型回歸、arm64 編譯簽章及編隊瀏覽器通過。第一輪 iPhone Scene GUI 唯一失敗為覺醒截圖案例：停留在編隊分頁，檢查隱藏試算頁的圖示尺寸得到零。改為先切隊伍試算，分開驗證可見尺寸與原圖解碼，後續儲存案例再返回編隊；不降低原斷言。已檢視本輪規則收合、策略、開關與編隊截圖，亦在本地確認實際網路本體／武裝頭像及離線潛覺圖示；完整四輪 iPhone 待重跑。
- 最終 [CI 42031360877／140](https://github.com/hugotang/padcheaper/actions/runs/42031360877) 全部通過，來源 `f1c64cb74f9241899afee67dbcdc87ce01977e01`，用時 22 分 03 秒。四份 iPhone 報告皆 `phase=done`、`success=1`、無 failures；已檢視 Scene／legacy 覺醒截圖、規則摘要、策略開關、搜尋焦點及重開畫面。沒有 iPad GUI 報告。
- 已交付 `E:/ipa/PADCheaper-0.5.34-orbs` 與同名 ZIP（63,029,481 bytes）。dylib 10,641,424 bytes，SHA-256 `4b6564e3ce6f7a79d88ea218e53cebb089bf4c17ae6a28a92e4b741229e4f61e`；ZIP SHA-256 `7b675cc1f70f7af90bb3e02e4b0c23a011e00fc38cafef059586e2500a0d0467`。來源／CI／build-info 一致，打包後另核對 324 個檔案雜湊及 ZIP CRC；附本地紀錄、前三個失敗原因的 CI log 與 GUI 圖。
- `device_verified=false`：撈珠倒數／實際取色、敵人部位技能、遊戲結算 Combo 加算、實際鍵盤與多人同步仍待實機。角色頭像依賴網路或 WebKit 快取；潛覺及覺醒圖示離線可用。交付包保留建置當時的說明，最終驗證以包內 `verification.json` 與本節為準；本次後續提交只補文檔，不變更已交付檔案。

## 2026-11-05：手機 UI 層次整理，源碼完成、未編譯

- 使用者先詢問整體佈局，再要求「動手」。本輪按分批開發約定修改源碼；沒有沿用 0.5.33 的編譯授權或 CI 結果。
- 技能規則預設摘要列表：優先序／位置／技能來源／必要性，加上觸發條件優先的三行摘要；展開顯示完整描述和常用欄位。角色／技能 ID、計時間隔方式、先轉回合、輪替／一次／保留放在進階區；詳細說明另收合。新增自動展開、重新排序依同一草稿物件保留展開狀態，無效的收合規則在儲存時自動定位。規則判斷與儲存格式不變。
- 策略頁分為選用、目前策略、適用隊伍／關卡、策略內容、分享管理、匯入。JSON 貼上、內容與管理可收合，重建畫面保留展開狀態及貼上草稿；匯入後自動展開內容供檢查。8 人攻略開技仍屬各活動策略。
- 8 人倒數自動開始移到轉珠頁的獨立全域區，短標題與說明分開；使用新 `orbsEightAutoStart` 動作，只改策略庫中的既有布林欄位，沿用寫入成功才公布的儲存路徑，不重選策略／整包隊伍。失敗恢復讀回的舊值並顯示原因。每場一次、手動停止後不重新啟動、單人／多人窗口與技能來源限制保持既有邏輯。
- 新 `PHOrbEditorUI.h` 共用設定列、開關抗壓縮、次要文字按鈕與綠色主要按鈕；規則／策略／目標／回復頁的取消縮至內容寬，儲存留在底部。收合區從排列移除並由 disclosure 保留內容，避免固定高度輸入框與 stack 的隱藏約束衝突。轉珠首頁用規則數量代替整套規則重複全文，完整最近判斷／停止原因保留。
- 編隊加入「編隊／隊伍試算／關卡對比」三分頁，預設編隊；分頁只切換現有 DOM，保留草稿、試算條件和關卡資料。原生帶入關卡直接選中對比分頁；支援方向鍵／Home／End、焦點與 ARIA 狀態。六人本體／武裝、前一輪角色與潛覺 icon、保存與套用流程保留。
- 主面板縮短常用入口及入場條件按鈕名稱；版本／完整校驗原因移至診斷區，首頁保留狀態標題。開關保留原生寬度，普通操作與關閉至少 44pt。
- 已更新／補寫 iPhone GUI、瀏覽器及真實設定儲存案例：收合／展開、排序與刪除不改其他規則、貼上／分享新路徑、分頁不觸發保存或套用、原生關卡跳轉、全域旗標成功／失敗與拒絕數字布林。**所有這些案例尚未執行**。
- 已完成 JavaScript 語法、HTML 成對標籤／唯一 ID／分頁連結與父層、靜態選擇器及差異空白檢查；Objective-C 只做源碼與括號檢查，**沒有 UIKit 型別檢查或編譯**。
- 待下次明確「編譯測試」：完整回歸、iPhoneOS 編譯、iPhone Scene／legacy GUI 與瀏覽器佈局；確認窄寬／橫向／鍵盤、12 條規則捲動／收合、儲存失敗與重開、三分頁資料保留、8 人自動開始開關及同場停止不重啟。未 dispatch CI、未升版、未產生或修改交付包。

## 2026-11-05：本體／武裝縮圖與潛覺圖示選單，源碼完成、未編譯

- 使用者要求本體／武裝編成頁顯示角色 icon、潛覺不要只有名字。原總覽／搜尋已有網路縮圖，但編輯面板只有名稱；潛覺新增選單使用不支援圖示的原生 HTML select。
- 編輯面板名稱旁新增 64px 角色縮圖，切換本體／武裝、位置、角色與撤銷時同步。共用 portrait 改為可觀察載入結果的 image，失敗保留角色編號。核對現有 PADDashFormation 圖集 1024×1024、每格 100px、pitch 102px；修正原十等分百分比裁切會含間距／鄰格的問題。沿用既有 HTTPS 圖集來源及 CSP，不新增網頁權限；角色圖示仍依賴網路或 WebKit 快取，未增加離線角色圖庫。
- 潛覺改為可展開的圖示＋名稱＋格數列表，保留選擇後按「新增」流程。已裝潛覺圖文對齊、顯示剩餘格數；無角色或容量不足時停用新增，仍經既有配方驗證／撤銷。Escape 可先收合選單；切換位置／本體武裝收合。52 為保留 ID，無圖時顯示問號，1–51 使用隨程式附帶的 latent.png（108×1664）。圖示來源／授權沿用 assets/NOTICE.md，未引入上游程式碼。
- 已補編輯器瀏覽器案例：本體／武裝圖示身分切換、圖片失敗編號、51 個潛覺圖示、320／390／430 寬度、選擇不直接新增／儲存、容量、新增／移除／撤銷、離線潛覺圖集解碼。**案例未執行**。
- JavaScript 語法與差異空白檢查通過；HTML 結構及嵌入標記做靜態核對。**未執行測試套件、瀏覽器 GUI、iPhone GUI 或編譯／交付**。下次明確「編譯測試」後驗證實際圖案、iPhone 窄寬／鍵盤佈局及切換／儲存。

## 2026-11-05：策略編輯頁開關超出右邊，源碼完成、未編譯

- `log/IMG_0385.PNG`：長篇「8 人倒數完成後自動開始 Auto」說明旁的開關超出畫面右側。原水平 stack 沒有優先保留 UISwitch 的原生寬度，且使用預設垂直填滿對齊。
- `PHOrbProfileEditor.m` 將自動配對、8 人自動開始及攻略開技三列統一配置：開關水平抗壓縮／hugging 設為 required，文字優先縮窄並自動換行，垂直置中，每列至少 44pt；補齊開關的無障礙標籤。設定值、事件與儲存流程不變。
- 已完成源碼與差異空白檢查。**未編譯、未執行 GUI 或測試套件**；下次明確「編譯測試」後，在 iPhone 窄寬與橫向檢查三個開關完整顯示、文字不重疊，以及切換後儲存／重開的值。

## 2026-11-05：第 3 隻解覺醒被敵人部位阻擋，源碼完成、未編譯

- 分析 `log/uryu_#3_skill_not_use.txt`（0.5.33）：wave 5／畫面第六層、Auto turn 5，必要規則 9 指定位置 3／#14060／本體 64720 解覺醒。充能 11、本體 CD 5、武裝合計 CD 21、未綁定且 idle；停止原因是 `windowBlocks=8192`。原讀取器只要看到敵人 `flags & 0x100` 就把整個技能窗口關閉，沒有嘗試原生施放。最後求路紀錄是上一層 wave 4，不能當成本次失敗盤。
- IDA 23.6.0：`0x100019AE0` 的一般存活判斷排除部位；`0x1004903CC`／`0x10002414C` 以部位 signed8 mode `+2704` 和獨立 HP high `+2672`／low `+2688` 判斷。三者使用 `0x6a875a8b` 保護；負 mode 回傳 HP -1。原生技能 tap `0x1005AFA74` 的 action 檢查只涵蓋存活一般敵人；活部位透過 signed owner `+37` 計入存活一般本體。log 的兩個部位 raw active bytes 雖為零，**不足以確認部位已死亡／停用**，舊版沒有匯出其 mode／獨立 HP。
- 新增 `PHOrbEnemyParts.inc`：單人讀取並核對部位 mode／HP／owner／index；存活部位必須連到有效存活一般敵人。已確認部位不再一律關閉技能窗口；未知／損毀資料仍停止，訊息改為「敵人部位狀態或所屬敵人未確認」。既有一般敵人 action、場景、我方狀態、技能來源／CD／原生可用性核對保留。8 人仍沿用原部位拒絕政策。
- 同時修正後續 Auto Combo 讀取與模型的一律拒絕部位：已確認不存活者略過；存活者保守計入其效果、Combo 門檻與上限吸收限制，不假定正 mode 的特殊攻擊可繞過吸收。`0x100562F74` 會依 mode 和攻擊旗標決定是否套用效果，因此可能多要求 Combo，不會把未確認繞過當作額外放行。新求路仍拒絕行動中的活部位。
- 部位 mode／HP／owner／index 納入施放重驗、Combo 雙讀、落手前及持珠中比較。變動撤銷舊意圖，已持珠只保留收尾放開。診斷新增 `partKnown／partMode／partRawHP／partOwnerSlot／partIndex／partAlive`。7 組獨立原生指紋僅在遇部位時要求；不新增部位選招／傷害／耐久預測。
- 已寫原生、模型與 session 案例：位置 3 充能 11／CD 5／武裝 21，boss＋兩部位先解覺醒再轉珠；負 mode／零 HP／mode 零且正 HP；錯誤 owner、保護值／指紋失配；部位 Combo 吸收／上限吸收；一般敵人行動仍阻擋；原生技能可用性呼叫、雙讀、座標轉換及持珠中的部位變動。**新案例尚未執行**。
- C 模型、C++ 求路器及求路測試檔的語法檢查通過；新部位讀取器另以宣告替身完成 C++ 語法檢查。manifest 生成、Python／JSON 格式與差異空白檢查通過。Objective-C／Objective-C++ 待 macOS 編譯。**未跑測試套件、未編譯 dylib、未 dispatch CI、未升版或交付**。
- 下次明確「編譯測試」後，連同先前撈珠／Combo 加算執行回歸、iPhoneOS 編譯與 iPhone GUI；新版本實機重現同一層，確認第 3 隻原生施放、技能完成後 Auto 接續，以及新部位診斷與畫面一致。

## 2026-11-05：Auto 可選缺珠規則與 Combo 加算，源碼完成、未編譯

- 分析 `log/uryu_t_lottery_test.txt`（0.5.33）：Auto 在第 7 條「心珠少於 4、非必要」規則停止，尚未開始求路；當時固定心珠 3 顆，轉轉可使珠量變成 3–4。轉一次略過技能規則，進入既有撈珠備援，於 wave 3／cell 12 撈心，搜尋約 513 ms、持珠等待約 1.5 秒，放手檢查光 T／心四達標。匯出最後即時盤是 wave 4，不能拿它代替該次搜尋盤。
- `PHOrbRules.m`：可選缺珠門檻跨轉轉色序時略過技能、繼續求路／撈珠；必要規則維持停止。不以單幀珠色施放技能，未知色序或缺失敵人／盤面資料仍不放行。
- 一般單人 Auto 的敵人 Combo 吸收對策，從本回合有效隊長／助人／徽章描述讀取加算，並計入有效正技能調整。依原目標能保證的條件扣減敵人門檻，再與使用者自訂 Combo 目標取較高值；至少需要一組實際消除。保留減 Combo、六目標限制與上限吸收停止政策。
- 已核對雨龍 #14038（64794／type 271，T 覺醒 +2）、白哉 #14065（64922／type 206，光＋心 +4）。徽章依原生有效描述，沒有從此 log 確認其徽章 ID；測試中的 T 徽章 +2 是合成案例。支援與限制詳見 [加 Combo 原生來源](combo-bonus.md)。
- 觸發證明只用首消與目前有效覺醒／攻擊屬性；未確認條件、動態隊長賦予覺醒、Combo 珠及天降不提供 credit。求路、武裝 L 候選與放手檢查均保留首消觸發限制。描述與來源雙讀，求路中、落手前及持珠中重驗；變動時撤銷舊路徑，僅允許已持珠收尾放開。獨立加算指紋失配只撤下加算，不停用一般讀盤。8 人政策沿用原邏輯。
- 新增規則／Auto 撈珠、首消對連鎖、重複色組、缺攻擊屬性、複合覺醒徽章、直列旁支不能證明直列覺醒、有效超覺醒／同步／武裝／追加覺醒、封鎖來源、讀取競態，以及「兩組實際消除＋八加算突破九以下吸收」session 案例。**這些案例尚未執行**。
- 本輪已完成 C 模型、C++ 求路器及求路測試檔的 `-fsyntax-only -Wall -Wextra -Werror`；manifest 生成與 Python／JSON 格式檢查、差異空白檢查通過。Objective-C／Objective-C++ 仍待 macOS 編譯。**未編譯 dylib、未跑測試套件、未 dispatch CI、未升版／交付**；0.5.33 的既有 CI 不涵蓋本輪變更。
- 下次明確要求「編譯測試」後執行完整回歸與 iPhone GUI。實機需重測同一可選規則下 Auto 撈心、確認隊長／助人／實際徽章分項加算及最終吸收結果，並檢查封覺醒、隊長交換、徽章覆寫與持珠重驗；多人同步亦未新增實機驗證。

## 2026-11-05：0.5.33-orbs 交付，錯誤提示檢查與 iPhone-only GUI

- 接續使用者已授權的「編譯測試」，並依後續要求只保留 iPhone GUI、分析 `log/uryu_t_board_fail.txt` 及檢查類似誤導提示。版本升至 0.5.33，區分已供實機測試的 0.5.32。
- log：停止盤是 6×5，光 9、心 9、一格轉轉；原目標光 T／心四之外，敵人 Combo 對策加入首消 13 Combo。盤面每組至少 3 顆，絕對上限為 10 Combo；按當次色序的各色珠量上限更只有 8。普通及兩色撈珠候選均在珠量檢查以 `insufficient-orbs` 拒絕，0 候選、0 步。這不能驗證撈珠成功；原本「珠數不足」掩蓋了額外的 Combo 條件。仍未把一般单人的隊長／技能加算計入保證，這是既有保守限制。
- 新診斷重用求路器 `EnoughOrbs` 的必要條件，區分獨立形狀缺珠、精確珠數與最少消除規則衝突、目標組數／色數／Combo 上限。提示包括不可消顏色與轉轉色序範圍；不將某色序失敗說成遊戲盤面完全無解。搜尋狀態、門檻、撈珠備援與 8 人技能／準備回復顺序不變。
- 其他修正：已知「Combo 以上吸收」顯示不支援；8 人的 14 Combo 模型上限與 6 項目標上限分開；求路內部錯誤不再顯示缺珠／一般沒路；多候選失敗標明最後候選，不把它當所有候選的共同證明；匯出搜尋紀錄 `reason` 保存停止原因。
- 等待 12 秒沒取得穩定狀態，不再只因有轉轉就斷言轉轉造成；開始逾時、剩餘操作時間不足、交換確認逾時與交換不符分開；放手檢查列出實際失敗項。全鎖盤顯示可以穿過轉轉，原生讀取成功訊息不預先宣稱路線避開轉轉。撈珠執行上限診斷含等待一圈，文字 log 補上倒數與可讀狀態。
- GUI：移除 `ios/gui-test.sh` 最後的 iPad 啟動與檢查，保留 iPhone Scene／legacy 的初次與重開四輪，以及編隊瀏覽器檢查。workflow 維持手動觸發。包裝原本即要求這四份 iPhone 報告，不降低其成功檢查。這次不宣稱 iPad GUI 通過，也未定位 iPad 命中測試失敗的根因。
- 本地 Windows 回歸通過（含紀錄盤面、不可消、精確三顆對最少四顆、轉轉相位／鎖定及診斷與 solver 結果一致）；新增 session 案例覆蓋兩種尺寸 Combo 上限、原因匯出、不可消／規則衝突／轉轉、全鎖路線及換珠確認逾時。Objective-C 修改由下列最終 CI 驗證，未沿用 0.5.32 的測試作為本版證據。

- 第一輪 CI 41983521952（`df940c7`）在 session 測試失敗：新增的三個手動讀盤案例誤用 `UntilPhase`（專供 Auto，非 automatic 會立即返回），讀盤尚未完成就斷言。已改為等手動讀盤的終止階段，保留原斷言並加入失敗詳情。該輪求路器與原生測試通過；iPhoneOS 編譯及 GUI 未執行。修正後重新跑完整 CI。

- 第二輪 CI 41985273698（`5611ea9`）完整回歸、arm64 編譯簽章、編隊瀏覽器通過，進入 iPhone GUI。最後複查發現全鎖盤某轉轉與封條重疊時，不能以 `blocked & spinnerMask` 判斷所有转轉可穿越；改為直接核對全盤鎖定旗標，案例加入封條重疊且路徑穿過另一轉轉。該輪在 iPhone GUI 階段由更新來源的工作取代而取消（conclusion=cancelled）；交付只使用最終來源的通過紀錄。

- 最終 [CI 41987386467](https://github.com/hugotang/padcheaper/actions/runs/41987386467)（`c9e367117ceb593ab6433ab6b2d43ce6410d5769`）全部通過，用時 19 分 18 秒：完整回歸、arm64 編譯／簽章、編隊瀏覽器、iPhone Scene／legacy 初次與重開四輪。套件含四份成功報告，沒有 iPad GUI 報告。
- 已交付 `E:/ipa/PADCheaper-0.5.33-orbs` 與同名 ZIP（69,693,969 bytes）。dylib 10,602,944 bytes，SHA-256 `902b5b6bccf12640a02471ce95b42c7f5f2b456605b265c6c2d9537211d78818`；ZIP SHA-256 `070c2a3323f4bfb06c6679cc5a67d0443821c9114751b1180145372a2d2cae5a`。來源與 CI／build-info 一致，打包後另核對雜湊；附 Windows solver log 與第一輪失敗紀錄。
- `device_verified=false`。一般單人仍未計隊長／技能正加算，遇到該類 Combo 吸收可能停止；這版修正原因顯示。撈珠實機的倒數、取色與等待時序仍待驗證。

## 2026-11-05：0.5.32-orbs，單人轉轉撈珠

- 使用者 2026-11-04 要求實作撈珠：操作時間要夠，目標色必須在該轉轉的色表內。2026-11-05 要求「編譯測試」，版本 0.5.32（`PHOverlay.h`、targets、workflow、[0.5.32 說明](release-0.5.32.md)、CHANGELOG）。
- IDA（`pad.i64`）：觸控移動 `0x100608968` 與交換 `0x100608738` 不檢查轉轉格；交換把被換出的珠設為狀態 3，持珠維持選珠時 `0x10060D1F0` 設的狀態 4；`0x1005AB350` 只換狀態 0、未鎖定的轉轉格珠；放手時 `0x100602C18` 把狀態 4 改回 0。推論：持珠停在轉轉格內不換色，被換出的珠離開後保持顏色，之後換入轉轉格的珠繼續換色。未經實機驗證。
- 求路：`PHOrbSolveOptions.fishCell／fishColor` 只在恰有一個未鎖定轉轉、色表只含基本六色且含目標色時有效。路線最多進入轉轉格一次，進出該格的珠都須在色表內；被換出的珠記為目標色，轉轉格照舊取全部色序的最差結果。`PHOrbReplay` 與原生輸入共用同一規則。
- Session：單人（非 8 人、非武裝回復多候選）、無荊棘、倒數可讀、週期 ≥ 10 影格、恰一個未鎖定轉轉，且一般搜尋與 2 秒重試都未達標時，依目標色缺口取最多兩色各搜一次（預算同第一次搜尋）。路線時間另加一整圈換色（色數 × 週期 ÷ fps），步數上限隨之縮短，執行上限同樣延長。
- 執行：走到轉轉格旁按住，格內顯示目標色且倒數 ≥ 6 影格才進入；等不到則在 4 秒加一圈時停止並放開。放手前照舊以實際盤面檢查目標。撈到的顏色與預期不符時，交換確認失敗即停止；此時珠子已移動，該回合會浪費。
- 原生：`allowSpinnerEntry:` 只開放該路線的轉轉格，多人一律不開放；停止、放手確認、清除路線時關閉。
- 紀錄：搜尋紀錄 `fishing／fishCell／fishColor`；執行紀錄 `fishEntry`（步數、顏色、剩餘倒數、等待時間）；診斷快照新增 `spinnerCountdownKnown／spinnerCountdown`。
- 接續上個對話的自審修正：假引擎沒有開放轉轉格，撈珠 session 測試在 CI 會於進入步停止；該測試先按住約 7.2 秒，超過 7 秒執行上限，且引用 session 內部常數 `FishMinCountdown`（測試無法看到，會編譯失敗）。三項都已改。求路器：撈珠搜尋回傳未進入轉轉的一般路線時，結尾自我校驗誤判失敗，已修正並加測試（未修正版此測試失敗）；格號先檢查範圍再位移。撈珠資格不再依附 2 秒重試的毫秒條件。
- CI run 41879129915（`fdcc969`）：完整 protocol/model/solver、Objective-C session/native 測試、arm64 編譯簽章、編隊瀏覽器及四輪 iPhone GUI 通過；iPad GUI 失敗於浮動控制項 `hit=(null)`，整輪結論 failure，未正式打包交付。新撈珠假引擎測試通過仍不代表實機機制已驗證。
- 待實機：倒數讀值與方向（有新診斷欄位）、等待時間、實際撈到的顏色、持珠在轉轉格內不換色、換入轉轉格的珠之後的顏色。限制：只處理一個未鎖定轉轉、每條路線撈一次；有荊棘的盤面不撈。

## 2026-11-04：未編譯，單人求路失敗時延長搜尋

- 實機（0.5.29，`log/spinner_dia.txt`，雨龍隊 7×6、一格轉轉、斜向開）：深入檔 800 ms 評估 101,495 候選後到期，只達成光 T。桌面同盤同設定 800 ms 約 17 萬候選、3／3 次達標（18～28 步）；400 ms 約 8.5 萬時 0／3。屬裝置算力不足，不是無解。（前一份 `log/spinner_test.txt` 為斜向關閉，同盤需要斜向。）
- 變更：單人（非 8 人 Auto、非武裝回復多候選）第一次搜尋未達標且不是珠數不足時，以 2000 ms 再搜一次；單人轉珠計時自抓珠才開始。求路器硬上限由 1000 改為 2500 ms（`PHOrbMaxSearchMilliseconds`），各品質檔預設不變。仍失敗時才進入轉轉相位鎖定。
- Windows 回歸通過。待實機：該類盤面的成功率與求路等待時間。

## 2026-11-04：0.5.31-orbs 交付

- CI run 41835281386（`b36df73`）全部通過，job 用時約 30.5 分鐘。dylib SHA-256 `26765572200c41b631e5231a3bcdc95005cf9ecc6d97c31c41927d0620d52157`，ZIP SHA-256 `02cb379007a1d3a1fa19a17f70ba9c56b2fd9378d6339665d9ce7168bd902fd3`。
- 待實機：spinner 盤面 2 秒重試的成功率與等待時間、找不到路線時不移動就停止、全盤鎖定時穿過轉轉格（遇到才能驗）。`0.5.29` 累積項目（手動變身接續、8 人斷線、倒數自動開始、重開 app 轉珠）也未回報實機結果。下一項：先用 IDA 查撈珠機制。

## 2026-11-04：更正，0.5.30 轉轉鎖定顏色的前提錯誤，0.5.31 已停用

- 錯誤：下一節「抓珠後轉轉凍結」不成立。`sub_1005C4070` 讀隊員 +344／+360 技能階段並處理施放，所以 `0x1005AFA74` 清 `impl+600477` 的路徑是點隊員放技能，不是抓珠；`0x10060D1F0` 在操作階段設 1。此判讀當時未核對，測試的假引擎也只照同一假設，不能當證據。
- 實機證據（放手時相對開始讀盤的換色步數 mod 6，週期 15 影格、30 fps）：`uryu_t_run_test` 第 13 回合 3 步（13 步路線 966 ms），第 14 回合 0 步（31 步 2200 ms）。若抓珠即凍結，抓珠前約 18～22 影格只能有 1～2 步，兩者都不可能；連同拖曳時間計算則約 3.1、5.6 步，相符。`spinner_dia` 兩回合及第 15 回合也相符。例外：`uryu_continue_auto_test`（週期 30）預期約 3.7 步、實際 2 步，未解釋。
- 影響：0.5.30 在全色序與 2 秒重試都失敗後，可能執行鎖定路線；拖曳中換色會使放手檢查失敗，已移動的路線放開後浪費一回合，舊版則不移動就停止。`E:/ipa/PADCheaper-0.5.30-orbs` 不可變，含此問題。
- 交付紀錄：CI run 41798834715 失敗於測試假設；41802534206 回歸通過但 iPad 分享視窗 10 秒逾時（畫面已彈出、內容空白）；同 commit `9063c74` 的 41809222000 全部通過並打包。dylib SHA-256 `4ae0cd85e7f8019d09bc05878472811945203684b95d9ddcc81bb0fcd218a05f`，ZIP SHA-256 `c3739aa70e761f007cdd2352dcf19085fa6b46432b388b8099bee212f12c326f`。
- 源碼（未編譯）：`SpinnerPinEnabled = false`，保留 2 秒重試；`PinnedSpinnerSessionTests` 暫不執行。待決定是否改為「走完路線後按住，等目標顏色才放手」。
- 使用者 2026-11-04 選先出修正版，並要求「編譯測試」，版本 0.5.31。
- CI run 41822429376、41828885350（`dabebd4`）皆因 job 30 分鐘上限取消，測試與編譯都通過：前者 iPad 檢查通過後才撞上限，後者 iPad 模擬器開機約 4 分鐘，檢查未跑完。測試約 14 分鐘加 GUI 步驟上限 20 分鐘已超過 30 分鐘，job 上限改為 40 分鐘。
- 待評估（未實作）：使用者確認實戰可從轉轉格撈出想要的顏色，前提是操作時間足夠。`0x1005AB350` 依格子位置換色，只跳過非靜止珠與 `0x800` 鎖定珠（`sub_1005ABF34`）；目前「路線不進轉轉格」是本工具的限制。`0x1005F0000`–`0x100620000`（含交換 `0x100608738`）未見轉轉欄位引用，但未完整證明原生不阻擋。
- 撈珠設計注意（使用者 2026-11-04）：轉轉可能指定色表，不一定含全部顏色。撈珠前必須確認目標色在 `spinnerColors` 內，並確認操作時間足夠；色表不含目標色時不能走這條路線。
- 已實作、未編譯：全盤皆鎖定時，`PHOrbBlockedCells` 不再封鎖轉轉格（封條不變），求路、重播、原生輸入共用此判定。只有部分珠鎖定時維持封鎖，因為未鎖定的珠進入該格可能被換色。此版只做語法檢查；案例寫於 `orb_effect_solver_tests.inc`，未執行。

## 2026-11-04：已停用，轉轉相位鎖定備援（選項 B，前提見上節更正）

- IDA：`0x1005AB350` 以共用倒數（`impl+0xB4844`，與週期 `+0xB4834` 同編碼）每格減 1，歸 0 時重設並把所有未鎖定轉轉換到色表下一色；只有 `impl+600477 == 1` 時倒數。`0x10060D1F0` 在操作階段設 1，抓珠處理 `0x1005AFA74` 設 0，所以轉轉自抓珠起凍結至放手。單人抓珠前無轉珠計時。
- 使用者選 B：先照舊求「全部色序都達標」；失敗時（僅單人、非 8 人 Auto、倒數可讀、fps 合理）以剩餘預估影格數算出抓珠時的轉轉步數，把轉轉固定成該顏色（鎖定、仍不可經過）再求一次。
- 執行：抓珠前等待轉轉顯示目標顏色且倒數 ≥ 4 格，最多等一整圈＋一色；抓珠確認後再核對顏色，不符即零步放開並停止；放手前以凍結後的實際顏色檢查目標；荊棘預算用目標顏色。
- 原生：讀取倒數（不寫入）；`spinnerCountdownKnown` 讀不到時不啟用。
- 測試：`PinnedSpinnerSessionTests`（全色序失敗後鎖定第 0 步並完成；轉轉顯示其他顏色時等待逾時且不輸入；抓珠確認時顏色不符則零步放開）。CI run 41798834715 失敗於測試假設：斷言 `moves == 1`，但離線重跑同盤求路器回傳 24 步（多餘步數用於 Combo）；改為比對預覽步數，並補抓珠不符案例。待實機：等待時間、抓珠後顏色核對、多轉轉盤。

## 2026-11-04：0.5.29-orbs 交付

- 使用者要求「編譯測試」。Windows 回歸通過。CI run 41682470698 失敗（原生測試期望 8 人同步 5 被擋）；更新期望並新增 8 人退出席位讀取案例，CI run 41684465343 通過。
- dylib SHA-256 `f69dc43004cc72880a5bfc12cab601b814e648821336bd8d070c1613fc2b88d7`，ZIP SHA-256 `4aef510811c04a9d76633ab1a2e38b3281d17719caff1a24fb44ae905dad7caa`，來源 `4a862b1`。
- 待實機：手動變身後首次 Auto、8 人兩人以上斷線、8 人倒數自動開始、重開 app 回到中斷關卡轉珠。3 人斷線仍待 log。

## 2026-11-04：0.5.29-orbs 已編譯，重開 app 回到中斷關卡後無法轉珠

- 實機（0.5.28，`log/solo_relaunch.txt`）：重開 app 恢復單人關卡後，「登入：等待」、`accountReady false`、轉珠 blocker 只有 `frame-not-ready`；`playerMatches true`、校驗與 hook 均正常。恢復中斷關卡的流程沒有出現本 dylib 觀察的登入解析（request 33），所以 `PHAccountReady` 一直為否。
- 變更：`PHOrbFrameContext` 不再要求 `PHAccountReady`，改為校驗、frame hook、主執行緒、前景與「目前玩家 ID 與已記錄玩家一致且非 0」。轉珠與原生技能呼叫不寫帳號狀態；隊伍替換、徽章、隊伍儲存回蓋仍經 `PHBattleFrameContext`／`PHRequestedMask` 要求登入解析，未放寬。
- 限制：重開後未登入解析時，進場自動套隊不會執行；恢復的關卡使用遊戲自己保存的隊伍。未編譯、未測試；待實機。

## 2026-11-04：0.5.29-orbs 已編譯，8 人倒數後自動開始 Auto（常駐設定）

- 使用者要求常駐設定（已寫入 AGENTS.md）。策略庫新增選填布林 `eightAutoStart`；策略編輯器新增開關。
- 開啟時常駐讀盤；8 人本場就緒（倒數完成、本機可操作、尚未轉珠）時自動呼叫 `queueAutomatic`。以本場時計識別，每場最多一次；本場手動停止後不再自動開始；不入場、不排隊、不重新配對。其餘 8 人 Auto 條件不變。
- 手動按 Auto 也記為本場已啟動，避免手動開始後停止又被自動重啟（自審發現）。
- 測試：`EightCountdownAutoStartSessionTests`（倒數前不啟動、完成後啟動、同場停止不重啟、下一場再啟動、手動開始的場次停止後不自動重啟、非布林拒絕）。Objective-C session 測試未執行。
- Windows 回歸（模型／求路，含 4／8 人斷線模型案例）已通過；8 人案例使用裝置觀察到的 `0x10001`（8 人會清除 bit 1，與 4 人 `0x10003` 不同）。
- 補充：`log/multi_disconnect.txt`（0.5.28）停止時 `networkFlags 0x10001`、`disconnectKnown 0`，符合下一節的 8 人斷線推定。

## 2026-11-03：0.5.29-orbs 已編譯，8 人全自動在其他玩家斷線後停止

- 使用者回報（無 log）：8 人全自動，曾一人斷線可繼續；兩人斷線後轉一次即停，訊息「等待多人同步或連線恢復」。
- IDA：`0x100011BEC` 由 `sub_100542B74(0)`（類別 10＝8 人、11＝4 人）進入，競技模式退出完成時把同步歸 0 並在 `impl+0xAFE70` 設 `0x10000`；`0x100012EB4` 對同步 5／15 在兩種競技模式都回傳不阻擋。原生只保留最近一個退出席位（`impl+0xAD6EC`）。
- 原因：2026-10-31 的修正只對 4 人讀取退出席位並接受 `0x10000`、同步 5／15；8 人的 `PHOrbEightMatchReady` 也拒絕 `0x10000`。推測第一人斷線時未留下或已清除該位元，第二人後保留，因而停止（無 log，屬推定）。
- 變更：`PHOrbMultiplayer.inc` 對 8 人同樣讀取退出席位與狀態；`PHOrbMultiplayerRemoteExit`、同步 5／15 判定及 `PHOrbEightMatchReady` 改為涵蓋 8 人，仍要求退出席位非本機且狀態為 5／6，其餘本機連線、計時與盤面條件不變。
- 測試：`orb_multiplayer_model_tests.inc` 改為 4／8 人逐席位，新增兩人斷線（席位被第二人覆寫）案例。已過 g++ 語法檢查，未執行。待實機。

## 2026-11-03：0.5.29-orbs 已編譯，手動變身後首次開始 Auto 也能接續開場

- 實機（0.5.28，`log/uryu_continue_auto_test.txt`，關卡 7587）：敵人延遲技能，使用者在 Auto 尚未啟動前手動變身並轉一次珠，再按 Auto，停止於「策略與目前隊伍或關卡不符」。0.5.28 只處理「Auto 已啟動後停止再接續」；首次啟動時策略比對只認開場第 0 步（14037），並禁止首層以外或已轉珠／施放後開始開場。
- 變更：`PHOrbProfileManualOpeningProgress` 找出目前隊伍已呈現的最早 `afterMonster` 形態步驟；策略比對接受該狀態，首次啟動可從該步之後開始（不受首層／未轉珠限制），日誌標記前面步驟為 manual。手動接續後，開場技能被遊戲判定不可用時記為 skipped 並繼續下一步，不重試、不停止；一般開場仍維持原停止行為。
- 測試：`orb_plan_session_tests.inc` 新增手動變身後首次 Auto（第 3 步起依序 4→2→3→6 位置）及第 3 步不可用時略過兩例。尚未編譯、未執行。
- 限制：變身前的開場步驟（例：位置 5 武裝）視為已由玩家完成，不補放。

## 2026-11-03：0.5.28-orbs 交付

- 使用者要求「編譯測試」。Windows 回歸通過；36 盤新舊對照無退步（報告 `research/orb-shape-results-0528.json`）。
- CI 122 失敗：`FramePacingSessionTests` 的 >40 步前提失效；改最低 9 Combo。CI 123（run 41649623995）通過。
- dylib SHA-256 `3ffc805f8af9659a09a59c07bb13f0834369774dc53002b9000c417d56c6d749`，ZIP SHA-256 `36445fe4b11ef0094d2828801a957595baa725927e3ed7893f72b35d4835f576`，來源 `7c6a707`。
- 待實機：T 判定（雨龍隊）、開場手動變身後按 Auto 接續。L／十字／3×3 僅桌面／CI。

## 2026-11-03：0.5.28-orbs，全部精確形狀改依實際消除群組判定，編譯驗證完成

- IDA（`E:\ipa\analysis\pad_23.6.0\pad.i64`，`sub_1005F7954`）：T（`+601623`）、L（`+601622`）、十字（`+601620`）只在該組實際消除數 = 5，3×3（`+601621`）在 = 9 時，檢查模板格是否為同色已標記消除珠；沒有檢查未消除的同色鄰珠。
- 變更：`PHOrbSolver.cpp` 的 `RemovedGroupShape` 涵蓋四連、T、L、十字、3×3，判定只看實際消除群組；引導干擾珠只算會被標記併入者；轉轉只在模板內才使模板不穩定；移除 `ShapeSpaceAvailable` 外框分隔下限（`IncompatibleGoals` 保留於 API 但不再產生）。整行／整列不變。
- 測試：邊界測試改為四種形狀 × 三種尺寸 × 四方向，比對獨立首消 oracle（未消鄰珠應達標、被併入應失敗、轉轉／鎖定轉轉）；L 內側未消鄰珠改為達標；T oracle 改名 `NativeTOracle`；外框分隔下限的 solver／session 測試改寫或移除。`g++ -fsyntax-only` 已通過 solver 與其測試；Objective-C++ session 測試未檢查。
- 待驗證：尚未編譯、未跑測試；36 盤／IMG_0407 新舊對照與實機皆未做。實機僅能驗證 T（目前隊伍）；L／十字／3×3 只有桌面及 CI 證據。

## 2026-11-03：0.5.28-orbs，單人開場手動變身後接續，已編譯（無專門測試）

- 狀況：雨龍隊開場第 2 步（位置 1 本體變身 14037→14038）被敵人延遲 CD 時 Auto 停止；手動變身後再按 Auto 會因隊伍形態與開場進度不符而停止。
- 變更：`PHOrbSession.mm` 新增 `adoptManualOpeningProgress:`。同場接續、無進行中技能、技能總計數已增加，且目前隊伍符合後續某個帶 `afterMonster` 步驟完成後的形態時，將開場游標推進到該步之後，並記錄為 manual；無形態證據的步驟仍維持待施放。
- 限制：若手動也施放了變身之後的步驟，Auto 會在該步因 CD 未就緒停止，不會跳過。
- 待驗證：尚未編譯、未執行測試、未實機確認。

## 2026-11-03：0.5.27-orbs，8 人依計分選路與 B6 得分等待回合，編譯驗證完成

2026-11-03，使用者回報 0.5.27 兩場 8 人結算（皆無三項獎分）：①6 回合，B6 單開 #2 即過、未進等待回合，平均 Combo 5.3、剩餘 71.8 秒、消法 21,500，143,954；②7 回合，B6 觸發得分等待回合，該回合 5 Combo（9 步，0.5.26 同類回合為 1 Combo），下回合依序 #2→#3 輸出，平均 Combo 4.9、剩餘 67.0 秒、消法 23,500，141,540。與 0.5.26 的 7 回合場（平均 4.6、消法 23,000、140,012）相比，等待回合有效；另三場（log 2–4，結算截圖依時間對應 IMG_1545–1547）皆觸發得分等待回合，分別 6 Combo、7 Combo＋1 列、6 Combo＋1 列，下回合 #2→#3 正常輸出；基礎分 143,582、145,548、144,010。0.5.27 五場基礎分平均約 143,700，0.5.26 已知兩場約 141,200（+約 2,500）。7 回合場平均 Combo 約 5.1（0.5.26：4.6）、消法約 26,100（約 23,500），但剩餘時間約 64.3 秒（約 69.4 秒），步數增加約抵掉一半增益。五場皆未得三項獎分。

2026-11-03，`0.5.27-orbs` 已由 [CI 121](https://github.com/hugotang/padcheaper/actions/runs/41590554851) 通過完整模型／solver／原生／Session／規劃／規則／設定回歸（含 8 人 C 模型、scoreTurn profile 與 Session 案例）、iPhoneOS arm64 編譯與嚴格簽章、編隊瀏覽器，以及四份 iPhone GUI 加一份 iPad GUI，皆 success、無 failures。已檢視停用「轉一次」的新樣式與 8 人轉珠頁截圖。離線重播與分數估算不是實測，`device_verified=false`。

二進位來源 `53f16ef5c4dc33baa447c31c29aa557fe18e9162`；dylib 10,551,120 bytes，最低 iOS 15.0；SHA-256 `5c42486ffe0e9fe6ac01f05fa3163b16859367852870dc4d269cc35690a31338`。交付目錄 `E:/ipa/PADCheaper-0.5.27-orbs` 及同名 ZIP（SHA-256 `d8db5c5a778027ba54ec1897bd88423cbe189c8ce94cec17ca0f9a91ac45bd19`），驗證附件含 CI 120 失敗紀錄、Windows 求路對照與 B6 等待盤面重播。

使用者指示「編譯測試」，版本升為 `0.5.27-orbs`（`PHOverlay.h`、targets、workflow、[0.5.27 說明](release-0.5.27.md)、CHANGELOG）。`ios/tools/windows-tests.sh` 通過，求路器對照 `f870b5f` 路線完全相同。完整 macOS／iPhoneOS／GUI 待本次手動 CI。

[CI 120](https://github.com/hugotang/padcheaper/actions/runs/41589041507)（`1b2b36a`）在 profile 測試中止：新加的檢查用的是已啟用 `scoreTurn` 的隨附模板，卻斷言「沒有 scoreTurn」，屬測試寫錯；改為隨附模板必須啟用、移除設定的 fixture 必須維持三珠流程。其後的原生／Session／編譯／GUI 未執行，未產出交付檔。

基於 `7fc7597`（0.5.26 已交付、真機回報正常）。使用者回報完成時間常居第一，但消法分數與最大特殊消除獎有時輸。以兩場結算校準計分：平均 Combo × 5,000、剩餘秒數 × 500、突破每層 10,000、消法（火列／闇列每次 1,500、超連消每次 2,500）加總，傷害 2.9×10⁹ 只計 60 分；140,012 分那場各項相加 140,010。最大 Combo／最大傷害／最大特殊消除各 +10,000，特殊消除比較值為「次數 × 種類倍率」（14 次 × 1.2〔3 種〕＝16.8）。使用者確認兩整列的 12 連為 4,000 分，即只算 1 列，與求路器的「含整列的組數」一致。以上未經編譯；CI 119 不代表本批。

- B6 等待回合改為得分回合：活動 JSON 的 `guide.preparation.scoreTurn`（Boolean，可省略）開啟，且等待的轉色組合會把六色全部轉成攻擊色、攻擊色不超過兩種時，等待回合不再限制「只消三珠、1 Combo、不連鎖」，改用本層的列／超連消／Combo 權重求路（傷害權重歸零，只需 1 Combo）。下一回合整盤必為火闇兩色，必有一色 ≥15 可組 12 連，不需留珠；轉色後仍有非攻擊色時維持原三珠流程。下一回合仍核對吸收消失與實際 CD 後才施放保存的轉色組合。新增 `PHOrbEightConversionCoversBoard` 及 C 測試、profile 驗證／判斷測試與 Session 案例（得分回合不施放技能、下一回合依序 #2→#3）。
- 離線重播兩場實際 B6 等待盤面：三珠流程各 1 Combo；得分回合分別為 7 Combo、5 Combo＋1 列，約每場 +3,800 分（扣除約 1 秒多出的步數），不增加回合。
- 活動模板權重依計分改為 B2–B6：Combo 700、列 1,800、超連消 4,200（含兩格隊長加算 Combo 與最大特殊消除獎誘因）、步數 35；B3 保留火闇 3:1 傷害排序爭最大傷害獎，其餘層火闇 1:1。模板啟用 `scoreTurn`，需 0.5.27 以上 dylib；更新後需重新匯入 JSON。
- 浮動列「轉一次」停用狀態：原本在藍底上同時用 30% 標題與 0.45 透明度，雙重變暗看不清。改為停用時灰底、標題 60% 白，不再整顆變透明（CI 119 截圖檢視時記下的待辦）。
- 轉珠頁依情境隱藏不適用的卡片：選用活動策略或 8 人時隱藏「技能與回復」（單人技能規則、低血心珠、武裝 L 在 8 人一律停用）；多人且沒有已收集的關卡資料時隱藏「關卡資料」。控制項仍在畫面階層中，既有 identifier 與停用語意不變。
- 未做：GameWith 高分路線的 B4／B5 等 CD 回合（多 3 回合，估淨值 +3,000～+13,000，取決於能否贏最大特殊消除獎），待本批實測後再評估。
- Windows：`ios/tools/windows-tests.sh` 通過（含新 C 測試），求路器對照 `f870b5f` 路線完全相同；Objective-C 部分未編譯。

## 2026-11-03：0.5.26-orbs，浮動轉珠列、PC 面板卡片與結構整理，編譯驗證完成

2026-11-03，使用者回報已在 iPad Pro 11 吋（iPadOS 27）與 iPhone XS（iOS 16.6）實機測試 `0.5.26-orbs`，兩台都試過單人與 8 人，「功能上沒問題」。涵蓋新浮動膠囊列、卡片化 PC 面板與兩種裝置的實際操作；回報未列出樓層與逐項結果，不延伸為 3／4 人或各關卡的逐項驗收。交付目錄保持原樣（`verification.json` 仍為建置當時的 `device_verified=false`）。

2026-11-03，`0.5.26-orbs` 已由 [CI 119](https://github.com/hugotang/padcheaper/actions/runs/41516214048) 通過完整模型／solver／原生／Session／規劃／規則／設定回歸（含新的 8 人純 C 模型測試）、iPhoneOS arm64 編譯與嚴格簽章、編隊瀏覽器，以及 Scene／舊式視窗首次與重啟四份 iPhone GUI 加一份 iPad GUI，五份皆 success、無 failures。Runner 沒有 11 吋 iPad 裝置類型，腳本改選 iPad (10th generation)，直向寬 820 pt，與 11 吋相同。已檢視 iPhone 浮動膠囊列、卡片化 PC 面板、iPad 8 人轉珠頁與 iPad 橫向膠囊列截圖；停用狀態的「轉一次」文字對比偏低，留待之後調整。模擬器與原生替身不等於 PAD 真機穩定通關，`device_verified=false`。

二進位來源 `f870b5fa397431efb4ad7612deda0396360f26ef`；dylib 10,550,672 bytes，最低 iOS 15.0；SHA-256 `5b3e95a825ad5bec090238e1164c53540c367ea0050ec02fdaf29e428235a1dc`。交付目錄 `E:/ipa/PADCheaper-0.5.26-orbs` 及同名 ZIP（SHA-256 `1b59fdb1d988f1fbe725dee2a722b4a572ebeb4b941a7496b41f3d7d7a138271`），首次以 `ios/tools/package_delivery.py` 產生，驗證附件含 Windows 求路對照。

使用者指示「編譯測試」，版本升為 `0.5.26-orbs`（`PHOverlay.h`、targets、workflow 說明、[0.5.26 說明](release-0.5.26.md)、CHANGELOG）。`ios/tools/windows-tests.sh` 已在 Windows 通過：8 人純 C 模型測試、求路器回歸，並以 `BASELINE=49f69a2` 對照 0.5.25 求路器，路線、步數、Combo 與評估節點數完全相同。完整 macOS／iPhoneOS／GUI（含 11 吋 iPad）待本次手動 CI。

基於 `49f69a2`（`main` 已快轉到這個已驗證的 0.5.25 提交）。以下未經 macOS 編譯與測試；CI 118 不代表本批。

- 8 人狀態按生命週期分成 `EightPlanState`（本盤技能序列、救援游標、攻略判斷）、`EightTurnState`（本回合嘗試遮罩、已放棄的優先準備）、`EightPreparationState`（本場唯一準備回合）。重設一律以 `= {}` 指派，新增欄位不必再逐處補重設；行為不變。`PHOrbSession.mm`／`PHOrbEightSession.inc` 以字詞邊界機械改名，舊 ivar 名稱已無殘留。
- B6 準備判斷的轉色合成、攻擊珠計數與「消三珠後仍保留」判斷抽成純 C 的 `PHOrbEightModel.h`，`PHOrbEight.m` 改為呼叫，判斷式與原本逐條相同。新增 `ios/tests/orb_eight_model_tests.c`（順序合成、差一回合 CD、遮罩／綁定／狀態／未知技能／全盤改色／生珠／特殊珠拒絕、轉色後總數、保留量與主色門檻），已加入 `test.sh`；mingw `-Wall -Wextra -Werror` 語法檢查通過，未執行。
- `ios/tools/windows-tests.sh`：Windows 本機建置並執行模型、8 人模型與求路回歸；`BASELINE=<commit>` 時另建舊版求路器並比對路線摘要。
- `ios/tools/package_delivery.py`：從成功的 CI run 下載產物，檢查 dylib 雜湊、所有步驟與四份 GUI 報告，拒絕覆蓋既有交付，產生 `verification.json`、`PACKAGE_SHA256SUMS`、ZIP 與 `.zip.sha256`；永遠標記 `device_verified=false`。
- iPad：使用者 iPhone 與 iPad 都用，主要是 11 吋 iPad（直向，寬 820 pt）。曾加入寬度 900 pt 以上的轉珠頁兩欄版面，因 11 吋直向用不到且沒有截圖驗證，已撤回；iPad UI 暫不另做。`gui-test.sh` 在 iPhone 四輪後另建 11 吋 iPad 模擬器跑一次 Scene probe，截圖前綴 `ipad-`（probe 新增 `PHProbePrefix`），目的只是確認 iPad 不會壞；GUI 步驟時限由 12 改為 20 分鐘（CI 118 的 iPhone 四輪已用 513 秒）。probe 斷言可能暴露 iPhone 尺寸假設，需看本次 CI。
- PC 浮動面板：原本 25 項排成一長列，改為「常用／隊伍與入場（單人）／外觀與音樂／計時／診斷與 API」五張卡片，功能總開關、編隊與轉珠入口放最上方。面板按鈕改為與轉珠頁一致的藍色 tinted 樣式（仍是 `UIButtonTypeSystem` 與 `setTitle:`，probe 檢查的標題與無動畫行為不變），寫死的 RGB 色相改為系統色，面板固定深色外觀。浮動 PC 按鈕與三個快捷鍵的尺寸、位置與白字不變。所有 accessibility identifier 保留；需看 CI 截圖。
- 版本紀錄：新增 `ios/CHANGELOG.md`（25 個版本的索引，連到各版說明與開發紀錄）；README 開頭 20 段逐版說明原文移入 CHANGELOG「原 README 版本摘要」，README 只保留目前版本、功能概覽、載入方式與多人限制等長期說明。`build.sh` 一併打包 CHANGELOG（連結由既有的 `docs/` 改寫規則處理）。
- 浮動按鈕重新設計（使用者同意）：原 56 pt「PC」圓鈕依狀態兼任展開、開設定與停止，且狀態只看邊框。改為 48 pt「轉珠」按鈕加一條膠囊列「轉一次／自動（執行中為停止）／⚙ 設定／⌄ 收合」，順序固定，停止永遠在同一格。轉珠按鈕只負責展開／收合，執行中一點即停；設定只從 ⚙ 進入，執行中 ⚙ 停用，且永遠不會觸發停止。膠囊背景不接收觸控，按鈕間隙仍穿透給遊戲。保留所有既有 identifier，新增 `padcheaper.settingsShortcut`、`padcheaper.shortcutBar`。GUI probe 改為從 ⚙ 開設定、展開狀態點轉珠按鈕會收合，並把 ⚙ 納入 44 pt、畫面內、不重疊與點擊歸屬檢查。文字按鈕不加圖示（iOS 15 調整圖文間距的 API 已棄用，`-Werror` 會擋）。需看 CI 截圖並在 iPhone／11 吋 iPad 實機試手感。
- `.gitattributes`：文字檔一律 LF，圖片與二進位標為 binary；`git add --renormalize` 確認沒有任何檔案內容改變。

## 2026-11-03：0.5.25-orbs，B6 準備退回輸出、求路加速與轉珠頁改版，編譯驗證完成

2026-11-03，`0.5.25-orbs` 已由 [CI 118](https://github.com/hugotang/padcheaper/actions/runs/41495269554) 通過完整模型／solver／原生／Session／規劃／規則／設定回歸、iPhoneOS arm64 編譯與嚴格簽章、編隊瀏覽器，以及 Scene／舊式視窗首次與重啟共四份 GUI（皆 success、無 failures）。B6 優先準備失敗退回輸出、橫排候選分時、轉珠頁 8 人進度摘要、說明收合與複製診斷均經同一來源測試；轉珠預覽、8 人 Auto、空盤狀態與編輯頁把手截圖已檢視。轉珠頁橫向版面沒有自動截圖，需真機確認。模擬器與原生替身不等於 PAD 真機穩定通關，`device_verified=false`。

二進位來源 `0d6f41eaa54f8fdbbd823b5dba0ea688c92d217b`；dylib 10,550,272 bytes，最低 iOS 15.0；SHA-256 `05f4d0e623dd7aad5c2f11552cef5d29dfd7b7e1fc7346859207733fea51cf06`。交付目錄 `E:/ipa/PADCheaper-0.5.25-orbs` 及同名 ZIP（SHA-256 `f7b675e186c2c74f7d1813468dc06d9f9d19ba720057afb9b05ce4a93ea893b4`）。二進位、metadata、manifests 及範本保留同一 CI 原件；驗證附件含 CI 117 失敗紀錄與 Windows 求路對照。

2026-11-03 使用者指示「編譯測試」，版本已升為 `0.5.25-orbs`（`PHOverlay.h`、targets、workflow 說明、[0.5.25 說明](release-0.5.25.md)）。Windows mingw `-O2 -Wall -Wextra -Werror` 求路回歸通過；與 `dc53be3` 的求路器以同一測試對照，所有記錄盤面的路線步數、Combo 與評估節點數完全相同，耗時約快 4–16%（例：記錄轉轉盤 304→265 ms）。完整 macOS／iPhoneOS／GUI 待本次手動 CI。

[CI 117](https://github.com/hugotang/padcheaper/actions/runs/41491116438)（`54de58c`）已通過目標驗證與全部 macOS 模型／solver／原生／Session／規劃／規則／設定回歸，包括新增的 B6 優先準備退回案例；arm64 編譯因新屬性 `copyDiagnosticsButton` 以 `copy` 開頭，觸發 ARC「回傳 owned 物件」命名規則錯誤而中止，GUI 未執行，未產出交付檔。已改名為 `diagnosticsCopyButton`（`0d6f41e`），重跑 CI 118。

基於 `dc53be3`。使用者要求檢視並動手改善 B6、求路、UI 與架構。以下均未編譯、未執行測試；`0.5.24` 的 CI 116 結果不代表本批。建置前需把版本升為 `0.5.25-orbs`（`PHOverlay.h`、targets、workflow 說明），不可覆蓋 `E:/ipa/PADCheaper-0.5.24-orbs`。

- B6 優先準備失敗改為退回輸出：`preferBeforeOutput` 的三珠準備在限時內找不到路徑（或結果不安全）時，不再直接停止，也不記成「輸出失敗」的 `firstBlocked`；改按攻略決策直接輸出（#2→#3 或 #2），同一回合不再以較小預算重試準備。`eightProgress` 新增 `preparationDeclined`，準備紀錄狀態為 `priority-declined`。優先準備的搜尋時間由 `min(150, 預算/3)` 改為 `預算/2`（至少 150 ms，仍限 12 步）；非優先準備維持原本共用預算。新增 Session 案例 `EightPreferredPreparationFallbackTests`（封條只留一對無 Combo 的交換，確定性使準備求路失敗）。
- 求路器的攻擊色橫排候選：原本第一色會用掉全部剩餘時間（`passDeadline` 在已達標後不生效），第二色幾乎不會執行。現在先選定最多兩色，各自分配剩餘時間，橫排搜尋也遵守自己的時限。總時間不變；`EightAttackRowSearchTests` 的 seed 4／5 期望需在 CI 重新確認。`g++ -fsyntax-only -Wall -Wextra -Werror` 通過。
- 轉珠面板：狀態、盤面預覽、可用性與近期事件移到最上方，設定移到下方；新增 8 人進度摘要（樓層、回合、目前技能序列、等待確認的技能、留珠準備狀態、最近卡住原因、上次停止原因）；長說明預設收合為「顯示使用說明」；新增「複製診斷」（與 PC 面板相同的診斷文字）。`eightProgress` 新增 `floor` 與 `sequence`。GUI probe 補上摘要內容、說明收合／展開及複製按鈕存在的檢查；畫面需在 CI 截圖重新檢視。
- `build.sh` 以 `cp ios/docs/release-*.md` 取代 24 條逐版複製，打包內容相同；`bash -n` 通過。之後新版本不必再改 build.sh。
- 活動模板 README 修正為「火奈未就緒（已用或充能未滿）」，與程式判斷一致，並說明新的退回行為。
- 狀態重設集中：每回合的技能序列、救援游標、嘗試遮罩與「本回合已放棄優先準備」改由 `resetEightPlan`／`resetEightTurn` 統一重設（開新場、換回合、接續換回合三處），行為不變。
- 求路效能（結果與原排序相同，只是同樣時間能搜更多）：交換兩顆同色珠時盤面不變，直接沿用父節點分數，只按 `Evaluate()` 的規則重算 `hazardsSafe`（第一層及接續的保存前沿仍完整評估）；`visited` 改用固定容量的開放定址表，不再每次插入都配置記憶體；非活動模式下，若目前最佳路線已安全、達標、無荊棘傷害，且 Combo 與消珠數都達理論上限，更深（更長）的候選不可能勝出，該輪提早結束（已見過荊棘接觸候選或盤面不可能接觸時才生效，保持荊棘補搜的觸發條件）。`g++ -fsyntax-only -Wall -Wextra -Werror` 通過，效能數字未量測。尚未做：節點改用索引排序、對形狀盤擴大評估快取（需先量測命中率）。
- UI 現代化：開始／轉一次／停止加觸覺回饋（浮動按鈕與轉珠頁）；轉珠頁按鈕加 SF Symbols，停止鈕由 72 改 96 pt；狀態文字依階段上色（進行中綠、受阻橙、故障紅）；轉珠頁分成「本場／策略與求路／技能與回復／關卡資料／說明與診斷」五張圓角卡片；橫向（compact height）時四個操作鈕排成一列；四個編輯頁顯示 sheet grabber，並禁止下滑誤關以免草稿遺失（取消鈕仍在）。卡片、按鈕寬度與橫向排列需看 CI 截圖；GUI probe 目前沒有轉珠頁的橫向截圖，需另補或真機確認。
- 未做（需截圖反覆確認或 probe 風險高）：PC 浮動面板改用 `UIButtonConfiguration` 統一樣式（probe 檢查標題及無動畫）、Dynamic Type、PC 面板分卡片。

## 2026-11-02：0.5.24-orbs，B5 兩技、B6 條件式準備與救援，編譯驗證完成

2026-11-02，`0.5.24-orbs` 已由 [CI 116](https://github.com/hugotang/padcheaper/actions/runs/41471306455) 通過完整模型／solver／原生／Session／規劃／規則／設定回歸、iPhoneOS arm64 編譯與嚴格簽章、編隊瀏覽器，以及 Scene／舊式視窗首次與重啟共四份 GUI。本次新增的改盤後重新救援、B5 技能順序、B6 條件式優先準備與直接雙技、準備前後停止接續、CD／吸收／時間不符及舊 JSON 分支均經同一來源測試。Windows 模型／solver 與獨立消除回放通過；430 組指紋符合原始 IPA，六張 GUI 聯絡圖與瀏覽器畫面已檢視。模擬器與原生替身不等於 PAD 真機穩定通關，`device_verified=false`。

二進位來源 `e39b813889c54e1fcd4da04eaf120994a2589acb`；dylib 10,529,936 bytes，最低 iOS 15.0；SHA-256 `8538c3d257521238e351bd116b1a31738acdfae5eaa87d659a10fe28113c0e78`。交付目錄 `E:/ipa/PADCheaper-0.5.24-orbs` 及同名 ZIP。二進位、metadata、manifests、活動 JSON 均保留同一 CI 原件；驗證文件另行提交。

使用者提供五份 0.5.23 紀錄，要求依證據提高 B5／B6 穩定性。B5 攻略改成 #4→#6／#4→#1 優先，保留 CD 不符時可行單技；修正原生技能確認後未重置救援清單游標，會漏掉改盤後已可行的較早轉色分支。保留防重送與序列接續，診斷新增最新缺珠快照並保留首次證據。

B6 僅在本杯首次出手、火奈未就緒、雙技至多差一回合、吸收一回合、至少 15 秒，且保留攻擊珠嚴格多於現盤／當前可用轉色時，優先三珠 1C；下一盤實際確認 CD 與吸收消失後 #2→#3。雙技已就緒直接開；舊 JSON 維持先輸出／救盤。需重新匯入新版活動 JSON 並開啟攻略、儲存選用。

已有解的活動盤面，使用原剩餘時間嘗試至多兩個缺少的攻擊色橫排，候選仍以原條件與排序比較。五份紀錄十筆輸出盤中八筆維持、兩筆相對指標改善，其中一筆約 +12.3% 但多 11 步。這是離線候選比較，不是實際傷害或通關機率。詳見 [分析](eight-player-0523-review.md) 與 [0.5.24 說明](release-0.5.24.md)。

沿用既有「繼續，在你認爲合適的時候編譯測試？」授權。CI 115 已過 profile／solver／native，為合併 B6 條件式準備主動取消，未交付其產物；本次完整驗證以上述 CI 與來源為準。

## 2026-11-02：0.5.23-orbs，B6 留珠準備與輸出排序，編譯驗證完成

2026-11-02，`0.5.23-orbs` 已由 [CI 114](https://github.com/hugotang/padcheaper/actions/runs/41439306946) 通過完整模型／solver／原生／Session／規劃／規則／設定回歸、iPhoneOS arm64 編譯與嚴格簽章、編隊瀏覽器，以及 Scene／舊式視窗首次與重啟共四份 GUI。B6 準備→原生下一回合→保存的轉色序列→輸出、停止接續、吸收／CD 不符停止、每場最多一次與新場重置，首消計算及首次卡住證據均經同一來源回歸。Windows 模型／solver 與獨立消除 oracle 通過；430 組指紋符合原始 IPA，畫面已檢視。模擬器與原生替身不等於 PAD 真機穩定通關，`device_verified=false`。

二進位來源 `a87027f1a0a75464c342beebaddb8da2c716a30a`；dylib 10,529,584 bytes，最低 iOS 15.0；SHA-256 `c9d6a2adf9746cce7a87535fd7b9fae8d8600def6681db75b3464164020fa5dd`。交付目錄 `E:/ipa/PADCheaper-0.5.23-orbs` 及同名 ZIP。二進位、metadata、manifests、活動 JSON 均保留同一 CI 原件；驗證文件另行提交。

使用者提供兩份 0.5.22 成功紀錄及 B6 缺珠後「轉一次→Auto」接續紀錄，要求按可轉色珠留珠後開技輸出。新增只限本杯 B6、攻略開啟、下一回合轉色 CD 與保留珠數可行的準備分支；最多一次三珠首消，禁止現有珠連鎖及未知／特殊盤面，15 秒以上。先試現盤與現在可用救盤，再從原本搜尋預算預留最多 150 ms／12 步準備；後續重讀原生回合、吸收與 CD，再按保存的轉色組合開技輸出。Stop／Auto 保留準備額度，原生施放及逐格確認沿用已驗證路徑。

活動 JSON 增加比較用火闇 3:1、列強與一次超連消／Combo 排序；固定杯數值仍是 guide ranking，非場內 ATK 或擊倒保證。唯讀 IDA 九個完整函式核對原始 IPA，確認不同屬副屬性通常 1/3、超連消對成員全屬性且同成員不重複觸發、8 人列強每有效覺醒 90%。首次卡住盤面／CD 與準備紀錄獨立保留；8 人轉一次也只算首消。需重匯新版活動 JSON。

Windows 完整 C11/C++17 模型／solver 已通過，包括準備路徑獨立 oracle、保留珠數、異常與原始預算。兩份成功 log 八盤新路徑全部獨立重播達標；B B5 35→24 步及增加火列，部分盤略長，B1 8／7 Combo 保持。私人盤面與 log 不提交。細節見 [紀錄比較](eight-player-0522-review.md) 與 [新版說明](release-0.5.23.md)。

沿用使用者「繼續，在你認爲合適的時候編譯測試？」授權，本版已由 [CI 114](https://github.com/hugotang/padcheaper/actions/runs/41439306946) 完成同一來源的完整驗證，舊版交付保持原樣。首次卡住快照只記錄規劃／求路失敗，不會被更早的手動停止占用。生存不是此攻略的自動計算結論，`device_verified=false`。

## 2026-11-02：0.5.22-orbs，樓層攻略開技與 B1 高 Combo，編譯驗證完成

2026-11-02，`0.5.22-orbs` 已由 [CI 112](https://github.com/hugotang/padcheaper/actions/runs/41412227956) 通過完整模型／solver／原生／Session／規劃／規則／設定回歸、iPhoneOS arm64 編譯與嚴格簽章、編隊瀏覽器，以及 Scene／舊式視窗首次與重啟共四份 GUI。攻略開關的匯入、保存、取消、失敗保留、重開；技能優先、CD、停止接續、防重送及新場重置；B1 首消 Combo／獨立回放及首盤證據保留均經同一來源驗證。430 組指紋符合原始 IPA，畫面已檢視。模擬器與原生替身不等於 PAD 真機穩定通關，`device_verified=false`。

二進位來源 `e6f2aeedf88f1c92e2e8dccacf907a3360e5f4ff`；dylib 10,495,712 bytes，最低 iOS 15.0；SHA-256 `3e80c0deb0b26e8c8b609af070b9037c1fe6f4e2e5b81d2f4de35ed5aebd7b26`。交付目錄 `E:/ipa/PADCheaper-0.5.22-orbs` 及同名 ZIP。二進位、metadata、manifests、活動 JSON 均為同一 CI 原件；驗證文件另行提交。

使用者要求增加按 GameWith 樓層開技的選項、改善 B1 低 Combo／留珠及提升通關穩定性。新增預設關閉的活動 `guide`、各層有序技能分支及 B1 `comboPriority`；舊 JSON 相容。原生完成回報逐格記錄，本層只開一次攻略序列，同場停止／改設定後保留已確認前綴，下一場重置。B5 加上位置 1／2 單獨救盤；B6 無生存證據仍不消一回合等 CD。[0.5.22 說明](release-0.5.22.md) 及 [真機紀錄比較](eight-player-b5-followup.md) 區分消法、傷害與擊倒。

B1 先比首消 Combo、消珠數，再比步數；普通 beam 候選與額外搜尋共用原始預算。Windows 模型／solver 已通過；24 個生成盤面由首消總計 160 到 164，4 盤提升、無降低，耗時仍在各盤原有 800 ms 上限內。這不是實機驗證。新增原生／Session／設定／GUI 案例已由 [CI 112](https://github.com/hugotang/padcheaper/actions/runs/41412227956) 在同一來源完整通過。保留 B1 第一筆放手紀錄及停止當下原生條件，私人診斷不提交。沿用使用者的編譯測試授權完成本批；舊交付不覆蓋。

[CI 111](https://github.com/hugotang/padcheaper/actions/runs/41411734778) 已通過策略／solver／原生回歸，Session 編譯因 Objective-C++ ivar 不接受陣列的 in-class `{}` 初始化而失敗；改在 `initWithEngine:` 初始化。該輪未產出或交付 dylib；修正後 [CI 112](https://github.com/hugotang/padcheaper/actions/runs/41412227956) 完整通過，失敗紀錄保留在交付驗證附件。

## 2026-11-02：0.5.21-orbs，8 人技能確認與同場接續，編譯驗證完成

使用者追加兩份 0.5.21 真機紀錄，其中一份本人確認成功通關，本場 9 次轉珠／6 次技能／0 次接續；另一份在 B5 再次缺珠停止。獨立重播確認停止場的上一盤確有不規則闇 12 連消、首消 5 Combo，不能把形狀條件達標等同傷害足夠。B5 原活動資料漏列位置 1／2 的單獨救盤，記於 [對照分析](eight-player-b5-followup.md)；此項與 0.5.21 的技能確認修正分開追蹤，原始私人診斷不提交。

2026-11-02，`0.5.21-orbs` 已由 [CI 110](https://github.com/hugotang/padcheaper/actions/runs/41403578429) 通過完整模型／solver／原生／Session／規劃／規則／設定回歸、iPhoneOS arm64 編譯與嚴格簽章、編隊瀏覽器及 Scene／舊式視窗首次與重啟共四份 GUI。新增 B2／B5 普通技能零限次計數、場內固定技能與圖鑑差異、停止後原生完成、序列與回合接續、錯誤回報及晚到求路回呼等案例通過；真實 Session 的停止／Auto 接續畫面已檢視。430 組指紋符合原始 IPA。模擬器及原生替身不等於 PAD 真機同步驗收，`device_verified=false`。

[CI 109](https://github.com/hugotang/padcheaper/actions/runs/41402247461) 原生、模型與開技接續案例通過，但新增的「已確認放手後立刻停止再開始」抓到殘留 frame 標記使 Session 暫回 releasing。已在原生放手確認時清除該已完成標記，並保留即時 Stop／Auto 回歸；修正後已由 [CI 110](https://github.com/hugotang/padcheaper/actions/runs/41403578429) 完整通過；失敗產物未交付，診斷保留於驗證附件。

私人 B2／B5 診斷均顯示普通技能後因「技能使用次數未確認」停止。唯讀 IDA 確認 member+488／504 只用於 type268 限次技能；新版改用原生 root skill、固定 catalog ID、可見位置、本體來源與全場總計數核對。實際效果、CD 仍取自場內固定技能鏈，普通圖鑑版本不參與 8 人規劃。新增四組指紋，總數430。詳見 [0.5.21](release-0.5.21.md) 與 [分析紀錄](../research/orb-eight-skill-resume-20261102.json)。

同場 Stop／Auto 保留已確認回合、開技、轉珠、序列與停止原因；停止期間已啟動技能的回報只讀取、不操作，明確再按 Auto 才接續。換盤／換層／改策略後重新規劃，不重用舊路徑；不明啟動或回報不重試。同場進度只存在本次程序記憶體，下一場需新點擊。

已寫入 B2／B5 普通技能零限次計數、錯誤／缺失／重複回報、固定技能與圖鑑差異、兩格相同角色、停止後技能完成、同場及換層接續、策略改變、序列逐步、同格下一回合再用、新場重設、晚到求路回呼與真實 Session/UI 案例。Windows 模型／solver、430 組原始 IPA 指紋、manifest 生成及 shell 靜態檢查已通過。沿用使用者「繼續，在你認爲合適的時候編譯測試？」授權，完整 macOS／iPhoneOS／GUI 已由 [CI 110](https://github.com/hugotang/padcheaper/actions/runs/41403578429) 通過，交付證據核對同一來源。舊交付不覆蓋，真機待驗收。

二進位來源 `962f4461957a66f5523e649e8478276dd1d20654`；dylib 10,478,576 bytes，最低 iOS 15.0；SHA-256 `40a0c449f50386fe9a5863b8f70afc495fc8f3cc35025a84b72cd88c2fb02396`。交付目錄 `E:/ipa/PADCheaper-0.5.21-orbs` 及同名 ZIP。二進位、metadata、manifests、範本及研究 JSON 保留同一 CI 原件；文件結果另行提交。研究 JSON 保留建置前狀態，最終驗證以本節及交付 verification.json 為準。Windows 模型／solver 已通過；沒有新增效能或真機結果。

## 2026-11-02：0.5.20-orbs，首次 Auto 與通關停止，編譯驗證完成

2026-11-02，`0.5.20-orbs` 已由 [CI 108](https://github.com/hugotang/padcheaper/actions/runs/41395842797) 通過完整模型／solver／原生／Session／規劃／規則／設定回歸、iPhoneOS arm64 編譯與嚴格簽章、編隊瀏覽器及 Scene／舊式視窗首次與重啟共四份 GUI。新增案例涵蓋首次展開 PC／轉珠面板、倒數後直接 Auto、無輸入的就緒觀察、通關時取消求路及手勢、晚到回呼不能操作結算、普通換層／下一盤繼續，以及新場不自行恢復。本次首次就緒及通關停止截圖已檢視；426 組指紋符合原始 IPA。GUI 使用真實 Session 與模擬原生 frame，不能代替 PAD 真機同步驗收。

使用者回報 0.5.19 倒數後「轉一次」可按但 Auto 停用。私人診斷確認轉珠 Session 尚未做任何讀盤，而外層已辨認多人模式；Auto 的 8 人就緒條件依賴尚未產生的快照，形成首次啟動阻塞。PC 展開及轉珠面板開啟現在只請求就緒觀察，在原生 frame 以最高 4 Hz 讀盤；不啟動 solver、技能、手勢或戰鬥報告。Auto 點擊仍重新讀取本機窗口。

另回應 Dungeon Clear 後仍等待下一盤：唯讀 IDA 核對 `impl+0x92978` 原生分派，28 為通關準備，29–31 為通關結果／離場，67／68 為對戰結果準備／處理；69 是 8 人下一盤，不能作結束判斷。新增七組原始字節指紋，Session 在已驗證的結束快照立即停止，原生讀取不再要求正在退場的隊員／技能資料。詳見 [0.5.20](release-0.5.20.md) 及 [分析紀錄](../research/orb-auto-readiness-stop-20261102.json)。

已寫入首次讀盤／倒數、讀取與前景失敗、3／4 人限制、Auto 點擊重查、清關停止、晚到 solver 回呼、下一場不自行恢復、真實 Session 與 GUI action 串接的案例。Windows C11/C++17 模型／solver 回歸已通過，426 組指紋與原始 IPA 吻合，manifest 生成與 shell／JSON 靜態檢查通過。沿用使用者「繼續，在你認爲合適的時候編譯測試？」授權，已由 [CI 108](https://github.com/hugotang/padcheaper/actions/runs/41395842797) 完成本版 iPhoneOS 編譯、原生／Session／GUI；交付證據均核對同一來源。舊交付保持原樣，真機待驗收。

二進位來源 `f6bc20142a4484ee8f0cf99a17303e19c0ab637e`；dylib 10,477,552 bytes，最低 iOS 15.0；SHA-256 `49b9da3d5af37221fcbc67a9ead634c6785f1e9b4581f231eff510461f1abcee`。交付目錄為 `E:/ipa/PADCheaper-0.5.20-orbs` 及同名 ZIP。二進位、metadata、manifests、活動範本及研究 JSON 保留同一 CI 原件，文件驗證結果另行提交。研究 JSON 保留源碼提交時的驗證狀態，本節及交付 verification.json 記錄最終結果。Windows 模型／solver 回歸通過，沒有新增效能比較或真機結果；`device_verified=false`。

## 2026-11-02：0.5.19-orbs，8 人本場 Auto 編譯驗證完成

2026-11-02，`0.5.19-orbs` 已由 [CI 107](https://github.com/hugotang/padcheaper/actions/runs/41390546703) 通過完整模型／solver／原生／Session／規劃／規則／設定回歸、iPhoneOS arm64 編譯與嚴格簽章、編隊瀏覽器及 Scene／舊式視窗首次與重啟共四份 GUI。新增案例涵蓋八個席位的原生技能來源、七回合／六層、同層接續、技能確認、防重送及停止；8 人 Auto／停止畫面已檢視，419 組指紋符合原始 IPA。真機固定技能、同步及結算仍待驗收。

完成 [8 人邏輯設計](orb-eight-player-design.md) 與 [來源紀錄](../research/eight-player-cup-20261102.json)：通用消除／計分引擎搭配外部活動設定，分層規劃 Combo、橫排、12 連消、雙隊長加算、兩格赤龍女 CD 與火奈保留。列出原生無天降、消法計次、精確計分、技能／敵方唯讀資料及傷害驗證缺口；結算截圖各顯示項相加與總分相差 6，未宣稱公式已精確核對。

使用者補充 8 人與 4 人為各自操作盤面並指示「動手」後，已接入「按一次 Auto，自動處理本場技能、轉珠及換層，直到結算或停止」。核對固定參數鏈、六格技能語意及 CD；用原生 can-use/start，等待全局與該格使用次數各增加一次。每盤建立新手勢，支援同層多回合。停止、手動接管、入場／席位／時計變動會撤銷本場意圖。3／4 人維持轉一次。附可獨立匯入的活動 JSON，B6 使用首消與已核對雙隊長加算；消法分權重是啟發式，非精確總分。

延續使用者既有「繼續，在你認爲合適的時候編譯測試？」授權，開始本版編譯驗證。Windows C11/C++17 `-Wall -Wextra -Werror` 模型與 solver 回歸已通過，新增首消／連消與重播案例通過。macOS 原生／Session／設定、arm64 及四份 GUI 已由本版 [CI 107](https://github.com/hugotang/padcheaper/actions/runs/41390546703) 通過；下方 0.5.18 CI 不代替本版結果。精確計分／傷害、缺少生存證據時刻意消一回合、實機固定技能與同步仍未驗證。

[CI 99](https://github.com/hugotang/padcheaper/actions/runs/41385692292) 通過模型、策略匯入與 solver，原生案例有一個未使用變數造成 `-Werror` 中止，已修正。[CI 100](https://github.com/hugotang/padcheaper/actions/runs/41385804168) 進一步通過全部原生記憶體／技能／輸入案例；Session 僅有兩個舊武裝 L 測試仍假設 8 人不能啟動 Auto。已改以有效 8 人隊伍確認可連續轉珠且不讀取／使用單人 L 回復，再以獨立 session 確認轉一次；3／4 人及協力續玩仍保留禁止連續模式的斷言。修正已由 [CI 107](https://github.com/hugotang/padcheaper/actions/runs/41390546703) 通過完整回歸，兩輪失敗產物均不交付。

[CI 101](https://github.com/hugotang/padcheaper/actions/runs/41386423831) 已執行完整 Session 套件，包括新增的 8 人七回合／六層、原生技能確認與停止防重送案例；仍有三個舊斷言在新場切換至 8 人時要求 Auto 按鈕停用。已修正為只在 8 人顯示可開始，並額外要求未點擊時沒有 Auto 意圖、技能授權或輸入。沒有調整原生操作邊界；本輪整體失敗，未產生交付 dylib。

介面覆核另修正仍寫「連續只限單人」及「無技能規則只轉珠」的舊提示。選用活動時明示樓層技能與目標來源，停用不適用的單人規則／低血補心／武裝 L 編輯；覆蓋策略先驗證相容性，再改草稿。GUI 的活動提示與按鈕狀態檢查已由 [CI 107](https://github.com/hugotang/padcheaper/actions/runs/41390546703) 通過。前一輪 CI 102 在追加此介面修正時被新工作流程取代並取消，不計為成功驗證。

[CI 103](https://github.com/hugotang/padcheaper/actions/runs/41388189078) 在既有轉轉 T＋心四的 800 ms 達標回歸失敗。檢查發現活動用的橫排／連消特徵也在一般求路的每個候選與轉轉相位計算；已限於活動模式，保留一般模式原有 Combo／目標語意與 800 ms／48 步預算，並增加此案例的實際耗時及搜尋深度診斷。沒有放寬測試或逾時條件；修正後本機完整 solver／model 與 [CI 107](https://github.com/hugotang/padcheaper/actions/runs/41390546703) 均通過。Windows 另以修正前後兩版、五份已保存轉轉盤、各三次交錯比較，共 30 次路徑經獨立全相位 oracle 核對；達標與評估數相同。原失敗盤的本機中位數為 264→246 ms，其他三份原已達標盤仍達標，六轉轉未達標盤仍保守拒絕。這是本機成本比較，不能推定 iPhone 耗時或該次 macOS 失敗的全部成因。

[CI 104](https://github.com/hugotang/padcheaper/actions/runs/41388616787) 已通過全部原生／Session／模型／solver 回歸、arm64 編譯、嚴格簽章及瀏覽器；原轉轉回歸以 494 ms／47 步達成 2／2 目標。GUI probe 在連結時發現新增活動匯入測例直接呼叫獨立載入 dylib 的函式；已沿用既有 probe 的 `dlsym` 方式，核對 helper 存在後再呼叫真實驗證器。此輪未啟動模擬器畫面，不交付；修正後已由 [CI 107](https://github.com/hugotang/padcheaper/actions/runs/41390546703) 通過完整回歸與四份 GUI。

[CI 105](https://github.com/hugotang/padcheaper/actions/runs/41389960402) 的同一轉轉案例再以 800 ms／116,417 個候選逾時，只達成 1／2 目標。暫存診斷版本以較短預算重現：350 ms 舊版把穩定形狀補搜截在第 42 步，再花剩餘時間回訪，雖然本機完整兩個 pass 約 240–290 ms 已可解。已讓這類補搜使用原有總期限，未解完且仍有時間才回訪，仍保留 800 ms／48 步、六個相位、目標及危險判斷。GUI 另補齊 Auto 回合計數，分開擷取頂部活動提示與完整盤面；此修正已由 [CI 107](https://github.com/hugotang/padcheaper/actions/runs/41390546703) 通過完整回歸與四份 GUI。本機完整 solver 回歸以 260 ms／47 步完成原失敗盤；另作五份轉轉盤、各三次前後交錯比較，30 次獨立重播均通過。原已達標的四份盤保持達標，六轉轉盤仍未達標；此修正處理補搜時間不足，不宣稱單次候選計算變快。CI 106 在套用補搜修正時被新工作流程取代並取消，不算成功驗證。

二進位來源 `b6e563125c8031ea3b48ab92feb53d036974f894`；dylib 10,477,280 bytes，最低 iOS 15.0；SHA-256 `a295c9c6293e682a3d6a6d9d0bd5cf2728bdbe246dfd1bd9c33974f0c54e8608`。交付目錄為 `E:/ipa/PADCheaper-0.5.19-orbs` 及同名 ZIP。二進位、metadata、manifests、活動範本及研究 JSON 保留同一 CI 原件，文件驗證結果另行提交；失敗的 CI 產物未交付。`device_verified=false`。

## 2026-11-01：0.5.18-orbs 隊伍模型、主動技能與關卡對比，編譯驗證完成

2026-11-01，`0.5.18-orbs` 已由 [CI 98](https://github.com/hugotang/padcheaper/actions/runs/41321037478) 通過 32 項隊伍模型、13 項關卡／攻略模型、完整模型／solver／原生／session／規劃／規則／設定回歸、iPhoneOS arm64 編譯與嚴格簽章、編隊瀏覽器及 Scene／舊式視窗首次與重啟共四份 GUI。「隊伍對比」跨視窗／WebKit 初始化傳遞、攻略原子儲存及程序重啟載入均通過。本版按鈕、技能、覺醒圖案及實際 17 層對比畫面已檢視；原生覺醒圖示另通過圖片解碼與截圖彩色像素檢查。417 組指紋與原始 IPA 一致。真機仍待正常使用時驗收。

沿用使用者「在你認爲合適的時候編譯測試」授權。新增單人離線編隊／最終型態 HP、回復、條件盾和全部覺醒圖示，接入 #3 HP／回復 ×3、#4 五回合盾、白哉 HP ×1.5、效果覆蓋與到期。HP 上限增加不等於補血，心珠回復仍是估值。

轉珠面板新增「隊伍對比」，以具 requestID 的記憶體傳遞把已收集資料帶入編隊頁，免匯出／匯入；不寫入定期 status。JSON 檔案與貼上入口仍可使用。逐層比較傷害、技能組合、多敵同時攻擊及暴怒條件，原始缺漏、未知分支、狀態變更、ATK 倍率推算和先制持續期都明確標示。沒有接通 Auto 存活放行。

攻略改為可匯入、更新及獨立原子儲存的 JSON 庫，按 dungeon／subDungeon／敵人 ID 配對，換關不需重編。隨版 GameWith Lv5 資料固定於 2026-11-01，提示 B9 解覺醒、B13 解不可消和 CD 5 間隔衝突；樓層或角色專用文字皆在資料包。攻略內容不執行技能，私有 dump 不提交。

本機 32 項隊伍模型、13 項關卡／外部攻略模型及 Edge 編隊瀏覽器檢查已執行通過。瀏覽器涵蓋五種寬度、技能先後與到期、不新增血量、缺資料／錯誤輸入、外部新關卡攻略、同關更新、寫入失敗重試、不儲存／套用編隊。原生 GUI 的對比傳遞、初始化、攻略落盤與重啟讀回案例已由 [CI 98](https://github.com/hugotang/padcheaper/actions/runs/41321037478) 實際執行通過。

先前 CI 95 在追加技能／關卡功能時取消，沒有交付產物。本批最終 iPhoneOS arm64、原生／solver 回歸及四份 GUI 已由 [CI 98](https://github.com/hugotang/padcheaper/actions/runs/41321037478) 通過。詳見 [隊伍模型](team-model.md)、[關卡對比](team-dungeon.md) 及 [更新說明](release-0.5.18.md)。

首輪 [CI 96](https://github.com/hugotang/padcheaper/actions/runs/41316812747) 通過全部原生／模型回歸、arm64 編譯／簽章及瀏覽器。Scene GUI 已通過直接對比、攻略寫入和離線模型，但搜尋框聚焦時被新增覺醒區推到鍵盤可見範圍下方；現把搜尋列放到編輯內容最前，保留全部圖示，補 390px 可見高度與實際命中測試。另一項橫向測試失敗是對比流程按預期收合面板後，案例仍假設面板已展開；改由 PC 按鈕開啟後保留原有邊界及觸控檢查。修正已由 [CI 98](https://github.com/hugotang/padcheaper/actions/runs/41321037478) 通過完整回歸，不交付 CI 96 產物。

[CI 97](https://github.com/hugotang/padcheaper/actions/runs/41318654757) 全部通過，包含搜尋修正及四份 GUI／重啟。但人工看圖發現覺醒總覽的首次截圖只繪出數量、未見圖示，原有測試僅檢查 CSS 的 data URL。Windows WebKit 同頁圖示可見；追加原生圖片解碼／原尺寸、雙次繪製與截圖彩色像素檢查，捲到覺醒標題後再截圖。此項視覺檢查已由 [CI 98](https://github.com/hugotang/padcheaper/actions/runs/41321037478) 通過，Scene／舊式視窗實際截圖也已確認圖案可見；CI 97 產物沒有交付。

來源 `a8a323d92eea1155a440450d7c6c313c3ad08fd8`；dylib 10,424,224 bytes，最低 iOS 15.0；SHA-256 `babc9907c83395d62928020a41a077d35f5e85b69b7da83a14190b64ee70536d`。交付目錄為 `E:/ipa/PADCheaper-0.5.18-orbs` 及同名 ZIP；既有交付保留。二進位、metadata、manifest、模型／CLI 與範本／研究 JSON 保持同一 CI 原件，文件驗證結果另行更新。包內 `comparisons/dungeon-7802-5/` 是使用該包 CLI／模型產生的私有離線報告，不含原始 dump；`dungeon-guides.json` 可直接匯入與更新。舊研究及效能 benchmark 保留歷史身份；`device_verified=false`。

## 2026-11-01：0.5.17-orbs 全層匯出與 Combo 對策，編譯驗證完成

2026-11-01，`0.5.17-orbs` 已由 [CI 94](https://github.com/hugotang/padcheaper/actions/runs/41301161254) 通過完整模型／solver／原生／session／規劃／規則／設定／策略回歸、iPhoneOS arm64 編譯與嚴格簽章、編隊瀏覽器及 Scene／舊式視窗首次與重啟共四份 GUI，零失敗。本次全層 JSON 檔案／分享及既有介面截圖已檢視；417 組指紋與原始 IPA 一致。真機仍待正常使用時驗收。

本批新增 [全層 JSON 匯出](dungeon-report.md)：首層即可讀取本次入場載入的全層 spawn、獨立 catalog／版本鏈、64 列行動及 referenced records；保留穩定玩家窗口的實戰狀態，離場後仍可匯出。來源以目前敵人的 spawn 指標／wave 綁定，雙讀及末次入場／盤面覆核；缺漏／超限明確標記。UI 有收集與匯出按鈕、層數進度、實際 JSON 檔與系統分享／取消清理。上限 100 層、128 筆狀態、256 組觀察定義；新一場及帳號切換清除，不含帳號認證、不自動傳送。未載入的隨機分歧與未來 AI 不當成已知。

一般單人連續模式加入敵人 Combo 吸收對策：既有技能確認後重新捕捉存活敵人的最大吸收門檻，首消至少 N＋1，再預留目前負調整及獨立減 Combo；有效、無延遲的解吸收才免除此臨時條件。保留原有 T／心四及所有武裝 L 候選，狀態未知、上限吸收、目標超限或求路不達標時停止，求路及落手前重讀可撤銷舊路徑。內部首消標記經候選重讀、重播及落手評估保留，保存／複製目標仍取原策略。不計正加算、Combo 珠、後續連鎖及隨機天降，因此可能保守拒絕。

另增加 `PHEnemyThreat`，按原生順序描述附帶攻擊、複合重複子招、連擊、重力、增傷、封覺醒、武裝無效、不可消及延遲；盾前上界只在明示目前攻擊數值的條件下成立。純模型含逐段取整、一次性加數及承傷邊界，沒有把條件診斷當作完整下一擊。新增八組 Combo、23 組威脅及九組全層來源指紋，均與原操作指紋分開。

**省 T 的光 L＋心四及三光三心仍未接上自動放行。** 完整攻擊後分支、路徑回血／有效盾、換層先制及下一次救援仍有缺口。使用者已回報以手動完成該關，無需要求重打一遍。優先累積可實際執行的敵人對策；本批詳細範圍見 [敵人對策](enemy-countermeasures.md)。

沿用「在你認爲合適的時候編譯測試」授權。當前 Windows 模型／solver 回歸已通過，包括減 Combo、上限吸收、首消／連鎖差異與全部共享轉轉相位；generator 已重生，417 組指紋（366 orb＋34 battle＋17 runtime）全部符合原始 IPA。macOS 原生／session／規劃、arm64 編譯、瀏覽器與四份 GUI 已由 [CI 94](https://github.com/hugotang/padcheaper/actions/runs/41301161254) 通過。

首輪 [CI 92](https://github.com/hugotang/padcheaper/actions/runs/41300529153) 通過模型／solver，但新 Combo 原生放手測例使用了持珠前快照，因此正常盤面一致性保護拒絕放手；已改為讀取持珠後快照，先確認相同狀態可 hold，再修改門檻驗證只允許 release。另將 Auto 停止原因獨立保留，防止設定訊息或離場遮蓋，補上重載設定／離場／新場清除案例。修正及後續回歸已由 [CI 94](https://github.com/hugotang/padcheaper/actions/runs/41301161254) 通過；CI 92 沒有產生 dylib。

[CI 93](https://github.com/hugotang/padcheaper/actions/runs/41300881294) 已通過全部原生讀取／輸入案例；新 session 的解吸收測例省略技能規則必填欄位，被設定檢查拒絕。已改用完整預設規則再設定 Combo 條件，後續完整套件已由 [CI 94](https://github.com/hugotang/padcheaper/actions/runs/41301161254) 通過；CI 93 沒有產生 dylib。

來源 `9d3b21286f87835761920dfb7854dd12e0957753`；dylib 5,270,720 bytes，最低 iOS 15.0；SHA-256 `eb858455b0049bf41f279ec4b05919cb936e1f61f5b7f8a93e9c74f8a2393758`。交付 `E:/ipa/PADCheaper-0.5.17-orbs` 及同名 ZIP；原有交付保留。二進位、metadata、manifest 與範本／研究 JSON 保持同一 CI 原件，文件驗證結果另行更新。本版 Windows 模型／solver 已重跑，舊效能 benchmark 保留歷史身份；`device_verified=false`。

## 2026-11-01：0.5.16-orbs 規劃停止診斷，編譯驗證完成

2026-11-01，`0.5.16-orbs` 已由 [CI 91](https://github.com/hugotang/padcheaper/actions/runs/41291829392) 通過完整模型／solver／原生／session／規劃／規則／設定／策略回歸、iPhoneOS arm64 編譯與嚴格簽章、編隊瀏覽器及 Scene／舊式視窗首次與重啟共四份 GUI，零失敗。本次截圖已檢視，377 組指紋與原始 IPA 一致。這是自動驗證；新版仍待真機驗收。

使用者要求繼續修正 0.5.15 log，沿用「在你認爲合適的時候編譯測試」授權。上一份紀錄因光 T＋心四加武裝回復 L 只有 8 顆保證光珠而停止，這個缺珠判定正確；缺陷是 `beginSolve` 只在完成規劃後才建立新 trace，留下較早的 7×6 求路結果，且缺珠訊息固定寫 T＋L 至少 10 顆。

改為規劃前捕捉本次盤面，`searchTrace.schema=2` 用 `solverStarted` 區分尚未求路的拒絕及真正搜尋結果。規劃失敗保留原目標、原因、六色保證／可能珠數、原有獨立形狀需求及有效 L 容量，沒有路徑或評估；已執行的歷史保持原件。武裝讀取失敗附上失敗當刻盤面及階段；紀錄關聯再區分較早場次、回合、位置及只讀到 metadata。補 L 缺珠提示按實際方塊／T／L 組數和回復回合計算，不放寬既有目標。另列 `plannedGoalCount` 和 `goalEvaluationAvailable`，避免「0／0」被誤認為沒有目標或已達成。

補入規劃前停止、八光加轉轉、讀取失敗發生於技能前／最終求路前、設定重載、歷史保留、不同形狀及多色缺珠、跨回合／場次的回歸案例。上述新增案例及既有完整回歸已由 [CI 91](https://github.com/hugotang/padcheaper/actions/runs/41291829392) 通過，同一份來源完成 arm64 編譯與後續介面驗證。

使用者第二份 0.5.15 真機 log 顯示手動補盤後 18 光／8 心完成光 T＋光 L＋心四，放開時三項皆通過，下一穩定回合觀察武裝無效 2→0，後續撤下臨時 L 並繼續光 T＋心四。這是本次流程的裝置觀察，無法分離自然扣回合、跨層與 L 的獨立解除量，也不代表新版已真機驗收。兩份原始 log 含帳號／裝置資料，沒有加入 repo。

**下一擊預測、完整減傷／回血及耐久放行仍未實作。** 光 L＋心四需先證明沒有 T 時仍有足夠防護及回血；三光三心還需允許延後解除武裝，且不會觸發 L 回復／心四條件。現有 `survivalKnown=false`、`healingKnown=false` 不能授權這些分支。

本次來源 `bd26767be600259bba44a6f05e207fbd9709b4e5`，dylib 5,231,328 bytes；SHA-256 `a594e737c178297c4470f27a67b4e1e86e081d3cd3b5e16b6c1195bc1e97ef32`。包內範本／研究 JSON 與 CI commit 一致，文件連結和四份 GUI 報告已核對；交付 `E:/ipa/PADCheaper-0.5.16-orbs` 及同名 ZIP。本次沒有重跑 Windows 對照或效能 benchmark；原 solver／原生讀取演算法未改動，完整 macOS 回歸為這版的自動驗證。舊研究保留歷史身份，`device_verified=false`。

## 2026-11-01：0.5.15-orbs 編譯與自動測試完成

使用者表示「繼續，在你認爲合適的時候編譯測試」，授權 generator、測試、benchmark、手動 CI 與新版打包。[CI 90](https://github.com/hugotang/padcheaper/actions/runs/41283642862) 已通過完整原生／session／model／solver／規則／設定／策略、iPhoneOS arm64 編譯與嚴格簽章、瀏覽器及 Scene／舊式視窗首次與重啟共四份 GUI。來源 `9629e5b655b36a62f390cbfe20c645271dfd5a43`；下方未建置段落與研究 JSON 保留各批提交時的歷史，本節及交付 `verification.json` 才是此次結果。

本版包含 3 人其他兩人退出後的單人續玩、實際使用記憶體頁檢查、開場讀取失敗後的確認／明確接續、轉轉搜尋快取與形狀分隔界限、首消心四時允許猛毒、保留原目標的武裝回復 L，以及唯讀敵人行動／條件選招／入口／受傷後根性和變階段診斷。每層失配隔離與多人限制一併驗證。完整下一擊、減傷／回血、延後救援、防跳武裝與 L＋心四耐久仍未實作。

首輪 Windows 測試發現舊「9 紅同時排方塊＋L」預覽案例已被正確總珠數檢查提前拒絕；改驗缺珠，另以 14 紅和完整封條資料驗證未達標預覽仍可重播。單轉轉失敗盤也顯示快取只省時而未改善解題；改在所有形狀均有穩定候選時，以較低邊珠修復代價進行補救，最後回訪保留不同相位提示。未增加時間／步數／輪次、未降低首消／危險要求。首輪失敗及後續修復保留於驗證資料。

[CI 88](https://github.com/hugotang/padcheaper/actions/runs/41281532635) 通過 generator、模型、solver 和原生讀取／輸入後，在 session 測試失敗；該次未編譯 dylib 或執行 GUI。修正 L 測試盤缺漏的封條旗標、未開啟監看便預期讀到多人資料、閒置讀盤之前就檢查診斷撤下，以及缺珠／空間／毒文字的舊預期。診斷改在下一次 0.10 秒讀盤之後、0.75 秒新診斷取樣之前驗證撤下，正式讀取頻率與失效規則沒有改動。歷次失敗日誌隨包保留，最終結果以本節成功 CI 為準。

[CI 89](https://github.com/hugotang/padcheaper/actions/runs/41282397714) 完成完整原生／session、iOS 編譯、簽章與瀏覽器後，首次 Scene GUI 的兩項補 L 保存檢查失敗。Objective-C C 的 `@(!oldAssist.boolValue)` 裝箱成數字 0／1，被嚴格 JSON Boolean 合約拒絕；測例改用 `@YES`／`@NO`，並要求真實磁碟寫入失敗必須令儲存不可用，恢復後兩個方向皆能保存。正式保存程式未變。該次其餘三份 GUI 未執行，全部由最後成功 CI 重新驗證。CI 原包的單劍八說明連結也已修正，所有範本 Markdown 都套用交付目錄的相對路徑。

Windows GCC/G++ `-Wall -Wextra -Werror` 的 5 個 C 模型、C++ solver／敵人模型、5 個 generator、Python catalog 與 Node 編隊均通過。保存所有本機來源與遞迴 `.inc` 依賴雜湊，核對最終 CI 相同輸入。原始 IPA 的 377 組指紋（orb 326／battle 34／runtime 17）、UUID、SHA-256 全部吻合；靜態核對與自動測試分開記錄。

五個去識別使用者盤面與 0.5.14 等效源碼 `1ce471e` 對照，各 5 次、交替執行順序，同一 800 ms／48 步／beam 512。50 次結果的路徑、形狀命中與 Combo 計數均與獨立六相位重播一致；這也包含未達標預覽，不代表 50 次全部解出。實際達標次數如下：

| 記錄盤面 | 舊版成功／5 次 | 本版成功／5 次 | 舊版／本版中位數 ms | 本版步數／Combo |
| --- | --- | --- | --- | --- |
| preview-miss | 0 | 5 | 606／282 | 47／2 |
| released-1 | 5 | 5 | 223／136 | 46／6 |
| released-2 | 5 | 5 | 346／272 | 40／9 |
| released-3 | 5 | 5 | 169／120 | 30／5 |
| six-spinners-miss | 0 | 0 | 770／596 | 14／3（未達標預覽） |

單轉轉失敗盤本版完成光 T＋首消心四，只有保守 2 Combo，沒有把舊未達標預覽的 5 Combo 當作有效輸出；另三盤維持成功及 6／9／5 Combo。六轉轉盤仍未解出，保留停止，不宣稱無解。以上是 Windows 桌面量測，不能換算 iPhone 延遲／成功率；完整路徑與來源雜湊在交付 `verification/benchmark/`。

四份 GUI 均 `phase=done`、`success=1`、零 failures，並已檢視本次截圖。GUI 覆蓋浮動操作、設定／草稿保存及模擬 L／充能診斷文字；敵人選招／入口／受傷子層另由模型、原生與 session 案例驗證，沒有逐層 GUI 專項案例。瀏覽器套件驗證編隊介面。它們使用模擬資料，不能證明 PAD 真機同步、技能效果、L 實際解除量或敵人診斷效能。

dylib 大小 5,198,144 bytes；SHA-256 `7c0786dc3f551dd2459d738ddf465f3e559a879ee6350c0b66b98d3f8bd1fe81`，iPhoneOS arm64／最低 iOS 15.0。交付 `E:/ipa/PADCheaper-0.5.15-orbs` 及同名 ZIP；舊交付不覆寫。二進位、metadata、manifest、範本 JSON 和歷史研究保持 CI 原件，文件結果與驗證證據另附。

真機優先順序見 [0.5.15 更新說明](release-0.5.15.md) 與 [測試清單](device-testing.md)：3 人兩人退出後明確轉一次、4→3 跨場、開場中斷接續、轉轉光 T＋心四／猛毒、武裝回復 L 的下一回合確認與診斷撤下／操作延遲。`device_verified=false`。

## 2026-11-01：敵人受傷後根性與變階段，源碼待建置

接續 [受傷後局部檢查點](enemy-damage-analysis.md)，新增純值模型及獨立唯讀診斷：保留原生 HP 快照、一般／超根性門檻與不同比較、phase 先於根性回復、特殊存活將 countdown 歸零、清理與快照重寫順序，以及 HP／active byte 合計兩種變階段條件。保留浮點運算次序、float 縮窄與 signed／unsigned interval；越界數值轉換回報未知。

原生傷害解析器可能在扣 HP 前改變 HP 與選招 override，正傷害還可能呼叫外部 HP callback。本批不把隊伍原始傷害或目前 snapshot 直接當作完整攻擊後狀態；只提供三個非完整的「假設有效傷害」probe 和獨立的條件快照／清理／phase scan／目標 animation 欄位。callback 存在時停在前綴，所有實際下一招、承傷與存活結論維持 unknown，auto／技能／救援決策未放寬。

54 組新指紋與原有 272 組 orb 分開；每遍額外資料上限 4096 bytes／64 reads、獨立雙讀及共用末次盤面／身分核對。新失配只撤本組，parts 只參與原生 active byte 合計，3／4／8 人及 3 人單人續玩不取樣。已寫 model／native／session 案例並接上入口，source manifest、嚴格 generator 與日後打包清單同步。

**本批及先前未建置批次尚未編譯、執行測試／GUI／benchmark／generator、dispatch CI 或製作 dylib。0.5.14／CI 87 不驗證本批。** generated header、版本與 E:\ipa 交付保持原件；原生證據和靜態核對記於 [研究資料](../research/orb-enemy-damage-20261101.json)。

本批已通過源碼格式／JSON 唯一鍵／Python AST／本地 include 和文件連結檢查，新增三組案例入口已核對。326 組 orb（114 操作＋15 舊診斷＋45 L 政策＋32 行動＋27 selector＋39 dispatch＋54 damage）、34 組 battle、17 組 runtime 指紋均吻合 IDA original／current 與磁碟 Mach-O、UUID／SHA-256。原有 272 組 orb、操作／auto 模型、設定及 generated 檔未變，失配案例的位元組隔離及 `git diff --check` 通過。這些靜態結果不等同編譯、測例或真機通過；正規化源碼雜湊與檢查統計存入研究資料。

## 2026-11-01：敵人選招入口與更新時序，源碼待建置

接續 [入口與檢查點](enemy-dispatch-analysis.md)，新增獨立唯讀 dispatch context，區分倒數／HP 與原生旗標、排程前 hook、無技能但仍普攻、複合續招、快取、特殊 predicate、override、opcode180 改起始列與普通第 1 列入口。條件 tick 只在明示「到達函式、沒有外部提早返回、其餘狀態不變」時清快取及扣正倒數，不把一次玩家操作直接當成一次 tick。

選招候選另附「假設 fresh selector 已返回該 ID、招式準備之前」的 checkpoint：uint32 行動數 wrap、protected count 至 60000、signed16 回充／上限的原生 clamp 次序、root82 提前負返回、low-u16 成本扣減和 packed compound。缺定義只保留已知前綴；不以 lookup 未讀到當原生無招。新診斷失敗只撤本組，原有行動表／row-zero 候選與 auto 決策維持。

原生研究確認我方傷害／生存與變階段流程會改倒數、selected 或分支旗標，所以當前倒數或一次條件 tick 不能排除下一招。`postPlayerStateKnown`／`nextEntryKnown`／承傷與存活仍 false，尚未開放延後救援、防跳武裝或 L＋心四耐久。多人含 3 人單人續玩仍不取樣。

39 組新指紋與原有 233 組 orb 分開；額外資料每遍上限 4096 bytes／64 reads，雙讀及共用入場／盤面末次覆核。已寫 model／native／session 案例，source manifest、嚴格 generator 與日後打包清單同步。**本批與先前未建置批次尚未編譯、執行測試／GUI／benchmark／generator、dispatch CI 或製作 dylib。0.5.14／CI 87 不驗證這些變更。** generated header、版本及 E:\ipa 舊交付未更新；[研究記錄](../research/orb-enemy-dispatch-20261101.json) 保存證據與靜態核對。

本批靜態核對通過：6 份 JSON 唯一鍵、2 份 Python AST、6 段嵌入式 Python、13 份 C／Objective-C／C++ 字串／註解／括號、79 個本地 include 及 121 個文件連結。272 組 orb（114 操作＋15 舊診斷＋45 L 政策＋32 行動＋27 selector＋39 dispatch）、34 組 battle、17 組 runtime 指紋均與 IDA original／current 及磁碟 Mach-O 位元組、UUID、SHA-256 相符。原有 233 組 orb 指紋、操作／auto 模型、設定及 generated 檔未變；新增 3 個案例入口與獨立失配位元組已核對。結果及正規化源碼雜湊寫入研究 JSON；以上不等同編譯、測例通過或真機驗證。

## 2026-11-01：敵人選招條件分支，源碼待建置

接續 [選招分支分析](enemy-selector-analysis.md)，從已收集的 64 列與 AI 狀態走有界普通選招流程：保留全 0～100 HP 百分比區間、旗標／unsigned 計數／level 條件、有序加權與舊式兩輪。第二輪繼承第一輪狀態，action ID 36 與 opcode 36 分開；未知列不假定跳過，超限不當無招。主候選、加權池候選和第二輪候選保留來源與返回時的 AI 狀態。

結果限定「第 1 列起步、本次 AI 狀態」假設；完整遍歷只表示這個條件集合已涵蓋支援分支。未知／缺定義／非法跳轉／重複狀態／上限一律 partial，不能用已列候選排除危險招。每敵人 512 狀態／256 候選、全取樣共用 4096 步；加權池另按每次加入計入 64 格，重複列不能靠去重隱藏原生池溢出。

複合資料保留重複子 ID、88／141 的「附帶攻擊→異常效果」順序。子 82 跳過與根 82 的負選招 fallback 分開，沒有選到技能仍保留普通攻擊。實際 dispatcher 入口、我方行動後 AI、敵人先後、倒數及承傷／盾／回血仍未知；不延後 required、不預放解覺醒、不啟用 L＋心四耐久。多人（含 3 人單人續玩）仍不取樣。

27 組新指紋獨立控制這層分析，原有 206 組 orb 指紋與遊戲資料讀取欄位不變。詳細頁顯示已分析／未完整敵人數及候選組數，新指紋失敗只清候選；整組 observation 失效則一起撤下。已寫 model／native／session 案例，涵蓋分支邊界、兩輪繼承、池／狀態／候選／共用步數上限、未知效果、指紋隔離、顯示／資料撤下與多人。

**尚未編譯、執行測試／benchmark／GUI／generator、dispatch CI 或製作 dylib；先前所有未建置批次仍未驗證。** source manifest、嚴格 generator 和日後打包清單同步，generated header／版本及 E:\ipa 交付檔未更新。原生證據與靜態核對記於 [研究資料](../research/orb-enemy-selector-20261101.json)。下一步先確認實際入口與行動後 AI 狀態，再接傷害、減傷有效期及回復先後。

本批靜態核對通過：6 份 JSON 唯一鍵、2 份 Python AST、6 段嵌入式 Python、11 份 C／Objective-C／C++ 字串／註解／括號、65 個本地 include、111 個文件連結和 3 個新案例入口。233 組 orb（含 27 新 selector）、34 組 battle、17 組 runtime 指紋吻合 IDA 原始／目前位元組與磁碟 Mach-O、UUID、SHA-256；原有 206 組 orb、操作／自動模型與輸入流程不變，失配案例位元組隔離已核對。已保存正規化源碼雜湊並通過 `git diff --check`；這些不代表編譯、案例執行或真機通過。

## 2026-11-01：敵人行動定義與 AI 狀態，源碼待建置

本批接入 [敵人行動唯讀解析](enemy-action-observation.md)：穩定普通單人取樣時保存目前敵人的實際 catalog／特殊版本參數、64 列行動、72-byte 原始定義與 SHA-256、HP／上限／攻擊／憤怒／倒數和 AI 執行狀態。部分旗標／計數／HP／level 條件以描述保留，opcode 83 保留複合子招次序與重複 ID，88／141 識別覺醒無效／武裝無效及附帶先攻擊。其他 opcode／巢狀／循環／超限明示未知；原生四位元複合 index 未證明在八子招後停止，八個全正 ID 不算完整。

只讀本次載入資料，不呼叫選招器、RNG、getter 或原生執行函式。資料區雙讀，每遍所有敵人共用 192 定義／深度 8／128 KiB／256 次 block 預算，另外核對入場／來源／表頭／phase／wave／key／持珠／手指及最後盤面。與較早戰況觀察的 HP／parts 交叉核對。行動表 dictionary 不進每幀 snapshot；沿用 0.75 秒取樣與 1.5 秒年齡限制。32 組新指紋獨立於 114 操作＋15 舊診斷＋45 L 政策，失配僅清除本組診斷。多人（含 3 人單人續玩）不啟用。

明確區分 raw capture／結構支援與下一回合預測；selected ID 是快取，空表也可能普通攻擊，原始攻擊未換算承傷。`enemyForecastKnown`／`damageBoundKnown`／`survivalKnown`／`spawnIdentityKnown`／`nextFloorKnown` 固定 false。本批未新增延後必要救援、預放解覺醒、L＋心四連耐久或刪 T 的決策。

已寫 parser／native／session 案例，覆蓋空列後續／第 64 列、重複子招與原始後綴、未知／非法／循環／深度／筆數／資料預算、特殊 catalog 鏈、protected／NaN、附帶攻擊、空表不推定零傷害、12 種讀取競態、多敵人及資料撤下／多人隔離。**尚未編譯、執行測試／benchmark／GUI／generator、dispatch CI 或製作 dylib；先前所有未建置批次仍未驗證。** source manifest、嚴格 generator 與日後打包清單同步，generated header／版本及 E:\ipa 舊交付檔未更新。靜態核對與研究證據見 [研究資料](../research/orb-enemy-actions-20261101.json)。

本批靜態核對通過：5 份 JSON 唯一鍵、2 份 Python AST、6 段嵌入式 Python、13 份 C／Objective-C／C++ 字串／註解／括號、75 個本地 include 與 112 個文件連結。206 組 orb（114 操作＋15 舊診斷＋45 L 政策＋32 新診斷）、34 組 battle、17 組 runtime 指紋均吻合原始 Mach-O、UUID、SHA-256；原有 174 組 orb 指紋、決策模型與輸入流程未變。新增 3 個案例入口、選招 lookup 失配案例的位元組隔離及 `git diff --check` 已核對，並保存正規化源碼雜湊。另補 SHA-256 已知向量、完整結構正例、64-bit 高位／short 非法編碼、HP 上限、catalog 循環及直接 phase 22／持珠案例；均未執行。這些靜態檢查不能代替編譯或真機驗證。

下一步是支援足夠的原生選招／fallback、我方攻擊後敵方 HP 分支與傷害事件，再核對減傷有效期、心四回復和後續技能可用性；目前觀察不是存活授權。

## 2026-11-01：武裝無效時補 L，源碼待建置

使用者要求繼續下一步。本批把 [武裝回復 L](assist-recovery.md) 接入普通單人連續模式，新增獨立 `assistRecoveryL` 開關。舊設定和一般策略預設關閉，雨龍兩份整包及手動開場後策略庫預先開啟。技能／必要救援照原順序先完成，再以本次新讀取的有效 L、潛覺及屬性枚舉足量 L；保留所有原目標和心珠條件，不刪光 T，不推定存活。多人及 3 人單人續玩不套用。

IDA 確認每組 L 的攻擊旗標、六格有效提供者、重複屬性去重和不同 L 組累加；原生由下往上的列座標不需要額外排除現有 L 方向。新增 45 組政策指紋與既有 114 操作／15 診斷指紋隔離。只讀新 action evidence，不借診斷快取、不呼叫原生 getter 或初始化 CD。原生佇列完整容量上界未證明，預測不能當保證，也不提前計入武裝恢復後的覺醒。

同色 T＋L 至少 10 顆；獨立精確形狀會先檢查總珠數，T／L 再核對必要分隔空間。最多 12 個顏色／組數配置共用原一次求路預算，候選選中後獨立重播全部目標。求路期間節流重查、每次輸入前及座標換算後重新核對，失配停止並保留持珠放手。完成後需下一個穩定回合讀到無效回合為 0，才撤下臨時 L；殘留／再次施加／未知則停止，不自動重試。

已補寫 native／solver／planner／profile／session／config／GUI 磁碟交易回歸，包含第二顏色候選、三種盤面四方向 L、多 L、來源與競態、開場綁定、執行途中取消、實際結果確認及多人隔離。**尚未編譯、執行測試／benchmark／GUI、執行 generator、dispatch CI 或產出新 dylib；0.5.14 不包含本批。** 靜態檢查記錄與原始位元組證據見 [研究資料](../research/orb-assist-recovery-20261101.json)。下一步仍是敵人行動分支／下一擊、有效減傷與回血下界，之後才開放 L＋心四而暫停輸出的耐久決策。

本批靜態核對通過：10 份 JSON 唯一鍵、2 份 Python AST、6 段嵌入式 Python、29 份 C／Objective-C／C++ 字串／註解／括號、136 個本地 include 與 119 個文件連結。174 組 orb（114 操作＋15 診斷＋45 政策）、34 組 battle、17 組 runtime 指紋均與原始 Mach-O 位元組、UUID、SHA-256 相符；原有 129 組 orb 指紋及原有 automation 比較未變。新增 5 個案例入口、27 個不重複 GUI 步驟名及 `git diff --check` 已核對，結果及正規化源碼雜湊已存研究 JSON。這些檢查不執行測例，不能代替編譯或真機驗證。

## 2026-11-01：單人開場讀取中斷回歸、戰況唯讀診斷，源碼待建置

最新 0.5.14 裝置紀錄為普通單人 mode 1／source 0／selector 0。雨龍開場第 3 步啟動後因「戰鬥記憶體範圍未通過讀寫保護校驗」停止，稍後第 3 步已確認完成；複製時盤面恢復 phase 2／6×5，`canOnce=true`，自動保持停止。保留的失敗 phase 0／尺寸 0 是未讀預設，不能解釋成真的空盤；複製時充能也不能回推失敗當時。與 `6913f2d` 已保存、尚未建置的過大尾端保護範圍修正吻合，但紀錄無 VM region，仍不能證明確切失敗頁。

本批補寫單人 phase 2／22 尾端映射及真實核心／彈窗保護拒絕案例，以及第 3 步讀取失敗→停止→原生技能稍後完成→確認第 3 步→保持停止→明確開始只接第 4 步的 session 回歸。沿用既有修正，不再放寬真正校驗失敗。去識別記錄見 [單人開場研究](../research/orb-opening-read-20261101.json)。

按「下一步」接入 [戰況唯讀診斷](battle-observation.md)：目前敵人 HP／四類效果、暫時武裝無效、有效解武裝 L 資格、本體／武裝 CD 與充能差；診斷不呼叫原生 getter、can-use、選擇或施放。CD 只讀技能表與已初始化的關卡修正，正式與快取技能階段分開。動態 L 追加、武裝變體等不完整資料明示未知。尚未實作敵人行動圖／下一擊傷害、盾／回血結算、預放技能或 L＋心四連耐久決策。

轉珠監看啟用後，穩定普通單人盤面約 0.75 秒取樣一次；前後收集及入場／phase／wave／key／表來源／持珠核對，新場／動畫／持珠／讀取失敗立即撤下，超過 1.5 秒不發布舊數值。失效不重設取樣間隔，避免盤面／技能頻繁變化或間歇失敗造成過密輪詢；未知 L 資格不輸出成 false。詳細頁及複製 log 新增觀察與未知範圍。額外 15 組指紋獨立於既有 114 組操作 gate，失配只使診斷不可用；不新增 auto 停止條件。多人（含 3 人單人續玩）不啟用本套單人診斷。原生證據見 [觀察研究](../research/orb-battle-observation-20261101.json)。

已補寫 native／session／GUI 回歸與 source manifest／嚴格 generator／日後打包清單。**本批及上一批尚未編譯、執行測試／GUI／效能量測、更新 generated header、dispatch CI 或製作 dylib。0.5.14／CI 87 不能驗證上述變更。** 靜態檢查結果另記於研究 JSON；下一次明確「編譯測試」一起驗證，真機要點見 [測試清單](device-testing.md)。

本批靜態核對通過：6 份 JSON 唯一鍵、2 份 Python AST、6 段嵌入式 Python、16 份 C／Objective-C／C++ 源碼字串／註解／括號、87 個本地 include 與 97 個文件連結。114 組既有 orb 操作＋15 組可選診斷＋34 組 battle＋17 組 runtime 指紋均與原始 Mach-O 位元組、UUID、SHA-256 相符，既有操作指紋與決策模型未變；新增案例入口、去識別 log 子集及 `git diff --check` 已核對。結果和源碼雜湊寫入兩份研究 JSON；這些檢查不能代替編譯、執行回歸或真機驗證。

## 2026-10-31：敵方行動預判與技能排程，設計待實作

新增 [敵方行動預判與技能保留設計](enemy-aware-automation.md)，回應封覺醒後有依據地續轉，以及雨龍隊解覺醒／禁消位在武裝蓄滿前預放再充回的需求。已對照目前的敵方效果讀取、HP、必要規則、原生技能二選一與充能來源，分成唯讀行動圖、完整分支與傷害界限、能力截止時間、技能保留及候選路徑存活核對。首期先做唯讀預判／充能窗口，再做已知事件的防跳武裝，最後才以完整存活證據允許延後必要救援。**本次只保存設計，尚未新增敵方 AI reader、資料表、預放技能或放寬 auto 停止條件；文件內驗收項目亦尚未實作／執行。**

追加武裝無效時的 L 消等臨時機制目標：雨龍基本模板第 3 格已配置潛覺 48，但自動需要核對實際有效的潛覺／L 覺醒／屬性、剩餘回合與解除時序，不能只按模板或一律加光 L。先評估與光 T／心四連共同達標；不夠珠或存活未知時不擅自刪掉減傷／回血條件。暫時無效與武裝被消耗／移除分開；解除後重讀 HP、覺醒及技能窗口。設計把這項排在首期唯讀之後，無需等待完整敵方 AI 才開始支援。

使用者進一步指定雨龍隊可「L＋心四連耐久一回合，再輸出」。設計增加一次授權的修復耐久分支：光 T 只有在不是該回合存活必要條件時才暫停；核對獨立有效減傷、實際回血下界、所有敵方行動與下回合技能可用性，執行後重新讀狀態才恢復輸出。沒有把首消心四連、畫面舊盾或「不消 T」當成已證明可活／不會意外擊殺。

## 2026-10-31：3 人單人續玩與轉轉搜尋，源碼待建置

同批追加兩份 0.5.13 紀錄及使用者新要求：**心四連政策擴及猛毒**。沿用既有 `allowPoisonWithHeartFour` 設定鍵；原本已開啟的策略在下次新版本會同時允許毒與猛毒，只要每個轉轉相位都有首消精確心四連。預設仍關閉，既有 false 不會自動開啟。邪魔原已可消，爆彈可消但仍須首批全消；荊棘接觸的即時 HP 預算、不可消及其他原生規則仍獨立生效。搜尋排序、純評分快取、session 預覽／放手覆核、設定說明及獨立 oracle 一併更新，不把已允許的猛毒數量排在目標／Combo 前。未估算實際毒傷害與回血。

第二份是 5×4、12 光 8 心、轉轉在零起算 19、4% 荊棘在 14，開斜轉，800 ms／177,582 候選仍只有心四連。按現有保守 T 同色邊界規則，T 與異色四連的「T 邊界＋四連」聯集至少要 8 格非光；轉轉變光只剩 7 格，因此有幾何必要條件直接排除。新增 `IncompatibleGoals` 與珠色比例提示，在求路前判斷所有相位的必要分隔數；刻意忽略路徑／荊棘／固定格限制，只在更寬鬆的任意布局亦不可能時拒絕。不把一般搜尋逾時當成無解，也不改原形狀規則。已寫獨立座標幾何枚舉、八格分隔的可解邊界、session 提示與換目標恢復案例；[密集盤面研究](../research/orb-dense-spinner-20261031.json) 保存本次 HP，較早三次執行缺少當時 HP，未套用最新數值。

第三份保存的搜尋紀錄為 6×5、7 光 7 心、六格轉轉（2／3／4／20／21／22），無荊棘，開斜轉；800 ms／194,412 候選仍缺 T。此盤未有無解證據；外層 snapshot 已不保留舊路徑，分析依 saved searchTrace。新增某目標完全沒有相位穩定模板時立即回退至逐相位提示，避免主輪對該目標沒有導引。它與先前四盤合為五盤比較輸入，保留各自斜轉及政策設定；最終六相位檢查不變，改善仍未量測。當前 auto 的停止另由規則 5 的缺光門檻跨相位引起，不能與保存的單次求路失敗混為一談；本批未放寬技能觸發，後續策略語意見敵方排程設計。

使用者回報 3 人兩位隊友斷線變灰後不能「轉一次」，並提供另一份 0.5.13 搜尋紀錄要求檢查算法。這批接續累積源碼；**尚未編譯、執行測試／效能比較／GUI、更新 generated header、dispatch CI 或製作新 dylib。下方 0.5.14／CI 87 不包含本節變更。**

3 人紀錄的 battle 已讀到 phase 2／mode 7／source 0／selector 2；orb 先在記憶體保護範圍失敗，席位、旗標、計時零值均未讀取。舊 orb 要求 `impl+0x92000` 到 `+0xc0000` 整段可讀寫，範圍超出實際讀取；已改為與 battle 相同、到 `+0xbe000` 的核心，並對範圍外的兩個實際彈窗指標各自校驗可讀寫／不可執行。紀錄未提供 VM region，不能宣稱是哪一頁失敗。

IDA 確認 mode 7 的原生單人續玩會載入本機六格隊伍、切 selector 2、清除網路旗標／同步步驟並恢復操作階段。新增獨立「3 人協力・單人續玩」分類：仍核對保留的本機席位、status 3、descriptor／隊伍來源、busy、彈窗及 recovery bit 0x40，使用原生轉珠時間，不再要求已停用的協力回合餘數與線上倒數。同場只接受 1→2，撤銷舊求路／點擊／持珠；反向及未知切換繼續停用，新場沿用已校驗入場識別重置。只開放明確點擊一次，連續及技能／套隊／計時／BGM 寫入仍受原單人限制。裝置實際的保留席位與 status 尚待確認。詳見 [續玩研究](../research/orb-multiplayer-solo-20261031.json)。

另一份 6×5 紀錄有 7 光、7 心及一格轉轉；800 ms／48 步的 thorough 搜尋實際用了 714 ms、162,618 個候選、四輪／兩次回溯，回報 5 Combo 但只有心四連，未執行。預測光 T 緊貼轉轉，光相位會被既有同色邊界規則拒絕；不能把這個保守規則解釋成一定多消第六顆珠。新增讓無荊棘的「轉轉＋多形狀」也先重視困難形狀；另以最多 4,096 格、完整顏色陣列比較的每輪快取重用相同盤面評分。快取只保存純評分，路徑接觸／心四連要求另行套用，換搜尋輪次失效；session 仍獨立重播及不經快取驗證全部轉轉相位。時間與步數上限維持。

新增 `evaluationCalls`／`evaluationCacheHits`，僅計候選評分，不含 session 最終驗證。保存 [去識別盤面資料](../research/orb-spinner-search-20261031.json)，補寫 [效能比較腳本](../research/orb_spinner_search_benchmark.py)，以同一 probe 對舊／新源碼交替重跑五盤，記錄達標率、Combo、路徑長、耗時中位數及快取命中。舊 header 沒有的計數回報 null；不借裝置耗時宣稱桌面加速。**新算法是否解出搜尋未達標的盤面，以及速度改善，均未量測。**

已補寫 model／native／session／overlay 的三席續玩、保留兩席模式、尾端／彈窗保護、明確點擊、轉換撤銷、反向 latch、重新入場、metadata／座標競態及隊長助人來源案例。solver 新增原路徑仍拒絕、原預算內達標的待驗收案例、六相位獨立 oracle、快取計數／隔離、取消與逾時案例；全部為已寫未跑。新增七組原生分支指紋使 orb 共 114 組，manifest、嚴格 generator 及日後打包來源已同步。

本輪靜態核對通過：7 份 JSON 唯一鍵、3 份 Python AST、build／GUI 內 6 段 Python、32 份 C／Objective-C／C++ 字串／註解／括號、118 個本地 include 與新增案例入口，27 個不重複 GUI 步驟名稱。114 組 orb＋34 組 battle＋17 組 runtime 指紋均與原始 Mach-O 映射位元組、UUID、SHA-256 一致，新增七組亦與 IDA 擷取一致。六個盤面資料與三份原 log 核對相符；`git diff --check` 通過。產生檔及版本未更新，workflow 保持手動。結果與正規化源碼雜湊保存於上述三份研究 JSON；這些檢查不等同編譯、執行測例／形狀枚舉或量測效能。日後明確建置時先集中執行新增與既有多人／形狀／毒／荊棘回歸，再進行效能比較、iPhoneOS 編譯與真機驗收，順序見 [測試要點](device-testing.md)。

## 2026-10-31：0.5.14-orbs 編譯與自動測試完成

使用者要求調查 4 人完成後進 3 人一直停用、重開 app 才恢復的問題，再編譯測試。[CI 87](https://github.com/hugotang/padcheaper/actions/runs/41202426621) 已通過本批完整 macOS 原生／session／model／solver／規則／config／策略測試、iPhoneOS arm64 編譯與嚴格簽章、瀏覽器及 Scene／舊式視窗的首次與重啟共四份 GUI。下方先前源碼段落與研究 JSON 保留建置前歷史，本節及交付 `verification.json` 才是此次自動驗證結果。

源碼缺陷是 orb engine 只在成功讀到非關卡場景時清除多人模式記錄；下一次讀取先以舊模式攔截，尚未取得新入場識別。漏讀大廳時，4→3 會被當成同場異常而持續停用。已改用完整覆核的遊戲影像／帳號 epoch／非零入場 hash 限定場次，讀取成功後才發布新模式；同場 mode／selector／樓層／記憶體位址改變不解鎖。新場次撤銷舊求路、點擊及持珠權限；按鈕恢復不自行轉珠。本次沒有裝置中間紀錄，不能以 fixture 通過宣稱真機症狀已消失。

同一 production engine 的 3／4／8 人各組切換、重用記憶體／token、漏讀大廳、既有 latch、空 hash、載入中、早晚識別競態及新手勢案例均已執行通過；session 在新場取消舊 worker／持珠，同一浮動介面恢復後仍需明確點擊。先前固定隊長總筆數／專用技能、手動入口與複製時重讀、其他玩家退出／重連初始化案例一併通過。詳見 [跨場次研究](../research/orb-multiplayer-entry-20261031.json)、[更新說明](release-0.5.14.md)。

Windows GCC 的 input／battle／preset／badge／timer 與 orb model／solver、五個 generator、leader catalog 及 formation 測試通過。43 份 JSON、Python／建置摘要 AST 與 diff 檢查通過；原始 IPA 的 158 組指紋（orb 107／battle 34／runtime 17）、UUID 及 SHA-256 全部吻合。本機測試依賴與最終 CI 源碼一致，macOS 原生與 UIKit 測試另由本次 CI 完成。

四份 GUI 均為 `phase=done`、`success=1`、零 failures；已檢視本次產出的收合／展開、橫向、精確珠數手動編輯、設定與瀏覽器截圖。它們是 fixture 視窗，未執行 PAD 真機多人同步。

二進位來源 `b298cce8ec56319cb562a14d9b3e9a92dfd4cd4b`，大小 5,039,600 bytes，SHA-256 `dffdb4c49f895787eacb8301b85ff1d28ba9572265575d80f864879f0c93adb4`；iPhoneOS arm64、最低 iOS 15.0。交付目標為 `E:/ipa/PADCheaper-0.5.14-orbs` 及同名 ZIP，所有舊版不覆寫。二進位、manifest、配置及研究 JSON 保持 CI 原件，只補齊文件結果、驗證證據與套件連結。

真機優先驗收不重開 app 的 4→3、他人回合停用、再次輪到自己需再點一次；接著測 3→4／重複 4 人、固定隊長與額外助人、其他玩家退出後可用、本機失連／結算／持珠重置仍停止。多人同步與真機輸入尚未驗證，`device_verified=false`；詳見 [測試要點](device-testing.md)。

## 2026-10-31：4 人其他玩家退出後誤等同步，源碼待建置

使用者確認 4 人對戰中其他玩家斷線／退出後，本機仍可手動轉珠，但浮動「轉一次」顯示等待多人同步或連線恢復。這次沒有停用當下的數值紀錄，不能確定裝置走了哪個分支；IDA 已找到兩個具體過度限制：所有非零同步狀態均被拒絕，以及退出完成後保留的 `0x10000` 標記被當成全局阻擋。

原生競技 dispatcher 對同步 5（其他席位恢復）及 15（退出完成）回傳不阻擋；同步 5 的 step 0 會清除持珠，之後進入 step 2，競技模式略過協力彈窗。同步 15 回到 0 時設置 `0x10000`，原生另用退出席位與顯示隊伍比較，不能只憑旗標推定本機退出。來源、分支與限制見 [退出研究](../research/orb-multiplayer-peer-exit-20261031.json)。

新增 `PHOrbMultiplayerLocalReady`，供 model、原生讀取提示與 session 共用。只對 4 人接受已初始化的 5／step 2；15／step 0 或 2 及保留 `0x10000` 必須額外核對退出席位在範圍內、不是本機，且 descriptor 狀態為原生 5／6。本機仍須 status 3、有效連線、phase 2、本機視角、開始倒數完成、計時有效、未結算及完整盤面／手指／隊長校驗。3／8 人沿用既有可用性規則；沒有清除原生旗標、呼叫網路 pump 或更改計時。

新增兩個唯讀 offset（同步子步驟、退出席位）並納入雙讀，退出席位未界限檢查前不讀 descriptor。紀錄新增 `syncStep`、`disconnectKnown`、`disconnectSeat`、`disconnectStatus`、`localReady`；UI 觀察到另一個退出席位也會加入既有最多 16 筆歷史。補入 11 組 64-byte 原生分支指紋，orb 指紋總數 107；嚴格 generator 與日後打包研究清單同步。

補寫 model／native／session／浮動介面案例：所有 4 人本機與退出席位組合、同步初始化、退出標記保留、雙讀及座標轉換競態、求路／持珠中其他玩家退出、第二次明確點擊、收合狀態、本機斷線／倒數結束及原生清掉持珠。原生清除已選 token 後撤銷舊手勢；恢復可用不自行開始。隊長資料仍不可用時繼續要求處理該原因。

靜態檢查已通過：5 份 JSON、2 份 Python AST、6 段嵌入式 Python、16 份 C／ObjC／C++ 的字串／註解／括號與 71 個本機 include；107 組 orb 與 34 組 battle 指紋均吻合工作區 Mach-O，包含新增的 11 組退出分支。UUID／SHA-256、共用判定與雙讀欄位、測試入口及 `git diff --check` 已核對，結果及源碼 hash 保存於退出研究。這些是格式、字面與來源比對，不等同編譯或案例通過。

**本批只做源碼審閱與靜態檢查；尚未編譯、執行新增案例、更新 generated header、dispatch CI 或打包新 dylib。** 0.5.13 交付與先前 CI 不涵蓋此修正；下一次明確建置時與固定隊長／手動入口變更一起驗證。真機要點見 [待驗收清單](device-testing.md)。

## 2026-10-31：固定隊長的手動入口與 GUI 驗收，源碼待建置

接續 `9a041cb` 的固定隊長修正，介面審閱發現兩個入口問題：多人隊長讀取失敗、尚無手動目標時，選「指定形狀」仍走隊長複製入口而被擋；「用這些條件自訂」則可能使用上一個 0.15 秒刷新週期的資料。已把首次手動選擇改為獨立草稿，取消或儲存未確認不改原設定；模式切換與自訂點擊重新取得目前 snapshot，忙碌／輸入異常／設定不可用時不開頁。複製隊長條件只採最新可用且非空的基本條件；手動起步不帶入舊隊長或暫時追加的心珠條件。

補寫 GUI 案例：從載入的測試 dylib 解析固定 Royal Oak／Fagan；模擬資料在刷新與點擊之間失效／換隊長；讀取失敗仍能首次開啟手動頁，取消不寫設定；複製 Fagan 的三色＋首批精確五顆、顯示固定版本／無助人隊長技／任意珠種限制，改為六顆兩組並確認原 plan 未修改。未確認儲存保留草稿，改接實際 runtime 寫入 `config.json` 後才關頁，重新開啟與取消修改保留精確語意，最後還原原目標。浮動列另涵蓋讀取失敗原因、恢復時保持收合、不自動啟動及明確點擊才送一次 action。待 GUI 執行時輸出 `orbs-fixed-exact-draft` 畫面。

靜態檢查通過：5 份來源字串／註解／括號、21 個本地 include、27 個不重複 GUI 步驟名稱、GUI 腳本內 5 段 Python AST，以及測試 dylib 符號、固定角色／技能來源、截圖收集入口及 `git diff --check`。既有產生檔仍為上一批資料，workflow 保持手動；檢查記錄在 `.build/ida-multiplayer/leader-ui-static.json`。這些僅確認來源與連接，不能代替 Objective-C 編譯或 GUI 實際執行。

**這批尚未編譯、執行 GUI／測試套件、產生索引、dispatch CI 或打包新 dylib。** GUI 使用值型 fixture，呼叫實際離線解析器與設定儲存，但不驗證原生記憶體讀取、多人同步或遊戲輸入；真機核對仍見 [測試要點](device-testing.md)。

## 2026-10-31：0.5.13 的 4 人隊長讀取失敗，修正源碼待建置

新版裝置紀錄顯示 mode 11、本機第 4 席、phase 2、盤面／輸入窗口／倒數／連線都正常，唯一 blocker 是 `leaders-unavailable`；`leadersValid=0`、整組 `leaderContext` 未發布。這證明停用發生在原生隊長讀取階段，尚未進入離線技能解析。原紀錄沒有失敗步驟或卡片 ID，不能單靠它確定是哪一個檢查失敗；完整帳號／裝置資料不加入 repo。

使用者補充 4 人助人格只有主動技能、隊伍並非普通編成。[GameWith 模式說明](https://xn--0ck4aw2h.gamewith.jp/article/show/407676) 確認關卡指定隊長，玩家從候選選四名隊員，avatar 另提供主動技能；「無助人隊長技」另有已核對的原生 active=0 應用分支支持。不能以普通圖鑑號碼的隊長技替代固定版本。

IDA 找到確切的來源錯誤：`save+0x5ef158` 只是普通卡片 ID 的上界，`save+0x5ef15c` 才是含特殊版本的配置總筆數。`0x10068DD10` 在普通範圍之後放置變體，`0x10052F558` 使用總筆數建立 `record+828` 鏈。0.5.13 的 `LeaderParameterMatches` 卻把每個鏈節限制在普通數量內，因此正常的固定版本會被拒絕；舊測試把假變體塞在普通範圍內，沒覆蓋原生配置方式。這是已證實的靜態缺陷，但尚不能代替使用者這次隊伍的修正版真機結果。

已改讀獨立總筆數，校驗數量關係、上限、溢位及完整唯讀記憶體範圍，用它限制鏈節，最後重讀總筆數避免途中換表。仍核對完整卡片 ID、精確參數指標、本機來源與整組雙讀；單人沿用普通卡片路徑。新增欄位和三組原生指紋，orb guard 共 96 組，workflow 仍只有手動 dispatch。

另外新增 `leaderContext.read` 及 `onceReadiness.leaderRead`：保存失敗階段、第一次／第二次／最後覆核、可見格、普通／總筆數、當次卡片／技能與來源等數值，不保存程序指標、解碼金鑰或帳號。診斷與有效隊長資料分開；失敗仍不發布半組或舊隊長。歷史在失敗步驟改變時保留一筆，沿用 16 筆上限；已開啟操作窗口的讀取錯誤亦不再只提示等待自己的回合。

讀取修正後另發現資料缺口：原索引只收錄普通角色引用的隊長技；同 revision 原始 `ja-card.json` 有 1,455 筆可辨識的固定版本，其中 117 筆引用了未收錄的 113 個隊長技能。新增 `ios/data/fixed-leader-skills.json`，只抄錄這些角色的原生 ID／名稱／技能及 325 筆必要技能參數，不含帳號資訊或上游程式。授權建置時 `generate_leaders.py` 檢查來源 revision／雜湊、重複 ID、依賴完整性及循環，再用現有保守解析器補入；普通 7,724 筆 profile 保留原件，不覆蓋成新的推測結果。

固定專用技能的 `1023` 任意珠種條件以明示的六色子集規劃，並不把其他未知遮罩截成六色。type 235 的精確長度新增 `exact` 目標，依首批實際消除群組恰好 N 顆判定，不限直線／L／十字／T；最少 N 顆、精確四連及其他形狀保留原有語意。原生 `0x10006B0BC` 分別保存最少／精確值，`0x1005FC5CC` 分別比較 `>=`／`==`。精確目標不計後續盤內連鎖，提示保留此限制；毒／爆彈、不可消與轉轉相位等規則維持。

4 人額外技能助人只核對其有效主動技能身分，不要求未使用的隊長欄位有效；內部助人隊長技能固定為 0，顯示不提供助人隊長技。fixture 使用真實固定 `9008388`／技能 `35997` 及 avatar 主動 `36861`。補寫普通範圍外固定隊長、多節鏈、壞總筆數、換表競態、零／未收錄技能、額外助人、診斷恢復／離場、真實 Royal Oak／Fagan 專用條件、精確數量／合併／落珠／轉轉／不可消／三種盤面一步求路及資料完整性案例。資料收錄不等於所有固定活動技能均受支援；未知 type 仍明確停用。

靜態檢查已通過：10 份 JSON 唯一鍵與來源雜湊、14,229 筆普通角色對照、117 筆固定角色／113 個技能根／325 筆原始依賴一致，最大引用深度 2。96 組 orb／34 組 battle 指紋格式正確，新增三組與工作區 Mach-O 的映射位元組、SHA-256 及 UUID 相符。5 份 Python AST、建置腳本內一段 Python、19 份 C／Objective-C／C++ 的字串／註解／括號與 include／案例入口、29 個診斷階段及 25 個欄位、`git diff --check` 及手動 workflow 均通過；這些不等同編譯或執行測試。審閱亦修正新案例的首批心三連與轉轉初始顏色，避免測到不相干的條件。

**本批只累積源碼、案例及靜態證據；未編譯、未執行案例／generator、未 dispatch CI、未出新 dylib。** 下方 0.5.13／CI 86 不驗證本節變更；既有 `E:\ipa` 檔案保持原件。新證據與待驗收見 [固定版本總筆數研究](../research/orb-multiplayer-leader-capacity-20261031.json) 及 [真機測試](device-testing.md)。

## 2026-10-31：0.5.13-orbs 編譯與自動測試完成

使用者要求最後審閱後編譯測試；[CI 86](https://github.com/hugotang/padcheaper/actions/runs/41183970392) 已通過本批完整回歸、macOS 原生／session／規則／config／策略、iPhoneOS arm64 編譯、嚴格簽章、瀏覽器及 Scene／舊式視窗初次與重啟共四份 GUI，零 failures。本節為最終驗證結果，下方源碼與研究 JSON 的「已寫未跑」保留開發時的歷史狀態，不能替代這次 CI 記錄。

Windows GCC 15.2 的五組 C model、完整 orb solver／model、Node 編隊及六項 Python 隊長資料測試通過；五個 generator 均成功。原始 JP PAD 23.6.0／106878 IPA 的 93 組 orb、34 組 battle、17 組基本指紋共 144 組全部相符；22 份 JSON 與 Python／打包／手動 workflow 靜態檢查通過。本機結果對應的 production 及本機測試來源與最終 CI 一致；之後只修正 macOS session 案例的清理時序斷言。

本機首次編譯發現共用 leader fixture 的 C 寫法 `{0}` 觸發 C++ 嚴格初始化警告，改為全結構清零後編譯與求路／模型通過。CI 85 的原生與策略匯入通過，session 只有三種模式的「結算時點擊」即時 busy 斷言失敗：afterFrame 保留已提交幀標記，停止後下一幀才清理。案例改為先確認立即撤銷 once／automatic 意圖且沒有新 arm／stage，再於仍在結算的下一幀確認 idle、沒有重送 begin／release，最後才加入下一盤；正式狀態機保持原行為，最終整套已重跑通過。

新案例覆蓋 4 人保留 submitted 位元的下一盤恢復、3／8 人原旗標判定、連續兩次明確點擊及不自動啟動；metadata 放手保留真實盤面、最多 16 筆 UI readiness 狀態與離場保留；各多人席位的當前隊長／助人、固定版本原生技能、4 人額外技能助人、未知資料與來源變更取消；閒置顯示及複製目前條件。單劍八案例覆蓋匯入往返、七步順序、兩件消耗武裝、每盤 6→1→2 三技、卯之花未就緒時等待及第六盤模擬就緒、必要吸收／異常救援失敗停止。冷卻、回血及完整倍率仍須實機核對；fixture 不模擬實際遊戲技能效果。

四份 GUI 均為 `phase=done`、`success=1`、零 failures，並已檢視相同來源的收合／展開、橫向、設定／模板與瀏覽器截圖。Scene 橫向排列及舊式視窗直向流程通過；舊式視窗真機旋轉、實際檔案提供者與 LiveContainer 觸控仍待驗收。

二進位來源 `e45a6f189eb3f49eba0578922b1b9f09ca6656a6`，大小 5,005,792 bytes，SHA-256 `9ed27d36ea9906d3bb840b5e44f73ac6fee481e3ac49a8dddeab7a2406b3457d`；iPhoneOS arm64、最低 iOS 15.0。目標 manifest、所有模板 JSON、config 範例與研究資料保留同來源 CI 原件，文件另行補充結果。交付資料夾 `E:\ipa\PADCheaper-0.5.13-orbs` 及同名 ZIP；舊版不覆寫。完整證據及差異來源見交付 `verification.json`。

真機先驗收 4 人第一盤完成 → 結算停用 → 下一個可操作盤面恢復 → 第二次明確點擊 → 第三盤不自動轉；再測 3 人交棒、8 人換盤、三模式隊長條件與斷線／背景／手指介入。單劍八在單人匯入獨立配置，核對七步開場、三技供珠、第六盤回血交接及救援不可用時停止。多人同步、原生技能效果及裝置互動尚未驗證，`device_verified=false`；詳見 [測試要點](device-testing.md) 與 [更新說明](release-0.5.13.md)。

## 2026-10-31：4 人下一盤「轉一次」誤停用，源碼待建置

使用者回報 0.5.12 完成一次 4 人轉珠後，下次盤面已可手動操作，浮動「轉一次」仍停用；紀錄稍後才複製。當次歷史確認 36／36 次交換、本機 began／release 成功與無 input fault，但複製時已無目前盤面，所以不能把零值視為停用當下狀態，也不能據此宣稱多人同步已通過。

IDA 原生分支確認一個會造成此症狀的判定錯誤：放手設置 networkFlags 的 bit 1；`0x100013440` 對 4 人直接回傳，保留該標記，8 人才走清除分支。舊版三種模式共用 `0x21` 允許遮罩，會把 4 人後續可操作盤面的 flags 3 誤判為同步未完成。新增共用 `PHOrbMultiplayerNetworkReady`，只把 4 人允許遮罩改為 `0x23`；3／8 人維持 `0x21`。仍須 active bit、phase 2、resolvePending 0、本機席位／視角、連線、時限、盤面及手指校驗。只讀取標記，不清除或改寫原生狀態。

修正另一項診斷問題：phase 2 的多人放手回報也可能只有身分／持珠 metadata，沒有讀到珠子。現在只有完整 token table 才更新 `observedBoard`，否則保留最後真實盤面，另記 `observedRead`、`observedBoardPreserved` 及 `observedMultiplayer`，避免誤寫為全火盤。新增 `onceReadiness`、外層 `runtimeReadiness` 與最多 16 筆 `onceReadinessHistory`；保留 UI 觀察到的停用／恢復狀態、讀取原因與時間，離場後仍可查，並非逐幀完整紀錄。

補寫三種模式「第一次完成 → phase 2 結算 → 下一個本機盤面 → 第二次明確點擊」的 model／native／session／overlay 案例，檢查不自動 arm、3 人先等其他玩家、4 人保留提交標記、3／8 人其他旗標繼續拒絕、放手歷史與讀取歷史上限。另修正新隊長 session 案例在檢查閒置資料前未開啟唯讀監測的設定。新增兩組 64-byte 原生分支指紋，連同隊長擴充共 93 組 orb 指紋；來源與待驗收見 [下一盤研究](../research/orb-multiplayer-next-board-20261031.json)。**目前只完成源碼與靜態核對，全部新增案例仍未執行；尚未編譯、dispatch CI 或製作新 dylib，修正需下一版真機確認。**

## 2026-10-31：單劍八獨立配置及多人隊長解析，源碼待建置

依使用者指定順序，先完成 [CIEL × 尤皮莉絲、更木劍八 1 體獨立版](../templates/halloween-ciel-gamewith-579537/kenpachi-1.md)，再加入 [3／4／8 人本機隊長／助人盤面解析](orb-multiplayer-once.md)。**本批尚未編譯、執行測試套件、dispatch Actions 或打包新 dylib；下方 0.5.12／CI 84 是之前一批的結果，不涵蓋本節變更。** 已交付檔維持原件。

單劍八版使用獨立策略 ID `halloween-ciel-gw579537-kenpachi-1`，第 5 格為卯之花八千流 #14061。新增完整整包、編隊、手動開場後普通策略與來源記錄；文章單劍八頁籤的六格本體／武裝／等級／覺醒／潛覺及七步開場已核對。開場第 6 格尤皮莉絲餅乾罐及第 5 格伊爾米娜餅乾各自確認消耗。最後卯之花的 charge 歸零，正常每盤蓄一回合時第 1–5 盤由醫療水五回合回血銜接，第 6 盤才到卯之花 CD5；這是冷卻算式，實際持續時間與回血覆蓋仍待真機驗證。

每盤保留尤皮莉絲 → CIEL → 赤頭巾三個必要本體技能，即使盤面足珠亦不省略；尤克斯＆米亞循環排在供珠前。卯之花蓄好使用，供珠後仍有覺醒無效或暗／心不可消時另要求救援；三條卯之花規則不共用確認組，避免可選回血施放掩蓋殘留異常。單劍八只回應兩種必要吸收救援，沒有雙劍八固定輪替，CD4／兩回合效果仍可能有空窗。未消耗的九兵衛武裝蓄滿亦可能擋住本體。形狀目標採暗兩組＋首消心四連；不保證完整倍率、回血或每層機制。

多人解析只讀目前本機窗口的隊長／助人，核對席位／顯示隊伍／descriptor、protected 來源位置、永久／暫時型態、當前參數及實際隊長技能 ID。固定隊伍同圖鑑號碼的不同版本按原生技能查離線索引，不借普通卡的隊長技；未收錄或未支援就停用整組規劃。4 人額外技能助人 `10000000` 必須符合原生 inactive 旗標、來源與選取的私有記錄，明列其不提供助人隊長技；一般助人讀取失敗不當成空條件。完整雙讀及外層窗口重查後才發布，來源改變會取消舊求路、首次按下及後續移動；同一窗口僅允許放開自己持有的珠子。

面板閒置顯示目前 `liveLeaderPlan`，自訂頁複製目前條件，搜尋／執行歷史保留當時的 `leaderContext`，不混用舊達標數。診斷含來源位置、原生 catalog／skill、型態與額外助人資訊，沒有程序指標。新增七個唯讀欄位及十四組 64-byte 指紋，manifest／嚴格 generator／打包來源同步；隊長擴充使 orb 指紋由 77 增至 91，加上上述下一盤修正兩組，共 93 組。新增 [原生研究](../research/orb-multiplayer-leaders-20261031.json) 保存推導、限制及待驗證項目；不呼叫原生 bank getter、network pump 或技能函式。

本批連同下一盤修正的靜態核對通過：16 份 JSON 無重複鍵；兩份 generator 及打包 Python AST；七步開場／九條循環、完整整包與編隊／普通策略一致、固定 catalog 與文章快取雜湊；93 組 orb、34 組 battle 指紋格式與雜湊及 manifest scope／欄位／必需 guard 集合；新增 16 組（隊長 14、下一盤 2）與 IDA 記錄及 workspace Mach-O 位元組／UUID／SHA-256 一致；23 份源碼字串／註解／括號配對及 include／案例入口核對。未執行 generator、C／Objective-C 編譯或測試套件。靜態結果與源碼雜湊記於上述研究及 [模板來源記錄](../templates/halloween-ciel-gamewith-579537/kenpachi-1.reference.json)。

已補寫獨立配置匯入往返、七步順序、兩件消耗、每盤三技、第六盤卯之花就緒、吸收不可用及異常殘留停止案例；多人案例涵蓋所有本機席位、mode 7 剩兩席、普通／固定版本／額外助人、未知資料、來源交換／變身、雙讀及輸入競態、停止放手、目前條件顯示與複製。**全部新增案例均為已寫未跑。** 多人依然只開放明確點擊一次，不開放技能、連續、開場、套隊、計時及 BGM 寫入；僅解析最低盤面條件，沒有驗證 HP、技能次數及完整隊長技發動。收到下次編譯測試指示後再集中建置與回歸，真機順序見 [待驗收清單](device-testing.md)。

## 2026-10-31：0.5.12-orbs 編譯與自動測試完成

使用者要求「編譯測試，説出測試要點」後，完成本批完整回歸與手動 Actions；[CI 84](https://github.com/hugotang/padcheaper/actions/runs/41171594592) 通過 model／solver、macOS native／session／規則／config／策略、iPhoneOS arm64 編譯、嚴格簽章、瀏覽器與四份 Scene／舊式視窗初次及重啟 GUI 報告，零 failures。以下「源碼待建置」小節保留開發當時的歷史記錄，本節為本批驗證結果。

Windows GCC 15.2 的五組 C model、完整 orb solver／model（含斜向與全部多人席位窗口）、Node 編隊及六項 Python 隊長資料測試通過。原始 JP PAD 23.6.0／106878 IPA 的 77 組 orb、34 組 battle、17 組基本指紋共 128 組吻合；18 份 JSON 無重複鍵，generator、打包 Python 與手動 workflow 語法檢查通過。

CI 80 首次在讀盤診斷案例失敗：`GameMain + 0x70` 與 `PHBattleImplRVA` 是同一地址，預先清零會觸發前一道指標檢查，不能測到兩次讀取不一致。案例改成第一次讀出後清零，以模擬真實競態。CI 81 原生測試通過，session 唯一失敗為手指介入案例只改觸控 count；依既有輸入模型改成 active mask，保留 count 可殘留而不代表實際手指的行為。CI 82 完整回歸／編譯／簽章／瀏覽器通過，GUI 兩項失敗為冷啟動停用按鈕被要求接受觸控；修正為啟用控制必須命中自身，停用控制可穿透但不得命中其他操作，並保存逐控制的命中紀錄。CI 83 的 HP 變更案例在快速求路時錯過 `solving` 階段；改用既有的同步階段觀察，先送入 HP 變更再處理完成回呼，並核對遲到的求路結果不會恢復輸入。四項均為測試資料、預期或時序修正，未放寬正式讀取或輸入限制；最終完整 CI 以修正後來源重跑。

本批覆蓋技能窗口短暫關閉／施放及首次觸碰競態／逾時，CIEL 消耗武裝與開場先轉盤、雙劍八兩盤起步及停止恢復，雨龍足珠首盤保留與缺珠救援／CD2 交接，八方向路徑／確認／危險盤面與保存失敗。多人 fixture 覆蓋 3／4／8 人全部本機席位、延遲開始、一次 arm／began、放手重試、PASS／同步／斷線／回合切換和禁止連續／技能／套隊／計時／BGM 寫入。GUI 覆蓋預設收合、兩次點擊設定、各工作階段立即停止、觸控穿透、至少 44 點目標、四角／中央與橫向排列、目前狀態及舊停止原因。

最終四份 GUI 報告均為 `phase=done`、`success=1`、零 failures；Scene／舊式視窗合計 88 筆啟用控制命中自身、4 筆冷啟動停用控制穿透。已檢視相同 CI 的收合、展開、設定／模板及瀏覽器截圖。橫向旋轉由 Scene probe 驗證；舊式視窗 probe 維持直向，仍須真機旋轉確認。檔案選擇器在本次舊式視窗截圖能正常呈現 Recents／Search／No Recents；真機檔案提供者及實際選檔仍另測。

二進位來源 `99d77a5e726c728b2f9c22f6bb70474447586ca5`，大小 4,988,512 bytes，SHA-256 `6bc76e13e78734d5aa9b48f5823748a925692c03a70b102f38397a9cfde56943`；iPhoneOS arm64、最低 iOS 15.0。目標 manifest、config 範例、兩份雨龍與兩份 CIEL／雙劍八整包均保留同來源 CI 原件，文件另行更新驗證結果。新資料夾 `E:\ipa\PADCheaper-0.5.12-orbs` 及同名 ZIP 用於交付，既有版本不可覆寫。

實際技能效果、CD、首消／回血、斜格接受、LiveContainer／Dopamine 互動及多人雙端同步仍待真機驗收，`device_verified=false`。建議按 [真機順序](device-testing.md) 逐項操作；換 dylib 不會自動更新已存策略，使用新版起步時序須重新匯入模板。歷史桌面 benchmark／裝置 log 分析保留原始版本證據，不當作本批重新量測。

## 2026-10-31：多人快捷狀態整合，源碼待建置

整合審閱發現多人提示原本只看盤面可操作條件，總開關關閉或已有工作時仍可能寫「可轉一次」；浮動列又只顯示第一行席位／回合，沒有顯示不能操作的原因。現在提示與按鈕共用完整 `canOnce` 結果，包含前景／校驗、啟用狀態、工作／放手中、輸入故障及開場等待。隊伍套用／還原的既有外層停用條件亦附上提示。輸入授權與點擊時重新讀盤的流程未改。

多人閒置短提示先顯示「可轉一次」、等待自己的回合、同步／連線、開始倒數、時間不足或盤面未穩定；已核對的模式、席位與秒數留在完整訊息。停止後短提示繼續跟隨目前盤面，之前停止原因仍保留在轉珠面板／診斷，VoiceOver 可同時讀到。換回合恢復可用不會展開已收合的入口，也不會自行轉珠。

已補寫三種模式的停用總開關、前景失效、同步／斷線、其他玩家視角、低倒數、未知／暫停計時、結算、改盤、手指介入、未知席位、隊長目標、重複工作、等待放手及停止後恢復案例；GUI 案例涵蓋回合改變時仍保持收合、目前狀態與之前停止原因並存。**本批仍未編譯或執行測試，未 dispatch Actions、未出新 dylib。** 僅做源碼審閱、字串／註解／括號及接線靜態核對；後續整批建置與真機順序整理於 [下一輪驗收](device-testing.md)。

## 2026-10-31：浮動快捷列收合，源碼待建置

浮動入口預設只顯示一顆 56×56 的 PC 按鈕。閒置時第一次點擊展開「轉一次／開始自動／收合」，展開後再按 PC 才開設定。「收合」把快捷列和狀態文字一起隱藏，原區域的觸控交回遊戲。執行中 PC 保持紅色「停止」，即使已收合也會優先重新查詢工作狀態並立即送出停止，不需要先展開。

收合／展開只改介面，不送出開始、停止或設定儲存。狀態刷新、工作完成與關閉面板保留目前選擇；重新建立 overlay 或重啟時預設收合，沒有新增 config 欄位。保留拖曳與靠邊停駐；展開的三顆快捷按鈕至少 44×44，拖到中央而側邊空間不足時改排在 PC 上／下方，狀態文字避開按鈕。單人及多人原有的操作條件維持。

GUI probe 已補寫預設收合／重啟、兩次點擊進設定、四角及中央位置、橫直向排版、隱藏區域觸控穿透、狀態保留，以及單次轉珠／連續模式各階段的立即停止案例。**案例尚未編譯或執行；橫直向觸控、拖曳、VoiceOver 與 LiveContainer 真機仍待驗證。** 本批只做源碼審閱、字串／註解與括號配對、selector 接線及差異空白檢查；iOS workflow 保持手動 dispatch。已交付的 0.5.11 不含此功能，沒有新 dylib。

## 2026-10-31：3／4／8 人轉一次，源碼待建置

依使用者「多人轉一次，3／4／8 人」要求，新增限明確點擊的一次本機手勢。3 人按本機席位／turnSerial 餘數判定，4／8 人核對獨立本機盤面、倒數與整場計時；未輪到自己直接取消，不排隊等下一回合。支援 Combo／手動目標，隊長解析保持未開放。詳見 [多人轉一次](orb-multiplayer-once.md)。

原生只在已確認本機操作窗口讀取珠子，其他窗口僅提供 metadata；新增雙讀身分／席位／回合校驗、明確 arm、唯一 began、延遲起點、同一 token 放手確認及重試。停止撤銷 hold；換回合、席位、同步、斷線、改盤、前景失效或過期工作不會向新窗口送清理。3 人第一次交換暫停選珠倒數是原生正常流程，持珠後仍受轉珠時間約束。求路預留準備、轉珠及 release 時間，多人避開有傷害的荊棘。

單人技能、連續模式、開場、套隊、計時及 BGM 邊界維持；mode 10／11 selector 歸零也不視為單人。沒有 packet／bank getter／network pump 呼叫。native layout 增加 10 個唯讀欄位及 15 組指紋，manifest／generator 同步。面板與搜尋／執行診斷新增本機席位、回合及計時。研究與靜態檢查結果記錄於 [原生證據](../research/orb-multiplayer-20261031.json)。

收尾靜態核對通過：4 份 JSON（含重複 key 檢查）、2 份 generator Python AST、完整 scope／gate 契約、10 個多人欄位、77 組 orb／34 組 battle 指紋格式與雜湊、新增 include／案例入口、21 份源碼的括號配對及差異空白檢查。15 組新增多人指紋分別與 IDA 原始／目前位元組及原始 Mach-O 比對一致，原檔 UUID／SHA-256 與 workspace 副本相符。沒有執行 generator 或 C／Objective-C 編譯；以上不代表案例通過。另補上原生 began 當幀停止、失敗讀取保留模式顯示、盤面錯誤原因，以及模式歸零時在讀取珠子／隊長之前套用同場限制。

已補寫所有本機席位、預覽無輸入、連續／技能拒絕、重複點擊、延遲選珠、讀取／座標轉換競態、換回合／PASS／斷線／縮放、停止／背景／手指接管、低倒數與放手重試案例，並保留單人回歸。**沿用「繼續累積源碼，暫不編譯」：未編譯、未執行測試套件、未 dispatch Actions、未打包 dylib。** JSON、Python 語法與源碼靜態核對不代表功能通過；多人同步／服務端接受均未真機驗證，E:\ipa 交付原件保留。

## 2026-10-31：雨龍首盤保留白哉，config／案例待建置

使用者指出開場已有足夠光時，第 5 格白哉仍被一般就緒規則提前施放，會影響下一回合供珠。核對固定技能資料 SHA-256 與先前原生 finalizer：最後第 6 格式札後 charge 歸零；白哉本體 CD2，第 5 格第一步武裝後共獲五次各兩回合加速。舊規則首盤再用第 5 格，下一盤兩位均只蓄 1 回合，確實有起步空窗。

已更新雨龍光 T＋心四連／心 L 兩份完整整包，共 11 條規則。一般白哉輪替使用本批 `accepted`、`startAfter: 1`；新增同組四條「光少於 9 或心少於 4／5」的立即補珠規則。首盤光／心足夠時保留，第二盤第 5 格、第三盤第 6 格接上正常 CD2 輪替；停止重開保留起步進度。夜一先於雨龍、減傷及卯之花兩條必要救援仍照常判斷，沒有跳過整盤技能流程。雨龍變身本身不造光，以實際盤面為準。

首盤若真的缺珠仍可使用白哉，之後同樣可能空窗；省下白哉亦放棄首盤其本體 HP／操作時間／自身上限效果，不宣稱全關卡無縫。轉轉門檻、原生可用性、求路與毒／形狀檢查維持原流程。新整包需本批 dylib 並重新匯入；0.5.11 交付檔與舊普通策略保持原件。

已補寫兩種心目標的 schema／roundtrip、足光足心保留、缺光 OR 缺心、未知轉轉、CD2 第二／三／四盤、停止恢復及必要救援案例；更新 GUI 匯出內容核對。固定資料、JSON 與預期充能時序採獨立靜態核對，詳見雨龍模板 `startup-validation.json`。**沿用「繼續累積源碼，暫不編譯」：案例未編譯或執行，未 dispatch Actions、未出新 dylib、未真機驗證。**

## 2026-10-30：GameWith 579537 CIEL 推薦／雙劍八模板，源碼待建置

2026-10-31 接續上段中斷工作。使用者最新選擇「繼續累積源碼，暫不編譯」。已將完整雙劍八整包改為前兩盤自動供珠與轉珠、第三盤開始固定輪替。新增可選 `intervalMode: "accepted"`／`startAfter`，記錄同場同策略已觀察回合與同組上次原生啟動；停止重開不重設間隔。原生明確不可用不開始計時，不確定啟動則保留防重試紀錄，未確認的同回合必要救援仍會阻止轉珠；救援從第一盤檢查，救援成功亦移動輪替位置並更新共用間隔。含同位置多條救援的計時組先查下一位置各規則，避免重複行把游標帶回原施放者。

計時只依觀察到的轉珠結算／穩定操作轉換。零交換需有拖珠紀錄或明確開場待轉盤；技能 phase 22、技能清場換層、讀取失敗、時間或重開不當作新回合。停止後保留必要的唯讀觀察，規則／策略身分或隊伍／開場綁定變更才重設；策略名稱、轉珠目標及閒置通用設定重載不重設。舊 `run` 模式維持每次開始計算和原組順序，0.5.11 的兩份手動開場普通策略保留原件。

本次補寫規則、session、模板匯入／往返及 GUI／設定保存案例，涵蓋延後兩盤、停止恢復、手動零交換、錯過就緒、提前救援、同位置多條規則、必要救援未就緒、不確定啟動、新戰鬥與不同策略。新增 log 含決策當時的已觀察回合與目前規則／群組最後施放回合。**案例只寫入源碼，未編譯或執行。** 本次 12 份 JSON 與 1 份 Python 語法解析、兩隊配裝／技能／開場及新欄位靜態檢查通過，結果見模板 `validation.json`；仍待授權後 macOS／iPhoneOS 編譯、全部回歸及 LiveContainer／Dopamine 真機核對。

使用者要求分別寫文章的「おすすめテンプレパーティ」及「更木剣八2体」config。已新增 [兩套完整整包、編隊檔及 0.5.11 手動開場後普通策略](../templates/halloween-ciel-gamewith-579537/README.md)，核對文章本體／武裝、六格等級、SLv.1、覺醒／潛覺、十步／八步順序及珠子供應。固定資料版本及來源片段見該目錄 `strategy.reference.json`。

兩套皆使用尤皮莉絲 → CIEL → 赤頭巾的必要本體規則，滿足 CIEL 每回合三次技能並清掉造出的妨礙珠；尤克斯＆米亞進化技能先於供珠。推薦版供珠後最低八暗才用一護；雙劍八先自動供珠轉兩盤，再從上次啟動計算兩回合同組輪替，另有兩種吸收救援。目標為暗兩組＋心四連，推薦版另含暗四連；單一通用模板不含關卡大傷害保留、逐層腳本或回血／15 Combo 保證。

IDA 進一步確認消耗武裝技能仍進入共同 finalizer，呼叫 `0x1005C4DE0` 將施放者 protected charge `+456` 及影子值 `+1512` 歸零；武裝移除只會限制過高蓄技，不補滿本體。雙劍八最後第 5 格餅乾罐後從零蓄 CD4，直接起步第 1 回合第 4 格使用、第 3／4 回合有雙吸收空窗、第 5 回合第 5 格接上。已明列這個限制，以及手動八步後供珠轉兩盤、保留劍八本體，再用普通策略啟動的銜接方法；前兩盤同樣沒有劍八雙吸收。額外加速／救援／重開可改變相位，未宣稱通用無縫循環。

原生 getter 將 #14175 的技能 wrapper 65774 按目前階段轉成開場 65775／循環 65778。IDA 確認技能 type250 清 protected `+472` 後重載本體，active assist `+1438` 歸零，來源 `+1458` 保留；研究摘錄見 [native 證據](../research/halloween-ciel-579537-native.json)。新增精確 `consumeAssist` 開場核對、唯讀消耗狀態及施放競態比較，保留原變身／暫時變身核對，沒有改寫或復原消耗武裝。

推薦隊最後 CIEL CD1 當回合未蓄回，新增最後一步 `puzzleAfter`：先轉該盤再接循環；停止重開及手動完成轉珠以同場原生回合紀錄確認。已明列待轉的開場盤即使沒有交換，只要觀察到消除階段再回到穩定操作階段，也會確認完成。新開場欄位只接受 Boolean，舊格式缺省保持原流程。完整兩套整包需含本批支援的新版；0.5.11 使用手動開場後普通策略，推薦隊另先手動轉第一盤。

已完成 JSON／數值／來源、開場技能與變身、供珠順序及 schema 靜態核對，原生／profile／session 案例已寫。**尚未收到本批編譯測試指示；沒有編譯、執行回歸、dispatch Actions 或打包 dylib。** 仍需回歸匯入往返、兩件消耗武裝、拒絕錯誤來源／缺少回報、停止恢復、第一盤及三技能／雙劍八自動起步、救援、停止恢復及舊版手動兩盤後循環，並在 Dopamine／LiveContainer 真機驗收。`device_verified=false`，單人限制及既有 E:\ipa 交付保留。

## 2026-10-30：0.5.11 四份 log、技能窗口與 diagonal，源碼待建置

本節記錄 0.5.11 交付後的新源碼批次。使用者選擇接續裝置 log 分析、確認第 8 回合停止後可立即手動施放技能，並追加未替換隊伍的十字隊長紀錄。diagonal 納入本批，預設關閉；尚未收到本批「編譯測試」指示。下方 CI 79 與 0.5.11 二進位只驗證既有交付，不驗證本節新程式。

四份 log 的獨立資料分析已完成。首份 7×6 六格轉轉盤在現行保守 T 外緣與全部共用相位要求下，放寬至任意固定珠重排仍沒有光 T 配置；加時或 diagonal 無法解決該盤。第三份第 8 回合只有最低兩心，求路立即缺珠，但技能判斷曾捕獲關閉窗口、停止後窗口已開，與使用者手動可放的回報一致。最新雙童磨 #12832 的水十字＋水五珠連消達成 2／2，42／42 步、2968 ms、放開確認且實際盤面符合預測；較早雨龍技能判斷和累積替換次數不能歸到本次隊伍。詳見 [四份 log 分析](orb-0511-log-analysis.md)。

源碼已加入以下變更：

- 技能窗口：讀出既有原生 gate 的原因；短暫關閉先等最多 3 秒再重查，不施放、不轉珠、不消耗 once／群組紀錄，也不快取為本回合原生拒絕。施放前再次關閉及求路後、首次觸碰前關閉均返回判斷流程；HP、隊員、場景、手動操作等其他變化仍停止。封印／次數上限等已知限制保留必要規則及開場停止行為。
- diagonal：可選八方向移動，預設 false；搜尋距離、路徑重播與執行確認採同次政策，消除／形狀仍按橫直規則。開關、工作設定與所選隊伍策略一次保存，失敗回復原值，變更後舊預覽作廢。
- 診斷：搜尋／執行歷史捕獲隊長、目標模式及用途；技能決策顯示其捕獲的戰鬥與隊長；停止後讀取失敗另行記錄並保留原歷史。原本合併的戰鬥物件校驗拆成四項具體失敗原因。

已寫 solver／session／native／config／策略／GUI 回歸源碼，涵蓋三種盤面、30／60 fps、四方向預設、斜格 token／刺珠／HP、錯誤中間格停止、設定寫入失敗、窗口關閉競態／重開／逾時、舊隊伍 log 歸屬及多人拒絕。尚未編譯或執行這些案例，沒有 dispatch Actions 或打包新版 dylib。源碼差異、JSON 與 Python 語法檢查不等於功能回歸；獨立 Python 分析只處理既有 0.5.11 資料，未匯入或執行本批 iOS 程式。

收到本批「編譯測試」後，待驗證：

1. 完整 solver／model、macOS session／native／config／策略與模擬器 GUI，以及同來源 iPhoneOS arm64 建置與簽章。
2. 真機暫時關閉窗口能同回合恢復施放，保留一次性／開場進度；持續關閉到 3 秒時無自動輸入。
3. Dopamine rootless／LiveContainer 上斜格中心是否直接交換兩端 token，三種尺寸及 30／60 fps 的逐步確認、停止、放開和刺珠實際扣血。
4. 固定搜尋預算下四／八方向對照，特別是轉轉、複合形狀及刺珠盤；八方向可縮短可達路徑，但不保證搜尋更快或 Combo 更高。
5. 停止或離場後的讀取原因與保留紀錄標示；舊版分享檔的缺省 false、新格式保存與匯入。

多人只轉珠可作後續研究，需證明本機回合擁有者、原生輸入及同步／放開流程；已有斷線回報不能用本機 fixture 代替雙端驗證。本批保留全部單人限制，設定不能開放多人技能、套隊或自動輸入。`device_verified=false`；既有版本、manifest 與 E:\ipa 交付保留。

## 0.5.11-orbs：隊伍心四連消毒政策，CI 79 完成

2026-10-30，[CI 79](https://github.com/hugotang/padcheaper/actions/runs/41046955701) 的原生／session／求解器／規則／config、iPhoneOS arm64 編譯、嚴格簽章、瀏覽器及四份 Scene／舊式視窗啟動／重啟報告全部通過，GUI 零 failures。已檢視一般毒／心四連開關、BGM、荊棘偏好、策略保存及分享／匯入畫面。

五份去識別盤面、原路徑與評估逐項符合三份原始 log，最新第一筆歷史亦與先前五毒盤相同。30 次交錯政策對照的 solver／model／probe 來源與本次 binary commit 雜湊相符，fixture 為完全相同 LF 原件。三份成功毒盤各增 1 Combo；單毒及最新 7×6 低血盤仍缺光 T。0.5.10／0.5.8 報告按原件保留作歷史資料，不作 0.5.11 同來源驗證。

二進位來源 `d9f84daadbff9af41bdd8a64f43594c4ed1fa697`，大小 4,933,600 bytes，SHA-256 `023a022a351793881219932beb5593bfbcb883e7f3ed253028ff50eb2683a67e`；兩份 target manifest 均為 0.5.11，113 組原生指紋與原始 IPA 相符，config 範例及兩份雨龍整包保留 CI 原件。`device_verified=false`。

本批沒有計算毒傷害或回復量，也沒有實際執行 iPhone PAD；心四連消毒的實際回血、Combo、放手首消及拖珠中 HP 仍待 Dopamine rootless／LiveContainer 驗收。一般毒留盤不爆炸；爆彈首消、猛毒禁止與荊棘嚴格 HP 預算仍生效。

下列記錄保留建置前的狀態，最新驗證以本節開頭為準。

2026-10-30，使用者指出單顆毒留盤不會爆炸，並確認此隊回復足夠，希望首消心四連時可消一般毒以保留 Combo。沿用同一求路修正批次既有「開始編譯測試」授權，先完成來源與回歸，再對照實際記錄盤面、執行必要測試及新版本建置；不覆寫 E:\ipa 任何既有交付。

新增預設關閉 Boolean `allowPoisonWithHeartFour`，與所選隊伍策略／整包一起保存。開啟後一般毒可在盤內確定性消除，條件是全部共用轉轉相位均有首消、恰好四顆且連成直線的心珠組；目標／Combo 優先於已接受的一般毒顆數。這是使用者確認回復能力的隊伍政策，未計算毒傷害、回復量或存活保證。猛毒仍不得消除；每顆爆彈仍須首消清除，荊棘仍要求目前 HP 大於待結算及完整路徑傷害，不預支回血。

求解器、重播、執行前及實際放手盤面全部採用該次捕獲的政策；只可於停止輸入後變更設定。中間節點可繼續補心四連，最終回傳路徑仍需完整條件。修正失敗訊息：根據候選實際消毒評估顯示原因，不再因盤上存在未消毒就建議轉走毒珠。

三份新 log 保存為去識別盤面與原路徑，另取第三份最近兩次成功盤。單顆毒案例的停止項是光 T，不是毒；五毒盤已接受 48／48 步且預計 3 Combo；新 7×6 盤仍缺光 T、刺珠 4 次上限 238968／當次 HP 241329，沒有消毒且未開始輸入。歷史盤沒有當次 HP，未借用最新 HP 補推。

已加入一般毒／猛毒、缺心、心五連、落珠心四連、各轉轉相位、爆彈首消、荊棘預算、策略切換及實際磁碟寫入失敗回歸案例；此處只記錄已寫來源，不代表已執行通過。桌面模型回歸、原盤 strict／enabled 對照，以及 macOS session／config／GUI、arm64 iPhoneOS 建置、簽章與真機驗收尚待本批。`device_verified=false`。四方向沿用現況，沒有加入 diagonal 或定時抓轉轉色。

本批 Windows GCC／G++ `-Wall -Wextra -Werror` 編譯及完整 solver／model 回歸已通過，新增毒／心四連案例亦通過。五份盤面×兩種政策×三次交錯對照共 30 次全部獨立驗證一致；三個成功毒盤從 3／4／5 Combo 提升到 4／5／6，均消三一般毒且光 T／首消心四連各 3／3。單毒及 7×6 低血盤仍未達成 T，各政策 0／3。完整來源／探針／fixture 雜湊見 [毒盤報告](../research/orb-poison-results-0511.json)。macOS session／設定／原生／GUI 及 iPhoneOS 建置仍待本批手動 CI。

第一輪手動 CI 的原生／session、iPhoneOS 編譯及簽章已通過，GUI 尚在執行。發佈審查發現 orb／battle manifest 仍標 0.5.10，orb scope 也未描述可選心四連消一般毒；已更新 manifest 及 generator 的 scope 契約，原生欄位、RVA／113 組指紋與產生的 header 保持一致。完成這項 metadata 修正後須再跑完整手動 CI，第一輪產物不交付。

## 0.5.10-orbs：轉轉／刺珠多形狀求路，CI 77 完成

2026-10-30，[CI 77](https://github.com/hugotang/padcheaper/actions/runs/41027272995) 的原生／session／求解器／規則／config、iPhoneOS arm64 編譯、嚴格簽章、瀏覽器及四份 Scene／舊式視窗啟動／重啟報告全部通過，GUI 零 failures。已檢視面板、BGM 開關、刺珠偏好、策略頁及分享／匯入畫面。

本次 macOS 轉轉／刺珠新回歸達標 2／2，45 步、5 Combo、547 ms、15 次接觸、傷害上限 418695；完整原生與 session 回歸仍驗證未達標禁止輸入、逐格 token／HP／場景取消及單人限制。桌面 24 次停止盤和 456 次一般盤對照的候選 solver／probe 雜湊與本次建置 commit 一致，舊 0.5.8 報告只作歷史資料。iPhone 耗時與實際首消／HP 尚待驗收。

二進位來源 `524c9c64e8e0291fd4d67f22d224bb16d6953408`，大小 4,916,240 bytes，SHA-256 `bdea19331d7c70e06959f86865c3c9f82b1bbafa29e158d1f94cd4b0fa5fbcde`；113 組指紋與原始 IPA 相符，config 範例及兩份雨龍整包保留 CI 原件。`device_verified=false`。

打包時核對到兩份停止盤量測／可達性報告的 `fixture_sha256` 記錄了 Windows CRLF 檔案雜湊 `22faf01bc04ffa40930373a8eb2e41225ecbf22ef7c8d1bd6f74245a77d67087`。commit 與 CI 原件是同一資料的 LF 版本，雜湊 `e0bed326fd62d1a4bc89333a8e9fd36c37948f695bc5f48b2f5212452a4927f9`。已驗證逐位元換行轉換完全相等，四份量測輸入的珠色、轉轉、刺珠、目標及當次 HP／上限／待結算也全部相符；solver／probe 原 LF 雜湊一致。原始報告保留不改，交付 `verification.json` 分別記錄兩種編碼的雜湊及輸入比對結果。

檔案選擇器的 Scene 截圖可見原生頁籤；舊式視窗截圖只有白色內容，不能用它確認完整檔案列表外觀。四份 GUI 測試確認呈現／取消／匯入 delegate 與草稿保存，檔案列表實際載入及外觀仍待真機核對。

下列記錄保留建置前的狀態，最新驗證以本節開頭為準。

2026-10-30，沿用使用者「改善這個求路問題」及既有「開始編譯測試」授權，先集中完成來源、獨立重播及回歸，再建置新 dylib。使用者確認 0.5.9 開場已達 6／6，BGM 已實際正常播放，Dopamine rootless 與 LiveContainer 目前均能用；保留兩種載入方式及原開場／BGM 修正。這些狹義真機回報不把全部新增功能的 `device_verified` 改成 true。

新求解器保留尚未完成心四連的中途刺珠修補分支，但更新最終路徑仍核對全部存活／目標／毒／爆彈條件。轉轉／刺珠多形狀盤的主搜尋重點放在最耗珠的精確形狀；消除與重力評估改用位元集合，原形狀語意、共用相位、期限、回訪及零接觸補搜不變。沒有加入硬編碼盤面／路徑、diagonal、按時轉轉取色或原生資料改寫。詳見 [四份停止盤分析](orb-spinner-thorn-search.md)。

Windows GCC／G++ `-O2 -Wall -Wextra -Werror` 的完整求解器／model 回歸已通過，保留 1,268 T 外緣及 440 首消六珠、双轉轉與既有刺珠七 Combo／零傷害案例。新第二盤找到 45 步、5 Combo、15 接觸，全部六相位通過 T／心四連／Combo oracle；未完成心四連、HP 等於傷害、待結算及短期限仍拒絕或保留完整最終 gate。

四份停止盤按各自當次 HP 與偏好交錯新舊對照共 24 次，全部通過獨立路徑／移動刺珠／六相位消除檢查。第二盤舊版 0／3、新版 3／3，中位數 318 ms；第一／第三盤仍未達標，第四盤立即缺心。完整樂觀四方向可達圖確認第一盤 7,971 狀態零跨相位 T；第三盤 816 個相關放手配置含 290 個跨相位 T，但零 T＋四連，兩個探針正式來源重新編譯、執行並保存完整結果。這些證據範圍不涵蓋其他转轉取色策略。

一般盤／截圖新舊共 456 次交錯對照，全部獨立 oracle 通過，無原成功案例退步。36 一般盤心四連三檔維持 30／33／36，心連消至少四珠維持 25／29／34；候選版心四連中位數 10.3／23.9／68.1 ms，基準為 12.4／29.6／81.0 ms。桌面時間與 iPhone 分開，報告見 [一般盤](../research/orb-shape-results-0510.json) 及 [停止盤](../research/orb-shape-thorn-results-0510.json)。

macOS 原生／session／規則／config、arm64 iPhoneOS 編譯、簽章、瀏覽器及四份模擬器 GUI 報告尚待本版手動 CI。既有 CI 76 只驗證 0.5.9，不是本版驗證；0.5.10 尚未交付，舊版目錄與 ZIP 保持原樣。

## 0.5.9-orbs：開場擴盤與 BGM 修正，CI 76 完成

2026-10-30，[CI 76](https://github.com/hugotang/padcheaper/actions/runs/41017566656) 的原生／session／求解器／規則／config、iPhoneOS arm64 編譯、嚴格簽章、瀏覽器及四份 Scene／舊式視窗啟動／重啟報告全部通過，GUI 零 failures。已檢視面板、BGM 開關、策略頁與分享／匯入畫面。

本次新增 native 改盤 8 個情境與完整六步開場改盤 9 個情境通過：phase 2 過渡盤面只觀察身分及技能 receipt，7×6 穩定後才接第 6 步，停止／恢復不重播，逾時及前景／手指／hash／多人／離場／讀取失敗仍停止。BGM 回歸通過大小寫與 CAF 副檔名、首項前綴次序、可變名稱、表重排、查找途中換表及原地重排；既有原生事件優先／還原／故障／單人條件仍通過。

二進位來源 `4807a75c00edc7c7e4c843e1c3ee5be12f1797f3`，大小 4,916,176 bytes，SHA-256 `2bc114f6a458138c21b9eff02350c14593319a312a6c9eea501211564f10e108`；113 組指紋與原始 IPA 相符，config 範例及兩份雨龍整包保留 CI 原件。`device_verified=false`。

使用者確認 Dopamine rootless 與 LiveContainer 目前都能載入使用；同一份 dylib 保留兩者兼容。本次故障回報環境是 Dopamine rootless iPhone 直接注入。CI 沒有執行該裝置的 PAD，仍需確認同一雨龍開場 6／6、實際 7×6 轉珠，以及未通關道中／頭目 BGM 播放；新版診斷已附讀取原因、改盤進度與所選／註冊曲目。 以下保留開發期間的待測與修正紀錄，最新狀態以本節開頭為準。

2026-10-30，使用者確認開場 5／6 停止及未通關隊伍 BGM 未播放，並補充當次環境是 Dopamine rootless 越獄 iPhone 直接注入，沒有使用 LiveContainer。讀取、frame 與技能啟動已成功，不能把這份 log 歸因於 LiveContainer 載入。沿用對話已有「開始編譯測試」授權處理必要的回報修正，先集中完成來源與回歸，再執行本次 build／test；不覆寫 0.5.8 交付。

已接入原生擴盤插值的身分快照等待及第一個 native BGM 前綴匹配，詳見 [分析](opening-resize-music.md)。新增 native／六步開場 session／music 回歸與持續診斷。源碼與案例已寫，尚未以執行或 CI 證明通過；原 log 無逐幀失敗欄位／曲目名稱，新版需在 Dopamine 上驗收 6／6、盤面與音樂實際結果。`device_verified=false`。

本機已通過 JSON／Python／shell 語法與來源差異檢查，三份 manifest 的 113 組指紋均與原始解密 IPA 相符。這些靜態檢查不等於編譯、回歸或真機結果，完整驗證由本次手動 CI 執行。

第一輪 CI 75 在舊改盤珠數案例失敗：原案例預期進入技能可用性診斷，新 guard 已在施放前拒絕過渡盤面。保留「穩定採樣後改盤，珠數只能報未知」的診斷檢查，另驗證施放前偵測改盤時拒絕、無 getter／啟動／寫入；完整回歸需重新執行。

使用者補充 Dopamine rootless 與 LiveContainer 目前兩者都能使用，要求維持兼容。同一份 dylib 保留兩種載入說明及原本 guest 辨識／frame hook；本次故障以 Dopamine 直接注入重現，新版兩種環境的實際效果仍待驗收。

## 0.5.8-orbs：保存、BGM、分享、技能選擇及求路，CI 74 完成

2026-10-30，[CI 74](https://github.com/hugotang/padcheaper/actions/runs/41011326922) 的原生／session／求解器／規則／config、iPhoneOS 編譯、嚴格簽章、瀏覽器及四份 Scene／舊式視窗啟動／重啟報告全部通過，GUI 零 failures。已檢視未通關 BGM 開關、荊棘偏好、原生分享面板、檔案選擇器及匯入預覽。

本次通過的新增回歸包括精確 save_decks 58／原始徽章選擇、明確預設 0、嚴格帳號校驗、逐欄延遲回蓋與取消、失敗 ownership／descriptor 還原重試、未通關道中／頭目 BGM 與事件讓權、普通／完整策略檔案往返及取消保留草稿、原生同進化鏈本體選擇與狀態競態、荊棘偏好原子保存及零接觸補搜。

二進位來源 `725c3da8f80574bec3c04b7b9e99e65b0f611067`，大小 4,915,584 bytes，SHA-256 `2a80387c575bec44c193f91dfd213a49fd73b9d0ff86a64fae841784881f75f8`；110 組指紋與原始 IPA 相符，config 範例及兩份雨龍整包保留 CI 原件。50 次荊棘盤桌面重播的獨立 oracle 全部通過，候選 solver 雜湊與本次 commit 相符；桌面結果不等於 iPhone 效能。`device_verified=false`。

真機仍需重新選徽章並正常保存後完整重啟、確認預設 0 與兩個 bank；核對未通關關卡指定 BGM、實際 AirDrop／檔案匯入、同進化鏈本體技能及荊棘轉珠。舊檔已存成 0 的選擇無法推回；廣告復活載入失敗與 T 字首消多連的根因仍未確定。 下列開發記錄保留當時的待測狀態，最新驗證以本節開頭為準。

2026-10-30，[CI 73](https://github.com/hugotang/padcheaper/actions/runs/41010018751)，來源 `728020896deb0aa9ac446cd87438855c5c8afcfe`：原生／session／求解器／規則／config、iPhoneOS 編譯、簽章及瀏覽器全部通過。Scene 模擬器完成流程，僅檔案匯入的提示文字斷言失敗：測試查找「尚未儲存」，介面實際顯示「已驗證並加入草稿」及「儲存並選用」；草稿數量及 config 未發布的兩項檢查保留。現已核對實際成功提示與保存指示，待下一輪完整 CI，未交付此輪產物。另更新 README 的版本標頭及 config.json 隊伍庫保存位置。

同批追加徽章重啟保存：IDA 修正 save_decks=58、recv_team=122，從精確 request raw records 核對 wire 0，可靠預設 0 可清舊值；登入／原生 commit 後按欄位延遲回蓋，帳號／新儲存／關閉取消。account 數值嚴格校驗，JSON 有界讀取，關閉 Skin／BGM 的 ownership bits／descriptor flags 還原失敗保留到讀回確認。新增真正記憶體映射替身案例，尚待 macOS 執行。

新增預設關閉的未通關隊伍 BGM：唯讀 clear hash、原生 named audio setter／refresh、同場 override lease、event music 讓權、已載入資源與單人限制。普通／完整策略均可輸出 JSON 至 iOS 原生分享面板，以 document picker 匯入後預覽再原子保存。新增檔案往返／拒絕、原生分享與 picker 呈現／取消、temp 清理、草稿及焦點回復測試，待本批 CI；未實際向他人分享。細節見 [保存、音樂與分享](persistence-music-sharing.md)。

新增 [AutoCombo 唯讀研究](autocombo-review.md) 與 [clear_dungeon 欄位來源](clear-dungeon-audit.md)。上游研究沒有直接移植程式；通關分析明確區分已知計數／audit 與未知欄位，沒有遊戲 API 呼叫、audit 清除或通關 payload 改寫。

2026-10-30，延續使用者「動手」與「開始編譯測試」授權。IDA 確認原生二選一只適用來源本體／武裝同進化鏈，且當前本體仍須通過冷卻、珠數及其他原生可用性檢查。新增來源身分、進化鏈與原生選擇來源的競態核對；指定本體時可走遊戲提供的二選一，非同進化鏈仍略過，不改放武裝。增加 11 組指紋及原生替身案例；尚未完成本批 macOS 編譯、原生／session 測試及 iPhoneOS 建置。

使用者追加要求可選擇在心四連回血隊伍碰荊棘。新增預設關閉的「荊棘盤優先 Combo」開關，開啟後在相同目標及存活門檻下先比 Combo、再比荊棘傷害；不能預支放手後回血。設定隨通用設定／策略／整包匯入匯出保存，舊設定預設較少傷害優先，儲存失敗不發布。新增兩方向有明確取捨的求路案例、相同 Combo 選較少傷害、原 HP／心四連限制、切換策略及真實 config 寫入失敗／成功與 UI 案例，待本批完整驗證。

0.5.7 裝置 log 的第 4 回合在桌面重現 2 Combo／13 步；存活範圍內的荊棘分支排擠了零接觸的更高 Combo 路徑。新增共用原期限的零接觸補搜，獨立重播目前得到 7 Combo／48 步／零荊棘傷害；桌面結果不代表 iPhone 耗時。新回歸盤面的轉錄 fixture 已修正，Windows GCC／G++ `-O2 -Wall -Wextra -Werror` 新編譯的完整 solver／model 套件通過。最近三次轉珠紀錄新增當次耗時、預算、候選數、輪次及深度，避免用下一次失敗求路的統計推論前次品質。

另調查關卡廣告復活：報錯可發生於獨立復活版位的廣告載入階段，正式復活後續另有廣告獎勵／continue／ack 請求，通關送 `clear_dungeon` 及編碼統計／檢查欄位。唯讀分析與證據限制已整理於 [廣告復活](ad-revival.md)。未實作替代復活按鈕或更改網路行為；未交付新 dylib，既有 0.5.7 交付檔保持原樣。

## 0.5.7-orbs：轉轉形狀補搜與暫時變身，CI 72 完成

2026-10-30，[CI 72](https://github.com/hugotang/padcheaper/actions/runs/40925229351) 的原生／session／求解器／規則／config、iPhoneOS 編譯、嚴格簽章、瀏覽器及四份 Scene／舊式視窗啟動／重啟報告全部通過，GUI 零 failures。已檢視手動目標的暫時隊長提示、整包匯入與浮動快捷畫面。原生解碼、狀態競態取消、暫時變身後繼續／停止重開／恢復、必要自救及當前隊長規劃均通過替身回歸。

二進位來源 `69a7b86deadb9bf06f5e87d376a451ff8aea53dc`，大小 4,871,936 bytes，SHA-256 `9b3941b4dffbbb5eb6eb52880b1fe1e8c1beccaf2e7e563bf07c264e952e1350`。83 組原生程式指紋與原始 IPA 相符；交付二進位、manifests 及兩份 config 範例保留 CI 原件，驗證文件另作純文件提交。 本次 macOS 雙轉轉結果：快速 1／2、21 步、3 Combo、120 ms；均衡 2／2、24 步、3 Combo、172 ms；深入 2／2、44 步、6 Combo、555 ms；桌面基準與 iPhone 耗時分開。`device_verified=false`。以下保留開發過程中的待測狀態，最新結果以本節開頭為準。

2026-10-30，使用者在算法建議後要求「動手」，沿用既有「開始編譯測試」授權。正式求解器新增跨相位穩定形狀引導、以缺項為重點的第二搜尋、深入檔最多兩批各 128 個被淘汰候選的回訪。共用原時間期限及最大路徑長度，回傳各搜尋輪次、回溯次數及最深步數；精確驗證、T 保守外緣及毒／爆彈政策不變。沒有移植缺少授權的上游核心。

完整流程以原生暫時身分保留已完成開場：靜態核對 `0x1005A12F0` 在 `+1456/+1458` 保存來源、`+280` 套用持久形態後，再按 `+264` 非零以 `+248` 取代。技能讀取新增相同 protected 校驗，原形態只用於流程核對，當前形態仍決定可用技能與隊長目標。必要解除條件不因施放者暫時變身消失；未確認資料、不同底層武裝及持久替換均停止。

Windows GCC／G++ 以 `-O2 -Wall -Wextra -Werror` 新編譯 solver／model 回歸通過，含雙轉轉六相位、鎖珠／單色／排除目標色循環、實際由補搜與回溯解出的兩盤、期限／取消、原有 1,268 T 邊界及 440 真正首消六珠。雙轉轉均衡／深入 24／44 步達標，快速仍缺光 T。與 0.5.6 同盤面 456 次量測全部通過獨立路徑／消除 oracle；36 一般盤四連三檔達標 28／32／33 → 30／33／36，無個別退步，P95 時間增加。見 [完整記錄](orb-shape-search.md)。

已編寫原生暫時身分解碼、狀態競態取消、完整開場後變身／停止重開／恢復、必要自救與當前隊長目標案例。補查 UI 發現目標警告原本只在隊長模式顯示，已使手動模式也顯示暫時隊長提示並加入 GUI 案例。第一輪 CI 71 通過全部原生測試後，由包含提示修正的 CI 72 取代；最終編譯、簽章、瀏覽器及四份 GUI 報告以 CI 72 為準，不交付被取代的產物。真機驗收待新包。

## 0.5.6-orbs：整包 config 與放手盤面診斷，CI 70 完成

2026-10-30，追加兩份裝置 log 的[停止原因與算法調查](solver-research-2026-10-30.md)。7×6 兩格轉轉的失敗盤已於 Windows 同源重播，候選數 50,148、19 步路徑與手機相同；隔離 T 字引導實驗找到 47 步、六相位最低 5 Combo、光 T＋心四連皆成立的見證，正式 evaluator 及獨立 oracle 通過。原候選還涉及 T 外緣排除未消除同色珠的保守限制，與先前真機 T 六珠回報分開記錄。另一份 log 的敵方暫時變身 `#14038 → #4264` 被整包流程的形態檢查攔下，套隊綁定正常。正式原始碼及交付包未改；搜尋引導、第二策略補搜、暫時變身流程及真機驗證待實作／驗證，不能沿用 CI 70 宣稱已修復。

2026-10-30，[CI 70](https://github.com/hugotang/padcheaper/actions/runs/40910345825) 全部成功，來源 `584c6365bedca19bfa63a831e5a026f7a386bab0`。原生／session／solver／規則／config、iPhoneOS 編譯／簽章、瀏覽器及四份 Scene／舊式視窗啟動／重啟報告均通過，所有 GUI 報告零 failures。已檢視整包匯入及開場摘要捲動畫面、技能來源選擇與既有快捷入口。真實檔案寫入失敗不發布任一半資料，成功才一併選隊；重新選用既有策略不能以舊設定掩蓋失敗。新增流程包含缺失／不明使用次數不重播，停止後完成已啟動技能、變身與開場後同回合本體循環。

交付 dylib 為 4,853,776 bytes，SHA-256 `af3e7a15fd0850241d87990d3407eec0860738b523f642e442f9ad1f2d39b3d7`；83 組指紋與原始 IPA 完全相符，兩份範例與來源 commit 的 Git blob 相同。IMG_0407 光 T＋心四連三檔均 3／3，22／30／44 步、31／65／202 ms，未到期限；macOS 時間不等於 iPhone 耗時。二進位與 manifests 不變更，文件補記採純文件提交；`device_verified=false`。T 六珠真機根因尚未確定，放手前驗證不能撤回已交換的盤面。以下保留開發／驗證過程。

2026-10-29，使用者提供兩份自動停止 log，確認偶發 T 字多一顆在第一批消除就發生，並追加要求完成「隊伍＋開場流程＋技能循環＋盤面目標」config。沿用既有「開始編譯測試」授權；本節不以先前 CI 代替本次驗證。

兩份停止路徑進度為 0、起點 sent/accepted 均為 0。第一份 7×6 轉轉盤找不到心四連；第二份 6×5 原本 29 毒＋1 轉轉，白哉後仍有 19 毒，候選未達目標而停止。沒有那次已執行 T 字的盤格及路徑，不能確定真機根因。IDA 原生組數判定確認 T 效果要求恰好 5 顆；本版未放寬 T 邊界或吞毒政策。

新增放手前用實際盤面重算全部目標／毒爆彈／心四連，失敗停止連續模式並放開已持有的珠，不能撤回已走步驟。保留最近三次已接受轉珠的起盤、路徑、預測／實際放手盤面及狀態；下一次失敗求路、停止及 phase 3 空盤不覆蓋舊記錄。複製診斷含 row-major JSON，毒盤訊息列出讀盤時毒珠數，候選 hazard 結果明示不是整版安全性。

完整 config 支援嚴格格式及版本、最多 24 開場步驟、本體／武裝＋技能 ID 約束、變身後驗證、獨立循環與現有目標。開場依序確認才進下一步，可在已確認開場後再次使用被加速的本體；普通循環仍每位置每回合至多一次。停止後保留本場進度，啟動不明不重試；程序重啟不猜測開場進度。`config.json` 以單次原子寫入保存隊伍庫及策略，舊 `formations.json`／`formation.json` 僅為兼容備份；資料完整才發布到記憶體。

新增石田雨龍完整四連／心 L 兩份 config，沿用已查證的 GameWith 開場順序；循環限定本體技能，雨龍至少 9 光、卯之花暫時覺醒無效 OR 光／心不可消，白哉輪替。不是逐層攻略，也不包含未能讀取的 RCV 降低或擴盤救援。

Windows GCC／G++ 新建求解器與模型測試已通過：1,268 T 字鄰接佈局含 440 實際首消六顆、全部邊界轉轉相位及鎖珠；IMG_0407 光 T＋心四連三檔 3／3（22／30／44 步）。macOS 原生／session／規則／設定、iPhoneOS 編譯／簽章及 UI 匯入／匯出／儲存失敗測試待執行。

CI 68 已通過全部核心／原生／session／設定測試、iPhoneOS 編譯、瀏覽器及嚴格簽章。GUI probe 在連結階段失敗：新增檔案測試直接引用動態載入 dylib 的四個函式。已改成從實際 dlopen handle 取得函式；只修測試程式，完整模擬器驗證待重跑，不交付 CI 68 產物。

CI 69 全部通過，四份 GUI／重啟報告均零 failures，含真實 config 寫入失敗、整包成功提交及外部回讀同步。交付前補查發現：重新選用既有策略時，舊版 UI 只比較策略／目標，可能掩蓋隊伍庫已滿等失敗。已加入「沒有儲存錯誤且實際選隊吻合」的關閉條件，另補可捲動開場摘要截圖；本次追加已於 CI 70 通過。

## 石田雨龍模板：最初資料研究紀錄（完整匯入已納入 0.5.6）

2026-10-29，依使用者提供的 GameWith 574233 基本推薦隊伍，新增[隊伍與技能策略資料](../templates/ishida-uryu-gamewith-574233/README.md)。可直接貼入現版編隊頁的是 `formation.json` 或同內容的 PADDashFormation v5 分享連結；12 個本體／武裝號碼已對照原頁，現有編隊解析器及分享往返檢查通過。

另提供手動完成開場後的現版策略庫資料與完整技能流程參考。兩者用途分開標示，沒有把未支援的 ordered opening、本體／武裝限制、至少九光或新的異常觸發欄位塞進現版 config。隊伍＋策略整包匯入 UI、跨儲存檔交易、開場順序與進度恢復仍待實作；本次沒有修改原生程式、發布 dylib 或以舊 CI 宣稱新功能通過。

本次 0.5.5 裝置 log 的「光不可消 → 位置 2 夜一」規則不具解除效果，範本改為位置 3 卯之花；雨龍充能 2／CD 4、夜一 3／CD 4 的略過符合冷卻。整版毒回報尚無當時快照，使用者明確要求先完成模板、待其重現，故本次保留調查、不修改毒盤政策。

## 0.5.5-orbs：集中編譯測試完成，CI 67 通過

2026-10-29，沿用使用者「開始編譯測試」授權。[CI 67](https://github.com/hugotang/padcheaper/actions/runs/40885179006) 全部成功，二進位及 manifests 來源 `fabe7a79abbaceddc15ece7202206150fe288b97`。原生／session／solver／規則／設定、arm64 iPhoneOS 編譯、嚴格簽章、編隊瀏覽器及四份 iOS 模擬器初次啟動／重啟報告均通過；報告全部 `phase=done`、`success=1`、零 failures。已檢視 Scene／舊式視窗的重試按鈕、不可消光／心多選、浮動快捷及位置技能判斷畫面。

還原案例涵蓋原生前五格重新產生武裝填充值、有／無武裝的六格還原、真實武裝欄位變更仍回復且可重試、五格失敗但第六格成功後不丟失失敗訊息、重試剩餘五格後成功套用另一隊。原生回復不明時，同場再讀取、再次套用或無效場景指標不能解除故障；確認離場／新戰鬥才恢復。新增每格原因、重試入口及武裝無意義欄位正規化；使用者舊 log 未包含詳細校驗原因，仍不能證實單一真機根因。

轉珠回歸涵蓋荊棘目標 token 移動與重複接觸、傷害上限、HP／待結算／上限改變後取消、首消心四連及全部轉轉相位；改尺寸轉轉先核對保存範圍再裁切；指定不可消珠色 ANY、多條獨立規則 OR、同條其他條件 AND；背景保留舊停止原因。雨竜 native type 255 條件含 8 光拒絕／9 光由原生允許、武裝階段與 32-bit 技能 ID，並保留實際嘗試時的盤面及隊員資料。

IMG_0407 光 T＋心四連三檔達成 3／3，22／30／44 步、30／62／218 ms，均未到期限；連消心至少 4 顆也達成 3／3。30 fps 加 12 ms 原生渲染延遲的 44 步路線在 3033 ms 完成並放開。這些是 CI／替身結果，不是 iPhone 量測或真機結算。

下載 dylib 為 4,800,784 bytes，SHA-256 `53f811ad77d9adee99c061dbc55141fad76a8b8bdb78b0fa70050210acc3b1e8`，與 CI、build-info 及 SHA256SUMS 一致。34 組戰鬥、49 組轉珠指紋共 83 組全部與原始 IPA 核對；UUID、版本、build、原始 executable SHA 及 source manifests 均一致。交付採同一 CI 的二進位及 manifests，驗證文件另作純文件提交。

[0.5.5 更新與安裝](release-0.5.5.md) 列出使用方式。保留 workflow_dispatch、單人寫入及輸入限制，`device_verified=false`，不覆寫既有版本交付。荊棘不預支回血、不計抗性，仍可能拒絕手動可通過的盤面；六格還原／再次套隊、實際傷害／技能效果及改尺寸盤面待新版真機驗收。

驗證過程：CI 64 的新離場案例只清指標、未切換 save 場景，正確被 reader 拒絕；修正 fixture 並增加「無效指標不解除故障」檢查。CI 65 功能與四份 GUI 報告通過，但立即截圖未顯示重試文字；GUI 案例改為讓 UIKit 完成按鈕文字過場後檢查可見性與點擊。CI 66 被加入刷新競態檢查的 CI 67 取代；CI 67 截圖已確認文字完整，功能原始碼自 CI 65 未變。

## 0.5.4-orbs：集中編譯測試完成，CI 63 通過

2026-10-29，[CI 63](https://github.com/hugotang/padcheaper/actions/runs/40867358095) 全部成功，二進位來源 `90839427b54f3546bede33de226424c726b5277d`。原生／session／solver／規則／設定與既有回歸、arm64 iPhoneOS 編譯、瀏覽器、Mach-O／嚴格簽章及四份模擬器初次啟動／重啟報告均通過；四份都是 `phase=done`、`success=1`、零 failures。已檢視 Scene／舊式視窗的快捷按鈕、技能位置診斷及橫向畫面。旋轉在第一個前景、無過場的請求即完成；不能只憑這次成功斷言先前錯誤的唯一原因。

30 fps 加 12 ms 原生渲染延遲的 44 步路徑於 3033 ms 完整執行並放開；真正 4.1 秒停頓仍正確停止。還原第一格後插入 runner、參數讀取失敗、phase 22 及一般讀取失敗，恢復後其餘五格自動完成；真實接管仍不覆寫。快捷一次模式、連點、取消、設定鎖定、零技能施放及目標失敗不輸入均通過。這些是替身回歸結果，不能取代真機結算。

IMG_0407 光 T＋心四連三檔均達成 3／3，22／30／44 步、19／58／194 ms，未到期限；macOS 耗時不代表 iPhone。下載 dylib 為 4,782,112 bytes，SHA-256 `1a7305a381f5abc444956e56d64826aba78ce02890172275b9732ace3fa9968e`，與 CI、build-info 及 SHA256SUMS 一致。31 組戰鬥與 41 組轉珠指紋全部與原始 IPA 核對；manifest 內容與來源一致。

交付採 CI 63 二進位及 manifests，驗證記錄與文件另作純文件提交。`device_verified` 維持 false；原先 3600 秒關卡、六格還原、浮動操作、位置 2／3 技能拒絕及實際結算仍待新版真機結果。以下保留本批開發與前幾次測試的歷史記錄，最新驗證以本節開頭為準。

2026-10-29，使用者確認位置 2 夜一的規則 6 為原生拒絕，停止自動後手動可立即施放。新隊伍的規則 3／位置 3 ユークス＆ミヤ在其他技能完成後仍反覆被拒絕；手動使用進化後改盤技能可恢復。新 log 另有 39/45 步中斷。拒絕快取未清除不能解釋這次重查；複製 log 的充能 5 晚於技能判斷，不能推定拒絕當時已滿。詳見 [分析與修正](orb-skill-selection.md)。

IDA 確認原生新一次點擊於 `0x1005CCDC0` 清除 `member +1220` 的舊技能選擇；取消／完成後待命可保留該欄位，直接施放入口不代做清除。舊版無條件略過任何非預設選擇，會使這種待命隊員無法自動施放。新原始碼在原生 can-use 成功、單人及完整狀態再次校驗後，僅清除目標待命隊員的舊選擇並讀回核對，再進原生施放。冷卻、技能選擇框、所有非待命狀態、防重複與單人限制保持；不直接改充能或指定技能 ID。加入清除指令的 64-byte 指紋，以及完整選擇 ID 的競態比較。

複製診斷新增每條規則對應位置、角色及判斷理由，保留判斷當時的 state／累積充能／選擇值，停止後普通讀取或還原通用設定不會清掉。面板也列明規則與位置；新求路清除舊路徑進度，修正 `28/18` 的混用，但保留程序累計完成數。

修正從交換確認後重新起算間隔、造成 30 fps 多等一幀的計時缺陷；改從提交目標的 frame 計時，保留 65 ms、4 秒上限與逐步確認。加入當次技能／冷卻／階段診斷、不同停止原因及執行耗時。進化技能使用 32-bit ID；明細 getter 只在原生拒絕後呼叫，一般讀取仍不呼叫原生技能 getter。

沿用本對話「開始編譯測試」授權，定版 0.5.4-orbs。native／session／30-fps 渲染延遲回歸案例已補，完成上述 CI 63 驗證；41 筆轉珠指紋已與原始執行檔核對。0.5.3 的既有 CI 不算本批驗證；既有交付目錄及 ZIP 保持原樣，device_verified 維持 false。

同批新增 3600 秒腳本關卡套隊及整隊還原修正。腳本逐入口檢查，只有不含編隊指令的 bytecode 可共用空槽；保持原 program，新增四個原生指紋。還原時 ownership 暫時未能核對不再當成接管，排程保留；按還原停止自動轉珠／技能，新增各位置 pending／failed 診斷。原生分析、舊 log 的證據界線與案例見 [腳本套隊與還原](scripted-team-restore.md)。Windows 模型測試及完整 native／session 均已通過。

使用者要求快捷「自動轉一次／開始自動轉」。PC 旁新增兩個 44pt 按鈕，沿用既有目標／品質及連續技能規則；一次模式自動讀盤求路但不施放技能，通過目標、時間及盤面檢查後執行一條路徑。求路期間鎖住連點與設定變更，可隨時停止；不接續其他關卡。session／GUI 案例已在 CI 63 通過。

[CI 60](https://github.com/hugotang/padcheaper/actions/runs/40862953604)，來源 `4a3510635a3529b180142fce352ce0e0c14bd24c`：原生／session／model／設定全部回歸、arm64 iPhoneOS 編譯、瀏覽器及嚴格簽章通過。Scene GUI 完成新增快捷按鈕與技能位置診斷檢查，但最後旋轉請求回報 `BSActionErrorDomain error 2`，guest 及 overlay 都未轉為橫向；兩個旋轉斷言失敗，其他三份 GUI 報告未執行。已查看快捷按鈕及失敗時截圖，未交付此產物；以相同來源手動重跑 [CI 61](https://github.com/hugotang/padcheaper/actions/runs/40864616441)，保留旋轉檢查，尚不推定為產品問題或 runner 問題。

CI 61 的 model／solver／orb native 通過，但 session 的既有求路取消案例偶發失敗：`Tick` 先跑主執行緒回呼，快速求路可能已從 solving 進到 preview，之後才輪詢 solving 會永遠錯過。測試改為在回呼前觀察同步進入 solving 的時點，再取消並正常排空回呼，保留「不能產生任何輸入或恢復自動」斷言；目標變更的取消案例也使用相同方式。這是測試同步修正，沒有更改產品的求路或取消邏輯。待新來源重跑完整 CI，旋轉仍需完成核對。

[CI 62](https://github.com/hugotang/padcheaper/actions/runs/40865567714)，來源 `f25727c23daaef76be38cf7961cfb34dde785038`：取消同步修正後完整核心測試、編譯、簽章及瀏覽器通過，Scene GUI 仍只有旋轉的兩項斷言失敗。快捷截圖原本不必要地隱藏並立即顯示 editor window，現改為直接繪製目標 window，避免僅為截圖改變 UIKit 場景；旋轉測試新增每次嘗試的場景、視窗、支援方向及過場資料，僅在前景且無切換時請求，仍保留全部幾何斷言。待驗證，未交付 CI 62。

## 0.5.3-orbs：集中編譯測試完成，CI 59 通過

2026-10-29，使用者明確回覆「開始編譯測試」，集中驗證下面的盤面效果及光 T／心四連批次。新版定為 `0.5.3-orbs`；既有版本交付檔保持原樣。

Windows x64 的 GCC／G++ `-O2 -Wall -Wextra -Werror` 已編譯通過，求解器／model 回歸全部通過，含新增效果、形狀、三種尺寸、獨立消除／四連 oracle、期限、取消及重播。IMG_0407 的光 T＋心四連三檔均為 3／3：快速 22 步／12 ms、均衡 30 步／38 ms、深入 44 步／100 ms；各路徑均通過獨立四連及消除／重播核對。心連消至少 4 顆對照也三檔全部達標。這是截圖轉錄的普通盤面和一次桌面量測，沒有原生 timer／token／完整效果，不代表 iPhone 時間或真機成功率。

已以相同 probe 編譯已交付 0.5.2 的 `2c3362d` 與目前 solver，完成 38 個輸入 × 兩種目標 × 三種品質 × 兩版，共 456 次獨立路徑／消除驗證，全部有效。舊版在 IMG_0407 三檔皆為 2／3，缺心四連；新版三檔全部達標，24 步上限的額外對照也三檔達標。36 個合成盤面上的光 T＋心四連由 23／27／28 提升至 28／32／33；快速有 1 個盤面退步、其餘新增 6 個達標，均衡與深入沒有該組目標的個別退步。中位數時間由約 4.8／12.5／36.3 ms 增至 9.9／24.2／71.4 ms，兩版本批均未到時間上限。這是以較多計分成本換取本樣本較高達標率，不代表所有盤面更快或一定有解。完整輸入、路線與數據見 [對照報告](../research/orb-shape-results.json)；22 步見證已補入回歸案例。

[CI 57](https://github.com/hugotang/padcheaper/actions/runs/40840899767)，來源 `a4eca7cdfc9f5b594ed4c5109ad5a408b83d4153`：完整原生／session／規則／設定測試、arm64 iPhoneOS 編譯、瀏覽器與嚴格簽章檢查通過。GUI probe 的新增效果案例未引入 `PHOrbModel.h`，造成 `PHOrbTypes` 與效果旗標未宣告；已補上引用，待手動 CI 重跑。此錯誤在測試程式，未改動求解器或執行邏輯；CI 57 產物未交付。

[CI 58](https://github.com/hugotang/padcheaper/actions/runs/40841796580)，來源 `f810b57c262f864480a7e06770a605f10564322c`，全部步驟成功，四份 GUI 報告均為 `phase=done`、`success=1`、零 failures。macOS 上 IMG_0407 心四連三檔均達標，22／30／44 步、23／66／215 ms；這不是 iPhone 耗時。下載後檢視截圖發現效果盤面位於可見範圍下方，未能核對全盤標記。probe 已加入捲到盤面的操作，確認全部行列及固定操作列可見後再截圖；待下一次手動 CI，CI 58 尚未交付。

2026-10-29，[CI 59](https://github.com/hugotang/padcheaper/actions/runs/40843708271) 全部成功，二進位來源 `b3b0af8d2b9788b9d7b4b6146cdeca723d02d230`。原生／session／rules／profiles／planning／設定與既有回歸、arm64 iPhoneOS 編譯、瀏覽器、Mach-O／嚴格簽章及四份模擬器／重啟報告均通過。四份報告都是 `phase=done`、`success=1`、零 failures；已檢視 Scene 及舊式視窗的三種尺寸完整效果盤面、禁用執行提示、缺項訊息與技能規則失敗草稿。較密集的複合效果標記會縮小字級，真機可讀性仍需核對。

IMG_0407 的光 T＋心四連在 CI 59 三檔均達成 3／3，22／30／44 步、20／58／176 ms，未到期限；macOS runner 的時間不代表 iPhone 效能。下載 dylib 為 4,746,800 bytes，SHA-256 `7f8b5f55968a2cf97453d4e3fb532064f4771bb3ee814641fc7b7eb31df9c56d`，與 CI、`build-info.json` 及 `SHA256SUMS` 一致。原始 IPA 的 bundle／版本／build／arm64／UUID／執行檔雜湊及 36 筆指紋亦全部核對；三份下載 manifest 與來源 JSON 內容相同。

交付使用 CI 59 的二進位與 manifests，更新說明及驗證記錄另以純文件提交保存。Windows 對照報告的 solver／probe 雜湊仍與本次來源一致；先前 456 次量測無須因 GUI probe 變更重跑。安裝方式見 [0.5.3 更新說明](release-0.5.3.md)。CI 使用替身資料，實際效果位置、四連回血、轉轉時序及技能結算仍待真機，`device_verified` 維持 false。下列「未編譯測試」段落保留各批原始開發狀態，最新驗證以本節為準。

## 光 T／心四連：判定與搜尋已修改，未編譯測試

2026-10-29，使用者提供 IMG_0407，最後確認目標為光 T 1 組、心連消至少 4 顆 1 組及最低 1 Combo；改為心四連時三種品質均未取得完整路線。保存 [7×6 盤面樣本](../research/orb-shape-0407.json) 並完成原生消除計數及心四消分支的靜態對照後，使用者要求「動手」。以下為新增原始碼，詳見 [判定差異與搜尋修正](orb-shape-search.md)。

四連現在只要求首批實際消除群組恰好為橫／直 4 顆，允許未消同色鄰珠；仍拒絕五消、與其他消除組合併及僅在連鎖才形成的四連。L／T／十字／3×3 保留原有鄰珠限制，連消至少 4 顆的設定語意不變。

形狀搜尋加入最多 6 個模板的缺珠／干擾珠／可通行補珠距離、剩餘多組估計、單組目標兩兩布局衝突及最弱條件進度。每層約四分之一名額保留不同缺項／布局／起點的候選並穿插展開；含形狀或多相位轉轉時逐候選檢查期限。品質與 API 預算上限、不可變盤面、取消、單人限制、毒／爆彈、封條／轉轉／刺珠與重播門檻維持。未另加無上限搜尋或第二輪局部求解。

session 的預覽／停止訊息增加缺少的目標與目前／要求組數，另列求路耗時、是否到時間上限及步數上限；形狀編輯與低血補心文案同步更新。新增 `orb_shape_solver_tests.inc` 並接入入口，包括獨立首批四連 oracle、三種尺寸、橫／直及合併群組、首批與連鎖、效果及連續路徑。截圖樣本的兩組條件 × 三種品質會在日後執行時輸出命中／步數／耗時／期限／評估數；沒有預設一定有解。

靜態檢查已完成：`PHOrbModel.c`、`PHOrbSolver.cpp` 與 solver 測試來源的 `-fsyntax-only -Wall -Wextra -Werror`，沒有產生物件檔；7 個 Python 工具與 6 段內嵌 Python 的 AST、3 個 shell 的語法、4 份設定／target JSON、36 筆 guard 的 generator／header 契約、24 份來源括號結構與 60 個本地 include、12 份變更文件的 91 個相對連結及 6 段 JSON 範例、52 個腳本來源／文件路徑、截圖轉錄／珠數／修正後目標與 C++ 案例的一致性。四份效果及一份形狀案例均已接入入口；CI 仍只有手動 dispatch，無啟用中的 Git hooks。

所有新增測試仍未執行，也未編譯、跑基準、觸發 CI、打包、提交或推送。沒有新 dylib，既有 `E:\ipa` 交付檔未更動。Objective-C／iPhoneOS 編譯、GUI 文字、截圖盤面在既有預算內的達標結果、效能及真機表現仍待集中驗證，不能以語法檢查或舊版 CI 成功代替。

## 盤面效果批次：原始碼已加入，未編譯測試

2026-10-29，接續夜一轉轉、邪魔／毒／猛毒／爆彈及「雲、封條、暗闇等全部適配」要求。新增雲／普通暗闇／超暗闇、封條／固定起點、弱化／釘／Combo／刺珠、不可消、最少直線及相連消除門檻。轉轉讀取位置／色表／格數／週期，枚舉所有共用相位並避開轉轉格；毒／猛毒禁止確定性消除，爆彈必須首批全消，路線避開刺珠。完整範圍、原生依據與限制見 [盤面效果](orb-effects.md)。

model、solver、native reader、技能缺珠／妨礙條件、低血補心、session 每步核對、預覽與診斷已一起修改。未知珠型／旗標及不一致資料繼續阻擋，單人限制保留。manifest 新增 10 筆 64-byte 指紋，共 36 筆；版本字串暫沿用工作區基準，並不代表既有 0.5.2 二進位包含這批功能。建置時需另定交付版本，既有 `E:\ipa` 版本資料夾與壓縮檔未更動。

已先寫入效果 oracle、native memory、session、rules、recovery 及 GUI 案例，**未執行任何套件、GUI 或編譯**。源碼覆核另補齊普通暗闇在重播交換後的清除；多相位轉轉改為逐候選檢查搜尋時間，避免一次舊批次需評估最多十倍相位。新增三種尺寸的 oracle、6／7 顆直線門檻、轉轉取消／短時限，以及錯誤雲／封條／起點／不可消／暗闇資料的拒絕案例；均待執行。

靜態檢查已完成：`PHOrbModel.c`、`PHOrbSolver.cpp` 及 solver tests 的 `-fsyntax-only -Wall -Wextra -Werror`，未產生物件檔；7 個 Python 工具與 6 段腳本內嵌 Python 的 AST 解析；3 個 shell 腳本的 `bash -n`；4 份設定／target JSON 的格式與重複鍵；orb generator scope／36 筆指紋契約及已保存 header 一致性。36 筆 64-byte 指紋也已和目前 `pad.i64` 的原生位元組及 SHA-256 逐筆核對一致。另完成 22 份 C／Objective-C／C++ 檔的括號結構、57 個本地 include、11 份變更文件的 83 個相對連結與 6 段 JSON 範例、51 個腳本來源／文件路徑及 Git 差異空白檢查；四份新效果案例已接入既有入口，但未執行。

CI 仍只有 `workflow_dispatch`，無啟用中的 Git hooks；沒有編譯、執行測試、觸發 CI、打包、提交或推送。generator 僅更新忽略追蹤的 header，既有交付檔未更動。Objective-C／iPhoneOS 編譯、GUI 文字可讀性、所有行為與真機驗證仍待集中建置，上述靜態檢查不代表它們已通過。

更正先前設定文件：已交付的 0.5.2 尚不能直接轉轉，夜一 #14055 的 type 207 子技能會產生 1 格、4 回合、0.5 秒週期轉轉，因此舊版不應無條件自動施放夜一再期待繼續。新原始碼也只在全相位達標時放行，不抓指定顏色。此前 CI 56／裝置 log 僅是舊版普通盤面基準。

## 0.5.2 裝置診斷後續：設定與驗收記錄

2026-10-29，接續使用者的「看 log，下一步」。最新 0.5.2 診斷顯示起點接受、路徑 21/21、程序累計 12 條、輸入故障 0，最近一輪連續模式完成 5 次轉珠及 8 次技能確認，最後由使用者手動停止。詳見 [裝置記錄](device-testing.md)。完整診斷未加入 repo；不將程序累計、局部技能記錄或求路目標達成當成完整通關驗收。

核對現有規則與公開 [GameWith 隊伍](https://xn--0ck4aw2h.gamewith.jp/article/show/574233)後，新增 [雨竜／白哉設定](uryu-byakuya-0.5.2.md)：保留兩隻白哉同組、間隔 1，將卯之花烈改為覺醒無效／不可消的獨立救援規則，手動指定光 T 與心四連。原本提出的夜一就緒規則已依後續轉轉分析更正：0.5.2 保持停用。規則 1 在其他技能完成後再次顯示不可用符合既有重新判斷流程，沒有據此修改原生輸入或冷卻。

當時僅更新文件與設定建議，尚未修改原生源碼；後續效果程式批次另列於上節。檢查文件差異、相對連結與 JSON 片段；未執行測試套件、編譯、CI 或打包。完整輪替、就緒技能的實際效果、光 T／心四連預覽與執行、多尺寸及最終結算繼續列為待真機驗收。

## 0.5.2-orbs：iPhone 起點輸入修正，CI 56 完成

2026-10-29，[CI 56](https://github.com/hugotang/padcheaper/actions/runs/40816242119) 全部成功，二進位來源 `2c3362d7a928d64e83837dc0f92d9505d0da8a38`。原生／模型／規則／策略及既有回歸、arm64 iPhoneOS 編譯、Mach-O／嚴格簽章、瀏覽器，以及 Scene／舊式視窗首次啟動與重啟均通過。四份 GUI 報告都是 `phase=done`、`success=1`、零 failures；已檢視「技能就緒就放」、失敗草稿保留與兩種擴充尺寸的畫面。

下載的 dylib SHA-256 為 `e2c2540bd922ac1f59c2d63567d45244014bda3f75f4932dfaba153acf0524d2`，與 CI、`build-info.json` 及 `SHA256SUMS` 一致。原始 IPA 的 UUID、執行檔雜湊及 26 筆指紋重新核對通過；原生位址及單人限制保持一致。交付來源固定為 CI 56 的二進位與 manifests，文件補記獨立保存。iPhone 起點修復、白哉實際技能與其餘裝置驗收仍待真機回報；CI 使用替身資料，`device_verified` 維持 false。

2026-10-29，使用者回報 iPad 可正常自動轉珠，未指定其版本、尺寸或其他新增功能；iPhone 的 0.5.1 剛開始就停止。iPhone 診斷顯示普通單人 6×5、phase 2、30 fps、輸入安靜且版本校驗通過；路徑 0/29，原生日誌原因為「遊戲未接受起點」。完整裝置診斷不加入 repo。這次是已授權集中編譯測試的缺陷後續修復。

原生 `0x10060D1F0` 在螢幕比例至少 2.0 的 phone layout 3，略過帶有 began 的第一幀，下一幀 held 才選珠；layout 由 `0x1004D5A6C` 設定。舊 executor 等待起點時每幀重送 began 並清空私有 input bank。修正版每條路徑只送一次 began，之後保留私有 bank 並持續 held；仍確認起點及每格交換，不更改原生位址、26 筆指紋、逾時、輸入還原及單人限制。清理沒有持有的珠或已改變的場景時保留最初停止原因；診斷增加起點 sent／accepted。

規則編輯器新增「技能就緒就放」按鈕，把既有 `every` 設為 1，保留其他條件、輪替組與保留樓層，不新增 config 欄位。兩個 2 回合技能各設同組、間隔 1，才能每個轉珠回合輪流檢查。

新增測試案例涵蓋三種尺寸於 30 fps 延後接受起點、連續兩回合各按下一次、拒絕起點後原因不被清理覆蓋、私有 held bank 保留且真實輸入逐位元組不變，以及快捷設定與保存失敗／成功的草稿條件保留。已完成差異／JSON／文件連結檢查及 target／battle／orbs 生成；原始 IPA 的 UUID、執行檔雜湊及 26 筆指紋亦已重新核對一致。

[CI 54](https://github.com/hugotang/padcheaper/actions/runs/40813241076)，來源 `481ff9cd371256de2d876b0edf7a00867635af66`，原生／模型／規則／策略與既有回歸、arm64 iPhoneOS 編譯、Mach-O／嚴格簽章及瀏覽器檢查通過，GUI 未完全通過。Scene 首次啟動與重啟兩份報告成功；舊式視窗首次啟動的 13 項失敗集中於最初浮動按鈕及其衍生操作，新增技能快捷鍵、保留條件與儲存失敗草稿沒有失敗，legacy 重啟尚未執行。

原有 startup probe 固定等待 3 秒，legacy discovery 又只保存最後出現的高層視窗，可能被鍵盤等其他視窗覆蓋。probe 改為保存弱參考候選視窗，依實際 bubble hierarchy 找到浮窗，並在最初與重啟都等待按鈕已掛到可見視窗；15 秒上限，失敗仍回報，既有斷言保留。這是測試同步／視窗查找修正，沒有改動 runtime 輸入或 feature gate。新版待手動 CI 重跑；CI 54 產物未交付，既有 `E:\ipa` 交付檔保持不變，真機 iPhone 修復仍待回報。

[CI 55](https://github.com/hugotang/padcheaper/actions/runs/40814761457)，來源 `95e3ef9d358c11eb83224782054b7417412725b8`，原生、arm64 編譯、簽章及瀏覽器再次通過。Scene 首次啟動完成全部流程，僅最初「Floating button must receive touches」失敗，後續 GUI／新增快捷設定沒有失敗；其餘三份報告未執行。新的早期等待只檢查 view 已掛到 window，尚未保證 Auto Layout 已完成；probe 改為先佈局並等待至少 44×44 的按鈕 bounds，以實際中心點核對 hitTest，保留原斷言並附 frame／bounds／point／hit 類別供失敗診斷。CI 55 產物未交付，待重跑完整流程。

## 已確認基準

- `0.5.0-orbs`，commit `f3662f40a54018cc46afa7509a92a8b7f6c3924e`：CI 49 通過。
- 使用者於同日回報「已測試通過」，記錄為這版單人 6×5 自動轉珠的真機通過回報。完整記錄見 [真機測試](device-testing.md)。

## 0.5.1-orbs：集中編譯測試完成

2026-10-29，使用者明確要求編譯測試，開始集中驗證以下六批功能。
首次執行 [CI 50](https://github.com/hugotang/padcheaper/actions/runs/40737759007)，來源 `2ff2622098fcffec63f2397dcfc9877b6e2dc16e`：generator、隊長資料、編隊模型、輸入模型／reader 及戰鬥模型／preset 測試通過；技能規則編譯因輔助函式 `Boolean` 與 Apple SDK 型別同名而停止，當時未執行後續測試或產生 dylib。規則及策略檔中的同名函式改為帶有模組前綴的名稱後，由 CI 51 重跑。以下「未執行」靜態檢查記錄屬於各批功能提交時的狀態。

[CI 51](https://github.com/hugotang/padcheaper/actions/runs/40739076517)，來源 `658a1bde0a1274b70547a2d5f7cbf59288564a32`：`ios/test.sh` 全部通過，包括新增規則、策略、求解器、原生／session、低血心珠、設定保存及既有回歸。iPhoneOS 編譯發現 `PHRuntime.m` 未引用宣告 `PHOrbRecoveryValid` 的 `PHOrbPlanning.h`；補上後由 CI 52 確認 dylib 編譯，GUI 最後由 CI 53 通過。

Windows x64 的 GCC／G++ `-O2 -Wall -Wextra -Werror` 求解器／model 套件亦已通過。另以三種尺寸、4 個固定種子、3 種品質及「高 Combo／任意色 L／L 加心珠至少三連」共 108 次量測，全部回傳路徑通過獨立重播與消除 oracle，珠數不足時沒有路徑。快速／均衡／深入平均耗時為 6.34／16.54／46.52 ms，最大為 12.37／34.05／84.78 ms。L 加心珠在各品質的 12 個盤面中分別達標 9／9／10 個，其中 2 個均因心珠不足而拒絕，快速及均衡另有 1 個目標未達而禁止執行。這是桌面樣本，不代表 iPhone 耗時或每個盤面都能求得解。

[CI 52](https://github.com/hugotang/padcheaper/actions/runs/40741771759)，來源 `893304732b459c3d05bfa5c1e1c31672fddb0cbe`：原生套件、arm64 iPhoneOS 編譯、簽章／Mach-O 及瀏覽器編輯器通過；模擬器 GUI 未通過。報告與最終狀態檔顯示目標已寫入，但 probe 僅固定等待 0.4 秒便檢查 dismiss 並開啟下一頁，後續鍵盤與草稿檢查受到尚未完成的彈窗切換影響。probe 已改成 15 個異步階段，等待實際展示／關閉及 key-window 狀態，每階段有 10 秒上限，原有 38 個斷言保留；截圖改為完整 window，包含原先被漏掉的彈窗。修正由 CI 53 完整重跑驗證，CI 52 的產物未交付。

2026-10-29，[CI 53](https://github.com/hugotang/padcheaper/actions/runs/40748683671)，來源 `96f5b2ffbbdaea273dba887aa9d8f73ff546ee99`，全部成功。`ios/test.sh` 的原生／模型／規則／策略／HP／低血心珠及既有回歸、arm64 iPhoneOS 編譯、Mach-O／簽章、瀏覽器編輯器，以及 Scene／舊式 AppDelegate 視窗各自首次啟動及重啟的四份 GUI probe 均通過。四份 probe 都是 `phase=done`、`success=1`、零 failures；已檢視新增設定頁、失敗草稿、兩種新增尺寸及既有編隊畫面。

下載 dylib 的 SHA-256 為 `08ec12903762558e9d994c0fae897b57aba58236ae6fbcf6c2bf2d39506042e4`，與 CI 日誌、`build-info.json` 和 `SHA256SUMS` 一致。交付固定使用 CI 53 的二進位與 target manifests；完成後只更新文件和驗證報告，不將文件提交當成另一份已編譯源碼。原始 IPA 的 bundle／23.6.0／build 106878／arm64／UUID／執行檔雜湊及 26 筆指紋均一致；本機與 CI JSON 檔的換行差異不影響 manifest 內容比對。

新版交付與更新步驟見 [0.5.1 安裝說明](release-0.5.1.md)。CI 沒有執行真正 PAD 戰鬥，新增功能的 `device_verified` 仍為 false；下列真機驗收繼續保留。

- 7×6／5×4：讀取全部格子、依原生行列轉換、原生座標拖珠、最後一格放開及依尺寸繪製預覽。
- 求路品質：快速／均衡／深入，保存至 `config.json`，舊設定預設均衡。設定寫入成功才生效；切換後作廢舊預覽；執行中的路徑不更換品質。
- 步數依原生操作時間、frame 間隔及 4 秒執行上限縮短。深入模式不提高拖珠速度。
- 原生頁面固定返回與主要操作列，避免設定增加後需要捲到最底才可操作。
- 形狀目標：L／十字／T／3×3／整橫排／整直行／四連，另有連消、多色與最低 Combo。最多 6 項、指定珠色與組數，全部成立後才開放執行。原生編輯頁保存成功才發布；失敗保留草稿並顯示固定位置的錯誤。
- 隊長盤面：離線結構化資料帶入目前戰鬥雙隊長的部分最低盤面條件，未知規則阻止自動規劃並列出原因；HP、技能使用及覺醒／攻擊屬性有效性明示未評估。角色改變取消舊預覽／輸入，並在下次讀盤重新解析；原生按下或交換那一幀改變角色也須停止，不接受新角色接續舊路徑。詳見 [形狀與隊長盤面](orb-goals.md)。
- 一鍵連續：限目前單人關卡，先處理技能，再求路與確認原生轉珠，等消除結束及交換計數歸零後才進下一回合；技能 phase 不當成新回合。開始意圖不持久化，離場／背景／手動／多人／總開關關閉即停止。
- 技能規則：最多 12 條，可指定位置、當前角色編號、回合間隔、樓層、缺珠，以及敵人傷害吸收／屬性吸收／傷害無效／Combo 吸收。條件交集、優先順序、每位置每回合一次、施放完成確認與技能後重讀。採原生 can-use 與確認施放入口；編輯與保存失敗的草稿處理已加入。見 [連續轉珠與技能規則](orb-automation.md)。
- 特殊珠型／效果、轉轉及特殊消除規則仍不能直接轉珠；規則可先用技能補救，未解決仍停止。修正 `generate_orbs.py` 的舊 scope 字典與上一批目標 metadata 不一致問題，並加入技能欄位與指紋契約。
- 技能循環：六組輪替互斥、本場一次、位置共用保留樓層；停止後重開保留本場與當回合紀錄，原生啟動不確定不重試。新場才清除一次性紀錄，群組於原生接受後輪到下一名。
- 策略檔：最多 64 份，新增／複製／刪除／選用，綁定開始時的本體角色及關卡；可於明確開始時自動配對，衝突或錯隊停止。策略與目前設定同筆寫入，失敗保留草稿，變身與切層不重選策略。停止後回載通用設定不清除實際執行策略的輪替紀錄。
- 妨礙盤面：基本六色鎖珠可求路及預覽；轉轉、不可消、弱化珠、特殊珠型與未支援效果可觸發指定技能，完成後重讀，未解除仍停止。尚無轉轉時序求解。詳見 [策略與妨礙盤面](orb-strategies.md)。
- HP／我方異常自救：可選 HP ≤百分比、暫時覺醒無效、任一隊員綁定或技能封印條件；與舊條件取交集。只讀核對當前 HP、鏡像、固定／比例關卡及臨時有效上限；未知資料不假設滿血。關卡禁止覺醒與暫時無效分開。
- 必要技能：其他技能或同組替補可先補救／加速，轉珠前仍觸發的必要規則或群組須有完成確認；嘗試與確認分開保存，停止重開不能把不確定啟動當成成功。保留樓層、本場一次及每位置限制仍生效。
- 決策原因：顯示最新逐條觸發／未觸發／不可用原因與 HP、異常狀態。求路後我方狀態改變會取消決策，原生按下或交換當幀改變仍放開已持有的珠。設定及策略同筆保存，GUI 失敗保留草稿。詳見 [HP 自救與必要技能](orb-survival.md)。
- 第六批低血心珠：2026-10-29，新增預設關閉的 HP 門檻及 1–3 組心珠至少三連／四顆直線。技能完成後重讀，再與原有目標取交集；相同目標取較高組數，六項上限、心珠不足或未達標均停止。必要技能仍先處理，手動求路不套用；設定隨策略原子保存，保留失敗草稿與逐回合原因。沒有回復量或傷害估算。見 [低血心珠](orb-recovery.md)。

## 已完成的自動驗證

- 求解／model：三種尺寸與品質、獨立消除 oracle、形狀／顏色／多目標、珠數不足與衝突、不可變快照、鄰接路徑、取消、舊 token 與搜尋上限；另有上述 108 次桌面量測。
- 原生／session fixtures：首末格與額外列、逐格交換及放開確認、尺寸／隊長／HP 變化取消、未達標禁止輸入、低 frame rate 時間預算、手動輸入所有權、多人 latch 與故障恢復。
- 連續／技能／策略：啟動與完成分開確認、防重複、技能後重讀、必要技能、輪替與替補、保留樓層、本場一次、跨停止紀錄、策略配對與衝突、背景／手動／逾時／帳號邊界。
- HP／低血心珠：固定／比例／臨時有效上限與未知資料、整數及浮點邊界、我方異常、技能後心珠目標合併、六項上限、三種尺寸與鎖心珠、必要技能優先及手動模式不套用。
- 設定／資料／GUI：舊設定相容、原子保存、成功回讀／重啟、失敗草稿、數字鍵盤與遊戲焦點、固定操作及錯誤列、隊長資料解析、兩種視窗模式與既有編隊回歸。
- arm64 iPhoneOS dylib、最低 iOS 15、簽章與 Mach-O；原始 IPA 的 26 筆指紋、下載產物雜湊及來源 commit 核對。

## 真機仍待驗收

1. 7×6／5×4 的顏色、格子座標、完整路徑與最後放開；三種品質、形狀／隊長盤面、手動中斷與停止。實際 iPhone 求路時間及首次隊長資料解析延遲另量測。
2. 連續跨回合、四種敵人條件、繼承／複合／進化／變身技能、加速／造珠／技能清場後重讀、多樓層及最後結算；核對每 frame 讀取成本。
3. 輪替／一次性／保留樓層、停止再開始及新場紀錄、策略錯隊與配對衝突、變身後保持本場策略，以及真機鍵盤／保存／重啟流程。
4. 鎖珠交換／消除及旗標保留、其他效果混合拒絕、轉轉／不可消的解除技能與逾時；原生新增欄位仍須實際對照。
5. 不同 HP 關卡與我方異常、必要技能的實際效果、回血／造心／消除心珠後的讀取時機、三種尺寸的多組／四顆直線心珠。不同回復力隊伍的效果另核對，目前沒有回復量估算。

先前 `0.5.0-orbs` 的真機通過回報僅作為普通單人 6×5 基準，不取代上述新增功能驗收。以下靜態檢查段落保留各批提交當時尚未建置的歷史。

第四批已做 7 個 Python 工具的語法解析、4 份 JSON 格式、21 筆程式指紋與 scope 契約、原始碼／連結清單、24 份 C／Objective-C／C++ 原始碼的括號結構及 Git 差異空白檢查。

第五批源碼審查後已完成靜態檢查：7 個 Python 工具及建置腳本內嵌 Python 的 AST 解析；4 份設定／目標 JSON 的格式與重複鍵檢查；26 筆 64-byte 指紋的 SHA-256、RVA／VA 範圍，以及 generator AST 中的 scope／必要指紋集合與 HP offset 一致性；19 份變更或新增 C／Objective-C／C++ 檔的括號結構與本地 include；5 份文件中的 24 個本地連結及 JSON 範例；建置來源與文件清單；Git 差異空白檢查。另核對 CI 仍僅手動觸發，沒有啟用中的 Git hooks。未執行任何 generator、建置、測試套件、CI 或打包，也未改動既有交付檔。這些靜態檢查不代表 Objective-C／C++ 已通過編譯或真機技能入口已驗證。

第六批完成源碼審查與靜態檢查：7 個 Python 工具與 6 段腳本內嵌 Python 的 AST 解析；4 份設定／目標 JSON 的格式、重複鍵與預設關閉值；新增心珠 scope 與 generator AST 一致，原有 26 筆指紋的 SHA-256 及 RVA／VA 檢查通過；17 份變更或新增 C／Objective-C／C++ 檔的括號結構與 include；建置／GUI 來源及文件清單；5 份文件的 27 個本地連結及 4 段 JSON 範例；Git 差異空白檢查。CI 保持手動且無啟用中的 Git hooks。本批仍未執行 generator、編譯、測試套件、GUI probe、CI 或打包；上述只屬源碼與格式檢查，不是功能測試通過。
