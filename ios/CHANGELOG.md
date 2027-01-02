# PADCheaper iOS 版本紀錄

## 0.5.118-rust（2027-01-02 實驗版交付）

- 「武裝無效時補 L」依各色實際可用的回復量，優先用首消 L 解完全部剩餘回合。每組解 4 時，剩 4、5、6、9 回合分別優先找 1、2、2、3 組。只有原生確認舊效果會在回合末扣 1 時，才允許差 1 回合的備案。[版本說明](docs/release-0.5.118.md)
- 一般單人 Auto 有單 L 備案時，仍可在時限內嘗試撈珠完成雙 L。固定攻略保留每一步的必要消法和單 L 限制。診斷按實際選路記錄 `choice.predictedTurns`、`targetLTurns` 和 `naturalTickCredit`。[回復規則](docs/assist-recovery.md)
- 修正同一種 L 有多個撈珠方案時，備案搜尋時間分得太少的問題。7854／1 B17 G31 的雙 L 至少需預留 368 幀，可用 360 幀。Windows 帶入原隊伍資料，800 和 2,000 ms 各五次重搜均找到 24 步火換心、木 L、光純直和三心，預留 229 幀。[開發紀錄](docs/development.md)
- 純 C++ 和 Rust 比對兩輪 Session 測試均在 240 幀盤撈兩光完成雙 L，90 幀盤採用單 L，兩種情況都只放手一次。原生、Profiles、求路器、C++ ASan／UBSan、iPhoneOS arm64 編譯及嚴格簽章、瀏覽器及四輪模擬器測試通過。真機待核對雙 L、備案和放手後實讀。[CI #362](https://github.com/hugotang/padcheaper/actions/runs/53285403951/attempts/1) · [驗證收據](research/verification-0.5.118.json)

## 0.5.117-rust（2027-01-02 實驗版交付）

- 「轉珠與技能」→「技能與回復」新增「單人技能忽略 CD（除錯）」。單人 Auto 的一般規則、全新開場、固定攻略和 Stage 綁定戰鬥可提前開技。開關預設關閉，僅本次啟動有效。手動變身後接續開場仍依原生 CD 判斷。手動轉一次、3 人含續玩、4 人和 8 人均排除。[版本說明](docs/release-0.5.117.md)
- 原生就緒檢查只暫充指定隊員，還原並核對充能與副本後才啟動。要提前開武裝技須指定武裝。技能封印、隊員綁定、使用次數、規則間隔及輪替組仍生效。一般規則可在 `skillUseHistory[].nativeDecision.cooldownDebug` 核對充能與啟動結果。[開發紀錄](docs/development.md)
- 原生記憶體測例確認小櫻本體技 67884 的充能在判定時由 1 暫補至 4，啟動前回到 1。純 C++ 和 Rust shadow 兩輪 Session 分別模擬連續兩回合遇到覺醒無效，每輪均以 1／4 和 3／4 充能取得兩次施放回執。
- CI #360 通過原生、Profiles、兩輪 Session、求路器、C++ ASan／UBSan、iPhoneOS arm64 編譯及嚴格簽章、瀏覽器及四輪模擬器測試。真機待驗實際施放、解除效果、消耗和下一回合充能。[CI #360](https://github.com/hugotang/padcheaper/actions/runs/53237522158/attempts/1) · [驗證收據](research/verification-0.5.117.json)

## 0.5.116-rust（2027-01-01 實驗版交付）

- 一般單人預覽、轉一次及 Auto 可用同一個轉轉格交還最多兩顆妨礙珠，依序優先處理爆彈、猛毒、毒、邪魔。離格後會原位持珠，等同一顆妨礙珠轉為色表首色。已有安全普通解時，須保留消除、回復和攻擊條件才會改走交換路徑。[版本說明](docs/release-0.5.116.md)
- 7854／1 B9 的 G30 原盤在 Windows 五次重搜都找到 21 步雙換路徑。預留 178／180 幀，144 組取色與放手組合都保住光三、首消心四及至少 4 Combo。macOS 純 C++ 和 Rust shadow 兩輪模擬都完成兩次換色並放手，殘留爆彈 0，餘 107 幀。[開發紀錄](docs/development.md)
- Rust 與 C++ 逐次核對可取色範圍及換色時間，Windows 額外比對 44,652 次，零失配。單人放手重試會再核對盤面、隊伍與輸入。離線重播器分別顯示預測、換色讀回及中止後的清理放手。[離線回放](tools/solver-replay/index.html)
- CI #359 通過原生、Profiles、兩輪 Session、C++ ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章、瀏覽器及四輪模擬器測試。手機實際換色、放手、爆彈處理、HP 及後續等技回合待驗。[CI #359](https://github.com/hugotang/padcheaper/actions/runs/53147102547/attempts/1) · [驗證收據](research/verification-0.5.116.json)

## 0.5.115-rust（2027-01-01 實驗版交付）

- 單人連撈首取仍按全部色相預留。之後依上次交還的珠色、換色順序和回程步數算等待時間。交還延遲或錯過進格時機時，按原生倒數重算，時間不足就停止並放手。[版本說明](docs/release-0.5.115.md)
- 7838／3 B3 的 G260 在前版因三撈最低需 519 幀而停止。Windows 五次重搜及 macOS 測試均找到 15 步、預留 315 幀的三撈心路徑。G95 假設首步扣至 390 幀，也能保留兩個獨立光直行、一個獨立木直行及心四。[開發紀錄](docs/development.md)
- Rust 取色時間 ABI v1 比對選定路徑的逐次等待和完整預算。全部相符才採用 Rust 診斷。Windows 抽測 57 種色表、21,888 組排程、76,608 次交換，非預期差異為 0。
- CI #358 通過原生、純 C++ 及 Rust 兩輪 Session、C++ ASan／UBSan、arm64 iPhoneOS 編譯與簽章、瀏覽器及四輪模擬器測試。實機待驗連撈進出格、首步扣時、放手、隊長條件及 HP 讀回。[CI #358](https://github.com/hugotang/padcheaper/actions/runs/53103638430/attempts/1) · [驗證收據](research/verification-0.5.115.json)

## 0.5.114-rust（2026-12-31 實驗版交付）

- 修正低血時固定心珠不足就提前停止的問題。一般單人 Auto 和智慧轉一次可按完整目標補火、水、木、光、闇、心，同一路徑可連撈不同色。Auto 改求隊長方案時會保留低血要求，並記錄前一輪的缺色與時間限制。[版本說明](docs/release-0.5.114.md)
- 新增獨立直行搭配四連的求路引導。假設技能 +2 Combo，以原盤重搜，G52 一次取心 27 步，G95 在 420 幀預算下取兩心 28 步。假設 G95 首步扣至 390 幀，改求保留一個光直行和心四的隊長方案，搜得 18 步。[開發紀錄](docs/development.md)
- Rust 庫存 ABI v1 比對起盤六色及形狀需求，整盤相符才採用診斷摘要。Windows 抽測 15,000 盤、90,000 筆珠色資料，以 Rust v5 核對一般及不可消回復合計 205,295 個相位。C++ 負責選路及放手安全。
- CI #357 通過純 C++ 和 Rust 兩輪 Session、原生測試、C++ ASan／UBSan、iPhoneOS arm64 編譯與簽章、瀏覽器及四輪模擬器測試。實機仍待核對首步扣時、取色交還、隊長條件、心四及 HP 讀回。[CI #357](https://github.com/hugotang/padcheaper/actions/runs/52963975347) · [驗證收據](research/verification-0.5.114.json)

## 0.5.113-rust（2026-12-31 實驗版交付）

- 單人求路、抓珠及持珠等待會預留首次交換的減時。若連撈時間不足，Auto 可在起手前重算隊長方案。新增抓珠、首步和拒絕時的時鐘紀錄。中途放手時保留完整路徑預測，隊長達標欄位留空。[版本說明](docs/release-0.5.113.md)
- Rust v5 比對不可消回復及解除後的盤內連消，所有相位與 C++ 相符才採用。Windows、macOS 各通過 62 組輸入、306 個相位。Windows 另抽測 18,000 盤、205,295 個相位，重播 19 盤完整放手共 528 步，另核對 G117 的第一步中止與完整預測。[開發紀錄](docs/development.md)
- CI #355 通過原生、Session、C++ ASan／UBSan、iPhoneOS arm64 編譯、嚴格簽章、瀏覽器和四輪模擬器測試。實機待驗首步扣時、隊長方案切換、放手及不可消回復。[CI #355](https://github.com/hugotang/padcheaper/actions/runs/52895642770) · [驗證收據](research/verification-0.5.113.json)

## 0.5.112-rust（2026-12-30 實驗版交付）

- Rust v4 新增逐色首消 L、十字、橫排及九宮格，所有相位核對成功才採用。單人 Auto 會在等候必要技能前檢查不可消與耐久條件是否衝突。轉轉盤攻擊補搜可略過明確落敗的原目標重評，`stageTiming.attackDirections` 保留每輪候選數、略過數、耗時與改善結果。[版本說明](docs/release-0.5.112.md)
- Windows 和 macOS 各通過 53 組輸入、292 個相位。Windows 另抽測 15,000 盤，重播四份舊版實機紀錄的 13 盤、372 步。歷史盤面兩版均達標 115／135 次。G19 保留相同的 27 步，C++ 求路中位數由 580.526 降至 470.655 ms。[開發紀錄](docs/development.md)
- CI #354 通過原生、Session、C++ ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章、瀏覽器和四輪模擬器測試。實機的耐久停止原因、首消形狀、補搜耗時及放手品質待驗。[CI #354](https://github.com/hugotang/padcheaper/actions/runs/52753518016) · [驗證收據](research/verification-0.5.112.json)

## 0.5.111-rust（2026-12-30 實驗版交付）

- Rust v3 新增逐相位首消與總 Combo、連消、四消、各色最大消除組及首消心珠統計。所有相位都與 C++ 相符後，轉轉盤診斷才採用 Rust 結果。`stageTiming` 彙總同代攻擊補搜的輪數、候選數與改善次數。[版本說明](docs/release-0.5.111.md)
- Windows 和 macOS 各通過 37 組輸入、259 個相位。Windows 另抽測 15,000 盤、187,295 個相位，並用前兩版的 10 盤實機紀錄核對 720 項欄位，全部相符。27 組歷史盤面與前版同為 115／135 次達標。[開發紀錄](docs/development.md)
- CI #353 通過原生、Session、C++ ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章、瀏覽器和四輪模擬器測試。新版本的真機相位採用數、耗時及放手結果待驗。[CI #353](https://github.com/hugotang/padcheaper/actions/runs/52722114142) · [驗證收據](research/verification-0.5.111.json)

## 0.5.110-rust（2026-12-30 實驗版交付）

- `colorPhases` 採用通過整盤核對的 Rust 首波與全波消色、首波獨立直行數。有差異或跳過比對時，整盤使用 C++ 診斷。`rustSimulation` 新增代次、比對微秒數、摘要來源和實際採用相位數，並保留在執行與轉轉歷史。[版本說明](docs/release-0.5.110.md)
- Windows 和 macOS 各通過 29 組輸入、216 個相位，含前版真機 7854／1 的 G8～G10。Windows 另抽測 15,000 盤、187,295 個相位，全部相符。27 組歷史求路與前版同為 115／135 次達標。[開發紀錄](docs/development.md)
- 修正 GUI 測試選到不相容的 iOS 系統與機型。CI #352 通過原生、Session、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章、瀏覽器及四輪模擬器測試。真機的相位採用數、耗時和實際放手待驗。[CI #352](https://github.com/hugotang/padcheaper/actions/runs/52579588397) · [驗證收據](research/verification-0.5.110.json)

## 0.5.109-rust（2026-12-29 實驗版交付）

- iOS 實驗分支啟用 Rust 消珠模擬對照。C++ 選路並核對放手條件，`searchTrace.rustSimulation` 記錄與 Rust 相符的相位數或首個差異。Windows 與 macOS 各通過 23 盤、95 個相位，Windows 另以固定種子抽測 15,000 盤、187,295 個相位，全部相符。[版本說明](docs/release-0.5.109.md)
- 普通多色和形狀補搜加入游標距離，總 Combo 補搜估算落定後的剩餘珠量。Windows 以 0.5.108 對照 27 組盤面和預算，兩版各有 23 組連續五輪達標。歷史 4P 8C 盤由 39 步縮至 28 步，總計仍為 7C。四轉轉加荊棘三盤仍為四色加心。[逐盤結果](docs/development.md)
- 通過 macOS 原生與 Session 測試、ASan／UBSan、iPhoneOS arm64 編譯和嚴格簽章、瀏覽器及四輪模擬器介面驗證。待真機核對相位、額外耗時、放手與多人同步。[CI #339](https://github.com/hugotang/padcheaper/actions/runs/52497545275) · [驗證收據](research/verification-0.5.109.json)

## 0.5.108-orbs（2026-12-27 交付）

- 一般單人 Auto 在同一盤的普通重試、單撈及連撈共用 2,000 ms 補搜時間。轉轉攻擊補搜會重用原目標評分，已有安全解且連續兩個方向未改善時可提早結束。診斷新增分段耗時、首次達標、最後改善與本場最慢的轉轉失敗盤。[版本說明](docs/release-0.5.108.md)
- Windows 同盤交替測五輪，G10、G12、G19 的求路中位數分別縮短 23.69%、20.59%、27.75%，兩版的路徑及六相位結果逐次一致。macOS 也通過 G10、G12 雙取心與 G19 的 15 Combo 門檻。
- Windows、macOS 原生測試、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章、瀏覽器及四輪 Simulator UI 通過。真機待驗各階求路耗時、持珠等待、放手、幀間隔和熱狀態。[CI #336](https://github.com/hugotang/padcheaper/actions/runs/51982894434) · [驗證收據](research/verification-0.5.108.json) · [開發紀錄](docs/development.md)

## 0.5.107-orbs（2026-12-26 交付）

- 轉珠頁拖曳及慣性捲動期間暫停定時刷新，捲動結束後更新一次。同一盤面、路徑和求路代次會保留預覽滑桿位置。iPhone XS 自動求路上限調為兩條執行緒，仍可手動選四條。[版本說明](docs/release-0.5.107.md)
- 手動讀盤放手後可繼續辨識換層、讀取失敗和新戰鬥。收合最後一個讀盤介面時會取消下一盤觀察，已開始的手勢仍會確認放手。4P 本場由配對流程統一追蹤下一盤。
- Windows、macOS 原生測試、ASan／UBSan、iPhoneOS arm64 編譯、嚴格簽章、瀏覽器與四輪 Simulator UI 通過。真機待核對閒置負載、滾動、轉轉補搜幀間隔和發熱，以及多人同步。[CI #334](https://github.com/hugotang/padcheaper/actions/runs/51916103118) · [驗證收據](research/verification-0.5.107.json) · [開發紀錄](docs/development.md)

## 0.5.106-orbs（2026-12-25 交付）

- 修正鳴人 × 卡卡西在「隊長盤面」因索引缺卡停在規劃階段的問題。普通單人會從同一回合核對兩邊的技能樹及有效覺醒，分別處理攻擊、減傷、回復與總 Combo。來源改變時會撤銷原路徑。[版本說明](docs/release-0.5.106.md) · [推薦隊與八步開場](templates/naruto-gamewith-596944/README.md)
- 雙獨立直行評分會檢查兩條直行能否共存及供珠量。單顆轉轉配合直行與四連時，補搜會檢查各相位連入的旁枝。7829 B1 原盤六相位均達首消 5 Combo，另以首消 6 Combo 測試手動模板，31 步排出雙光直、木直及心四。
- Windows、macOS、ASan／UBSan、iPhoneOS arm64 建置、嚴格簽章、瀏覽器及四輪 Simulator UI 通過。真機雙隊長讀取、加算、轉轉放手、減傷及回血待驗。[CI #331](https://github.com/hugotang/padcheaper/actions/runs/51768350282) · [驗證收據](research/verification-0.5.106.json) · [開發紀錄](docs/development.md)

## 0.5.104-orbs（2026-12-24 交付）

- 4P 本場 Auto 新增末段短倒數自動等候同場原生結算（schema 17 `resultWait`），避免剩餘時間不足時起手；Special 潛入確認改讀 JP 23.7.0 圖像 1779 高度定位「挑戰」並核對按下確認碼 16390。[版本說明](docs/release-0.5.104.md)
- 轉轉求路保留最近成功、失敗及 16 個代次與逐相位驗算，並支援離線重播器載入；普通補搜加入多相位縱列／四消共用佈局及多轉轉加荊棘起手／下落引導，同時以位元遮罩擴張與預先鄰接表消除求路熱迴圈跨檔案呼叫。
- 放寬 Simulator 冷啟動安裝與探針逾時、`ios/test.sh` 補齊核心模型 `-O2`。完整 macOS 回歸、ASan／UBSan、iPhoneOS arm64 建置與嚴格簽章、瀏覽器和四輪 Simulator UI 通過；真機進場確認、4P 尾盤結算與轉轉實測待驗。[CI #326](https://github.com/hugotang/padcheaper/actions/runs/51501609024) · [驗證收據](research/verification-0.5.104.json) · [開發紀錄](docs/development.md)

## 0.5.103-orbs（2026-12-23 交付）

- 支援日服 PAD 23.7.0（108626）。隊伍編輯器加入本機圖鑑更新與離線頭像，轉珠頁加入漸層路徑、可收合設定與本次啟動的執行緒選單。平行求路依原順序取首解，在補搜時間點可接續同一層。iPhone 17 Pro 自動上限六條。[版本說明](docs/release-0.5.103.md)
- 4P 新增偏色盤五組補搜、首消上限和同等回血時的保心排序。schema 16 記錄技能前後珠量、原隊長條件和放手路徑的執行緒峰值。兩張實錄尾盤於 Windows、macOS 重播均達首消 8C。
- 修正模擬器在卡片展開期間檢查點擊的時序。完整測試、ASan／UBSan、iPhoneOS arm64 建置與嚴格簽章、瀏覽器和四輪 Simulator UI 通過。真機效能、技能回報與多人同步待驗。[CI #311](https://github.com/hugotang/padcheaper/actions/runs/51130729534) · [驗證收據](research/verification-0.5.103.json) · [開發紀錄](docs/development.md)

## 0.5.101-orbs（2026-12-22 交付）

- 4P 長連目標新增供珠色記錄與半程預算預留，主搜尋未達標時依序執行窄 beam 橫排模板與完整 beam 供珠色長連補搜，不改動一般與 8P 評估。低血量四心聯合搜尋不再受 `heartMatches >= 2` 限制並加入 `guideHeartMatch` 備援；`AttackAlternatives` 全形狀分支於已有四心時一律保留首消四心並調整長連首方向時間與延續比例。[版本說明](docs/release-0.5.101.md)
- 新增 0.5.100 真機 run 2（`8030/4`）第 6／12／13 盤完整重播回歸。完整測試、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章、瀏覽器及四輪模擬器 UI 通過，真機待驗。[CI #300](https://github.com/hugotang/padcheaper/actions/runs/50959079148) · [驗證收據](research/verification-0.5.101.json) · [開發紀錄](docs/development.md)

## 0.5.100-orbs（2026-12-20 交付）

- 4P 選員於第二批選滿 3 人時改以 2.5 邊際增益（或必要隊長 provider／四色覆蓋）提前收尾，不再無條件換批棄掉第二批高價值隊員。4P 首消 Combo 優先模式放寬 `comboRefinement` 至一般隊長並保留首消四心上限，一般形狀替代方向帶入首消 Combo 下限過濾無效搜尋。[版本說明](docs/release-0.5.100.md)
- 4P 結算前補歸檔致勝末盤、將 `boardHistory` 上限由 8 盤擴充至 16 盤，並於文字診斷中精簡與頂層完全重複的 `lastRun`。完整測試、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章、瀏覽器及四輪模擬器 UI 通過，真機待驗。[CI #297](https://github.com/hugotang/padcheaper/actions/runs/50616783422) · [驗證收據](research/verification-0.5.100.json) · [開發紀錄](docs/development.md)

## 0.5.99-orbs（2026-12-20 交付）

- 4P 本場 Auto 比較固定隊長、四名隊員和第六格的主動技，加入外周等固定圖案轉色。選員計入隊長能用的技能，並保留第二個轉色來源的價值；短倒數時縮短搜尋並為起手、移動和放珠留時間。schema 15 記錄技能來源、預估 HP 增量及回復技選擇依據。[版本說明](docs/release-0.5.99.md)
- 修正求解器邊界缺陷（無接觸備援誤中止、單次取色鎖珠一致性、轉轉形狀補搜分數一致性、無天降衍生 `cascadeShapes` 與 `firstWaveComboUpper`、膠帶隔絕模板過濾與多次取色補搜一致化），並整理 `SearchPass` 與衍生上下文建構。完整測試、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章、瀏覽器及四輪模擬器 UI 通過，真機待驗。[CI #295](https://github.com/hugotang/padcheaper/actions/runs/50602699434) · [驗證收據](research/verification-0.5.99.json) · [開發紀錄](docs/development.md)

## 0.5.98-orbs（2026-12-15 交付）

- 調整 4P 恰好五消的選員評分，改善四心與備用回復技的取捨。schema 14 保留開技前的敵方狀態，分開列出隊長珠量條件和轉色效益。[版本說明](docs/release-0.5.98.md)
- 提早回溯低血量時兼顧首消 Combo 和多組心珠的路徑。ダイン第 11 盤回復評分從 CI #291 的 72 升至 80，通過原盤門檻。完整測試、iPhoneOS 編譯與簽章、四輪模擬器 UI 通過。[CI #292](https://github.com/hugotang/padcheaper/actions/runs/49478774612) · [驗證收據](research/verification-0.5.98.json)

## 0.5.97-orbs（2026-12-15 交付）

- 4P 本場 Auto 等待敵方行動結束後重讀盤面及 HP，再評估當盤可用技能。修正任意色八連的選人評分、回復技選擇與首消長連搜尋。schema 13 獨立保存全場技能歷程。[版本說明](docs/release-0.5.97.md)
- CI #289 漏消三心的兩條路徑已修正。CI #290 第一次通過完整編譯、簽章及四輪 Simulator UI，妖精王第 13 盤重播均有火八連橫排與三心。真機開技順序、HP 及同步待驗。[CI #290](https://github.com/hugotang/padcheaper/actions/runs/49464738142) · [驗證收據](research/verification-0.5.97.json)

## 0.5.96-orbs（2026-12-13 交付）

- 求路計畫分開保留盤內總 Combo 與首消 Combo 下限；普通單一 Combo 目標未達成時，僅在原期限／步數／beam 內增加受限的多樣性回搜。庫存上限分開計算兩種 Combo，路徑回放與停止診斷補齊首消資料。[版本說明](docs/release-0.5.96.md)
- CI #288 attempt 2 通過完整 native／Session／solver、ASan／UBSan、iPhoneOS arm64／簽章、瀏覽器及四輪 Simulator UI。Coral B4／B5 獨立 oracle 各驗證 24 路徑／144 相位；UI 無版面變更，真機品質與時序仍待驗。[CI](https://github.com/hugotang/padcheaper/actions/runs/49104019809) · [驗證收據](research/verification-0.5.96.json)

## 0.5.95-orbs（2026-12-10 交付）

- 修正妖精王缺八連的補技判定、回血成員選擇、首消四心求路與復活時計診斷。普通與轉轉求路共用保留必要形狀後的 Combo 上限，單人耐久要求首消回血。[版本說明](docs/release-0.5.95.md)
- Windows 可攜 solver、九組資料／模型與 4P policy 通過。macOS 完整 native／Session／solver、ASan／UBSan、iPhoneOS arm64 嚴格簽章、瀏覽器與四輪模擬器 UI 通過。[CI #285](https://github.com/hugotang/padcheaper/actions/runs/48357483758) · [驗證收據](research/verification-0.5.95.json)

## 0.5.94-orbs（2026-12-09 交付）

- 4P 低 HP 恰好三心優先首消；四心以上而無有效四心回復覺醒時，比較首消心群與 Combo 的相對回復量。必要隊長條件不放寬，搜尋沿用同一時限並保留合格路線。新增ダイン固定技能與三個實錄盤回歸及每盤回復診斷。
- [CI #282](https://github.com/hugotang/padcheaper/actions/runs/48252723491) 第 1 次通過完整 native／Session／solver、ASan／UBSan、iPhoneOS／簽章、瀏覽器與四輪 UI。Windows 原盤／完整可攜／資料模型與 policy 通過；三張原盤必要條件及回血因子獨立回放確認。手機效果待驗。[版本說明](docs/release-0.5.94.md) · [驗證收據](research/verification-0.5.94.json)

## 0.5.93-orbs（2026-12-08 交付）

- 4P 八顆以上條件依有效覺醒優先搜尋橫排／3×3／12 連，保留必要 Combo 與低血量四心，再比較隊員輸出；補上一般形狀診斷及原生復活扣時歸零的停止原因。schema11。
- [CI #276](https://github.com/hugotang/padcheaper/actions/runs/48027238625) 第 1 次以 `a27f6b2d9c7b91ba24b807f94541d5df4f19c9f5` 通過完整 native／Session／真實交接／solver、ASan／UBSan、iPhoneOS／簽章、瀏覽器及四輪 UI；Windows 九組資料模型、可攜 solver、4P policy 與原始長連珠盤回放完成。手機形狀與復活耗時停止待驗。[版本說明](docs/release-0.5.93.md) · [驗證收據](research/verification-0.5.93.json)

## 0.5.92-orbs（2026-12-08 交付）

- 調整 4P 選員備援色權重與必要條件後的首消 Combo；加入低血量固定／比例回血技與有效四心偏好。schema10 保留用途與實際 HP 回報，每盤共用一次技能機會。
- [CI #274](https://github.com/hugotang/padcheaper/actions/runs/47998088049) 第 1 次以 `6b50f739e5347d61c9c9e83657382292b5f63599` 通過完整 native／Session／真實交接／solver、ASan／UBSan、iPhoneOS／簽章、瀏覽器及四輪 UI；Windows 九組資料模型、可攜 solver 與 4P policy 通過。手機回血及四心取捨待驗。[版本說明](docs/release-0.5.92.md) · [驗證收據](research/verification-0.5.92.json)

## 0.5.91-orbs（2026-12-08 交付）

- 修正 4P 初始技能選擇 `0`、上一盤歸檔後的復活空檔，以及同盤 Combo 求路失敗後的一次普通轉色補救；schema9 保存具體原生呼叫／拒絕原因與完成數。
- [CI #272](https://github.com/hugotang/padcheaper/actions/runs/47985709225) 第 1 次以 `48c0caa754f31e63e996332910d0258243f5d92f` 通過完整 native／Session／真實交接／solver、ASan／UBSan、iPhoneOS／簽章、瀏覽器及四輪 UI；Windows 九組資料模型、可攜 solver 與 4P policy 通過。手機初次開技與兩盤間復活待驗。[版本說明](docs/release-0.5.91.md) · [驗證收據](research/verification-0.5.91.json)

## 0.5.90-orbs（2026-12-08 交付）

- 支援 4P Combo 門檻及轉色＋加 Combo 複合技、求路失敗後的一次補救；核對原生復活後同場重新讀盤，新增 schema8 技能與復活診斷。
- [CI #269](https://github.com/hugotang/padcheaper/actions/runs/47814928184) 第 1 次以 `e9629f30a5e128d32fb284ce87883c7812d201aa` 通過完整非 UI／4P native／Session／solver、ASan／UBSan、iPhoneOS／簽章、瀏覽器及四輪 UI；Windows 可攜、九組模型及選員／補救 policy 通過。手機技能及復活效果待驗。[版本說明](docs/release-0.5.90.md) · [驗證收據](research/verification-0.5.90.json)

## 0.5.89-orbs（2026-12-07 交付）

- 4P 首次觸控前等待原生動畫，恢復後重新讀盤求路；改進固定隊長主攻色、有效覺醒、技能可用性與 HOLD 綜合評分，加入 schema7 盤面進度及停止記錄。
- [CI #267](https://github.com/hugotang/padcheaper/actions/runs/47790729643) 第 1 次以 `6b6cc2eaedbe7e91f0453606cbf7d3ff68775e70` 通過完整非 UI／4P native／Session／solver、ASan／UBSan、iPhoneOS／簽章、瀏覽器及四輪完整 UI；Windows 可攜、九組模型與記錄選員案例通過。真機首盤出手與完整一場仍待驗。[版本說明](docs/release-0.5.89.md) · [驗證收據](research/verification-0.5.89.json)

## 0.5.88-orbs（2026-12-07 交付）

- 加入 4P 原生選員 OK／確認，改善多色／Combo 選員及入場交接；新增獨立預設開啟的「缺色先用合適轉色技」與「條件不足時改求攻擊／高 Combo」。一場 Auto 每盤最多一次就緒隊員本體轉色，精確回報後重讀盤面；手動單次不開技。
- [CI #265](https://github.com/hugotang/padcheaper/actions/runs/47770168903) 第 1 次以 `2185f47123692dbce6fd7703c5772bc7b140c60a` 通過完整非 UI／4P native／Session／solver、ASan／UBSan、iPhoneOS／簽章、瀏覽器及四輪完整 UI；Windows 可攜與九組模型回歸通過。原火闇盤獨立回放首消 9 Combo，真機技能回報及完整一場仍待驗。[版本說明](docs/release-0.5.88.md) · [驗證收據](research/verification-0.5.88.json)

## 0.5.87-orbs（2026-12-07 交付）

- 修正固定隊長與額外技能來源混淆造成首次選員誤停、大廳 category 誤拒，並保留停止記錄與詳細原生讀取階段。
- [CI #263](https://github.com/hugotang/padcheaper/actions/runs/47750537626) 第 1 次以 `b46532b78736b13b40bded5a62154bc35f3e11cf` 通過完整非 UI／4P native／Session／solver、ASan／UBSan、iPhoneOS／簽章；Windows 可攜與九組模型回歸通過。UI 刻意省略，真機首次選員與完整一場待驗。[版本說明](docs/release-0.5.87.md) · [驗證收據](research/verification-0.5.87.json)

## 0.5.86-orbs（2026-12-06 交付）

- 4P 比較三批候選並保留 HOLD，依固定隊長、技能及覺醒選人；host 全員就緒後按原生開始一次。修正首盤逾時起點、換批動畫判斷與首消 Combo 顯示範圍。
- [CI #262](https://github.com/hugotang/padcheaper/actions/runs/47630798082) 第 1 次以 `abcb04cc457fcad1dd4aa6c20f6c0871ff43a01a` 通過完整非 UI／4P native／Session／solver、ASan／UBSan、iPhoneOS／簽章；Windows 可攜與模型回歸通過。UI 套件刻意省略，真機完整一場待驗。[版本說明](docs/release-0.5.86.md) · [驗證收據](research/verification-0.5.86.json)

## 0.5.85-orbs（2026-12-06 交付）

- 支援實際有效達人多色與原生操作限時、一般盤內既有珠堆疊，保留智慧單次必要目標，修正 4P 262 選人頁。巴マミ × なぎさ編隊不變。
- [CI #261](https://github.com/hugotang/padcheaper/actions/runs/47617511815) 來源 `6f6117a6a286ecb0a73742ee77abaf26afbcb4fb` 通過完整非 UI／solver／sanitizer／iPhoneOS／簽章、瀏覽器與四輪 UI。原三方塊盤結果另列；真機發動、傷害及完整一場待驗。[版本說明](docs/release-0.5.85.md) · [驗證收據](research/verification-0.5.85.json)

## 0.5.84-orbs（2026-12-06 交付）

- 新增預設關閉的盤內掉落形狀策略設定，並修正 4P loading／隨機隊長動畫誤停。完整非 UI／solver／sanitizer／iPhoneOS arm64／簽章、瀏覽器及四輪 GUI 通過。[CI #258](https://github.com/hugotang/padcheaper/actions/runs/47536206738)，來源 `78c4b1d60f4bf5687575e4cb38bccd548ab1a4ed`。
- 原記錄三方塊盤結果另列，未把回歸通過當成必解；手機上的疊珠與 4P 完整一場仍待驗。[版本說明](docs/release-0.5.84.md) · [驗證收據](research/verification-0.5.84.json)

## 0.5.83-orbs（2026-12-05 交付）

- 修正「4P 配對打一場」誤按 Room Match：Auto Match 按鈕改為 `9627`，核對原生 menu `267` 與 variant `23`，拒絕 Room Match 路由。新增前後頁面及嘗試按鈕診斷；原生／Session 回歸已執行通過。[更正紀錄](research/four-player-auto-route-20261205.json)
- [CI #256](https://github.com/hugotang/padcheaper/actions/runs/47518632241) 第 1 次執行以 `ff2051412a7423b974e378a2abb4875669ae6c26` 通過完整非 UI／solver／sanitizer／iPhoneOS arm64 與簽章；無介面變更，UI 刻意省略。真機完整一場仍待驗。[版本說明](docs/release-0.5.83.md) · [驗證收據](research/verification-0.5.83.json)

## 0.5.82-orbs（2026-12-05 交付）

- 新增「4P 配對打一場」：原生自動配對及四名隊員選擇、倒數後逐盤智慧轉珠、結果即停止。每次明確啟動，保持本機來源與放手／新盤回報；不重配或重抽。詳見 [4P 流程](docs/four-player-auto.md)。
- 保留完整路線後，依隊員有效覺醒與盤面供珠在原預算內補搜最多四個攻擊方向；保留原目標、回血及危險珠條件。加入原生橫排等價覺醒及已確認 4P 固定隊長任意色遮罩；不保證最高傷害／分數。
- [CI #255](https://github.com/hugotang/padcheaper/actions/runs/47512614142) 以 `3811488bc622626db47936e9a3a043adb64e42b4` 通過完整非 UI／原生／Session／solver、ASan／UBSan、iPhoneOS arm64／簽章、兩組瀏覽器及四輪 GUI。新增 4P 入口／執行中畫面已檢查；12 條同預算形狀路線獨立回放通過。真機待驗。[版本說明](docs/release-0.5.82.md) · [驗證收據](research/verification-0.5.82.json)

## 0.5.81-orbs（2026-12-05 交付）

- 新增預設關閉、隨策略儲存的「必要技能冷卻時嘗試耐久」。普通單人 Auto 對支援的解吸收／無效／覺醒無效／不可消本體技，在原生冷卻不足時依有效隊長盾與回血求路，每回合重查技能。雨龍光心三連及獨立 Combo 盾不受覺醒無效影響；Magnard 覺醒觸發盾則須有效提供者。未知或無法達成的必要條件仍停止，不保證通用存活。[等待條件](docs/team-turn-planning.md)
- 六色四消引導改排輕量索引並重用暫存；維持排序、多樣性、48 輪與原時限，保留 CI #250 的歷史 B5 超時證據。
- 逐隊員比較首消輸出，加入目前 ATK、主副第三屬性、有效覺醒與支援的隊長 Combo／多色遞增。必要條件、危險珠及有用回血仍優先，不宣稱最終傷害。[模型範圍](docs/member-attack-planning.md)
- 手動智慧單次涵蓋本機 3 人、ThreeSolo 續玩及 4 人；4 人採單邊隊長與五位攻擊隊員，保留多人窗口、來源與持珠重驗，不加入技能或 Auto。
- 純 Combo 目標在原步數／時限內進行有限回溯；記錄盤面為 7 Combo、39 步、89ms，仍未達 8 Combo，保留停止。完整非 UI、ASan／UBSan、iPhoneOS arm64／簽章、瀏覽器與四輪 GUI 通過。[CI #252](https://github.com/hugotang/padcheaper/actions/runs/47492266313)。[版本說明](docs/release-0.5.81.md) · [驗證收據](research/verification-0.5.81.json)

## 0.5.80-orbs（2026-12-04 交付）

- 一般單人新增可選的智慧轉一次，依當回合隊長、有效攻擊覺醒、HP 與首消回血規劃；保留嚴格設定與跟隨模板。一次即停，不開技、不新增敵方對策或解除要求。[規劃範圍](docs/team-turn-planning.md)
- 浮動列縮為四鍵、252pt；閒置點主球收合，執行中齒輪位置改為收合、主球維持停止。編隊沿用黏著頂欄、四格摘要與抽屜，頭像採內嵌遊戲屬性框，圖外顯示編號及圖鑑星數；試算使用變身／武裝改屬結果。
- 隊伍頁加入可立即關閉的原生載入提示、背景解碼與延後試算索引，處理失敗重試及舊文件回呼。修正 Lv.99 預設的普通超覺醒限制。XS／iOS 16.6 的黑屏等待與操作時間仍待實機量測。
- 普通搜尋改善候選保留與配置，新增離線盤面／候選／轉轉相位回放。[回放工具](docs/solver-search-replay.md)
- 同一提交 `ab46224d3663f09c15ebbec632bf9f2b4f9fa249` 通過完整非 UI 原生／Session／求解器、ASan／UBSan、iPhoneOS arm64／簽章、兩組瀏覽器及 scene／legacy 首開與重啟四輪 GUI。[CI #249](https://github.com/hugotang/padcheaper/actions/runs/47301286281) · [版本說明](docs/release-0.5.80.md) · [驗證收據](research/verification-0.5.80.json)

## 0.5.79-orbs（2026-12-02 交付）

- 一般單人 Auto 攻守衝突時，按同回合可核對的敵傷上限與放手 HP 下限決定是否無盾進攻。持平或敵傷未知時改求最低隊長盾。適用範圍為無天降終層的普通攻擊、倍率攻擊和連擊。[敵傷預判](docs/enemy-countermeasures.md)

- 一般單人 Auto 按當回合雙隊長、有效覺醒與用技次數，合併已確認的進攻、減傷及總 Combo 條件。涵蓋 Himmel、萬聖 CIEL、猫猫助人等模板。[各模板條件](docs/team-turn-planning.md)
- 解除回合達成必要消法後，比較危險珠、有效回血及攻擊覺醒。同一時限內可補搜獨立四消。武裝無效 B5 原盤與禁消解除後的盤內連鎖均有回歸案例。[版本說明](docs/release-0.5.79.md)
- 完整非 UI 回歸、ASan／UBSan、iPhoneOS arm64 編譯與簽章通過。九份模板的攻守條件、敵傷與首消回血邊界皆已驗證。瀏覽器與模擬器 UI 略過，實際承傷待手機驗證。[CI #239](https://github.com/hugotang/padcheaper/actions/runs/46834657463) · [驗證收據](research/verification-0.5.79.json)

## 0.5.78-orbs（2026-12-02 交付）

- 所有一般單人 Auto 模板共用當前隊長、有效覺醒、HP 與潛覺；不可消可用首組足量四連解除後核對盤內連鎖，明確充能不足的必要本體技可採同回合潛覺替代，保留嚴格來源與放手後確認。
- 受傷時追加相容回血目標，來源完整時計算首批回血估值；有效 TPA／縱列作輸出偏好，不宣稱完整傷害或下一擊生存模型。
- 修正低血回合的心珠要求合併。臨時回血目標只加入當回合，面板仍顯示儲存的配方。只有組數和長度都已涵蓋時，才合併普通心連與心四。
- Coral B15 在 Windows 與 macOS 皆用 44 步完成六色四消，2000 ms 預算內的結果通過六相位獨立回放。完整非 UI 回歸、ASan／UBSan、iPhoneOS 建置與簽章通過。瀏覽器與模擬器 UI 略過，手機待驗。[CI #232](https://github.com/hugotang/padcheaper/actions/runs/46664089063) · [版本說明](docs/release-0.5.78.md)

## 0.5.77-orbs（2026-12-01，完整 CI 通過並交付）

- 所有啟用武裝回復 L 的單人模板共用雙隊長條件與有效 L 色規劃；受傷追加有效心四或一般心連消，解除後恢復原目標。
- 非 fresh 正常回合扣減與 L 回復分開記錄；固定攻略保留階段規則，未知條件保留原目標。
- [CI #228](https://github.com/hugotang/padcheaper/actions/runs/46616843121) 完整非 UI／sanitizer、iPhoneOS／簽章、瀏覽器及四輪 GUI 通過並交付；附件滿血／受傷原盤求解與獨立重播通過，手機待驗。詳見 [版本說明](docs/release-0.5.77.md)。

## 0.5.76-orbs（2026-12-01，選定範圍 CI 通過並交付）

- Special 子關卡清單可指定未通關推進的起點，依原生順序只完成本地下城的後續關卡。
- 新增固定單關周回，可選已 Clear 子關卡與有限次數；每場重新核對入場、套隊、成功結果及體力，完成指定次數停止。
- [CI #226](https://github.com/hugotang/padcheaper/actions/runs/46593862986) 完整非 UI 回歸、sanitizer、iPhoneOS 建置／簽章及 Stage 專項 UI 通過並交付；瀏覽器／完整 GUI 矩陣略過，手機待驗。詳見 [版本說明](docs/release-0.5.76.md)。

## 0.5.73-orbs（2026-11-29，選定範圍 CI 通過並交付）

- 停止後手動過層，可明確Auto／接續本場推進，保留開場、輪替、出售及推進範圍。
- 改善雙轉轉單一光L的穩定布局修復，保留原搜尋限額；零缺珠重試保留未完成布局方案。
- 特殊等級首次入場以原生type11／Lv.1／零EXP核對有效等級，保留其他嚴格欄位、整隊預檢及回復。
- [CI 219](https://github.com/hugotang/padcheaper/actions/runs/46266922646)完整非UI、sanitizer、iPhoneOS與Stage專項UI通過並交付；瀏覽器／完整GUI略過，手機待驗。見 [版本說明](docs/release-0.5.73.md)。

## 0.5.72-orbs（2026-11-29，非 UI CI 通過並交付）

- 內建Stage光L r3在完整目標只需至多1個實際Combo、無轉轉／荊棘時找到安全解即結束搜尋；必要不可消解除限定光／心。
- 報酬數字及首次稀有蛋演出加入原生長按；另行確認、展示關閉、Next及Clear流程保留，Stop／還原故障清除殘留私有觸控。
- [CI 217](https://github.com/hugotang/padcheaper/actions/runs/46256035550)完整非UI／sanitizer／iPhoneOS編譯與簽章通過並交付；瀏覽器與GUI略過。Stage5-2-5解吸收CD空檔仍是已知限制。見 [版本說明](docs/release-0.5.72.md)。

## 0.5.71-orbs（2026-11-29，完整 CI 通過並交付）

- 浮動推進入口、固定開始／停止、即時範圍與缺少條件、設定返回；舊頁共用同一面板。
- 本場出售保留進化素材及可堆疊怪物；內建Stage r2隊伍補六個技能延遲耐性。
- 固定傷害一技未清層時，在原生使用記錄與演出完成後接下一格已就緒技能；每格限一次，無剩餘技能或狀態不符停止。
- [CI 216](https://github.com/hugotang/padcheaper/actions/runs/46241968731) 完整非UI、sanitizer、iPhoneOS、瀏覽器及四輪GUI通過並交付；手機未驗。見 [版本說明](docs/release-0.5.71.md)。

## 0.5.70-orbs（2026-11-29，非 UI CI 通過並交付）

- 未通關推進支援原生升級 Skip、首次獲得怪物演出及展示關閉，沿用現有開始開關。
- 核對本場掉落及原生確認，每個動作只送一次；保留停止、逾時、本場出售成功與新 Clear 條件。
- [CI 211](https://github.com/hugotang/padcheaper/actions/runs/46226511015) 完整非 UI、sanitizer、iPhoneOS編譯／簽章通過並交付；沒有版面變更，瀏覽器與 GUI 略過。手機待驗。見 [版本說明](docs/release-0.5.70.md)。

## 0.5.69-orbs（2026-11-29，完整 CI 通過並交付）

- 新增「按 Stage 自動選隊」及「推進時出售本場掉落」，預設關閉、獨立保存。
- 至4-2-4使用固定傷害隊，4-2-5至5-10使用光 L 隊；其他 Stage 需指定地城的完整 plan，暫用隊伍與策略依每次入場核對。
- 本場原生可出售掉落一次提交，精確核對成功後才 Next；鎖定／禁止項目保留，停止與失敗不重送。
- [CI 210](https://github.com/hugotang/padcheaper/actions/runs/46219758073) 完整非 UI、sanitizer、iPhoneOS、瀏覽器及四輪 GUI 通過並交付；手機待驗。見 [版本說明](docs/release-0.5.69.md)。

## 0.5.68-orbs（2026-11-29，非 UI CI 通過並交付）

- 補上戰鬥內通關 TIPS 的原生 OK，避免推進一直等待尚未發生的離場；只處理本次單人入場的確切 TIPS 視窗。
- 等待動畫與輸入清理，每場只按一次；視窗／身分改變或手動停止撤銷。仍須結算及新 Clear 才能進下一關，診斷新增戰鬥階段及 TIPS 狀態。
- [CI 208](https://github.com/hugotang/padcheaper/actions/runs/46171767471) 完整非 UI 回歸、sanitizer、iPhoneOS 編譯／簽章通過並交付；沒有 UI 變更，網頁與 GUI 略過。手機 TIPS 至下一關流程待驗。詳見 [版本說明](docs/release-0.5.68.md)。

## 0.5.67-orbs（2026-11-29，非 UI CI 通過並交付）

- 潛入確認改用原生繪製的挑戰區域，移除不存在的普通按鈕物件假設；動畫等待保留原期限。
- 按下／放開重新核對原生版面、接收狀態及原有入場條件；補上具體拒絕原因和體力診斷。
- [CI 206](https://github.com/hugotang/padcheaper/actions/runs/46165823115) 完整非 UI 回歸、sanitizer、iPhoneOS 編譯／簽章通過並交付；沒有 UI 變更，網頁與 GUI 略過。手機入場及後續流程待驗。詳見 [版本說明](docs/release-0.5.67.md)。

## 0.5.66-orbs（2026-11-29，選定範圍 CI 通過並交付）

- 補齊 Stage category 12 與 technical kind 5，保留開始失敗的實際畫面診斷。
- 從總清單推進目前篩選內的未 Clear 地下城；從子關卡開始仍限定同一地下城。
- 可使用已儲存／選用的隊伍，每次確認本場套隊成功後才啟動既有 Auto／變身開場。
- [CI 205](https://github.com/hugotang/padcheaper/actions/runs/46160535795) 原生／Session、sanitizer、iPhoneOS 與 Stage 專項 UI 通過並交付；編隊網頁及完整四輪 GUI 略過，手機待驗。詳見 [版本說明](docs/release-0.5.66.md)。

## 0.5.65-orbs（2026-11-28，CI 通過並交付）

- 新增單人未通關推進：原生普通／技術樓層清單、目前隊伍及自用助人、適用策略 Auto、結算與新 Clear 確認後推進。
- B5 四次取色加入有界搜尋引導及共用評分快取，保留原搜尋與原生時鐘門檻。
- 新 B5 原盤求路、共享 800ms 三次預覽、Stage 原生／Session 及 CI 204 完整建置／四份 GUI 通過並交付；手機流程尚未驗證，詳見 [版本說明](docs/release-0.5.65.md)。

## 0.5.64-orbs（2026-11-28，CI 通過並交付）

- 雨龍密集光盤依分隔珠下限擴充取色；B4 5×4 保留純分隔色與布局多樣性，原搜尋限額不變。
- 猫猫主推薦 r2 使用總 Combo 15，按新鮮原生加減算換算首消目標，支援普通策略／完整 plan／config 與手動預覽／一次。
- 四次取色共用安全進格時間上界；新增必要技能停止／確認施放及換隊回復前差異診斷。
- Windows 原盤與可攜回歸通過；新 B5 原盤兩入口未解，B9 安全蓄技尚未實作。CI 202 完整建置、四份 GUI 及交付通過；真機待驗，詳見 [版本說明](docs/release-0.5.64.md)。

## 0.5.63-orbs（2026-11-28，CI 通過並交付）

- 補入覺醒 133／134／135 的原生雙色 Combo 證明，避免符合條件時漏算兩邊隊長加算；新增預設關閉的「無視 Combo 吸收」，只適用一般單人 Auto。
- GameWith 猫猫兩隊提供九步／十一步完整開場、編隊分享與後續雙階段循環；新增獨立整直列目標及盤面尺寸／左列外保心條件，完整 plan 需要 0.5.63 引擎。
- 日服圖鑑更新為 14,411 筆、最高 #14464，新增 28 筆；原有 89 筆簡略角色補齊能力曲線、技能與隊長參數。
- CI 200 完整回歸、iPhoneOS 編譯／簽章與四份 iPhone GUI 通過並交付；真機效果與通關仍待驗。詳見 [版本說明](docs/release-0.5.63.md)。

## 0.5.62-orbs（2026-11-20 CI 通過，2026-11-25 交付）

- マグナード新增完整七步自動開場 plan，先逐步確認六次變身及中間本體技，再讀盤搜尋；沿用原十條循環及火／水／心四消目標。
- 第 6 步核對角色、本體技能來源與兩次新鮮原生讀取，再綁定技能 ID；停止後須保留已確認進度，不以變身形態推測未記錄的技能，不重播結果不明的開場。
- 匯入失敗分別指出 schema、遊戲 target、編隊、盤面／循環或第幾步開場。0.5.61 無法匯入新 plan，需更新引擎後在策略頁匯入並選用。
- CI 196 完整原生／Session、sanitizer、iPhoneOS／簽章、瀏覽器及四份 iPhone GUI 通過並交付；真機開場、技能效果、冷卻與通關待驗。詳見 [版本說明](docs/release-0.5.62.md)。

## 0.5.61-orbs（2026-11-20，CI 通過並交付）

- 全部已公開日服新卡補至 #14442，新增 154 筆、總數 14,383；同步名稱、覺醒、技能等級、武裝資格及變身資料。
- マグナード隊伍新增可匯入編隊與分享連結，並附手動七步開場後策略；完整自動開場仍缺原生技能 ID。
- 新卡可讀技能／隊長原文與 CD，缺數值參數時明確顯示試算未完整。完整 CI、iPhoneOS／簽章、四份 iPhone GUI 與桌面回歸通過；真機待驗，詳見 [版本說明](docs/release-0.5.61.md)。
- 回歸揭露舊 B5 斜轉盤引導被 2/3 時限截斷，改使用原整體搜尋截止時間；總預算、步數與放手條件不變；修正後 Windows 與 macOS 的歷史 B4／B5 各 24/24 通過。
- 編隊搜尋輸入期間同步鍵盤動畫後的可視範圍，避免返回隊伍按鈕短暫被捲出畫面；CI194 的該項失敗保留，修正後四份 iPhone GUI 通過。

## 0.5.60-orbs（2026-11-20，CI 通過並交付）

- B4 普通六色四消加入連續拖曳搬運距離及端點分散，原四盤由 6/24 提升到 Windows 24/24；B5 24/24 保持通過。原 48 步與時間預算不變，完整色相驗證不放寬。
- 珊瑚舊計畫缺少 B4／B5 出手條件時，在第一個動作前停止並指出缺少內容；策略頁顯示當前 ID。舊檔可匯出、同場 consumed 防重播保留。
- B4／B5 普通原盤與獨立首消核對均為建置門檻。完整 CI 與四份 iPhone GUI 通過，兩平台 B4／B5 各 24/24；真機傷害及通關未驗；見 [版本說明](docs/release-0.5.60.md)。

## 0.5.59-orbs（2026-11-20，編譯驗證候選；B4 未完整通過，未交付）

- r7 保留 B5 存技盤與原技能／盤數上限，最後一盤強制六色各四消及新鮮吸收／無效覆蓋。
- 新增逐色快取與布局分散的六色四消引導，交換只更新受影響兩色；完整路線區段改寫作為有界後備。仍用原始時間／48 步與完整色相重播。
- Windows 四份 B5 原盤 24/24 通過，B4 第二張普通搜尋通過、第一張仍未過。[CI 188](https://github.com/hugotang/padcheaper/actions/runs/44671512108) 完整編譯／回歸、sanitizer 與四份 iPhone GUI 已通過，macOS B5 亦 24/24；B4 第一張未過，不能宣稱全程修好；見 [版本說明](docs/release-0.5.59.md)。

## 0.5.58-orbs（2026-11-19，驗證候選；B4 搜尋驗收未過，未交付）

- r6 的 B4 要求首消六色各四顆，完整核對敵人、吸收／無效覆蓋，依新鮮吸收色決定木吸收目標；保留技能與兩盤上限。
- 逐盤紀錄新增個別吸收色、回合數及一基目標索引語義。未知或變更時停止，不把結算後效果過期當成上次出手被吸收的證據。
- 兩張實際原盤在 48 步、800／2000ms 的搜尋驗收未過。[CI 186](https://github.com/hugotang/padcheaper/actions/runs/44551918880) 完整回歸、iPhoneOS／簽章及四份 GUI 已通過；結果與未交付原因見 [版本說明](docs/release-0.5.58.md)。

## 0.5.57-orbs（2026-11-19，CI 184 通過並交付）

- 珊瑚 v90-r5 的 B2 收尾以獨立原生潛覺／二體攻擊來源支援單色一回合不可消回復；第一組須為合資格火／木四顆，其餘五色首消，受阻色在既有珠落下後消除。此分支停用 fishing，技能及盤數不增加。
- 求路、持珠與最終輸入邊界持續核對來源；結算後須觀察不可消清除才前進。回復預測、清除觀察與無法證明的潛覺單獨回復量分開記錄。
- Windows 回歸及 Edge 編輯器通過；B2 原盤在 800／2000ms 各三次均取得 47 步合格路線。[CI 184](https://github.com/hugotang/padcheaper/actions/runs/44531845996) 完整回歸、ASan/UBSan、iPhoneOS／簽章、瀏覽器及四份 GUI 通過並交付，證據見 `verification.json`；真機時序、傷害及全程通關未驗證。詳見 [版本說明](docs/release-0.5.57.md)。

## 0.5.56-orbs（2026-11-19，CI 182 通過並交付）

- 珊瑚 v90-r4 的 B7 先做最多兩盤原攻擊；新鮮原生讀數確認指定敵人死亡、Clammy 存活且 HP≤50% 才補一盤，並核對吸收／無效覆蓋。
- B12 提早到半血直接處理超根性；B13 修正效果確認與 HP 技序，B14 保留 Keisy 至縮盤後並存 Solomon，B15 確認不可消清除後才求路。
- 每盤敵人 HP／目標分別保存於求路前、放手前與原生結算後；舊策略保留，r4 須更新引擎並重新匯入。
- [CI 182](https://github.com/hugotang/padcheaper/actions/runs/44512518697) 完整原生／Session、ASan/UBSan、arm64／簽章、瀏覽器及四份 iPhone GUI 通過，已建立新的版本資料夾與 ZIP；結果見交付 `verification.json`。實機傷害、存活、冷卻銜接及全程通關待驗。詳見 [版本說明](docs/release-0.5.56.md)。

## 0.5.55-orbs（2026-11-18，獨立求解器 CI 176 通過）

- B5 固定攻擊在首消四連數相同時，普通補搜可以保留每組原珠、顏色和形狀，並多消一組普通色。六個相位都須通過原目標與危險珠檢查。
- 裝機原盤三次離線重搜均由 48 步、首消 7 Combo 改為 45 步、首消 8 Combo，保留五組四連。傷害與通關待真機確認。

## 0.5.54-orbs（2026-11-18，CI 174 通過並交付）

- 單人固定攻擊補搜可改走多步路線的最後一次交換。B7 收尾原盤離線重播由三組首消四連提高至四組，六個轉轉相位均達到首消六色及心四。
- 執行歷史另存選中搜尋的時間預算，可分辨初始設定、延長重試及實際耗時。B7 真機傷害與通關待驗。

## 0.5.53-orbs（2026-11-18，CI 172 模擬器開機逾時，CI 173 排隊失敗）

- 單人固定攻擊先沿可執行路線補搜更多首消四顆，再把剩餘搜尋時間分給取色。膠帶上的轉轉排除於取色規劃與重播。
- 固定計畫分別保存求路前、放手前和達到回合上限時的吸收與貫通讀數。本次 B5 原盤的離線搜尋結果及真機待驗項目見[開發紀錄](docs/development.md)。

## 0.5.52-orbs（2026-11-17，編譯測試中）

- 固定停止原因保留；B1 新增有吸收／貫通及當盤技能回覆檢查的第二盤，取消其他新增收尾回合。
- 無 fishing 選項時使用一次完整普通補搜預算；保留原解和原目標重播。
- v90-r3 需配合新引擎匯入；真機通關未驗證，完成證據見交付 verification.json。

每版的完整說明在 `docs/release-*.md`；建置、測試與交付證據（包括失敗的 CI）記錄在 [開發紀錄](docs/development.md)。交付檔位於 `E:/ipa/PADCheaper-<版本>` 與同名 ZIP，已交付的版本不覆寫。所有版本的 `device_verified` 均為 false，除非開發紀錄另有使用者真機回報。

## 最新交付

[0.5.57-orbs](docs/release-0.5.57.md) 已通過 [CI 184](https://github.com/hugotang/padcheaper/actions/runs/44531845996) 完整回歸、ASan/UBSan、arm64 建置／嚴格簽章、瀏覽器及四份 iPhone GUI，2026-11-19 交付新資料夾與 ZIP。包含珊瑚 v90-r5 的 B2 不可消回復、原生來源覆核與結算診斷；`device_verified=false`，實機回復時序、傷害與全程通關仍待驗證。

## 版本索引

| 版本 | 說明首次提交 | 內容 |
|---|---|---|
| [0.5.56-orbs](docs/release-0.5.56.md) | 2026-11-19 | 珊瑚 r4 原生狀態分支、後段技序與逐盤診斷；CI 182 完整通過並交付，真機待驗證 |
| [0.5.51-orbs](docs/release-0.5.51.md) | 2026-11-17 | 珊瑚專用技能／B7 目標、首消缺色引導、攻擊四消與 fishing 品質、上限診斷；已編譯驗證交付，真機待驗證 |
| [0.5.50-orbs](docs/release-0.5.50.md) | 2026-11-17 | 固定隊伍專用版本讀取與 B1 技能診斷；已編譯驗證交付，真機待驗證 |
| [0.5.49-orbs](docs/release-0.5.49.md) | 2026-11-17 | 珊瑚固定隊伍逐層 Auto；已編譯驗證交付，實機待驗證 |
| [0.5.48-orbs](docs/release-0.5.48.md) | 2026-11-15 | 普通單人荊棘取色與消 T 徽章診斷；已驗證交付 |
| [0.5.47-orbs](docs/release-0.5.47.md) | 2026-11-12 | 武裝滿蓄替代與荊棘心三連政策；2026-11-13 已驗證交付 |
| [0.5.46-orbs](docs/release-0.5.46.md) | 2026-11-12 | 武裝失效後 Auto 讀取誤停修正；已驗證交付 |
| [0.5.45-orbs](docs/release-0.5.45.md) | 2026-11-11 | 九宮格補搜、較短路徑、連續取色快取；已驗證交付 |
| [0.5.44-orbs](docs/release-0.5.44.md) | 2026-11-08 | 單人連續取色逾時重試；已驗證交付 |
| [0.5.43-orbs](docs/release-0.5.43.md) | 2026-11-08 | Himmel 模板迦梨輪替改為非必要；已驗證交付 |
| [0.5.42-orbs](docs/release-0.5.42.md) | 2026-11-08 | 求路閃退修正、Skin／BGM 上傳保護、隊伍庫與設定保全、8 人倒數自動開始改為看倒數；已驗證交付 |
| [0.5.41-orbs](docs/release-0.5.41.md) | 2026-11-07 | 轉轉候選保留、荊棘補搜與單人續玩手動取色；已驗證交付，四轉轉五色仍未解 |
| [0.5.40-orbs](docs/release-0.5.40.md) | 2026-11-07 | 五色＋心／轉轉補搜、3 人手動取色與每隊徽章保存；已驗證交付 |
| [0.5.39-orbs](docs/release-0.5.39.md) | 2026-11-07 | 單人連續多色取珠、多轉轉逐次確認、額外取色改善位置、去循環與成功證據；已驗證交付 |
| [0.5.38-orbs](docs/release-0.5.38.md) | 2026-11-07 | 隊伍／策略配裝同步、失敗紀錄保留、六次回復撈珠離線模型；已驗證交付 |
| [0.5.37-orbs](docs/release-0.5.37.md) | 2026-11-06 | 單次撈珠選色／重試與診斷，雙次取色離線模型；原盤九 Combo 尚未解出 |
| [0.5.36-orbs](docs/release-0.5.36.md) | 2026-11-06 | PAD 23.6.1 位址遷移、舊資料相容、五色與形狀補搜及逐次統計 |
| [0.5.35-orbs](docs/release-0.5.35.md) | 2026-11-06 | Assist 無效關卡換隊、共用隊員狀態、Auto 生命週期及診斷／版本資料整理 |
| [0.5.34-orbs](docs/release-0.5.34.md) | 2026-11-05 | UI 分頁與規則摘要、角色／潛覺圖示、Auto 撈珠與 Combo 加算、部位技能修正 |
| [0.5.33-orbs](docs/release-0.5.33.md) | 2026-11-05 | 求路失敗原因與轉轉診斷修正、GUI 僅驗 iPhone |
| [0.5.32-orbs](docs/release-0.5.32.md) | 2026-11-05 | 單人轉轉撈珠 |
| [0.5.31-orbs](docs/release-0.5.31.md) | 2026-11-04 | 停用轉轉鎖定顏色、全盤鎖定時可穿過轉轉格 |
| [0.5.30-orbs](docs/release-0.5.30.md) | 2026-11-04 | 單人求路失敗延長重試、轉轉鎖定顏色備援（有問題，請改用 0.5.31） |
| [0.5.29-orbs](docs/release-0.5.29.md) | 2026-11-04 | 手動變身接續、8 人斷線不停、倒數自動開始、重開 app 可轉珠 |
| [0.5.28-orbs](docs/release-0.5.28.md) | 2026-11-03 | 精確形狀依實際消除群組、開場手動變身後接續 |
| [0.5.27-orbs](docs/release-0.5.27.md) | 2026-11-03 | 8 人依計分選路與 B6 得分等待回合 |
| [0.5.26-orbs](docs/release-0.5.26.md) | 2026-11-03 | 浮動轉珠列、PC 面板卡片與結構整理 |
| [0.5.25-orbs](docs/release-0.5.25.md) | 2026-11-03 | B6 準備失敗退回輸出、求路加速與轉珠頁改版 |
| [0.5.24-orbs](docs/release-0.5.24.md) | 2026-11-02 | B5 兩技、B6 條件式準備與改盤後救援 |
| [0.5.23-orbs](docs/release-0.5.23.md) | 2026-11-02 | 8 人尾層留珠與轉色輸出 |
| [0.5.22-orbs](docs/release-0.5.22.md) | 2026-11-02 | 按樓層開技與 B1 高 Combo |
| [0.5.21-orbs](docs/release-0.5.21.md) | 2026-11-02 | 8 人開技確認與同場接續 |
| [0.5.20-orbs](docs/release-0.5.20.md) | 2026-11-02 | 首次 Auto 就緒與通關停止 |
| [0.5.19-orbs](docs/release-0.5.19.md) | 2026-11-02 | 8 人本場 Auto |
| [0.5.18-orbs](docs/release-0.5.18.md) | 2026-11-01 | 隊伍模型、主動技能與關卡對比 |
| [0.5.17-orbs](docs/release-0.5.17.md) | 2026-11-01 | 全層關卡匯出與敵人 Combo 對策 |
| [0.5.16-orbs](docs/release-0.5.16.md) | 2026-11-01 | 補 L 規劃停止診斷 |
| [0.5.15-orbs](docs/release-0.5.15.md) | 2026-11-01 | 2026-11-01，CI 90 已通過完整自動回歸、iPhoneOS arm64 編譯及嚴格簽章、瀏覽器與四份 GUI；Windows… |
| [0.5.14-orbs](docs/release-0.5.14.md) | 2026-10-31 | 本版修正 4 人結束後進入 3 人時，上一場的多人模式記錄可能使「轉一次」一直停用；並合併固定隊長解析、手動目標入口及 4 人其他玩家退… |
| [0.5.13-orbs](docs/release-0.5.13.md) | 2026-10-31 | 本版修正 4 人「轉一次」後下一盤浮動按鈕誤停用，加入多人本機隊長／助人盤面解析，以及 CIEL × 尤皮莉絲單劍八獨立配置 |
| [0.5.12-orbs](docs/release-0.5.12.md) | 2026-10-31 | 本版收齊 0.5.11 之後的技能窗口重查、斜向轉珠、雨龍／CIEL 模板、3／4／8 人「轉一次」、浮動列收合與目前狀態提示 |
| [0.5.11-orbs](docs/release-0.5.11.md) | 2026-10-30 | 新增隊伍選項「心四連時允許消一般毒」，處理回復足夠的隊伍為避毒而減少 Combo 的問題 |
| [0.5.10-orbs](docs/release-0.5.10.md) | 2026-10-30 | 改善轉轉／刺珠盤在 800 ms 內找不到光 T＋心四連的求路問題 |
| [0.5.9-orbs](docs/release-0.5.9.md) | 2026-10-30 | 修正開場第 5 步的 7×6 擴盤等待與未通關隊伍 BGM 查找 |
| [0.5.8-orbs](docs/release-0.5.8.md) | 2026-10-30 | 修正徽章重啟保存、功能關閉後還原遺失與同進化鏈本體技能選擇；新增未通關隊伍 BGM、策略檔案分享／匯入及荊棘 Combo 偏好 |
| [0.5.7-orbs](docs/release-0.5.7.md) | 2026-10-30 | 改進形狀求路及敵方暫時變身的整包流程 |
| [0.5.6-orbs](docs/release-0.5.6.md) | 2026-10-29 | 新增可匯入／匯出的「隊伍＋開場流程＋技能循環＋盤面目標」config，附石田雨龍 × 白哉四連／心 L 兩種模板 |
| [0.5.5-orbs](docs/release-0.5.5.md) | 2026-10-29 | 適用日服 PAD iOS 23.6.0／106878，arm64 LiveContainer，僅單人 |
| [0.5.4-orbs](docs/release-0.5.4.md) | 2026-10-29 | 適用日服 PAD 23.6.0／106878、arm64、iOS 15 以上，限定單人 |
| [0.5.3-orbs](docs/release-0.5.3.md) | 2026-10-29 | 適用日服 PAD jp.gungho.pad 23.6.0／build 106878、arm64、最低 iOS 15 |
| [0.5.2-orbs](docs/release-0.5.2.md) | 2026-10-29 | 適用於日服 PAD jp.gungho.pad 23.6.0／build 106878，arm64，最低 iOS 15 |
| [0.5.1-orbs](docs/release-0.5.1.md) | 2026-10-29 | 適用於日服 PAD jp.gungho.pad 23.6.0／iOS build 106878，arm64、最低 iOS 15 |

## 原 README 版本摘要

以下段落原本位於 README 開頭，依原順序保留，內容未改動。

`0.5.25-orbs` 修正 [B6 優先準備失敗時直接停止](docs/release-0.5.25.md)：改為退回攻略輸出；求路在路線不變下加速，轉珠頁改為卡片版面並把狀態、預覽與 8 人進度放在最上方。已通過 [CI 118](https://github.com/hugotang/padcheaper/actions/runs/41495269554) 完整回歸、arm64 編譯與四份 GUI，交付 `E:/ipa/PADCheaper-0.5.25-orbs` 及同名 ZIP；真機穩定性待驗證。

`0.5.24-orbs` 加入 [B5 兩技、B6 條件式準備與改盤後救援](docs/release-0.5.24.md)：攻略先火奈→赤龍女，技能生效後重新考慮先前略過的轉色分支；已有解時，在原剩餘時間內尋找更有利的橫排。B6 在保留珠與 CD 條件有利時優先 1C 再雙轉色，已就緒則直接雙開；診斷增加最新卡住盤面。需重匯活動 JSON。已通過 [CI 116](https://github.com/hugotang/padcheaper/actions/runs/41471306455) 完整回歸、arm64 編譯與四份 GUI，交付 `E:/ipa/PADCheaper-0.5.24-orbs` 及同名 ZIP；真機穩定性待驗證。

`0.5.20-orbs` 修正 [首次 Auto 與通關停止](docs/release-0.5.20.md)：展開 PC 後自動讀取就緒狀態，8 人倒數完成可直接按 Auto；單人／8 人在 Dungeon Clear 或結算立即停止。[CI 108](https://github.com/hugotang/padcheaper/actions/runs/41395842797) 已通過完整回歸、arm64 編譯／簽章、瀏覽器及四份 GUI；426 組指紋符合原始 IPA，真機待驗收。

`0.5.19-orbs` 接入 [8 人本場 Auto](docs/release-0.5.19.md)：原生本機技能、首消目標、每盤手勢與換層，結算後停止。附上可獨立匯入的 [大感謝祭 2026 杯設定](templates/eight-player-thanks-2026/README.md)。[CI 107](https://github.com/hugotang/padcheaper/actions/runs/41390546703) 已通過完整回歸、arm64 編譯／簽章、瀏覽器及四份 GUI；419 組指紋符合原始 IPA，實機同步／計分尚待驗收。

`0.5.18-orbs` 新增 [單人離線隊伍試算](docs/team-model.md)、全部覺醒圖示、主動技能 CD／持續期／效果覆蓋，以及 [關卡對比與可更新攻略庫](docs/team-dungeon.md)。從轉珠面板點「隊伍對比」直接載入擷取紀錄；新關卡與攻略 JSON 無需重編 dylib。32 項隊伍及 13 項關卡模型、完整原生回歸、iPhoneOS 編譯／簽章、瀏覽器及四份 GUI 已由 [CI 98](https://github.com/hugotang/padcheaper/actions/runs/41321037478) 通過；417 組指紋符合原始 IPA，真機待驗收。見 [更新說明](docs/release-0.5.18.md)。Auto 存活放行仍未接通。

2026-11-01，`0.5.17-orbs` 已由 [CI 94](https://github.com/hugotang/padcheaper/actions/runs/41301161254) 通過完整模型／solver／原生／session／規劃／規則／設定／策略回歸、iPhoneOS arm64 編譯與嚴格簽章、編隊瀏覽器及 Scene／舊式視窗首次與重啟共四份 GUI，零失敗。本次全層 JSON 檔案／分享及既有介面截圖已檢視；417 組指紋與原始 IPA 一致。真機仍待正常使用時驗收。新增 [全層關卡 JSON 匯出](docs/dungeon-report.md) 及保守首消 Combo 對策。見 [更新說明](docs/release-0.5.17.md) 與 [開發紀錄](docs/development.md)。省 T 的光 L＋心四、三光三心耐久放行仍未接通。

0.5.12 收齊技能窗口重查、可選斜向轉珠、雨龍首盤保留白哉、CIEL／雙劍八起步時序、明確點擊的 3／4／8 人「轉一次」及預設收合的 PC 浮動入口。完整 [更新說明](docs/release-0.5.12.md)、[多人操作](docs/orb-multiplayer-once.md) 與 [實機測試要點](docs/device-testing.md) 列出行為；[CI 84](https://github.com/hugotang/padcheaper/actions/runs/41171594592) 已通過完整回歸、arm64 編譯、簽章、瀏覽器與四份 GUI，結果見 [開發紀錄](docs/development.md)，多人同步仍待真機驗證。新時序需重新匯入對應模板，替換 dylib 不會改寫已存策略。

0.5.11 增加預設關閉的「心四連時允許消一般毒」，與所選隊伍策略一起保存。全部轉轉相位有首消心四連時可消一般毒，優先目標與 Combo；猛毒仍避開，爆彈須首消全消。三份成功毒盤桌面重複對照均增加 1 Combo；[CI 79](https://github.com/hugotang/padcheaper/actions/runs/41046955701) 已通過完整回歸、arm64 編譯、簽章、瀏覽器及四份 GUI 報告，真機回血與首消仍待驗收。完整 [更新說明](docs/release-0.5.11.md) 列出條件與驗證範圍。

0.5.10 改善轉轉／刺珠盤的多形狀求路：允許中途繼續補心四連，最終仍須通過完整目標與存活限制。四份停止盤中，第二盤已在桌面三次找到光 T＋心四連；其他盤受低血可達範圍、光心配置或缺心限制，詳見 [分析](docs/orb-spinner-thorn-search.md) 與 [更新說明](docs/release-0.5.10.md)。[CI 77](https://github.com/hugotang/padcheaper/actions/runs/41027272995) 已通過完整回歸、arm64 編譯、簽章、瀏覽器及四份 GUI 報告；iPhone 求路及首消／HP 仍待驗收，完整記錄見 [開發紀錄](docs/development.md)。

使用者已確認 0.5.9 開場 6／6 及 BGM 實際正常播放，這次仍保留兩項修正。[CI 76](https://github.com/hugotang/padcheaper/actions/runs/41017566656) 為 0.5.9 的驗證，不代替 0.5.10。問題回報来自 **Dopamine rootless 越獄 iPhone 直接注入**，同一份 dylib 保留目前已可用的 LiveContainer 與 Dopamine rootless 載入方式。

0.5.8 修正徽章重啟選擇及失敗還原待辦，增加未通關隊伍 BGM、策略 JSON 分享／檔案匯入、同進化鏈武裝滿充能時原生本體選擇、荊棘 Combo 偏好與零接觸補搜。[CI 74](https://github.com/hugotang/padcheaper/actions/runs/41011326922) 已通過原生／session、編譯、簽章、瀏覽器及四份模擬器報告，真機驗收待回報；[更新說明](docs/release-0.5.8.md)、[保存與分享](docs/persistence-music-sharing.md)、[AutoCombo 參考](docs/autocombo-review.md) 及 [通關回傳](docs/clear-dungeon-audit.md) 分別列出行為與證據限制。

0.5.7 改進轉轉形狀引導，新增共用原期限的缺項補搜及深入檔有限回溯；完整開場後可保留敵方暫時變身的流程進度，暫停原形態技能並繼續核對必要自救。Windows 回歸及 456 次舊新版對照通過；[CI 72](https://github.com/hugotang/padcheaper/actions/runs/40925229351) 已通過原生／session、編譯、簽章、瀏覽器及四份模擬器報告，真機驗收待回報。詳見 [0.5.7 更新](docs/release-0.5.7.md)。

0.5.6 新增「隊伍＋開場流程＋技能循環＋盤面目標」config 匯入／匯出、本體／武裝及指定技能限制、至少珠數條件、放手前重新驗證與最近三次實際轉珠紀錄。詳見 [0.5.6 更新](docs/release-0.5.6.md) 和 [整包 config](docs/team-plan-config.md)；[CI 70](https://github.com/hugotang/padcheaper/actions/runs/40910345825) 已通過原生／session、編譯、簽章、瀏覽器及四份模擬器報告，真機結果待回報。

0.5.5 新增還原失敗重試與再次套隊修正、雨竜 9 光珠條件診斷、指定不可消珠色、荊棘傷害預算及改尺寸轉轉裁切。詳見 [0.5.5 更新](docs/release-0.5.5.md)；[CI 67](https://github.com/hugotang/padcheaper/actions/runs/40885179006) 已通過原生／session、編譯、簽章、瀏覽器及四份模擬器報告，真機結果待回報。

0.5.4 修正 30 fps 渲染時間造成長路徑中斷、待命隊員殘留技能選擇，以及新路徑混入舊進度。技能拒絕保留當次實際技能／CD／階段，面板顯示規則與位置；不把停止後的充能當成施放判斷當時狀態。詳見 [更新與安裝](docs/release-0.5.4.md) 及 [問題依據](docs/orb-skill-selection.md)。原生拒絕的完整真機原因仍待新版診斷核對。

先前 0.5.4 的 [CI 63](https://github.com/hugotang/padcheaper/actions/runs/40867358095) 已通過原生／session 回歸、arm64 編譯、簽章、瀏覽器與四份模擬器報告。更新只替換 dylib 並重新簽署，保留原有設定及隊伍庫；原關卡與技能結算仍待真機核對。

0.5.3 加入 [轉轉、雲、封條、暗闇及特殊珠適配](docs/orb-effects.md)。轉轉需全部共用相位都達標，不抓指定顏色；路線避開封條及刺珠。既有 0.5.2 遇到轉轉仍停止，夜一規則的舊版限制見 [雨竜／白哉設定](docs/uryu-byakuya-0.5.2.md)。

另加入 [光 T／心四連的判定與搜尋修正](docs/orb-shape-search.md)：四連允許未消同色鄰珠，加入複合布局與多樣候選，失敗訊息列出缺項及求路耗時。IMG_0407 在 Windows／macOS 三檔均達標；[CI 59](https://github.com/hugotang/padcheaper/actions/runs/40843708271) 的原生、arm64 編譯、簽章、瀏覽器及四份模擬器／重啟報告全部通過。下載雜湊及安裝方法見 [0.5.3 更新說明](docs/release-0.5.3.md)，新增效果與真機耗時仍待裝置驗收。

使用者已於 2026-10-28 回報 `0.5.0-orbs` 測試通過，記錄為單人 6×5 基準版本的真機通過回報。

`0.5.2-orbs` 修正部分 iPhone 在起點等待期間重送按下、無法選珠的問題，並加入「技能就緒就放」設定及白哉輪替範例。[CI 56](https://github.com/hugotang/padcheaper/actions/runs/40816242119) 的原生、arm64 編譯、簽章、瀏覽器與四份模擬器／重啟報告均通過，二進位來源 `2c3362d7a928d64e83837dc0f92d9505d0da8a38`。更新與設定保留方式見 [0.5.2 安裝說明](docs/release-0.5.2.md)；真機 iPhone 修復及技能效果仍待回報，順序見 [device-testing.md](docs/device-testing.md)。
