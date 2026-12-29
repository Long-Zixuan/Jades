![LS](https://cdn.modrinth.com/data/5vV6tCDu/images/0ab34a46d9814be15d35213f5963814f865ed50d.png)
![平台](https://img.shields.io/badge/platform-Bedrock%20%7C%20Windows%20x64-blue)
![加载器](https://img.shields.io/badge/loader-LeviLamina%2026.60-green)

# 珏🔍

[English](README.md) | **简体中文** | [繁體中文（台灣）](README_zh_TW.md) | [繁體中文（香港）](README_zh_HK.md) | [日本語](README_ja.md)

**珏🔍** 是一个面向 Minecraft 基岩版的客户端目标信息 HUD 模组。指向方块、实体或容器，就能在屏幕顶部看到一张紧凑、清晰的信息卡。

支持 Minecraft Bedrock 26.60.x 客户端、LeviLamina 26.60.13、Windows x64。

## 截图

| 方块提示 | 实体提示 |
| --- | --- |
| ![方块提示](screenshot/img1.png) | ![实体提示](screenshot/img2.png) |

| 第三方模组方块 | 容器预览 |
| --- | --- |
| ![第三方模组方块](screenshot/img3.png) | ![容器预览](screenshot/img4.png) |

## 功能

### 方块与容器

- **方块信息**：显示名称、图标与来源模组，可选显示完整方块 ID。
- **采集提示**：显示最快破坏工具与所需等级；当前手持物无法获得掉落时，会显示红色 `X`。
- **容器预览**：查看箱子等容器中的物品与数量；空容器显示“空”。
- **更多方块状态**：红石、酿造台、蜂箱、音符盒、唱片机、讲台、刷怪笼、物品展示框、作物生长进度等，可分别在设置中开关。

### 实体

- **实体信息**：显示名称、`当前血量/最大血量`、来源模组，可选显示完整实体 ID。
- **命名牌**：已命名的生物会优先显示命名牌上的文字。
- **村民与坐骑**：村民显示职业；马、驴、骡、羊驼显示移动速度与跳跃能力。
- **宠物与状态**：可显示主人、幼年、拴绳、护甲和状态效果等信息。

### 个性化

- **主题**：内置 Dark、Classic、One Probe、Create、Slim 五套配色。
- **不透明度**：按 10% 步进调整 HUD 的全部背景、边框、文字与图标。
- **位置调整**：进入设置中的“位置”页面，用鼠标左键拖动 HUD；按 ESC 保存退出。
- **配置档案**：提供四套独立配置，可随时切换或重置当前档案。
- **模组名称翻译**：默认将 Minecraft 和若干常见模组显示为本地化名称；未收录的名称保持原样。
- **多语言**：设置界面、提示标签和消息跟随游戏语言，支持简体中文、繁體中文（台灣）、繁體中文（香港）、English 和日本語。
- **自动隐藏**：打开菜单、聊天输入、加载界面或容器时隐藏，不与游戏原生界面冲突。

## 操作

| 默认按键 | 作用 |
| --- | --- |
| 小键盘 `0` | 打开 / 关闭设置 |
| 小键盘 `1` | 显示 / 隐藏珏 HUD |
| 小键盘 `3` | 查看合成表（需 JEI） |
| 小键盘 `4` | 查看用途（需 JEI） |

所有快捷键都可以在“设置 → 按键绑定”中重新设置。

### JEI 联动

安装 JEI-Bedrock `0.1.0` 或 `0.1.1` 后，将准星指向方块或实体，即可用对应快捷键查看该物品的合成表与用途。珏会打开 JEI 画面并自动打开背包。

![配方表](screenshot/img5.png)

### 指令

- `/jades settings open`：打开设置界面
- `/jades settings reset`：重置当前配置档案

这两个指令无需开启作弊即可使用。

## 安装

### 客户端

将 `dist/jades-client-windows-x64.zip` 解压到游戏的 `mods` 目录，确认得到 `mods/jades/jades.dll` 和 `mods/jades/manifest.json`。单人世界和自己主机的局域网世界只需要客户端包。

### 专用服务器

将 `dist/jades-server-windows-x64.zip` 解压到服务器的 `mods` 目录。服务端包用于多人游戏中的容器预览，不包含 HUD；没有安装服务端包时，容器预览会回退为普通方块卡片。多人游戏中想查看容器内容的玩家需要安装客户端包。双端建议使用相同版本。

## 扩展 API

其他 LeviLamina 客户端模组可以动态加载 C API，为提示卡追加文字、替换图标或添加 Provider。详见 [API 文档](docs/API.md)。

## 致谢

- [**Jade**](https://modrinth.com/mod/jade) —— 感谢这个项目给予本项目灵感，目标信息提示的思路来自 Jade。
- [**LeviLamina**](https://github.com/LiteLDev/LeviLamina) —— 基岩版原生模组加载器。
