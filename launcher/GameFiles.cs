using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;

namespace StarsLauncher
{
    public enum FileCheck { Ok, Missing, NotA3dsFile, WrongGame, Encrypted, IsCia, NotTheUpdate, OldUpdate }

    /// <summary>Reads 3DS file headers: is this Ultra Sun, is it decrypted, is it the v1.2 update.</summary>
    public static class GameFiles
    {
        public const ulong UltraSun = 0x00040000001B5000;
        public const ulong UltraSunUpdate = 0x0004000E001B5000;
        public const int Update12 = 2080;   // title version of the v1.2 update

        public static FileCheck CheckGame(string path)
        {
            if (string.IsNullOrEmpty(path) || !File.Exists(path)) return FileCheck.Missing;
            if (path.EndsWith(".cia", StringComparison.OrdinalIgnoreCase)) return FileCheck.IsCia;
            try
            {
                using var f = File.OpenRead(path);
                var head = Read(f, 0, 0x200);
                long ncch;
                if (Magic(head, 0x100) == "NCSD")
                {
                    if (BitConverter.ToUInt64(head, 0x108) != UltraSun) return FileCheck.WrongGame;
                    ncch = (long)BitConverter.ToUInt32(head, 0x120) * 0x200;
                }
                else if (Magic(head, 0x100) == "NCCH")
                {
                    ncch = 0;
                }
                else return FileCheck.NotA3dsFile;
                var n = Read(f, ncch, 0x200);
                if (Magic(n, 0x100) != "NCCH") return FileCheck.NotA3dsFile;
                if (BitConverter.ToUInt64(n, 0x118) != UltraSun) return FileCheck.WrongGame;
                return (n[0x18F] & 0x4) != 0 ? FileCheck.Ok : FileCheck.Encrypted;
            }
            catch { return FileCheck.NotA3dsFile; }
        }

        /// <summary>A .cia: is it the Ultra Sun v1.2 update, decrypted?</summary>
        public static FileCheck CheckUpdateCia(string path)
        {
            if (string.IsNullOrEmpty(path) || !File.Exists(path)) return FileCheck.Missing;
            try
            {
                using var f = File.OpenRead(path);
                var h = Read(f, 0, 0x20);
                uint hdr = BitConverter.ToUInt32(h, 0), cert = BitConverter.ToUInt32(h, 8), tik = BitConverter.ToUInt32(h, 0xC);
                if (hdr != 0x2020) return FileCheck.NotA3dsFile;
                long certOff = Align(hdr), tikOff = Align(certOff + cert), tmdOff = Align(tikOff + tik);
                var t = Read(f, tmdOff, 0xB04 + 0x30);
                if (BitConverter.ToUInt32(t, 0) != 0x04000100) return FileCheck.NotA3dsFile; // RSA-2048 signature
                ulong id = BigU64(t, 0x140 + 0x4C);
                if (id != UltraSunUpdate) return FileCheck.NotTheUpdate;
                int ver = (t[0x140 + 0x9C] << 8) | t[0x140 + 0x9D];
                if (ver < Update12) return FileCheck.OldUpdate;
                int type = (t[0xB04 + 6] << 8) | t[0xB04 + 7];
                return (type & 1) != 0 ? FileCheck.Encrypted : FileCheck.Ok;
            }
            catch { return FileCheck.NotA3dsFile; }
        }

        /// <summary>The installed update's title version, or 0.</summary>
        public static int InstalledUpdate(string dataDir)
        {
            try
            {
                var root = Path.Combine(dataDir, "sdmc", "Nintendo 3DS");
                if (!Directory.Exists(root)) return 0;
                foreach (var tmd in Directory.EnumerateFiles(root, "*.tmd", SearchOption.AllDirectories)
                             .Where(p => p.Replace('\\', '/').Contains("/title/0004000e/001b5000/content/")))
                {
                    var t = File.ReadAllBytes(tmd);
                    if (t.Length > 0x140 + 0x9E) return (t[0x140 + 0x9C] << 8) | t[0x140 + 0x9D];
                }
            }
            catch { }
            return 0;
        }

        /// <summary>Does this game exe have the 21:9 patch (emulator/stars-deluxe-21x9.patch)? It
        /// carries that patch's log line.</summary>
        public static bool FollowsAspect(string exe)
        {
            try
            {
                var needle = Encoding.ASCII.GetBytes("picture aspect follows the plugin's aspect");
                var data = File.ReadAllBytes(exe);
                return data.AsSpan().IndexOf(needle) >= 0;
            }
            catch { return false; }
        }

        public static string SaveFile(string dataDir)
        {
            var root = Path.Combine(dataDir, "sdmc", "Nintendo 3DS");
            if (!Directory.Exists(root)) return null;
            return Directory.EnumerateFiles(root, "main", SearchOption.AllDirectories)
                .FirstOrDefault(p => p.Replace('\\', '/').Contains("/title/00040000/001b5000/data/"));
        }

        /// <summary>Looks through the usual folders for the game (.cci/.3ds) and its update (.cia).</summary>
        public static (string game, string update) Find()
        {
            string game = null, update = null;
            var home = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
            var roots = new[] { "Downloads", "Desktop", "Documents", "Games" }
                .Select(d => Path.Combine(home, d)).Where(Directory.Exists);
            foreach (var root in roots)
            {
                foreach (var file in SafeFiles(root, 5))
                {
                    var ext = Path.GetExtension(file).ToLowerInvariant();
                    if (game == null && (ext == ".cci" || ext == ".3ds") && CheckGame(file) == FileCheck.Ok) game = file;
                    else if (update == null && ext == ".cia" && CheckUpdateCia(file) == FileCheck.Ok) update = file;
                    if (game != null && update != null) return (game, update);
                }
            }
            return (game, update);
        }

        static IEnumerable<string> SafeFiles(string dir, int depth)
        {
            string[] files = Array.Empty<string>(), dirs = Array.Empty<string>();
            try
            {
                files = Directory.GetFiles(dir).Where(f => Regex.IsMatch(f, @"\.(cci|3ds|cia)$", RegexOptions.IgnoreCase)).ToArray();
                if (depth > 0) dirs = Directory.GetDirectories(dir);
            }
            catch { }
            foreach (var f in files) yield return f;
            foreach (var d in dirs)
                foreach (var f in SafeFiles(d, depth - 1)) yield return f;
        }

        public static string Explain(FileCheck c, bool update = false) => c switch
        {
            FileCheck.Ok => update ? "Ultra Sun v1.2 update, decrypted. Ready to install." : "Pokémon Ultra Sun, decrypted. Good to go.",
            FileCheck.Missing => "File not found.",
            FileCheck.NotA3dsFile => update ? "That isn't a 3DS .cia file." : "That isn't a 3DS game file.",
            FileCheck.WrongGame => "That's a different game: Stars Deluxe needs Pokémon Ultra Sun.",
            FileCheck.Encrypted => "This file is still encrypted. Decrypt it on your own 3DS with GodMode9 (A on the file, \"Decrypt file (SD output)\").",
            FileCheck.IsCia => "That's a .cia. Pick the game itself (.cci or .3ds); the .cia is the update, it goes in the next step.",
            FileCheck.NotTheUpdate => "That .cia isn't the Ultra Sun update.",
            FileCheck.OldUpdate => "That's an older Ultra Sun update: Stars Deluxe needs v1.2.",
            _ => "",
        };

        static long Align(long v) => (v + 63) & ~63L;
        static string Magic(byte[] b, int at) => Encoding.ASCII.GetString(b, at, 4);
        static ulong BigU64(byte[] b, int at) { ulong v = 0; for (int i = 0; i < 8; i++) v = (v << 8) | b[at + i]; return v; }

        static byte[] Read(Stream s, long at, int n)
        {
            var b = new byte[n];
            s.Seek(at, SeekOrigin.Begin);
            int got = 0;
            while (got < n) { int r = s.Read(b, got, n - got); if (r <= 0) break; got += r; }
            return b;
        }
    }

    /// <summary>The monitor a window is on, in real pixels.</summary>
    public static class Monitor
    {
        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        struct MONITORINFOEX
        {
            public int cbSize; public RECT rcMonitor, rcWork; public uint dwFlags;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string szDevice;
        }
        [StructLayout(LayoutKind.Sequential)] struct RECT { public int l, t, r, b; }
        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        struct DEVMODE
        {
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string dmDeviceName;
            public short dmSpecVersion, dmDriverVersion, dmSize, dmDriverExtra; public int dmFields;
            public int dmPositionX, dmPositionY, dmDisplayOrientation, dmDisplayFixedOutput;
            public short dmColor, dmDuplex, dmYResolution, dmTTOption, dmCollate;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string dmFormName;
            public short dmLogPixels; public int dmBitsPerPel, dmPelsWidth, dmPelsHeight, dmDisplayFlags, dmDisplayFrequency;
            public int dmICMMethod, dmICMIntent, dmMediaType, dmDitherType, dmReserved1, dmReserved2, dmPanningWidth, dmPanningHeight;
        }
        [DllImport("user32.dll")] static extern IntPtr MonitorFromWindow(IntPtr h, uint flags);
        [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern bool GetMonitorInfo(IntPtr m, ref MONITORINFOEX i);
        [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern bool EnumDisplaySettings(string dev, int mode, ref DEVMODE dm);

        public static (int w, int h, int hz) Of(IntPtr hwnd)
        {
            var info = new MONITORINFOEX { cbSize = Marshal.SizeOf<MONITORINFOEX>() };
            var mon = MonitorFromWindow(hwnd, 2);
            if (!GetMonitorInfo(mon, ref info)) return (1920, 1080, 60);
            var dm = new DEVMODE { dmSize = (short)Marshal.SizeOf<DEVMODE>() };
            if (!EnumDisplaySettings(info.szDevice, -1, ref dm)) return (1920, 1080, 60);
            return (dm.dmPelsWidth, dm.dmPelsHeight, dm.dmDisplayFrequency);
        }
    }

    /// <summary>Azahar's qt-config.ini. A value is only used when its "\default" flag is false,
    /// so every write clears that flag too.</summary>
    public class QtConfig
    {
        readonly string path;
        public QtConfig(string dataDir) => path = Path.Combine(dataDir, "config", "qt-config.ini");
        public bool Exists => File.Exists(path);

        public string Get(string key)
        {
            if (!File.Exists(path)) return null;
            var text = File.ReadAllText(path);
            var d = Regex.Match(text, @"(?m)^" + Regex.Escape(key) + @"\\default=(\w+)\r?$");
            if (d.Success && d.Groups[1].Value == "true") return null;   // the built-in default
            var m = Regex.Match(text, @"(?m)^" + Regex.Escape(key) + @"=(.*?)\r?$");
            return m.Success ? m.Groups[1].Value : null;
        }

        /// <summary>values: (section, key, value).</summary>
        public void Set(IEnumerable<(string section, string key, string value)> values)
        {
            Directory.CreateDirectory(Path.GetDirectoryName(path));
            var lines = File.Exists(path) ? File.ReadAllLines(path).ToList() : new List<string>();
            foreach (var (section, key, value) in values)
            {
                SetLine(lines, section, key + "\\default", "false");
                SetLine(lines, section, key, value);
            }
            File.WriteAllLines(path, lines);
        }

        static void SetLine(List<string> lines, string section, string key, string value)
        {
            int at = lines.FindIndex(l => l.StartsWith(key + "="));
            if (at >= 0) { lines[at] = key + "=" + value; return; }
            int sec = lines.FindIndex(l => l.Trim() == "[" + section + "]");
            if (sec < 0)
            {
                if (lines.Count > 0 && lines[^1].Length > 0) lines.Add("");
                lines.Add("[" + section + "]");
                sec = lines.Count - 1;
            }
            lines.Insert(sec + 1, key + "=" + value);
        }
    }
}
