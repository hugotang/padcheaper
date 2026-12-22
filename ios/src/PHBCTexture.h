#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PHBCImageFormatRGBA8888 = 0,
    PHBCImageFormatJPEG = 1
} PHBCImageFormat;

typedef struct {
    uint32_t width;
    uint32_t height;
    PHBCImageFormat format;
    uint8_t *bytes;
    size_t byteLength;
} PHBCImage;

// CRC-16-CCITT (poly 0x1021, init 0x0000, no reflection/final XOR),
// matching JP PAD 23.7.0 sub_10023ACAC / word_100EF7490.
uint16_t PHBCCRC16(const uint8_t *data, size_t length);

// Unwraps an IOSC container (XOR + headerless gzip + CRC-16-CCITT) or copies
// an already-uncompressed TEX1/TEX2 buffer. Caller frees *outBytes with free().
bool PHBCUnwrapContainer(const uint8_t *input, size_t inputLength,
                         uint8_t **outBytes, size_t *outLength);

// Decodes image `imageIndex` (0 for cards_%03d.bc) from a .bc or .btex buffer
// into straight RGBA8888 pixels (or raw JPEG bytes for format 13).
bool PHBCDecodeTexture(const uint8_t *input, size_t inputLength,
                       uint32_t imageIndex, PHBCImage *outImage);

void PHBCImageFree(PHBCImage *image);

#ifdef __cplusplus
}
#endif
