/*
 *			GPAC - Multimedia Framework C SDK
 *
 *  This file is part of GPAC / CineForm decoder filter, based on GoPro's
 *  CineForm SDK (https://github.com/gopro/cineform-sdk, Apache-2.0 or MIT).
 *
 *  CineForm (SMPTE ST 2073, VC-5) is a wavelet intra codec for editing,
 *  in YUV 4:2:2 10-bit, RGB 4:4:4 12-bit, RGBA 4:4:4:4 12-bit or Bayer. It
 *  lives in QuickTime and AVI files under the 4CC CFHD, which the repository
 *  already reads, so this filter is a link in a chain rather than a
 *  whole-file decoder: `isobmff` or `avidmx` parses the file and, for a
 *  codec it does not know, emits a pid whose codec id is the 4CC along with
 *  the picture size. The size is therefore known at configure_pid, and the
 *  output geometry is announced there: GPAC resolves the graph at that
 *  point, before any data flows.
 *
 *  The output is RGB24 (an RGBA pid has no adaptation path to writegen in
 *  this build): alpha is dropped. The decoding
 *  itself is in cfhd_decode.cpp, which knows nothing of GPAC.
 */

#include <gpac/filters.h>
#include <gpac/constants.h>
#include <string.h>

#include "cfhd_decode.h"

typedef struct
{
	GF_FilterPid *ipid, *opid;
	CfhdRgbDecoder *dec;
	u32 width, height;
} GF_CfhdDecCtx;

static GF_Err cfhddec_configure_pid(GF_Filter *filter, GF_FilterPid *pid, Bool is_remove)
{
	const GF_PropertyValue *p;
	GF_CfhdDecCtx *ctx = (GF_CfhdDecCtx *)gf_filter_get_udta(filter);

	if (is_remove)
	{
		if (ctx->opid)
		{
			gf_filter_pid_remove(ctx->opid);
			ctx->opid = NULL;
		}
		ctx->ipid = NULL;
		cfhd_rgb_close(ctx->dec);
		ctx->dec = NULL;
		return GF_OK;
	}
	if (!gf_filter_pid_check_caps(pid))
		return GF_NOT_SUPPORTED;

	ctx->ipid = pid;

	p = gf_filter_pid_get_property(pid, GF_PROP_PID_WIDTH);
	ctx->width = p ? p->value.uint : 0;
	p = gf_filter_pid_get_property(pid, GF_PROP_PID_HEIGHT);
	ctx->height = p ? p->value.uint : 0;
	if (!ctx->width || !ctx->height)
	{
		GF_LOG(GF_LOG_ERROR, GF_LOG_CODEC, ("[CFHDDec] The pid carries no picture size\n"));
		return GF_NOT_SUPPORTED;
	}

	if (!ctx->dec)
		ctx->dec = cfhd_rgb_open();
	if (!ctx->dec)
		return GF_OUT_OF_MEM;

	if (!ctx->opid)
		ctx->opid = gf_filter_pid_new(filter);

	gf_filter_pid_copy_properties(ctx->opid, pid);
	gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_STREAM_TYPE, &PROP_UINT(GF_STREAM_VISUAL));
	gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_CODECID, &PROP_UINT(GF_CODECID_RAW));
	gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_PIXFMT, &PROP_UINT(GF_PIXEL_RGB));
	gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_WIDTH, &PROP_UINT(ctx->width));
	gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_HEIGHT, &PROP_UINT(ctx->height));
	gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_STRIDE, &PROP_UINT(ctx->width * 3));
	gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_DECODER_CONFIG, NULL);

	return GF_OK;
}

static GF_Err cfhddec_process(GF_Filter *filter)
{
	GF_FilterPacket *pck, *dst_pck;
	const u8 *data;
	u8 *output;
	u32 size;
	int res;
	GF_CfhdDecCtx *ctx = (GF_CfhdDecCtx *)gf_filter_get_udta(filter);

	if (!ctx->dec)
		return GF_OK;

	pck = gf_filter_pid_get_packet(ctx->ipid);
	if (!pck)
	{
		if (gf_filter_pid_is_eos(ctx->ipid))
		{
			gf_filter_pid_set_eos(ctx->opid);
			return GF_EOS;
		}
		return GF_OK;
	}
	data = gf_filter_pck_get_data(pck, &size);
	if (!data || !size)
	{
		gf_filter_pid_drop_packet(ctx->ipid);
		return GF_OK;
	}

	dst_pck = gf_filter_pck_new_alloc(ctx->opid, ctx->width * ctx->height * 3, &output);
	if (!dst_pck)
	{
		gf_filter_pid_drop_packet(ctx->ipid);
		return GF_OUT_OF_MEM;
	}

	res = cfhd_rgb_decode(ctx->dec, data, size, ctx->width, ctx->height, output);
	if (res != CFHD_RGB_OK)
	{
		gf_filter_pck_discard(dst_pck);
		gf_filter_pid_drop_packet(ctx->ipid);
		GF_LOG(GF_LOG_ERROR, GF_LOG_CODEC, ("[CFHDDec] Failed to decode a frame (%s)\n",
		                                    res == CFHD_RGB_SIZE_MISMATCH ? "picture size differs from the container's" :
		                                    res == CFHD_RGB_OUT_OF_MEM ? "out of memory" : "invalid frame"));
		return (res == CFHD_RGB_OUT_OF_MEM) ? GF_OUT_OF_MEM : GF_NON_COMPLIANT_BITSTREAM;
	}

	/* source first: this carries the timing the demuxer put on the packet */
	gf_filter_pck_merge_properties(pck, dst_pck);
	gf_filter_pck_set_sap(dst_pck, GF_FILTER_SAP_1); /* CineForm is intra only */
	gf_filter_pck_send(dst_pck);

	gf_filter_pid_drop_packet(ctx->ipid);
	return GF_OK;
}

static void cfhddec_finalize(GF_Filter *filter)
{
	GF_CfhdDecCtx *ctx = (GF_CfhdDecCtx *)gf_filter_get_udta(filter);
	cfhd_rgb_close(ctx->dec);
	ctx->dec = NULL;
}

static const GF_FilterCapability CfhdDecCaps[] =
	{
		CAP_UINT(GF_CAPS_INPUT, GF_PROP_PID_STREAM_TYPE, GF_STREAM_VISUAL),
		CAP_UINT(GF_CAPS_INPUT, GF_PROP_PID_CODECID, GF_4CC('C', 'F', 'H', 'D')),
		CAP_UINT(GF_CAPS_OUTPUT, GF_PROP_PID_STREAM_TYPE, GF_STREAM_VISUAL),
		CAP_UINT(GF_CAPS_OUTPUT, GF_PROP_PID_CODECID, GF_CODECID_RAW),
};

GF_FilterRegister CfhdDecoderRegister = {
	.name = "cfhddec",
	GF_FS_SET_DESCRIPTION("CineForm decoder")
		GF_FS_SET_HELP("This filter decodes GoPro CineForm (CFHD) video - YUV 4:2:2, RGB 4:4:4, RGBA 4:4:4:4, Bayer - to RGB, through GoPro's CineForm SDK. It is a chain link: isobmff or avidmx parses the QuickTime or AVI file and emits a pid whose codec id is the CFHD 4CC, which this filter consumes. Alpha is dropped.")
			.private_size = sizeof(GF_CfhdDecCtx),
	SETCAPS(CfhdDecCaps),
	.configure_pid = cfhddec_configure_pid,
	.process = cfhddec_process,
	.finalize = cfhddec_finalize,
};

const GF_FilterRegister *EMSCRIPTEN_KEEPALIVE cfhddec_register(GF_FilterSession *session)
{
	return &CfhdDecoderRegister;
}

#include "filter_register.h"
__attribute__((constructor))
void register_cfhddec(void) {
    gf_filter_auto_register("cfhddec", cfhddec_register);
}
