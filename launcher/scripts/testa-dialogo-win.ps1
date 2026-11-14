# Prova que o diálogo nativo de arquivo/pasta abre no Windows: inicia o F0 com --testar-dialogo (ou --testar-pasta), acha as janelas do processo,
# registra o título e a classe, fecha o diálogo (WM_CLOSE = o usuário cancelou) e mostra o f0.log. Não precisa de ninguém clicando.
# Uso: powershell -File launcher\scripts\testa-dialogo-win.ps1 -Exe build\launcher\f0\windows\f0.exe [-Modo dialogo|pasta]
param([Parameter(Mandatory = $true)][string]$Exe, [ValidateSet('dialogo', 'pasta')][string]$Modo = 'dialogo')

Add-Type @"
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
public static class Janelas {
  delegate bool EnumProc(IntPtr h, IntPtr p);
  [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc f, IntPtr p);
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  public static List<string[]> Do(uint pid) {
    var r = new List<string[]>();
    EnumWindows((h, p) => {
      uint o; GetWindowThreadProcessId(h, out o);
      if (o == pid && IsWindowVisible(h)) {
        var t = new StringBuilder(256); var c = new StringBuilder(256);
        GetWindowText(h, t, 256); GetClassName(h, c, 256);
        r.Add(new[] { h.ToInt64().ToString(), c.ToString(), t.ToString() });
      }
      return true;
    }, IntPtr.Zero);
    return r;
  }
  public static void Fechar(long h) { PostMessage(new IntPtr(h), 0x0010, IntPtr.Zero, IntPtr.Zero); }
}
"@

$exe = (Resolve-Path $Exe).Path
$dir = Split-Path $exe
$arg = if ($Modo -eq 'pasta') { '--testar-pasta' } else { '--testar-dialogo' }
$p = Start-Process -FilePath $exe -ArgumentList $arg -WorkingDirectory $dir -PassThru
Start-Sleep -Seconds 4
"janelas do processo $($p.Id):"
$js = [Janelas]::Do([uint32]$p.Id)
$js | ForEach-Object { "  classe=[{0}] titulo=[{1}]" -f $_[1], $_[2] }
foreach ($j in $js) { if ($j[1] -eq '#32770') { [Janelas]::Fechar([long]$j[0]) } }
Start-Sleep -Seconds 2
"--- f0.log"
Get-Content (Join-Path $dir 'f0.log')
if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force; "(processo encerrado pelo teste)" }
