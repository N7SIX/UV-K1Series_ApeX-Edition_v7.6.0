$cFiles = Get-ChildItem -Path 'D:\N7SIX\Software\Quansheng\UV-K1Series_ApeX-Edition_v7.6.0\App' -Recurse -Filter '*.c'
$hFiles = Get-ChildItem -Path 'D:\N7SIX\Software\Quansheng\UV-K1Series_ApeX-Edition_v7.6.0\App' -Recurse -Filter '*.h'
$files = $cFiles + $hFiles
foreach ($file in $files) {
    try {
        [System.IO.File]::ReadAllText($file.FullName, [System.Text.Encoding]::UTF8) | Out-Null
    } catch {
        Write-Host $file.Name ': ' $_.Exception.Message
    }
}