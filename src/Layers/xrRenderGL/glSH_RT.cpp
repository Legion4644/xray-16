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
#if defined(XRAY_PIXELREAD_DEBUG)
#include <cstdio>
#include <cstring>
namespace {
    struct PRSlot { const char* name; unsigned int tex; };
    static PRSlot g_pr_slots[3] = {
        { "$user$position", 0u },
        { "$user$normal",   0u },
        { "$user$accum",    0u },
    };
    static bool g_pr_checked = false, g_pr_on = false, g_pr_do = false;
    static unsigned int g_pr_frame = 0;
    static unsigned char g_pr_buf[96 * 96 * 4];

    static void pr_ensure() {
        if (!g_pr_checked) {
            g_pr_checked = true;
            FILE* f = fopen("/storage/emulated/0/XRay/enable_pixelread.txt", "rb");
            g_pr_on = (f != nullptr);
            if (f) fclose(f);
        }
    }
    static const char* pr_pose() {
        static char tag[8] = "none";
        FILE* f = fopen("/storage/emulated/0/XRay/pixelread_tag.txt", "rb");
        if (f) { if (fscanf(f, "%7s", tag) != 1) std::strcpy(tag, "none"); fclose(f); }
        return tag;
    }
    static unsigned int pr_find(const char* n) {
        for (auto& s : g_pr_slots) if (s.name && std::strcmp(s.name, n) == 0) return s.tex;
        return 0u;
    }
    static void pr_read(const char* pose, const char* alvo, unsigned int tex, int w, int h, bool screen) {
        int cx = (w > 96 ? w / 2 - 48 : 0);
        int cy = (h > 96 ? h / 2 - 48 : 0);
        int rw = (w > 96 ? 96 : w), rh = (h > 96 ? 96 : h);
        if (rw <= 0 || rh <= 0) return;

        bool ok = false;
        GLuint prev_draw = 0, prev_read = 0, prev_tex = 0, fbo = 0;
        GLint prev_active = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, reinterpret_cast<GLint*>(&prev_draw));
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,  reinterpret_cast<GLint*>(&prev_read));
        glGetIntegerv(GL_TEXTURE_BINDING_2D,        reinterpret_cast<GLint*>(&prev_tex));
        glGetIntegerv(GL_ACTIVE_TEXTURE, &prev_active);

        do {
            if (screen) {
                glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
            } else {
                if (tex == 0u) { Msg("PIXELREAD pose=%s alvo=%s MISSING_TEX", pose, alvo); break; }
                glGenFramebuffers(1, &fbo);
                glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
                glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
            }
            if (glCheckFramebufferStatus(GL_READ_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) {
                glReadPixels(cx, cy, rw, rh, GL_RGBA, GL_UNSIGNED_BYTE, g_pr_buf);
                ok = true;
            } else {
                Msg("PIXELREAD pose=%s alvo=%s tex=%u FBOSTATUS_FAIL", pose, alvo, tex);
            }
        } while (0);

        if (ok) {
            float lmin = 1e9f, lmax = -1e9f, lsum = 0.f; int near = 0;
            const int total = rw * rh;
            for (int i = 0; i < total; ++i) {
                float r = g_pr_buf[i*4+0], g = g_pr_buf[i*4+1], b = g_pr_buf[i*4+2];
                float lum = (0.299f*r + 0.587f*g + 0.114f*b) / 255.f;
                if (lum < lmin) lmin = lum;
                if (lum > lmax) lmax = lum;
                lsum += lum;
                if (lum < 0.02f) ++near;
            }
            Msg("PIXELREAD pose=%s alvo=%s tex=%u lum[min=%.3f max=%.3f mean=%.3f] nearblack=%.1f%%",
                pose, alvo, tex, lmin, lmax, lsum/total, 100.f*near/total);
            char path[256];
            std::snprintf(path, sizeof(path), "/storage/emulated/0/XRay/pr_%s_%s.ppm", pose, alvo);
            FILE* o = fopen(path, "wb");
            if (o) {
                std::fprintf(o, "P6\n%d %d\n255\n", rw, rh);
                for (int i = 0; i < total; ++i) {
                    fputc(g_pr_buf[i*4+0], o); fputc(g_pr_buf[i*4+1], o); fputc(g_pr_buf[i*4+2], o);
                }
                fclose(o);
            }
        }

        glBindFramebuffer(GL_READ_FRAMEBUFFER, prev_read);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, prev_draw);
        glBindTexture(GL_TEXTURE_2D, prev_tex);
        glActiveTexture(static_cast<GLenum>(prev_active));
        if (fbo) glDeleteFramebuffers(1, &fbo);
    }
} // namespace

void pixelread_register(const char* name, unsigned int tex) {
    if (!name) return;
    for (auto& s : g_pr_slots) if (s.name && std::strcmp(s.name, name) == 0) { s.tex = tex; return; }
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
// ===== END PIXELREAD HARNESS =====
