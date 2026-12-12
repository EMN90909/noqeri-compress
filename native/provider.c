/* SPDX-License-Identifier: Apache-2.0 */
#include <stdint.h>
#include <stddef.h>
#include <limits.h>
#include <string.h>
#include <zlib.h>
#include <zstd.h>

/* 0 = raw RFC1951, 1 = gzip RFC1952, 2 = zlib RFC1950, 3 = Zstandard.
 * >=0: bytes produced; -1 invalid; -2 output too small; -3 codec error.
 * Input and output must be disjoint. Output may change on failure.
 */
intptr_t nq_codec_encode(int32_t format, void *input, size_t n, void *output, size_t cap, int32_t level) {
    if ((!input && n) || !output || cap > INTPTR_MAX || n > INTPTR_MAX) return -1;
    if (format == 3) {
        size_t result = ZSTD_compress(output,cap,input,n,level);
        if (ZSTD_isError(result)) return -3;
        return (intptr_t)result;
    }
    if (format < 0 || format > 2 || level < -1 || level > 9 || n > UINT_MAX || cap > UINT_MAX) return -1;
    z_stream s; memset(&s,0,sizeof(s));
    int bits = format==0 ? -15 : (format==1 ? 31 : 15);
    if (deflateInit2(&s,level,Z_DEFLATED,bits,8,Z_DEFAULT_STRATEGY)!=Z_OK) return -3;
    s.next_in=(Bytef*)input; s.avail_in=(uInt)n; s.next_out=(Bytef*)output; s.avail_out=(uInt)cap;
    int rc=deflate(&s,Z_FINISH);
    intptr_t result=rc==Z_STREAM_END ? (intptr_t)s.total_out : (s.avail_out==0 ? -2 : -3);
    deflateEnd(&s);
    return result;
}
intptr_t nq_codec_decode(int32_t format, void *input, size_t n, void *output, size_t cap) {
    if (!input || !n || !output || cap > INTPTR_MAX || n > INTPTR_MAX) return -1;
    if (format == 3) {
        size_t frame=ZSTD_findFrameCompressedSize(input,n);
        if (ZSTD_isError(frame) || frame!=n) return -3;
        size_t result=ZSTD_decompress(output,cap,input,n);
        if (ZSTD_isError(result)) return -3;
        return (intptr_t)result;
    }
    if (format < 0 || format > 2 || n>UINT_MAX || cap>UINT_MAX) return -1;
    z_stream s; memset(&s,0,sizeof(s));
    int bits=format==0 ? -15 : (format==1 ? 31 : 15);
    if (inflateInit2(&s,bits)!=Z_OK) return -3;
    unsigned char dummy;
    s.next_in=(Bytef*)input; s.avail_in=(uInt)n;
    s.next_out=cap?(Bytef*)output:&dummy; s.avail_out=cap?(uInt)cap:1;
    int rc=inflate(&s,Z_FINISH);
    intptr_t result=(rc==Z_STREAM_END && s.avail_in==0 && s.total_out<=cap) ? (intptr_t)s.total_out : (s.avail_out==0 || s.total_out>cap ? -2 : -3);
    inflateEnd(&s);
    return result;
}
