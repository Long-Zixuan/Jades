# 珏擴充套件 API

[简体中文](API.md) | [English](API_en.md) | [繁體中文（台灣）](API_zh_TW.md) | **繁體中文（香港）** | [日本語](API_ja.md) | [README](../README_zh_HK.md)

其他 LeviLamina 客戶端模組可以透過 `jades.dll` 匯出的 C 函式，為珏的方塊/實體提示卡**替換圖示**、**在卡片底部追加文字行**，並讓自己的 Provider 出現在 `Numpad0 → 外掛設定` 中。

## 特性概覽

- 不需要連結 `jades.lib`，標頭檔案會動態查詢已載入的 `jades.dll`。
- 未安裝珏時 `available()` 返回 false，呼叫方可以安全跳過。
- 一個 Provider 可以只新增文字、只替換圖示，或兩者都做。
- 支援按方塊/實體 ID 過濾目標。
- Provider 按 `priority` 排序；數值越小越靠前。
- Provider 自動出現在“外掛設定”列表的“第三方: <顯示名>”一行，可在執行時開關。
- 文字為 UTF-8，多行文字（`\n`）會拆成獨立行；追加的行始終位於內建資訊行之後。

## 接入步驟

把 `include` 目錄加入你專案的標頭檔案搜尋路徑：

```lua
add_includedirs("<path to jades>/include")
```

不需要 `add_links("jades")`。如果你的模組系統支援宣告載入依賴，可以在你的 `manifest.json` 中加入：

```json
{
    "dependencies": [{ "name": "jades" }]
}
```

然後在模組的 `enable()` 註冊 Provider，在 `disable()` 登出。

## 示例

```cpp
#include "jades/JadesApi.h"

#include <vector>

static std::vector<uint64_t> gProviders;

static void goldAppend(jades_context* ctx, void*) {
    auto& api = jadesapi::Api::get();

    // 1) 從上下文讀取當前方塊/實體 ID；指標只在本次回撥內有效，需要儲存請複製。
    char const* rawId = api.typeId(ctx);
    if (rawId == nullptr) return;
    std::string id = rawId;

    // 2) 按 ID 區分同一個 Provider 匹配到的多個方塊。
    if (api.target(ctx) != JADES_TARGET_BLOCK) return;
    if (id == "minecraft:gold_block") {
        api.addLine(ctx, "金色方塊");
    } else if (id == "minecraft:raw_gold_block") {
        api.addLine(ctx, "粗金塊");
    } else {
        return;
    }

    int x = 0, y = 0, z = 0;
    api.position(ctx, x, y, z);
    api.addLine(ctx, "座標 " + std::to_string(x) + " " + std::to_string(y) + " " + std::to_string(z));
}

static void goldIcon(jades_context* ctx, void*) {
    jadesapi::Api::get().setIconItem(ctx, "minecraft:gold_ingot");
}

bool MyMod::enable() {
    auto& api = jadesapi::Api::get();
    if (!api.available()) return true;

    jades_provider_desc desc{};
    desc.uid                = "my_mod:gold_block";
    desc.display_name       = "My Mod: 金色方塊";
    desc.target             = JADES_TARGET_BLOCK;
    desc.targets            = "minecraft:gold_block,minecraft:raw_gold_block";
    desc.priority           = 0;
    desc.enabled_by_default = 1;
    desc.append             = goldAppend;
    desc.icon               = goldIcon;

    gProviders.push_back(api.registerProvider(desc));
    return true;
}

bool MyMod::disable() {
    auto& api = jadesapi::Api::get();
    for (auto id : gProviders) api.unregisterProvider(id);
    gProviders.clear();
    return true;
}
```

## `jades_provider_desc`

透過 `jadesapi::Api::registerProvider(desc)` 註冊。包裝類會自動填寫 `struct_size`，並返回一個非零 `uint64_t` ID；失敗時返回 `0`。

| 欄位 | 型別 | 說明 |
| --- | --- | --- |
| `struct_size` | `uint32_t` | 結構體大小，由包裝類填寫；服務端會校驗。自己呼叫 C 函式時必須設為 `sizeof(jades_provider_desc)`。 |
| `uid` | `char const*` | 必填，格式 `namespace:path`。作為 Provider 的唯一標識；`minecraft`、`jades`、`jade`、`jade_access`、`debug` 名稱空間保留。同一 `uid` 不能重複註冊。 |
| `display_name` | `char const*` | 在“外掛設定”裡顯示的名字；可為空，空時使用 `uid`。 |
| `target` | `int` | `JADES_TARGET_BLOCK`（0）或 `JADES_TARGET_ENTITY`（1）。 |
| `targets` | `char const*` | 逗號分隔的目標 ID 列表，例如 `minecraft:gold_block,minecraft:iron_ore`。留空或傳 `nullptr` 表示匹配該型別的全部目標。 |
| `priority` | `int` | 控制第三方 Provider 之間的顯示順序；值越小越靠前。預設 `0`。 |
| `enabled_by_default` | `int` | 非 0 表示初始啟用，0 表示初始禁用。 |
| `config_icon` | `char const*` | 預留給設定介面的配置圖示物品 ID，當前版本設定列表不顯示圖示。 |
| `append` | 回撥 | 主執行緒呼叫；在回撥中用 `addLine` 新增文字行。 |
| `icon` | 回撥 | 主執行緒呼叫；用 `setIconItem` 替換提示卡圖示。 |
| `user` | `void*` | 原樣傳回給你的回撥，可用來區分多個 Provider。 |

`append` 和 `icon` 至少提供一個，否則註冊失敗。多個圖示 Provider 同時匹配時，按 `priority` 順序呼叫，**第一個成功設定圖示的 Provider 生效**，後面的 `icon` 回撥不再呼叫，但它們的 `append` 仍會執行。

## 上下文函式

所有呼叫都透過 `jadesapi::Api::get()` 進行；`jades_context*` 只在當前回撥期間有效。

| 包裝類方法 | C 匯出函式 | 說明 |
| --- | --- | --- |
| `available()` | `jades_api_version` | 檢查 jades 是否存在且 API 版本相容。 |
| `registerProvider(desc)` | `jades_register_provider` | 註冊 Provider，返回 ID；失敗返回 0。 |
| `unregisterProvider(id)` | `jades_unregister_provider` | 登出 Provider；等正在執行的回撥結束後才返回。 |
| `target(ctx)` | `jades_ctx_target` | 當前目標是 `JADES_TARGET_BLOCK` 或 `JADES_TARGET_ENTITY`。 |
| `typeId(ctx)` | `jades_ctx_type_id` | 當前目標的方塊/實體 ID，如 `minecraft:furnace`。 |
| `position(ctx, x, y, z)` | `jades_ctx_position` | 方塊座標；實體的座標取其為所在方塊位置。 |
| `addLine(ctx, text)` | `jades_ctx_add_line` | 在提示卡底部追加一行 UTF-8 文字。 |
| `setIconItem(ctx, itemId)` | `jades_ctx_set_icon_item` | 把提示卡圖示替換為指定物品圖示；無效物品 ID 會被忽略。 |

## 行為與限制

- API 只支援方塊和實體；沒有流體目標 Provider。
- 第三方追加的行統一排在珏內建資訊行之後；`priority` 只決定這些第三方行之間的順序。
- 每行最多 256 位元組，單張提示卡最多保留 64 條額外行，超出部分會被丟棄。
- 文字可直接包含 `§` 格式程式碼（例如 `§e金色方塊`），由 HUD 字型渲染器解析。
- Provider 註冊狀態只儲存在記憶體中；設定介面裡的開關在當前程序內有效，重啟後恢復為 `enabled_by_default`。
- `jades_context` 及其返回的字串/座標只在回撥期間有效，不要儲存指標供稍後使用。
- 不要在 `append`/`icon` 回撥內部註冊或登出 Provider：登出會等待正在執行的回撥結束，可能造成死鎖。
- 當前版本沒有服務端資料回撥，也沒有 `data`/`serverConnected` 一類的跨端資料介面；Provider 只能讀取客戶端可訪問的目標資訊。
- 修改圖示隻影響提示卡圖示，不會改變方塊/實體名稱、名稱空間或預設目標解析。
