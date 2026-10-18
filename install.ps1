# ============================================================================
#  install.ps1 - Instalador de ForceTool / SystemShredder
# ----------------------------------------------------------------------------
#  - Compila ForceTool.exe si no existe y hay gcc disponible.
#  - Copia ForceTool.exe a C:\Windows\.
#  - Registra el menu contextual (ActivarMenu.reg).
#
#  Uso:  clic derecho -> "Ejecutar con PowerShell"   (se auto-eleva a admin)
#        o bien:  powershell -ExecutionPolicy Bypass -File install.ps1
# ============================================================================

# --- Auto-elevacion a Administrador ---------------------------------------
$isAdmin = ([Security.Principal.WindowsPrincipal] `
    [Security.Principal.WindowsIdentity]::GetCurrent()
).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)

if (-not $isAdmin) {
    Write-Host "Se requieren permisos de administrador. Elevando..." -ForegroundColor Yellow
    Start-Process powershell.exe -Verb RunAs `
        -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`""
    exit
}

$ErrorActionPreference = 'Stop'
$dir     = Split-Path -Parent $MyInvocation.MyCommand.Definition
$exe     = Join-Path $dir 'ForceTool.exe'
$regFile = Join-Path $dir 'ActivarMenu.reg'
$dest    = Join-Path $env:WINDIR 'ForceTool.exe'

Write-Host "== Instalando ForceTool / SystemShredder ==" -ForegroundColor Cyan

# --- Compilar si hace falta ------------------------------------------------
if (-not (Test-Path $exe)) {
    Write-Host "No se encontro ForceTool.exe; intentando compilar..." -ForegroundColor Yellow
    $gcc = Get-Command gcc -ErrorAction SilentlyContinue
    if (-not $gcc) {
        Write-Error "No hay ForceTool.exe ni gcc disponible. Compilelo con 'make' (MSYS2/MinGW) y vuelva a ejecutar."
        exit 1
    }
    $sources = (Get-ChildItem (Join-Path $dir 'src\*.c')).FullName
    $res = Join-Path $dir 'src\resource.o'
    & windres (Join-Path $dir 'src\resource.rc') -O coff -o $res -I (Join-Path $dir 'src')
    if ($LASTEXITCODE -ne 0) { Write-Error "La compilacion del recurso fallo."; exit 1 }
    & gcc -O2 -s -std=c11 -D_WIN32_WINNT=0x0600 -mwindows $sources $res -o $exe `
        -ladvapi32 -luser32 -lkernel32 -lshell32 -lbcrypt -lrstrtmgr -lcomctl32 -lole32
    if ($LASTEXITCODE -ne 0) { Write-Error "La compilacion fallo."; exit 1 }
    Write-Host "Compilado correctamente." -ForegroundColor Green
}

# --- Copiar ejecutable -----------------------------------------------------
Copy-Item $exe $dest -Force
Write-Host "Copiado a: $dest" -ForegroundColor Green

# --- Registrar menu contextual ---------------------------------------------
if (-not (Test-Path $regFile)) { Write-Error "No se encontro ActivarMenu.reg."; exit 1 }
$p = Start-Process reg.exe -ArgumentList "import `"$regFile`"" -Wait -PassThru -NoNewWindow
if ($p.ExitCode -ne 0) { Write-Error "La importacion del registro fallo."; exit 1 }
Write-Host "Menu contextual registrado." -ForegroundColor Green

Write-Host ""
Write-Host "Instalacion completada." -ForegroundColor Cyan
Write-Host "Haz clic derecho sobre un archivo -> SystemShredder."
Write-Host "Prueba en consola:  ForceTool.exe version"
Write-Host ""
Read-Host "Pulsa ENTER para salir"
