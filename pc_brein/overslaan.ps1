# SAM-brein: klikt op YouTube op "Overslaan" / "Skip" zodra die knop in beeld komt.
# Kijkt  $Seconden  lang elke 1,5 s naar het scherm (Windows-tekstherkenning, offline) en klikt één keer.
# Gebruik:  powershell -File overslaan.ps1 -Seconden 90
#           powershell -File overslaan.ps1 -Testbeeld pad.png   (alleen zoeken, niet klikken)
param([int]$Seconden = 90, [string]$Testbeeld = "", [switch]$Toon)
# Eerst DPI-bewust worden: bij 200 % schaal zag het script anders maar een kwart van het scherm (linksboven).
Add-Type 'using System.Runtime.InteropServices; public static class Dpi { [DllImport("user32.dll")] public static extern bool SetProcessDPIAware(); }'
[Dpi]::SetProcessDPIAware() | Out-Null
Add-Type -AssemblyName System.Runtime.WindowsRuntime, System.Drawing, System.Windows.Forms
$null = [Windows.Media.Ocr.OcrEngine, Windows.Foundation, ContentType = WindowsRuntime]
$null = [Windows.Storage.StorageFile, Windows.Storage, ContentType = WindowsRuntime]
$null = [Windows.Graphics.Imaging.BitmapDecoder, Windows.Graphics.Imaging, ContentType = WindowsRuntime]
function Wacht($op, $t) {
  $m = ([System.WindowsRuntimeSystemExtensions].GetMethods() | ? { $_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1' })[0].MakeGenericMethod($t)
  $x = $m.Invoke($null, @($op)); $x.Wait(-1) | Out-Null; $x.Result
}
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class Muis {
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern bool GetCursorPos(out POINT p);
  [DllImport("user32.dll")] public static extern void mouse_event(int f, int x, int y, int d, int e);
  public struct POINT { public int X; public int Y; }
  [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern int GetWindowText(IntPtr h, System.Text.StringBuilder s, int n);
  public static string Titel() { var sb = new System.Text.StringBuilder(512); GetWindowText(GetForegroundWindow(), sb, 512); return sb.ToString(); }
  public static void Klik(int x, int y) { POINT oud; GetCursorPos(out oud); SetCursorPos(x, y); mouse_event(2,0,0,0,0); mouse_event(4,0,0,0,0); System.Threading.Thread.Sleep(80); SetCursorPos(oud.X, oud.Y); }
}
"@
$ocr = [Windows.Media.Ocr.OcrEngine]::TryCreateFromUserProfileLanguages()
$tmp = Join-Path $env:TEMP "sam_scherm.png"
$woorden = @('overslaan', 'skip')
$eind = (Get-Date).AddSeconds($Seconden)
do {
  # alleen kijken als YouTube vooraan staat: zo klikt hij nooit op het woord "overslaan" in een ander programma
  if (-not $Testbeeld -and -not $Toon -and ([Muis]::Titel() -notmatch 'YouTube')) { Start-Sleep -Milliseconds 1500; continue }
  if ($Testbeeld) { $pad = (Resolve-Path $Testbeeld).Path } else {
    $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
    $bmp = New-Object System.Drawing.Bitmap $b.Width, $b.Height
    $g = [System.Drawing.Graphics]::FromImage($bmp); $g.CopyFromScreen($b.Location, [System.Drawing.Point]::Empty, $b.Size)
    $bmp.Save($tmp, [System.Drawing.Imaging.ImageFormat]::Png); $g.Dispose(); $bmp.Dispose(); $pad = $tmp
  }
  $f = Wacht ([Windows.Storage.StorageFile]::GetFileFromPathAsync($pad)) ([Windows.Storage.StorageFile])
  $s = Wacht ($f.OpenAsync([Windows.Storage.FileAccessMode]::Read)) ([Windows.Storage.Streams.IRandomAccessStream])
  $d = Wacht ([Windows.Graphics.Imaging.BitmapDecoder]::CreateAsync($s)) ([Windows.Graphics.Imaging.BitmapDecoder])
  $sb = Wacht ($d.GetSoftwareBitmapAsync()) ([Windows.Graphics.Imaging.SoftwareBitmap])
  $res = Wacht ($ocr.RecognizeAsync($sb)) ([Windows.Media.Ocr.OcrResult])
  $s.Dispose()
  if ($Toon) { "scherm $($b.Width)x$($b.Height), $(@($res.Lines).Count) regels, voorgrond: $([Muis]::Titel())"; $res.Lines | ? { $_.Words.Count -le 4 } | select -First 40 | % { "  " + $_.Text }; exit 0 }
  foreach ($r in $res.Lines) {
    if ($r.Words.Count -gt 4) { continue }                       # knoppen zijn korte regels, geen lopende tekst
    foreach ($w in $r.Words) {
      $t = $w.Text.ToLower().Trim('.', '>', ' ')
      if ($woorden -contains $t) {
        $x = [int]($w.BoundingRect.X + $w.BoundingRect.Width / 2); $y = [int]($w.BoundingRect.Y + $w.BoundingRect.Height / 2)
        if ($Testbeeld) { "gevonden: '$($r.Text)' op $x,$y"; exit 0 }
        [Muis]::Klik($x, $y); "overgeslagen: '$($r.Text)' op $x,$y"; exit 0
      }
    }
  }
  if ($Testbeeld) { "niet gevonden"; exit 1 }
  Start-Sleep -Milliseconds 1500
} while ((Get-Date) -lt $eind)
"geen knop gezien"
