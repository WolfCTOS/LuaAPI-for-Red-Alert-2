using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;

namespace LuaApiLauncher;

/// <summary>One country the rules register, as the skirmish setup offers it.</summary>
public sealed class CountryOption
{
    /// <summary>Index in the rules' [Countries] table. The spawner identifies a house by it.</summary>
    public int Index { get; init; }
    /// <summary>House section in the rules, e.g. "Alliance".</summary>
    public string House { get; init; } = "";
    /// <summary>Name the rules give the country (Name= of the house section).</summary>
    public string Name { get; init; } = "";
    /// <summary>Side the house belongs to: GDI, Nod or ThirdSide.</summary>
    public string Side { get; init; } = "";
    /// <summary>The rules mark the house as playable (Multiplay=yes).</summary>
    public bool Multiplay { get; init; }

    /// <summary>Label for the setup table: the rules' name, the house name as fallback.</summary>
    public string Label => Name.Length > 0 ? Name : House;
}

/// <summary>A faction of the mod: the houses that play together.</summary>
public sealed class FactionOption
{
    /// <summary>Name the rules give the faction (the key of its [Factions] entry).</summary>
    public string Name { get; init; } = "";
    /// <summary>Houses of the faction in rules order. The first one is the country the player gets.</summary>
    public List<int> Countries { get; init; } = new();
    /// <summary>Index of the first house: the country index the spawner expects.</summary>
    public int PrimaryIndex => Countries.Count > 0 ? Countries[0] : -1;
}

/// <summary>
/// The country table of rulesmd.ini.
///
/// The spawner identifies a house by its index in the rules' [Countries] table:
/// [Settings] Side and [HouseCountries] MultiN carry that index, and the engine
/// resolves it against the loaded rules. The skirmish setup therefore has to
/// offer exactly the countries the rules register - a hardcoded client list
/// would offer countries the rules do not know and would hide the ones they do.
/// </summary>
public static class RulesCountries
{
    /// <summary>Houses that are not countries: side containers, neutrals, observer.</summary>
    private static readonly HashSet<string> NotCountries = new(StringComparer.OrdinalIgnoreCase)
    {
        "GDI", "Nod", "Neutral", "Special", "Observer"
    };

    /// <summary>What the rules say about one house.</summary>
    private sealed class HouseInfo
    {
        public string Name { get; set; } = "";
        public string Side { get; set; } = "";
        public bool Multiplay { get; set; }
    }

    private sealed record Cache(string Path, long Ticks, long Size, List<CountryOption> Countries, List<FactionOption> Factions)
    {
        /// <summary>Cheap fingerprint of every candidate source (file mtime/size).</summary>
        public string Signature { get; init; } = "";
        public List<(string Name, string Rgb)> Colors { get; init; } = new();
    }

    private static readonly object _gate = new();
    private static Cache? _cache;

    public static string RulesPath => Path.Combine(LauncherCore.Root, "rulesmd.ini");

    /// <summary>Every country of the rules table, in index order.</summary>
    public static List<CountryOption> Load(string? path = null) => Get(path).Countries;
    /// <summary>
    /// The countries the rules mark as playable. If a rules file marks none of
    /// them playable, every country is offered instead - an empty setup table
    /// would be worse than a wrong one.
    /// </summary>
    public static List<CountryOption> Playable(string? path = null)
    {
        var all = Get(path).Countries;
        var playable = all.FindAll(c => c.Multiplay);
        return playable.Count > 0 ? playable : all;
    }

    /// <summary>
    /// The factions of the rules: the [Factions] section, whose entries name a
    /// faction and list its houses. A faction is what the setup table offers;
    /// its first house is the country the player gets.
    /// </summary>
    public static List<FactionOption> Factions(string? path = null) => Get(path).Factions;

    /// <summary>Returns the parsed rules, cached by a cheap source signature.</summary>
    private static Cache Get(string? path)
    {
        // Checking the fingerprint first matters: resolving the source reads and
        // scans MIX archives, and this is called for every row of the player table.
        var signature = Signature(path);
        lock (_gate)
        {
            // The signature already covers the requested path and every candidate
            // archive, so an unchanged signature means the same rules text.
            if (_cache != null && _cache.Signature == signature) return _cache;
        }

        var source = ResolveSource(path);
        var parsed = Parse(source.Key, source.Ticks, source.Size, source.Lines) with { Signature = signature };
        lock (_gate) { _cache = parsed; }
        return parsed;
    }

    /// <summary>File stats of the loose rules and of every candidate MIX, without reading them.</summary>
    private static string Signature(string? explicitPath)
    {
        var sb = new StringBuilder();
        void Add(string p)
        {
            try
            {
                if (!File.Exists(p)) { sb.Append(p).Append(":-;"); return; }
                var fi = new FileInfo(p);
                sb.Append(p).Append(':').Append(fi.LastWriteTimeUtc.Ticks).Append(':').Append(fi.Length).Append(';');
            }
            catch { sb.Append(p).Append(":?;"); }
        }

        Add(explicitPath ?? RulesPath);
        if (explicitPath == null)
            foreach (var mix in CandidateMixes()) Add(mix);
        return sb.ToString();
    }

    /// <summary>Player colours from the rules' [Colors] table, multiplayer entries only.</summary>
    public static List<(string Name, string Rgb)> Colors() => Get(null).Colors;

    private readonly record struct Source(string Key, long Ticks, long Size, string[] Lines);

    /// <summary>
    /// Finds the rules text. A loose rulesmd.ini wins; otherwise the file is taken
    /// out of a MIX archive, because that is where a retail install keeps it. Mods
    /// override through expandmd##.mix, so a higher number is checked first.
    /// </summary>
    private static Source ResolveSource(string? explicitPath)
    {
        var loose = explicitPath ?? RulesPath;
        try
        {
            if (File.Exists(loose))
            {
                var fi = new FileInfo(loose);
                return new Source(fi.FullName, fi.LastWriteTimeUtc.Ticks, fi.Length, File.ReadAllLines(loose));
            }
        }
        catch (Exception ex)
        {
            LauncherLog.Error("Failed to read rules from " + loose, ex);
        }
        if (explicitPath != null) return new Source(explicitPath, 0, 0, Array.Empty<string>());

        foreach (var mixPath in CandidateMixes())
        {
            var archive = MixArchive.TryOpen(mixPath);
            if (archive == null) continue;
            var payload = archive.FindEntryContaining("[Countries]");
            if (payload == null) continue;

            var fi = new FileInfo(mixPath);
            LauncherLog.Info($"Rules read from MIX: {mixPath} ({payload.Length} bytes)");
            return new Source(mixPath, fi.LastWriteTimeUtc.Ticks, fi.Length, SplitLines(payload));
        }

        return new Source("", 0, 0, Array.Empty<string>());
    }

    /// <summary>MIX archives that can carry rules, highest override priority first.</summary>
    private static IEnumerable<string> CandidateMixes()
    {
        var root = LauncherCore.Root;
        var expands = new List<(int Number, string Path)>();
        try
        {
            foreach (var p in Directory.EnumerateFiles(root, "*.mix"))
            {
                var name = Path.GetFileNameWithoutExtension(p);
                if (!name.StartsWith("expand", StringComparison.OrdinalIgnoreCase)) continue;
                var digits = new string(name.Where(char.IsDigit).ToArray());
                expands.Add((int.TryParse(digits, out var n) ? n : 0, p));
            }
        }
        catch { }

        foreach (var e in expands.OrderByDescending(e => e.Number)) yield return e.Path;

        foreach (var fallback in new[] { "ra2md.mix", "langmd.mix", "ra2.mix" })
        {
            var p = Path.Combine(root, fallback);
            if (File.Exists(p)) yield return p;
        }
    }

    private static string[] SplitLines(byte[] payload)
    {
        var text = Encoding.Latin1.GetString(payload);
        return text.Replace("\r\n", "\n").Replace('\r', '\n').Split('\n');
    }

    /// <summary>Parses countries and factions in a single read of the rules text.</summary>
    private static Cache Parse(string sourceKey, long ticks, long size, string[] lines)
    {
        var countries = new List<CountryOption>();
        var factions = new List<FactionOption>();

        // First pass: the [Countries] table maps the house index to the house.
        var houses = new Dictionary<int, string>();
        var section = "";
        foreach (var raw in lines)
        {
            var line = raw.Trim();
            if (line.Length == 0 || line.StartsWith(';')) continue;
            if (line.StartsWith('[')) { section = SectionName(line); continue; }
            if (!section.Equals("Countries", StringComparison.OrdinalIgnoreCase)) continue;
            var eq = line.IndexOf('=');
            if (eq <= 0) continue;
            if (!int.TryParse(line[..eq].Trim(), NumberStyles.Integer, CultureInfo.InvariantCulture, out var index)) continue;
            var house = line[(eq + 1)..].Split(';')[0].Trim();
            if (house.Length == 0 || NotCountries.Contains(house)) continue;
            houses[index] = house;
        }

        // Second pass: house sections (name/flags) and the [Factions] section.
        var wanted = new HashSet<string>(houses.Values, StringComparer.OrdinalIgnoreCase);
        var info = new Dictionary<string, HouseInfo>(StringComparer.OrdinalIgnoreCase);
        var factionRows = new List<(string Name, string Value)>();
        section = "";
        foreach (var raw in lines)
        {
            var line = raw.Trim();
            if (line.Length == 0 || line.StartsWith(';')) continue;
            if (line.StartsWith('[')) { section = SectionName(line); continue; }

            var eq = line.IndexOf('=');
            if (eq <= 0) continue;

            if (section.Equals("Factions", StringComparison.OrdinalIgnoreCase))
            {
                var name = line[..eq].Trim();
                if (name.Length > 0) factionRows.Add((name, line[(eq + 1)..]));
                continue;
            }

            if (!wanted.Contains(section)) continue;
            var key = line[..eq].Trim();
            var value = line[(eq + 1)..].Split(';')[0].Trim();
            var current = info.TryGetValue(section, out var c) ? c : new HouseInfo();
            if (key.Equals("Name", StringComparison.OrdinalIgnoreCase)) current.Name = value;
            else if (key.Equals("Side", StringComparison.OrdinalIgnoreCase)) current.Side = value;
            else if (key.Equals("Multiplay", StringComparison.OrdinalIgnoreCase))
                current.Multiplay = value.Equals("yes", StringComparison.OrdinalIgnoreCase);
            info[section] = current;
        }

        foreach (var (index, house) in houses)
        {
            var entry = info.TryGetValue(house, out var c) ? c : new HouseInfo();
            countries.Add(new CountryOption
            {
                Index = index,
                House = house,
                Name = entry.Name.Length > 0 ? entry.Name : house,
                Side = entry.Side,
                Multiplay = entry.Multiplay
            });
        }
        countries.Sort((a, b) => a.Index.CompareTo(b.Index));

        var byHouse = new Dictionary<string, int>(StringComparer.OrdinalIgnoreCase);
        foreach (var c in countries) byHouse[c.House] = c.Index;

        foreach (var (name, value) in factionRows)
        {
            var list = new List<int>();
            foreach (var house in value.Split(',', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries))
                if (byHouse.TryGetValue(house, out var index)) list.Add(index);
            if (list.Count == 0) continue;
            factions.Add(new FactionOption { Name = name, Countries = list });
        }

        // [Colors]: "Key=B,G,R ; 5   MP   Red". Only the entries the rules mark with
        // the MP token are offerable in a multiplayer game, and their file order is
        // the order the engine uses, which is why the index is written to spawn.ini.
        var colors = new List<(string Name, string Rgb)>();
        section = "";
        foreach (var raw in lines)
        {
            var line = raw.Trim();
            if (line.Length == 0 || line.StartsWith(';')) continue;
            if (line.StartsWith('[')) { section = SectionName(line); continue; }
            if (!section.Equals("Colors", StringComparison.OrdinalIgnoreCase)) continue;

            var eq = line.IndexOf('=');
            if (eq <= 0) continue;
            var value = line[(eq + 1)..];
            var semi = value.IndexOf(';');
            var comment = semi >= 0 ? value[(semi + 1)..] : "";
            if (!MpMarker.IsMatch(comment)) continue;

            var triple = (semi >= 0 ? value[..semi] : value).Split(',', StringSplitOptions.TrimEntries);
            if (triple.Length < 3) continue;

            var label = ColorLabel(comment, line[..eq].Trim());
            colors.Add((label, Swatch(label, triple)));
        }

        return new Cache(sourceKey, ticks, size, countries, factions) { Colors = colors };
    }

    private static readonly System.Text.RegularExpressions.Regex MpMarker =
        new(@"\bMP\b", System.Text.RegularExpressions.RegexOptions.Compiled);

    /// <summary>
    /// Human name of a colour from its comment: "5   MP    Bright Yellow;Yellow"
    /// keeps the last segment and drops the index and the MP marker.
    /// </summary>
    private static string ColorLabel(string comment, string fallback)
    {
        var text = comment;
        var semi = text.LastIndexOf(';');
        if (semi >= 0) text = text[(semi + 1)..];
        text = MpMarker.Replace(text, " ").Trim();

        // "Periwinkle (i.e. aquaish)" -> "Periwinkle"
        var paren = text.IndexOf('(');
        if (paren > 0) text = text[..paren];

        var words = text.Split(new[] { ' ', '\t' }, StringSplitOptions.RemoveEmptyEntries)
            .Where(w => !int.TryParse(w, out _))
            .ToArray();
        if (words.Length == 0) return fallback;

        var label = string.Join(' ', words).Trim();
        return char.ToUpperInvariant(label[0]) + label[1..];
    }

    /// <summary>
    /// Swatch colour for the UI. The rules store the engine's own triple, which is
    /// not straight RGB, so the standard multiplayer colours are mapped by name and
    /// anything else is approximated by swapping to RGB.
    /// </summary>
    private static string Swatch(string name, string[] triple)
    {
        switch (name.ToLowerInvariant())
        {
            case "yellow": case "gold": return "222,227,8";
            case "red": return "255,48,32";
            case "orange": return "255,160,24";
            case "pink": case "magenta": return "226,102,255";
            case "purple": return "148,80,200";
            case "blue": return "48,96,255";
            case "periw": case "periwinkle": return "128,160,255";
            case "green": case "light green": case "lightgreen": return "32,200,96";
            case "white": return "240,240,240";
            case "grey": case "gray": return "150,150,150";
        }
        if (int.TryParse(triple[0], out var b) && int.TryParse(triple[1], out var g) && int.TryParse(triple[2], out var r))
            return $"{r},{g},{b}";
        return "180,180,180";
    }

    /// <summary>Section name of a header line: "[Alliance] ; comment" -> "Alliance".</summary>
    private static string SectionName(string line)
    {
        var end = line.IndexOf(']');
        return end > 0 ? line[1..end].Trim() : "";
    }
}
