using System;
using System.Collections.Generic;
using System.IO;
using System.Text;

namespace LuaApiLauncher;

/// <summary>
/// Reader for Westwood MIX archives with a plain (unencrypted) index.
///
/// Layout: <c>uint16 reserved; uint16 count; uint32 bodySize; entry[count]; data</c>
/// where an entry is <c>uint32 id; uint32 offset; uint32 size</c> and offsets are
/// relative to the start of the data area. The size equation
/// <c>10 + count*12 + bodySize == fileLength</c> is what identifies the format,
/// so an encrypted archive (most of the stock ones) is rejected instead of being
/// misread.
///
/// Used to reach <c>rulesmd.ini</c>, which a retail install keeps inside a MIX;
/// only the entry bytes are needed, not the file ids.
/// </summary>
public sealed class MixArchive
{
    public readonly record struct Entry(uint Id, int Offset, int Size);

    public string Path { get; }
    public IReadOnlyList<Entry> Entries { get; }
    private readonly int _dataStart;
    private readonly byte[] _bytes;

    private MixArchive(string path, byte[] bytes, int dataStart, List<Entry> entries)
    {
        Path = path;
        _bytes = bytes;
        _dataStart = dataStart;
        Entries = entries;
    }

    public static MixArchive? TryOpen(string path)
    {
        try
        {
            if (!File.Exists(path)) return null;
            var bytes = File.ReadAllBytes(path);
            if (bytes.Length < 22) return null;

            int count = BitConverter.ToUInt16(bytes, 4);
            uint bodySize = BitConverter.ToUInt32(bytes, 6);
            if (count <= 0) return null;
            if (10L + (long)count * 12 + bodySize != bytes.Length) return null;   // encrypted or not a MIX

            var entries = new List<Entry>(count);
            var dataStart = 10 + count * 12;
            for (var i = 0; i < count; i++)
            {
                var o = 10 + i * 12;
                var id = BitConverter.ToUInt32(bytes, o);
                var offset = (int)BitConverter.ToUInt32(bytes, o + 4);
                var size = (int)BitConverter.ToUInt32(bytes, o + 8);
                if (offset < 0 || size < 0 || (long)dataStart + offset + size > bytes.Length) continue;
                entries.Add(new Entry(id, offset, size));
            }
            return new MixArchive(path, bytes, dataStart, entries);
        }
        catch { return null; }
    }

    public byte[] Read(Entry entry)
    {
        var result = new byte[entry.Size];
        Array.Copy(_bytes, _dataStart + entry.Offset, result, 0, entry.Size);
        return result;
    }

    /// <summary>
    /// Finds the entry whose payload is the rules file: text that contains the
    /// <c>[Countries]</c> table. Looking at the content instead of the file name
    /// avoids having to reproduce Westwood's file-id hash.
    /// </summary>
    public byte[]? FindEntryContaining(string marker, int maxSize = 8 * 1024 * 1024)
    {
        var needle = Encoding.ASCII.GetBytes(marker);
        foreach (var entry in Entries)
        {
            if (entry.Size < 256 || entry.Size > maxSize) continue;
            var payload = Read(entry);
            if (Contains(payload, needle)) return payload;
        }
        return null;
    }

    private static bool Contains(byte[] haystack, byte[] needle)
    {
        var last = haystack.Length - needle.Length;
        for (var i = 0; i <= last; i++)
        {
            if (haystack[i] != needle[0]) continue;
            var j = 1;
            while (j < needle.Length && haystack[i + j] == needle[j]) j++;
            if (j == needle.Length) return true;
        }
        return false;
    }
}
