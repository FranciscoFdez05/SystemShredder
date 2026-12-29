# ============================================================================
#  install.ps1 - Instalador de ForceTool / SystemShredder
# ----------------------------------------------------------------------------
#  Solo hace falta si parte del codigo fuente: compila (si es necesario) y abre
#  el instalador. Con ForceTool.exe ya compilado, basta con hacerle doble clic.
#
#  Uso:  clic derecho -> "Ejecutar con PowerShell"   (pedira admin)
#        o bien:  powershell -ExecutionPolicy Bypass -File install.ps1
# ============================================================================

$ErrorActionPreference = 'Stop'
$dir     = Split-Path -Parent $MyInvocation.MyCommand.Definition
$exe     = Join-Path $dir 'ForceTool.exe'
$cli     = Join-Path $dir 'ftool.exe'

# --- Compilar si hace falta ------------------------------------------------
if (-not (Test-Path $exe) -or -not (Test-Path $cli)) {
    Write-Host "Faltan los ejecutables; intentando compilar..." -ForegroundColor Yellow
    & (Join-Path $dir 'build.ps1')
}

Start-Process $exe gui-install
