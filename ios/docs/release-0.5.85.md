# PADCheaper 0.5.85-orbs

2026-12-06 編譯測試通過並交付。[CI #261](https://github.com/hugotang/padcheaper/actions/runs/47617511815) 第 1 次執行，二進位來源 `6f6117a6a286ecb0a73742ee77abaf26afbcb4fb`。[完整收據](../research/verification-0.5.85.json)

- 支援實際有效的達人多色（141）：逐持有者四色倍率、五色追加比例、原生操作限時，以及逐路徑的拖珠／撈珠等待／放手預留。盤內既有珠掉落可補色；不同轉轉相位分別判斷，不推測新天降。保留巴マミ × なぎさ的編隊與超覺醒選擇。[規則與限制](master-rainbow.md)
- 一般單人盤的盤內堆疊不再要求無天降；仍須開啟「允許盤內掉落形狀」。介面及診斷標示既有珠預測，新珠可能改變實際形狀。[使用範圍](solver-cascade-shapes.md)
- 智慧手動單次保留指定的必要形狀、組數及最低總 Combo；換用隊長攻守方案時也不刪除。必要目標未達成便停止。[回報修正](../research/device-regressions-20261206.json)
- 修正 4P 隨機隊長後的原生 `267→262` 過場；共用選人頁依 261／262 的實際角色旗標綁定來源，維持四次選人與本場結算停止。[4P 流程](four-player-auto.md)

Windows portable、macOS 完整非 UI／原生／Session／Profiles／規劃／solver、ASan／UBSan、iPhoneOS arm64 建置及嚴格簽章、瀏覽器及 scene／legacy 首次啟動／重開四輪 UI 均通過。達人多色有效來源／時鐘／快取／模板保留、4P 261／262 與手動目標保留案例皆在本次來源中執行。

原三方塊盤 macOS 實際結果：800ms：水 1／火 1 方塊、43 步、實際 800ms；2000ms：水 1／火 1 方塊、46 步、實際 1445ms。仍未達三方塊；回歸通過不代表該盤已解出。

更新時完整退出 PAD、替換本版 dylib；LiveContainer 沿用既有重簽流程。`deviceVerified=false`，真機達人多色發動／追加傷害、疊珠形狀及 4P 完整一場仍待驗。[開發紀錄](development.md)
