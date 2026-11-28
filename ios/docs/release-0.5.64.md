# PADCheaper 0.5.64-orbs

本版合併三批 0.5.63 新 log 的修正，對應日服 PAD 23.6.1／107553、arm64、最低 iOS 15.0。2026-11-28 的 [CI 202](https://github.com/hugotang/padcheaper/actions/runs/46124349352)、attempt 1 完整通過，新版本資料夾與 ZIP 已交付。來源 `14b7d3fbfb0e00ec714207ff0d96118fdd724231`；真機效果與通關仍待驗。

- 雨龍光 T＋心四消的密集光珠盤，依必要分隔珠下限補足取色候選；B4 5×4 保留純分隔色及不同布局，仍使用原搜尋時間、步數及交換上限。
- 猫猫主推薦 r2 改為總 Combo 15，依當盤已證明的隊長／助人／徽章／技能加減算換算首消門檻；保留更強的其他目標。普通策略、完整 plan、config、UI、預覽與轉一次皆支援並核對來源。
- B5 四次取心共用原生安全進格窗口的等待上界，讓原 25 秒盤可進入路徑搜尋。本機及最終 macOS CI 的兩入口仍未找到完整解，不能視為 B5 已修到可通關。
- 必要技能停止保留已確認施放、充能與異常前後狀態；換隊失敗保留回復前的具體欄位差異。B9 沒有新增安全蓄技或技能保留政策。

首輪 Windows 可攜套件通過：雨龍 6×5 與 B4 5×4 原盤完整路線及獨立六色相重播、等待上界和歷史 Coral B4／B5 各 24/24；圖鑑／編隊回歸通過。本輪 CI 202 的原生／Profiles／Session、ASan/UBSan、iPhoneOS／簽章、瀏覽器及四份 GUI 均通過；詳見 [開發紀錄](development.md)及 [來源修正](orb-0563-source-fixes.md)。

安裝時完整退出 PAD，替換 dylib；LiveContainer 依既有流程重新簽署。重開確認診斷顯示 **0.5.64-orbs**，再匯入／儲存／選用 [猫猫主推薦 r2](../templates/maomao-gamewith-584352/recommended.team-plan.json)。普通手動開場使用 [r2 後續策略](../templates/maomao-gamewith-584352/recommended.post-opening.json)。0.5.63 不支援新總 Combo 欄位；替換引擎不會更新已儲存策略。完整開場須從尚未操作的新單人戰鬥開始；木縱列徽章仍於遊戲內選用。

真機徽章與技能效果、加速／冷卻、撈珠計時、傷害、回血、生存及完整通關仍待裝置驗證。
