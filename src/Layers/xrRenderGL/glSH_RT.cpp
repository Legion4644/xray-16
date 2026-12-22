#include "stdafx.h"

#if defined(XRAY_PIXELREAD_DEBUG)
// declaracoes em escopo GLOBAL (as definitions estao no EOF, tambem globais)
void pixelread_register(const char*, unsigned int);
void pixelread_dump_precombine(unsigned int, int, int);
void pixelread_dump_postcombine(unsigned int, int, int);
#endif
#pragma hdrstop

#include <array>
#include <string>

#include "../xrRender/ResourceManager.h"
#include "glTextureUtils.h"

namespace xray::render::RENDER_NAMESPACE
{
CRT::~CRT()
{
    destroy();

    // release external reference
    RImplementation.Resources->_DeleteRT(this);
}

void CRT::set_slice_read(int slice) {}
void CRT::set_slice_write(u32 context_id, int slice) {}

void CRT::create(LPCSTR Name, u32 w, u32 h, D3DFORMAT f, u32 SampleCount /*= 1*/, u32 slices_num /*=1*/, Flags32 /*flags = {}*/)
{
    if (pRT) return;

    R_ASSERT(Name && Name[0] && w && h);
    _order = CPU::QPC(); //Device.GetTimerGlobal()->GetElapsed_clk();

    //HRESULT		_hr;

    dwWidth = w;
    dwHeight = h;
    fmt = f;
    sampleCount = SampleCount;

    // Get caps
    GLint max_width, max_height;
#if defined(XR_PLATFORM_APPLE) || defined(XR_PLATFORM_WEB) // GLES 3.0 has no GL_MAX_FRAMEBUFFER_WIDTH either
    // https://developer.apple.com/library/archive/documentation/GraphicsImaging/Conceptual/OpenGL-MacProgGuide/opengl_offscreen/opengl_offscreen.html
    CHK_GL(glGetIntegerv(GL_MAX_TEXTURE_SIZE, &max_width));
    max_height = max_width;
 #else
    CHK_GL(glGetIntegerv(GL_MAX_FRAMEBUFFER_WIDTH, &max_width));
    CHK_GL(glGetIntegerv(GL_MAX_FRAMEBUFFER_HEIGHT, &max_height));
 #endif

    // Check width-and-height of render target surface
    // XXX: While seemingly silly, assert w/h are positive?
    if (w > u32(max_width)) return;
    if (h > u32(max_height)) return;

    RImplementation.Resources->Evict();

    target = (SampleCount > 1) ? GL_TEXTURE_2D_MULTISAMPLE : GL_TEXTURE_2D;
    const texture_upload_unit uploadUnit(target);
    glGenTextures(1, &pRT);
    CHK_GL(glBindTexture(target, pRT));
    if (SampleCount > 1)
        CHK_GL(glTexImage2DMultisample(GL_TEXTURE_2D_MULTISAMPLE, SampleCount, glTextureUtils::ConvertTextureFormat(fmt), w,
        h, GL_FALSE));
    else
        CHK_GL(glTexStorage2D(GL_TEXTURE_2D, 1, glTextureUtils::ConvertTextureFormat(fmt), w, h));

    // Track top 10 render target allocations (GLES only)
#if defined(XR_PLATFORM_GLES)
    {
        static std::array<std::pair<std::string, size_t>, 10> s_top_rt_allocations{};
        // Estimate size: w * h * 4 bytes (RGBA8) * sample count
        size_t rt_size = static_cast<size_t>(w) * h * 4 * std::max<u32>(1, SampleCount);
        std::string name(Name);
        for (auto& entry : s_top_rt_allocations)
        {
            if (rt_size > entry.second)
            {
                entry = {name, rt_size};
                break;
            }
        }
        
        static int s_rt_log_counter = 0;
        if (++s_rt_log_counter % 20 == 0)
        {
            Msg("* [GLES-TOP10-RT] Top 10 render target allocations:");
            int rank = 1;
            for (const auto& entry : s_top_rt_allocations)
            {
                if (entry.second > 0)
                    Msg("  %d. %s - %zu KB", rank++, entry.first.c_str(), entry.second / 1024);
            }
        }
    }
#endif

    pTexture = RImplementation.Resources->_CreateTexture(Name);
    pTexture->surface_set(target, pRT);
#if defined(XRAY_PIXELREAD_DEBUG)
    ::pixelread_register(Name, pRT);
#endif
    pTexture->size_set(w, h);

    // OpenGL doesn't differentiate between color and depth targets
    pZRT = pRT;
}

void CRT::destroy()
{
    if (pTexture._get())
    {
        pTexture->surface_set(target, 0);
        pTexture = nullptr;
    }
    CHK_GL(glDeleteTextures(1, &pRT));
}

void CRT::reset_begin()
{
    destroy();
}

void CRT::reset_end()
{
    create(cName.c_str(), dwWidth, dwHeight, fmt, sampleCount, { dwFlags });
}

void CRT::resolve_into(CRT& destination) const
{
    glReadBuffer(GL_COLOR_ATTACHMENT0);
#if !defined(XR_PLATFORM_WEB) && !defined(XR_PLATFORM_GLES) // glDrawBuffers below covers it; glDrawBuffer does not exist in GLES
    glDrawBuffer(GL_COLOR_ATTACHMENT1);
#endif

    constexpr GLenum buffers[] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
    RCache.set_RT(pRT, 0);
    RCache.set_RT(destination.pRT, 1);

#ifdef XR_PLATFORM_WEB
    VERIFY(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
#else
    [[maybe_unused]] GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    VERIFY(status == GL_FRAMEBUFFER_COMPLETE);
#endif
    CHK_GL(glDrawBuffers(std::size(buffers), buffers));

    CHK_GL(glBlitFramebuffer(0, 0, dwWidth, dwHeight, 0, 0, destination.dwWidth, destination.dwHeight,
        GL_COLOR_BUFFER_BIT, GL_NEAREST));
}

#ifdef XR_PLATFORM_WEB
void CRT::copy_into(CRT& destination) const
{
    RCache.set_RT(pRT, 0);
    RCache.set_RT(0, 1);
    RCache.set_RT(0, 2);
    CHK_GL(glReadBuffer(GL_COLOR_ATTACHMENT0));

    const texture_upload_unit uploadUnit(GL_TEXTURE_2D);
    CHK_GL(glBindTexture(GL_TEXTURE_2D, destination.pRT));
    CHK_GL(glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, dwWidth, dwHeight));
}
#endif

void resptrcode_crt::create(LPCSTR Name, u32 w, u32 h, D3DFORMAT f, u32 SampleCount /*= 1*/, u32 slices_num /*=1*/, Flags32 flags /*= {}*/)
{
    _set(RImplementation.Resources->_CreateRT(Name, w, h, f, SampleCount, 1, flags));
}
} // namespace xray::render::RENDER_NAMESPACE

// ===== PIXELREAD HARNESS (debug-only; ausente em release por macro) =====
// Definicoes em escopo GLOBAL (fora do namespace), casando as fwd-decls do topo.
// 315: medidor corrigido: glGetError, direct_float/direct_half/direct_byte, copy_rgba8 fallback, NOT_REGISTERED.
#if defined(XRAY_PIXELREAD_DEBUG)
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <cmath>

namespace {
    struct PRSlot { const char* name; unsigned int tex; };
    static PRSlot g_pr_slots[3] = {
        { "$user$position", 0u },
        { "$user$normal",   0u },
        { "$user$accum",    0u },
    };

    static bool g_pr_checked = false, g_pr_on = false, g_pr_do = false;
    static unsigned int g_pr_frame = 0;

    static unsigned char g_pr_bbuf[96 * 96 * 4];
    static float         g_pr_fbuf[96 * 96 * 4];
    static uint16_t      g_pr_hbuf[96 * 96 * 4];

    static void pr_clear_errors() {
        GLenum e = 0;
        do { e = glGetError(); } while (e != 0);
    }

    static float pr_half_to_float(uint16_t h) {
        uint32_t sign = (static_cast<uint32_t>(h & 0x8000u)) << 16;
        uint32_t exp  = (static_cast<uint32_t>(h) >> 10) & 0x1Fu;
        uint32_t mant = static_cast<uint32_t>(h & 0x03FFu);
        uint32_t f = 0;

        if (exp == 0) {
            if (mant == 0) {
                f = sign;
            } else {
                exp = 127u - 15u + 1u;
                while ((mant & 0x0400u) == 0) {
                    mant <<= 1;
                    --exp;
                }
                mant &= 0x03FFu;
                f = sign | (exp << 23) | (mant << 13);
            }
        } else if (exp == 0x1Fu) {
            f = sign | 0x7F800000u | (mant << 13);
        } else {
            f = sign | ((exp + 127u - 15u) << 23) | (mant << 13);
        }

        float out = 0.0f;
        std::memcpy(&out, &f, sizeof(out));
        return out;
    }

    static unsigned char pr_clamp_byte(float v) {
        if (v <= 0.0f) return 0;
        if (v >= 1.0f) return 255;
        return static_cast<unsigned char>(v * 255.0f + 0.5f);
    }

    static void pr_emit_rgba_float(const char* pose, const char* alvo, unsigned int tex,
                                   const char* mode, int rw, int rh, const float* rgba) {
        const int total = rw * rh;
        float lmin = 1e9f, lmax = -1e9f, lsum = 0.0f;
        float rmin = 1e9f, rmax = -1e9f;
        float gmin = 1e9f, gmax = -1e9f;
        float bmin = 1e9f, bmax = -1e9f;
        int near = 0;

        for (int i = 0; i < total; ++i) {
            float r = rgba[i * 4 + 0];
            float g = rgba[i * 4 + 1];
            float b = rgba[i * 4 + 2];
            float lum = 0.299f * r + 0.587f * g + 0.114f * b;

            if (lum < lmin) lmin = lum;
            if (lum > lmax) lmax = lum;
            lsum += lum;
            if (std::fabs(lum) < 0.02f) ++near;

            if (r < rmin) rmin = r; if (r > rmax) rmax = r;
            if (g < gmin) gmin = g; if (g > gmax) gmax = g;
            if (b < bmin) bmin = b; if (b > bmax) bmax = b;
        }

        Msg("PIXELREAD pose=%s alvo=%s tex=%u mode=%s lum[min=%.3f max=%.3f mean=%.3f] nearblack=%.1f%% rgb[min=%.3f/%.3f/%.3f max=%.3f/%.3f/%.3f] readerr=0x0",
            pose, alvo, tex, mode, lmin, lmax, lsum / static_cast<float>(total),
            100.0f * static_cast<float>(near) / static_cast<float>(total),
            rmin, gmin, bmin, rmax, gmax, bmax);

        char path[256];
        std::snprintf(path, sizeof(path), "/storage/emulated/0/XRay/pr_%s_%s.ppm", pose, alvo);
        FILE* o = std::fopen(path, "wb");
        if (o) {
            std::fprintf(o, "P6\n%d %d\n255\n", rw, rh);
            for (int i = 0; i < total; ++i) {
                std::fputc(pr_clamp_byte(rgba[i * 4 + 0]), o);
                std::fputc(pr_clamp_byte(rgba[i * 4 + 1]), o);
                std::fputc(pr_clamp_byte(rgba[i * 4 + 2]), o);
            }
            std::fclose(o);
        }
    }

    static void pr_emit_rgba_half(const char* pose, const char* alvo, unsigned int tex,
                                  const char* mode, int rw, int rh, const uint16_t* rgba) {
        const int total = rw * rh;
        float lmin = 1e9f, lmax = -1e9f, lsum = 0.0f;
        float rmin = 1e9f, rmax = -1e9f;
        float gmin = 1e9f, gmax = -1e9f;
        float bmin = 1e9f, bmax = -1e9f;
        int near = 0;

        for (int i = 0; i < total; ++i) {
            float r = pr_half_to_float(rgba[i * 4 + 0]);
            float g = pr_half_to_float(rgba[i * 4 + 1]);
            float b = pr_half_to_float(rgba[i * 4 + 2]);
            float lum = 0.299f * r + 0.587f * g + 0.114f * b;

            if (lum < lmin) lmin = lum;
            if (lum > lmax) lmax = lum;
            lsum += lum;
            if (std::fabs(lum) < 0.02f) ++near;

            if (r < rmin) rmin = r; if (r > rmax) rmax = r;
            if (g < gmin) gmin = g; if (g > gmax) gmax = g;
            if (b < bmin) bmin = b; if (b > bmax) bmax = b;
        }

        Msg("PIXELREAD pose=%s alvo=%s tex=%u mode=%s lum[min=%.3f max=%.3f mean=%.3f] nearblack=%.1f%% rgb[min=%.3f/%.3f/%.3f max=%.3f/%.3f/%.3f] readerr=0x0",
            pose, alvo, tex, mode, lmin, lmax, lsum / static_cast<float>(total),
            100.0f * static_cast<float>(near) / static_cast<float>(total),
            rmin, gmin, bmin, rmax, gmax, bmax);

        char path[256];
        std::snprintf(path, sizeof(path), "/storage/emulated/0/XRay/pr_%s_%s.ppm", pose, alvo);
        FILE* o = std::fopen(path, "wb");
        if (o) {
            std::fprintf(o, "P6\n%d %d\n255\n", rw, rh);
            for (int i = 0; i < total; ++i) {
                std::fputc(pr_clamp_byte(pr_half_to_float(rgba[i * 4 + 0])), o);
                std::fputc(pr_clamp_byte(pr_half_to_float(rgba[i * 4 + 1])), o);
                std::fputc(pr_clamp_byte(pr_half_to_float(rgba[i * 4 + 2])), o);
            }
            std::fclose(o);
        }
    }

    static void pr_emit_rgba_byte(const char* pose, const char* alvo, unsigned int tex,
                                  const char* mode, int rw, int rh, const unsigned char* rgba) {
        const int total = rw * rh;
        float lmin = 1e9f, lmax = -1e9f, lsum = 0.0f;
        float rmin = 1e9f, rmax = -1e9f;
        float gmin = 1e9f, gmax = -1e9f;
        float bmin = 1e9f, bmax = -1e9f;
        int near = 0;

        for (int i = 0; i < total; ++i) {
            float r = static_cast<float>(rgba[i * 4 + 0]) / 255.0f;
            float g = static_cast<float>(rgba[i * 4 + 1]) / 255.0f;
            float b = static_cast<float>(rgba[i * 4 + 2]) / 255.0f;
            float lum = 0.299f * r + 0.587f * g + 0.114f * b;

            if (lum < lmin) lmin = lum;
            if (lum > lmax) lmax = lum;
            lsum += lum;
            if (std::fabs(lum) < 0.02f) ++near;

            if (r < rmin) rmin = r; if (r > rmax) rmax = r;
            if (g < gmin) gmin = g; if (g > gmax) gmax = g;
            if (b < bmin) bmin = b; if (b > bmax) bmax = b;
        }

        Msg("PIXELREAD pose=%s alvo=%s tex=%u mode=%s lum[min=%.3f max=%.3f mean=%.3f] nearblack=%.1f%% rgb[min=%.3f/%.3f/%.3f max=%.3f/%.3f/%.3f] readerr=0x0",
            pose, alvo, tex, mode, lmin, lmax, lsum / static_cast<float>(total),
            100.0f * static_cast<float>(near) / static_cast<float>(total),
            rmin, gmin, bmin, rmax, gmax, bmax);

        char path[256];
        std::snprintf(path, sizeof(path), "/storage/emulated/0/XRay/pr_%s_%s.ppm", pose, alvo);
        FILE* o = std::fopen(path, "wb");
        if (o) {
            std::fprintf(o, "P6\n%d %d\n255\n", rw, rh);
            for (int i = 0; i < total; ++i) {
                std::fputc(rgba[i * 4 + 0], o);
                std::fputc(rgba[i * 4 + 1], o);
                std::fputc(rgba[i * 4 + 2], o);
            }
            std::fclose(o);
        }
    }

    static void pr_ensure() {
        if (!g_pr_checked) {
            g_pr_checked = true;
            FILE* f = std::fopen("/storage/emulated/0/XRay/enable_pixelread.txt", "rb");
            g_pr_on = (f != nullptr);
            if (f) std::fclose(f);
        }
    }

    static const char* pr_pose() {
        static char tag[8] = "none";
        FILE* f = std::fopen("/storage/emulated/0/XRay/pixelread_tag.txt", "rb");
        if (f) {
            if (std::fscanf(f, "%7s", tag) != 1) std::strcpy(tag, "none");
            std::fclose(f);
        }
        return tag;
    }

    static unsigned int pr_find(const char* n) {
        for (auto& s : g_pr_slots) {
            if (s.name && std::strcmp(s.name, n) == 0) return s.tex;
        }
        return 0u;
    }

    static void pr_read(const char* pose, const char* alvo, unsigned int tex, int w, int h, bool screen) {
        int cx = (w > 96 ? w / 2 - 48 : 0);
        int cy = (h > 96 ? h / 2 - 48 : 0);
        int rw = (w > 96 ? 96 : w);
        int rh = (h > 96 ? 96 : h);
        if (rw <= 0 || rh <= 0) return;

        GLuint prev_draw = 0, prev_read = 0, prev_tex = 0;
        GLint prev_active = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, reinterpret_cast<GLint*>(&prev_draw));
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,  reinterpret_cast<GLint*>(&prev_read));
        glGetIntegerv(GL_TEXTURE_BINDING_2D,        reinterpret_cast<GLint*>(&prev_tex));
        glGetIntegerv(GL_ACTIVE_TEXTURE, &prev_active);

        GLuint srcFbo = 0;
        GLuint tmpTex = 0;
        GLuint tmpFbo = 0;
        bool done = false;
        GLenum last_err = 0;

        do {
            if (screen) {
                glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
                pr_clear_errors();
                glReadPixels(cx, cy, rw, rh, GL_RGBA, GL_UNSIGNED_BYTE, g_pr_bbuf);
                last_err = glGetError();
                if (last_err == 0) {
                    pr_emit_rgba_byte(pose, alvo, 0u, "direct_byte_screen", rw, rh, g_pr_bbuf);
                    done = true;
                }
                break;
            }

            if (tex == 0u) {
                Msg("PIXELREAD pose=%s alvo=%s NOT_REGISTERED", pose, alvo);
                done = true;
                break;
            }

            glGenFramebuffers(1, &srcFbo);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, srcFbo);
            glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);

            if (glCheckFramebufferStatus(GL_READ_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
                Msg("PIXELREAD pose=%s alvo=%s tex=%u FBOSTATUS_FAIL", pose, alvo, tex);
                done = true;
                break;
            }

            // 1) direct float
            pr_clear_errors();
            glReadPixels(cx, cy, rw, rh, GL_RGBA, GL_FLOAT, g_pr_fbuf);
            last_err = glGetError();
            if (last_err == 0) {
                pr_emit_rgba_float(pose, alvo, tex, "direct_float", rw, rh, g_pr_fbuf);
                done = true;
                break;
            }

            // 2) direct half float
            pr_clear_errors();
            glReadPixels(cx, cy, rw, rh, GL_RGBA, GL_HALF_FLOAT, g_pr_hbuf);
            last_err = glGetError();
            if (last_err == 0) {
                pr_emit_rgba_half(pose, alvo, tex, "direct_half", rw, rh, g_pr_hbuf);
                done = true;
                break;
            }

            // 3) direct byte (valid for RGBA8 RTs)
            pr_clear_errors();
            glReadPixels(cx, cy, rw, rh, GL_RGBA, GL_UNSIGNED_BYTE, g_pr_bbuf);
            last_err = glGetError();
            if (last_err == 0) {
                pr_emit_rgba_byte(pose, alvo, tex, "direct_byte", rw, rh, g_pr_bbuf);
                done = true;
                break;
            }

            // 4) fallback: copy region to temporary RGBA8 texture, then read bytes.
            glGenTextures(1, &tmpTex);
            glBindTexture(GL_TEXTURE_2D, tmpTex);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, rw, rh, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glBindTexture(GL_TEXTURE_2D, 0);

            glGenFramebuffers(1, &tmpFbo);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, tmpFbo);
            glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tmpTex, 0);

            glBindFramebuffer(GL_READ_FRAMEBUFFER, srcFbo);
            glBindTexture(GL_TEXTURE_2D, tmpTex);
            glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, cx, cy, rw, rh);
            last_err = glGetError();

            if (last_err == 0) {
                glBindFramebuffer(GL_READ_FRAMEBUFFER, tmpFbo);
                pr_clear_errors();
                glReadPixels(0, 0, rw, rh, GL_RGBA, GL_UNSIGNED_BYTE, g_pr_bbuf);
                last_err = glGetError();
                if (last_err == 0) {
                    pr_emit_rgba_byte(pose, alvo, tex, "copy_rgba8", rw, rh, g_pr_bbuf);
                    done = true;
                }
            }

            glBindTexture(GL_TEXTURE_2D, 0);
        } while (0);

        if (!done) {
            Msg("PIXELREAD pose=%s alvo=%s tex=%u mode=failed readerr=0x%x",
                pose, alvo, tex, static_cast<unsigned int>(last_err));
        }

        if (srcFbo) glDeleteFramebuffers(1, &srcFbo);
        if (tmpFbo) glDeleteFramebuffers(1, &tmpFbo);
        if (tmpTex) glDeleteTextures(1, &tmpTex);

        glBindFramebuffer(GL_READ_FRAMEBUFFER, prev_read);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, prev_draw);
        glBindTexture(GL_TEXTURE_2D, prev_tex);
        glActiveTexture(static_cast<GLenum>(prev_active));
    }
} // namespace

void pixelread_register(const char* name, unsigned int tex) {
    if (!name) return;
    for (auto& s : g_pr_slots) {
        if (s.name && std::strcmp(s.name, name) == 0) {
            s.tex = tex;
            return;
        }
    }
}

void pixelread_dump_precombine(unsigned int base_rt, int w, int h) {
    pr_ensure();
    if (!g_pr_on) { g_pr_do = false; return; }
    if (++g_pr_frame % 30 != 0) { g_pr_do = false; return; }
    g_pr_do = true;

    const char* pose = pr_pose();
    pr_read(pose, "accum",    pr_find("$user$accum"),    w, h, false);
    pr_read(pose, "pos",      pr_find("$user$position"), w, h, false);
    pr_read(pose, "norm",     pr_find("$user$normal"),   w, h, false);
    pr_read(pose, "base_pre", base_rt,                  w, h, false);
}

void pixelread_dump_postcombine(unsigned int base_rt, int w, int h) {
    pr_ensure();
    if (!g_pr_on || !g_pr_do) return;
    g_pr_do = false;

    const char* pose = pr_pose();
    pr_read(pose, "base_post", base_rt, w, h, false);
    pr_read(pose, "screen",    0u,      w, h, true);
}
#endif // XRAY_PIXELREAD_DEBUG
// ===== END PIXELREAD HARNESS ===== =====
