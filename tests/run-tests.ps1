# ============================================================================
#  run-tests.ps1 - Pruebas de extremo a extremo de ftool.exe
# ----------------------------------------------------------------------------
#  Solo modifica archivos creados por la propia prueba, dentro de una carpeta
#  temporal, y solo cierra procesos que ella misma inicia. No requiere admin.
#
#  Norma: nunca pasar --recursive, --force ni -y con rutas reales del sistema.
# ============================================================================
param([string]$Exe = (Join-Path $PSScriptRoot '..\ftool.exe'))

# GitHub Actions usa 'Stop', que cortaría la prueba con cada error provocado.
$ErrorActionPreference = 'Continue'
$Exe = (Resolve-Path $Exe).Path
$dir = Join-Path ([IO.Path]::GetTempPath()) ('ftool test ñ ' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory $dir -ErrorAction Stop | Out-Null
Push-Location -LiteralPath $dir -ErrorAction Stop
[Console]::OutputEncoding = [Text.Encoding]::UTF8
$env:FTOOL_LANG = 'es'
$script:fail = 0; $script:n = 0

# Ejecuta ftool y deja el código en $rc y la salida (stdout) en $out.
function Run { $script:out = (& $Exe @args 2>$null) -join "`n"; $script:rc = $LASTEXITCODE }
function Check($name, $cond) {
    $script:n++
    if ($cond) { Write-Host "  ok    $name" -ForegroundColor Green }
    else { $script:fail++; Write-Host "  FALLO $name (rc=$rc)`n$out" -ForegroundColor Red }
}

try {
    [IO.File]::WriteAllText("$dir\abc.txt", 'abc')
    [IO.File]::WriteAllText("$dir\vacío.txt", '')
    $big = New-Object byte[] (9MB + 13)          # más de dos bloques de lectura
    (New-Object Random 1).NextBytes($big)
    [IO.File]::WriteAllBytes("$dir\big.bin", $big)

    Write-Host 'hash'
    foreach ($a in 'MD5','SHA1','SHA256','SHA384','SHA512') {
        foreach ($f in 'abc.txt','vacío.txt','big.bin') {
            Run hash $f --algo $a -q
            $want = (Get-FileHash -LiteralPath "$dir\$f" -Algorithm $a).Hash.ToLower()
            Check "$a de $f" ($rc -eq 0 -and $out -eq "$want  $f")
        }
    }
    Run hash abc.txt --algo crc32 -q;       Check 'CRC32 conocido' ($out -eq '352441c2  abc.txt')
    Run hash abc.txt --algo all -q;         Check 'todos los algoritmos' (($out -split "`n").Count -eq 7)
    Run hash abc.txt --algo nada;           Check 'algoritmo desconocido' ($rc -eq 1)
    Run hash noexiste;                      Check 'archivo inexistente' ($rc -eq 2)
    Run hash abc.txt noexiste;              Check 'resultado parcial' ($rc -eq 4)
    $s = [IO.File]::Open("$dir\abc.txt", 'Open', 'ReadWrite', 'ReadWrite')
    Run hash abc.txt;                       Check 'archivo abierto por otro programa' ($rc -eq 0)
    $s.Lock(0, 3)
    Run hash abc.txt;                       Check 'un error de lectura no da un hash' ($rc -eq 3 -and $out -eq '')
    $s.Close()

    Write-Host 'verify / check / compare'
    $sha = (Get-FileHash "$dir\abc.txt").Hash
    Run verify abc.txt $sha;                Check 'coincide (mayúsculas)' ($rc -eq 0)
    Run verify abc.txt "sha256:$sha";       Check 'coincide (con prefijo)' ($rc -eq 0)
    Run verify abc.txt 900150983cd24fb0d6963f7d28e17f72; Check 'detecta MD5' ($rc -eq 0)
    Run verify big.bin $sha;                Check 'no coincide' ($rc -eq 7)
    Run verify abc.txt 1234;                Check 'hash no válido' ($rc -eq 1)
    Run verify abc.txt;                     Check 'sin hash ni sidecar' ($rc -eq 1)
    [IO.File]::WriteAllText("$dir\abc.txt.sha256", "$sha  abc.txt`r`n")
    Run verify abc.txt;                     Check 'usa el sidecar' ($rc -eq 0)
    Run hash *.txt big.bin --out SUMS;      Check 'genera sumas' ($rc -eq 0 -and (Get-Content SUMS).Count -eq 3)
    Run hash * --out SUMS -y;               Check 'no se incluye a sí mismo' ($rc -eq 0 -and -not (Select-String SUMS -Pattern 'SUMS' -Quiet))
    Run check SUMS;                         Check 'comprueba sumas' ($rc -eq 0)
    Push-Location ..
    Run check "$dir\SUMS";                  Check 'rutas relativas a las sumas' ($rc -eq 0)
    Pop-Location
    "SHA256 (abc.txt) = $sha" | Out-File bsd.txt -Encoding unicode
    Run check bsd.txt;                      Check 'formato BSD y UTF-16' ($rc -eq 0)
    [IO.File]::WriteAllText("$dir\a.sfv", "; comentario`nabc.txt 352441C2`n")
    Run check a.sfv;                        Check 'formato SFV' ($rc -eq 0)
    Copy-Item big.bin copia.bin
    Run compare big.bin copia.bin;          Check 'idénticos' ($rc -eq 0)
    $big[5000000] = $big[5000000] -bxor 1; [IO.File]::WriteAllBytes("$dir\copia.bin", $big)
    Run compare big.bin copia.bin;          Check 'un byte distinto' ($rc -eq 7)
    [IO.File]::WriteAllBytes("$dir\big.bin", $big)
    Run check SUMS;                         Check 'detecta el archivo alterado' ($rc -eq 7)

    [IO.File]::WriteAllText("$dir\copia.bin.md5", (Get-FileHash copia.bin -Algorithm MD5).Hash)
    Run check copia.bin.md5;                Check 'hash suelto: nombre implícito' ($rc -eq 0)

    Write-Host 'carpetas y duplicados'
    New-Item -ItemType Directory dup\a, dup\b | Out-Null
    Set-Content dup\a\1.txt igual; Set-Content dup\b\2.txt igual; Set-Content dup\b\3.txt otros
    New-Item -ItemType HardLink dup\a\enlace.txt -Target "$dir\dup\a\1.txt" | Out-Null
    $x = New-Object byte[] 200000; [IO.File]::WriteAllBytes("$dir\dup\a\x", $x)
    $x[199999] = 1; [IO.File]::WriteAllBytes("$dir\dup\b\x", $x)   # solo difiere al final
    Run dupes dup;                          Check 'encuentra el par' ($rc -eq 0 -and $out -match '1\.txt' -and $out -match '2\.txt')
    Check 'ignora distintos y enlaces duros' ($out -notmatch '3\.txt|enlace|\\x')
    Check 'no borra nada' ((Get-ChildItem dup -Recurse -File).Count -eq 6)
    Run dupes noexiste;                     Check 'carpeta inexistente' ($rc -eq 2)
    Run hash dup;                           Check 'hash de carpeta exige --recursive' ($rc -eq 1)
    Run hash dup -r --out dup\SHA256SUMS;   Check 'hash recursivo' ($rc -eq 0 -and (Get-Content dup\SHA256SUMS).Count -eq 6)
    Run check dup\SHA256SUMS;               Check 'comprueba la carpeta' ($rc -eq 0)

    Write-Host 'idioma'
    $env:FTOOL_LANG = 'en'
    Run info abc.txt;                       Check 'inglés' ($out -match 'Digital signature')
    Run help;                               Check 'ayuda en inglés' ($out -match 'Usage: ftool')
    $env:FTOOL_LANG = 'es'
    Run help;                               Check 'ayuda en español' ($out -match 'Uso: ftool')

    Write-Host 'info / unblock'
    Run info abc.txt;                       Check 'archivo local sin marca' ($rc -eq 0 -and $out -notmatch 'Internet')
    Set-Content abc.txt -Stream Zone.Identifier -Value "[ZoneTransfer]`r`nZoneId=3`r`nHostUrl=https://example.com/x"
    Run info abc.txt;                       Check 'origen de Internet' ($rc -eq 0 -and $out -match 'example\.com')
    Run unblock abc.txt;                    Check 'desbloquear' ($rc -eq 0 -and -not (Get-Item abc.txt -Stream Zone.Identifier -ErrorAction SilentlyContinue))
    Run info C:\Windows\explorer.exe;       Check 'firma válida' ($out -match 'válida \(Microsoft')
    Run info big.bin;                       Check 'archivo sin firma' ($out -match 'sin firma incrustada')

    Write-Host 'locks / unlock / kill'
    $hold = "`$f=[IO.File]::Open('$dir\abc.txt','Open','Read','None'); [IO.File]::WriteAllText('$dir\listo',''); Start-Sleep 60"
    $enc = [Convert]::ToBase64String([Text.Encoding]::Unicode.GetBytes($hold))
    $p = Start-Process powershell.exe "-NoProfile -EncodedCommand $enc" -WindowStyle Hidden -PassThru
    for ($i = 0; $i -lt 100 -and -not (Test-Path listo); $i++) { Start-Sleep -Milliseconds 100 }
    Run locks abc.txt -q;                   Check 'detecta el bloqueo' ($rc -eq 0 -and $out -match "PID $($p.Id)\b")
    Run locks $dir -q;                      Check 'bloqueos de una carpeta' ($rc -eq 0 -and $out -match "PID $($p.Id)\b")
    Run unlock abc.txt -y;                  Check 'cierra quien bloquea' ($rc -eq 0 -and $p.HasExited)
    Run locks abc.txt -q;                   Check 'queda libre' ($rc -eq 0 -and $out -notmatch 'PID')
    $p = Start-Process powershell.exe '-NoProfile -Command Start-Sleep 60' -WindowStyle Hidden -PassThru
    Run kill $p.Id;                         Check 'termina por PID' ($rc -eq 0 -and $p.HasExited)
    Run kill no-existe-ft;                  Check 'proceso inexistente' ($rc -eq 2)

    Write-Host 'shred'
    Run shred abc.txt --passes abc -y;      Check '--passes no numérico' ($rc -eq 1 -and (Test-Path abc.txt))
    Run shred abc.txt --pases 1 -y;         Check 'opción desconocida' ($rc -eq 1 -and (Test-Path abc.txt))
    $out = ('n' | & $Exe shred abc.txt 2>$null); $rc = $LASTEXITCODE
    Check 'cancelar conserva el archivo' ($rc -eq 6 -and (Test-Path abc.txt))

    # Sin --recursive una carpeta jamás se borra: si la protección fallase, el
    # código sería 1 ("es una carpeta") en lugar de 3 ("ruta protegida").
    foreach ($d in $env:ProgramData, $env:USERPROFILE, $env:SystemRoot) {
        $out = ('n' | & $Exe shred $d 2>$null); $rc = $LASTEXITCODE
        Check "ruta protegida: $d" ($rc -eq 3)
    }
    $out = ('n' | & $Exe shred $dir 2>$null); $rc = $LASTEXITCODE
    Check 'carpeta corriente no protegida' ($rc -eq 1)

    # reboot-delete: solo casos que no llegan a programar nada.
    Run reboot-delete noexiste -y;          Check 'reboot-delete: inexistente' ($rc -eq 2)
    Run reboot-delete $dir -y;              Check 'reboot-delete: carpeta' ($rc -eq 1)
    $out = ('n' | & $Exe reboot-delete abc.txt 2>$null); $rc = $LASTEXITCODE
    Check 'reboot-delete: cancelar' ($rc -eq 6 -and (Test-Path abc.txt))

    # Un enlace duro permite observar el contenido tras el borrado.
    New-Item -ItemType HardLink testigo.bin -Target "$dir\big.bin" | Out-Null
    Run shred big.bin -y --passes 2
    Check 'sobrescribe, verifica y elimina' ($rc -eq 0 -and -not (Test-Path big.bin))
    Check 'el contenido desapareció' ((Get-Item testigo.bin).Length -eq 0)
    Set-Content ads.txt 'x'; Set-Content ads.txt -Stream oculto -Value 'secreto'
    (Get-Item ads.txt).IsReadOnly = $true
    Run shred ads.txt -y;                   Check 'solo lectura y con flujos ADS' ($rc -eq 0 -and -not (Test-Path ads.txt))
    Run shred vacío.txt -y;                 Check 'archivo vacío' ($rc -eq 0 -and -not (Test-Path vacío.txt))

    New-Item -ItemType Directory carpeta\sub, fuera | Out-Null
    Set-Content carpeta\1.txt 1; Set-Content carpeta\sub\2.txt 2; Set-Content fuera\intacto.txt 3
    New-Item -ItemType Junction carpeta\union -Target "$dir\fuera" | Out-Null
    Run shred carpeta -y;                   Check 'carpeta sin --recursive' ($rc -eq 1 -and (Test-Path carpeta\1.txt))
    Run shred carpeta\union -r -y;          Check 'unión a carpeta rechazada' ($rc -eq 1 -and (Test-Path fuera\intacto.txt))
    Run shred carpeta -r -y;                Check 'carpeta completa' ($rc -eq 0 -and -not (Test-Path carpeta))
    Check 'no sigue las uniones' ((Get-Content fuera\intacto.txt) -eq '3')
} finally {
    Pop-Location
    Remove-Item -LiteralPath $dir -Recurse -Force -ErrorAction SilentlyContinue
}
Write-Host "`n$($n - $fail) de $n pruebas correctas."
exit [int]($fail -gt 0)
