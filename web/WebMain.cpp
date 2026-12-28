#include <emscripten/emscripten.h>
#include <emscripten/html5.h>

#include "Diva3DPvPlayer.h"
#include "Gles3Render2DBackend.h"
#include "PortableRenderer2D.h"
#include "Render/Core/Renderer2D/Renderer2D.h"

#include <cstdlib>
#include <memory>
#include <string>

namespace
{
	EMSCRIPTEN_WEBGL_CONTEXT_HANDLE g_context = 0;
	std::unique_ptr<Comfy::Diva3D::Diva3DPvPlayer> g_player;
	std::shared_ptr<Comfy::Android::Gles3Render2DBackend> g_backend2D;
	std::unique_ptr<Comfy::Render::Renderer2D> g_renderer2D;
	std::string g_error;
	std::string g_romRoot = "/rom";

	void EnableWebGlExtensions(EMSCRIPTEN_WEBGL_CONTEXT_HANDLE ctx)
	{
		static const char* const kExtensions[] = {
			"EXT_color_buffer_float", "EXT_color_buffer_half_float", "OES_texture_float_linear",
			"WEBGL_compressed_texture_s3tc", "WEBGL_compressed_texture_s3tc_srgb", "WEBGL_compressed_texture_etc",
			"EXT_texture_filter_anisotropic", "EXT_float_blend",
		};
		for (const char* name : kExtensions)
			emscripten_webgl_enable_extension(ctx, name);
	}
}

extern "C" int g_divaFMiku = 0;
extern "C" { extern float g_dtTitleSlots[20]; extern int g_dtTitleCount; extern int g_dtTitleLines; extern double g_dtPerf[4]; }

extern "C"
{
	EMSCRIPTEN_KEEPALIVE void dt_set_f_miku(int on) { g_divaFMiku = on ? 1 : 0; }
	EMSCRIPTEN_KEEPALIVE void dt_setenv(const char* key, const char* value) { if (key && value) setenv(key, value, 1); }
	EMSCRIPTEN_KEEPALIVE int dt_title_count() { return g_dtTitleCount; }
	EMSCRIPTEN_KEEPALIVE double dt_perf_take(int i) { if (i < 0 || i > 3) return 0; const double v = g_dtPerf[i]; g_dtPerf[i] = 0; return v; }
	EMSCRIPTEN_KEEPALIVE float* dt_title_slots() { return g_dtTitleSlots; }
	EMSCRIPTEN_KEEPALIVE void dt_set_title_lines(int n) { g_dtTitleLines = n; }

	EMSCRIPTEN_KEEPALIVE int dt_init(int width, int height)
	{
		if (g_player) return 1;
		EmscriptenWebGLContextAttributes attrs;
		emscripten_webgl_init_context_attributes(&attrs);
		attrs.majorVersion = 2;
		attrs.minorVersion = 0;
		attrs.alpha = EM_FALSE;
		attrs.depth = EM_TRUE;
		attrs.stencil = EM_TRUE;
		attrs.antialias = EM_FALSE;
		attrs.premultipliedAlpha = EM_FALSE;
		attrs.preserveDrawingBuffer = EM_FALSE;
		attrs.enableExtensionsByDefault = EM_TRUE;
		attrs.powerPreference = EM_WEBGL_POWER_PREFERENCE_HIGH_PERFORMANCE;
		g_context = emscripten_webgl_create_context("#canvas", &attrs);
		if (g_context <= 0)
		{
			g_error = "WebGL2 context creation failed (code " + std::to_string(static_cast<long>(g_context)) + ")";
			return 0;
		}
		emscripten_webgl_make_context_current(g_context);
		EnableWebGlExtensions(g_context);

		g_backend2D = std::make_shared<Comfy::Android::Gles3Render2DBackend>();
		g_renderer2D = std::make_unique<Comfy::Render::Renderer2D>();
		Comfy::PortableDsc::SetRenderer2DBackend(*g_renderer2D, g_backend2D);
		g_backend2D->InitGL();
		g_backend2D->SetViewport(width, height);

		g_player = std::make_unique<Comfy::Diva3D::Diva3DPvPlayer>();
		g_player->SetShaderCacheDirectory("/cache/.shader_cache");
		g_player->SetTextureCacheDirectory("/cache/.tex_cache");
		if (!g_player->InitGL(width, height, g_backend2D, g_renderer2D.get()))
		{
			g_error = g_player->LastError();
			g_player.reset();
			return 0;
		}
		g_error.clear();
		return 1;
	}

	EMSCRIPTEN_KEEPALIVE void dt_set_quality(int quality, int renderHeight, int texQuality)
	{
		if (!g_player) return;
		g_player->SetQuality(quality, renderHeight);
		g_player->SetTextureQuality(texQuality);
	}

	EMSCRIPTEN_KEEPALIVE void dt_set_rom_root(const char* root)
	{
		g_romRoot = (root && *root) ? root : "/rom";
		if (g_player) g_player->SetRomRoots({ g_romRoot });
	}

	EMSCRIPTEN_KEEPALIVE int dt_has_3d(int pvId)
	{
		return g_player && g_player->Has3DPv(pvId, g_romRoot, false) ? 1 : 0;
	}

	EMSCRIPTEN_KEEPALIVE int dt_load(int pvId, const char* chartPath)
	{
		if (!g_player) { g_error = "dt_init was not called"; return 0; }
		g_player->SetRomRoots({ g_romRoot });
		const bool ok = g_player->LoadPV(pvId, g_romRoot, chartPath ? std::string(chartPath) : std::string());
		g_error = ok ? std::string() : g_player->LastError();
		if (ok) g_player->ResetPhysics();
		return ok ? 1 : 0;
	}

	EMSCRIPTEN_KEEPALIVE void dt_unload()
	{
		if (g_player) g_player->UnloadPV();
	}

	EMSCRIPTEN_KEEPALIVE void dt_resize(int width, int height)
	{
		if (g_player) g_player->Resize(width, height);
		if (g_backend2D) g_backend2D->SetViewport(width, height);
	}

	EMSCRIPTEN_KEEPALIVE void dt_render(double songTime, int width, int height)
	{
		if (!g_player || !g_player->IsLoaded()) return;
		emscripten_webgl_make_context_current(g_context);
		g_player->RenderAtSongTime(songTime, width, height);
		if (g_backend2D) g_backend2D->SetViewport(width, height);
	}

	static std::vector<Comfy::Diva3D::ModuleOverride> g_moduleOverrides(6);
	EMSCRIPTEN_KEEPALIVE void dt_set_module(int performer, const char* chara, int cosTableId)
	{
		if (performer < 0 || performer >= 6) return;
		auto& m = g_moduleOverrides[performer];
		m.chara = chara ? chara : "";
		m.cosId = (m.chara.empty() || cosTableId < 0) ? -1 : cosTableId + 1;
		if (g_player) g_player->SetModuleOverrides(g_moduleOverrides);
	}
	EMSCRIPTEN_KEEPALIVE void dt_set_pv_branch(int branch)
	{
		if (g_player) g_player->SetPvBranch(branch);
	}

	EMSCRIPTEN_KEEPALIVE int dt_warmup(int width, int height)
	{
		if (!g_player || !g_player->IsLoaded()) return 0;
		emscripten_webgl_make_context_current(g_context);
		const auto times = g_player->WarmUpTimes();
		for (const auto& t : times)
		{
			g_player->SetPvBranch(t.second == 1 ? 1 : 2);
			g_player->RenderAtSongTime(t.first, width, height);
		}
		g_player->SetPvBranch(2);
		g_player->ResetPhysics();
		return static_cast<int>(times.size());
	}

	EMSCRIPTEN_KEEPALIVE void dt_reset_physics()
	{
		if (g_player) g_player->ResetPhysics();
	}

	EMSCRIPTEN_KEEPALIVE const char* dt_error() { return g_error.c_str(); }
	EMSCRIPTEN_KEEPALIVE float dt_fps() { return g_player ? g_player->AverageFps() : 0.0f; }
	EMSCRIPTEN_KEEPALIVE float dt_frame_ms() { return g_player ? g_player->AverageFrameMs() : 0.0f; }
	EMSCRIPTEN_KEEPALIVE int dt_draw_count() { return g_player ? g_player->LastDrawCount() : 0; }
}

int main()
{
	emscripten_exit_with_live_runtime();
	return 0;
}
