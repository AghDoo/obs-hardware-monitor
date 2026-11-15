# OBS Hardware Monitor 需求與開發規格

- 專案為 AghDoo/obs-hardware-monitor。
- 文件版本為 Draft 0.3（2026-11-15）。
- [開發與驗收大綱](#4-開發與驗收大綱)記錄目前進度及實測結果。

## 1. 目標與顯示

Windows x64 原生 OBS 外掛，在 OBS 主視窗既有的底部狀態列顯示目前 OBS 主程序（`obs64.exe`）的實體 RAM 用量和 GPU 使用率。固定順序為 RAM 在左、GPU 在右，並沿用 CPU 與 FPS 欄位的主題分隔線。每秒取樣一次。

    RAM 680 MB │ GPU 7.0%

| 欄位 | 定義 |
|---|---|
| RAM | OBS 主程序的 Working Set，以整數 MB 顯示，1 MB 為 1,000,000 bytes。Working Set 包含目前駐留在 RAM 中的私有與共用頁面。 |
| GPU | 以 OBS 主程序的 PID 篩出各 GPU 引擎計數器，取跨 GPU 最忙的引擎，顯示至小數點後一位。 |

保留 OBS 原有的 CPU、FPS、串流和錄影資訊。監測範圍限定目前的主程序，瀏覽器等子程序另有 PID。加入的欄位限於上表。

## 2. 實作架構

| 模組 | 職責 |
|---|---|
| Plugin 入口 | 保留 OBS 官方模板與 CMake。透過 Frontend API 在 `FINISHED_LOADING` 後掛載元件，在 `EXIT` 移除元件及解除 callback。 |
| 狀態列元件 | 在 Qt UI 執行緒尋找既有 `QStatusBar`，在 FPS 之後加入兩個 `QFrame`，由 OBS 主題套用原生欄位分隔樣式。找不到原有欄位配置時，以永久元件和 Qt 垂直分隔線顯示。元件每秒讀取背景快照，並隨狀態列隱藏和顯示。 |
| Windows 程序取樣 | 使用背景執行緒持續更新 RAM 與 GPU 快照。元件銷毀時停止背景取樣並等待執行緒結束。 |

- RAM 採 `K32GetProcessMemoryInfo` 的 `WorkingSetSize`。 [Working Set](https://learn.microsoft.com/en-us/windows/win32/memory/working-set)
- GPU 以 PDH 的 `\GPU Engine(*)\Utilization Percentage` 取得各引擎樣本，使用 `PdhAddEnglishCounterW` 支援不同 Windows 語言。成功取樣後只採用有效值。同一個 PID 在不同引擎上的百分比取最大值，對應 Windows 工作管理員的程序 GPU 指標。 [PDH 取樣規則](https://learn.microsoft.com/en-us/windows/win32/perfctrs/collecting-performance-data) · [Windows 工作管理員 GPU 指標](https://devblogs.microsoft.com/directx/gpus-in-the-task-manager/#processes-tab)
- GPU 使用率須經過兩次取樣。資料未就緒或讀取失敗時，對應欄位顯示 `—`。當可讀取有效的引擎資料且 OBS 主程序沒有引擎項目，GPU 顯示 `0.0%`。
- 整個外掛使用 Windows 內建 API，在 OBS 程序內執行。取樣與 UI 更新分離，採用每秒一次的週期。

## 3. 建置與交付

首個驗證目標為 OBS Studio 33.0.1 x64 與隨附的 Qt 6.11.1。Windows CMake preset 啟用 Frontend API 與 Qt Widgets。可用 `OBS_SDK_PATH` 指定已建好的 OBS SDK，並用 `CMAKE_PREFIX_PATH` 提供對應依賴。

Windows x64 ZIP 可解壓到 OBS 安裝根目錄。重新開啟 OBS 以載入外掛。

```text
obs-plugins/64bit/obs-hardware-monitor.dll
data/obs-plugins/obs-hardware-monitor/locale/en-US.ini
data/obs-plugins/obs-hardware-monitor/locale/zh-TW.ini
```

## 4. 開發與驗收大綱

### 1. 狀態列 PoC

- [x] 確認本機 OBS 版本為 33.0.1、Qt 為 6.11.1，並核對該版本 OBS 原始碼的 `QStatusBar` 與永久元件接點。
- [x] 核對建置依賴並產出 Windows x64 測試 DLL。PE 標頭與 OBS 模組匯出符號已檢查。
- [x] 使用同版 Qt 測試標籤在沒有狀態列時略過掛載、只掛載一次、每秒更新、隱藏再顯示，以及重複移除的行為。
- [x] 在 OBS 33.0.1 既有狀態列掛上 `QLabel`，確認畫面顯示「硬體監控測試」與數字。

2026-11-14 在 Windows 10 22H2 x64 使用 CMake 3.30.5、MSVC 19.38 與 Windows SDK 10.0.20348.0 建置成功。Windows preset 可自行建置 OBS SDK，也可以透過 `OBS_SDK_PATH` 指向已建好的 SDK，並用 `CMAKE_PREFIX_PATH` 提供對應的 Qt 與 OBS 依賴。當天的可攜版 OBS 測試在載入外掛前結束。

2026-11-15 將 DLL 與語系檔部署至本機 OBS 安裝目錄。OBS 33.0.1 x64 記錄檔確認外掛載入成功且測試標籤已掛載。使用者確認狀態列顯示「硬體監控測試」與數字。

### 2. OBS 程序取樣與整合

- [x] 建置含 RAM 與 GPU 取樣的測試 DLL，驗證 GPU 計數器在暖機後能取得目前程序的資料，並將 RAM 比例和 Windows API 讀值對照。
- [x] 在本機 OBS 33.0.1 確認左側顯示 RAM 百分比、右側顯示 GPU 百分比，且 GPU 讀值持續更新。
- [x] 更新分隔線後，確認 FPS、RAM、GPU 都在 OBS 原生狀態列的同一排欄位中，並依序掛載。
- [x] 改用整數 MB 並移除 RAM 欄位的 OBS 前綴後，確認實機顯示 `RAM 682 MB`，與同一程序的 Working Set 讀值 681,771,008 bytes 相符。
- [ ] 開關狀態列與縮窄視窗時，確認標籤和 OBS 既有欄位可正常使用。
- [ ] 在工作管理員「詳細資料」對照同一 `obs64.exe` PID 的 GPU 欄位與工作集，涵蓋閒置與錄影。記錄取樣時間差及多 GPU 測試結果。
- [ ] 驗證缺少 GPU 資料時 RAM 仍可更新，並在退出時確認元件與背景執行緒皆正常清理。

2026-11-15 已更新本機 OBS 外掛。在未直播或錄影的 OBS 33.0.1 中，實際觀察到 `OBS RAM 0.49% · GPU 5.1%`，下一次觀察為 `OBS RAM 0.49% · GPU 5.7%`。獨立取樣時，同一 OBS PID 的 3D 引擎約為 5.25%，工作集約為 647 MiB。取樣時間有差異，錄影與多 GPU 情境仍待驗收。

### 3. 驗收與打包

- [ ] 比較有無外掛時 OBS 在閒置、直播及錄影的資源占用與反應。外掛額外平均 CPU 使用率目標低於 1%。
- [ ] 產出 Windows x64 ZIP，從 ZIP 安裝並重啟 OBS 驗證載入。

每階段依實際測試更新核取狀態，記錄環境、結果與限制。OBS 版本變更時重新驗證狀態列掛載及清理。
