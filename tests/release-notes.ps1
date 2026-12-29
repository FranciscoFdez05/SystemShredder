# Descripción de la release: la sección de CHANGELOG.md más .github\instalacion.md.
param([Parameter(Mandatory)][string]$Version, [Parameter(Mandatory)][string]$Out)

$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$log = [IO.File]::ReadAllText("$root\CHANGELOG.md") -replace "`r"
$m = [regex]::Match($log, "(?ms)^## $([regex]::Escape($Version)) - \d{4}-\d\d-\d\d\n+(.*?)(?=^## |\z)")
if (-not $m.Success) { throw "CHANGELOG.md no tiene la versión $Version con su fecha." }
$install = [IO.File]::ReadAllText("$root\.github\instalacion.md") -replace "`r" -replace '\{version\}', $Version
[IO.File]::WriteAllText((Join-Path (Get-Location) $Out), $m.Groups[1].Value.Trim() + "`n`n" + $install)
