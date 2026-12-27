# Packages a NierFramework mod for Nexus: one zip for the normal install and one for YoRHa Protocol.
# Usage: powershell -ExecutionPolicy Bypass -File tools\package_mod.ps1 -Mod mods\NierAutomata-PodPilot [-Out build\dist]
#
# The mod folder is laid out like the game folder (nierframework/autorun/*.lua, nierframework/plugins/*.dll) and has a
# mod.toml at its root with the host's keys only, including requires = ["nierframework"] (src/core/YorhaMods.hpp).
# Results in <Out>:
#   <folder>-<version>.zip               = nierframework/**                         (unzip next to NieRAutomata.exe)
#   <folder>-<version>-YoRHaProtocol.zip = <id>/mod.toml + <id>/nierframework/**   (drop on the launcher -> nams/mods/<id>/)
#                                          + README/LICENSE + an empty <id>/data/core/ folder: the launcher only accepts
#                                          a mod with files it knows (a DLL, data/<game folder>/, entities/); with it the mod
#                                          is listed as a "Scripting" mod. Nothing is mounted from an empty folder.
# A mod with a CMakeLists.txt (native plugin built with the framework) gets the DLLs of build/mods/<folder>/<Config>/ in
# nierframework/plugins/: build that config first.
param([Parameter(Mandatory = $true)][string]$Mod, [string]$Out = "", [string]$Config = "Release")

$ErrorActionPreference = "Stop"
$root = Resolve-Path (Join-Path $PSScriptRoot "..")
$mod = Resolve-Path $Mod
if (!$Out) { $Out = Join-Path $root "build\dist" }
New-Item -ItemType Directory -Force $Out | Out-Null

function Fail([string]$msg) { Write-Host "ERROR: $msg"; exit 1 }

$manifest = Join-Path $mod "mod.toml"
if (!(Test-Path $manifest)) { Fail "$manifest is missing" }
$text = Get-Content $manifest -Raw

# Same checks as the host (an unknown key makes it skip the mod).
$known = @("id", "display_name", "author", "issues_url", "support_url", "version", "nams_min_version", "plugin",
    "requires_plugins", "requires", "replaces")
foreach ($line in ($text -split "`r?`n")) {
    $l = $line.Trim()
    if ($l -eq "" -or $l.StartsWith("#") -or $l.StartsWith('"') -or $l.StartsWith("]")) { continue }
    if ($l.StartsWith("[")) { Fail "mod.toml: no [tables], every key goes at the top level" }
    if ($l -match '^([A-Za-z0-9_\-]+)\s*=') {
        if ($known -notcontains $Matches[1]) { Fail "mod.toml: unknown key '$($Matches[1])' (YoRHa Protocol would skip the mod)" }
    }
}
if ($text -notmatch '(?m)^\s*id\s*=\s*"([^"]+)"') { Fail "mod.toml: no id" }
$id = $Matches[1]
if ($id -notmatch '^[a-z0-9_]+$') { Fail "mod.toml: id '$id' must be lower case letters, digits and _ (the host's own rule)" }
if ($text -notmatch '(?m)^\s*version\s*=\s*"([^"]+)"') { Fail "mod.toml: no version" }
$version = $Matches[1]
if ($text -notmatch '(?s)requires\s*=\s*\[[^\]]*"nierframework"') { Fail "mod.toml: requires = [`"nierframework`"] is missing" }
if ($text -match '(?m)^\s*plugin\s*=') { Fail "mod.toml: no 'plugin' (that DLL would be loaded by the host; framework plugins go in nierframework/plugins/)" }

$fw = Join-Path $mod "nierframework"
if (!(Test-Path $fw)) { Fail "$fw is missing" }

$plugins = @()
if (Test-Path (Join-Path $mod "CMakeLists.txt")) {
    $built = Join-Path $root "build\mods\$(Split-Path $mod -Leaf)\$Config"
    $plugins = @(Get-ChildItem (Join-Path $built "*.dll") -ErrorAction SilentlyContinue)
    if ($plugins.Count -eq 0) { Fail "no plugin DLL in $built (build $Config first)" }
}

. (Join-Path $PSScriptRoot "Zip.ps1")

$stage = Join-Path ([System.IO.Path]::GetTempPath()) "nierfw-package-$id"
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
$normal = Join-Path $stage "normal"
$yorha = Join-Path $stage "yorha"
$dst = Join-Path $yorha $id
New-Item -ItemType Directory -Force $normal, $dst, (Join-Path $dst "data\core") | Out-Null
Copy-Item $fw $normal -Recurse
Copy-Item $manifest $dst
Copy-Item $fw $dst -Recurse
foreach ($dir in @((Join-Path $normal "nierframework\plugins"), (Join-Path $dst "nierframework\plugins"))) {
    foreach ($p in $plugins) {
        New-Item -ItemType Directory -Force $dir | Out-Null
        Copy-Item $p.FullName $dir
    }
}
foreach ($doc in @("README.md", "README.txt", "LICENSE", "LICENSE.txt")) {
    $p = Join-Path $mod $doc
    if (Test-Path $p) { Copy-Item $p $dst }
}
# Never ship the user's settings or logs that a test run may have left next to the scripts.
Get-ChildItem $stage -Recurse -Include *.cfg, *.log | Remove-Item -Force

$name = Split-Path $mod -Leaf
$zip_normal = Join-Path $Out "$name-$version.zip"
$zip_yorha = Join-Path $Out "$name-$version-YoRHaProtocol.zip"
Write-Zip $normal $zip_normal
Write-Zip $yorha $zip_yorha
Remove-Item -Recurse -Force $stage
Write-Host "Packaged $zip_normal (unzip next to NieRAutomata.exe)"
Write-Host "Packaged $zip_yorha (drop on the YoRHa Protocol launcher: nams/mods/$id/)"
