# OBS Hardware Monitor — 需求規格書

- 專案：AghDoo/obs-hardware-monitor
- 文件狀態：Draft 0.1
- 文件目的：作為後續 Codex 開發、測試與驗收的主要需求依據
- 目前階段：需求定義；尚未開始實作

## 1. 專案目標

開發一個供 Windows 版 OBS Studio 使用的原生 Plugin，在 OBS 主視窗底部既有的狀態列中即時顯示硬體使用狀況，協助直播及錄影時判斷 CPU、GPU 運算引擎與顯示記憶體是否成為效能瓶頸。

本專案的核心原則是「低負載、低干擾、直接整合 OBS」。

### 主要目標

1. 在 OBS 原有底部狀態列增加硬體監控資訊。
2. 顯示 CPU 使用率、GPU 整體及各運算引擎使用率、GPU 專用顯示記憶體（VRAM）占用。
3. 支援多 GPU 與混合顯示架構，能辨識並選擇指定 GPU。
4. 以 Windows 內建效能資料來源為優先，避免綁定 NVIDIA 單一廠牌。
5. 監控程序本身必須維持極低 CPU 負載，不參與 OBS 的影像擷取、轉換、補幀、編碼或輸出流程。

### 不在本專案範圍

- 不建立 OBS Dock 或獨立常駐視窗作為主要介面。
- 不將監控資訊疊加到直播、錄影或 OBS 畫面輸出。
- 不處理影像補幀、Optical Flow、Lossless Scaling 或影像轉換。
- 不控制 GPU 超頻、風扇、電壓、功耗或電源設定。
- 不要求安裝常駐外部服務、PowerShell 腳本、額外核心驅動或管理員權限。

## 2. 目標平台與使用情境

### 初期目標

- 作業系統：Windows 10 / Windows 11 x64。
- 主程式：OBS Studio。
- Plugin 架構：沿用 OBS 官方 obs-plugintemplate。
- 初期以 Windows 原生硬體監控為主；其他平台不列入 MVP 驗收範圍。
- 不應將程式寫死為 GTX 1060 或 NVIDIA 專用；應保留 Intel、NVIDIA、AMD GPU 的通用支援能力。

### 代表性使用情境

使用者可能在筆記型電腦或桌上型電腦上使用 OBS，系統可能同時具有 Intel 內顯與 NVIDIA 獨顯。使用者需要在直播時確認：

- CPU 是否已經成為瓶頸。
- GPU 的 3D、Copy、Video Encode、Video Decode 或 Compute 引擎是否繁忙。
- 顯示卡專用 VRAM 是否接近容量上限。
- OBS 實際使用的 GPU 是否為預期的顯示卡。

## 3. 使用者介面需求

### 3.1 OBS 底部狀態列整合（最高優先）

- 監控資訊必須出現在 OBS 主視窗既有的底部狀態列。
- 使用 Qt 狀態列的永久元件（permanent widget）方式整合，避免覆蓋 OBS 原本的 CPU、FPS、串流及錄影資訊。
- 元件應以緊湊的文字與分隔符呈現，不應大幅增加狀態列高度。
- 使用者關閉 OBS 狀態列時，Plugin 元件應一併隱藏；重新顯示狀態列後不得遺失或重複建立元件。
- 不得將 Dock 當作替代方案。若特定 OBS 版本無法安全整合狀態列，應記錄原因並回報，不可自行改成 Dock。

### 3.2 建議顯示內容

狀態列範例：

    CPU 12% | GPU 3D 46% | ENC 31% | DEC 0% | VRAM 3.4 / 6.0 GB

實際欄位應可依可用寬度與使用者設定調整。

| 指標 | MVP 要求 | 說明 |
|---|---|---|
| CPU 使用率 | 必須 | 全系統總使用率，百分比 |
| GPU 整體使用率 | 必須 | 以該 GPU 最繁忙的引擎作為整體代表值，不可直接把不同引擎百分比相加 |
| GPU 3D | 必須 | 3D 引擎使用率 |
| GPU Copy | 必須 | Copy 引擎使用率；資料不存在時隱藏或顯示 N/A |
| GPU Video Encode | 必須 | 編碼引擎使用率 |
| GPU Video Decode | 必須 | 解碼引擎使用率 |
| GPU Compute | 建議 | 系統有提供時顯示 |
| Dedicated VRAM | 必須 | 顯示已使用量 / 專用顯示記憶體容量 |
| Shared GPU Memory | 後續可選 | 與 Dedicated VRAM 分開顯示，不可混稱為 VRAM |
| 溫度、風扇、時脈、功耗 | Phase 2 | 依硬體及感測資料來源支援程度提供 |

### 3.3 詳細資訊與設定

- Tooltip 可顯示完整 GPU 名稱、各引擎使用率、VRAM 使用量與資料來源狀態。
- 應提供 GPU 選擇設定，至少包含 Auto 與可辨識的實體 GPU 清單。
- 使用者應可選擇要顯示哪些指標，避免狀態列過度擁擠。
- 更新間隔預設為 1 秒；可評估提供 0.5 / 1 / 2 / 5 秒選項。
- 設定入口可放在 OBS Tools 選單，開啟一般設定對話框即可；不得因此建立常駐 Dock。
- 元件需配合 OBS 深色／淺色主題、Windows DPI 縮放及視窗寬度變化。
- 資料不可用時應顯示 N/A、— 或隱藏該欄位，不得將讀取失敗誤報為 0%。

## 4. 硬體資料來源與計算方式

### 4.1 CPU

- 優先使用 Windows Performance Data Helper（PDH）效能計數器取得全系統 CPU 使用率。
- 不應為了顯示 CPU 使用率而另外啟動外部程序。
- 每核心使用率可列為後續功能，不是 MVP 必要項目。

### 4.2 GPU 整體與各運算引擎

優先使用 Windows WDDM GPU 效能計數器：

- GPU Engine：Utilization Percentage
- 典型路徑：GPU Engine(*)\\Utilization Percentage

需求：

1. 取得每個 GPU Adapter 的引擎使用率。
2. 解析效能計數器 Instance Name 中的 Adapter LUID、Physical Adapter、Engine 與 Engine Type 等識別資訊。
3. 將同一實體 GPU、同一實體引擎的資料正確歸組，避免把不同引擎的百分比相加。
4. 盡可能呈現 3D、Copy、VideoEncode、VideoDecode、Compute 等引擎類型。
5. GPU 整體使用率以該 GPU 最繁忙的引擎作為代表值；各引擎仍須分開顯示。
6. 引擎類型或計數器因 GPU、驅動程式或 Windows 版本而不存在時，應優雅降級，不可讓 Plugin 載入失敗。

### 4.3 VRAM

優先使用 Windows GPU Adapter Memory 效能計數器取得系統層級的顯示記憶體使用量：

- GPU Adapter Memory：Dedicated Usage
- 可選：GPU Adapter Memory：Shared Usage

GPU Adapter 的名稱及專用記憶體容量可透過 DXGI Adapter enumeration 取得，並以 Adapter LUID 對應 PDH 資料。

**重要資料語意：**

- 狀態列的 VRAM 使用量應優先代表整張 GPU 的系統層級 Dedicated VRAM 使用量，而不是只有 OBS Plugin 自己的程序用量。
- Dedicated 與 Shared GPU Memory 必須分開呈現。
- IDXGIAdapter3::QueryVideoMemoryInfo 回報的是目前程序的視訊記憶體使用量與 OS 配置預算，不應直接拿它冒充整張 GPU 的系統總 VRAM 使用量。
- 若後續要顯示 OBS 程序本身的 VRAM，可另外評估 GPU Process Memory 計數器，並明確標示為 OBS Process Usage。

### 4.4 GPU Adapter 與多 GPU

- 使用 DXGI 列舉系統中的 GPU Adapter。
- 以 Adapter LUID 將 DXGI Adapter 與 GPU 效能計數器對應。
- 不得只依裝置名稱、顯示順序或猜測進行對應。
- 支援 Intel 內顯 + NVIDIA 獨顯等混合顯示架構。
- 使用者可以手動指定要監控的 GPU；Auto 模式必須有可解釋的選擇規則，並在 Tooltip 或設定頁顯示目前選中的 GPU 名稱。
- Adapter 清單應能因裝置啟用／停用、驅動程式重設或外接 GPU 變動而重新整理。

### 4.5 溫度與其他硬體感測器（Phase 2）

CPU / GPU 溫度、風扇轉速、時脈與功耗沒有一套適用所有硬體的通用 Windows API。

因此：

- MVP 不應為了感測器而引入大型或不穩定的外部依賴。
- 後續可評估 NVIDIA NVAPI、AMD / Intel 對應介面，或 LibreHardwareMonitor 等感測資料來源。
- 感測器應採可插拔 Provider 架構，無法取得某項感測資料時不影響其他監控功能。
- 不得默默要求使用者安裝常駐服務、核心驅動或管理員權限。
- 若某種感測器方案需要額外執行環境、服務或授權，必須先評估安裝成本、相容性、資源占用與散布限制，再決定是否採用。

## 5. 技術架構要求

### 5.1 OBS Plugin

- 沿用目前 Repository 的 OBS 官方 Plugin Template、CMake、CI 與建置流程。
- 目前模板的 ENABLE_FRONTEND_API 與 ENABLE_QT 預設為 OFF；實作狀態列 UI 時需評估並啟用相應選項。
- 透過 obs-frontend-api 取得 OBS 主視窗，再使用 Qt Widgets 與 QMainWindow / QStatusBar 整合。
- OBS 官方 Frontend API 提供 obs_frontend_get_main_window()，可取得 QMainWindow 指標；但目前沒有專用的公開 API 可直接註冊 Status Bar Widget。
- 因此，狀態列整合屬於 Qt UI 整合方式，並非 OBS 明確承諾的 Status Bar Plugin Extension Point。必須將此部分隔離成獨立模組，降低 OBS UI 結構變動造成的影響。
- 不得依賴 OBS 私有 C++ 類別、私有標頭或直接修改 OBS 本體。
- 不得使用 obs_frontend_add_dock_by_id() 或 obs_frontend_add_custom_qdock() 作為主要介面。

### 5.2 資料收集與 UI 執行緒

- 硬體資料收集與 Qt UI 更新應分離。
- PDH / DXGI 查詢不得阻塞 OBS UI 主執行緒。
- 背景收集執行緒負責更新資料快照；Qt UI 執行緒只負責讀取快照與更新文字。
- 預設每秒更新一次，不可依 OBS 每一個影格更新硬體計數器。
- PDH rate counter 需正確處理初始暖機取樣；第一筆無效資料不可直接顯示為 0%。
- GPU Engine Instance 可能隨程序啟動、結束或驅動程式重設而改變；應定期更新 Instance 清單，並在資料失效或 Adapter 清單改變時重建查詢。
- 讀取失敗、權限不足、計數器不存在或驅動程式重設時，應保留 Plugin 正常運作並顯示資料不可用狀態。

### 5.3 依賴與權限

- 優先使用 Windows 內建 PDH、DXGI 及必要的 Windows API。
- 不應呼叫 PowerShell、nvidia-smi 或其他外部命令列程序作為正常資料收集流程。
- 不要求系統管理員權限。
- 不新增不必要的常駐服務、核心驅動或背景 Agent。
- 不傳送硬體資訊、程序資訊或使用者資料至外部服務。

## 6. 效能要求

本 Plugin 的目的就是觀察 OBS 與硬體負載，因此不能因監控本身造成明顯額外負載。

### 設計原則

- 不建立 D3D / OpenGL 渲染管線，不建立額外 GPU Texture，不進行畫面擷取或影像處理。
- 不使用 OBS Filter、Source 或 Scene Render callback 進行每幀監控。
- 不在 UI 主執行緒執行可能耗時的 PDH / DXGI 查詢。
- 避免每次更新都重新建立所有效能計數器。
- 只在必要時重新列舉 GPU 或重建計數器。

### 效能驗收目標

- 預設 1 秒取樣週期。
- 正常監控期間 Plugin 的平均額外 CPU 使用率目標低於 1%；此為待實測的設計目標，不是未經測試的效能保證。
- 不應產生可辨識的額外 GPU 3D 負載。
- 不得造成 OBS UI 卡頓、直播掉幀或錄影異常。
- 必須在 OBS 閒置、直播及錄影等情境進行實測，記錄 Plugin 自身 CPU / 記憶體占用。

## 7. MVP 開發範圍

### 必須完成

1. Windows x64 OBS Plugin 可正常建置、載入與卸載。
2. 在 OBS 原有底部狀態列顯示監控資訊，不建立 Dock。
3. CPU 全系統使用率。
4. GPU 整體使用率。
5. GPU 3D、Copy、Video Encode、Video Decode 等可用引擎的獨立使用率。
6. GPU Dedicated VRAM 已使用量 / 總容量。
7. GPU 名稱辨識與多 GPU 選擇。
8. 預設 1 秒更新。
9. Tooltip 顯示詳細資訊。
10. 缺少資料時優雅降級，不造成 OBS 崩潰或顯示錯誤的 0%。

### 暫不列入 MVP

- CPU / GPU 溫度。
- 風扇轉速、電壓、功耗、時脈。
- OBS 單一程序 VRAM。
- 歷史曲線、圖表、資料匯出。
- 遠端監控及網路傳輸。
- 自動調整 GPU / OBS 設定。

## 8. 驗收標準

### 功能驗收

- OBS 載入 Plugin 後，底部狀態列出現硬體資訊。
- 不會新增 Dock，也不會在直播／錄影畫面中出現監控文字。
- OBS 原有 CPU、FPS、串流與錄影資訊仍可正常使用。
- CPU、GPU 引擎與 VRAM 資料能持續更新。
- GPU 顯示名稱與數值能對應正確的 Adapter。
- 在混合顯示或多 GPU 系統中可選擇正確 GPU。
- GPU 不支援的引擎或感測資料不會被錯誤顯示為 0。
- OBS 關閉、Plugin 卸載或重新載入時，不殘留 UI 元件、不重複註冊 callback、不造成崩潰。

### 相容性與穩定性驗收

- 支援 OBS 深色／淺色主題與不同 DPI 縮放。
- OBS 狀態列隱藏及重新顯示後，Plugin 元件行為正常。
- 視窗縮放時不遮蔽 OBS 既有資訊。
- Windows GPU 效能計數器不可用時，Plugin 仍可載入，並清楚呈現資料不可用狀態。
- 在閒置、直播、錄影情境下進行負載測試，確認不造成明顯效能影響。

## 9. 建議實作順序

1. **技術驗證**：先做最小 PoC，確認能從 OBS 主視窗安全取得 QStatusBar，並新增、更新、移除一個測試 QLabel；不得改用 Dock。
2. **資料來源驗證**：以 Windows PDH 取得 CPU、GPU Engine、GPU Adapter Memory，確認 Adapter LUID 與 DXGI Adapter 對應正確。
3. **MVP 整合**：完成資料收集模組、狀態列元件、GPU 選擇與 Tooltip。
4. **效能與穩定性測試**：比較 Task Manager / Performance Monitor 數值，測量 Plugin 額外負載，測試載入、卸載與多 GPU 情境。
5. **Phase 2 評估**：再決定是否加入溫度、風扇、時脈及功耗 Provider。

## 10. Codex 開發交接指示

開始實作前，先閱讀本文件及 Repository 既有 OBS Plugin Template 文件。

- 第一階段只做技術驗證與資料來源驗證，不要一開始就大幅重整模板。
- 先確認目前 Branch、Git 狀態、OBS / Qt / CMake 版本及建置環境。
- 保留官方模板既有 CI、CMake、LICENSE、README、.gitignore 與其他設定；除非有明確理由，不要刪除或重建。
- 狀態列是硬性需求；不得自行改成 Dock、獨立視窗或 OBS 畫面 Overlay。
- 優先採 Windows 原生 PDH + DXGI，避免 NVIDIA-only 實作。
- 將狀態列整合、硬體資料收集、設定與感測器 Provider 分層，避免把所有程式碼放進 plugin-main。
- 每階段完成後執行建置與必要測試，回報已驗證、未驗證及限制。
- 不要把 Phase 2 感測器功能混入 MVP，亦不要為了感測器引入未經評估的外部常駐服務。

## 11. 參考資料

- [OBS Plugin Template](https://github.com/obsproject/obs-plugintemplate)
- [OBS Studio Frontend API](https://docs.obsproject.com/reference-frontend-api)
- [OBS Frontend API Header](https://github.com/obsproject/obs-studio/blob/master/frontend/api/obs-frontend-api.h)
- [OBS Main Window UI Definition](https://github.com/obsproject/obs-studio/blob/master/frontend/forms/OBSBasic.ui)
- [OBS Basic Status Bar Implementation](https://github.com/obsproject/obs-studio/blob/master/frontend/widgets/OBSBasicStatusBar.cpp)
- [Windows GPU Collector — windows_exporter](https://github.com/prometheus-community/windows_exporter/blob/master/docs/collector.gpu.md)
- [IDXGIAdapter3::QueryVideoMemoryInfo](https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_4/nf-dxgi1_4-idxgiadapter3-queryvideomemoryinfo)
- [DXGI_QUERY_VIDEO_MEMORY_INFO](https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_4/ns-dxgi1_4-dxgi_query_video_memory_info)
- [LibreHardwareMonitor](https://github.com/LibreHardwareMonitor/LibreHardwareMonitor)
