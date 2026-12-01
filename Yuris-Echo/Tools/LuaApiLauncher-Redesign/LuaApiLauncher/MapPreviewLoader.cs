using System;
using System.Collections.Generic;
using System.IO;
using System.Text;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace LuaApiLauncher;

/// <summary>
/// Map preview for the battle setup screen.
///
/// Order of preference:
///  1. an image shipped next to the map (some custom map packs carry one);
///  2. the preview stored inside the scenario itself, which is what the engine uses:
///     <c>[Preview] Size=0,0,W-1,H-1</c> holds the dimensions and
///     <c>[PreviewPack]</c> holds the pixels - base64 lines, each one an LZO1X
///     chunk, expanding to a raw 24-bit RGB image of W x H.
///
/// Verified against real maps: Barrel 138x72, Deadman 138x64, Break 178x97,
/// amazon 138x89 - every one is exactly W*H*3 bytes after decompression.
/// </summary>
public static class MapPreviewLoader
{
    private sealed class Entry
    {
        public long Ticks;
        public long Size;
        public BitmapSource? Image;
    }

    private static readonly object Gate = new();
    private static readonly Dictionary<string, Entry> Cache = new(StringComparer.OrdinalIgnoreCase);

    public static BitmapSource? Load(string? mapPath)
    {
        if (string.IsNullOrWhiteSpace(mapPath) || !File.Exists(mapPath)) return null;
        var info = new FileInfo(mapPath);
        var key = info.FullName;

        lock (Gate)
        {
            if (Cache.TryGetValue(key, out var hit) && hit.Ticks == info.LastWriteTimeUtc.Ticks && hit.Size == info.Length)
                return hit.Image;
        }

        var image = LoadSideImage(mapPath) ?? LoadFromScenario(mapPath);

        lock (Gate)
            Cache[key] = new Entry { Ticks = info.LastWriteTimeUtc.Ticks, Size = info.Length, Image = image };
        return image;
    }

    /// <summary>Preview stored in the scenario: [Preview] Size + [PreviewPack] pixels.</summary>
    public static BitmapSource? LoadFromScenario(string mapPath)
    {
        var scenario = ReadScenario(mapPath);
        return scenario == null ? null : DecodeScenarioPreview(scenario);
    }

    public static BitmapSource? DecodeScenarioPreview(byte[] scenario)
    {
        var text = Encoding.Latin1.GetString(scenario);
        var pixels = DecodePreviewPack(scenario);
        if (pixels == null) return null;
        if (!TryReadPreviewSize(text, pixels.Length, out var width, out var height)) return null;

        var bmp = BitmapSource.Create(width, height, 96, 96, PixelFormats.Rgb24, null, pixels, width * 3);
        bmp.Freeze();
        return bmp;
    }

    /// <summary>
    /// Reads <c>[Preview] Size=0,0,right,bottom</c> and resolves it against the actual
    /// pixel count. The engine writes the right/bottom edge, but some tools write the
    /// width/height there, so the pair that reproduces W*H*3 exactly wins.
    /// </summary>
    public static bool TryReadPreviewSize(string scenarioText, int pixelBytes, out int width, out int height)
    {
        width = height = 0;
        var start = scenarioText.IndexOf("[Preview]", StringComparison.OrdinalIgnoreCase);
        if (start < 0) return false;
        start += "[Preview]".Length;
        var end = scenarioText.IndexOf("\n[", start, StringComparison.Ordinal);
        if (end < 0) end = scenarioText.Length;

        foreach (var raw in scenarioText[start..end].Split('\n'))
        {
            var line = raw.Trim();
            if (!line.StartsWith("Size=", StringComparison.OrdinalIgnoreCase)) continue;
            var parts = line[5..].Split(',');
            if (parts.Length < 4) continue;
            if (!int.TryParse(parts[0], out var x1) || !int.TryParse(parts[1], out var y1)
                || !int.TryParse(parts[2], out var x2) || !int.TryParse(parts[3], out var y2)) continue;

            foreach (var (w, h) in new[] { (x2 - x1, y2 - y1), (x2 - x1 + 1, y2 - y1 + 1) })
            {
                if (w <= 0 || h <= 0) continue;
                if (pixelBytes > 0 && w * h * 3L != pixelBytes) continue;
                width = w;
                height = h;
                return true;
            }
            return false;
        }
        return false;
    }

    public static byte[]? ReadScenario(string mapPath)
    {
        try
        {
            return PackedMapReader.IsPacked(mapPath)
                ? (PackedMapReader.TryReadMap(mapPath, out var packed) ? packed : null)
                : File.ReadAllBytes(mapPath);
        }
        catch { return null; }
    }

    /// <summary>Unpacks every LZO chunk of [PreviewPack] into one buffer.</summary>
    public static byte[]? DecodePreviewPack(byte[] scenario) => DecodePackedSection(scenario, "[PreviewPack]");

    /// <summary>
    /// Unpacks any chunked-LZO section of a scenario ([PreviewPack], [IsoMapPack5]):
    /// <c>repeat { uint16 compressed; uint16 uncompressed; byte[compressed] }</c>.
    /// </summary>
    public static byte[]? DecodePackedSection(byte[] scenario, string sectionName)
    {
        // The scenario is ASCII text; Latin1 keeps the bytes lossless for the base64 payload.
        var text = Encoding.Latin1.GetString(scenario);
        var start = text.IndexOf(sectionName, StringComparison.OrdinalIgnoreCase);
        if (start < 0) return null;
        start += sectionName.Length;
        var end = text.IndexOf("\n[", start, StringComparison.Ordinal);
        if (end < 0) end = text.Length;
        var block = text.Substring(start, end - start);

        var lines = new SortedDictionary<int, string>();
        foreach (var raw in block.Split('\n'))
        {
            var line = raw.Trim();
            var eq = line.IndexOf('=');
            if (eq <= 0) continue;
            if (!int.TryParse(line.AsSpan(0, eq), out var index)) continue;
            lines[index] = line[(eq + 1)..].Trim();
        }
        if (lines.Count == 0) return null;

        var joined = new StringBuilder();
        foreach (var pair in lines) joined.Append(pair.Value);

        byte[] packed;
        try { packed = Convert.FromBase64String(joined.ToString()); }
        catch { return null; }
        if (packed.Length < 5) return null;

        var output = new MemoryStream();
        var p = 0;
        while (p + 4 <= packed.Length)
        {
            int compressed = packed[p] | (packed[p + 1] << 8);
            int uncompressed = packed[p + 2] | (packed[p + 3] << 8);
            p += 4;
            if (compressed <= 0 || uncompressed <= 0) break;
            if (p + compressed > packed.Length) break;

            var chunk = new byte[uncompressed];
            if (!Lzo.TryDecompress(packed, p, compressed, chunk, 0, uncompressed, out var produced)) return null;
            if (produced != uncompressed) return null;
            output.Write(chunk, 0, produced);
            p += compressed;
        }

        return output.Length == 0 ? null : output.ToArray();
    }

    private static BitmapSource? LoadSideImage(string mapPath)
    {
        foreach (var ext in new[] { ".png", ".PNG", ".jpg", ".JPG", ".jpeg", ".bmp" })
        {
            var candidate = Path.ChangeExtension(mapPath, ext);
            if (!File.Exists(candidate)) continue;
            try
            {
                var bmp = new BitmapImage();
                bmp.BeginInit();
                bmp.UriSource = new Uri(candidate, UriKind.Absolute);
                bmp.CacheOption = BitmapCacheOption.OnLoad;
                bmp.EndInit();
                bmp.Freeze();
                return bmp;
            }
            catch { }
        }
        return null;
    }
}
