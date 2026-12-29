# ============================================================================
#  build.ps1 - Compila ForceTool.exe (GUI) y ftool.exe (consola)
# ----------------------------------------------------------------------------
#  Usa MinGW-w64 (gcc + windres) si está en el PATH; si no, Visual Studio.
#  Uso:  powershell -ExecutionPolicy Bypass -File build.ps1
#
#  -Arch x86|arm64   Otra arquitectura (con Visual Studio).
#  -OutDir <carpeta> Dónde dejar los programas; por defecto, aquí.
#  -Setup            Crea setup.exe con los dos programas que ya hay en OutDir.
# ============================================================================
param(
    [switch]$Sign,   # firma los ejecutables con sign.ps1
    [ValidateSet('x64', 'x86', 'arm64')][string]$Arch = 'x64',
    [string]$OutDir = $PSScriptRoot,
    [switch]$Setup,
    [switch]$VisualStudio   # no usar MinGW aunque esté instalado
)

$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$OutDir = (New-Item -ItemType Directory $OutDir -Force).FullName
$libs = 'advapi32','user32','gdi32','kernel32','shell32','bcrypt','rstrtmgr','comctl32','ole32','wintrust','crypt32','ntdll','uuid','shlwapi'
$tmp  = Join-Path ([IO.Path]::GetTempPath()) ("ftbuild-" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory $tmp | Out-Null

# Nombre, subsistema (MinGW y Visual Studio) y definición para resource.rc.
$targets = @(if ($Setup) { , @('setup.exe', '-mwindows', 'WINDOWS', 'FT_SETUP') }
           else { @('ForceTool.exe', '-mwindows', 'WINDOWS', 'FT_GUI'), @('ftool.exe', '-mconsole', 'CONSOLE', 'FT_CLI') })
if ($Setup) {
    Copy-Item (Join-Path $OutDir 'ForceTool.exe') "$tmp\payload-gui.exe"
    Copy-Item (Join-Path $OutDir 'ftool.exe') "$tmp\payload-cli.exe"
}

function Test-Step($what) { if ($LASTEXITCODE -ne 0) { throw "Fallo al compilar: $what" } }

Push-Location $root
try {
    if (-not $VisualStudio -and $Arch -eq 'x64' -and (Get-Command gcc -ErrorAction SilentlyContinue) -and (Get-Command windres -ErrorAction SilentlyContinue)) {
        Write-Host 'Compilando con MinGW-w64...' -ForegroundColor Cyan
        $src = (Get-ChildItem src\*.c).FullName
        foreach ($t in $targets) {
            & windres src/resource.rc -O coff -o "$tmp\resource.o" -I src -I $tmp "-D$($t[3])"
            Test-Step 'recursos'
            & gcc -O2 -s -Wall -Wextra -std=c11 -D_WIN32_WINNT=0x0A00 -DUNICODE -D_UNICODE $t[1] $src "$tmp\resource.o" `
                -o "$tmp\$($t[0])" ($libs | ForEach-Object { "-l$_" })
            Test-Step $t[0]
        }
    } else {
        $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
        $vs = if (Test-Path $vswhere) {
            & $vswhere -latest -products * -requires $(if ($Arch -eq 'arm64') { 'Microsoft.VisualStudio.Component.VC.Tools.ARM64' } else { 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64' }) -property installationPath
        }
        if (-not $vs) { throw 'No se encontró MinGW-w64 (gcc) ni Visual Studio con las herramientas de C++.' }
        $vcvars = @{ x64 = 'x64'; x86 = 'x64_x86'; arm64 = 'x64_arm64' }[$Arch]
        Write-Host "Compilando para $Arch con Visual Studio ($vs)..." -ForegroundColor Cyan
        $bat = @(
            '@echo off'
            'chcp 65001 >nul'
            "set `"PATH=%PATH%;$(Split-Path $vswhere)`""
            "call `"$vs\VC\Auxiliary\Build\vcvarsall.bat`" $vcvars >nul || exit /b 1"
            "cl /nologo /c /MP /O2 /GL /MT /W4 /utf-8 /std:c11 /D_CRT_SECURE_NO_WARNINGS /D_WIN32_WINNT=0x0A00 /DUNICODE /D_UNICODE /Fo`"$tmp\\`" src\*.c || exit /b 1"
        )
        $lib = ($libs | ForEach-Object { "$_.lib" }) -join ' '
        foreach ($t in $targets) {
            $bat += "rc /nologo /d $($t[3]) /I src /I `"$tmp`" /fo `"$tmp\resource.res`" src\resource.rc || exit /b 1"
            $bat += "link /nologo /LTCG /OPT:REF /OPT:ICF /SUBSYSTEM:$($t[2]) /ENTRY:mainCRTStartup /OUT:`"$tmp\$($t[0])`" `"$tmp\*.obj`" `"$tmp\resource.res`" $lib || exit /b 1"
        }
        [IO.File]::WriteAllLines("$tmp\build.cmd", $bat, (New-Object Text.UTF8Encoding $false))
        & cmd.exe /d /c "$tmp\build.cmd"
        Test-Step 'Visual Studio'
    }
    # Solo se reemplazan los ejecutables anteriores si todo ha compilado.
    $names = $targets | ForEach-Object { $_[0] }
    $names | ForEach-Object { Move-Item "$tmp\$_" $OutDir -Force }
    Write-Host "Compilado: $($names -join ' y ')" -ForegroundColor Green
    if ($Sign) { & (Join-Path $root 'sign.ps1') -Files ($names | ForEach-Object { Join-Path $OutDir $_ }) }
} finally {
    Pop-Location
    Remove-Item $tmp -Recurse -Force -ErrorAction SilentlyContinue
}
