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

        // "--factions" dumps the resolved skirmish countries/factions/colors.
        if (e.Args.Any(a => string.Equals(a, "--factions", StringComparison.OrdinalIgnoreCase)))
        {
            RunFactionDump();
            Shutdown(0);
            return;
        }

        // "--verify-spawn [map]" generates spawn.ini/spawnmap.ini for a map and
        // checks the files the spawner will read, then restores the previous
        // spawn files. Exit code 0 = all checks passed.
        if (e.Args.Any(a => string.Equals(a, "--verify-spawn", StringComparison.OrdinalIgnoreCase)))
        {
            Shutdown(RunVerifySpawn(e.Args));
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

    /// <summary>Writes the skirmish countries, factions and colors to the console.</summary>
    private static void RunFactionDump()
    {
        try { AttachConsole(ATTACH_PARENT_PROCESS); } catch { }
        try
        {
            var countries = RulesCountries.Load();
            var playable = RulesCountries.Playable();
            var factions = LauncherCore.SkirmishFactions();
            Console.WriteLine($"FACTIONS source={(countries.Count > 0 ? "rules" : "fallback")} countries={countries.Count} playable={playable.Count} factions={factions.Count}");
            foreach (var c in countries)
                Console.WriteLine($"  [{c.Index}] {c.House} name='{c.Name}' side='{c.Side}' multiplay={c.Multiplay}");
            foreach (var f in factions)
                Console.WriteLine("  FACTION '" + f.Name + "' -> " + (f.IsHeader ? "HEADER (group, not selectable)" : string.Join(",", f.Countries)));
            var colors = LauncherCore.SkirmishColors();
            Console.WriteLine($"COLORS ({colors.Count}): " + string.Join(", ", colors.Select(c => c.Name + "=" + c.Rgb)));
        }
        catch (Exception ex)
        {
            LauncherLog.Error("Faction dump failed", ex);
            Console.WriteLine("FACTIONS FAILED " + ex.Message);
        }
    }

    /// <summary>
    /// Generates spawn.ini/spawnmap.ini for the configured (or named) skirmish
    /// map, checks the files the spawner will read, and restores any
    /// pre-existing spawn files. Returns 0 when every check passes.
    /// Usage: --verify-spawn [mapRelativePath|mapNameSubstring]
    /// </summary>
    private static int RunVerifySpawn(string[] args)
    {
        var failures = new List<string>();
        void Check(bool ok, string label)
        {
            Console.WriteLine($"  [{(ok ? "PASS" : "FAIL")}] {label}");
            if (!ok) failures.Add(label);
        }

        var backups = new Dictionary<string, byte[]?>
        {
            [SkirmishSpawn.SpawnIniPath] = File.Exists(SkirmishSpawn.SpawnIniPath) ? File.ReadAllBytes(SkirmishSpawn.SpawnIniPath) : null,
            [SkirmishSpawn.SpawnMapPath] = File.Exists(SkirmishSpawn.SpawnMapPath) ? File.ReadAllBytes(SkirmishSpawn.SpawnMapPath) : null,
        };

        try { AttachConsole(ATTACH_PARENT_PROCESS); } catch { }
        try
        {
            var cfg = LauncherCore.LoadConfig();
            var catalog = MapCatalog.Load();
            var wanted = args.SkipWhile(a => !string.Equals(a, "--verify-spawn", StringComparison.OrdinalIgnoreCase)).Skip(1).FirstOrDefault();
            MapEntry? map = null;
            if (!string.IsNullOrWhiteSpace(wanted))
            {
                // Exact relative path/name wins over a substring match, so that
                // e.g. "amazon.mmx" does not resolve to "xamazon01.map".
                map = catalog.AllMaps.FirstOrDefault(m => string.Equals(m.Relative, wanted, StringComparison.OrdinalIgnoreCase))
                    ?? catalog.AllMaps.FirstOrDefault(m => string.Equals(m.Name, wanted, StringComparison.OrdinalIgnoreCase))
                    ?? catalog.AllMaps.FirstOrDefault(m => m.Name.IndexOf(wanted, StringComparison.OrdinalIgnoreCase) >= 0);
            }
            map ??= catalog.AllMaps.FirstOrDefault(m => string.Equals(m.Relative, cfg.Skirmish.SelectedMap, StringComparison.OrdinalIgnoreCase))
                    ?? catalog.AllMaps.FirstOrDefault(m => SkirmishSpawn.SupportsMap(m));
            if (map == null)
            {
                Console.WriteLine("VERIFY-SPAWN FAIL no map found");
                return 1;
            }

            Console.WriteLine($"VERIFY-SPAWN map={map.Relative} packed={PackedMapReader.IsPacked(map.FilePath)}");
            Check(SkirmishSpawn.SupportsMap(map), "map supported by spawner writer");

            SkirmishSpawn.Write(cfg.Skirmish, map);

            Check(File.Exists(SkirmishSpawn.SpawnIniPath), "spawn.ini written");
            var ini = IniFile.Load(SkirmishSpawn.SpawnIniPath);
            Check(string.Equals(ini.Get("Settings", "Scenario"), "spawnmap.ini", StringComparison.OrdinalIgnoreCase), "spawn.ini Scenario=spawnmap.ini");
            Check(int.TryParse(ini.Get("Settings", "GameMode"), out _), "spawn.ini GameMode numeric");
            Check(int.TryParse(ini.Get("Settings", "Side"), out _), "spawn.ini Side numeric");
            Check(ini.Get("HouseCountries", "Multi1") != null, "spawn.ini HouseCountries Multi1 present");
            Check(ini.Get("HouseHandicaps", "Multi1") != null, "spawn.ini HouseHandicaps Multi1 present");
            Check(File.Exists(SkirmishSpawn.SpawnMapPath), "spawnmap.ini written");
            if (File.Exists(SkirmishSpawn.SpawnMapPath))
            {
                var text = Encoding.Latin1.GetString(File.ReadAllBytes(SkirmishSpawn.SpawnMapPath));
                Check(text.IndexOf("[Map]", StringComparison.OrdinalIgnoreCase) >= 0, "spawnmap.ini contains [Map]");
            }
        }
        catch (Exception ex)
        {
            LauncherLog.Error("Verify-spawn failed", ex);
            Console.WriteLine("VERIFY-SPAWN FAILED " + ex.Message);
            failures.Add("exception");
        }
        finally
        {
            foreach (var (path, bytes) in backups)
            {
                try
                {
                    if (bytes == null) { if (File.Exists(path)) File.Delete(path); }
                    else File.WriteAllBytes(path, bytes);
                }
                catch { }
            }
        }

        Console.WriteLine(failures.Count == 0 ? "VERIFY-SPAWN PASS" : $"VERIFY-SPAWN FAIL ({failures.Count})");
        return failures.Count == 0 ? 0 : 1;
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
