# 0.5.84-orbs：盤內疊珠與 4P 過場等待

適用日服 PAD 23.6.1／107553、iPhoneOS arm64、iOS 15.0 以上。2026-12-06 編譯測試通過並交付。[CI #258](https://github.com/hugotang/padcheaper/actions/runs/47536206738) 第 1 次執行，二進位來源 `78c4b1d60f4bf5687575e4cb38bccd548ab1a4ed`。[完整收據](../research/verification-0.5.84.json)

- 新增「允許盤內掉落形狀」，預設關閉、隨策略儲存。確認無新珠補入的單人普通盤可計入既有珠子掉落後形成的形狀及剛好顆數；最多兩輪補搜共用原步數及時限。未知來源與既有首消回復／加算、多人及固定攻略維持原規則。[功能與限制](solver-cascade-shapes.md)
- 4P Auto Match 對已核對的 loading／配對遮罩及隨機隊長動畫被動等待，進入有效選人階段後才繼續。來源改變、未知視窗、接管、斷線或逾時仍停止，等待不重新起算。[4P 流程](four-player-auto.md)
- 盤內掉落來源在預覽、輸入與完成放手時重驗；撤銷後仍可清理持珠。新增設定儲存／分享、形狀與首消邊界、原生撤銷、Session 與介面案例。

Windows 與 macOS solver／模型、native／Session／Profiles／規劃、ASan／UBSan、iPhoneOS arm64 建置與嚴格簽章、瀏覽器及 scene／legacy 首次開啟／重開四輪 GUI 全部通過。新增開關畫面及點擊可達性已檢查；Coral B4／B5 各 24 路線／144 相位與 Magnard B5 回復路徑獨立回放通過。

原三方塊盤本輪 macOS 實際結果：800ms：水 0／火 1 方塊、44 步、實際 800ms；2000ms：水 1／火 1 方塊、46 步、實際 1446ms。仍未達三方塊；測試通過不代表此盤已解出。

更新時完整退出 PAD、替換本版 dylib，LiveContainer 沿用既有重簽流程，重開後核對版本。`deviceVerified=false`；實際消除波次、4P 過場、四次選人、整場同步與結算停止仍需真機驗證。[開發紀錄](development.md)
