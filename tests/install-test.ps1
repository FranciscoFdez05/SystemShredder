# ============================================================================
#  install-test.ps1 - Instalación, actualización y desinstalación
# ----------------------------------------------------------------------------
#  Cambia el sistema de verdad: solo se ejecuta en una máquina de usar y tirar
#  (GitHub Actions) y como administrador.
# ============================================================================
param([Parameter(Mandatory)][string]$Setup, [Parameter(Mandatory)][string]$Arch)

$ErrorActionPreference = 'Stop'
if ($env:GITHUB_ACTIONS -ne 'true') { throw 'Solo para GitHub Actions: modifica el sistema.' }

$dir    = "$env:ProgramFiles\SystemShredder"
$uninst = 'HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\SystemShredder'
$menu   = 'HKLM:\Software\Classes\*\shell\ForceToolMenu'
$envKey = 'HKLM:\SYSTEM\CurrentControlSet\Control\Session Manager\Environment'
$start  = Join-Path ([Environment]::GetFolderPath('CommonPrograms')) 'SystemShredder.lnk'
$desk   = Join-Path ([Environment]::GetFolderPath('CommonDesktopDirectory')) 'SystemShredder.lnk'
$send   = Join-Path ([Environment]::GetFolderPath('SendTo')) 'SystemShredder.lnk'
$version = [regex]::Match($Setup, '-(\d+\.\d+\.\d+)-win-').Groups[1].Value
$script:fail = 0

function Check($name, $cond) {
    if ($cond) { Write-Host "  ok    $name" -ForegroundColor Green }
    else { $script:fail++; Write-Host "  FALLO $name" -ForegroundColor Red }
}
function Get-SystemPath { (Get-Item $envKey).GetValue('Path', '', 'DoNotExpandEnvironmentNames') }
function Start-Setup([string]$file, [string]$arguments) {
    $p = Start-Process $file $arguments -PassThru
    if (-not $p.WaitForExit(60000)) { $p.Kill(); throw "Sin respuesta: $file $arguments" }
    $p.ExitCode
}

$path0 = Get-SystemPath
if ($Arch -eq 'x86') {
    Check 'la versión de 32 bits no se instala en un Windows de 64' ((Start-Setup $Setup 'gui-install -y') -eq 1)
    Check 'no deja nada' (-not (Test-Path -LiteralPath $menu) -and (Get-SystemPath) -eq $path0 -and
        -not (Get-ChildItem $dir, "${env:ProgramFiles(x86)}\SystemShredder" -File -ErrorAction SilentlyContinue))
    exit [int]($fail -gt 0)
}

Write-Host 'versión anterior (2.0)'
# La 2.0 era un ForceTool.exe copiado en Windows más este .reg. Del programa solo
# importa que el archivo esté ahí, así que lo sustituye una copia cualquiera.
$ErrorActionPreference = 'Continue'
New-Item -ItemType Directory old -Force | Out-Null
git fetch -q --depth 1 origin tag V2.0
git --work-tree=old checkout -q V2.0 -- ActivarMenu.reg
Copy-Item $Setup "$env:SystemRoot\ForceTool.exe"
reg.exe import old\ActivarMenu.reg 2>$null
Check 'queda instalada' ((Test-Path "$env:SystemRoot\ForceTool.exe") -and (Test-Path -LiteralPath "$menu\shell\02Shred"))
# Dato ajeno que debe sobrevivir: otro programa abre los .sfv.
New-Item 'HKLM:\Software\Classes\.sfv' -Value 'Otro.Programa' -Force | Out-Null

Write-Host 'actualización'
Check 'el instalador termina bien' ((Start-Setup $Setup 'gui-install -y desktop') -eq 0)
Check 'no queda la 2.0' (-not (Test-Path "$env:SystemRoot\ForceTool.exe") -and -not (Test-Path -LiteralPath "$menu\shell\02Shred"))
Check 'programas y licencia' (@('ForceTool.exe', 'ftool.exe', 'LICENSE.txt' | Where-Object { Test-Path "$dir\$_" }).Count -eq 3)
Check 'menú Inicio, escritorio y Enviar a' (@($start, $desk, $send | Where-Object { Test-Path $_ }).Count -eq 3)
$u = Get-ItemProperty $uninst
Check 'datos del desinstalador' ($u.DisplayVersion -eq $version -and $u.Publisher -eq 'FranciscoFdez05' -and
    $u.HelpLink -like '*/issues' -and $u.URLInfoAbout -eq 'https://github.com/FranciscoFdez05')
Check 'menú contextual' ((Get-Item -LiteralPath "$menu\shell\07Shred\command").GetValue('') -eq "`"$dir\ForceTool.exe`" gui-shred `"%1`"")
Check 'no sustituye al programa de los .sfv' ((Get-Item 'HKLM:\Software\Classes\.sfv').GetValue('') -eq 'Otro.Programa')
[IO.File]::WriteAllText("$PWD\abc.txt", 'abc')
$out = & "$dir\ftool.exe" hash abc.txt -q
Check 'ftool instalado funciona' ($out -like 'ba7816bf*')

Write-Host 'reinstalación encima'
Check 'termina bien' ((Start-Setup $Setup 'gui-install -y') -eq 0)
Check 'conserva el icono del escritorio' (Test-Path $desk)
Check 'una sola instalación' (@(Get-ChildItem (Split-Path $uninst), 'HKLM:\Software\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall' |
    Where-Object { $_.GetValue('DisplayName') -like '*SystemShredder*' }).Count -eq 1)
Check 'una sola entrada en el PATH' (@((Get-SystemPath) -split ';' | Where-Object { $_ -eq $dir }).Count -eq 1)

Write-Host 'desinstalación'
Check 'termina bien' ((Start-Setup "$dir\ForceTool.exe" 'gui-uninstall -y') -eq 0)
Check 'no queda nada' (-not (@($dir, $start, $desk, $send, $uninst) | Where-Object { Test-Path $_ }) -and -not (Test-Path -LiteralPath $menu))
Check 'PATH como estaba' ((Get-SystemPath).TrimEnd(';') -eq $path0.TrimEnd(';'))
Check 'respeta el programa de los .sfv' ((Get-Item 'HKLM:\Software\Classes\.sfv').GetValue('') -eq 'Otro.Programa')
exit [int]($fail -gt 0)
