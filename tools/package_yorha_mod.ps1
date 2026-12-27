# Packages a NierFramework mod as a YoRHa Protocol mod (zip for the launcher's mod list / a manual install).
# Usage: powershell -ExecutionPolicy Bypass -File tools\package_yorha_mod.ps1 -Mod mods\NierAutomata-PodPilot [-Out build\dist]
#
# The mod folder is laid out like the game folder (nierframework/autorun/*.lua, nierframework/plugins/*.dll) and has a
# mod.toml at its root with the host's keys only, including requires = ["nierframework"] (src/core/YorhaMods.hpp).
# Result: <Out>/<folder>-<version>-YoRHaProtocol.zip = <id>/mod.toml + <id>/nierframework/** (+ README/LICENSE),
# installed as nams/mods/<id>/.
param([Parameter(Mandatory = $true)][string]$Mod, [string]$Out = "")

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

$stage = Join-Path ([System.IO.Path]::GetTempPath()) "nierfw-yp-$id"
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
$dst = Join-Path $stage $id
New-Item -ItemType Directory -Force $dst | Out-Null
Copy-Item $manifest $dst
Copy-Item $fw $dst -Recurse
foreach ($doc in @("README.md", "README.txt", "LICENSE", "LICENSE.txt")) {
    $p = Join-Path $mod $doc
    if (Test-Path $p) { Copy-Item $p $dst }
}
# Never ship the user's settings or logs that a test run may have left next to the scripts.
Get-ChildItem $dst -Recurse -Include *.cfg, *.log | Remove-Item -Force

$zip = Join-Path $Out "$(Split-Path $mod -Leaf)-$version-YoRHaProtocol.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
# Entries with '/' (Compress-Archive of PowerShell 5.1 writes '\', which other unzip tools keep in the file name).
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$archive = [System.IO.Compression.ZipFile]::Open($zip, [System.IO.Compression.ZipArchiveMode]::Create)
try {
    foreach ($f in Get-ChildItem $stage -Recurse -File) {
        $rel = $f.FullName.Substring($stage.Length).TrimStart('\').Replace('\', '/')
        [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $f.FullName, $rel) | Out-Null
    }
} finally {
    $archive.Dispose()
}
Remove-Item -Recurse -Force $stage
Write-Host "Packaged $zip (installs as nams/mods/$id/)"
