/*
 * CineForm decoding through GoPro's CineForm SDK (Apache-2.0 or MIT). See
 * cfhd_decode.h. Built with the SDK's thread pool run on the caller's thread
 * (cineform.patch, CFHD_INLINE_POOL): a side module has no threads.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "CFHDDecoder.h"

#include "cfhd_decode.h"

struct CfhdRgbDecoder {
	CFHD_DecoderRef ref;
	CFHD_PixelFormat prepared;   /* format the SDK was prepared for, 0 if none */
	int width, height;
	int encoded_format;
	unsigned char *buf;          /* intermediate picture for cfhd_rgb_decode */
	size_t buf_size;
};

extern "C" CfhdRgbDecoder *cfhd_rgb_open(void)
{
	CfhdRgbDecoder *dec = (CfhdRgbDecoder *)calloc(1, sizeof(CfhdRgbDecoder));
	if (!dec)
		return NULL;
	if (CFHD_OpenDecoder(&dec->ref, NULL) != CFHD_ERROR_OKAY) {
		free(dec);
		return NULL;
	}
	dec->encoded_format = -1;
	return dec;
}

extern "C" void cfhd_rgb_close(CfhdRgbDecoder *dec)
{
	if (!dec)
		return;
	if (dec->ref)
		CFHD_CloseDecoder(dec->ref);
	free(dec->buf);
	free(dec);
}

extern "C" int cfhd_rgb_encoded_format(const CfhdRgbDecoder *dec)
{
	return dec ? dec->encoded_format : -1;
}

/* Prepare the SDK for this sample in this format, unless it already is. */
static int prepare(CfhdRgbDecoder *dec, const unsigned char *sample, size_t size, CFHD_PixelFormat fmt)
{
	int32_t ef = -1;
	int w = 0, h = 0;
	CFHD_PixelFormat actual = CFHD_PIXEL_FORMAT_UNKNOWN;

	/* informative only: the SDK leaves it untouched when it cannot parse the
	 * sample header, which is the case of ffmpeg's encoder (it decodes all
	 * the same). Bayer is not refused: the SDK demosaics it to RG48. */
	CFHD_GetSampleInfo(dec->ref, (void *)sample, size, CFHD_SAMPLE_ENCODED_FORMAT, &ef, sizeof(ef));
	dec->encoded_format = ef;

	if (dec->prepared == fmt)
		return CFHD_RGB_OK;
	if (CFHD_PrepareToDecode(dec->ref, 0, 0, fmt, CFHD_DECODED_RESOLUTION_FULL, CFHD_DECODING_FLAGS_NONE,
	                         (void *)sample, size, &w, &h, &actual) != CFHD_ERROR_OKAY)
		return CFHD_RGB_BAD_FRAME;
	if (actual != fmt)
		return CFHD_RGB_UNSUPPORTED;
	dec->prepared = fmt;
	dec->width = w;
	dec->height = h;
	return CFHD_RGB_OK;
}

extern "C" int cfhd_rgb_decode_native(CfhdRgbDecoder *dec, const unsigned char *sample, size_t size,
                                      unsigned fourcc, unsigned char *out, int *pitch,
                                      unsigned *w, unsigned *h)
{
	int32_t p = 0;
	int res = prepare(dec, sample, size, (CFHD_PixelFormat)fourcc);
	if (res != CFHD_RGB_OK)
		return res;
	CFHD_GetImagePitch(dec->width, (CFHD_PixelFormat)fourcc, &p);
	if (pitch) *pitch = p;
	if (w) *w = dec->width;
	if (h) *h = dec->height;
	if (!out)
		return CFHD_RGB_OK;
	if (CFHD_DecodeSample(dec->ref, (void *)sample, size, out, p) != CFHD_ERROR_OKAY)
		return CFHD_RGB_BAD_FRAME;
	return CFHD_RGB_OK;
}

/* RGB24 goes through the SDK's RG48 - 16-bit R, G, B, top row first - rounded
 * to 8 bits here. RG48 is the SDK's own full-precision RGB: for RGB and RGBA
 * files it is the decoded 12-bit planes (shifted left by 4), for YUV 4:2:2 the
 * SDK's conversion with the colour space the sample asks for, BT.709 by default
 * (CineForm's "CG 709": video-range YUV to full-range RGB). Alpha is dropped:
 * an RGBA pid has no adaptation path to writegen in this build. */
extern "C" int cfhd_rgb_decode(CfhdRgbDecoder *dec, const unsigned char *sample, size_t size,
                               unsigned w, unsigned h, unsigned char *rgb)
{
	int32_t pitch = 0;
	unsigned x, y;
	int res = prepare(dec, sample, size, CFHD_PIXEL_FORMAT_RG48);
	if (res != CFHD_RGB_OK)
		return res;
	if ((unsigned)dec->width != w || (unsigned)dec->height != h)
		return CFHD_RGB_SIZE_MISMATCH;

	CFHD_GetImagePitch(dec->width, CFHD_PIXEL_FORMAT_RG48, &pitch);
	if ((size_t)pitch * h > dec->buf_size) {
		unsigned char *b = (unsigned char *)realloc(dec->buf, (size_t)pitch * h);
		if (!b)
			return CFHD_RGB_OUT_OF_MEM;
		dec->buf = b;
		dec->buf_size = (size_t)pitch * h;
	}
	if (CFHD_DecodeSample(dec->ref, (void *)sample, size, dec->buf, pitch) != CFHD_ERROR_OKAY)
		return CFHD_RGB_BAD_FRAME;

	for (y = 0; y < h; y++) {
		const uint16_t *src = (const uint16_t *)(dec->buf + (size_t)y * pitch);
		unsigned char *dst = rgb + (size_t)y * w * 3;
		for (x = 0; x < w * 3; x++)
			dst[x] = (unsigned char)(((uint32_t)src[x] * 255 + 32767) / 65535);
	}
	return CFHD_RGB_OK;
}
