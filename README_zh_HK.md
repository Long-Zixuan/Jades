![LS](https://cdn.modrinth.com/data/5vV6tCDu/images/0ab34a46d9814be15d35213f5963814f865ed50d.png)
![平臺](https://img.shields.io/badge/platform-Bedrock%20%7C%20Windows%20x64-blue)
![載入器](https://img.shields.io/badge/loader-LeviLamina%2026.60-green)

# 珏🔍

[English](README.md) | [简体中文](README_zh.md) | [繁體中文（台灣）](README_zh_TW.md) | **繁體中文（香港）** | [日本語](README_ja.md)

**珏🔍** 是一個面向 Minecraft 基岩版的客戶端目標資訊 HUD 模組。指向方塊、實體或容器，就能在螢幕頂部看到一張緊湊、清晰的資訊卡。

支援 Minecraft Bedrock 26.60.x 客戶端、LeviLamina 26.60.13、Windows x64。

## 截圖

| 方塊提示 | 實體提示 |
| --- | --- |
| ![方塊提示](screenshot/img1.png) | ![實體提示](screenshot/img2.png) |

| 第三方模組方塊 | 容器預覽 |
| --- | --- |
| ![第三方模組方塊](screenshot/img3.png) | ![容器預覽](screenshot/img4.png) |

## 功能

### 方塊與容器

- **方塊資訊**：顯示名稱、圖示與來源模組，並可選擇顯示完整方塊 ID。
- **採集提示**：顯示最快破壞工具與所需等級；目前手持物無法取得掉落物時，會顯示紅色 `X`。
- **容器預覽**：查看箱子等容器中的物品與數量；空容器顯示「空」。
- **更多方塊狀態**：紅石、釀造臺、蜂箱、音符盒、唱片機、講臺、生怪磚、物品展示框、作物生長進度等，可分別在設定中開關。

### 實體

- **實體資訊**：顯示名稱、`目前血量/最大血量`、來源模組，並可選擇顯示完整實體 ID。
- **命名牌**：已命名的生物會優先顯示命名牌上的文字。
- **村民與坐騎**：村民顯示職業；馬、驢、騾、羊駝顯示移動速度與跳躍能力。
- **寵物與狀態**：可顯示主人、幼年、拴繩、護甲和狀態效果等資訊。

### 個人化

- **主題**：內建 Dark、Classic、One Probe、Create、Slim 五套配色。
- **不透明度**：以 10% 為步進調整 HUD 的全部背景、外框、文字與圖示。
- **位置調整**：前往設定中的「位置」頁面，用滑鼠左鍵拖曳 HUD；按 ESC 儲存並退出。
- **設定檔案**：提供四套獨立設定，可隨時切換或重設目前檔案。
- **模組名稱翻譯**：預設將 Minecraft 和若干常見模組顯示為本地化名稱；未收錄的名稱維持原樣。
- **多語言**：設定介面、提示標籤和訊息跟隨遊戲語言，支援簡體中文、繁體中文（台灣）、繁體中文（香港）、English 和日本語。
- **自動隱藏**：開啟選單、聊天輸入、載入畫面或容器時隱藏，不與遊戲原生介面衝突。

## 操作

| 預設按鍵 | 作用 |
| --- | --- |
| 小鍵盤 `0` | 開啟 / 關閉設定 |
| 小鍵盤 `1` | 顯示 / 隱藏珏 HUD |
| 小鍵盤 `3` | 查看合成表（需 JEI） |
| 小鍵盤 `4` | 查看用途（需 JEI） |

所有快捷鍵都可以在「設定 → 按鍵繫結」中重新設定。

### JEI 連動

安裝 JEI-Bedrock `0.1.0` 或 `0.1.1` 後，將準星指向方塊或實體，即可用對應快捷鍵查看該物品的合成表與用途。珏會開啟 JEI 畫面並自動開啟背包。

![配方表](screenshot/img5.png)

### 指令

- `/jades settings open`：開啟設定介面
- `/jades settings reset`：重設目前的設定檔案

這兩個指令無需開啟作弊即可使用。

## 安裝

### 客戶端

將 `dist/jades-client-windows-x64.zip` 解壓到遊戲的 `mods` 目錄，確認得到 `mods/jades/jades.dll` 和 `mods/jades/manifest.json`。單人世界和自己主機的區域網世界只需要客戶端包。

### 專用伺服器

將 `dist/jades-server-windows-x64.zip` 解壓到伺服器的 `mods` 目錄。伺服器包用於多人遊戲中的容器預覽，不包含 HUD；沒有安裝伺服器包時，容器預覽會回退為普通方塊卡片。多人遊戲中想查看容器內容的玩家需要安裝客戶端包。雙端建議使用相同版本。

## 擴充套件 API

其他 LeviLamina 客戶端模組可以透過動態載入的 C API，為提示卡追加文字、替換圖示或加入 Provider。詳見 [API 文件](docs/API_zh_HK.md)。

## 致謝

- [**Jade**](https://modrinth.com/mod/jade) —— 感謝這個專案給予本專案靈感，目標資訊提示的思路來自 Jade。
- [**LeviLamina**](https://github.com/LiteLDev/LeviLamina) —— 基岩版原生模組載入器。
