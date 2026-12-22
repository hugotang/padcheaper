#include "PHBCTexture.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

static unsigned gFailures = 0;

static void Check(bool ok, const char *message) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", message);
        ++gFailures;
    }
}

static void PutU16LE(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static void PutU32LE(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint8_t *BuildSingleTex(const char magic[4], uint16_t width, uint16_t height,
                               unsigned fmt, const uint8_t *payload, size_t payloadLen,
                               uint32_t descriptorSizeField, size_t *outLen) {
    const size_t total = 48u + payloadLen;
    uint8_t *buf = (uint8_t *)calloc(1, total);
    if (!buf) return NULL;
    memcpy(buf, magic, 4);
    PutU32LE(buf + 4, 1);
    PutU32LE(buf + 16, 48);
    PutU16LE(buf + 20, (uint16_t)((width & 0x0FFFu) | ((fmt & 0xFu) << 12)));
    PutU16LE(buf + 22, (uint16_t)(height & 0x0FFFu));
    memcpy(buf + 24, "TEST.PNG", 8);
    PutU32LE(buf + 44, descriptorSizeField);
    if (payloadLen) memcpy(buf + 48, payload, payloadLen);
    *outLen = total;
    return buf;
}

static uint8_t *WrapIOSC(const uint8_t *plain, size_t plainLen, uint8_t method,
                         uint8_t xorKey, bool stripGzipFooter, size_t *outLen) {
    if (method == 0) {
        uint8_t *buf = (uint8_t *)malloc(12u + plainLen);
        if (!buf) return NULL;
        memcpy(buf, "IOSC", 4);
        buf[4] = 0;
        buf[5] = xorKey;
        PutU16LE(buf + 6, 0);
        PutU32LE(buf + 8, (uint32_t)plainLen);
        for (size_t i = 0; i < plainLen; ++i) buf[12 + i] = (uint8_t)(plain[i] ^ xorKey);
        *outLen = 12u + plainLen;
        return buf;
    }

    z_stream strm;
    memset(&strm, 0, sizeof(strm));
    if (deflateInit2(&strm, Z_DEFAULT_COMPRESSION, Z_DEFLATED, 16 + 15, 8, Z_DEFAULT_STRATEGY) != Z_OK) {
        return NULL;
    }
    const uLong bound = deflateBound(&strm, (uLong)plainLen) + 64u;
    uint8_t *gz = (uint8_t *)malloc(bound);
    if (!gz) {
        deflateEnd(&strm);
        return NULL;
    }
    strm.next_in = (Bytef *)plain;
    strm.avail_in = (uInt)plainLen;
    strm.next_out = gz;
    strm.avail_out = (uInt)bound;
    const int ret = deflate(&strm, Z_FINISH);
    const size_t gzLen = (size_t)strm.total_out;
    deflateEnd(&strm);
    if (ret != Z_STREAM_END || gzLen < 18) {
        free(gz);
        return NULL;
    }

    // Strip the 10-byte RFC 1952 gzip header (and optionally the 8-byte trailer).
    const size_t bodyLen = gzLen - 10u - (stripGzipFooter ? 8u : 0u);
    uint8_t *buf = (uint8_t *)malloc(12u + bodyLen);
    if (!buf) {
        free(gz);
        return NULL;
    }
    memcpy(buf, "IOSC", 4);
    buf[4] = method;
    buf[5] = xorKey;
    PutU16LE(buf + 6, PHBCCRC16(plain, plainLen));
    PutU32LE(buf + 8, (uint32_t)plainLen);
    for (size_t i = 0; i < bodyLen; ++i) buf[12 + i] = (uint8_t)(gz[10 + i] ^ xorKey);
    free(gz);
    *outLen = 12u + bodyLen;
    return buf;
}

static void TestCRC16(void) {
    Check(PHBCCRC16(NULL, 0) == 0, "Empty CRC16 is 0");
    const uint8_t one = 1;
    Check(PHBCCRC16(&one, 1) == 0x1021u, "CRC16(0x01) matches PAD word_100EF7490[1] = 0x1021");
    const uint8_t seven = 7;
    Check(PHBCCRC16(&seven, 1) == 0x70E7u, "CRC16(0x07) matches PAD word_100EF7490[7] = 0x70E7");
}

static void TestRGBA4444AndIOSC(void) {
    // 2x2 RGBA4444:
    // px0 = 0xF08F -> R=255, G=0, B=136, A=255
    // px1 = 0xABCD -> R=170, G=187, B=204, A=221
    // px2 = 0xFFF0 -> alpha=0, RGB must be zeroed!
    // px3 = 0x1234 -> R=17, G=34, B=51, A=68
    uint8_t raw[8];
    PutU16LE(raw + 0, 0xF08Fu);
    PutU16LE(raw + 2, 0xABCDu);
    PutU16LE(raw + 4, 0xFFF0u);
    PutU16LE(raw + 6, 0x1234u);

    size_t texLen = 0;
    uint8_t *tex = BuildSingleTex("TEX2", 2, 2, 3, raw, sizeof(raw), 0, &texLen);
    Check(tex != NULL, "Build TEX2 RGBA4444");

    // 1) Raw TEX2
    PHBCImage img = {0};
    Check(PHBCDecodeTexture(tex, texLen, 0, &img), "Decode raw TEX2 RGBA4444");
    const uint8_t expected[16] = {
        255, 0, 136, 255,
        170, 187, 204, 221,
        0, 0, 0, 0,
        17, 34, 51, 68
    };
    Check(img.width == 2 && img.height == 2 && img.format == PHBCImageFormatRGBA8888 &&
          img.byteLength == 16 && memcmp(img.bytes, expected, 16) == 0,
          "RGBA4444 pixels match exact nibble expansion and transparent RGB zeroing");
    PHBCImageFree(&img);

    // 2) IOSC compressed (method=0x68, xorKey=0x5A, with gzip footer)
    size_t bcLen = 0;
    uint8_t *bc = WrapIOSC(tex, texLen, 0x68u, 0x5Au, false, &bcLen);
    Check(bc != NULL && PHBCDecodeTexture(bc, bcLen, 0, &img), "Decode IOSC gzipped TEX2 with footer");
    Check(img.byteLength == 16 && memcmp(img.bytes, expected, 16) == 0, "IOSC gzipped pixels match");
    PHBCImageFree(&img);

    // 3) Corrupted CRC must be rejected
    bc[6] ^= 0x01u;
    Check(!PHBCDecodeTexture(bc, bcLen, 0, &img), "Bad IOSC CRC16 rejected");
    free(bc);

    // 4) IOSC compressed WITHOUT gzip 8-byte trailer (matches sub_10041BE34 avail_out==0 early stop)
    size_t bcNoFootLen = 0;
    uint8_t *bcNoFoot = WrapIOSC(tex, texLen, 0x68u, 0xC3u, true, &bcNoFootLen);
    Check(bcNoFoot != NULL && PHBCDecodeTexture(bcNoFoot, bcNoFootLen, 0, &img),
          "Decode IOSC gzipped TEX2 without footer");
    Check(img.byteLength == 16 && memcmp(img.bytes, expected, 16) == 0, "Headerless/footerless pixels match");
    PHBCImageFree(&img);
    free(bcNoFoot);

    // 5) IOSC method=0 (XOR only, uncompressed)
    size_t bcRawLen = 0;
    uint8_t *bcRaw = WrapIOSC(tex, texLen, 0x00u, 0xA5u, false, &bcRawLen);
    Check(bcRaw != NULL && PHBCDecodeTexture(bcRaw, bcRawLen, 0, &img), "Decode IOSC method=0 XOR-only TEX2");
    Check(img.byteLength == 16 && memcmp(img.bytes, expected, 16) == 0, "IOSC method=0 pixels match");
    PHBCImageFree(&img);
    free(bcRaw);

    free(tex);
}

static void TestOtherFormats(void) {
    PHBCImage img = {0};
    size_t texLen = 0;

    // Format 0: RGBA8888 (TEX1)
    const uint8_t rgba8[4] = {10, 20, 30, 40};
    uint8_t *tex = BuildSingleTex("TEX1", 1, 1, 0, rgba8, sizeof(rgba8), 0, &texLen);
    Check(PHBCDecodeTexture(tex, texLen, 0, &img) && img.byteLength == 4 && memcmp(img.bytes, rgba8, 4) == 0,
          "Decode TEX1 RGBA8888");
    PHBCImageFree(&img);
    free(tex);

    // Format 1: RGB888
    const uint8_t rgb8[3] = {11, 22, 33};
    tex = BuildSingleTex("TEX2", 1, 1, 1, rgb8, sizeof(rgb8), 0, &texLen);
    const uint8_t rgb8Exp[4] = {11, 22, 33, 255};
    Check(PHBCDecodeTexture(tex, texLen, 0, &img) && memcmp(img.bytes, rgb8Exp, 4) == 0, "Decode RGB888");
    PHBCImageFree(&img);
    free(tex);

    // Format 2: RGB565 (0xF800 -> pure red, 0x07E0 -> pure green)
    uint8_t rgb565[4];
    PutU16LE(rgb565 + 0, 0xF800u);
    PutU16LE(rgb565 + 2, 0x07E0u);
    tex = BuildSingleTex("TEX2", 2, 1, 2, rgb565, sizeof(rgb565), 0, &texLen);
    const uint8_t rgb565Exp[8] = {255, 0, 0, 255, 0, 255, 0, 255};
    Check(PHBCDecodeTexture(tex, texLen, 0, &img) && memcmp(img.bytes, rgb565Exp, 8) == 0, "Decode RGB565");
    PHBCImageFree(&img);
    free(tex);

    // Format 4: RGBA5551 (0x003F -> pure blue opaque; 0xFFFE -> transparent zeroed)
    uint8_t rgba5551[4];
    PutU16LE(rgba5551 + 0, 0x003Fu);
    PutU16LE(rgba5551 + 2, 0xFFFEu);
    tex = BuildSingleTex("TEX2", 2, 1, 4, rgba5551, sizeof(rgba5551), 0, &texLen);
    const uint8_t rgba5551Exp[8] = {0, 0, 255, 255, 0, 0, 0, 0};
    Check(PHBCDecodeTexture(tex, texLen, 0, &img) && memcmp(img.bytes, rgba5551Exp, 8) == 0, "Decode RGBA5551");
    PHBCImageFree(&img);
    free(tex);

    // Format 13: JPEG passthrough
    const uint8_t fakeJpeg[6] = {0xFFu, 0xD8u, 0xFFu, 0xE0u, 0xFFu, 0xD9u};
    tex = BuildSingleTex("TEX2", 4, 4, 13, fakeJpeg, sizeof(fakeJpeg), sizeof(fakeJpeg), &texLen);
    Check(PHBCDecodeTexture(tex, texLen, 0, &img) && img.format == PHBCImageFormatJPEG &&
          img.byteLength == sizeof(fakeJpeg) && memcmp(img.bytes, fakeJpeg, sizeof(fakeJpeg)) == 0,
          "Decode format 13 JPEG passthrough");
    PHBCImageFree(&img);
    free(tex);

    // Format 14: Planar RGBA8888 (2 pixels)
    uint8_t planar[16 + 8];
    PutU32LE(planar + 0, 2);
    PutU32LE(planar + 4, 2);
    PutU32LE(planar + 8, 2);
    PutU32LE(planar + 12, 2);
    planar[16] = 10; planar[17] = 50;  // R
    planar[18] = 20; planar[19] = 60;  // G
    planar[20] = 30; planar[21] = 70;  // B
    planar[22] = 40; planar[23] = 80;  // A
    tex = BuildSingleTex("TEX2", 2, 1, 14, planar, sizeof(planar), 0, &texLen);
    const uint8_t planarExp[8] = {10, 20, 30, 40, 50, 60, 70, 80};
    Check(PHBCDecodeTexture(tex, texLen, 0, &img) && memcmp(img.bytes, planarExp, 8) == 0, "Decode format 14 planar RGBA");
    PHBCImageFree(&img);
    free(tex);
}

static void TestInvalidInputs(void) {
    PHBCImage img = {0};
    const uint8_t badMagic[16] = {'N', 'O', 'P', 'E'};
    Check(!PHBCDecodeTexture(badMagic, sizeof(badMagic), 0, &img), "Invalid magic rejected");

    // Zip-bomb uncompressedSize (> 32 MiB)
    uint8_t bomb[20] = {'I', 'O', 'S', 'C', 0x68, 0, 0, 0};
    PutU32LE(bomb + 8, 64u * 1024u * 1024u);
    Check(!PHBCDecodeTexture(bomb, sizeof(bomb), 0, &img), "Oversized IOSC rejected");

    // Out-of-bounds image index and unsupported format
    size_t texLen = 0;
    const uint8_t px[4] = {1, 2, 3, 4};
    uint8_t *tex = BuildSingleTex("TEX2", 1, 1, 0, px, sizeof(px), 0, &texLen);
    Check(!PHBCDecodeTexture(tex, texLen, 1, &img), "Out-of-range imageIndex rejected");
    Check(!PHBCDecodeTexture(tex, texLen - 1, 0, &img), "Truncated pixel payload rejected");
    free(tex);

    tex = BuildSingleTex("TEX2", 1, 1, 5, px, sizeof(px), 0, &texLen);
    Check(!PHBCDecodeTexture(tex, texLen, 0, &img), "Unsupported texture format 5 rejected");
    free(tex);
}

int main(void) {
    TestCRC16();
    TestRGBA4444AndIOSC();
    TestOtherFormats();
    TestInvalidInputs();
    if (gFailures) {
        fprintf(stderr, "BC texture decoder tests: %u failures\n", gFailures);
        return 1;
    }
    printf("BC texture decoder tests: passed\n");
    return 0;
}
