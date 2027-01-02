# 編譯及載入 PADCheaper

目前交付 **0.5.118-rust**，`exp/rust-ios` 實驗版，適用日服 PAD 23.7.0（108626），最低 iOS 15.0。在「轉珠與技能」→「技能與回復」啟用「武裝無效時補 L」。一般單人 Auto 會先找能解完剩餘回合的首消 L。每 L 解 4 時，剩 5 或 6 回合優先雙 L，剩 9 回合優先三 L。若原生確認舊效果會在回合末扣 1，剩 5 回合可用單 L 備案，剩 6 仍需雙 L。固定攻略依各步驟設定。複製診斷後，按 `wave`、`turn` 和 `generation` 核對 `Orb lastAssistRecoverySuccess`。新版手機選路及下一回合讀回待驗。[版本說明](docs/release-0.5.118.md) · [CI #362](https://github.com/hugotang/padcheaper/actions/runs/53285403951/attempts/1) · [驗證收據](research/verification-0.5.118.json)

前次交付 **0.5.117-rust**，`exp/rust-ios` 實驗版，適用日服 PAD 23.7.0（108626），最低 iOS 15.0。在開始單人 Auto 或推進前，到「轉珠與技能」→「技能與回復」開啟「單人技能忽略 CD（除錯）」。預設關閉，僅本次啟動有效。要連續兩回合解覺醒無效，將對應規則的「回合間隔」設為 1，在進階設定選「每個符合條件的回合」，並核對輪替組。兩輪 Session 模擬均確認小櫻在充能 1／4 和 3／4 時連續開技。手機施放、解除效果及消耗待驗。[版本說明](docs/release-0.5.117.md) · [CI #360](https://github.com/hugotang/padcheaper/actions/runs/53237522158/attempts/1) · [驗證收據](research/verification-0.5.117.json)

前次交付 **0.5.116-rust**，`exp/rust-ios` 實驗版，適用日服 PAD 23.7.0（108626），最低 iOS 15.0。一般單人可把爆彈、猛毒、毒或邪魔換進轉轉格，優先處理爆彈。7854／1 B9 的 G30 原盤在 Windows 和 macOS 都找到 21 步雙換路徑，預留 178／180 幀。Windows 五次重搜都先交還爆彈，再交還邪魔。macOS 純 C++ 和 Rust shadow 兩輪 Session 模擬都確認換色兩次並完成放手。手機實際執行及 HP 讀回待驗。複製診斷後，按同一 `generation` 核對 `hazardFishingSelected`、`fishEntries` 和 `releaseEvaluation`。[版本說明](docs/release-0.5.116.md) · [CI #359](https://github.com/hugotang/padcheaper/actions/runs/53147102547/attempts/1) · [驗證收據](research/verification-0.5.116.json)

前次交付 **0.5.115-rust**，`exp/rust-ios` 實驗版，適用日服 PAD 23.7.0（108626），最低 iOS 15.0。一般單人連撈會依交還珠色及回程步數預留時間。7838／3 B3 的 G260 在 Windows 五次重搜都找到 15 步三撈心路徑，390 幀內預留 315 幀。六種放手顏色都能消出心四、兩組光及獨立光直行。複製診斷後，按 `generation` 核對 `rustFishingTiming`、`waitFramesByTake` 和 `fishEntries`。手機實際扣時、放手及 HP 讀回待驗。[版本說明](docs/release-0.5.115.md) · [CI #358](https://github.com/hugotang/padcheaper/actions/runs/53103638430/attempts/1) · [驗證收據](research/verification-0.5.115.json)

前次交付 **0.5.114-rust**，`exp/rust-ios` 實驗版，適用日服 PAD 23.7.0（108626），最低 iOS 15.0。一般單人 Auto 和智慧轉一次會合併配方、隊長條件與低血心珠需求，按轉轉色表自動補色，可在同一路徑取不同顏色。複製診斷後，查看 `searchTrace.turnObjectives.recoveryInventory` 的缺心量、`teamTurnFallback` 的降級原因和 `searchTrace.rustInventory` 的六色庫存比對。手機取色、交還與放手後 HP 待驗。[版本說明](docs/release-0.5.114.md) · [CI #357](https://github.com/hugotang/padcheaper/actions/runs/52963975347) · [驗證收據](research/verification-0.5.114.json)

前次交付 **0.5.113-rust**，`exp/rust-ios` 實驗版，適用日服 PAD 23.7.0（108626），最低 iOS 15.0。單人求路與抓珠前會預留首次交換的扣時。連撈中止時，複製診斷可核對 `dragClock`、`firstSwapClock` 和 `fishingTimeFailure`。Rust v5 新增不可消回復和解除後連消的逐相位比對。預覽後查看 `searchTrace.rustSimulation` 的 `abiVersion=5`、`summarySource` 和 `usedPhases`。其後的 B8 G21 實機紀錄完成單次取光與 42 步放手。[版本說明](docs/release-0.5.113.md) · [CI #355](https://github.com/hugotang/padcheaper/actions/runs/52895642770) · [驗證收據](research/verification-0.5.113.json)

前次交付 **0.5.112-rust**，`exp/rust-ios` 實驗版，適用日服 PAD 23.7.0（108626），最低 iOS 15.0。Rust v4 逐色統計首消 L、十字、橫排及九宮格。單人 Auto 新增必要技能冷卻時的不可消預檢及逐輪攻擊補搜紀錄。[版本說明](docs/release-0.5.112.md) · [CI #354](https://github.com/hugotang/padcheaper/actions/runs/52753518016) · [驗證收據](research/verification-0.5.112.json)

前次交付 **0.5.111-rust**，`exp/rust-ios` 實驗版，適用日服 PAD 23.7.0（108626），最低 iOS 15.0。Rust v3 逐相位統計 Combo、連消、四消及心珠，與 C++ 整盤核對後用於轉轉盤診斷。單人 7854／1 實機紀錄的 G45～G48 確認四盤放手，24 個相位均相符並採用 Rust 結果。[版本說明](docs/release-0.5.111.md) · [CI #353](https://github.com/hugotang/padcheaper/actions/runs/52722114142) · [驗證收據](research/verification-0.5.111.json)

前次交付 **0.5.110-rust**，`exp/rust-ios` 實驗版，適用日服 PAD 23.7.0（108626），最低 iOS 15.0。所有相位與 C++ 核對一致後，消色和獨立直行診斷採用 Rust 摘要。兩份單人 #7842 真機紀錄保留 23 盤已確認放手的摘要，138 個相位全部相符並採用 Rust 結果。[版本說明](docs/release-0.5.110.md) · [CI #352](https://github.com/hugotang/padcheaper/actions/runs/52579588397) · [驗證收據](research/verification-0.5.110.json)

前次交付 **0.5.109-rust**，`exp/rust-ios` 實驗版，適用日服 PAD 23.7.0（108626），最低 iOS 15.0。C++ 求路及判定放手，Rust 逐相位核對預測盤的消除和落珠。Windows 與 macOS 的固定案例均相符，Windows 另通過 15,000 盤抽測。其後單人真機 7854／1 的 G10 六相位比對相符，G7～G10 均確認放手。[版本說明](docs/release-0.5.109.md) · [CI #339](https://github.com/hugotang/padcheaper/actions/runs/52497545275) · [驗證收據](research/verification-0.5.109.json)

前次交付 **0.5.108-orbs**，適用日服 PAD 23.7.0（108626），最低 iOS 15.0。一般單人 Auto 在同一盤共用 2,000 ms 補搜時間，診斷可查看各階耗時及本場最慢的轉轉失敗盤。Windows 同盤對照中，G19 求路中位數從 800.413 降至 578.298 ms，六相位均保留 27 步、首消 6 加 9 Combo。完整測試及簽章通過，真機耗時、幀間隔及發熱待驗。[版本說明](docs/release-0.5.108.md) · [CI #336](https://github.com/hugotang/padcheaper/actions/runs/51982894434) · [驗證收據](research/verification-0.5.108.json)

前次交付 **0.5.107-orbs**，適用日服 PAD 23.7.0（108626），最低 iOS 15.0。轉珠頁會等捲動結束再刷新，保留同一路徑的預覽步數。關閉轉珠頁並收合快捷列後，停止介面要求的讀盤。iPhone XS 的自動求路上限調為兩條執行緒，可在「盤面與求路」手動切換。完整測試與簽章通過，真機流暢度、發熱及多人同步待驗。[版本說明](docs/release-0.5.107.md) · [CI #334](https://github.com/hugotang/padcheaper/actions/runs/51916103118) · [驗證收據](research/verification-0.5.107.json)

前次交付 **0.5.106-orbs**，適用日服 PAD 23.7.0（108626），最低 iOS 15.0。單人「隊長盤面」遇到索引缺卡時會核對當回合雙隊長。鳴人 × 卡卡西的 7829 B1 原盤在 Windows 和 macOS 都找到 19 步路徑，六個轉轉相位均達首消 5 Combo、兩組光、獨立光直行與心四。完整測試與簽章通過，真機加算、放手及回血待驗。[版本說明](docs/release-0.5.106.md) · [推薦隊與策略](templates/naruto-gamewith-596944/README.md) · [CI #331](https://github.com/hugotang/padcheaper/actions/runs/51768350282) · [驗證收據](research/verification-0.5.106.json)

前次交付 **0.5.104-orbs**，適用日服 PAD 23.7.0（108626），最低 iOS 15.0。新增 4P 末段短倒數等候原生結算、Special 23.7.0 挑戰定位與確認碼 16390 核對、轉轉求路 16 代次與各相位離線重播、多轉轉補搜與熱迴圈加速，以及 Simulator CI 逾時硬化。完整編譯、簽章、瀏覽器與四輪 Simulator UI 通過，真機進場確認、4P 尾盤結算與轉轉實測待驗。[CI #326](https://github.com/hugotang/padcheaper/actions/runs/51501609024) · [版本說明](docs/release-0.5.104.md) · [驗證收據](research/verification-0.5.104.json)

前次交付 **0.5.103-orbs**，適用日服 PAD 23.7.0（108626），最低 iOS 15.0。iPhone 17 Pro 自動求路上限為六條執行緒，其他機型為四條。可在「轉珠 → 盤面與求路」切換本次啟動的上限。兩張 4P 偏色尾盤重播均達首消 8C。完整編譯、簽章和四輪 Simulator UI 通過，真機時限與多人同步待驗。[CI #311](https://github.com/hugotang/padcheaper/actions/runs/51130729534) · [版本說明](docs/release-0.5.103.md) · [驗證收據](research/verification-0.5.103.json)

前次交付 **0.5.101-orbs**。4P 長連目標新增供珠色橫排／供珠色長連補搜與半程預算預留，低血量四心聯合搜尋放寬 `heartMatches < 2` 門檻，且 `AttackAlternatives` 全形狀分支皆保留既有首消四心並調整長連首方向預算。完整編譯測試、ASan／UBSan、iPhoneOS 簽章、瀏覽器與四輪 Simulator UI 通過，實機長連補搜、低血四心、第六格開技、固定圖案與多人同步待驗。[CI #300](https://github.com/hugotang/padcheaper/actions/runs/50959079148) · [版本說明](docs/release-0.5.101.md) · [驗證收據](research/verification-0.5.101.json)

前次交付 **0.5.100-orbs**。4P 選員第二批可依高門檻提前收尾，4P 首消替代搜尋補齊一般隊長／四心 `comboRefinement` 並過濾降低首消 Combo 的無效形狀，結算歸檔致勝末盤至 16 盤 `boardHistory` 並精簡文字診斷重複的 `lastRun`。完整編譯測試、ASan／UBSan、iPhoneOS 簽章、瀏覽器與四輪 Simulator UI 通過，實機二批提前收尾、第六格開技、固定圖案、短倒數與多人同步待驗。[CI #297](https://github.com/hugotang/padcheaper/actions/runs/50616783422) · [版本說明](docs/release-0.5.100.md) · [驗證收據](research/verification-0.5.100.json)

前次交付 **0.5.99-orbs**。4P 本場 Auto 擴展至評估固定隊長、四名隊員與第六格的主動技，加入外周等固定圖案轉色與短倒數時間預留，並修正求解器鎖珠取色、無接觸備援、轉轉補搜與衍生形狀等邊界缺陷。完整編譯測試、ASan／UBSan、iPhoneOS 簽章、瀏覽器與四輪 Simulator UI 通過，實機充能、開技、HP、短倒數放珠與多人同步待驗。[CI #295](https://github.com/hugotang/padcheaper/actions/runs/50602699434) · [版本說明](docs/release-0.5.99.md) · [驗證收據](research/verification-0.5.99.json)

前次交付 **0.5.98-orbs**。4P 本場 Auto 調整恰好五消的選員評分，並保留開技判定前後的敵方狀態。ダイン第 11 盤在 396 ms 內達到首消 7 Combo 和兩組三心。完整編譯測試通過，實機開技、HP 與多人同步待驗。[CI #292](https://github.com/hugotang/padcheaper/actions/runs/49478774612) · [版本說明](docs/release-0.5.98.md) · [驗證收據](research/verification-0.5.98.json)

前次交付 **0.5.97-orbs**。4P 本場 Auto 等待敵技結算後重讀盤面，依隊長需求、轉色及回復能力選員。妖精王第 13 盤兩種求路均通過火八連橫排與三心重播。完整編譯測試通過，實機時序與 HP 回復待驗。[CI #290](https://github.com/hugotang/padcheaper/actions/runs/49464738142) · [版本說明](docs/release-0.5.97.md) · [驗證收據](research/verification-0.5.97.json)

前次交付 **0.5.96-orbs**。分開核對總 Combo 與首消 Combo，加入期限內的多樣性回搜及獨立庫存上限。完整 native／Session／solver、sanitizer、iPhoneOS／簽章、瀏覽器與 Simulator UI 通過；真機路徑品質與時序待驗。[CI #288](https://github.com/hugotang/padcheaper/actions/runs/49104019809) · [版本說明](docs/release-0.5.96.md) · [驗證收據](research/verification-0.5.96.json)

前次交付 **0.5.95-orbs**。修正妖精王缺八連的補技判定、首消四心求路和共用 solver 的珠量／相位判定。完整編譯測試通過，手機開技與回復效果待驗。[CI #285](https://github.com/hugotang/padcheaper/actions/runs/48357483758) · [版本說明](docs/release-0.5.95.md) · [驗證收據](research/verification-0.5.95.json)

前次交付 **0.5.94-orbs**：4P 低血量三心與普通心群回復、ダイン恰好五連／三攻擊色與 Combo 引導。Windows 及完整 macOS native／Session／solver／sanitizer／iPhoneOS／簽章、瀏覽器與四輪 UI 通過；手機選路及 HP 效果待驗。[CI #282](https://github.com/hugotang/padcheaper/actions/runs/48252723491) · [版本說明](docs/release-0.5.94.md) · [驗證收據](research/verification-0.5.94.json)

前次交付 **0.5.93-orbs**：4P 長連珠橫排／方形偏好、形狀診斷與復活耗時停止。Windows 與完整 macOS native／Session／solver／sanitizer／iPhoneOS／簽章、瀏覽器及四輪 UI 通過；手機形狀與停止行為待驗。[CI #276](https://github.com/hugotang/padcheaper/actions/runs/48027238625) · [版本說明](docs/release-0.5.93.md) · [驗證收據](research/verification-0.5.93.json)

前次交付 **0.5.92-orbs**：4P 選員權重、首消 Combo、低血量回血技與四心偏好。Windows 與完整 macOS native／Session／solver／sanitizer／iPhoneOS／簽章、瀏覽器及四輪 UI 通過；手機回血與四心待驗。[CI #274](https://github.com/hugotang/padcheaper/actions/runs/47998088049) · [版本說明](docs/release-0.5.92.md) · [驗證收據](research/verification-0.5.92.json)

前次交付 **0.5.91-orbs**：4P 首次開技、兩盤間復活、普通轉色補救與 schema9 診斷。Windows 與完整 macOS native／Session／solver／sanitizer／iPhoneOS／簽章、瀏覽器及四輪 UI 通過；手機技能與復活仍待驗。[CI #272](https://github.com/hugotang/padcheaper/actions/runs/47985709225) · [版本說明](docs/release-0.5.91.md) · [驗證收據](research/verification-0.5.91.json)

前次交付 **0.5.90-orbs**：4P Combo 複合技補救、原生復活接續與 schema8 診斷。Windows 與完整 macOS 非 UI／4P／solver／sanitizer／iPhoneOS／簽章、瀏覽器及四輪 UI 通過；手機技能及復活效果待驗。[CI #269](https://github.com/hugotang/padcheaper/actions/runs/47814928184) · [版本說明](docs/release-0.5.90.md) · [驗證收據](research/verification-0.5.90.json)

前次交付 **0.5.89-orbs**：4P 首盤動畫等待、重新讀盤交接、隊長相容選員與 schema7 診斷。Windows 與完整 macOS 非 UI／4P／solver／sanitizer／iPhoneOS／簽章、瀏覽器及四輪 UI 均通過；真機首盤自動出手、同步與完整一場仍待驗。[CI #267](https://github.com/hugotang/padcheaper/actions/runs/47790729643) · [版本說明](docs/release-0.5.89.md) · [驗證收據](research/verification-0.5.89.json)

前次交付 **0.5.88-orbs**：4P 選員 OK／確認、轉色補救與攻擊／高 Combo 備案。Windows 與完整 macOS 非 UI／4P／solver／sanitizer／iPhoneOS／簽章、瀏覽器及四輪 UI 均通過；真機轉色回報、同步與完整一場仍待驗。[CI #265](https://github.com/hugotang/padcheaper/actions/runs/47770168903) · [版本說明](docs/release-0.5.88.md) · [驗證收據](research/verification-0.5.88.json)

前次交付 **0.5.87-orbs**：修正 4P 固定隊長與額外技能來源混淆、大廳誤拒，新增停止記錄保留及詳細讀取階段。Windows 與完整 macOS 非 UI／4P／solver／sanitizer／iPhoneOS／簽章通過；UI 刻意省略，真機首次選員與完整一場仍待驗。[CI #263](https://github.com/hugotang/padcheaper/actions/runs/47750537626) · [版本說明](docs/release-0.5.87.md) · [驗證收據](research/verification-0.5.87.json)

前次交付 **0.5.86-orbs**：4P 三批選員／HOLD、隊長與技能覺醒評分、host 開始、首盤逾時與首消 Combo 摘要修正。Windows 與完整 macOS 非 UI／solver／sanitizer／iPhoneOS／簽章通過；UI 套件刻意省略，真機仍待驗。[CI #262](https://github.com/hugotang/padcheaper/actions/runs/47630798082) · [版本說明](docs/release-0.5.86.md) · [驗證收據](research/verification-0.5.86.json)

前次交付 **0.5.85-orbs**：實際有效達人多色、一般盤內堆疊、智慧單次保留必要目標及 4P 選人過場修正。完整非 UI／solver／sanitizer／iPhoneOS／簽章、瀏覽器與四輪 UI 通過；真機仍待驗。[CI #261](https://github.com/hugotang/padcheaper/actions/runs/47617511815) · [版本說明](docs/release-0.5.85.md) · [驗證收據](research/verification-0.5.85.json)

來源版本與功能描述以 [release.json](release.json) 為準；各版變更、驗證與交付紀錄見 [CHANGELOG](CHANGELOG.md)，待驗證的改動見 [開發紀錄](docs/development.md)。

前次交付的 **0.5.84-orbs** 新增預設關閉的盤內疊珠形狀策略設定，並修正 4P loading／隨機隊長動畫誤停。完整非 UI／原生／Session／solver、ASan／UBSan、iPhoneOS arm64／簽章、瀏覽器與四輪 GUI 通過。原三方塊盤仍未解出，真機消除及完整一場待驗。[CI #258](https://github.com/hugotang/padcheaper/actions/runs/47536206738) · [版本說明](docs/release-0.5.84.md) · [驗證收據](research/verification-0.5.84.json)

前次交付的 **0.5.81-orbs** 加入預設關閉的必要解除技冷卻耐久、逐隊員首消輸出估值、本機 3／4 人及 ThreeSolo 手動智慧單次，並修正純 Combo 前沿未進入回溯。完整非 UI、ASan／UBSan、iPhoneOS arm64／簽章、瀏覽器及四輪 GUI 通過。記錄的 4P 八 Combo 盤仍只找到 7 Combo，保持停止；多人同步、實際傷害與操作耗時待真機。[CI #252](https://github.com/hugotang/padcheaper/actions/runs/47492266313) · [版本說明](docs/release-0.5.81.md) · [驗證收據](research/verification-0.5.81.json)

前次交付的 **0.5.80-orbs** 加入可選的單人智慧轉一次、四鍵浮動快捷列、原生屬性框與圖鑑星數，以及隊伍載入提示／延後試算。普通搜尋保留候選並提供離線診斷回放。完整非 UI、ASan／UBSan、iPhoneOS arm64 編譯與簽章、瀏覽器及四輪原生 GUI 已通過。iPhone XS／iOS 16.6 的載入耗時及實際遊戲效果待驗。[CI #249](https://github.com/hugotang/padcheaper/actions/runs/47301286281) · [版本說明](docs/release-0.5.80.md) · [驗證收據](research/verification-0.5.80.json)

前次交付的 **0.5.79-orbs** 在一般單人 Auto 優先求雙隊長進攻兼開盾。攻守衝突時，以當回合可確認的敵傷上限和首消後的 HP 判斷能否無盾進攻，其餘情況改求最低開盾盤。九份內建模板、單人 Auto、求解器及 iPhoneOS arm64 編譯與簽章已通過測試。手機上的減傷與回血待驗。[版本說明](docs/release-0.5.79.md) · [驗證收據](research/verification-0.5.79.json)

前次交付的 **0.5.78-orbs** 在一般單人 Auto 中加入共用隊長條件、不可消四連回復與首批回血估值，也改善 Coral B15 六色四消搜尋。完整非 UI 回歸、ASan／UBSan、iPhoneOS 建置與簽章已通過。瀏覽器與模擬器 UI 略過，手機待驗。[版本說明](docs/release-0.5.78.md) · [驗證收據](research/verification-0.5.78.json)

前次交付 **0.5.77-orbs**：共用武裝回復回合依雙隊長條件選 L，受傷時安排心四或一般心連消。[CI #228](https://github.com/hugotang/padcheaper/actions/runs/46616843121) 完整非 UI／sanitizer、iPhoneOS／簽章、瀏覽器及四輪 GUI 通過；手機待驗。見 [版本說明](docs/release-0.5.77.md)及 [收據](research/verification-0.5.77.json)。

前次交付 **0.5.76-orbs**：Special 子關卡清單可選推進起點，或選固定關卡與有限次數周回。[CI #226](https://github.com/hugotang/padcheaper/actions/runs/46593862986) 完整非 UI、sanitizer、iPhoneOS 編譯／簽章及 Stage 專項 UI 通過；瀏覽器／完整 GUI 矩陣略過，手機待驗。操作及驗證範圍見 [版本說明](docs/release-0.5.76.md)及 [收據](research/verification-0.5.76.json)。

前次交付 **0.5.73-orbs**：停止後手動過層續跑、雙轉轉光L搜尋與特殊等級首次入場套隊。[CI 219](https://github.com/hugotang/padcheaper/actions/runs/46266922646)完整非UI、sanitizer、iPhoneOS／簽章及Stage專項UI通過，瀏覽器／完整GUI矩陣略過，手機待驗；見 [版本說明](docs/release-0.5.73.md)。

前次交付 **0.5.72-orbs** 已通過 [CI 217](https://github.com/hugotang/padcheaper/actions/runs/46256035550) 完整非UI、sanitizer、iPhoneOS編譯與簽章：內建Stage光L快速搜尋與EXP／稀有蛋長按。瀏覽器與GUI略過，手機待驗；詳見 [版本說明](docs/release-0.5.72.md)。Stage5-2-5解吸收冷卻空檔仍待處理，不能當作已修復。

前次交付 **0.5.71-orbs** 已通過 [CI 216](https://github.com/hugotang/padcheaper/actions/runs/46241968731) 完整編譯測試與四輪GUI：新增浮動推進面板，結算保留進化素材及可堆疊怪物，Stage內建隊伍補六個技能延遲耐性。對應日服 PAD **23.6.1／107553**、arm64。本輪完整非UI、sanitizer、iPhoneOS／簽章、瀏覽器及四輪GUI均通過；手機待驗。見 [版本說明](docs/release-0.5.71.md)及 [開發紀錄](docs/development.md)。

[未通關推進](docs/stage-progression.md)可從 Stage／普通／技術總清單啟動，完成目前篩選內的未 Clear 地下城；從子關卡清單啟動則只完成該地下城。使用已儲存隊伍時，開啟戰鬥隊員替換及入場自動套隊，每關確認成功後才啟動適用策略與開場。

`0.5.18-orbs` 支援單人 6×5／7×6／5×4、求路品質、形狀與部分隊長盤面條件，以及「開始連續轉珠」和可設定技能規則；保留記憶體讀盤、逐步預覽與「執行一次／停止」。另有隊伍／關卡策略、技能輪替、HP／異常自救、必要技能確認與預設關閉的低血心珠目標；條件未完整達成時停止轉珠。用法見 [自動轉珠](docs/auto-orbs.md)、[連續／技能規則](docs/orb-automation.md)、[策略](docs/orb-strategies.md)、[HP 自救](docs/orb-survival.md) 及 [低血心珠](docs/orb-recovery.md)。編譯與自動測試結果見 [驗證記錄](docs/development.md)，新增功能仍需真機驗收。

同一份 dylib 保留 **Dopamine rootless 與 LiveContainer** 兩種載入方式。使用者確認兩者目前都能使用；本次改盤與 BGM 修正共用同一套原生讀取及 frame hook，載入說明分列於下方。

浮動「轉珠」按鈕預設收合；點一下展開膠囊列「轉一次／自動／推進／⚙ 設定／⌄ 收合」，再點一下收合。執行中轉珠按鈕與「自動」位置都顯示「停止」，一點即停；設定只從 ⚙ 進入。快捷操作沿用目前設定；8 人可明確啟動本場 Auto，3／4 人每次點擊轉一次。新增不含編隊指令的關卡腳本相容檢查，演出不再一律阻擋套隊；暫時無法確認參數來源時保留剩餘還原排程，還原先停止自動轉珠。詳見 [腳本套隊與還原](docs/scripted-team-restore.md)。

保留手機編隊六人總覽、角色編輯面板、上一格／下一格、本體／武裝切換、整格交換／複製、撤銷及最近使用角色。滿級／滿技顯示實際數字，保留雙指縮放。

儲存成功必須收到原生檔案寫入確認；失敗保留草稿及編輯視窗，不變更下次入場隊伍。「本場已套用」核對實際接受的本體、武裝及培養設定，不會因切換隊伍庫而沿用另一份配方的標記。詳見 [編隊及狀態說明](docs/formation.md)。

本版延續 `0.4.5-solo` 的**多人戰鬥寫入限制**。使用者回報 0.4.4 的隊伍只在本機顯示替換，其他玩家仍見原隊伍、數值未如預期重建，並發生斷線。先前本機替換／函式替身測試不足以證明多人可用，現已撤回多人套隊與同步後補回。斷線的確切服務端原因尚未確認，依據見 [多人限制](docs/three-player-entry.md)。

單人套隊、初始 SB、入場目前 HP 初始化與原生隊伍刷新保留。使用者已確認 0.4.1 的單人入場套隊及 SB 成功；新版 HP、實際技能效果及結算仍需真機核對。用法見 [六人編隊](docs/formation.md)，數值及時機邊界見 [入場數值核對](docs/entry-derived-state.md)。

所有非零 multi 及 mode 7／10／11 均拒絕戰鬥套用、變身、還原、SB／HP 寫入及計時干預。舊設定中的 `allowAllMulti: true` 也不能解除限制。一旦偵測多人，本場保持停用，直到確認離開戰鬥。多人診斷只讀取記憶體中的基本狀態，不呼叫原生 bank getter 或 digest。更新時完整關閉遊戲，再替換舊 dylib。

## GitHub Actions

iOS 已採用手動建置流程：推送及 PR 不會啟動 [.github/workflows/ios-dylib.yml](../.github/workflows/ios-dylib.yml)。收到使用者「編譯測試」指示後，在 Actions 選擇 **Build iOS LiveContainer dylib → Run workflow**，選取要驗證的分支；也可使用 `gh workflow run ios-dylib.yml --ref <branch>`。

UI 檢查可依實際改動選擇 `ui_tests=full`（預設）、`stage`（Stage 區段）或 `none`（無 UI 影響）；編譯／原生回歸仍執行，略過項目明確記錄。CLI 例如 `gh workflow run ios-dylib.yml --ref <branch> -f ui_tests=none`。

重現本版完整測試時選 `exp/rust-ios`、`solver_only=false`、`rust_shadow=true` 及 `ui_tests=full`。Rust 對照預設關閉。開啟後，macOS 的比對與 Session 測試及 iPhoneOS dylib 會連入 Rust 靜態庫。模擬器的介面測試使用標準 C++ 求路器。

建置產物為 `PADCheaper-iOS-arm64-<run number>`，開啟 Rust 對照時名稱加上 `-rust-shadow`。包內提供下列檔案。

- PADCheaper.dylib
- config.example.json
- SHA256SUMS、build-info.json
- 本文件、formation.md、feasibility.md、runtime.md、device-testing.md、monster-replacement.md、badge-timer.md、team-presets.md、target.json、battle-target.json、LICENSE
- 各版說明及經整理的研究證據；程式與案例連結指向實際建置的 Git commit，原始私人 log 不納包。

workflow 執行真正的 arm64 iPhoneOS 編譯，並檢查隊伍 JSON、LiveContainer 原始 Bundle ID、設定格式、儲存交易狀態及 iOS 模擬器 GUI。模擬器檢查會載入相同 runtime，驗證校驗失敗時 GUI 仍顯示、設定開關儲存、API 套用、觸控穿透及橫向畫面；另外檢查這份 PAD 使用的舊式 AppDelegate 視窗及 LiveContainer 改寫 Bundle ID 的模式。`PADCheaper-GUI-probe-<run number>` artifact 包含檢查報告和畫面。2026-10-27 使用者回報 `0.2.0-gui` 在 iOS 27／自訂 LiveContainer 無 JIT 下 GUI 正常、Skin／BGM 已生效；CI 不替代儲存／重啟等真機驗證，詳見 [真機測試記錄](docs/device-testing.md)。

## 本機建置

macOS 安裝完整 Xcode 並選取其 Command Line Tools 後，在 repo 根目錄執行：

```bash
bash ios/test.sh
bash ios/build.sh
```

本機啟用 Rust 對照時，使用 Rust 1.77 以上，先執行 `rustup target add aarch64-apple-ios`，再分別用 `PH_ORB_RUST_SHADOW=1 bash ios/test.sh` 和 `PH_ORB_RUST_SHADOW=1 bash ios/build.sh`。

輸出在 build/ios/。預設最低 iOS 15.0，只生成 arm64 slice；無需 Theos、Substrate、JIT、第三方 Hook framework 或 GitHub secrets。

## Dopamine rootless 安裝

完整關閉 PAD，再透過目前已使用的 rootless 注入方式替換 PADCheaper.dylib，避免同時載入多份版本。保留遊戲資料與既有 config，重新啟動後確認面板版本。0.5.24 的 B5 兩技優先與 B6 條件式準備需 [重新匯入活動 JSON](templates/eight-player-thanks-2026/README.md)，開啟攻略開關並儲存；舊 JSON 保留原有策略。

## LiveContainer 安裝

1. 完整關閉 PAD，移除舊版或重複的 PADCheaper.dylib。保留 guest 容器內原有 config.json、隊伍庫及帳號檔；更新只替換 dylib，不用範例設定覆蓋舊設定。
2. 在 LiveContainer 的 Tweaks 畫面按 **＋ → Add Tweak**，選擇新下載的 PADCheaper.dylib。若放入子資料夾，須在 PAD 的 app 設定中選取相同 Tweak Folder；dylib 直接放在該資料夾內，方便 LiveContainer 簽署。
3. 確認未啟用 `dontInjectTweakLoader`，dylib／資料夾名稱沒有 `.disabled`，並由 LiveContainer 使用有效憑證重新簽署 tweaks。CI 的 ad-hoc 簽章不是 iPhone 裝置簽章。
4. 啟動 PAD，在遊戲視窗出現後應看到 **PC** 浮動按鈕；可拖動至左右邊緣，閒置點一下展開快捷列，再點 PC 開設定，按 × 關閉面板。按鈕／面板外的觸控會穿透，遊戲維持 key window。
5. 面板標頭應顯示新交付包 `release.json` 的版本號，載入、功能及儲存狀態每秒更新；策略草稿的攻略開關須按「儲存並選用」。編隊與清單輸入期間使用可輸入的視窗，儲存並關閉後返回原遊戲視窗。

浮動按鈕的含義：

| 狀態 | 含義 |
|---|---|
| 藍色 PC | dylib／GUI 已載入，功能關閉或尚未選擇 |
| 黃色 PC | 初始化或等待登入、API、遊戲資源表等條件；點開查看原因 |
| 綠色 PC | 至少一項功能通過啟用條件；面板會標明個別功能及部分啟用狀態 |
| 紅色「錯誤」 | dylib 已載入，但遊戲校驗、hook 或儲存失敗；仍可複製診斷 |
| 紅色「停止自動／停止轉珠」 | 點擊立即取消自動流程；求路、技能動畫及等待回合也可停止 |
| 沒有 PC 按鈕 | 載入或視窗顯示未完成；不能只憑此判定是哪一步失敗 |

已支援 LiveContainer `doUseLCBundleId` 模式：從 `LCAppInfo.plist` 的 `LCOrignalBundleIdentifier` 識別原始 ID，版本／build／UUID／程式校驗仍需匹配。GUI 與設定檔會在識別出 PAD guest 後、精確校驗之前建立。

資料目錄是 **遊戲 guest 容器內**的 `Library/Application Support/PADHelper/`，不是 LiveContainer 本身的外層 HOME。

## 設定與功能

首次啟動會建立 config.json。預設值見 [config.example.json](config.example.json)，所有寫入關閉；可直接用面板設定。

1. 保持診斷模式，在遊戲內儲存一次隊伍，讓面板偵測 API。
2. 閒置點 PC 展開，再點 PC 開設定，按 **套用偵測到的 API**；只儲存 host／path，不記錄 sid、key 或完整 query。
3. 開啟 **功能總開關** 和要使用的 **Skin／BGM／隊伍徽章**。面板會顯示「已套用」、有效徽章數量或尚在等待的原因。
4. 要測試背景計時修正，可另外開啟該開關；它不依賴 Skin／BGM 的 API 設定。

PC 面板的「單人入口設定」可修改 mode／source 的全部允許開關及整數清單；多人套隊／技能／連續／計時寫入不能由設定開啟；轉一次須符合獨立的本機窗口條件。這些選項與功能開關共用 config.json，儲存後每秒重新讀取。也可手動編輯 `battle`、`experimentalWrites`、`features`、`apiHosts`／`apiPaths`。無效設定會停用修改並顯示錯誤，切換開關可重新儲存有效設定。

皮膚／BGM／徽章寫入同時要求 target 校驗、frame／network hook、已觀察的主執行緒 frame、成功登入解析及可用本地儲存。若登入早於 hooks 安裝，重新啟動遊戲以重新觀察登入；不要單純把非零 pid 當成登入完成。

本地選擇保存於 account-<pid>.json。上傳只修改 save_decks 的 decksb／decksbs，將已啟用的皮膚／BGM／徽章欄位設為 0；原生解析完成且交易、帳號、隊伍匹配後，才回蓋本地選擇。徽章只啟用已載入、參數完整且相依鏈有效的 ID；不改參數表，無效或保留條目維持停用。回蓋按各 bank 內的隊伍索引重新編碼。

`0.2.1-gui` 面板另顯示本機保存、伺服器接受及最後回蓋結果，與「功能已啟用」分開。伺服器接受只計算已改寫的 save_decks、HTTP 200 且 JSON res=0；原生解析成功及同一交易仍是回蓋條件。新儲存取消舊回蓋，改回預設時可顯示「此請求無需預設化」。計數每次啟動歸零。下一步按 [儲存與重啟測試](docs/device-testing.md) 驗收。

**戰鬥換怪：** 開啟總開關及「戰鬥隊員替換」，再點「編輯六人隊伍」。每格有本體與武裝，預設本體滿級／普通覺醒全開／+891、武裝 Lv.99／滿覺醒／+297／SLv.1；實際上限按角色資料檢查。隊伍庫提供新增、另存、切換和刪除，最多保存 64 隊。手動「套用本格／整隊」每 frame 操作一名，失敗時停止其餘位置，已成功位置仍可還原。面板原有快速本體替換區已移除。

**入場自動套隊：** 在地下城外先選取並儲存隊伍，開啟「入場自動套用隊伍」。下次新入場會在開場動畫、敵人先制前一次套用選定隊伍，按新隊伍的普通／超／武裝覺醒、潛覺、徽章與關卡規則重算原生 SB。手動替換保留現有充能；中途開啟、續關及切樓層不會補發 SB。新設定 `battle.autoApplyTeam` 預設 false。

隊伍庫與策略一起保存在 config.json；舊 formations.json／formation.json 會在首次儲存時遷入，之後只作相容備份，目前選隊以 config.json 為準。單人參數租用會追蹤隊長交換與原生變身；多人不保留待套用或待還原的隊員。最多同時保留六名替換紀錄，還原保留目前技能充能並依角色上限裁切。戰鬥紀錄僅在目前程序／地下城有效；離開地下城、帳號改變或資料來源被接管後停止舊紀錄。新角色技能及效果需遊戲資源；單人自動 SB 已有使用者成功回報，其他技能效果及通關結算仍待真機驗證。

**計時控制：** 「背景計時修正」限一般單人、明確設有倒數上限的關卡。自動路徑只處理旗標，不跳轉 phase；若已出現計時退出彈窗，「手動關閉計時退出彈窗」才會可按。操作綁定目前地下城及該彈窗，3 秒逾時或狀態改變即取消。此按鈕會選擇返回操作階段的路徑；實際倒數、切樓層與結算仍待真機驗證。

## 診斷

面板的 **重新檢查** 可重試遊戲／hook 及儲存檢查，不會重複 hook 已成功的方法。**複製診斷** 包含版本、Bundle ID、校驗原因、hook／登入狀態、API host／path、設定路徑、當前隊員圖鑑 ID、技能充能及操作次數，不包含帳號 ID、query、憑證或入場 hash。

若仍沒有 PC 按鈕，先在遊戲 guest 容器查看 `Library/Application Support/PADHelper/status.json`。新版即使精確校驗失敗也會寫入狀態；`loaded` 和 `overlayVisible` 分別表示 runtime 已初始化及浮動視窗已顯示。若檔案也不存在，在 LiveContainer 日誌搜尋 `[PADCheaper] dylib 0.5.24-orbs constructor loaded` 及 `Loaded tweak`／`Failed to load tweaks`，確認實際載入的是新版、所選 Tweak Folder 和簽署狀態。

完成選擇／上傳測試前請先閱讀 [原型限制](docs/runtime.md)。關閉功能或移除 dylib 後，伺服器仍保留已上傳的預設值，本地選擇需依賴本地檔；此原型不宣稱所有網路 action 都已預設化。
