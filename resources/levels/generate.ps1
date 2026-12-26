$files = Get-ChildItem -Path $PWD -File -Filter "*.txt" | Sort-Object {
    $name = [System.IO.Path]::GetFileNameWithoutExtension($_.Name)
    $number = 0

    if ([int]::TryParse($name, [ref]$number)) {
        $number
    }
    else {
        [int]::MaxValue
    }
}, Name

$lines = @(
    "static const std::unordered_map<int, std::string> g_levelHashes = {"
)

foreach ($file in $files) {
    $name = [System.IO.Path]::GetFileNameWithoutExtension($file.Name)

    $id = 0
    if (-not [int]::TryParse($name, [ref]$id)) {
        Write-Warning "Skipping '$($file.Name)': filename is not a number."
        continue
    }

    $hash = (Get-FileHash $file.FullName -Algorithm SHA256).Hash.ToLower()

    $lines += "    {$id, `"$hash`"},"
}

$lines += "};"

$result = $lines -join "`r`n"
Write-Host $result -ForegroundColor Cyan

Set-Clipboard -Value $result

Write-Host "`nCopied to clipboard!" -ForegroundColor Green
