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
- **箱子预览**：在本地/集成服务器世界中，指向箱子等容器时显示容器名称和内容物，堆叠数量、工具耐久条与参考图一致；双箱最多显示 54 个非空物品，空容器显示 `空`。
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

将 `dist/jades-client-windows-x64.zip` 解压到游戏的 `mods` 目录，确认得到 `mods/jades/jades.dll` 和 `mods/jades/manifest.json`。

## 致谢

- [**Jade**](https://modrinth.com/mod/jade) —— 感谢这个项目给予本项目灵感，目标信息提示的思路来自 Jade。
- [**LeviLamina**](https://github.com/LiteLDev/LeviLamina) —— 基岩版原生模组加载器。
