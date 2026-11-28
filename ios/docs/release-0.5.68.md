# PADCheaper 0.5.68-orbs

日服 PAD 23.6.1／107553、arm64、最低 iOS 15.0。[CI 208](https://github.com/hugotang/padcheaper/actions/runs/46171767471)、attempt 1 完整非 UI 範圍通過並交付；來源 `1839c01fd97e9e1de363ca37aed201b02b79bb4b`。完成證據見 [開發紀錄](development.md)及 [驗證收據](../research/verification-0.5.68.json)，手機尚未驗證。

修正單人未通關推進在 Dungeon CLEAR 後停於 TIPS「OK」。0.5.67 真機 log 已確認挑戰、套隊、Auto 及 CLEAR；舊流程只等離開戰鬥後的選單結算，漏掉戰鬥內必須先完成的 TIPS 確認。見 [原生研究](../research/stage-clear-tips-20261129.json)。

本版只在本次單人入場的 phase29／子階段14，核對確切 TIPS 定義、callback、視窗序號及原生 OK 按鈕後操作。等待動畫與戰鬥輸入清理，按下／放開前重新核對；每場只按一次，單頁等待上限30秒。其他提示、視窗回收、身分改變、手動觸碰／停止或背景中斷會撤銷。按 OK 不算完成，仍須經結算並重新讀到 Clear 才進下一關。

本次已通過完整原生／Stage／BattleSession／OrbSession、求解器、ASan/UBSan、iPhoneOS 編譯與簽章。新增案例涵蓋實際 TIPS 按鈕、動畫、關閉但保留的視窗、視窗回收、原生按下確認、取消、逾時、輸入恢復、結算交接及第二次獨立入場。沒有 overlay 控制或版面變更，本次選 ui_tests=none；網頁與 GUI 略過，不列為通過。CI 保持手動觸發。

完整退出 PAD，換入新版 dylib，按既有 LiveContainer 流程重新簽署；重開確認 0.5.68-orbs。沿用已儲存隊伍、相容策略及推進設定，從原本未 Clear 的 Stage 清單重新開始。手機重點驗證「CLEAR → TIPS OK → 結算 → Clear 更新 → 下一關」，並確認手動停止後不續點。詳見 [推進說明](stage-progression.md)。模擬記憶體測試不證明手機技能、傷害、計時或通關。
