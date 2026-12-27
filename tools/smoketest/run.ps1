# NierFramework smoke test (no game needed).
# Usage: powershell -ExecutionPolicy Bypass -File tools\smoketest\run.ps1 [-Config RelWithDebInfo]
#
# Runs nierfw-smoketest.exe (real window + D3D11 swapchain) with dinput8.dll loaded, UiSelfTest=1 (every
# panel drawn every frame) and the example + test Lua scripts, then checks the framework log.
# Exit code 0 = all checks passed.
# -Yorha: same checks with the framework loaded as a YoRHa Protocol mod by a stand-in host (yorha_host.hpp).
# -Yorha -GameExe <NieRAutomata.exe>: the stand-in host also maps the real game (none of its code runs), so the anchors
#   resolve and the hooks go in. Fails if anything raises an access violation, which that host reports as a crash.
param([string]$Config = "RelWithDebInfo", [switch]$Yorha, [string]$GameExe = "")

$ErrorActionPreference = "Stop"
$root = Resolve-Path (Join-Path $PSScriptRoot "..\..")
$bin = Join-Path $root "build\$Config"
$exe = Join-Path $bin "nierfw-smoketest.exe"
$dll = Join-Path $root "build\src\$Config\dinput8.dll"
$fw = Join-Path $bin "nierframework"
if ($Yorha) {
    # The mod folder decides where nierframework/ is: <install>/nams/mods/nierframework -> <install>
    $install = Join-Path $root "build\yorha\$Config"
    $dll = Join-Path $install "nams\mods\nierframework\nierframework.dll"
    $fw = Join-Path $install "nierframework"
    if ($GameExe) {
        $source = Split-Path $dll
        $install = Join-Path $root "build\yorha-game\$Config" # its own folder: can run next to the other tests
        $dll = Join-Path $install "nams\mods\nierframework\nierframework.dll"
        $fw = Join-Path $install "nierframework"
        New-Item -ItemType Directory -Force (Split-Path $dll) | Out-Null
        Copy-Item (Join-Path $source "*") (Split-Path $dll) -Force
    }
}

if (!(Test-Path $exe) -or !(Test-Path $dll)) { Write-Host "Build first ($Config)"; exit 2 }

# Fresh nierframework/ folder next to the test exe
if (Test-Path $fw) { Remove-Item -Recurse -Force $fw }
New-Item -ItemType Directory -Force (Join-Path $fw "autorun") | Out-Null
New-Item -ItemType Directory -Force (Join-Path $fw "plugins") | Out-Null
Copy-Item (Join-Path $PSScriptRoot "scripts\*.lua") (Join-Path $fw "autorun")
Copy-Item (Join-Path $root "examples\lua\*.lua") (Join-Path $fw "autorun")
foreach ($plugin in @("build\examples\example_plugin\$Config\example_plugin.dll", "build\$Config\crash_plugin.dll")) {
    $path = Join-Path $root $plugin
    if (!(Test-Path $path)) { Write-Host "Missing $path (build first)"; exit 2 }
    Copy-Item $path (Join-Path $fw "plugins")
}
# YoRHa Protocol mods that carry framework scripts (core/YorhaMods): nams/ next to nierframework/
$nams = Join-Path (Split-Path $fw) "nams"
foreach ($m in @("zz_yp_script_mod", "zz_yp_disabled", "zz_yp_bad_manifest")) {
    $dir = Join-Path $nams "mods\$m"
    if (Test-Path $dir) { Remove-Item -Recurse -Force $dir }
    New-Item -ItemType Directory -Force (Join-Path $dir "nierframework\autorun") | Out-Null
    "nier.log('SMOKETEST yorha mod script $m loaded')" | Set-Content -Encoding ascii (Join-Path $dir "nierframework\autorun\zz_yp_$m.lua")
    "nier.log('SMOKETEST duplicate script ran')" | Set-Content -Encoding ascii (Join-Path $dir "nierframework\autorun\zz_test_errors.lua")
    $extra = if ($m -eq "zz_yp_bad_manifest") { "`r`ndescription = `"not a key the host knows`"" } else { "" }
    "id = `"$m`"`r`ndisplay_name = `"Smoke $m`"`r`nversion = `"1.0.0`"`r`nrequires = [`"nierframework`"]$extra`r`n" |
        Set-Content -Encoding ascii (Join-Path $dir "mod.toml")
}
"disabled = [`"mods/zz_yp_disabled`"]`r`n" | Set-Content -Encoding ascii (Join-Path $nams "disabled_mods.toml")

"[General]`r`nConsole=0`r`nLogLevel=1`r`n[Debug]`r`nUiSelfTest=1`r`nForcePresentTick=1`r`nMenuOpenOnStart=1`r`n[Memory]`r`nLimitBreak=1`r`n" | Set-Content -Encoding ascii (Join-Path $fw "config.ini")

$arguments = "`"$dll`""
if ($Yorha) { $arguments += " --yorha" }
if ($Yorha -and $GameExe) { $arguments += " `"$GameExe`"" }
$p = Start-Process -FilePath $exe -ArgumentList $arguments -WorkingDirectory $bin -PassThru -Wait -NoNewWindow
$log = Get-Content (Join-Path $fw "log.txt") -Raw

$failed = 0
function Check([string]$what, [bool]$ok) {
    if ($ok) { Write-Host "  PASS  $what" } else { Write-Host "  FAIL  $what"; $script:failed++ }
}

Write-Host "Smoke test ($Config$(if ($Yorha) { ', YoRHa Protocol mod' }))"
Check "smoketest.exe exit code 0 (presents/resize/dinput)" ($p.ExitCode -eq 0)

# Lines that must be present (regex)
$required = @(
    "D3D11 hooks installed",
    "\[UI\] ImGui initialized",
    "\[D3D11\] ResizeBuffers",
    "\[Anchor\] Done:",
    "\[GameThread\] tick source: None -> Present",
    "\[Lua\] Loaded example\.lua",
    "\[Lua\] Loaded zz_test_errors\.lua",
    "\[Lua\] Failed to load zz_test_syntax\.lua",
    "SMOKETEST get_player =\s+nil",
    "SMOKETEST imgui outside draw_ui blocked =\s+true",
    "zz_test_errors\.lua\] error in on_frame callback \(callback disabled\).*SMOKETEST intentional error",
    "\[Lua\] Loaded zz_test_entities\.lua",
    "SMOKETEST on_update ticks =\s+5\s+game_thread =\s+true",
    "SMOKETEST get_entities type =\s+table\s+count =\s+0",
    "SMOKETEST get_entity\(bogus\) =\s+nil",
    "SMOKETEST get_player_entity =\s+nil",
    "SMOKETEST enemies =\s+0",
    "SMOKETEST player setters on game thread =\s+false\s+false",
    "SMOKETEST equipment setters on game thread =\s+false\s+false\s+false",
    "SMOKETEST equipment bad args rejected =\s+true\s+true\s+true\s+true\s+true",
    "\[Memory\] pool sizes not changed: MemoryPoolSetup anchor not found \(the game keeps its own sizes\)",
    "\[Lua\] Loaded zz_test_inventory\.lua",
    "SMOKETEST inventory =\s+0\s+nil\s+nil\s+nil",
    "SMOKETEST location =\s+nil",
    "SMOKETEST inventory.add off-thread rejected =\s+true",
    "SMOKETEST inventory.add on game thread =\s+false\s+true",
    "\[Lua\] Loaded zz_test_config\.lua",
    "SMOKETEST config =\s+true\s+nil\s+true\s+false\s+2\.5\s+7\s+hello world\s+0\.75\s+42",
    "SMOKETEST config missing / bad name =\s+false\s+true",
    "\[Lua\] Loaded zz_test_camera\.lua",
    "SMOKETEST camera.get =\s+nil",
    "SMOKETEST camera.status =\s+unavailable",
    "SMOKETEST camera focus bad args rejected =\s+true",
    "SMOKETEST camera subject unknown handle rejected =\s+true\s+bad type rejected =\s+true\s+none =\s+true",
    "SMOKETEST time type =\s+number\s+nonneg =\s+true",
    "SMOKETEST data_dir absolute =\s+true\s+roundtrip =\s+ok",
    "\[Lua\] Loaded zz_test_game\.lua",
    "SMOKETEST game.is_loading =\s+nil\s+is_paused =\s+nil",
    "SMOKETEST game.flag =\s+nil",
    "SMOKETEST game.flags count =\s+0",
    "SMOKETEST game.flag bad group ok =\s+false\s+msg =\s+true",
    "SMOKETEST game.set_flag off-thread ok =\s+false",
    "SMOKETEST enums =\s+59\s+4\s+0\s+GAME\s+24\s+LADDER\s+nil",
    "SMOKETEST game.flag enum =\s+nil\s+bad kind rejected =\s+true\s+set_flag enum off-thread ok =\s+false",
    "SMOKETEST game.get_speed =\s+nil\s+set_speed off-thread ok =\s+false",
    "SMOKETEST game.character_speed aliases =\s+true\s+true",
    "SMOKETEST player setters off-thread ok =\s+false\s+false",
    "SMOKETEST equipment setters off-thread ok =\s+false\s+false",
    "SMOKETEST cheats off-thread ok =\s+false\s+false",
    "SMOKETEST cheats on game thread =\s+false\s+false\s+true\s+false",
    "SMOKETEST combat =\s+nil\s+function",
    "SMOKETEST buttons =\s+jump\s+true\s+false\s+0\s+true\s+0\s+true\s+false",
    "SMOKETEST pod =\s+nil\s+nil\s+nil\s+false\s+true\s+false\s+true",
    "SMOKETEST script.list count =\s+0\s+get =\s+nil",
    "SMOKETEST on_input WM_KEYDOWN A",
    "SMOKETEST gamepad ok =\s+true\s+names =\s+16\s+bad index =\s+true\s+menu_open type =\s+boolean",
    "SMOKETEST keys =\s+true\s+ESC\s+true\s+boolean\s+boolean\s+true\s+R3\s+boolean",
    "SMOKETEST keys bad args rejected =\s+true\s+true\s+true",
    "\[Lua:fly\.lua\] fly\.lua loaded",
    "\[Hook\] IDirectInput8::CreateDevice: inline hook at .* OK",
    "\[Input\] menu open: blocking game reads of GetAsyncKeyState",
    "\[Input\] menu open: blocking game reads of GetKeyState",
    "\[Input\] menu open: blocking game reads of IDirectInputDevice8::GetDeviceState",
    "\[Input\] menu open: blocking game reads of IDirectInputDevice8::GetDeviceData"
)
$required += @(
    "\[Plugin\] Loaded example_plugin\.dll",
    "\[example_plugin\] initialized \(API 1\.7",
    "\[example_plugin\] on_update ticks=5 game_thread=1",
    "\[example_plugin\] drew UI",
    "\[Plugin\] Loaded crash_plugin\.dll",
    "\[Plugin\] on_update callback #\d+ crashed \(SEH exception\) and was removed"
)
$required += @(
    "SMOKETEST settings add =\s+true\s+nil",
    "SMOKETEST settings bad cards rejected =\s+true\s+true\s+true\s+true\s+true",
    "SMOKETEST settings saved count =\s+5",
    "SMOKETEST category speed =\s+nil\s+unavailable rejected =\s+true",
    "SMOKETEST quest ids =\s+20\s+900\s+weapon ids =\s+1070\s+1877\s+names =\s+VIRTUOUS_CONTRACT\s+AMNESIA",
    "SMOKETEST quest unavailable =\s+nil\s+0\s+bad args rejected =\s+true\s+true\s+true",
    "SMOKETEST motion load =\s+nil\s+string",
    "SMOKETEST motion file =\s+pl0000_0009\s+61",
    "SMOKETEST motion rules =\s+2\s+true\s+false\s+1\s+bad args rejected =\s+true\s+true",
    "SMOKETEST camera overrides frozen =\s+true\s+bad args rejected =\s+true\s+true\s+true\s+true",
    "SMOKETEST camera overrides cleared =\s+true\s+flag confirmed =\s+true\s+false"
)
$required += @(
    "\[Lua\] Loaded zz_yp_zz_yp_script_mod\.lua \(YoRHa Protocol mod Smoke zz_yp_script_mod\)",
    "SMOKETEST yorha mod script zz_yp_script_mod loaded",
    "\[Lua\] YoRHa Protocol mod Smoke zz_yp_disabled is disabled",
    "\[YoRHa mods\] zz_yp_bad_manifest: mod\.toml: unknown key 'description'",
    "\[Lua\] zz_test_errors\.lua \(Smoke zz_yp_script_mod\): not loaded: a script with this name is already loaded"
)
if ($Yorha) {
    # The logic runs on the host's worker threads, so the tick must come from its update callback.
    $required = $required | Where-Object { $_ -notmatch "None -> Present" }
    $required += @(
        "Running as a mod of YoRHa Protocol smoke-test",
        "Game module: version\.dll",
        "\[GameThread\] tick source: None -> Host",
        "\[YoRHa\] 'Smoke settings' added to the Mod Menu \(5 options\)",
        "SMOKETEST settings change\s+enabled\s+false\s+table =\s+false",
        "SMOKETEST settings change\s+distance\s+2\.0\s+table =\s+2\.0",
        "SMOKETEST settings change\s+side\s+left\s+table =\s+left",
        "SMOKETEST settings button"
    )
}
if ($Yorha -and $GameExe) {
    # The test scripts' other lines describe a process without the game.
    $required = @(
        "Game module: NieRAutomata\.exe",
        "\[Anchor\] Done: \d+/\d+ OK",
        "\[Anchor\] OK\s+vtable Pl0000",
        "\[Hook\] ControllerUpdate: inline hook at .* OK",
        "\[Hook\] PodMove: inline hook at .* OK",
        "\[GameThread\] tick source: None -> Host",
        "SMOKETEST settings button"
    )
}
foreach ($r in $required) { Check "log has /$r/" ($log -match $r) }

# Lines that must never appear
$forbidden = @(
    "Exception in on_present",
    "unexpected exception",
    "\[UI\] .*failed",
    "\[critical\]",
    "SMOKETEST yorha mod script zz_yp_disabled loaded",
    "SMOKETEST yorha mod script zz_yp_bad_manifest loaded",
    "SMOKETEST duplicate script ran"
)
foreach ($f in $forbidden) { Check "log lacks /$f/" (-not ($log -match $f)) }

if ($failed -gt 0) {
    Write-Host "`n$failed check(s) failed. Log: $fw\log.txt"
    exit 1
}
Write-Host "`nAll checks passed."
exit 0
