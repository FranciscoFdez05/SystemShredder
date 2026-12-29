# ============================================================================
#  gui-test.ps1 - Recorrido del portable: elegir un archivo y calcular su hash
# ----------------------------------------------------------------------------
#  Solo lee un archivo de prueba propio y solo cierra el programa que abre.
# ============================================================================
param([Parameter(Mandatory)][string]$Exe)

$ErrorActionPreference = 'Stop'
Add-Type @'
using System; using System.Text; using System.Runtime.InteropServices;
public static class Win {
    delegate bool Cb(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumWindows(Cb c, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr p, Cb c, IntPtr l);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint p);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassName(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr SendMessageTimeout(IntPtr h, uint m, IntPtr w, StringBuilder l, uint f, uint ms, out IntPtr r);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr SendMessageTimeout(IntPtr h, uint m, IntPtr w, string l, uint f, uint ms, out IntPtr r);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
    public static string Text(IntPtr h) { var b = new StringBuilder(1024); IntPtr r; SendMessageTimeout(h, 0x0D, (IntPtr)1024, b, 2, 5000, out r); return b.ToString(); }
    public static void SetText(IntPtr h, string s) { IntPtr r; SendMessageTimeout(h, 0x0C, IntPtr.Zero, s, 2, 5000, out r); }
    static string Class(IntPtr h) { var b = new StringBuilder(256); GetClassName(h, b, 256); return b.ToString(); }
    public static IntPtr Top(int pid, IntPtr not) {
        IntPtr r = IntPtr.Zero;
        EnumWindows((h, l) => { uint p; GetWindowThreadProcessId(h, out p);
            if (p == pid && h != not && IsWindowVisible(h) && Class(h) == "#32770") { r = h; return false; } return true; }, IntPtr.Zero);
        return r;
    }
    public static IntPtr Child(IntPtr top, string cls) {
        IntPtr r = IntPtr.Zero;
        EnumChildWindows(top, (h, l) => { if (Class(h) == cls && IsWindowVisible(h)) { r = h; return false; } return true; }, IntPtr.Zero);
        return r;
    }
}
'@
function Wait-Window($not) {
    for ($i = 0; $i -lt 100; $i++) {
        $h = [Win]::Top($p.Id, $not)
        if ($h -ne [IntPtr]::Zero) { Start-Sleep -Milliseconds 700; return $h }
        Start-Sleep -Milliseconds 200
    }
    throw 'No se abrió la ventana esperada.'
}

$dir = Join-Path ([IO.Path]::GetTempPath()) ('ftgui-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory $dir | Out-Null
$p = $null
try {
    Copy-Item $Exe "$dir\portable.exe"
    [IO.File]::WriteAllText("$dir\abc.txt", 'abc')
    # wscript no tiene consola: equivale a un doble clic.
    [IO.File]::WriteAllText("$dir\abrir.vbs", "CreateObject(""WScript.Shell"").Run """"""$dir\portable.exe""""""")
    # Sin -Wait: esperaría también a que se cerrase el portable.
    Start-Process wscript.exe "`"$dir\abrir.vbs`""
    for ($i = 0; $i -lt 50 -and -not $p; $i++) {
        Start-Sleep -Milliseconds 200
        $p = Get-Process portable -ErrorAction SilentlyContinue | Where-Object Path -eq "$dir\portable.exe" | Select-Object -First 1
    }
    if (-not $p) { throw 'El portable no se abrió.' }
    $home1 = Wait-Window ([IntPtr]::Zero)
    [void][Win]::PostMessage($home1, 0x466, [IntPtr]103, [IntPtr]0)    # Elegir archivos
    $dlg = Wait-Window $home1
    $edit = [Win]::Child([Win]::Child($dlg, 'ComboBoxEx32'), 'Edit')
    [Win]::SetText($edit, "$dir\abc.txt")
    [void][Win]::PostMessage([Win]::GetDlgItem($dlg, 1), 0xF5, [IntPtr]0, [IntPtr]0)   # Abrir
    Start-Sleep 1
    $pick = Wait-Window $dlg
    [void][Win]::PostMessage($pick, 0x466, [IntPtr]100, [IntPtr]0)     # Calcular hashes
    Start-Sleep 1
    $hash = Wait-Window $pick
    $sha = [Win]::Text([Win]::GetDlgItem($hash, 1103))
    if ($sha -ne 'ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad') { throw "SHA-256 inesperado: '$sha'" }
    Write-Host '  ok    el portable elige un archivo y calcula su SHA-256' -ForegroundColor Green
} finally {
    if ($p -and -not $p.HasExited) { $p.Kill(); [void]$p.WaitForExit(5000) }
    Remove-Item $dir -Recurse -Force -ErrorAction SilentlyContinue
}
