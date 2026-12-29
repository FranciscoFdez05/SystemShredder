# ============================================================================
#  sign.ps1 - Firma digital (Authenticode) de ForceTool.exe y ftool.exe
# ----------------------------------------------------------------------------
#  .\sign.ps1                     Usa el certificado de firma que ya tenga.
#  .\sign.ps1 -Thumbprint <huella> Usa uno concreto (p. ej. el comprado).
#  .\sign.ps1 -SelfSigned         Si no tiene ninguno, crea uno propio.
#
#  Un certificado propio permite detectar si el .exe se modificó, pero Windows
#  seguirá diciendo "editor desconocido": eso exige uno de una entidad de
#  confianza. Este script no cambia en qué certificados confía Windows.
# ============================================================================
param([string[]]$Files, [string]$Thumbprint, [switch]$SelfSigned, [string]$TimestampServer = 'http://timestamp.digicert.com')

$ErrorActionPreference = 'Stop'
if (-not $Files) { $Files = 'ForceTool.exe', 'ftool.exe' | ForEach-Object { Join-Path $PSScriptRoot $_ } }
foreach ($f in $files) { if (-not (Test-Path $f)) { throw "Falta $f; ejecute antes build.ps1." } }

$certs = @(Get-ChildItem Cert:\CurrentUser\My -CodeSigningCert |
    Where-Object { $_.HasPrivateKey -and $_.NotAfter -gt (Get-Date) })
if ($Thumbprint) {
    $cert = $certs | Where-Object Thumbprint -eq ($Thumbprint -replace '\s') | Select-Object -First 1
    if (-not $cert) { throw "No hay un certificado de firma vigente con la huella $Thumbprint." }
} else {
    # Mejor uno emitido por una entidad que uno propio; después, el más duradero.
    $cert = $certs | Sort-Object @{ e = { $_.Issuer -eq $_.Subject } }, @{ e = 'NotAfter'; Descending = $true } |
        Select-Object -First 1
}
if (-not $cert) {
    if (-not $SelfSigned) { throw 'No tiene ningún certificado de firma. Use -SelfSigned para crear uno propio.' }
    $cert = New-SelfSignedCertificate -Type CodeSigningCert -Subject 'CN=FranciscoFdez05' `
        -FriendlyName 'SystemShredder (firma propia)' -CertStoreLocation Cert:\CurrentUser\My `
        -KeyAlgorithm RSA -KeyLength 3072 -HashAlgorithm SHA256 -KeyExportPolicy NonExportable `
        -NotAfter (Get-Date).AddYears(5)
    Write-Host "Certificado propio creado: $($cert.Thumbprint)" -ForegroundColor Yellow
}

foreach ($f in $files) {
    # El sello de tiempo mantiene válida la firma cuando caduque el certificado.
    $null = Set-AuthenticodeSignature -LiteralPath $f -Certificate $cert -HashAlgorithm SHA256 `
        -IncludeChain NotRoot -TimestampServer $TimestampServer
    $s = Get-AuthenticodeSignature -LiteralPath $f
    if (-not $s.SignerCertificate -or $s.SignerCertificate.Thumbprint -ne $cert.Thumbprint -or $s.Status -eq 'HashMismatch') {
        throw "No se pudo firmar ${f}: $($s.StatusMessage)"
    }
    $stamp = if ($s.TimeStamperCertificate) { 'con sello de tiempo' } else { 'SIN sello de tiempo' }
    Write-Host "Firmado $(Split-Path $f -Leaf): $($cert.Subject), $stamp" -ForegroundColor Green
}
if ($cert.Issuer -eq $cert.Subject) {
    Write-Host 'Es un certificado propio: Windows seguirá mostrando "editor desconocido".' -ForegroundColor Yellow
}
