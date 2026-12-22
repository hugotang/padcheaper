# PADCheaper 0.5.103-orbs

2026-12-23 交付，適用日服 PAD 23.7.0（108626），iPhoneOS arm64，最低 iOS 15.0。建置來源 `c3ffd9473d067cda34fd4c9aeec7291a9cb2389b`。[版本遷移](address-update-23.7.0.md) · [驗證收據](../research/verification-0.5.103.json)

## 求路執行緒

轉珠頁展開「盤面與求路」，在「求路執行緒上限（本次啟動）」選自動、1、2、4 或 6。預覽中切換會清除舊路徑，需要重新讀盤。下次啟動回到自動。

自動模式依可用 CPU 數限制執行緒。iPhone 17 Pro（`iPhone18,1`）最多六條，包含求路端和五條輔助執行緒。iPhone XS 及其他機型最多四條。普通 Beam 每層依父節點數量調整，48 個父節點起可用六條。共用執行緒池忙碌時，當次求路由呼叫端執行。

各分區依父節點與移動方向的順序合併首解。到達補搜預留時間時先檢查該層已取得的路徑，若可繼續主搜尋，就由各分區下一個方向接續。總時限及取消仍適用。[開發紀錄](development.md)

## 4P 尾盤重播

兩份 0.5.102 記錄都缺少機型欄位，以下依執行環境辨識。測試保留技能後的珠量、隊員、攻擊條件、48 步、斜移、Beam 512 及原層級預算，每次從原盤求路，再獨立重播首消和檢查原目標。

| 實錄 | 0.5.102 手機放手 | 新版首消 | 步數 | 原預算 | Windows | macOS CI |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| LiveContainer 第 8 盤，18 木 | 攻擊層 6C，備案 7C | 原攻擊層 8C | 32 | 362 ms | 195 ms | 325 ms |
| 普通包第 12 盤，16 火 | 7C，隊長要求 6C | 8C | 22 | 395 ms | 220 ms | 322 ms |

兩盤都在第一次補搜排出五組同色三連，另外三色各一組。普通包第 7 盤有 22 光，首消上限 5C，會提早判定 6C 缺珠。這項上限適用於普通 6×5 三消盤的首消判定。

Windows 另以 1、2、4、6 條各交錯五次，兩盤共 40 次都達首消 8C，各盤路徑一致。下表是該組測試的耗時中位數。

| 盤面 | 1 條 | 2 條 | 4 條 | 6 條 |
| --- | ---: | ---: | ---: | ---: |
| 18 木 | 353 ms | 269 ms | 193 ms | 159 ms |
| 16 火 | 395 ms | 328 ms | 225 ms | 177 ms |

另將 CI #309 與新版從各自原始碼編譯，用相同 Windows 測試程式、四條與六條各跑五次。舊版木盤在攻擊層均為 6C，火盤均為 7C。新版兩盤均為 8C。木盤六條的中位數由 40 ms 增至 156 ms，火盤由 178 ms 增至 180 ms。詳細步數和時間收在交付包的 `verification/matched.json` 和 `verification/worker_trials.json`。

## 回復與診斷

兩盤舊紀錄的回復技各補 2,000 HP，也分別把 6 心和 8 心轉至 0 心。兩盤當時各只有一個合資格的回復技能。新版在緊急程度、隊長條件收益及可補 HP 相同時，依序比較三心、有效四心、首消上限、偏色程度及 CD。schema 16 的 `skillHistory` 可對照 `inventoryBefore`、`projectedInventory` 與確認回執後重讀的 `actualInventory`。預估心珠減少時 `wouldLoseHearts` 為真，分佈未知時為 `null`。

在 `boardHistory[].progress.events[]` 找到 `event=released`，讀取同一筆 `search` 的 `solveWindow.machine`、`beamExpansion.peakWorkers`、`fiveGroupGuide` 及 `fourLeaderOutcome.originalLeaderMet`，可核對機型、實際峰值、補搜和原隊長條件。[4P 使用說明](four-player-auto.md)

## 編譯與介面

本版一併交付本機圖鑑更新、離線頭像、漸層軌跡及可收合設定。CI #309 的五項點擊失敗發生在卡片展開期間。測試現會同步完成卡片展開再捲動和檢查點擊，另驗證五個執行緒選項與設定儲存範圍。

CI #311 第一次執行通過 macOS 原生、Session、Solver、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章、瀏覽器以及 Scene／Legacy 首次啟動和重啟四輪 UI。iPhone XS 與 iPhone 17 Pro 的實際峰值、發熱、畫面流暢度、放手時序、回復技能效果和多人同步待真機驗證。[CI #311](https://github.com/hugotang/padcheaper/actions/runs/51130729534)
