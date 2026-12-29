# ============================================================================
#  uninstall.ps1 - Desinstalador de ForceTool / SystemShredder
# ----------------------------------------------------------------------------
#  Equivale a Configuracion > Aplicaciones > SystemShredder > Desinstalar.
# ============================================================================
$exe = Join-Path $env:ProgramFiles 'SystemShredder\ForceTool.exe'
if (Test-Path $exe) { Start-Process $exe gui-uninstall }
else { Write-Host 'SystemShredder no esta instalado.' -ForegroundColor Yellow; Read-Host 'Pulsa ENTER para salir' }
