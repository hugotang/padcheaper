# PADCheaper 0.5.96-orbs

CI #288 attempt 2 通過完整 macOS native／Session／solver、ASan／UBSan、iPhoneOS arm64 嚴格簽章、瀏覽器及四輪 Simulator UI。兩張 Coral 記錄各 24 條路徑／144 個相位通過獨立重播。[CI](https://github.com/hugotang/padcheaper/actions/runs/49104019809) · [驗證收據](../research/verification-0.5.96.json)

## Solver 計畫與 Combo 搜尋

- 分開保存盤內總 Combo 條件與首消 Combo 下限。原有 `combo` 目標仍檢查整盤實際 Combo；敵方 Combo 吸收及總 Combo 規劃可另設 `minimumFirstWaveCombos`，並與其他必須條件取較嚴格門檻。
- 普通單一 Combo 搜尋只有在主要搜尋未達標、條件符合且尚有時間時，才會用原有期限、步數與 beam 進行受限的多樣性回搜。主要搜尋會預留一小段原期限；回搜仍須通過完整目標與路徑重播。
- 庫存上限分別估算盤內總 Combo 和首消 Combo，首消計算不借用後續天降連鎖；必要固定色珠組的珠數成本也會納入上限。
- 搜尋記錄、路徑重播和失敗診斷分開回報首消與總 Combo，方便分辨盤面庫存不足、候選路線未達標及目標本身不可行。
- 方格指引僅用作搜尋提示，不構成可行性證明；回搜也不保證每個盤面找到路線或在裝置上的耗時。

本批不修改 UI 版面或 multiplayer 操作範圍。完整編譯、測試與交付結果待本版驗證收據；真機路徑品質與耗時仍須另行驗收。
