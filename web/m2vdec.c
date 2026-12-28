#include <libavcodec/avcodec.h>
#include <libavutil/imgutils.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#define API EMSCRIPTEN_KEEPALIVE
#else
#define API
#endif

static const uint8_t* g_data;
static int g_size, g_pos;
static AVCodecContext* g_ctx;
static AVCodecParserContext* g_parser;
static AVPacket* g_pkt;
static AVFrame* g_frame;
static uint8_t* g_rgba;
static int g_w, g_h, g_eof_sent;
static int g_avail, g_final = 1;
static int g_lowres;

static void reset_decoder(void)
{
	if (g_parser) av_parser_close(g_parser);
	g_parser = av_parser_init(AV_CODEC_ID_MPEG2VIDEO);
	if (g_ctx) avcodec_flush_buffers(g_ctx);
	g_eof_sent = 0;
}

API int m2v_open(const uint8_t* data, int size)
{
	g_data = data; g_size = size; g_pos = 0;
	g_avail = size; g_final = 1;
	const AVCodec* codec = avcodec_find_decoder(AV_CODEC_ID_MPEG2VIDEO);
	if (!codec) return 0;
	g_ctx = avcodec_alloc_context3(codec);
	if (!g_ctx) return 0;
	g_ctx->thread_count = 1;
	g_ctx->lowres = g_lowres;
	if (avcodec_open2(g_ctx, codec, NULL) < 0) return 0;
	g_pkt = av_packet_alloc();
	g_frame = av_frame_alloc();
	reset_decoder();
	return 1;
}

API void m2v_lowres(int n) { g_lowres = n < 0 ? 0 : (n > 2 ? 2 : n); }

API void m2v_avail(int avail, int final)
{
	g_avail = avail < 0 ? 0 : (avail > g_size ? g_size : avail);
	g_final = final;
}

API void m2v_seek(int offset)
{
	g_pos = offset < 0 ? 0 : (offset > g_size ? g_size : offset);
	reset_decoder();
}

static void to_rgba(const AVFrame* f)
{
	if (f->width != g_w || f->height != g_h || !g_rgba) {
		free(g_rgba);
		g_w = f->width; g_h = f->height;
		g_rgba = (uint8_t*)malloc((size_t)g_w * g_h * 4);
	}
	for (int y = 0; y < g_h; ++y) {
		const uint8_t* Y = f->data[0] + y * f->linesize[0];
		const uint8_t* U = f->data[1] + (y >> 1) * f->linesize[1];
		const uint8_t* V = f->data[2] + (y >> 1) * f->linesize[2];
		uint8_t* o = g_rgba + (size_t)y * g_w * 4;
		for (int x = 0; x < g_w; ++x) {
			const int c = (Y[x] - 16) * 298, d = U[x >> 1] - 128, e = V[x >> 1] - 128;
			int r = (c + 409 * e + 128) >> 8, g = (c - 100 * d - 208 * e + 128) >> 8, b = (c + 516 * d + 128) >> 8;
			o[0] = (uint8_t)(r < 0 ? 0 : r > 255 ? 255 : r);
			o[1] = (uint8_t)(g < 0 ? 0 : g > 255 ? 255 : g);
			o[2] = (uint8_t)(b < 0 ? 0 : b > 255 ? 255 : b);
			o[3] = 255;
			o += 4;
		}
	}
}

API int m2v_next(int convert)
{
	for (;;) {
		int r = avcodec_receive_frame(g_ctx, g_frame);
		if (r == 0) {
			if (convert && g_frame->format == AV_PIX_FMT_YUV420P) to_rgba(g_frame);
			else if (!g_rgba) { g_w = g_frame->width; g_h = g_frame->height; }
			av_frame_unref(g_frame);
			return 1;
		}
		if (r == AVERROR_EOF) return 0;
		if (g_pos >= g_avail) {
			if (!g_final) return -1;
			if (g_eof_sent) return 0;
			uint8_t* out = NULL; int outSize = 0;
			av_parser_parse2(g_parser, g_ctx, &out, &outSize, NULL, 0, AV_NOPTS_VALUE, AV_NOPTS_VALUE, 0);
			if (outSize > 0) { g_pkt->data = out; g_pkt->size = outSize; avcodec_send_packet(g_ctx, g_pkt); }
			avcodec_send_packet(g_ctx, NULL);
			g_eof_sent = 1;
			continue;
		}
		const int chunk = g_avail - g_pos < 65536 ? g_avail - g_pos : 65536;
		uint8_t* out = NULL; int outSize = 0;
		const int used = av_parser_parse2(g_parser, g_ctx, &out, &outSize, g_data + g_pos, chunk, AV_NOPTS_VALUE, AV_NOPTS_VALUE, 0);
		if (used < 0) return 0;
		g_pos += used;
		if (outSize > 0) {
			g_pkt->data = out; g_pkt->size = outSize;
			if (avcodec_send_packet(g_ctx, g_pkt) < 0) {   }
		}
	}
}

API uint8_t* m2v_rgba(void) { return g_rgba; }
API int m2v_width(void) { return g_w; }
API int m2v_height(void) { return g_h; }
API double m2v_fps(void)
{
	if (g_ctx && g_ctx->framerate.num > 0 && g_ctx->framerate.den > 0) return (double)g_ctx->framerate.num / g_ctx->framerate.den;
	return 25.0;
}
