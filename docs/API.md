# 珏扩展 API

**简体中文** | [English](API_en.md) | [繁體中文（台灣）](API_zh_TW.md) | [繁體中文（香港）](API_zh_HK.md) | [日本語](API_ja.md) | [README](../README_zh.md)

其他 LeviLamina 客户端模组可以通过 `jades.dll` 导出的 C 函数，为珏的方块/实体提示卡**替换图标**、**在卡片底部追加文本行**，并让自己的 Provider 出现在 `Numpad0 → 插件设置` 中。

## 特性概览

- 不需要链接 `jades.lib`，头文件会动态查找已加载的 `jades.dll`。
- 未安装珏时 `available()` 返回 false，调用方可以安全跳过。
- 一个 Provider 可以只添加文本、只替换图标，或两者都做。
- 支持按方块/实体 ID 过滤目标。
- Provider 按 `priority` 排序；数值越小越靠前。
- Provider 自动出现在“插件设置”列表的“第三方: <显示名>”一行，可在运行时开关。
- 文本为 UTF-8，多行文本（`\n`）会拆成独立行；追加的行始终位于内置信息行之后。

## 接入步骤

把 `include` 目录加入你项目的头文件搜索路径：

```lua
add_includedirs("<path to jades>/include")
```

不需要 `add_links("jades")`。如果你的模组系统支持声明加载依赖，可以在你的 `manifest.json` 中加入：

```json
{
    "dependencies": [{ "name": "jades" }]
}
```

然后在模组的 `enable()` 注册 Provider，在 `disable()` 注销。

## 示例

```cpp
#include "jades/JadesApi.h"

#include <vector>

static std::vector<uint64_t> gProviders;

static void goldAppend(jades_context* ctx, void*) {
    auto& api = jadesapi::Api::get();

    // 1) 从上下文读取当前方块/实体 ID；指针只在本次回调内有效，需要保存请复制。
    char const* rawId = api.typeId(ctx);
    if (rawId == nullptr) return;
    std::string id = rawId;

    // 2) 按 ID 区分同一个 Provider 匹配到的多个方块。
    if (api.target(ctx) != JADES_TARGET_BLOCK) return;
    if (id == "minecraft:gold_block") {
        api.addLine(ctx, "金色方块");
    } else if (id == "minecraft:raw_gold_block") {
        api.addLine(ctx, "粗金块");
    } else {
        return;
    }

    int x = 0, y = 0, z = 0;
    api.position(ctx, x, y, z);
    api.addLine(ctx, "坐标 " + std::to_string(x) + " " + std::to_string(y) + " " + std::to_string(z));
}

static void goldIcon(jades_context* ctx, void*) {
    jadesapi::Api::get().setIconItem(ctx, "minecraft:gold_ingot");
}

bool MyMod::enable() {
    auto& api = jadesapi::Api::get();
    if (!api.available()) return true;

    jades_provider_desc desc{};
    desc.uid                = "my_mod:gold_block";
    desc.display_name       = "My Mod: 金色方块";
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

通过 `jadesapi::Api::registerProvider(desc)` 注册。包装类会自动填写 `struct_size`，并返回一个非零 `uint64_t` ID；失败时返回 `0`。

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `struct_size` | `uint32_t` | 结构体大小，由包装类填写；服务端会校验。自己调用 C 函数时必须设为 `sizeof(jades_provider_desc)`。 |
| `uid` | `char const*` | 必填，格式 `namespace:path`。作为 Provider 的唯一标识；`minecraft`、`jades`、`jade`、`jade_access`、`debug` 命名空间保留。同一 `uid` 不能重复注册。 |
| `display_name` | `char const*` | 在“插件设置”里显示的名字；可为空，空时使用 `uid`。 |
| `target` | `int` | `JADES_TARGET_BLOCK`（0）或 `JADES_TARGET_ENTITY`（1）。 |
| `targets` | `char const*` | 逗号分隔的目标 ID 列表，例如 `minecraft:gold_block,minecraft:iron_ore`。留空或传 `nullptr` 表示匹配该类型的全部目标。 |
| `priority` | `int` | 控制第三方 Provider 之间的显示顺序；值越小越靠前。默认 `0`。 |
| `enabled_by_default` | `int` | 非 0 表示初始启用，0 表示初始禁用。 |
| `config_icon` | `char const*` | 预留给设置界面的配置图标物品 ID，当前版本设置列表不显示图标。 |
| `append` | 回调 | 主线程调用；在回调中用 `addLine` 添加文本行。 |
| `icon` | 回调 | 主线程调用；用 `setIconItem` 替换提示卡图标。 |
| `user` | `void*` | 原样传回给你的回调，可用来区分多个 Provider。 |

`append` 和 `icon` 至少提供一个，否则注册失败。多个图标 Provider 同时匹配时，按 `priority` 顺序调用，**第一个成功设置图标的 Provider 生效**，后面的 `icon` 回调不再调用，但它们的 `append` 仍会执行。

## 上下文函数

所有调用都通过 `jadesapi::Api::get()` 进行；`jades_context*` 只在当前回调期间有效。

| 包装类方法 | C 导出函数 | 说明 |
| --- | --- | --- |
| `available()` | `jades_api_version` | 检查 jades 是否存在且 API 版本兼容。 |
| `registerProvider(desc)` | `jades_register_provider` | 注册 Provider，返回 ID；失败返回 0。 |
| `unregisterProvider(id)` | `jades_unregister_provider` | 注销 Provider；等正在执行的回调结束后才返回。 |
| `target(ctx)` | `jades_ctx_target` | 当前目标是 `JADES_TARGET_BLOCK` 或 `JADES_TARGET_ENTITY`。 |
| `typeId(ctx)` | `jades_ctx_type_id` | 当前目标的方块/实体 ID，如 `minecraft:furnace`。 |
| `position(ctx, x, y, z)` | `jades_ctx_position` | 方块坐标；实体的坐标取其为所在方块位置。 |
| `addLine(ctx, text)` | `jades_ctx_add_line` | 在提示卡底部追加一行 UTF-8 文本。 |
| `setIconItem(ctx, itemId)` | `jades_ctx_set_icon_item` | 把提示卡图标替换为指定物品图标；无效物品 ID 会被忽略。 |
| `setName(ctx, text)` | `jades_ctx_set_name` | 替换提示卡显示的目标名称（UTF-8）。 |

## 行为与限制

- API 只支持方块和实体；没有流体目标 Provider。
- 第三方追加的行统一排在珏内置信息行之后；`priority` 只决定这些第三方行之间的顺序。
- 每行最多 256 字节，单张提示卡最多保留 64 条额外行，超出部分会被丢弃。
- 文本可直接包含 `§` 格式代码（例如 `§e金色方块`），由 HUD 字体渲染器解析。
- Provider 注册状态只保存在内存中；设置界面里的开关在当前进程内有效，重启后恢复为 `enabled_by_default`。
- `jades_context` 及其返回的字符串/坐标只在回调期间有效，不要保存指针供稍后使用。
- 不要在 `append`/`icon` 回调内部注册或注销 Provider：注销会等待正在执行的回调结束，可能造成死锁。
- 当前版本没有服务端数据回调，也没有 `data`/`serverConnected` 一类的跨端数据接口；Provider 只能读取客户端可访问的目标信息。
- 修改图标只影响提示卡图标，不会改变方块/实体名称、命名空间或默认目标解析。
