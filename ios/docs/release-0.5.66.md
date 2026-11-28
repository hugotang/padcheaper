# PADCheaper 0.5.66-orbs

日服 PAD 23.6.1／107553、arm64、最低 iOS 15.0。[CI 205](https://github.com/hugotang/padcheaper/actions/runs/46160535795)、attempt 1 選定範圍通過並交付；來源 `783ec91d5e8de751ad5c1052863ae3c97e3a62c3`。完成證據見 [開發紀錄](development.md)及 [驗證收據](../research/verification-0.5.66.json)，手機尚未驗證。

修正 Stage 分類未被接受與 technical kind 5 的讀取。開始失敗會保存真正的選單、分類及觸控狀態。舊 0.5.65 log 的 nativeMenu 0 是未保存狀態的預設值，不能據此認定使用者當時在錯頁；舊 log 也不足以唯一確認該次失敗原因。

從 Stage／普通／技術總清單開始，會在目前 ALL／Stage 篩選內選取未 Clear 地下城，完成子關卡並確認新 Clear，再回總清單繼續。從未 Clear 子關卡清單開始，仍限定同一地下城。選關與返回由實際原生列、頁面及 Clear 讀取驗證；詳見 [使用說明](stage-progression.md)。

需要套用隊伍時，先在編隊頁儲存並選用，開啟戰鬥隊員替換與入場自動套隊，並選用相容策略。挑戰前核對已儲存配方與入口；每次入場後須確認該場套隊交易及原生來源仍有效，才交給既有 Auto／變身開場。固定地下城攻略不會自動適用於所有 Stage 關卡。

本次已通過完整原生／Stage／BattleSession／OrbSession、求解器、ASan/UBSan、iPhoneOS 編譯／簽章，及 Stage 狀態／按鈕專項 UI。編隊網頁及完整四輪 GUI 沒有對應改動，本次略過；略過不列為通過。CI 仍僅手動觸發。

安裝時完整退出 PAD，換入新版 dylib，按既有 LiveContainer 流程重新簽署；重開確認 0.5.66-orbs。先從原本失敗的未 Clear Stage 子關卡測試，再驗總清單跨兩個地下城、同一篩選、每關套隊與變身、結算及 Stop。模擬資料不證明真機自動入場、技能、傷害或通關。
