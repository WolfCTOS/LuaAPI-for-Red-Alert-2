using System;
using System.Collections.Generic;
using System.IO;
using System.Text;
using System.Windows;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace LuaApiLauncher;

public static class MapPreviewLoader
{
    private sealed class Entry
    {
        public long Ticks;

        public long Size;

        public BitmapSource? Image;
    }

    private static readonly object Gate = new object();

    private static readonly Dictionary<string, Entry> Cache = new Dictionary<string, Entry>(StringComparer.OrdinalIgnoreCase);

    public static BitmapSource? Load(string? mapPath)
    {
        if (string.IsNullOrWhiteSpace(mapPath) || !File.Exists(mapPath))
        {
            return null;
        }
        FileInfo fileInfo = new FileInfo(mapPath);
        string fullName = fileInfo.FullName;
        lock (Gate)
        {
            if (Cache.TryGetValue(fullName, out var value) && value.Ticks == fileInfo.LastWriteTimeUtc.Ticks && value.Size == fileInfo.Length)
            {
                return value.Image;
            }
        }
        BitmapSource? bitmapSource = LoadSideImage(mapPath) ?? LoadFromScenario(mapPath);
        lock (Gate)
        {
            Cache[fullName] = new Entry
            {
                Ticks = fileInfo.LastWriteTimeUtc.Ticks,
                Size = fileInfo.Length,
                Image = bitmapSource
            };
            return bitmapSource;
        }
    }

    public static BitmapSource? LoadFromScenario(string mapPath)
    {
        byte[]? array = ReadScenario(mapPath);
        if (array != null)
        {
            return DecodeScenarioPreview(array);
        }
        return null;
    }

    public static BitmapSource? DecodeScenarioPreview(byte[] scenario)
    {
        string scenarioText = Encoding.Latin1.GetString(scenario);
        byte[]? array = DecodePreviewPack(scenario);
        if (array == null)
        {
            return null;
        }
        if (!TryReadPreviewSize(scenarioText, array.Length, out var width, out var height))
        {
            return null;
        }
        BitmapSource bitmapSource = BitmapSource.Create(width, height, 96.0, 96.0, PixelFormats.Rgb24, null, array, width * 3);
        ((Freezable)bitmapSource).Freeze();
        return bitmapSource;
    }

    public static bool TryReadPreviewSize(string scenarioText, int pixelBytes, out int width, out int height)
    {
        width = (height = 0);
        int num = scenarioText.IndexOf("[Preview]", StringComparison.OrdinalIgnoreCase);
        if (num < 0)
        {
            return false;
        }
        num += "[Preview]".Length;
        int num2 = scenarioText.IndexOf("\n[", num, StringComparison.Ordinal);
        if (num2 < 0)
        {
            num2 = scenarioText.Length;
        }
        int num3 = num;
        string[] array = scenarioText.Substring(num3, num2 - num3).Split('\n');
        for (int i = 0; i < array.Length; i++)
        {
            string text = array[i].Trim();
            if (!text.StartsWith("Size=", StringComparison.OrdinalIgnoreCase))
            {
                continue;
            }
            string[] array2 = text.Substring(5).Split(',');
            if (array2.Length < 4 || !int.TryParse(array2[0], out var result) || !int.TryParse(array2[1], out var result2) || !int.TryParse(array2[2], out var result3) || !int.TryParse(array2[3], out var result4))
            {
                continue;
            }
            (int, int)[] array3 = new (int, int)[2]
            {
                (result3 - result, result4 - result2),
                (result3 - result + 1, result4 - result2 + 1)
            };
            for (num3 = 0; num3 < array3.Length; num3++)
            {
                var (num4, num5) = array3[num3];
                if (num4 > 0 && num5 > 0 && (pixelBytes <= 0 || (long)(num4 * num5) * 3L == pixelBytes))
                {
                    width = num4;
                    height = num5;
                    return true;
                }
            }
            return false;
        }
        return false;
    }

    public static byte[]? ReadScenario(string mapPath)
    {
        try
        {
            byte[]? result;
            if (PackedMapReader.IsPacked(mapPath))
            {
                result = (PackedMapReader.TryReadMap(mapPath, out byte[] mapBytes) ? mapBytes : null);
            }
            else
            {
                result = File.ReadAllBytes(mapPath);
            }
            return result;
        }
        catch
        {
            return null;
        }
    }

    public static byte[]? DecodePreviewPack(byte[] scenario)
    {
        return DecodePackedSection(scenario, "[PreviewPack]");
    }

    public static byte[]? DecodePackedSection(byte[] scenario, string sectionName)
    {
        string text = Encoding.Latin1.GetString(scenario);
        int num = text.IndexOf(sectionName, StringComparison.OrdinalIgnoreCase);
        if (num < 0)
        {
            return null;
        }
        num += sectionName.Length;
        int num2 = text.IndexOf("\n[", num, StringComparison.Ordinal);
        if (num2 < 0)
        {
            num2 = text.Length;
        }
        string text2 = text.Substring(num, num2 - num);
        SortedDictionary<int, string> sortedDictionary = new SortedDictionary<int, string>();
        string[] array = text2.Split('\n');
        for (int i = 0; i < array.Length; i++)
        {
            string text3 = array[i].Trim();
            int num3 = text3.IndexOf('=');
            if (num3 > 0 && int.TryParse(text3.AsSpan(0, num3), out var result))
            {
                sortedDictionary[result] = text3.Substring(num3 + 1).Trim();
            }
        }
        if (sortedDictionary.Count == 0)
        {
            return null;
        }
        StringBuilder stringBuilder = new StringBuilder();
        foreach (KeyValuePair<int, string> item in sortedDictionary)
        {
            stringBuilder.Append(item.Value);
        }
        byte[] array2;
        try
        {
            array2 = Convert.FromBase64String(stringBuilder.ToString());
        }
        catch
        {
            return null;
        }
        if (array2.Length < 5)
        {
            return null;
        }
        MemoryStream memoryStream = new MemoryStream();
        int num4 = 0;
        while (num4 + 4 <= array2.Length)
        {
            int num5 = array2[num4] | (array2[num4 + 1] << 8);
            int num6 = array2[num4 + 2] | (array2[num4 + 3] << 8);
            num4 += 4;
            if (num5 <= 0 || num6 <= 0 || num4 + num5 > array2.Length)
            {
                break;
            }
            byte[] array3 = new byte[num6];
            if (!Lzo.TryDecompress(array2, num4, num5, array3, 0, num6, out var produced))
            {
                return null;
            }
            if (produced != num6)
            {
                return null;
            }
            memoryStream.Write(array3, 0, produced);
            num4 += num5;
        }
        if (memoryStream.Length != 0L)
        {
            return memoryStream.ToArray();
        }
        return null;
    }

    private static BitmapSource? LoadSideImage(string mapPath)
    {
        string[] array = new string[6] { ".png", ".PNG", ".jpg", ".JPG", ".jpeg", ".bmp" };
        foreach (string extension in array)
        {
            string text = Path.ChangeExtension(mapPath, extension);
            if (File.Exists(text))
            {
                try
                {
                    BitmapImage bitmapImage = new BitmapImage();
                    bitmapImage.BeginInit();
                    bitmapImage.UriSource = new Uri(text, UriKind.Absolute);
                    bitmapImage.CacheOption = BitmapCacheOption.OnLoad;
                    bitmapImage.EndInit();
                    ((Freezable)bitmapImage).Freeze();
                    return bitmapImage;
                }
                catch
                {
                }
            }
        }
        return null;
    }
}
