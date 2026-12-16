# SAM-brein: hoofdvolume van de pc rechtstreeks instellen (Windows Core Audio). 16-12: de volumetoetsen deden niets.
# Gebruik: volume.ps1 -Stap 10 | -Stap -10 | -Stil (aan/uit wisselen)   Schrijft het nieuwe volume in procenten.
param([int]$Stap = 0, [switch]$Stil)
Add-Type @"
using System; using System.Runtime.InteropServices;
[Guid("5CDF2C82-841E-4546-9722-0CF74078229A"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface IAudioEndpointVolume {
  int f1(); int f2(); int GetChannelCount(out int c);
  int SetMasterVolumeLevel(float l, Guid g); int SetMasterVolumeLevelScalar(float l, Guid g);
  int GetMasterVolumeLevel(out float l); int GetMasterVolumeLevelScalar(out float l);
  int a(); int b(); int c(); int d(); int SetMute([MarshalAs(UnmanagedType.Bool)] bool m, Guid g); int GetMute(out bool m);
}
[Guid("D666063F-1587-4E43-81F1-B948E807363F"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface IMMDevice { int Activate(ref Guid id, int ctx, IntPtr p, [MarshalAs(UnmanagedType.IUnknown)] out object o); }
[Guid("A95664D2-9614-4F35-A746-DE8DB63617E6"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface IMMDeviceEnumerator { int f(); int GetDefaultAudioEndpoint(int flow, int role, out IMMDevice d); }
[ComImport, Guid("BCDE0395-E52F-467C-8E3D-C4579291692E")] class MMDeviceEnumerator { }
public static class Vol {
  static IAudioEndpointVolume V() {
    var e = (IMMDeviceEnumerator)(new MMDeviceEnumerator()); IMMDevice d; e.GetDefaultAudioEndpoint(0, 1, out d);
    var id = typeof(IAudioEndpointVolume).GUID; object o; d.Activate(ref id, 23, IntPtr.Zero, out o); return (IAudioEndpointVolume)o;
  }
  public static int Zet(int stap, bool stil) {
    var v = V(); float l; v.GetMasterVolumeLevelScalar(out l);
    if (stil) { bool m; v.GetMute(out m); v.SetMute(!m, Guid.Empty); return m ? (int)Math.Round(l*100) : -1; }
    if (stap != 0) { v.SetMute(false, Guid.Empty); l = Math.Max(0f, Math.Min(1f, l + stap / 100f)); v.SetMasterVolumeLevelScalar(l, Guid.Empty); }
    return (int)Math.Round(l * 100);
  }
}
"@
[Vol]::Zet($Stap, $Stil.IsPresent)
