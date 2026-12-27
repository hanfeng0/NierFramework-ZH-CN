# NierFramework

## Mod page
https://www.nexusmods.com/nierautomata/mods/858

Modding framework for **NieR:Automata** (Steam, x64, DX11), inspired by
[REFramework](https://github.com/praydog/REFramework). It loads as a proxy `dinput8.dll` and exposes
the game to mods through Lua scripts (`nierframework/autorun/*.lua`) and a C API for native plugins.

What mods can do today (full reference: [docs/lua-api.html](docs/lua-api.html)):

- **Player:** stats, HP / money / weapons / Pod programs, god mode, costumes, 2B / 9S swap, flight unit, virtual
  buttons and input blocking.
- **Entities:** list / spawn, HP, position, invincibility, damage events, meshes, animations (read / play),
  actions, bones, model swap.
- **Camera:** offset (distance, shoulder, height, pitch, yaw), focus on any world point, FOV, free placement and freeze.
- **Mod settings:** declare options once; they appear in our Scripts tab and in YoRHa Protocol's Mod Menu.
- **Animation replacement:** other motions of the character or your own `.mot` files, switched by script.
- **Weapon and quest names** (`nier.weapon.FAITH`, `nier.quest.AMNESIA`) and side quest progress.
- **Pod, inventory, game texts, location, game state / speed / flags** and the game's own script functions.
- **Native plugins** through a stable C API (`include/nierframework/API.h`), plus an ImGui menu (**Insert**).
- **Bigger memory pools** for large texture / model mods (`[Memory] LimitBreak=1` in `nierframework/config.ini`):
  what Wolf's Limit Break does with a patched exe, done in memory at startup, so it survives game updates.

Every game address is found at runtime (no hardcoded offsets), and features whose address is missing turn
themselves off instead of crashing.

## Build

```
git clone --recursive <repo>
cd NierFramework
build_vs2022.bat
```

Requires Visual Studio 2022 and CMake >= 3.28. See [CLAUDE.md](CLAUDE.md) for the architecture and options.

Tests (no game launch needed): `powershell -ExecutionPolicy Bypass -File tools\run_all_tests.ps1`

## Install

Copy `build/src/<Config>/dinput8.dll` and `data/nierframework/` into the folder that contains
`NieRAutomata.exe`. Press **Insert** in-game to open the menu.

### With YoRHa Protocol

NierFramework also runs as a YoRHa Protocol mod (**experimental**: first live run on YoRHa Protocol 5.0 worked, not
everything is checked yet). The same DLL, named `nierframework.dll`, goes to `nams/mods/nierframework/` with a `mod.toml`:
copy `build/yorha/<Config>/nams/` into the game folder, or drop the release's YoRHa Protocol zip into the launcher. Don't
add our `dinput8.dll` (YoRHa Protocol uses that name itself). Scripts and plugins in `nierframework/` work the same as
without it. Mod options also show up in YoRHa Protocol's Mod Menu (F11), which is off until turned on in the launcher's
NAMS tab (`[mod_menu] enabled` in `nams/nams.toml`).

### Mods packaged for YoRHa Protocol

A NierFramework mod can also come as a YoRHa Protocol mod: a folder in `nams/mods/` with a `mod.toml` that says
`requires = ["nierframework"]`, and the usual `nierframework/autorun/` (scripts) and `nierframework/plugins/` inside it.
The launcher lists it, can turn it off, and warns when NierFramework is missing. NierFramework loads it with YoRHa Protocol
and with the normal `dinput8.dll` install.

- **Install:** copy the mod's folder (for example `pod_pilot/`) into `nams/mods/`. Dropping such a zip on the launcher
  does not work yet: the launcher only accepts mods with files of its own (a DLL, `data/`, ...).
- **Turn off:** in the launcher, or add `"mods/<folder>"` to `nams/disabled_mods.toml`. Restart the game after.
- **Same mod installed twice** (loose in `nierframework/autorun/` and in `nams/mods/`): the loose copy runs; the other
  one is listed in the Scripts tab as not loaded.
- **Making one:** see "Packaging for YoRHa Protocol" in [docs/lua-api.html](docs/lua-api.html#yorha), and
  `tools/package_yorha_mod.ps1 -Mod <mod folder>`, which checks the `mod.toml` and builds the zip.

## Credits

Built on top of the research in [AutomataMP](https://github.com/praydog/AutomataMP) by praydog,
[kananlib](https://github.com/cursey/kananlib) and [safetyhook](https://github.com/cursey/safetyhook)
by cursey. See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## License

Copyright (C) 2026 Gustavo Fuzer.

NierFramework is free software: you can redistribute it and/or modify it under the terms of the
[GNU General Public License v3.0](LICENSE).
Forks and redistributed builds must keep this notice, ship their source under the same license
and state what they changed. Native plugins built against the API (`include/nierframework/API.h`)
run inside the framework and are covered by the same license. Third-party code keeps its own license, see
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

"NierFramework" is the name of the official project. Modified versions must not be presented
as the official release; please use a different name for a fork.
