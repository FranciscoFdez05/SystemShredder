# ============================================================================
#  package.ps1 - Genera en dist\ los archivos de una versión
# ----------------------------------------------------------------------------
#  Instalador, portable y línea de comandos para x64, x86 y arm64, más
#  SHA256SUMS. Requiere Visual Studio con las herramientas de C++.
#  Uso:  .\package.ps1 [-Arch x64] [-Sign]
# ============================================================================
param([string[]]$Arch = @('x64', 'x86', 'arm64'), [switch]$Sign)

$ErrorActionPreference = 'Stop'
$version = (Select-String (Join-Path $PSScriptRoot 'src\version.h') -Pattern 'FT_VERSION\s+"([\d.]+)"').Matches[0].Groups[1].Value
$dist = Join-Path $PSScriptRoot 'dist'
if (Test-Path $dist) { Remove-Item $dist -Recurse -Force }
New-Item -ItemType Directory $dist | Out-Null

# Cada arquitectura se compila a la vez que las demás.
$jobs = foreach ($a in $Arch) {
    Start-Job -Name $a -ArgumentList $PSScriptRoot, $a, $dist, $version, $Sign.IsPresent -ScriptBlock {
        param($root, $a, $dist, $version, $sign)
        $ErrorActionPreference = 'Stop'
        $out = "$root\build\$a"
        & "$root\build.ps1" -VisualStudio -Arch $a -OutDir $out -Sign:$sign
        & "$root\build.ps1" -VisualStudio -Arch $a -OutDir $out -Setup -Sign:$sign
        Copy-Item "$out\setup.exe"     "$dist\SystemShredder-$version-win-$a-setup.exe"
        Copy-Item "$out\ForceTool.exe" "$dist\SystemShredder-$version-win-$a-portable.exe"
        Copy-Item "$out\ftool.exe"     "$dist\systemshredder-cli-$version-win-$a.exe"
    }
}
try { $jobs | Receive-Job -Wait } finally { $jobs | Remove-Job -Force }

$sums = Get-ChildItem $dist -Filter *.exe | Sort-Object Name | ForEach-Object {
    "$((Get-FileHash $_.FullName).Hash.ToLower()) *$($_.Name)"
}
[IO.File]::WriteAllText("$dist\SHA256SUMS", ($sums -join "`n") + "`n")
Write-Host "Archivos de la versión $version en $dist" -ForegroundColor Green
