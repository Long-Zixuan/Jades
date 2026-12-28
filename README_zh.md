![LS](https://cdn.modrinth.com/data/5vV6tCDu/images/0ab34a46d9814be15d35213f5963814f865ed50d.png)
![平台](https://img.shields.io/badge/platform-Bedrock%20%7C%20Windows%20x64-blue)
![加载器](https://img.shields.io/badge/loader-LeviLamina%2026.60-green)

# jades

[English](README.md) | **中文**

**jades** 是一个面向 Minecraft 基岩版的客户端目标信息 HUD 模组。指向方块或实体时，屏幕顶部会显示一张紧凑的信息卡。

本项目受 [Jade](https://modrinth.com/mod/jade) 启发，感谢该项目带来的灵感。

支持 Minecraft Bedrock 26.60.x 客户端、LeviLamina 26.60.13、Windows x64。

## 截图

| 方块提示 | 实体提示 |
| --- | --- |
| ![方块提示](screenshot/img1.png) | ![实体提示](screenshot/img2.png) |

| 第三方模组方块 | 箱子预览 |
| --- | --- |
| ![第三方模组方块](screenshot/img3.png) | ![箱子预览](screenshot/img4.png) |

## 功能

- **方块信息**：显示物品图标、本地化名称和所属命名空间；床、带变体的方块及第三方模组方块通过游戏物品映射解析。
- **箱子预览**：指向箱子等容器时显示容器名称和内容物，堆叠数量、工具耐久条与参考图一致；双箱最多显示 54 个非空物品，空容器显示 `空`。客户端只发送容器坐标请求并接收快照，不直接访问服务端世界；单人/局域网宿主由客户端包内的本地服务端桥接应答，专用服务器需安装对应的服务端包。
- **服务端校验**：容器请求必须来自已连接玩家本人、维度一致、准星仍指向该容器且在 8 格范围内，并按玩家限频；只回传最多 54 个非空堆叠的物品 ID、变体、数量、耐久和自定义名称，不传输附魔等完整 NBT。
- **设置界面**：按 `Numpad0` 打开 Java Jade 风格的设置主界面，包含“模组设置 / 插件设置 / 完成”三个按钮。模组设置带左侧分类栏（通用、外观、按键绑定、危险区），可切换主题、不透明度（100%→20%）、HUD 水平对齐（居中/靠左/靠右，始终位于顶部）、四个配置档案并重置；插件设置可开关方块、实体、来源模组、宠物主人、生命值、护甲、状态效果、采掘工具和容器预览。界面支持搜索、滚动、底部“返回 / 保存并退出”，并直接复用游戏内 HUD 渲染真实提示卡作为预览。配置序列化到 `mods/jades/config/jades/settings.json` 与 `profiles/profile0..3.json`。
- **更多方块信息**：酿造台进度/燃料、蜂箱蜂蜜等级与蜜蜂数量、音符盒音高与乐器、红石信号/开启状态/中继器延迟/比较器输出、唱片机唱片、讲台书页、刷怪笼实体、物品展示框展示内容；这些开关都在“插件设置”中，并可单独关闭。
- **村民与坐骑**：村民显示职业（无业/农民/图书管理员等 15 类）；马、驴、骡、羊驼显示移动速度与跳跃力度；均可在插件设置中关闭。
- **唱片显示**：唱片机不再只显示通用的“音乐唱片”物品名，而是读取物品实际格式化提示文本（歌曲/标题）并显示“正在播放: …”。
- **提示透明度**：设置→外观→“不透明度”按 10% 步进调整 HUD 全部背景、边框、文字和物品图标的透明度，实时生效并自动保存。
- **主题**：内置 Dark、Classic、One Probe、Create、Slim 五套配色，全部由代码自绘，不使用第三方美术素材。
- **宠物与实体详情**：可显示驯服动物的主人、坐下/幼年/拴绳状态、护甲件数和状态效果（含等级与剩余时间）。
- **工具图标与等级**：显示最快破坏工具及所需最低材质等级，例如黑曜石显示钻石镐；支持木、石、铁、钻石、下界合金，以及剪刀、重锤。
- **采集红叉**：只有当前手持物无法获得方块掉落时才显示红色 `X`。草地、泥土、原木等徒手也能获得掉落，不打叉；石头空手打叉，黑曜石用铁镐打叉、用钻石镐不打叉。
- **实体信息**：显示本地化名称、所属命名空间，以及统一的 **心形图标 + `当前血量/最大血量`**，例如 `10/10`，不会改成不同数量的心形。
- **紧凑界面**：使用近黑半透明底、细灰描边、白色像素名称和蓝色斜体命名空间。
- **自动隐藏**：打开容器、暂停、聊天输入、加载界面或主菜单时隐藏；没有指向目标、指向空气或超出距离时也隐藏。
- **快捷开关**：游戏中按 **小键盘 1** 可隐藏或重新显示 jades 的 HUD，不影响原版 HUD 和聊天栏。

## 快捷开关

| 操作 | 效果 |
| --- | --- |
| 按一次小键盘 `1` | 隐藏 jades 信息提示 |
| 再按一次小键盘 `1` | 重新显示 jades 信息提示 |

默认显示；只响应按下边沿，按住不会连续闪烁；聊天输入框聚焦时不会触发。

## 安装

### 客户端

将 `dist/jades-client-windows-x64.zip` 解压到游戏的 `mods` 目录，确认得到 `mods/jades/jades.dll` 和 `mods/jades/manifest.json`。客户端包同时包含本地集成服务器的桥接逻辑，所以单人和自己作为主机的局域网世界无需额外安装服务端包。

### 专用服务器

将 `dist/jades-server-windows-x64.zip` 解压到服务器的 `mods` 目录，确认得到 `mods/jades/jades.dll` 和 `mods/jades/manifest.json`。这个包只包含容器请求校验与快照应答，不包含 HUD 或渲染代码。

多人游戏时，想查看箱子内容的玩家需要安装客户端包，专用服务器需要安装服务端包；没有安装服务端包的服务器上，箱子预览会回退为普通方块卡片。双端推荐使用同一个模组版本。

## 扩展 API

其他 LeviLamina 客户端模组可以动态加载 `jades.dll` 导出的 C API，为方块/实体提示卡**在底部追加文本**、**替换主图标**，并让自己的 Provider 出现在 `Numpad0 → 插件设置` 的列表中。接口风格参考 [Jade-Bedrock API](https://github.com/ch1-k-mc/Jade-Bedrock/blob/main/docs/API.md)，但不与其符号或结构体兼容。完整版 API 文档见 [docs/API.md](docs/API.md)。

### 接入

公开头文件：[include/jades/JadesApi.h](include/jades/JadesApi.h)。不需要链接 `jades.lib`；`jadesapi::Api` 会用 `GetModuleHandleW(L"jades.dll")` 和 `GetProcAddress` 动态解析函数。未安装 Jades 或版本不兼容时，`available()` 返回 `false`，调用方可以安全跳过。

```lua
-- xmake.lua：加头文件路径即可
add_includedirs("<path to jades>/include")
```

如果加载器支持声明加载顺序，在模组 `manifest.json` 中可加入：

```json
{ "dependencies": [{ "name": "jades" }] }
```

### 示例

```cpp
#include "jades/JadesApi.h"

std::vector<uint64_t> gProviders;

void appendGold(jades_context* ctx, void*) {
    auto& api = jadesapi::Api::get();

    // 从上下文取当前方块 ID（char const* 只在本次回调期间有效）
    char const* rawId = api.typeId(ctx);
    if (rawId == nullptr) return;
    std::string id = rawId;

    // 同一个 Provider 匹配多个方块时，用 ID 区分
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

void iconGold(jades_context* ctx, void*) {
    jadesapi::Api::get().setIconItem(ctx, "minecraft:gold_ingot");
}

bool MyMod::enable() {
    auto& api = jadesapi::Api::get();
    if (!api.available()) return true;

    jades_provider_desc d{};
    d.uid                = "my_mod:gold_block";
    d.display_name       = "My Mod: 金色方块";
    d.target             = JADES_TARGET_BLOCK;              // 或 JADES_TARGET_ENTITY
    d.targets            = "minecraft:gold_block,minecraft:raw_gold_block"; // 空/NULL = 全部
    d.priority           = 0;                               // 越小越靠前
    d.enabled_by_default = 1;
    d.append             = appendGold;
    d.icon               = iconGold;
    gProviders.push_back(api.registerProvider(d));
    return true;
}

bool MyMod::disable() {
    auto& api = jadesapi::Api::get();
    for (auto id : gProviders) api.unregisterProvider(id);
    gProviders.clear();
    return true;
}
```

### `jades_provider_desc`

| 字段 | 说明 |
| --- | --- |
| `uid` | 必填，`namespace:path`。作为唯一标识；`minecraft`、`jades`、`jade`、`jade_access`、`debug` 为保留命名空间，同一 `uid` 不能重复注册。 |
| `display_name` | “插件设置”里显示的名称；为空时使用 `uid`。 |
| `target` | `JADES_TARGET_BLOCK`（0）或 `JADES_TARGET_ENTITY`（1）。 |
| `targets` | 逗号分隔的方块/实体 ID 列表；空或 `NULL` 表示匹配该类型全部目标。 |
| `priority` | 第三方 Provider 之间的排序偏移，越小越靠前，默认 0。 |
| `enabled_by_default` | 非 0 初始启用，0 初始禁用；设置界面会显示“第三方: 显示名”开关。 |
| `config_icon` | 预留给设置项的图标物品 ID，当前版本不显示。 |
| `append` | 主线程回调，用 `addLine` 追加文本行。 |
| `icon` | 主线程回调，用 `setIconItem` 替换图标。 |
| `user` | 原样传回回调的用户指针。 |

`append` 和 `icon` 至少提供一个，否则注册返回 0。多个图标 Provider 匹配同一目标时，按 `priority` 顺序调用，**第一个成功设置图标的生效**。

### 上下文函数（`jadesapi::Api` 包装）

| 方法 | 导出函数 | 作用 |
| --- | --- | --- |
| `available()` | `jades_api_version` | 判断 Jades 是否加载且 API 版本兼容。 |
| `registerProvider(desc)` | `jades_register_provider` | 注册 Provider，成功返回非零 ID。 |
| `unregisterProvider(id)` | `jades_unregister_provider` | 注销 Provider；等正在执行的回调结束后才返回。 |
| `target(ctx)` | `jades_ctx_target` | 当前目标类型。 |
| `typeId(ctx)` | `jades_ctx_type_id` | 当前方块或实体 ID，如 `minecraft:furnace`。 |
| `position(ctx, x, y, z)` | `jades_ctx_position` | 方块坐标；实体取其所在方块坐标。 |
| `addLine(ctx, text)` | `jades_ctx_add_line` | 在提示卡底部追加 UTF-8 文本行，支持 `\n` 拆行与 `§` 格式代码。 |
| `setIconItem(ctx, itemId)` | `jades_ctx_set_icon_item` | 用指定物品图标替换提示卡主图标；无效物品 ID 忽略。 |

### 规则与限制

- 仅支持方块和实体目标，没有流体 Provider，也没有服务端数据回调。
- 第三方追加的行始终排在内置信息之后；`priority` 只决定第三方行之间的顺序。
- 每行最多 256 字节，每张提示卡最多保留 64 条额外行。
- `jades_context` 及其返回的字符串只在当前回调期间有效，不能保存裸指针。
- 不要在 `append`/`icon` 回调中注册或注销 Provider（注销会等待回调返回，可能死锁）。
- Provider 开关是当前进程内的运行时状态，重启后恢复为 `enabled_by_default`。
- 替换图标只改变图标，不改变目标名称、命名空间或内置 Provider 的数据。

## 致谢

- [**Jade**](https://modrinth.com/mod/jade) —— 感谢这个项目给予本项目灵感，目标信息提示的思路来自 Jade。
- [**LeviLamina**](https://github.com/LiteLDev/LeviLamina) —— 基岩版原生模组加载器。
