#include "PHBCTexture.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

enum {
    PHBCMagicIOSC = 0x43534F49u,  // "IOSC"
    PHBCMagicTEX1 = 0x31584554u,  // "TEX1"
    PHBCMagicTEX2 = 0x32584554u,  // "TEX2"
    PHBCMaxUncompressedBytes = 32u * 1024u * 1024u,
    PHBCMaxImageCount = 256u,
    PHBCMaxDimension = 4096u
};

static uint16_t LoadU16LE(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t LoadU32LE(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint8_t Expand4(unsigned v) {
    return (uint8_t)(((v & 0xFu) << 4) | (v & 0xFu));
}

static uint8_t Expand5(unsigned v) {
    v &= 0x1Fu;
    return (uint8_t)((v << 3) | (v >> 2));
}

static uint8_t Expand6(unsigned v) {
    v &= 0x3Fu;
    return (uint8_t)((v << 2) | (v >> 4));
}

uint16_t PHBCCRC16(const uint8_t *data, size_t length) {
    uint16_t crc = 0;
    if (!data && length) return 0;
    for (size_t i = 0; i < length; ++i) {
        crc ^= (uint16_t)((uint16_t)data[i] << 8);
        for (unsigned bit = 0; bit < 8; ++bit) {
            if (crc & 0x8000u) crc = (uint16_t)((crc << 1) ^ 0x1021u);
            else crc = (uint16_t)(crc << 1);
        }
    }
    return crc;
}

bool PHBCUnwrapContainer(const uint8_t *input, size_t inputLength,
                         uint8_t **outBytes, size_t *outLength) {
    if (!input || !outBytes || !outLength || inputLength < 4) return false;
    *outBytes = NULL;
    *outLength = 0;

    const uint32_t magic = LoadU32LE(input);
    if (magic == PHBCMagicTEX1 || magic == PHBCMagicTEX2) {
        if (inputLength > PHBCMaxUncompressedBytes) return false;
        uint8_t *copy = (uint8_t *)malloc(inputLength);
        if (!copy) return false;
        memcpy(copy, input, inputLength);
        *outBytes = copy;
        *outLength = inputLength;
        return true;
    }
    if (magic != PHBCMagicIOSC || inputLength < 12) return false;

    const uint8_t method = input[4];
    const uint8_t xorKey = input[5];
    const uint16_t expectedCRC = LoadU16LE(input + 6);
    const uint32_t uncompressedSize = LoadU32LE(input + 8);
    if (uncompressedSize == 0 || uncompressedSize > PHBCMaxUncompressedBytes) return false;

    const size_t payloadLength = inputLength - 12;
    if (payloadLength > (size_t)UINT_MAX) return false;

    uint8_t *output = (uint8_t *)malloc(uncompressedSize);
    if (!output) return false;

    if (method == 0) {
        if (payloadLength < uncompressedSize) {
            free(output);
            return false;
        }
        for (uint32_t i = 0; i < uncompressedSize; ++i) {
            output[i] = (uint8_t)(input[12 + i] ^ xorKey);
        }
        *outBytes = output;
        *outLength = uncompressedSize;
        return true;
    }

    if (payloadLength == 0) {
        free(output);
        return false;
    }
    uint8_t *payload = (uint8_t *)malloc(payloadLength);
    if (!payload) {
        free(output);
        return false;
    }
    for (size_t i = 0; i < payloadLength; ++i) {
        payload[i] = (uint8_t)(input[12 + i] ^ xorKey);
    }

    // Reconstruct the 10-byte RFC 1952 gzip header synthesized by sub_10041BE34.
    uint8_t gzipHeader[10] = {
        0x1Fu, 0x8Bu, (uint8_t)(method - 96u), 0x00u,
        0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0xFFu
    };

    z_stream strm;
    memset(&strm, 0, sizeof(strm));
    strm.next_in = gzipHeader;
    strm.avail_in = sizeof(gzipHeader);
    strm.next_out = output;
    strm.avail_out = uncompressedSize;

    if (inflateInit2(&strm, 47) != Z_OK) {
        free(payload);
        free(output);
        return false;
    }

    int ret = Z_OK;
    bool fedPayload = false;
    while (ret == Z_OK) {
        ret = inflate(&strm, Z_NO_FLUSH);
        if (ret != Z_OK) break;
        if (!fedPayload && strm.avail_in == 0) {
            strm.next_in = payload;
            strm.avail_in = (uInt)payloadLength;
            fedPayload = true;
        } else if (strm.avail_out == 0) {
            break;
        } else if (strm.avail_in == 0) {
            ret = Z_BUF_ERROR;
            break;
        }
    }
    const uLong produced = strm.total_out;
    const uInt remainingOut = strm.avail_out;
    inflateEnd(&strm);
    free(payload);

    if (!((ret == Z_STREAM_END || (ret == Z_OK && remainingOut == 0)) && produced == uncompressedSize)) {
        free(output);
        return false;
    }
    if (PHBCCRC16(output, uncompressedSize) != expectedCRC) {
        free(output);
        return false;
    }

    *outBytes = output;
    *outLength = uncompressedSize;
    return true;
}

bool PHBCDecodeTexture(const uint8_t *input, size_t inputLength,
                       uint32_t imageIndex, PHBCImage *outImage) {
    if (!input || !outImage) return false;
    memset(outImage, 0, sizeof(*outImage));

    uint8_t *tex = NULL;
    size_t texLength = 0;
    if (!PHBCUnwrapContainer(input, inputLength, &tex, &texLength)) return false;

    bool ok = false;
    do {
        if (texLength < 16) break;
        const uint32_t magic = LoadU32LE(tex);
        if (magic != PHBCMagicTEX1 && magic != PHBCMagicTEX2) break;
        const uint32_t imageCount = LoadU32LE(tex + 4);
        if (imageCount == 0 || imageCount > PHBCMaxImageCount || imageIndex >= imageCount) break;
        if (16u + (size_t)imageCount * 32u > texLength) break;

        const uint8_t *desc = tex + 16u + (size_t)imageIndex * 32u;
        const uint32_t dataOffset = LoadU32LE(desc + 0);
        const uint16_t widthAndFmt = LoadU16LE(desc + 4);
        const uint16_t heightAndSub = LoadU16LE(desc + 6);
        const uint32_t dataSize = LoadU32LE(desc + 28);

        const uint32_t width = (uint32_t)(widthAndFmt & 0x0FFFu);
        const uint32_t height = (uint32_t)(heightAndSub & 0x0FFFu);
        const unsigned fmt = (unsigned)(widthAndFmt >> 12);
        if (width == 0 || height == 0 || width > PHBCMaxDimension || height > PHBCMaxDimension) break;
        if (dataOffset >= texLength) break;

        const uint8_t *src = tex + dataOffset;
        const size_t avail = texLength - dataOffset;
        const size_t pixels = (size_t)width * (size_t)height;

        if (fmt == 13u) {
            if (dataSize < 2 || dataSize > avail || src[0] != 0xFFu || src[1] != 0xD8u) break;
            uint8_t *jpeg = (uint8_t *)malloc(dataSize);
            if (!jpeg) break;
            memcpy(jpeg, src, dataSize);
            outImage->width = width;
            outImage->height = height;
            outImage->format = PHBCImageFormatJPEG;
            outImage->bytes = jpeg;
            outImage->byteLength = dataSize;
            ok = true;
            break;
        }

        const size_t outSize = pixels * 4u;
        uint8_t *rgba = (uint8_t *)calloc(pixels, 4u);
        if (!rgba) break;

        bool decoded = false;
        switch (fmt) {
            case 0u:  // RGBA8888
                if (avail >= pixels * 4u) {
                    memcpy(rgba, src, pixels * 4u);
                    decoded = true;
                }
                break;
            case 1u:  // RGB888
                if (avail >= pixels * 3u) {
                    for (size_t i = 0; i < pixels; ++i) {
                        rgba[i * 4 + 0] = src[i * 3 + 0];
                        rgba[i * 4 + 1] = src[i * 3 + 1];
                        rgba[i * 4 + 2] = src[i * 3 + 2];
                        rgba[i * 4 + 3] = 0xFFu;
                    }
                    decoded = true;
                }
                break;
            case 2u:  // RGB565
                if (avail >= pixels * 2u) {
                    for (size_t i = 0; i < pixels; ++i) {
                        const uint16_t px = LoadU16LE(src + i * 2u);
                        rgba[i * 4 + 0] = Expand5(px >> 11);
                        rgba[i * 4 + 1] = Expand6(px >> 5);
                        rgba[i * 4 + 2] = Expand5(px);
                        rgba[i * 4 + 3] = 0xFFu;
                    }
                    decoded = true;
                }
                break;
            case 3u:  // RGBA4444 (cards_%03d.bc / cardFrame2.btex)
                if (avail >= pixels * 2u) {
                    for (size_t i = 0; i < pixels; ++i) {
                        const uint16_t px = LoadU16LE(src + i * 2u);
                        const unsigned a4 = px & 0xFu;
                        if (a4 == 0) continue;  // Zero RGB on transparent pixels (matches sub_1006EACF8).
                        rgba[i * 4 + 0] = Expand4(px >> 12);
                        rgba[i * 4 + 1] = Expand4(px >> 8);
                        rgba[i * 4 + 2] = Expand4(px >> 4);
                        rgba[i * 4 + 3] = Expand4(a4);
                    }
                    decoded = true;
                }
                break;
            case 4u:  // RGBA5551
                if (avail >= pixels * 2u) {
                    for (size_t i = 0; i < pixels; ++i) {
                        const uint16_t px = LoadU16LE(src + i * 2u);
                        if ((px & 1u) == 0) continue;
                        rgba[i * 4 + 0] = Expand5(px >> 11);
                        rgba[i * 4 + 1] = Expand5(px >> 6);
                        rgba[i * 4 + 2] = Expand5(px >> 1);
                        rgba[i * 4 + 3] = 0xFFu;
                    }
                    decoded = true;
                }
                break;
            case 8u:  // L8
                if (avail >= pixels) {
                    for (size_t i = 0; i < pixels; ++i) {
                        rgba[i * 4 + 0] = src[i];
                        rgba[i * 4 + 1] = src[i];
                        rgba[i * 4 + 2] = src[i];
                        rgba[i * 4 + 3] = 0xFFu;
                    }
                    decoded = true;
                }
                break;
            case 9u:  // A8
                if (avail >= pixels) {
                    for (size_t i = 0; i < pixels; ++i) {
                        rgba[i * 4 + 0] = 0xFFu;
                        rgba[i * 4 + 1] = 0xFFu;
                        rgba[i * 4 + 2] = 0xFFu;
                        rgba[i * 4 + 3] = src[i];
                    }
                    decoded = true;
                }
                break;
            case 10u:  // LA88
                if (avail >= pixels * 2u) {
                    for (size_t i = 0; i < pixels; ++i) {
                        rgba[i * 4 + 0] = src[i * 2 + 0];
                        rgba[i * 4 + 1] = src[i * 2 + 0];
                        rgba[i * 4 + 2] = src[i * 2 + 0];
                        rgba[i * 4 + 3] = src[i * 2 + 1];
                    }
                    decoded = true;
                }
                break;
            case 14u:  // Planar RGBA8888 (sub_100648B3C case 57344)
                if (avail >= 16u) {
                    size_t offset = 16u;
                    bool planesValid = true;
                    for (unsigned ch = 0; ch < 4u; ++ch) {
                        const uint32_t planeLen = LoadU32LE(src + ch * 4u);
                        if (planeLen > pixels || planeLen > avail - offset) {
                            planesValid = false;
                            break;
                        }
                        const uint8_t *plane = src + offset;
                        for (uint32_t i = 0; i < planeLen; ++i) {
                            rgba[(size_t)i * 4u + ch] = plane[i];
                        }
                        offset += planeLen;
                    }
                    decoded = planesValid;
                }
                break;
            default:
                break;
        }

        if (!decoded) {
            free(rgba);
            break;
        }

        outImage->width = width;
        outImage->height = height;
        outImage->format = PHBCImageFormatRGBA8888;
        outImage->bytes = rgba;
        outImage->byteLength = outSize;
        ok = true;
    } while (false);

    free(tex);
    return ok;
}

void PHBCImageFree(PHBCImage *image) {
    if (!image) return;
    free(image->bytes);
    memset(image, 0, sizeof(*image));
}
