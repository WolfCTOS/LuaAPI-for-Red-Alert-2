using System;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Windows;
using System.Windows.Interop;
using System.Windows.Threading;

namespace LuaApiLauncher;

public partial class App : Application
{
    private static Mutex? _singleInstanceMutex;

    [DllImport("user32.dll")] private static extern bool SetForegroundWindow(IntPtr hWnd);
    [DllImport("user32.dll")] private static extern bool ShowWindow(IntPtr hWnd, int nCmdShow);
    [DllImport("user32.dll")] private static extern bool IsIconic(IntPtr hWnd);
    [DllImport("user32.dll")] private static extern bool EnumWindows(EnumWindowsProc lpEnumFunc, IntPtr lParam);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] private static extern int GetWindowText(IntPtr hWnd, StringBuilder lpString, int nMaxCount);
    [DllImport("user32.dll")] private static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint lpdwProcessId);
    [DllImport("kernel32.dll")] private static extern bool AttachConsole(int dwProcessId);
    private delegate bool EnumWindowsProc(IntPtr hWnd, IntPtr lParam);
    private const int SW_RESTORE = 9;
    private const int SW_SHOW = 5;
    private const int ATTACH_PARENT_PROCESS = -1;

    protected override void OnStartup(StartupEventArgs e)
    {
        LauncherLog.Init();
        HookGlobalExceptions();

        // The game reads its INI files as ANSI (CP1251 for a Russian install).
        // The provider has to be registered once for the whole process.
        try { Encoding.RegisterProvider(CodePagesEncodingProvider.Instance); }
        catch (Exception ex) { LauncherLog.Warn("Could not register the ANSI code pages: " + ex.Message); }

        // "--diagnostics" collects the logs and the configuration into a file
        // and exits. It is the way to hand a report over from a script, and
        // it works without a window.
        if (e.Args.Any(a => string.Equals(a, "--diagnostics", StringComparison.OrdinalIgnoreCase)))
        {
            RunDiagnostics();
            Shutdown(0);
            return;
        }

        // "--dump-saves" writes the save names the launcher shows (the names the
        // game stores in the .sav headers) and exits. It is the way to check
        // the naming from a script.
        if (e.Args.Any(a => string.Equals(a, "--dump-saves", StringComparison.OrdinalIgnoreCase)))
        {
            RunDumpSaves();
            Shutdown(0);
            return;
        }

        // "--unpack <map> <section> <out>" decodes one chunked-LZO section
        // ([PreviewPack], [IsoMapPack5]) and writes the raw result (dev diagnostics).
        var unpackIndex = Array.FindIndex(e.Args, a => string.Equals(a, "--unpack", StringComparison.OrdinalIgnoreCase));
        if (unpackIndex >= 0 && unpackIndex + 3 < e.Args.Length)
        {
            RunSectionUnpack(e.Args[unpackIndex + 1], e.Args[unpackIndex + 2], e.Args[unpackIndex + 3]);
            Shutdown(0);
            return;
        }
        // "--preview <map> <png>" extracts the preview the way the battle setup
        // screen does and writes it to a file, then exits. Used to verify the
        // [PreviewPack] decoder against real maps without opening the window.
        var previewIndex = Array.FindIndex(e.Args, a => string.Equals(a, "--preview", StringComparison.OrdinalIgnoreCase));
        if (previewIndex >= 0 && previewIndex + 2 < e.Args.Length)
        {
            RunPreviewDump(e.Args[previewIndex + 1], e.Args[previewIndex + 2]);
            Shutdown(0);
            return;
        }

        // "--factions" prints the countries and factions the launcher resolved from
        // the rules, then exits. Used to check the rules/MIX reader from a script.
        if (e.Args.Any(a => string.Equals(a, "--factions", StringComparison.OrdinalIgnoreCase)))
        {
            RunFactionDump();
            Shutdown(0);
            return;
        }

        // "--bench-maps [count]" times the work one map selection does, for each map,
        // so the battle setup screen can be checked for stalls from a script.
        var benchIndex = Array.FindIndex(e.Args, a => string.Equals(a, "--bench-maps", StringComparison.OrdinalIgnoreCase));
        if (benchIndex >= 0)
        {
            var count = benchIndex + 1 < e.Args.Length && int.TryParse(e.Args[benchIndex + 1], out var n) ? n : 5;
            RunMapBenchmark(count);
            Shutdown(0);
            return;
        }

        // Single instance: prevent concurrent config writes and double launches.
        var mutexName = @"Local\YurisEcho_Launcher_SingleInstance";
        _singleInstanceMutex = new Mutex(true, mutexName, out var createdNew);
        if (!createdNew)
        {
            LauncherLog.Info("Second instance detected; activating existing window and exiting.");
            TryActivateExistingWindow();
            Shutdown();
            return;
        }

        try
        {
            var audit = e.Args.Any(a => string.Equals(a, "--l10n-audit", StringComparison.OrdinalIgnoreCase))
                || string.Equals(System.Environment.GetEnvironmentVariable("L10N_AUDIT"), "1", StringComparison.Ordinal);
            if (audit) L10n.EnableAudit();

            // The language must be known before MainWindow is constructed so the
            // first rendered frame is already in the saved language.
            var cfg = LauncherCore.LoadConfig();
            L10n.SetLanguage(cfg.Language);
            UiSfx.Enabled = cfg.UiSoundsEnabled;
            UiSfx.Install();

            // The state of the installation is written to the log right away:
            // if the launcher never gets as far as the launch button, this is
            // the only record of what it saw.
            LauncherLog.Section("startup");
            LauncherLog.Step("startup", $"root = {LauncherCore.Root}");
            LauncherLog.Step("startup", $"game = {(LauncherCore.Exists(cfg.Gamemd) ? "found" : "MISSING")}, " +
                                         $"syringe = {(LauncherCore.Exists(cfg.Syringe) ? "found" : "MISSING")}, " +
                                         $"luaapi = {(LauncherCore.Exists("LuaAPI.dll") ? "found" : "MISSING")}");
            LauncherLog.Step("startup", $"language = {cfg.Language}, active mods = {cfg.ActiveMods.Count}");

            base.OnStartup(e);

            var window = new MainWindow();
            MainWindow = window;
            // "--open-saves" starts on the save screen instead of the main menu.
            if (e.Args.Any(a => string.Equals(a, "--open-saves", StringComparison.OrdinalIgnoreCase)))
                window.Loaded += (_, _) => window.OpenSaveScreen();
            // "--open-skirmish" does the same for the battle setup screen (screenshots).
            if (e.Args.Any(a => string.Equals(a, "--open-skirmish", StringComparison.OrdinalIgnoreCase)))
                window.Loaded += (_, _) => window.OpenSkirmishScreen();
            // "--shot <file>" renders the window to a PNG and exits (screenshot tooling).
            var shotIndex = Array.FindIndex(e.Args, a => string.Equals(a, "--shot", StringComparison.OrdinalIgnoreCase));
            if (shotIndex >= 0 && shotIndex + 1 < e.Args.Length)
            {
                var shotPath = e.Args[shotIndex + 1];
                // The map catalog loads asynchronously, so the frame is taken after the
                // screen has settled instead of on the first idle tick.
                var timer = new DispatcherTimer { Interval = TimeSpan.FromSeconds(9) };
                timer.Tick += (_, _) =>
                {
                    timer.Stop();
                    try { SaveWindowPng(window, shotPath); LauncherLog.Info("Screenshot written to " + shotPath); }
                    catch (Exception ex) { LauncherLog.Error("Screenshot failed", ex); }
                    finally { Shutdown(0); }
                };
                window.Loaded += (_, _) => timer.Start();
            }
            window.Show();
        }
        catch (Exception ex)
        {
            LauncherLog.Error("Fatal error during startup", ex);
            ShowFatal(ex, L10n.T("Не удалось запустить лаунчер."));
            Shutdown(-1);
        }
    }

    /// <summary>
    /// Writes the diagnostics bundle next to the game and prints the path to
    /// the console the launcher was started from, when there is one.
    /// </summary>
    private static void RunDiagnostics()
    {
        string path = "";
        try
        {
            var cfg = LauncherCore.LoadConfig();
            var mods = LauncherCore.ScanMods();
            var text = LauncherDiagnostics.Build(cfg, mods, cfg.ActiveMods);
            path = LauncherDiagnostics.WriteToFile(text);
            LauncherLog.Info("Diagnostics written to " + path);
        }
        catch (Exception ex)
        {
            LauncherLog.Error("Diagnostics collection failed", ex);
        }

        if (string.IsNullOrEmpty(path)) return;
        try
        {
            AttachConsole(ATTACH_PARENT_PROCESS);
            Console.WriteLine(path);
        }
        catch { }
    }

    /// <summary>
    /// Writes the save names the launcher shows, one "file :: name" per line.
    /// </summary>
    private static void RunDumpSaves()
    {
        try
        {
            var dir = Path.Combine(LauncherCore.Root, "Saved Games");
            var lines = new List<string>();
            if (Directory.Exists(dir))
            {
                foreach (var f in Directory.EnumerateFiles(dir, "*.sav").OrderBy(f => f, StringComparer.OrdinalIgnoreCase))
                {
                    var entry = new SaveEntry
                    {
                        FileName = Path.GetFileName(f),
                        GameName = SaveEntry.ReadGameName(f),
                        Modified = File.GetLastWriteTime(f),
                    };
                    lines.Add(entry.FileName + " :: " + entry.Name);
                }
            }

            var path = Path.Combine(LauncherCore.Root, "saves-dump.txt");
            File.WriteAllLines(path, lines);
            LauncherLog.Info("Save names written to " + path);

            AttachConsole(ATTACH_PARENT_PROCESS);
            Console.WriteLine(path);
        }
        catch (Exception ex)
        {
            LauncherLog.Error("Save name dump failed", ex);
        }
    }

    /// <summary>
    /// Prints the countries and factions resolved from the rules, and where the
    /// rules text came from. Used to check the MIX reader from a script.
    /// </summary>
    private static void RunMapBenchmark(int count)
    {
        AttachConsole(ATTACH_PARENT_PROCESS);
        try
        {
            var maps = MapCatalog.Load().AllMaps.Take(Math.Max(1, count)).ToList();
            Console.WriteLine($"BENCH maps={maps.Count}");
            foreach (var map in maps)
            {
                var sw = System.Diagnostics.Stopwatch.StartNew();
                var rules = RulesCountries.Load();
                var colors = LauncherCore.SkirmishColors();
                var tRules = sw.ElapsedMilliseconds;

                MapPreviewLoader.Load(map.FilePath);
                var tPreview = sw.ElapsedMilliseconds - tRules;

                StartLocations.Read(map, 100, 100);
                var tStarts = sw.ElapsedMilliseconds - tRules - tPreview;

                Console.WriteLine($"  {map.Name,-16} rules+colors={tRules,4} ms  preview={tPreview,4} ms  starts={tStarts,4} ms  (countries={rules.Count}, colors={colors.Count})");
            }
        }
        catch (Exception ex)
        {
            LauncherLog.Error("Map benchmark failed", ex);
            Console.WriteLine("BENCH FAILED " + ex.Message);
        }
    }

    private static void RunFactionDump()
    {
        AttachConsole(ATTACH_PARENT_PROCESS);
        try
        {
            var countries = RulesCountries.Load();
            var playable = RulesCountries.Playable();
            var factions = LauncherCore.SkirmishFactions();
            Console.WriteLine($"FACTIONS source={(countries.Count > 0 ? "rules" : "fallback")} countries={countries.Count} playable={playable.Count} factions={factions.Count}");
            foreach (var c in countries)
                Console.WriteLine($"  [{c.Index}] {c.House} name='{c.Name}' side='{c.Side}' multiplay={c.Multiplay}");
            foreach (var f in factions)
                Console.WriteLine($"  FACTION '{f.Name}' -> {string.Join(',', f.Countries)}");
            var colors = LauncherCore.SkirmishColors();
            Console.WriteLine($"COLORS ({colors.Count}): " + string.Join(", ", colors.Select(c => $"{c.Name}={c.Rgb}")));
        }
        catch (Exception ex)
        {
            LauncherLog.Error("Faction dump failed", ex);
            Console.WriteLine("FACTIONS FAILED " + ex.Message);
        }
    }

    /// <summary>
    /// Decodes one chunked-LZO section of a scenario to a raw file (dev diagnostics).
    /// </summary>
    private static void RunSectionUnpack(string mapPath, string section, string outPath)
    {
        AttachConsole(ATTACH_PARENT_PROCESS);
        try
        {
            var scen = PackedMapReader.IsPacked(mapPath)
                ? (PackedMapReader.TryReadMap(mapPath, out var packedBytes) ? packedBytes : null)
                : File.ReadAllBytes(mapPath);
            if (scen == null) { Console.WriteLine("UNPACK: no scenario body"); return; }
            var raw = MapPreviewLoader.DecodePackedSection(scen, section);
            File.WriteAllBytes(outPath, raw ?? Array.Empty<byte>());
            Console.WriteLine($"UNPACK {section}: {(raw?.Length ?? -1)} bytes -> {outPath} (lzo fail {Lzo.LastFailOffset})");
        }
        catch (Exception ex)
        {
            LauncherLog.Error("Section unpack failed", ex);
            Console.WriteLine("UNPACK FAILED " + ex.Message);
        }
    }

    private static void RunPreviewDump(string mapPath, string outPath)
    {
        try
        {
            var bmp = MapPreviewLoader.Load(mapPath);
            if (bmp == null)
            {
                LauncherLog.Warn($"Preview: nothing decoded for {mapPath} (lzo fail offset {Lzo.LastFailOffset})");
                AttachConsole(ATTACH_PARENT_PROCESS);
                Console.WriteLine($"PREVIEW FAIL {mapPath} lzoFailAt={Lzo.LastFailOffset}");
                return;
            }
            var encoder = new System.Windows.Media.Imaging.PngBitmapEncoder();
            encoder.Frames.Add(System.Windows.Media.Imaging.BitmapFrame.Create(bmp));
            using var fs = File.Create(outPath);
            encoder.Save(fs);
            LauncherLog.Info($"Preview: {mapPath} -> {bmp.PixelWidth}x{bmp.PixelHeight} -> {outPath}");
            AttachConsole(ATTACH_PARENT_PROCESS);
            Console.WriteLine($"PREVIEW OK {bmp.PixelWidth}x{bmp.PixelHeight} {outPath}");
        }
        catch (Exception ex)
        {
            LauncherLog.Error("Preview dump failed", ex);
        }
    }

    /// <summary>
    /// Writes the composed window to a PNG. Used by "--shot" so a screenshot does not
    /// depend on the desktop compositor (PrintWindow can hand back a stale frame of a
    /// WPF window after a view switch).
    /// </summary>
    private static void SaveWindowPng(Window window, string path)
    {
        window.UpdateLayout();
        var w = (int)Math.Ceiling(window.ActualWidth);
        var h = (int)Math.Ceiling(window.ActualHeight);
        if (w <= 0 || h <= 0) throw new InvalidOperationException("Window has no size yet.");
        var rtb = new System.Windows.Media.Imaging.RenderTargetBitmap(w, h, 96, 96, System.Windows.Media.PixelFormats.Pbgra32);
        rtb.Render(window);
        var encoder = new System.Windows.Media.Imaging.PngBitmapEncoder();
        encoder.Frames.Add(System.Windows.Media.Imaging.BitmapFrame.Create(rtb));
        using var fs = File.Create(path);
        encoder.Save(fs);
    }

    protected override void OnExit(ExitEventArgs e)
    {
        try { _singleInstanceMutex?.ReleaseMutex(); } catch { }
        _singleInstanceMutex?.Dispose();
        _singleInstanceMutex = null;
        base.OnExit(e);
    }

    private void HookGlobalExceptions()
    {
        DispatcherUnhandledException += (_, args) =>
        {
            LauncherLog.Error("Unhandled UI exception", args.Exception);
            args.Handled = true;
            ShowFatal(args.Exception, L10n.T("Произошла непредвиденная ошибка."));
        };

        AppDomain.CurrentDomain.UnhandledException += (_, args) =>
        {
            LauncherLog.Error("Unhandled domain exception", args.ExceptionObject as Exception);
        };

        TaskScheduler.UnobservedTaskException += (_, args) =>
        {
            LauncherLog.Error("Unobserved task exception", args.Exception);
            args.SetObserved();
        };
    }

    private void ShowFatal(Exception ex, string userMessage)
    {
        try
        {
            var body = LauncherLog.FriendlyMessage(ex, userMessage) + "\n\n" + L10n.T("Журнал: ") + LauncherLog.Path;
            var result = MessageBox.Show(body + "\n\n" + L10n.T("Открыть журнал сейчас?"),
                "Yuri's Echo", MessageBoxButton.YesNo, MessageBoxImage.Error);
            if (result == MessageBoxResult.Yes) LauncherLog.TryOpen();
        }
        catch
        {
            try { MessageBox.Show(ex.ToString(), "Yuri's Echo - fatal error", MessageBoxButton.OK, MessageBoxImage.Error); } catch { }
        }
    }

    private static void TryActivateExistingWindow()
    {
        try
        {
            var currentPid = (uint)Environment.ProcessId;
            EnumWindows((hWnd, _) =>
            {
                GetWindowThreadProcessId(hWnd, out var pid);
                if (pid == currentPid) return true;
                var sb = new StringBuilder(512);
                GetWindowText(hWnd, sb, sb.Capacity);
                var title = sb.ToString();
                if (!title.StartsWith("Yuri's Echo", StringComparison.OrdinalIgnoreCase) &&
                    !title.StartsWith("YURI'S ECHO", StringComparison.OrdinalIgnoreCase))
                    return true;
                if (IsIconic(hWnd)) ShowWindow(hWnd, SW_RESTORE); else ShowWindow(hWnd, SW_SHOW);
                SetForegroundWindow(hWnd);
                return false;
            }, IntPtr.Zero);
        }
        catch (Exception ex)
        {
            LauncherLog.Error("Failed to activate existing launcher window", ex);
        }
    }
}
