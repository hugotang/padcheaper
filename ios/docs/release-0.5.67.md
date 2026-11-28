# PADCheaper 0.5.67-orbs

日服 PAD 23.6.1／107553、arm64、最低 iOS 15.0。[CI 206](https://github.com/hugotang/padcheaper/actions/runs/46165823115)、attempt 1 完整非 UI 範圍通過並交付；來源 `76bee3929f4f317f4f0957f63d4dc05a5a42c94b`。完成證據見 [開發紀錄](development.md)及 [驗證收據](../research/verification-0.5.67.json)，手機尚未驗證。

修正未通關推進停在潛入確認的原生挑戰點擊。menu77 沒有普通挑戰按鈕物件，現在從原生已繪製位置、sprite 尺寸與畫面版面計算點擊區域；未繪製或動畫中會在原期限內等待。按下及放開前重查版面、原生接收狀態、樓層、隊伍／助人、單人模式與體力，避免重複入場。

失敗時保留具體拒絕原因，診斷增加原生體力、最大體力及有效入場消耗。0.5.66 真機 log 已到達潛入確認，但沒有挑戰、套隊或 Auto 紀錄；舊 log 不足以唯一確認當次第一個失敗條件。原生證據見 [入場研究](../research/stage-entry-20261129.json)。

本次已通過完整原生／Stage／BattleSession／OrbSession、求解器、ASan/UBSan、iPhoneOS 編譯與簽章。新增與原生一致的無普通挑戰物件、不同版面、動畫等待、失效資源、體力／版面變更、原生按下確認及不重送案例。沒有 overlay UI 變更，本次選 ui_tests=none；編隊網頁與 GUI 略過，不列為通過。CI 保持手動觸發。

完整退出 PAD，換入新版 dylib，按既有 LiveContainer 流程重新簽署；重開確認 0.5.67-orbs。沿用已儲存隊伍、相容策略及推進設定，從原本未 Clear 的 Stage 清單重新開始；重點驗證「潛入確認 → 挑戰 → 本場套隊確認 → Auto／變身」，再驗結算與下一關。詳見 [推進說明](stage-progression.md)。模擬記憶體測試不證明手機技能、傷害、計時或通關。
