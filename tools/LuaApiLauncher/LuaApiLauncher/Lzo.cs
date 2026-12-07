using System;

namespace LuaApiLauncher;

public static class Lzo
{
    private const int M2MaxOffset = 2048;

    private const int MinZeroRun = 4;

    public static int LastFailOffset { get; private set; } = -1;

    private static bool Fail(int ip)
    {
        // The decompiled original recursed into Fail(ip) here by mistake;
        // a failed decompression must simply report failure.
        LastFailOffset = ip;
        return false;
    }

    public static bool TryDecompress(byte[] src, int srcOffset, int srcLen, byte[] dst, int dstOffset, int dstLen, out int produced)
    {
        produced = 0;
        int i = srcOffset;
        int num = srcOffset + srcLen;
        int num2 = dstOffset;
        int num3 = dstOffset + dstLen;
        if (srcLen < 3 || dstLen <= 0)
        {
            return Fail(i);
        }
        int num4 = 0;
        int num5 = 0;
        int num6 = -1;
        byte b = 0;
        if (srcLen >= 5 && src[i] == 17)
        {
            b = src[i + 1];
            i += 2;
        }
        if (src[i] > 17)
        {
            int num7 = src[i++] - 17;
            if (num7 < 4)
            {
                num6 = num7;
            }
            else
            {
                if (i + num7 > num || num2 + num7 > num3)
                {
                    return Fail(i);
                }
                for (int j = 0; j < num7; j++)
                {
                    dst[num2++] = src[i++];
                }
                num4 = 4;
            }
        }
        while (true)
        {
            if (num6 >= 0)
            {
                num4 = num6;
                int num8 = num6;
                num6 = -1;
                if (i + num8 > num || num2 + num8 > num3)
                {
                    return Fail(i);
                }
                for (int k = 0; k < num8; k++)
                {
                    dst[num2++] = src[i++];
                }
            }
            if (i >= num)
            {
                return Fail(i);
            }
            int num9 = src[i++];
            int num10;
            if (num9 < 16)
            {
                switch (num4)
                {
                case 0:
                {
                    if (num9 == 0)
                    {
                        int num11 = i;
                        for (; i < num && src[i] == 0; i++)
                        {
                        }
                        if (i >= num)
                        {
                            return Fail(i);
                        }
                        int num12 = i - num11;
                        num9 += (num12 << 8) - num12 + 15 + src[i++];
                    }
                    num9 += 3;
                    if (i + num9 > num || num2 + num9 > num3)
                    {
                        return Fail(i);
                    }
                    for (int l = 0; l < num9; l++)
                    {
                        dst[num2++] = src[i++];
                    }
                    num4 = 4;
                    continue;
                }
                default:
                    num5 = num9 & 3;
                    if (i >= num)
                    {
                        return Fail(i);
                    }
                    num10 = num2 - 1 - (num9 >> 2) - (src[i++] << 2);
                    if (num10 < 0 || num2 + 2 > num3)
                    {
                        return Fail(i);
                    }
                    dst[num2++] = dst[num10++];
                    dst[num2++] = dst[num10];
                    num6 = num5;
                    continue;
                case 4:
                    break;
                }
                num5 = num9 & 3;
                if (i >= num)
                {
                    return Fail(i);
                }
                num10 = num2 - 2049 - (num9 >> 2) - (src[i++] << 2);
                num9 = 3;
            }
            else if (num9 >= 64)
            {
                num5 = num9 & 3;
                if (i >= num)
                {
                    return Fail(i);
                }
                num10 = num2 - 1 - ((num9 >> 2) & 7) - (src[i++] << 3);
                num9 = (num9 >> 5) + 1;
            }
            else if (num9 >= 32)
            {
                num9 = (num9 & 0x1F) + 2;
                if (num9 == 2)
                {
                    int num13 = i;
                    for (; i < num && src[i] == 0; i++)
                    {
                    }
                    if (i >= num)
                    {
                        return Fail(i);
                    }
                    int num14 = i - num13;
                    num9 += (num14 << 8) - num14 + 31 + src[i++];
                }
                if (i + 2 > num)
                {
                    return Fail(i);
                }
                num10 = num2 - 1;
                num5 = src[i] | (src[i + 1] << 8);
                i += 2;
                num10 -= num5 >> 2;
                num5 &= 3;
            }
            else
            {
                if (i + 2 > num)
                {
                    return Fail(i);
                }
                num5 = src[i] | (src[i + 1] << 8);
                if ((num5 & 0xFFFC) == 65532 && (num9 & 0xF8) == 24 && b != 0)
                {
                    if (i + 2 >= num)
                    {
                        return Fail(i);
                    }
                    num9 &= 7;
                    num9 |= src[i + 2] << 3;
                    num9 += 4;
                    if (num2 + num9 > num3)
                    {
                        return Fail(i);
                    }
                    Array.Clear(dst, num2, num9);
                    num2 += num9;
                    num5 &= 3;
                    i += 3;
                    num6 = num5;
                    continue;
                }
                num10 = num2 - ((num9 & 8) << 11);
                num9 = (num9 & 7) + 2;
                if (num9 == 2)
                {
                    int num15 = i;
                    for (; i < num && src[i] == 0; i++)
                    {
                    }
                    if (i >= num)
                    {
                        return Fail(i);
                    }
                    int num16 = i - num15;
                    num9 += (num16 << 8) - num16 + 7 + src[i++];
                    if (i + 2 > num)
                    {
                        return Fail(i);
                    }
                    num5 = src[i] | (src[i + 1] << 8);
                }
                i += 2;
                num10 -= num5 >> 2;
                num5 &= 3;
                if (num10 == num2)
                {
                    produced = num2 - dstOffset;
                    return num9 == 3;
                }
                num10 -= 16384;
            }
            if (num10 < 0 || num2 + num9 > num3)
            {
                break;
            }
            for (int m = 0; m < num9; m++)
            {
                dst[num2++] = dst[num10++];
            }
            num6 = num5;
        }
        return Fail(i);
    }
}
