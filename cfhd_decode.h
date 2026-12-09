/*
 * The decoding half of the CineForm filter: GoPro's CineForm SDK behind a
 * small C API with no type from either side, so that dec_cfhd.c only sees
 * GPAC and this file only sees the SDK: their headers define clashing names,
 * which no #define can reconcile in one translation unit. It also builds
 * natively, which
 * is how test_signals/tools/cfhd_rgb.c checks it against ffmpeg.
 */
#ifndef CFHD_DECODE_H
#define CFHD_DECODE_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct CfhdRgbDecoder CfhdRgbDecoder;

enum {
	CFHD_RGB_OK = 0,
	CFHD_RGB_BAD_FRAME,      /* the SDK refused the sample */
	CFHD_RGB_UNSUPPORTED,    /* the SDK cannot output the format asked for */
	CFHD_RGB_SIZE_MISMATCH,  /* the sample's picture is not the size announced */
	CFHD_RGB_OUT_OF_MEM
};

CfhdRgbDecoder *cfhd_rgb_open(void);

/* Decode one sample to packed RGB24, top row first, w * h * 3 bytes. w and h
 * are the picture size the container announced; the sample must match. */
int cfhd_rgb_decode(CfhdRgbDecoder *dec, const unsigned char *sample, size_t size,
                    unsigned w, unsigned h, unsigned char *rgb);

/* Decode one sample in one of the SDK's own pixel formats (a four-character
 * code such as 'RG48' or 'YU64'), for verification. With out NULL, only
 * prepare and return the picture size and the SDK's row pitch in bytes; then
 * call again with out holding h * pitch bytes. */
int cfhd_rgb_decode_native(CfhdRgbDecoder *dec, const unsigned char *sample, size_t size,
                           unsigned fourcc, unsigned char *out, int *pitch,
                           unsigned *w, unsigned *h);

/* The encoded format of the last sample: 0 YUV 4:2:2, 1 RGB 4:4:4,
 * 2 RGBA 4:4:4:4, 3 Bayer, -1 unknown. */
int cfhd_rgb_encoded_format(const CfhdRgbDecoder *dec);

void cfhd_rgb_close(CfhdRgbDecoder *dec);

#ifdef __cplusplus
}
#endif

#endif
