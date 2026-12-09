# PADCheaper 0.5.95-orbs

2026-12-10 編譯測試通過並交付。二進位來源 `cd45f8373cf1f300456c3d846d6e40dfee57c1a1`。[CI #285](https://github.com/hugotang/padcheaper/actions/runs/48357483758) · [驗證收據](../research/verification-0.5.95.json)

Windows 可攜 solver、九組資料／模型與 4P policy 通過。macOS 完整 native／Session／solver、ASan／UBSan、iPhoneOS arm64 嚴格簽章、瀏覽器與四輪模擬器 UI 通過。Windows 與 macOS 都用 47 步、396 ms 找到水八連、首消四心及 4 Combo。

## 妖精王的 4P 補技與低血量轉珠

- 0.5.93 實錄第 6、7 盤各色最多 7 顆。已蓄滿的 `43558` 能把 30 格洗成火心兩色並加 3 Combo。現在會認出這項技能能提供八連所需的珠數。補技限本場已選隊員與每盤一次；收到對應技能回報後重新讀盤、讀取生效的 Combo 並求路。
- 選員依每條隊長條件所需的顏色數評估轉色兼回血技。若只有心珠夠八連，會先檢查留四心後是否還有隊長所需珠數。已有攻擊色的低 HP 盤會評估有益的回血技，從盤面尋找保住隊長條件的首消心群。
- 本場診斷 schema 12 保留原生嘗試次數 `nativeSkillAttempts` 與精確回報數 `confirmedSkills`。同場復活扣時後僅餘 0.37 秒的案例會以 `revival-insufficient-time` 停止。

## 共用 solver

- 普通求路與單次／多次轉轉取色都會在預留必要珠組後計算 Combo 上限。九顆火形成的獨立方形可同時滿足八連、恰好九顆與方形條件。
- 單人耐久的回血條件使用首消心；一般顏色條件仍可採計後續消除。失敗診斷、重試及放珠前回放都保留這項區別。
- 恰好珠數隊長已找到合格路線、且優先改善首消 Combo 時，會提早在同一預算內用較窄的 beam 搜尋。低血量需要回復時仍用心群與 Combo 的聯合引導。
- 多顆轉轉會分開評估取色格與其餘格的共享相位；首消橫排、方形、長連及最大珠群逐色取各相位的最小值。

第 6、7 盤的 Session 案例使用原紀錄的各色珠數，第 13 盤求路案例使用完整原盤及 396 ms／48 步／beam 512。手機實際施放、洗版後的新盤與 HP 回復仍待真機紀錄。[原盤測試](../tests/orb_four_heart_solver_tests.inc) · [4P 使用說明](four-player-auto.md) · [開發紀錄](development.md)
