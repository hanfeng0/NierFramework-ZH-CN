# Packages the NierFramework release for Nexus, from a Release build (build_vs2022.bat Release).
# Usage: powershell -ExecutionPolicy Bypass -File tools\package_framework.ps1 [-Config Release] [-Out build\dist]
# Results in <Out>:
#   NierFramework-<version>.zip               = dinput8.dll + nierframework/config.ini + nierframework/docs/
#   NierFramework-<version>-YoRHaProtocol.zip = nierframework/ with mod.toml + nierframework.dll + docs/ (no config.ini:
#                                               the defaults are used), for the launcher's drop install
param([string]$Config = "Release", [string]$Out = "")

$ErrorActionPreference = "Stop"
$root = Resolve-Path (Join-Path $PSScriptRoot "..")
if (!$Out) { $Out = Join-Path $root "build\dist" }
New-Item -ItemType Directory -Force $Out | Out-Null
. (Join-Path $PSScriptRoot "Zip.ps1")

function Fail([string]$msg) { Write-Host "ERROR: $msg"; exit 1 }

$version_line = Get-Content (Join-Path $root "src\core\Version.hpp") | Where-Object { $_ -match 'NIERFW_VERSION_STRING "([0-9.]+)"' }
if (!$version_line) { Fail "no version in src/core/Version.hpp" }
$version = $Matches[1]

$dll = Join-Path $root "build\src\$Config\dinput8.dll"
$yorha = Join-Path $root "build\yorha\$Config\nams\mods\nierframework"
foreach ($f in @($dll, (Join-Path $yorha "nierframework.dll"), (Join-Path $yorha "mod.toml"))) {
    if (!(Test-Path $f)) { Fail "$f is missing (build $Config first)" }
}
if ((Get-Content (Join-Path $yorha "mod.toml") -Raw) -notmatch "version = `"$version`"") {
    Fail "build\yorha\$Config\...\mod.toml is not version $version (build $Config again)"
}
$docs = @((Join-Path $root "LICENSE"), (Join-Path $root "THIRD_PARTY_NOTICES.md"), (Join-Path $root "docs\lua-api.html"))

$stage = Join-Path ([System.IO.Path]::GetTempPath()) "nierfw-package-framework"
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
$normal = Join-Path $stage "normal"
$yp = Join-Path $stage "yorha"
New-Item -ItemType Directory -Force (Join-Path $normal "nierframework\docs"), (Join-Path $yp "nierframework\docs") | Out-Null
Copy-Item $dll $normal
Copy-Item (Join-Path $root "data\nierframework\config.ini") (Join-Path $normal "nierframework")
Copy-Item $docs (Join-Path $normal "nierframework\docs")
Copy-Item (Join-Path $yorha "nierframework.dll"), (Join-Path $yorha "mod.toml") (Join-Path $yp "nierframework")
Copy-Item $docs (Join-Path $yp "nierframework\docs")

$zip_normal = Join-Path $Out "NierFramework-$version.zip"
$zip_yorha = Join-Path $Out "NierFramework-$version-YoRHaProtocol.zip"
Write-Zip $normal $zip_normal
Write-Zip $yp $zip_yorha
Remove-Item -Recurse -Force $stage
Write-Host "Packaged $zip_normal"
Write-Host "Packaged $zip_yorha"
