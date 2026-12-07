using System;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Net.Http;
using System.Text.Json;
using System.Text.RegularExpressions;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Media;
using System.Windows.Shapes;
using Microsoft.Win32;

namespace StarsLauncher
{
    /// <summary>Launcher settings, kept in %APPDATA%\Stars Deluxe Launcher\launcher.json.</summary>
    public class LauncherSettings
    {
        public bool Ultrawide { get; set; }
        public bool AutoUpdate { get; set; } = true;
        public bool StartRightAway { get; set; }
        public bool CloseOnPlay { get; set; }
        public bool SetupDone { get; set; }
        public string RomPath { get; set; } = "";
    }

    /// <summary>What is installed in the game folder (game\launcher-install.json).</summary>
    public class InstallInfo
    {
        public string Version { get; set; } = "";
        public string Source { get; set; } = "";
        public bool LiveUltrawide { get; set; }
    }

    /// <summary>A release the launcher could install.</summary>
    public class Candidate
    {
        public string Version;        // e.g. 0.1.0-beta.7
        public Version Base;          // 0.1.0 + beta number, for ordering
        public string ZipUrl;         // the release's *-windows.zip
        public string SumsUrl;        // the release's SHA256SUMS-windows.txt (or SHA256SUMS)
        public string ZipName;
    }

    /// <summary>The game's graphics settings the launcher manages (qt-config.ini).</summary>
    public class Graphics
    {
        public int Resolution = 4;    // 0 = match the window
        public bool Vulkan = true;
        public bool Vsync = true;
        public bool Fullscreen;
    }

    public partial class MainWindow : Window
    {
        const string Repo = "bigslayerrr/stars-deluxe";
        const string GameExe = "Stars Deluxe.exe";

        static readonly string SettingsDir = System.IO.Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "Stars Deluxe Launcher");
        static readonly string SettingsFile = System.IO.Path.Combine(SettingsDir, "launcher.json");
        static readonly string BaseDir = AppContext.BaseDirectory;
        static readonly string GameDir = System.IO.Path.Combine(BaseDir, "game");
        static readonly string BackupDir = System.IO.Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments), "Stars Deluxe Backups");

        static readonly Brush Good = new SolidColorBrush(Color.FromRgb(0x7F, 0xD1, 0xA0));
        static readonly Brush Warn = new SolidColorBrush(Color.FromRgb(0xF0, 0xB8, 0x5A));
        static readonly Brush Info = new SolidColorBrush(Color.FromRgb(0xA3, 0xA6, 0xB4));

        LauncherSettings settings = new LauncherSettings();
        Graphics gfx = new Graphics();
        bool gfxPending;              // changed while the game ran: written when it closes
        InstallInfo installed;
        Process game;
        bool busy;
        bool loading = true;

        public MainWindow()
        {
            InitializeComponent();
            LoadSettings();
            ReadGraphics();
            UltrawideQuick.IsChecked = UltrawideBox.IsChecked = settings.Ultrawide;
            AutoUpdateBox.IsChecked = settings.AutoUpdate;
            RightAwayBox.IsChecked = settings.StartRightAway;
            CloseOnPlayBox.IsChecked = settings.CloseOnPlay;
            ShowGraphics();
            loading = false;
            try { Recover(); } catch { }   // an update that stopped halfway
            installed = ReadInstall();
            ShowBuild();
            RefreshGameTab();
            Loaded += async (s, e) => await Startup();
        }

        // ---------------------------------------------------------------- start

        async Task Startup()
        {
            bool stay = Keyboard.Modifiers.HasFlag(ModifierKeys.Shift);
            AttachToRunningGame();
            ShowGraphics();   // the monitor is known now

            if (!settings.SetupDone) StartSetup();

            if (settings.AutoUpdate || installed == null)
                await CheckForUpdates(install: true);
            else
                StatusText.Text = "Updates are off (Settings › Launcher).";
            if (SetupView.Visibility == Visibility.Visible) ShowStep();

            if (settings.SetupDone && settings.StartRightAway && !stay && game == null && installed != null)
                await Play();
        }

        // ---------------------------------------------------------------- settings

        void LoadSettings()
        {
            try
            {
                if (File.Exists(SettingsFile))
                    settings = JsonSerializer.Deserialize<LauncherSettings>(File.ReadAllText(SettingsFile)) ?? new LauncherSettings();
            }
            catch { settings = new LauncherSettings(); }
        }

        void SaveSettings()
        {
            Directory.CreateDirectory(SettingsDir);
            File.WriteAllText(SettingsFile, JsonSerializer.Serialize(settings, new JsonSerializerOptions { WriteIndented = true }));
        }

        void Setting_Click(object sender, RoutedEventArgs e)
        {
            if (loading) return;
            settings.AutoUpdate = AutoUpdateBox.IsChecked == true;
            settings.StartRightAway = RightAwayBox.IsChecked == true;
            settings.CloseOnPlay = CloseOnPlayBox.IsChecked == true;
            SaveSettings();
            if (sender == AutoUpdateBox && settings.AutoUpdate && !busy)
                _ = CheckForUpdates(install: true);
        }

        void Tab_Checked(object sender, RoutedEventArgs e)
        {
            if (DisplayPage == null) return;
            DisplayPage.Visibility = TabDisplay.IsChecked == true ? Visibility.Visible : Visibility.Collapsed;
            GamePage.Visibility = TabGame.IsChecked == true ? Visibility.Visible : Visibility.Collapsed;
            LauncherPage.Visibility = TabLauncher.IsChecked == true ? Visibility.Visible : Visibility.Collapsed;
            if (TabGame.IsChecked == true) RefreshGameTab();
        }

        // ---------------------------------------------------------------- display + graphics

        (int w, int h, int hz) Screen() =>
            Monitor.Of(new WindowInteropHelper(this).Handle);

        static int RecommendedResolution(int screenHeight) =>
            Math.Clamp((int)Math.Ceiling(screenHeight / 240.0), 2, 10);

        static bool IsUltrawide((int w, int h, int hz) s) => s.h > 0 && (double)s.w / s.h >= 2.2;

        void ReadGraphics()
        {
            var c = new QtConfig(DataDir());
            if (int.TryParse(c.Get("resolution_factor"), out var r)) gfx.Resolution = Math.Clamp(r, 0, 10);
            gfx.Vulkan = c.Get("graphics_api") != "1";
            gfx.Vsync = c.Get("use_vsync") != "false";
            gfx.Fullscreen = c.Get("fullscreen") == "true";
        }

        void WriteGraphics()
        {
            new QtConfig(DataDir()).Set(new[]
            {
                ("Renderer", "resolution_factor", gfx.Resolution.ToString()),
                ("Renderer", "graphics_api", gfx.Vulkan ? "2" : "1"),
                ("Renderer", "use_vsync", gfx.Vsync ? "true" : "false"),
                ("UI", "fullscreen", gfx.Fullscreen ? "true" : "false"),
            });
            gfxPending = false;
        }

        /// <summary>Writes now, or when the game closes (it saves its own settings on exit and
        /// would undo a change made while it runs).</summary>
        void SaveGraphics()
        {
            if (GameRunning())
            {
                gfxPending = true;
                DisplayNote.Text = "Saved: these apply the next time the game starts (21:9 switches right away).";
                return;
            }
            try { WriteGraphics(); DisplayNote.Text = "Saved."; }
            catch (Exception ex) { DisplayNote.Text = "Could not save: " + ex.Message; }
        }

        void ShowGraphics()
        {
            loading = true;
            FullscreenBox.IsChecked = gfx.Fullscreen;
            ApiVulkan.IsChecked = gfx.Vulkan;
            ApiOpenGL.IsChecked = !gfx.Vulkan;
            VsyncBox.IsChecked = gfx.Vsync;
            loading = false;
            ResText.Text = gfx.Resolution == 0 ? "Auto" : gfx.Resolution + "×";
            if (!IsLoaded) return;
            var s = Screen();
            var rec = RecommendedResolution(s.h);
            ResNote.Text = (gfx.Resolution == 0
                    ? "Follows the window size."
                    : $"Renders at {240 * gfx.Resolution}p.")
                + $" Your screen is {s.w}×{s.h}: {rec}× fits it"
                + (gfx.Resolution > rec ? " (higher costs speed for little gain)." : ".");
        }

        void Graphics_Changed(object sender, RoutedEventArgs e)
        {
            if (loading) return;
            gfx.Fullscreen = FullscreenBox.IsChecked == true;
            gfx.Vulkan = ApiVulkan.IsChecked == true;
            gfx.Vsync = VsyncBox.IsChecked == true;
            SaveGraphics();
            ShowGraphics();
        }

        void ResDown_Click(object sender, RoutedEventArgs e) { gfx.Resolution = Math.Max(0, gfx.Resolution - 1); SaveGraphics(); ShowGraphics(); }
        void ResUp_Click(object sender, RoutedEventArgs e) { gfx.Resolution = Math.Min(10, gfx.Resolution + 1); SaveGraphics(); ShowGraphics(); }

        void Recommended_Click(object sender, RoutedEventArgs e)
        {
            var s = Screen();
            gfx.Resolution = RecommendedResolution(s.h);
            gfx.Vulkan = true;
            gfx.Vsync = true;
            gfx.Fullscreen = true;
            SetUltrawide(IsUltrawide(s));
            SaveGraphics();
            ShowGraphics();
            DisplayNote.Text = $"For your {s.w}×{s.h} screen: {gfx.Resolution}×, Vulkan, VSync, full screen"
                + (!WideAvailable ? "." : settings.Ultrawide ? ", 21:9." : ", 16:9.")
                + (gfxPending ? " Applies when the game next starts." : "");
        }

        // ---------------------------------------------------------------- 21:9 (live)

        void Ultrawide_Click(object sender, RoutedEventArgs e) =>
            SetUltrawide(((System.Windows.Controls.CheckBox)sender).IsChecked == true);

        void SetUltrawide(bool on)
        {
            UltrawideQuick.IsChecked = UltrawideBox.IsChecked = on;
            settings.Ultrawide = on;
            SaveSettings();
            if (!WideAvailable) return;
            try
            {
                WriteAspect(on);
            }
            catch (Exception ex)
            {
                StatusText.Text = "Could not write the game's settings: " + ex.Message;
                return;
            }
            if (GameRunning())
                StatusText.Text = installed != null && installed.LiveUltrawide
                    ? (on ? "21:9 is on: the game switches now." : "21:9 is off: back to 16:9.")
                    : "Saved. This build can't switch while playing: it changes the next time the game starts.";
            else
                StatusText.Text = on ? "21:9 is on." : "21:9 is off.";
        }

        /// <summary>The game's data folder: a portable install keeps it in game\user.</summary>
        static string DataDir()
        {
            var portable = System.IO.Path.Combine(GameDir, "user");
            return Directory.Exists(portable) ? portable
                : System.IO.Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "Stars Deluxe");
        }

        /// <summary>Sets [display] aspect in usum-onescreen.ini, keeping everything else. The 21:9
        /// builds watch the file and switch while the game runs.</summary>
        static void WriteAspect(bool ultrawide)
        {
            var value = ultrawide ? "21:9" : "16:9";
            var sdmc = System.IO.Path.Combine(DataDir(), "sdmc");
            Directory.CreateDirectory(sdmc);
            var path = System.IO.Path.Combine(sdmc, "usum-onescreen.ini");
            var lines = File.Exists(path) ? File.ReadAllLines(path).ToList() : new System.Collections.Generic.List<string>();

            int section = lines.FindIndex(l => l.Trim().Equals("[display]", StringComparison.OrdinalIgnoreCase));
            if (section < 0)
            {
                if (lines.Count > 0 && lines[^1].Trim().Length > 0) lines.Add("");
                lines.Add("[display]");
                lines.Add("aspect = " + value);
            }
            else
            {
                int end = lines.FindIndex(section + 1, l => l.TrimStart().StartsWith("["));
                if (end < 0) end = lines.Count;
                int key = -1;
                for (int i = section + 1; i < end; i++)
                    if (Regex.IsMatch(lines[i], @"^\s*aspect\s*=")) { key = i; break; }
                if (key >= 0) lines[key] = "aspect = " + value;
                else lines.Insert(section + 1, "aspect = " + value);
            }
            File.WriteAllLines(path, lines);
        }

        // ---------------------------------------------------------------- game tab

        void RefreshGameTab()
        {
            RomText.Text = string.IsNullOrEmpty(settings.RomPath) ? "Not picked yet" : settings.RomPath;
            var rc = GameFiles.CheckGame(settings.RomPath);
            RomCheckText.Text = string.IsNullOrEmpty(settings.RomPath) ? "" : GameFiles.Explain(rc);
            RomCheckText.Foreground = rc == FileCheck.Ok ? Good : Warn;

            var ver = GameFiles.InstalledUpdate(DataDir());
            UpdateText.Text = ver >= GameFiles.Update12 ? "Installed."
                : ver > 0 ? "An older update is installed: Stars Deluxe needs v1.2."
                : "Not installed: without it the plain game starts.";
            UpdateText.Foreground = ver >= GameFiles.Update12 ? Good : Warn;
            InstallUpdateButton.Content = ver >= GameFiles.Update12 ? "Reinstall…" : "Install update…";

            var save = GameFiles.SaveFile(DataDir());
            int backups = Directory.Exists(BackupDir) ? Directory.GetFiles(BackupDir, "main-*").Length : 0;
            SaveText.Text = save == null
                ? "No save yet: play and save once."
                : $"Last saved {File.GetLastWriteTime(save):d MMM, HH:mm}. {backups} backup{(backups == 1 ? "" : "s")} in Documents\\Stars Deluxe Backups.";
            SaveText.Foreground = Info;

            LauncherBuildText.Text = installed == null ? "Not installed yet."
                : $"{installed.Version}{(installed.LiveUltrawide ? " · live 21:9" : "")}";
        }

        /// <summary>Copies the save to Documents\Stars Deluxe Backups; null if there is no save yet.</summary>
        static string BackupSave(string note = "")
        {
            var save = GameFiles.SaveFile(DataDir());
            if (save == null) return null;
            Directory.CreateDirectory(BackupDir);
            var to = System.IO.Path.Combine(BackupDir, $"main-{DateTime.Now:yyyy-MM-dd_HH-mm-ss}{note}");
            File.Copy(save, to, true);
            return to;
        }

        void BackupSave_Click(object sender, RoutedEventArgs e)
        {
            var to = BackupSave();
            if (to == null) { SaveText.Text = "No save yet: play and save once."; return; }
            RefreshGameTab();
            SaveText.Text = "Backed up to " + to;
            SaveText.Foreground = Good;
        }

        void OpenBackups_Click(object sender, RoutedEventArgs e)
        {
            Directory.CreateDirectory(BackupDir);
            OpenFolder(BackupDir);
        }

        async void InstallUpdate_Click(object sender, RoutedEventArgs e)
        {
            var cia = PickFile("Pick the Ultra Sun v1.2 update (.cia)", "3DS update (*.cia)|*.cia|All files|*.*");
            if (cia == null) return;
            var check = GameFiles.CheckUpdateCia(cia);
            if (check != FileCheck.Ok) { UpdateText.Text = GameFiles.Explain(check, update: true); UpdateText.Foreground = Warn; return; }
            UpdateText.Text = "Installing…";
            UpdateText.Foreground = Info;
            var result = await InstallUpdate(cia);
            RefreshGameTab();
            if (result != null) { UpdateText.Text = result; UpdateText.Foreground = Warn; }
        }

        /// <summary>Installs a .cia with the game's own installer ("Stars Deluxe.exe -i").
        /// Returns null on success, else why not.</summary>
        async Task<string> InstallUpdate(string cia)
        {
            if (installed == null) return "Stars Deluxe isn't installed yet.";
            if (GameRunning()) return "Close the game first.";
            var psi = new ProcessStartInfo(System.IO.Path.Combine(GameDir, GameExe)) { WorkingDirectory = GameDir, UseShellExecute = false };
            psi.ArgumentList.Add("-i");
            psi.ArgumentList.Add(cia);
            using var p = Process.Start(psi);
            await p.WaitForExitAsync();
            return p.ExitCode switch
            {
                0 => null,
                3 => "Could not open the file.",
                4 => "File not found.",
                5 => "The install was stopped.",
                6 => "That .cia is damaged or not a 3DS file.",
                7 => GameFiles.Explain(FileCheck.Encrypted),
                _ => $"Install failed (code {p.ExitCode}).",
            };
        }

        // ---------------------------------------------------------------- guided setup

        int step;
        string setupRom, setupCia, setupMessage;
        Task<(string game, string update)> search;

        void RunSetup_Click(object sender, RoutedEventArgs e) => StartSetup();

        void StartSetup()
        {
            step = 0;
            setupMessage = null;
            setupRom = GameFiles.CheckGame(settings.RomPath) == FileCheck.Ok ? settings.RomPath : null;
            search = Task.Run(GameFiles.Find);
            HomeView.Visibility = SettingsView.Visibility = Visibility.Collapsed;
            SetupView.Visibility = Visibility.Visible;
            ShowStep();
        }

        void FinishSetup(bool play)
        {
            settings.SetupDone = true;
            SaveSettings();
            SetupView.Visibility = Visibility.Collapsed;
            HomeView.Visibility = Visibility.Visible;
            RefreshGameTab();
            if (play) _ = Play();
        }

        void Check(string icon, Brush color, string status, string path = null)
        {
            StepCheck.Visibility = Visibility.Visible;
            StepIcon.Text = icon;
            StepIcon.Foreground = color;
            StepStatus.Text = status;
            StepPath.Text = path ?? "";
            StepPath.Visibility = path == null ? Visibility.Collapsed : Visibility.Visible;
        }

        const string IconOk = "", IconWarn = "", IconWait = "", IconInfo = "";

        async void ShowStep()
        {
            const int steps = 5;
            StepDots.Children.Clear();
            for (int i = 0; i < steps; i++)
                StepDots.Children.Add(new Ellipse
                {
                    Width = i == step ? 22 : 8, Height = 8, Margin = new Thickness(4, 0, 4, 0),
                    Fill = i <= step ? Good : new SolidColorBrush(Color.FromArgb(0x40, 0xFF, 0xFF, 0xFF)),
                });
            StepKicker.Text = $"SETUP · STEP {step + 1} OF {steps}";
            StepCheck.Visibility = StepDisplay.Visibility = Visibility.Collapsed;
            StepBack.Visibility = step > 0 && step < 4 ? Visibility.Visible : Visibility.Hidden;
            StepAlt.Visibility = Visibility.Collapsed;
            StepNext.IsEnabled = true;

            switch (step)
            {
                case 0:
                    StepTitle.Text = "Let's get you playing";
                    StepBody.Text = "This takes a minute. You need your own Pokémon Ultra Sun and its v1.2 update, both decrypted. "
                                  + "Stars Deluxe never downloads or shares game files.";
                    if (installed != null) Check(IconOk, Good, $"Stars Deluxe {installed.Version} is installed.");
                    else Check(IconWait, Info, busy ? "Installing Stars Deluxe…" : "Stars Deluxe will be installed.");
                    StepNext.Content = "Let's go";
                    StepAlt.Content = "Skip setup";
                    StepAlt.Visibility = settings.SetupDone ? Visibility.Collapsed : Visibility.Visible;
                    break;

                case 1:
                    StepTitle.Text = "Your game file";
                    StepBody.Text = "Pick your Pokémon Ultra Sun game: the .cci or .3ds file. I'm looking in Downloads, Desktop, Documents and Games.";
                    StepAlt.Content = "Pick file…";
                    StepAlt.Visibility = Visibility.Visible;
                    StepNext.Content = "Next";
                    if (setupRom == null)
                    {
                        Check(IconWait, Info, "Looking for it…");
                        StepNext.IsEnabled = false;
                        var found = await search;
                        if (step != 1) return;
                        setupRom ??= found.game;
                    }
                    if (setupRom == null)
                    {
                        Check(IconInfo, Info, setupMessage ?? "Didn't find it. Pick it with \"Pick file…\".");
                        StepNext.IsEnabled = false;
                    }
                    else
                    {
                        var c = GameFiles.CheckGame(setupRom);
                        Check(c == FileCheck.Ok ? IconOk : IconWarn, c == FileCheck.Ok ? Good : Warn, GameFiles.Explain(c), setupRom);
                        StepNext.IsEnabled = c == FileCheck.Ok;
                    }
                    break;

                case 2:
                    StepTitle.Text = "The v1.2 update";
                    StepBody.Text = "Stars Deluxe is built on Ultra Sun v1.2. The update goes into the game's own storage once; you can delete the .cia afterwards.";
                    StepAlt.Content = "Pick file…";
                    if (GameFiles.InstalledUpdate(DataDir()) >= GameFiles.Update12)
                    {
                        Check(IconOk, Good, "The v1.2 update is installed.");
                        StepNext.Content = "Next";
                        break;
                    }
                    StepAlt.Visibility = Visibility.Visible;
                    if (installed == null)
                    {
                        Check(IconWait, Info, "Waiting for Stars Deluxe to finish installing…");
                        StepNext.Content = "Install";
                        StepNext.IsEnabled = false;
                        break;
                    }
                    if (setupCia == null)
                    {
                        var found = await search;
                        if (step != 2) return;
                        setupCia ??= found.update;
                    }
                    if (setupMessage != null)
                    {
                        Check(IconWarn, Warn, setupMessage, setupCia);
                        StepNext.Content = "Skip for now";
                    }
                    else if (setupCia == null)
                    {
                        Check(IconInfo, Info, "Didn't find a decrypted v1.2 update. Pick it with \"Pick file…\", or skip: without it the plain game starts.");
                        StepNext.Content = "Skip for now";
                    }
                    else
                    {
                        var c = GameFiles.CheckUpdateCia(setupCia);
                        Check(c == FileCheck.Ok ? IconOk : IconWarn, c == FileCheck.Ok ? Good : Warn, GameFiles.Explain(c, update: true), setupCia);
                        StepNext.Content = c == FileCheck.Ok ? "Install" : "Skip for now";
                    }
                    break;

                case 3:
                {
                    var s = Screen();
                    bool wide = IsUltrawide(s);
                    int res = RecommendedResolution(s.h);
                    StepTitle.Text = "Your screen";
                    StepBody.Text = $"Your monitor is {s.w}×{s.h}" + (s.hz > 1 ? $" at {s.hz} Hz" : "") + ". These settings fit it; change them any time in Settings.";
                    StepDisplay.Visibility = Visibility.Visible;
                    SetupWide.IsChecked = wide;
                    SetupWideNote.Text = wide ? "Your screen is ultrawide: recommended." : "Your screen is 16:9: leave this off.";
                    SetupFull.IsChecked = true;
                    SetupRes.Text = $"{res}× · {240 * res}p";
                    StepNext.Content = "Use these";
                    break;
                }

                case 4:
                    StepTitle.Text = "All set";
                    StepBody.Text = WideAvailable
                        ? "Press Play whenever you're ready. The 21:9 switch on the home screen works while you play."
                        : "Press Play whenever you're ready.";
                    var ok = GameFiles.InstalledUpdate(DataDir()) >= GameFiles.Update12;
                    Check(ok ? IconOk : IconWarn, ok ? Good : Warn,
                        ok ? "Game file and v1.2 update are ready." : "The v1.2 update is missing: the plain game starts until you install it (Settings › Game).");
                    StepNext.Content = "Play";
                    StepAlt.Content = "Not now";
                    StepAlt.Visibility = Visibility.Visible;
                    break;
            }
        }

        async void StepNext_Click(object sender, RoutedEventArgs e)
        {
            switch (step)
            {
                case 1:
                    settings.RomPath = setupRom;
                    SaveSettings();
                    break;
                case 2:
                    if (StepNext.Content as string == "Install" && setupCia != null)
                    {
                        StepNext.IsEnabled = StepAlt.IsEnabled = false;
                        Check(IconWait, Info, "Installing the update… (a confirmation window pops up when it's done)", setupCia);
                        setupMessage = await InstallUpdate(setupCia);
                        StepAlt.IsEnabled = true;
                        if (setupMessage != null) { ShowStep(); return; }
                    }
                    break;
                case 3:
                    var s = Screen();
                    gfx.Resolution = RecommendedResolution(s.h);
                    gfx.Fullscreen = SetupFull.IsChecked == true;
                    gfx.Vulkan = true;
                    gfx.Vsync = true;
                    if (WideAvailable) SetUltrawide(SetupWide.IsChecked == true);
                    SaveGraphics();
                    ShowGraphics();
                    break;
                case 4:
                    FinishSetup(play: true);
                    return;
            }
            step++;
            setupMessage = null;
            ShowStep();
        }

        void StepAlt_Click(object sender, RoutedEventArgs e)
        {
            switch (step)
            {
                case 0:
                case 4:
                    FinishSetup(play: false);
                    return;
                case 1:
                {
                    var f = PickFile("Pick your Pokémon Ultra Sun game file", "3DS game (*.cci;*.3ds;*.cxi)|*.cci;*.3ds;*.cxi|All files|*.*");
                    if (f != null) setupRom = f;
                    break;
                }
                case 2:
                {
                    var f = PickFile("Pick the Ultra Sun v1.2 update (.cia)", "3DS update (*.cia)|*.cia|All files|*.*");
                    if (f != null) { setupCia = f; setupMessage = null; }
                    break;
                }
            }
            ShowStep();
        }

        void StepBack_Click(object sender, RoutedEventArgs e)
        {
            if (step > 0) step--;
            setupMessage = null;
            ShowStep();
        }

        // ---------------------------------------------------------------- builds

        static InstallInfo ReadInstall()
        {
            try
            {
                var f = System.IO.Path.Combine(GameDir, "launcher-install.json");
                var exe = System.IO.Path.Combine(GameDir, GameExe);
                if (File.Exists(f) && File.Exists(exe))
                {
                    var info = JsonSerializer.Deserialize<InstallInfo>(File.ReadAllText(f));
                    if (!info.LiveUltrawide && GameFiles.FollowsAspect(exe))
                    {
                        info.LiveUltrawide = true;   // installed by an older launcher
                        File.WriteAllText(f, JsonSerializer.Serialize(info));
                    }
                    return info;
                }
            }
            catch { }
            return null;
        }

        /// <summary>21:9 needs a build with emulator/stars-deluxe-21x9.patch, which follows the
        /// switch while the game runs. Builds without it stay 16:9: the switch is hidden and their
        /// settings file is left alone.</summary>
        bool WideAvailable => installed != null && installed.LiveUltrawide;

        void ShowBuild()
        {
            var wide = WideAvailable ? Visibility.Visible : Visibility.Collapsed;
            UltrawideQuickRow.Visibility = UltrawideRow.Visibility = UltrawideLine.Visibility = wide;
            SetupWideRow.Visibility = SetupWideLine.Visibility = wide;
            BuildText.Text = installed == null
                ? "Not installed yet · " + BaseDir.TrimEnd('\\')
                : $"Stars Deluxe {installed.Version}{(installed.LiveUltrawide ? " · live 21:9" : "")} · {GameDir}";
            if (!GameRunning()) PlayLabel.Text = installed == null ? "Install" : "Play";
            LauncherBuildText.Text = installed == null ? "Not installed yet."
                : $"{installed.Version}{(installed.LiveUltrawide ? " · live 21:9" : "")}";
        }

        /// <summary>0.1.0-beta.6 → 0.1.0.6 (a release without a beta number sorts after all betas).</summary>
        static Version BaseVersion(string v)
        {
            var m = Regex.Match(v ?? "", @"^v?(\d+)\.(\d+)\.(\d+)(?:-beta\.(\d+))?");
            if (!m.Success) return new Version(0, 0);
            int beta = m.Groups[4].Success ? int.Parse(m.Groups[4].Value) : 100000;
            return new Version(int.Parse(m.Groups[1].Value), int.Parse(m.Groups[2].Value), int.Parse(m.Groups[3].Value), beta);
        }

        static async Task<Candidate> NewestOfficial()
        {
            using var http = new HttpClient { Timeout = TimeSpan.FromSeconds(8) };
            http.DefaultRequestHeaders.UserAgent.ParseAdd("StarsDeluxeLauncher/0.2");
            http.DefaultRequestHeaders.Accept.ParseAdd("application/vnd.github+json");
            var json = await http.GetStringAsync($"https://api.github.com/repos/{Repo}/releases?per_page=10");
            using var doc = JsonDocument.Parse(json);
            foreach (var rel in doc.RootElement.EnumerateArray())
            {
                if (rel.GetProperty("draft").GetBoolean()) continue;
                var tag = rel.GetProperty("tag_name").GetString();
                string zip = null, zipName = null, sums = null, allSums = null;
                foreach (var asset in rel.GetProperty("assets").EnumerateArray())
                {
                    var name = asset.GetProperty("name").GetString() ?? "";
                    var url = asset.GetProperty("browser_download_url").GetString();
                    // The game is StarsDeluxe-<version>-windows.zip; the launcher's own zip is not a game build.
                    if (name.StartsWith("StarsDeluxe-", StringComparison.OrdinalIgnoreCase)
                        && name.EndsWith("-windows.zip", StringComparison.OrdinalIgnoreCase)) { zip = url; zipName = name; }
                    else if (name.Equals("SHA256SUMS-windows.txt", StringComparison.OrdinalIgnoreCase)) sums = url;
                    else if (name.Equals("SHA256SUMS", StringComparison.OrdinalIgnoreCase)) allSums = url;
                }
                if (zip != null)
                    return new Candidate
                    {
                        Version = tag.TrimStart('v'),
                        Base = BaseVersion(tag),
                        ZipUrl = zip,
                        ZipName = zipName,
                        SumsUrl = sums ?? allSums,
                    };
            }
            return null;
        }

        /// <summary>Only downloads attached to this repo's own releases.</summary>
        static bool FromOurReleases(string url) =>
            Uri.TryCreate(url, UriKind.Absolute, out var u)
            && u.Scheme == Uri.UriSchemeHttps
            && u.Host.Equals("github.com", StringComparison.OrdinalIgnoreCase)
            && u.AbsolutePath.StartsWith($"/{Repo}/releases/download/", StringComparison.OrdinalIgnoreCase);

        /// <summary>The zip's SHA-256 from the release's checksum file.</summary>
        static async Task<string> ExpectedHash(string sumsUrl, string zipName)
        {
            using var http = new HttpClient { Timeout = TimeSpan.FromSeconds(30) };
            http.DefaultRequestHeaders.UserAgent.ParseAdd("StarsDeluxeLauncher/0.2");
            var text = await http.GetStringAsync(sumsUrl);
            foreach (var line in text.Split('\n'))
            {
                var m = Regex.Match(line.Trim(), @"^([0-9a-fA-F]{64})\s+\*?(.+)$");
                if (m.Success && m.Groups[2].Value.Trim().Equals(zipName, StringComparison.OrdinalIgnoreCase))
                    return m.Groups[1].Value.ToLowerInvariant();
            }
            return null;
        }

        static string Sha256(string file)
        {
            using var s = File.OpenRead(file);
            using var sha = System.Security.Cryptography.SHA256.Create();
            return Convert.ToHexString(sha.ComputeHash(s)).ToLowerInvariant();
        }

        /// <summary>The newest release on GitHub.</summary>
        static async Task<(Candidate best, string note)> FindNewest()
        {
            try { return (await NewestOfficial(), null); }
            catch { return (null, "GitHub did not answer"); }
        }

        static bool SameBuild(InstallInfo i, Candidate c) => i != null && c != null && i.Version == c.Version;

        void CheckNow_Click(object sender, RoutedEventArgs e) => _ = CheckForUpdates(install: true);

        async Task CheckForUpdates(bool install)
        {
            if (busy) return;
            busy = true;
            PlayButton.IsEnabled = CheckNowButton.IsEnabled = false;
            try
            {
                StatusText.Text = "Checking for a newer build…";
                var (best, note) = await FindNewest();
                if (best == null)
                {
                    StatusText.Text = installed == null
                        ? (note != null ? $"Can't download the game yet ({note}). It tries again at the next start."
                                        : "No Windows build is on the releases page yet. It downloads by itself once there is one.")
                        : $"Can't check for updates ({note ?? "nothing found"}).";
                    return;
                }
                if (SameBuild(installed, best) || (installed != null && BaseVersion(installed.Version) > best.Base))
                {
                    StatusText.Text = "Up to date.";
                    return;
                }
                if (!install)
                {
                    StatusText.Text = $"{best.Version} is available.";
                    return;
                }
                if (GameRunning())
                {
                    StatusText.Text = $"{best.Version} is available: it installs when the game is closed.";
                    return;
                }
                await Install(best);
            }
            catch (Exception ex)
            {
                StatusText.Text = "Update failed: " + ex.Message;
            }
            finally
            {
                ProgressTrack.Visibility = Visibility.Collapsed;
                busy = false;
                PlayButton.IsEnabled = !GameRunning();
                CheckNowButton.IsEnabled = true;
                LauncherBuildText.Text = installed == null ? StatusText.Text
                    : $"{installed.Version}{(installed.LiveUltrawide ? " · live 21:9" : "")} · {StatusText.Text}";
            }
        }

        async Task Install(Candidate c)
        {
            if (!FromOurReleases(c.ZipUrl) || !FromOurReleases(c.SumsUrl))
                throw new InvalidOperationException(c.SumsUrl == null
                    ? $"{c.Version} has no checksum file, so it can't be checked."
                    : $"the download isn't from github.com/{Repo}.");
            if (Directory.Exists(GameDir) && !File.Exists(System.IO.Path.Combine(GameDir, "launcher-install.json")))
                throw new InvalidOperationException(
                    "there's already a folder called \"game\" next to the launcher, and the launcher didn't make it. Move or rename it, then try again.");
            Recover();

            var staging = GameDir + ".new";
            DeleteKeepingSaves(staging);
            Directory.CreateDirectory(staging);

            StatusText.Text = $"Checking {c.Version}…";
            var expected = await ExpectedHash(c.SumsUrl, c.ZipName)
                ?? throw new InvalidOperationException($"{c.ZipName} isn't in the release's checksum file.");
            var zip = System.IO.Path.Combine(System.IO.Path.GetTempPath(), c.ZipName);
            await Download(c.ZipUrl, zip, c.Version);
            StatusText.Text = $"Checking the download…";
            var actual = await Task.Run(() => Sha256(zip));
            if (actual != expected)
            {
                File.Delete(zip);
                throw new InvalidOperationException("the download doesn't match the release's checksum. Nothing was changed.");
            }

            StatusText.Text = $"Unpacking {c.Version}…";
            await Task.Run(() =>
            {
                var unpack = staging + ".zip";
                if (Directory.Exists(unpack)) Directory.Delete(unpack, true);
                ZipFile.ExtractToDirectory(zip, unpack);
                // The zip holds one folder with the game in it (or the game directly).
                var exe = Directory.GetFiles(unpack, GameExe, SearchOption.AllDirectories).First();
                Directory.Delete(staging, true);
                Directory.Move(System.IO.Path.GetDirectoryName(exe), staging);
                if (Directory.Exists(unpack)) Directory.Delete(unpack, true);
                File.Delete(zip);
            });

            // A portable install keeps its saves in game\user. The player's folder always wins
            // over the one in the zip, which only holds defaults.
            var oldUser = System.IO.Path.Combine(GameDir, "user");
            var newUser = System.IO.Path.Combine(staging, "user");
            if (Directory.Exists(oldUser) && Directory.Exists(newUser)) Directory.Delete(newUser, true);

            var info = new InstallInfo { Version = c.Version, Source = c.ZipUrl,
                LiveUltrawide = GameFiles.FollowsAspect(System.IO.Path.Combine(staging, GameExe)) };
            File.WriteAllText(System.IO.Path.Combine(staging, "launcher-install.json"), JsonSerializer.Serialize(info));

            // Every update backs the save up first.
            BackupSave($"-before-{c.Version}");

            // Swap the folders; the user folder moves across last. If anything stops halfway,
            // Recover() puts it back on the next start, and nothing with a save in it is deleted.
            var old = GameDir + ".old";
            DeleteKeepingSaves(old);
            if (Directory.Exists(GameDir)) Directory.Move(GameDir, old);
            try { Directory.Move(staging, GameDir); }
            catch
            {
                if (!Directory.Exists(GameDir) && Directory.Exists(old)) Directory.Move(old, GameDir);
                throw;
            }
            Recover();
            DeleteKeepingSaves(old);

            installed = info;
            ShowBuild();
            StatusText.Text = $"Installed {c.Version}.";
        }

        /// <summary>Finishes an update that stopped halfway: the old install comes back if the
        /// new one never arrived, and a user folder left in game.old moves into game.</summary>
        static void Recover()
        {
            var old = GameDir + ".old";
            if (!Directory.Exists(GameDir) && Directory.Exists(old)) Directory.Move(old, GameDir);
            var oldUser = System.IO.Path.Combine(old, "user");
            var user = System.IO.Path.Combine(GameDir, "user");
            if (Directory.Exists(oldUser) && Directory.Exists(GameDir) && !Directory.Exists(user))
                Directory.Move(oldUser, user);
        }

        /// <summary>Deletes a leftover game.new or game.old, but a user folder in it that holds a
        /// save goes to the backups folder first.</summary>
        static void DeleteKeepingSaves(string dir)
        {
            if (!Directory.Exists(dir)) return;
            var user = System.IO.Path.Combine(dir, "user");
            if (Directory.Exists(user) && GameFiles.SaveFile(user) != null)
                CopyDir(user, System.IO.Path.Combine(BackupDir, $"user-{DateTime.Now:yyyy-MM-dd_HH-mm-ss}"));
            Directory.Delete(dir, true);
        }

        async Task Download(string url, string file, string label)
        {
            using var http = new HttpClient { Timeout = TimeSpan.FromMinutes(10) };
            http.DefaultRequestHeaders.UserAgent.ParseAdd("StarsDeluxeLauncher/0.2");
            using var resp = await http.GetAsync(url, HttpCompletionOption.ResponseHeadersRead);
            resp.EnsureSuccessStatusCode();
            long total = resp.Content.Headers.ContentLength ?? 0, done = 0;
            ProgressTrack.Visibility = Visibility.Visible;
            using var src = await resp.Content.ReadAsStreamAsync();
            using var dst = File.Create(file);
            var buf = new byte[1 << 16];
            int n;
            while ((n = await src.ReadAsync(buf, 0, buf.Length)) > 0)
            {
                await dst.WriteAsync(buf, 0, n);
                done += n;
                if (total > 0)
                {
                    ProgressFill.Width = ProgressTrack.Width * done / total;
                    StatusText.Text = $"Downloading {label}… {done / 1048576} of {total / 1048576} MB";
                }
            }
        }

        static void CopyDir(string from, string to)
        {
            foreach (var d in Directory.GetDirectories(from, "*", SearchOption.AllDirectories))
                Directory.CreateDirectory(System.IO.Path.Combine(to, System.IO.Path.GetRelativePath(from, d)));
            foreach (var f in Directory.GetFiles(from, "*", SearchOption.AllDirectories))
                File.Copy(f, System.IO.Path.Combine(to, System.IO.Path.GetRelativePath(from, f)), true);
        }

        // ---------------------------------------------------------------- play

        bool GameRunning() => game != null && !game.HasExited;

        void AttachToRunningGame()
        {
            var exe = System.IO.Path.GetFullPath(System.IO.Path.Combine(GameDir, GameExe));
            foreach (var p in Process.GetProcessesByName(System.IO.Path.GetFileNameWithoutExtension(GameExe)))
            {
                try
                {
                    if (string.Equals(p.MainModule?.FileName, exe, StringComparison.OrdinalIgnoreCase))
                    {
                        Watch(p);
                        return;
                    }
                }
                catch { }
            }
        }

        void Watch(Process p)
        {
            game = p;
            game.EnableRaisingEvents = true;
            game.Exited += (s, e) => Dispatcher.Invoke(() =>
            {
                game = null;
                PlayButton.IsEnabled = true;
                PlayLabel.Text = "Play";
                StatusText.Text = "The game was closed.";
                if (gfxPending)
                {
                    try { WriteGraphics(); DisplayNote.Text = "Saved."; } catch { }
                }
            });
            PlayButton.IsEnabled = false;
            PlayLabel.Text = "Playing";
        }

        async void Play_Click(object sender, RoutedEventArgs e) => await Play();

        async Task Play()
        {
            if (GameRunning() || busy) return;
            if (installed == null)
            {
                await CheckForUpdates(install: true);
                if (installed == null) return;
            }
            if (GameFiles.CheckGame(settings.RomPath) != FileCheck.Ok)
            {
                StartSetup();
                step = 1;
                ShowStep();
                return;
            }
            try
            {
                if (WideAvailable) WriteAspect(settings.Ultrawide);
                WriteGraphics();
            }
            catch (Exception ex)
            {
                StatusText.Text = "Could not write the game's settings: " + ex.Message;
            }
            var psi = new ProcessStartInfo(System.IO.Path.Combine(GameDir, GameExe))
            {
                WorkingDirectory = GameDir,
                UseShellExecute = false,
            };
            psi.ArgumentList.Add(settings.RomPath);
            try
            {
                Watch(Process.Start(psi));
                StatusText.Text = installed.LiveUltrawide
                    ? "Have fun! The 21:9 switch works while you play."
                    : "Have fun!";
                if (settings.CloseOnPlay) Close();
            }
            catch (Exception ex)
            {
                StatusText.Text = "Could not start the game: " + ex.Message;
            }
        }

        // ---------------------------------------------------------------- files

        string PickFile(string title, string filter)
        {
            var dlg = new OpenFileDialog { Title = title, Filter = filter };
            return dlg.ShowDialog(this) == true ? dlg.FileName : null;
        }

        void ChangeRom_Click(object sender, RoutedEventArgs e)
        {
            var f = PickFile("Pick your Pokémon Ultra Sun game file", "3DS game (*.cci;*.3ds;*.cxi)|*.cci;*.3ds;*.cxi|All files|*.*");
            if (f == null) return;
            var c = GameFiles.CheckGame(f);
            if (c == FileCheck.Ok)
            {
                settings.RomPath = f;
                SaveSettings();
                RefreshGameTab();
            }
            else
            {
                RefreshGameTab();
                RomCheckText.Text = GameFiles.Explain(c) + " (kept the old one)";
                RomCheckText.Foreground = Warn;
            }
        }

        // ---------------------------------------------------------------- chrome + links

        void TitleBar_MouseDown(object sender, MouseButtonEventArgs e)
        {
            if (e.ButtonState == MouseButtonState.Pressed) DragMove();
        }

        void Minimize_Click(object sender, RoutedEventArgs e) => WindowState = WindowState.Minimized;
        void Close_Click(object sender, RoutedEventArgs e) => Close();

        void ShowSettings_Click(object sender, RoutedEventArgs e)
        {
            HomeView.Visibility = Visibility.Collapsed;
            SettingsView.Visibility = Visibility.Visible;
            ShowGraphics();
            RefreshGameTab();
        }

        void HideSettings_Click(object sender, RoutedEventArgs e)
        {
            SettingsView.Visibility = Visibility.Collapsed;
            HomeView.Visibility = Visibility.Visible;
        }

        static void OpenFolder(string path)
        {
            if (Directory.Exists(path))
                Process.Start(new ProcessStartInfo("explorer.exe", "\"" + path + "\"") { UseShellExecute = true });
        }

        void OpenGameFolder_Click(object sender, RoutedEventArgs e) =>
            OpenFolder(Directory.Exists(GameDir) ? GameDir : BaseDir);

        void OpenLogs_Click(object sender, RoutedEventArgs e) => OpenFolder(DataDir());
    }
}
