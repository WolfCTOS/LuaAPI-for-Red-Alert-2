using System;
using System.Collections.Generic;
using System.IO;
using System.Text;

namespace LuaApiLauncher;

/// <summary>
/// Reads packed CnCNet maps (.mmx/.yro). A packed file embeds the plain
/// scenario INI after its compressed header sections; the spawner cannot
/// read that from disk, so the launcher extracts the INI bytes itself for
/// the catalog, the preview and the spawnmap copy. Ported from the shipped
/// build (which was developed against a decompiled copy of this launcher);
/// the extraction logic is unchanged.
/// </summary>
public static class PackedMapReader
{
    private sealed class CacheEntry
    {
        public long Ticks;
        public long Size;
        public byte[]? Bytes;
    }

    private const uint ChecksumFlag = 65536; // 0x10000: trailing 20-byte checksum block

    private static readonly object _gate = new();
    private static readonly Dictionary<string, CacheEntry> _cache = new(StringComparer.OrdinalIgnoreCase);

    public static bool IsPacked(string? path)
    {
        if (string.IsNullOrWhiteSpace(path)) return false;
        var ext = Path.GetExtension(path);
        return ext.Equals(".mmx", StringComparison.OrdinalIgnoreCase)
               || ext.Equals(".yro", StringComparison.OrdinalIgnoreCase);
    }

    public static bool CanReadMap(string path) => TryReadMap(path, out _);

    public static bool TryReadMap(string path, out byte[] mapBytes)
    {
        mapBytes = Array.Empty<byte>();
        try
        {
            var fileInfo = new FileInfo(path);
            if (!fileInfo.Exists) return false;

            lock (_gate)
            {
                if (_cache.TryGetValue(fileInfo.FullName, out var cached)
                    && cached.Ticks == fileInfo.LastWriteTimeUtc.Ticks
                    && cached.Size == fileInfo.Length)
                {
                    if (cached.Bytes == null) return false;
                    mapBytes = cached.Bytes;
                    return true;
                }
            }

            var extracted = TryExtract(File.ReadAllBytes(path), out var bytes);
            lock (_gate)
            {
                _cache[fileInfo.FullName] = new CacheEntry
                {
                    Ticks = fileInfo.LastWriteTimeUtc.Ticks,
                    Size = fileInfo.Length,
                    Bytes = extracted ? bytes : null,
                };
            }
            if (!extracted) return false;
            mapBytes = bytes;
            return true;
        }
        catch
        {
            return false;
        }
    }

    private static bool TryExtract(byte[] data, out byte[] mapBytes)
    {
        mapBytes = Array.Empty<byte>();
        if (data.Length < 16) return false;

        var flags = BitConverter.ToUInt32(data, 0);
        var end = data.Length;
        if ((flags & ChecksumFlag) != 0 && end >= 20) end -= 20;

        foreach (var start in FindSections(data, end))
        {
            var stop = start;
            while (stop < end)
            {
                var b = data[stop];
                if (b == 0 || b == 127 || (b < 32 && b != 9 && b != 10 && b != 13)) break;
                stop++;
            }
            while (stop > start && (data[stop - 1] == 9 || data[stop - 1] == 10 || data[stop - 1] == 13 || data[stop - 1] == 32))
                stop--;

            if (stop - start < 64) continue;
            var text = Encoding.Latin1.GetString(data, start, stop - start);
            if (text.IndexOf("[Map]", StringComparison.OrdinalIgnoreCase) >= 0
                && text.IndexOf("[Waypoints]", StringComparison.OrdinalIgnoreCase) >= 0
                && text.IndexOf("Theater=", StringComparison.OrdinalIgnoreCase) >= 0)
            {
                mapBytes = new byte[stop - start];
                Array.Copy(data, start, mapBytes, 0, mapBytes.Length);
                return true;
            }
        }
        return false;
    }

    private static IEnumerable<int> FindSections(byte[] data, int end)
    {
        for (var i = 4; i < end - 2; i++)
        {
            if (data[i] != 91) continue; // '['
            var j = i + 1;
            while (j < end && IsSectionNameByte(data[j])) j++;
            if (j == i + 1 || j >= end || data[j] != 93) continue; // ']'

            var next = j + 1;
            while (next < end && (data[next] == 9 || data[next] == 32)) next++;
            // A real INI header ends the line right after ']' (the decompiled
            // original inverted this condition, so normal headers were skipped
            // and packed extraction never matched plain-text scenarios).
            if (next < end && data[next] != 10 && data[next] != 13) continue;

            yield return i;
        }
    }

    private static bool IsSectionNameByte(byte b) =>
        b == 32                              // space
        || b == 45 || b == 46                // '-', '.'
        || (b >= 48 && b <= 57)              // 0-9
        || (b >= 65 && b <= 90)              // A-Z
        || b == 95                           // '_'
        || (b >= 97 && b <= 122);            // a-z
}
