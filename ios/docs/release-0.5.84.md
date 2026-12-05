# 0.5.84-orbs：盤內疊珠與 4P 過場等待

適用日服 PAD 23.6.1／107553、iPhoneOS arm64、iOS 15.0 以上。使用者於 2026-12-05 授權編譯測試；目前準備完整非 UI、sanitizer、iPhoneOS 建置與介面驗證，尚未交付。

- 新增「允許盤內掉落形狀」，預設關閉、隨策略儲存。確認無新珠補入的單人普通盤可計入既有珠子掉落後形成的形狀及剛好顆數；最多兩輪補搜共用原步數及時限。未知來源與既有首消回復／加算、多人及固定攻略維持原規則。[功能與限制](solver-cascade-shapes.md)
- 4P Auto Match 對已核對的 loading／配對遮罩及隨機隊長動畫被動等待，進入有效選人階段後才繼續。來源改變、未知視窗、接管、斷線或逾時仍停止，等待不重新起算。[4P 流程](four-player-auto.md)
- 盤內掉落來源在預覽、輸入與完成放手時重驗；撤銷後仍可清理持珠。新增設定儲存／分享、形狀與首消邊界、原生撤銷、Session 與介面案例。

本機 Windows solver、形狀引導、API smoke 及 Coral B4／B5 各 24 路線／144 相位回放已通過；iOS／Objective-C++、ASan／UBSan 與介面仍待本輪 CI。原記錄三方塊盤 800ms 仍未解出；不得以通過測試等同該盤必解。

更新時完整退出 PAD、替換本版 dylib，LiveContainer 沿用既有重簽流程，重開後核對版本。`deviceVerified=false`；實際消除波次、4P 過場、四次選人、整場同步與結算停止仍需真機驗證。[開發紀錄](development.md)
