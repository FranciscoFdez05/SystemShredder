# ============================================================================
#  uninstall.ps1 - Desinstalador de ForceTool / SystemShredder
# ----------------------------------------------------------------------------
#  - Elimina el menu contextual del registro.
#  - Borra C:\Windows\ForceTool.exe.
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

$dest = Join-Path $env:WINDIR 'ForceTool.exe'

Write-Host "== Desinstalando ForceTool / SystemShredder ==" -ForegroundColor Cyan

# --- Quitar menu contextual ------------------------------------------------
reg.exe delete "HKEY_CLASSES_ROOT\*\shell\ForceToolMenu" /f 2>$null | Out-Null
Write-Host "Menu contextual eliminado." -ForegroundColor Green

# --- Borrar ejecutable -----------------------------------------------------
if (Test-Path $dest) {
    try {
        Remove-Item $dest -Force
        Write-Host "Ejecutable eliminado: $dest" -ForegroundColor Green
    } catch {
        Write-Host "No se pudo borrar $dest (puede estar en uso). Reinicie e intente de nuevo." -ForegroundColor Yellow
    }
} else {
    Write-Host "No habia ejecutable en $dest." -ForegroundColor Yellow
}

Write-Host ""
Write-Host "Desinstalacion completada." -ForegroundColor Cyan
Read-Host "Pulsa ENTER para salir"
