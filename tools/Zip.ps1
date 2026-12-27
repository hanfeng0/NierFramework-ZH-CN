# Write-Zip <folder> <zip>: zips the contents of <folder> with '/' in entry names (Compress-Archive of PowerShell 5.1
# writes '\', which other unzip tools keep in the file name) and with entries for empty folders. Dot-source it.
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
function Write-Zip([string]$from, [string]$zip) {
    if (Test-Path $zip) { Remove-Item -Force $zip }
    $archive = [System.IO.Compression.ZipFile]::Open($zip, [System.IO.Compression.ZipArchiveMode]::Create)
    try {
        foreach ($item in Get-ChildItem $from -Recurse) {
            $rel = $item.FullName.Substring($from.Length).TrimStart('\').Replace('\', '/')
            if (!$item.PSIsContainer) {
                [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $item.FullName, $rel) | Out-Null
            } elseif (!(Get-ChildItem $item.FullName -Force)) {
                $archive.CreateEntry("$rel/") | Out-Null
            }
        }
    } finally {
        $archive.Dispose()
    }
}
