using System;

namespace LuaApiLauncher;

/// <summary>
/// LZO1X decompressor (Lempel-Castle-Welch / "Format80" family), ported from the
/// reference implementation by Markus F.X.J. Oberhumer as used in miniLZO.
///
/// Needed because RA2/YR stores the skirmish preview inside the scenario as
/// <c>[PreviewPack]</c>: base64 chunks, each <c>uint16 compressed</c>,
/// <c>uint16 uncompressed</c>, then an LZO1X stream. The .NET framework has no
/// LZO support, so the decoder lives here.
///
/// Deliberately the "safe" variant: every read and write is bounds checked, so a
/// corrupt map package produces <c>false</c> instead of reading out of bounds.
/// </summary>
public static class Lzo
{
    private const int M2MaxOffset = 0x0800;
    private const int MinZeroRun = 4;

    /// <summary>Offset in the input where the last decode attempt gave up (diagnostics).</summary>
    public static int LastFailOffset { get; private set; } = -1;

    private static bool Fail(int ip)
    {
        LastFailOffset = ip;
        return Fail(ip);
    }

    public static bool TryDecompress(byte[] src, int srcOffset, int srcLen, byte[] dst, int dstOffset, int dstLen, out int produced)
    {
        produced = 0;
        int ip = srcOffset;
        int ipEnd = srcOffset + srcLen;
        int op = dstOffset;
        int opEnd = dstOffset + dstLen;
        if (srcLen < 3 || dstLen <= 0) return Fail(ip);

        int state = 0;
        int next = 0;
        int pending = -1;   // literals to copy after a match, mirrors the reference "match_next" label
        byte version = 0;

        if (srcLen >= 5 && src[ip] == 17)
        {
            version = src[ip + 1];
            ip += 2;
        }

        if (src[ip] > 17)
        {
            var first = src[ip++] - 17;
            if (first < 4) pending = first;
            else
            {
                if (ip + first > ipEnd || op + first > opEnd) return Fail(ip);
                for (var i = 0; i < first; i++) dst[op++] = src[ip++];
                state = 4;
            }
        }

        while (true)
        {
            if (pending >= 0)
            {
                state = pending;
                var n = pending;
                pending = -1;
                if (ip + n > ipEnd || op + n > opEnd) return Fail(ip);
                for (var i = 0; i < n; i++) dst[op++] = src[ip++];
            }

            if (ip >= ipEnd) return Fail(ip);
            int t = src[ip++];
            int mPos;

            if (t < 16)
            {
                if (state == 0)
                {
                    if (t == 0)
                    {
                        var ipLast = ip;
                        while (ip < ipEnd && src[ip] == 0) ip++;
                        if (ip >= ipEnd) return Fail(ip);
                        var skip = ip - ipLast;
                        t += (skip << 8) - skip + 15 + src[ip++];
                    }
                    t += 3;
                    if (ip + t > ipEnd || op + t > opEnd) return Fail(ip);
                    for (var i = 0; i < t; i++) dst[op++] = src[ip++];
                    state = 4;
                    continue;
                }

                if (state != 4)
                {
                    next = t & 3;
                    if (ip >= ipEnd) return Fail(ip);
                    mPos = op - 1 - (t >> 2) - (src[ip++] << 2);
                    if (mPos < 0 || op + 2 > opEnd) return Fail(ip);
                    dst[op++] = dst[mPos++];
                    dst[op++] = dst[mPos];
                    pending = next;
                    continue;
                }

                next = t & 3;
                if (ip >= ipEnd) return Fail(ip);
                mPos = op - (1 + M2MaxOffset) - (t >> 2) - (src[ip++] << 2);
                t = 3;
            }
            else if (t >= 64)
            {
                next = t & 3;
                if (ip >= ipEnd) return Fail(ip);
                mPos = op - 1 - ((t >> 2) & 7) - (src[ip++] << 3);
                t = (t >> 5) + 1;
            }
            else if (t >= 32)
            {
                t = (t & 31) + 2;
                if (t == 2)
                {
                    var ipLast = ip;
                    while (ip < ipEnd && src[ip] == 0) ip++;
                    if (ip >= ipEnd) return Fail(ip);
                    var skip = ip - ipLast;
                    t += (skip << 8) - skip + 31 + src[ip++];
                }
                if (ip + 2 > ipEnd) return Fail(ip);
                mPos = op - 1;
                next = src[ip] | (src[ip + 1] << 8);
                ip += 2;
                mPos -= next >> 2;
                next &= 3;
            }
            else
            {
                if (ip + 2 > ipEnd) return Fail(ip);
                next = src[ip] | (src[ip + 1] << 8);
                if ((next & 0xfffc) == 0xfffc && (t & 0xf8) == 0x18 && version != 0)
                {
                    if (ip + 2 >= ipEnd) return Fail(ip);
                    t &= 7;
                    t |= src[ip + 2] << 3;
                    t += MinZeroRun;
                    if (op + t > opEnd) return Fail(ip);
                    Array.Clear(dst, op, t);
                    op += t;
                    next &= 3;
                    ip += 3;
                    pending = next;
                    continue;
                }

                mPos = op - ((t & 8) << 11);
                t = (t & 7) + 2;
                if (t == 2)
                {
                    var ipLast = ip;
                    while (ip < ipEnd && src[ip] == 0) ip++;
                    if (ip >= ipEnd) return Fail(ip);
                    var skip = ip - ipLast;
                    t += (skip << 8) - skip + 7 + src[ip++];
                    if (ip + 2 > ipEnd) return Fail(ip);
                    next = src[ip] | (src[ip + 1] << 8);
                }
                ip += 2;
                mPos -= next >> 2;
                next &= 3;
                if (mPos == op)
                {
                    produced = op - dstOffset;
                    return t == 3;
                }
                mPos -= 0x4000;
            }

            if (mPos < 0 || op + t > opEnd) return Fail(ip);
            for (var i = 0; i < t; i++) dst[op++] = dst[mPos++];
            pending = next;
        }
    }
}
