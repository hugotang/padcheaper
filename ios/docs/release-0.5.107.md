# PADCheaper 0.5.107-orbs

適用日服 PAD 23.7.0（108626），iPhoneOS arm64，最低 iOS 15.0。[目標版本](address-update-23.7.0.md)

## 浮動面板與閒置讀盤

拖曳轉珠頁或等待慣性滾動時暫停定時刷新。滾動結束後更新一次。相同盤面、路徑和求路代次會保留目前選取的步驟。轉珠頁開啟時，底下的主面板會暫停重複刷新。

停止後會完成已持有珠子的放手確認。收合快捷列並關閉轉珠頁後，介面會停止要求讀盤。仍有技能回報、回合進度、多人離場確認、全層資料收集或已啟用的八人倒數設定時，讀取依各自條件進行。診斷的 `onceReadiness` 可核對 `monitoring`、`readinessMonitoring`、`progressMonitoring` 和 `dungeonCaptureRequested`。

## 求路執行緒

iPhone XS（`iPhone11,2`）在「轉珠 → 盤面與求路 → 自動」下最多使用兩條執行緒，包含呼叫者。可手動選 1、2、4 或 6，重啟後預設自動。真機驗收時先在關卡外比較收合、展開及長捲動，再用相同隊伍和求路設定比較轉轉盤的 `peakWorkers`、`maxFrameGapMS`、搜尋耗時及發熱情況。[真機驗收](device-testing.md)
