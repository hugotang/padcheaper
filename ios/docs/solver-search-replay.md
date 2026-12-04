# 搜尋候選保留與離線回放

2026-12-04 已完成同盤同預算基線對照、solver／Session／資料模型及瀏覽器驗收，隨 0.5.80-orbs 交付。[CI #249](https://github.com/hugotang/padcheaper/actions/runs/47301286281) · [驗證收據](../research/verification-0.5.80.json)。目前只建立記錄盤面的結果，沒有統計上的速度或成功率提升結論。

## 參考方向

[DoraHeart](https://doraheart.cutevisor.workers.dev/) 展示以 beam search 搜尋珠路、將搜尋引導與完成盤評價分開，以及改變權重保留其他搜索方向。PADCheaper 已有 beam、多起點、搜尋／放手評分分工、補搜、備選前沿與評估快取。本批採用「排序輕量索引」「重用暫存空間」「保留少量不同目標進度的候選」，沒有移植該頁面的遊戲消除規則或評分。

攻擊消法分數與回血偏好仍是選路指標；不能由這兩個數值宣稱最大傷害或可承受敵傷。一般單人既有的配方、隊長攻守、已核對敵傷後進攻、最低盾分層也沒有改動。

## 候選選取

`PHOrbBeamSelection.inc` 將排序對象改成候選索引。每次 `Solve` 持有自己的 scratch，跨深度及既有搜尋 pass 重用索引、分組鏈與去重集合。排序期間不搬移整個 Node，只在輸出保留候選與被淘汰的備選前沿時複製 Node。主要搜尋沿用原比較器、分組及 3:1 交錯展開順序。

僅既有普通盤補搜／回溯開啟 `repairDiversity`，且排除固定禁消回復、取色搜尋及活動首消模式。保留原本四分之三的主要候選，再從多樣性配額的一半中保留最多六條補足目標的路線。候選必須對目前首位候選未達成的某一目標，比已選路線有更高進展；同時要求相同的危險珠安全旗標、未消炸彈、毒與猛毒消除數，以及未選過的佈局。未用完的名額還給原分組流程。

這只改變中間候選保留，不改動原目標、轉轉相位驗收、最終 `Better` 排名或輸入／放手條件。沒有追加 pass、步數或時間預算。選取本身仍消耗原搜尋時間；是否節省時間與改善命中率待量測。

## 診斷欄位

每個 `candidateAttempts[]`、選定的 `searchTrace` 與執行記錄的 `search` 現在都有 `beamSelection`。它只涵蓋通用 beam 選取，包括使用相同選取器的普通、固定盤、活動及單次取色搜尋；不含專用六色四消引導或多次取色的其他選取器。`scope` 為 `generic-beam-pruning-only`。

| 欄位 | 意義 |
| --- | --- |
| `known` | 是否實際發生過通用 beam 選取；false 不能解讀為沒有搜尋 |
| `rounds / candidates / kept` | 選取輪數、累計輸入節點與保留節點數 |
| `nodeCopies` | 選取器輸出保留／備選節點的複製數，不含展開、其他 solver 或 C++ allocator 成本 |
| `selectionMicros` | 選取器累計耗時，不是整個 solver 耗時 |
| `repairKept` | 補足目標的額外保留次數，不是成功解題次數 |
| `samples` | 最後最多 16 輪，依時間順序輸出；較早輪數見 `omittedRounds` |
| `samples[].repairGoals` | 六位目標 bitmask；bit 0 代表目標 1 |
| `samples[].deepestRepairRank` | 該輪額外保留候選在一般排序中最深的一基排名 |
| `repairIsGoalProof` | 固定 false；搜尋進度不構成放手證明 |

新的執行記錄另保存 `fishCell`、`fishColor`；候選記錄保存 `diagonal`。搜尋失敗記錄也在切換攻守層級前保存所選路線的取色座標與交換列表。全為診斷資料，不增加任何操作權限。`PHOrbRoute` 增加了尾端診斷欄位，後續 standalone library 與使用方必須用同一批標頭重新編譯；沒有固定大小的磁碟／網路 route 格式。

## 使用離線回放頁

直接在瀏覽器開啟 [`ios/tools/solver-replay/index.html`](../tools/solver-replay/index.html)。保留同資料夾的 `model.js`、`replay.js`、`replay.css` 即可，不需要服務或安裝依賴。

1. 匯入 8 MiB 以內的 JSON／文字檔，或貼上「複製診斷」全文。
2. 選擇 `searchTrace`、`lastFailedSearch`、保留的成功記錄、`executionHistory`，或某次候選。最多載入 160 筆；超出會提示。
3. 用滑桿左右鍵或前後按鈕逐步重播交換，並可切換記錄中的預測／觀測盤面。
4. 對照各自的目標、攻守策略、顏色相位缺口與 beam 保留統計。

本頁不重算消除、傷害、回血或生存，也不連線、不保存匯入資料、不接觸遊戲。42 格遮罩使用精確整數除法讀位元，避免 JavaScript 32 位元運算截斷後六格。珠色、鎖、荊棘等隨交換移動；轉轉、膠帶與雲位置保留。

有完整取色記錄才重播記錄的 take／leave；舊版缺少目標格、取色值或交換資料時，只顯示原盤及路徑位置並提示。沒有模擬等待時間與未記錄的轉轉相位。重播僅檢查有限的資料一致性，不等同原生 `PHOrbReplay` 的完整合法性驗收。

不同候選不借用選定路線的相位或 beam 統計。執行記錄顯示自己的 `releaseEvaluation`，不拿搜尋評估替代。觀測盤面標示 `observedRead` 與 `observedBoardPreserved`，避免將保留快照誤認為當下盤面。顏色缺口中的「可補選項」是可選的缺色集合，真正所需數量是 `additionalColorsNeeded`；顏色條款全部達成也不能推論其他形狀條件已達成。

## 已完成的自動驗收與待驗項目

- C++ 私有選取案例：主要候選不被替換、危險候選不被補位提升、每個缺口的補位、淘汰池不重複、scratch 重用、空層及診斷 ring 回繞。
- Session 案例：候選與選中路線的統計一致、未知範圍如實標示、執行成功記錄保留該次資料及取色座標。
- `node ios/tests/solver_replay_tests.js`：真實匯出格式、候選資料隔離、42 格遮罩、取色交換與缺資料退化、無效輸入及容量限制。已接入 `ios/test.sh`。
- `solver_replay_ui_tests.js`：本機 file 頁面、320–844px 及鍵盤視窗、滑桿鍵盤操作、匯入／清除、候選切換、文字注入隔離及零 HTTP 請求。已於 [CI #249](https://github.com/hugotang/padcheaper/actions/runs/47301286281) 的 full 瀏覽器步驟通過。
- 以修改前 `010cd5e` 和本批同機重跑 B5 武裝回復與 Coral B4／B5／B15 原盤，保留原步數／預算／危險珠與相位要求。記錄成功率、elapsed、evaluated、複製數及選取時間；既有成功解不能只靠印出的概略分數驗收。
- 最新原生／編隊 Web UI 已完成 `ui_tests=full`、完整非 UI 回歸、ASan／UBSan 與 iPhoneOS arm64 編譯。實機輸入與手機效能仍待確認。
