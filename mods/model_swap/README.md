# NierAutomata-ModelSwap（模型替换）

NierFramework 原生插件：让可操控角色（2B / 9S / A2）实时换成其他角色的外观（模型），角色本体（行为、属性、动作）保持不变。需要 NierFramework API 1.6。

## 模组页面
https://www.nexusmods.com/nierautomata/mods/859

## 使用方法

菜单（Insert）> 插件 > **模型替换**：选择外观后点 **应用**。列表里的外观：2B、9S、A2、Commander、Anemone、Devola / Popola、寄叶地堡 NPC，也可以填十六进制的模型 ID。已在 2B（搭档 9S 会保留）、9S 和 A2 上测试。

- 勾选「立即应用」：角色会在原地重生为新外观，无需读盘。
- 不勾「立即应用」：下次读取存档 / 快速传送后生效。
- 「清除外观」：之后的角色生成恢复各自的原版模型。

### 服装切换（`model_swap_outfits.lua`）

角色的服装逻辑只认识自己的部件：它会显示别的模型的全部部件，同时隐藏与自己同名的部件（A2 的逻辑会隐藏 "Hair" / "Body"，所以 Devola / Popola 一开始没头发也没四肢）。穿着 9S、A2、寄叶地堡 NPC 或 Devola / Popola 的外观时，按 **PageUp** 循环该外观的服装（网格可见性：正常、DLC、受损 9S 变体、不穿布的 A2、不带头发的 A2、NPC 款式、双子的站姿 / 坐姿服装……）。用 **2B 自己的外观**（包括直接玩 2B）时，PageUp 循环：正常、DLC、无裙、破损、DLC 破损、装甲、无头盔装甲以及游戏原生服装；她的脸、表情和眼罩仍由游戏控制（全装甲时会遮住）。

另外，无论当前是什么外观，它都会隐藏 A2 角色挂在玩家身上的东西：除非外观是 A2，否则隐藏其头发实体（`a2wig`）；外观不是 2B / A2 / 9S 时隐藏脸壳（`PlFaceMask`）。

提示：替换只作用于你当前操控的角色。要改搭档的外观，先按 **切换到搭档**（你会接管 9S……的控制权），再选外观并点 **应用**。再按一次即可切回。

## 已知限制

- 布料物理：角色代码只模拟自己的布料部件（2B：2 个，A2：3 个）。部件更多的外观（比如 Commander 有 4 个）多出来的会僵硬地停在静止姿势。
- 需要 NierFramework API 1.6。

## 安装

把 `model_swap.dll` 放进 `<游戏目录>/nierframework/plugins/`，把 `nierframework/autorun/model_swap_outfits.lua` 放进 `<游戏目录>/nierframework/autorun/`。

`dev/` 目录是逆向时用的测试脚本（不安装）。

## 编译

本仓库放在 NierFramework 的 `mods/` 目录下时，会随框架一起编译（`build_vs2022.bat`），并由 `nierfw-deploy` 部署。

## 工作原理

见 `src/Plugin.cpp` 文件头。简述：覆盖玩家行为 id 的模型、在玩家位置生成克隆体、清掉克隆体的「玩家操控」标志（Pl0000+0x10B64）、对克隆体调用游戏的 `Pl0000.setPlayerFromNPC`，然后用 `Pl0000.destroyBuddy`（无搭档时）删除旧角色，或调用 `Behavior.terminate` 并恢复搭档链接（像 9S 这样的搭档会被保留）。