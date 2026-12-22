#include "stdafx.h"

// XR_MENU_DIAG_ONCE: gate per-frame menu diagnostics to first N frames per call site (Unity-safe).
#ifndef XR_MENU_DIAG_BUDGET
#define XR_MENU_DIAG_BUDGET 5
#endif
#ifndef XR_MENU_DIAG_ONCE
#define XR_MENU_DIAG_ONCE(...)                     \
    do {                                           \
        static int xr_menu_diag_budget_local = XR_MENU_DIAG_BUDGET; \
        if (xr_menu_diag_budget_local > 0) {       \
            --xr_menu_diag_budget_local;           \
            Msg(__VA_ARGS__);                      \
        }                                          \
    } while (0)
#endif

// Temporary diagnostics for GL menu rendering
#define GL_MENU_DIAG 1

namespace xray::render::RENDER_NAMESPACE
{
void CRenderTarget::u_setrt(CBackend& cmd_list, const ref_rt& _1, const ref_rt& _2, const ref_rt& _3, const ref_rt& _zb)
{
    dwWidth[cmd_list.context_id] = 0;
    dwHeight[cmd_list.context_id] = 0;

    GLenum buffers[3] = {GL_NONE, GL_NONE, GL_NONE};

    cmd_list.set_FB(HW.pFB);

#if GL_MENU_DIAG
    GLint fbo_before = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo_before);
    XR_MENU_DIAG_ONCE("[GL_MENU_DIAG] u_setrt(rt,rt,rt,zb) ENTRY: req_w=%u req_h=%u color0=%s color1=%s color2=%s depth=%s FBO_before=%u",
        dwWidth[cmd_list.context_id], dwHeight[cmd_list.context_id],
        _1 ? "valid" : "NULL", _2 ? "valid" : "NULL", _3 ? "valid" : "NULL",
        _zb ? "valid" : "NULL", fbo_before);
#endif

    if (_1)
    {
        dwWidth[cmd_list.context_id]  = _1->dwWidth;
        dwHeight[cmd_list.context_id] = _1->dwHeight;

        buffers[0] = GL_COLOR_ATTACHMENT0;
        cmd_list.set_RT(_1->pRT, 0);
    }
    else
    {
        cmd_list.set_RT(GL_NONE, 0);
    }

    if (_2)
    {
        if (dwWidth[cmd_list.context_id] && dwHeight[cmd_list.context_id])
        {
            VERIFY(_2->dwWidth  == dwWidth[cmd_list.context_id]);
            VERIFY(_2->dwHeight == dwHeight[cmd_list.context_id]);
        }
        else
        {
            dwWidth[cmd_list.context_id]  = _2->dwWidth;
            dwHeight[cmd_list.context_id] = _2->dwHeight;
        }

        buffers[1] = GL_COLOR_ATTACHMENT1;
        cmd_list.set_RT(_2->pRT, 1);
    }
    else
    {
        cmd_list.set_RT(GL_NONE, 1);
    }

    if (_3)
    {
        if (dwWidth[cmd_list.context_id] && dwHeight[cmd_list.context_id])
        {
            VERIFY(_2->dwWidth  == dwWidth[cmd_list.context_id]);
            VERIFY(_2->dwHeight == dwHeight[cmd_list.context_id]);
        }
        else
        {
            dwWidth[cmd_list.context_id]  = _3->dwWidth;
            dwHeight[cmd_list.context_id] = _3->dwHeight;
        }

        buffers[2] = GL_COLOR_ATTACHMENT2;
        cmd_list.set_RT(_3->pRT, 2);
    }
    else
    {
        cmd_list.set_RT(GL_NONE, 2);
    }

    if (_zb)
    {
        if (dwWidth[cmd_list.context_id] && dwHeight[cmd_list.context_id])
        {
            VERIFY(_zb->dwWidth  == dwWidth[cmd_list.context_id]);
            VERIFY(_zb->dwHeight == dwHeight[cmd_list.context_id]);
        }
        else
        {
            dwWidth[cmd_list.context_id]  = _zb->dwWidth;
            dwHeight[cmd_list.context_id] = _zb->dwHeight;
        }

        cmd_list.set_ZB(_zb->pZRT);
    }
    else
    {
        cmd_list.set_ZB(GL_NONE);
    }

    VERIFY(dwWidth  != 0);
    VERIFY(dwHeight != 0);

#ifdef XR_PLATFORM_WEB
    VERIFY(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
#else
    [[maybe_unused]] GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    VERIFY(status == GL_FRAMEBUFFER_COMPLETE);
#endif
    CHK_GL(glDrawBuffers(3, buffers));

#if GL_MENU_DIAG
    GLint fbo_after = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo_after);
    XR_MENU_DIAG_ONCE("[GL_MENU_DIAG] u_setrt(rt,rt,rt,zb) EXIT: FBO_after=%u status=0x%X (COMPLETE=0x%X)",
        fbo_after, status, GL_FRAMEBUFFER_COMPLETE);
#endif
}

void CRenderTarget::u_setrt(CBackend& cmd_list, const ref_rt& _1, const ref_rt& _2, const ref_rt& _zb)
{
    dwWidth[cmd_list.context_id]  = 0;
    dwHeight[cmd_list.context_id] = 0;

    GLenum buffers[3] = {GL_NONE, GL_NONE, GL_NONE};

    cmd_list.set_FB(HW.pFB);

#if GL_MENU_DIAG
    GLint fbo_before = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo_before);
    XR_MENU_DIAG_ONCE("[GL_MENU_DIAG] u_setrt(rt,rt,zb) ENTRY: req_w=%u req_h=%u color0=%s color1=%s depth=%s FBO_before=%u",
        dwWidth[cmd_list.context_id], dwHeight[cmd_list.context_id],
        _1 ? "valid" : "NULL", _2 ? "valid" : "NULL", _zb ? "valid" : "NULL", fbo_before);
#endif

    if (_1)
    {
        dwWidth[cmd_list.context_id]  = _1->dwWidth;
        dwHeight[cmd_list.context_id] = _1->dwHeight;

        buffers[0] = GL_COLOR_ATTACHMENT0;
        cmd_list.set_RT(_1->pRT, 0);
    }
    else
    {
        cmd_list.set_RT(GL_NONE, 0);
    }

    if (_2)
    {
        if (dwWidth[cmd_list.context_id] && dwHeight[cmd_list.context_id])
        {
            VERIFY(_2->dwWidth  == dwWidth[cmd_list.context_id]);
            VERIFY(_2->dwHeight == dwHeight[cmd_list.context_id]);
        }
        else
        {
            dwWidth[cmd_list.context_id]  = _2->dwWidth;
            dwHeight[cmd_list.context_id] = _2->dwHeight;
        }

        buffers[1] = GL_COLOR_ATTACHMENT1;
        cmd_list.set_RT(_2->pRT, 1);
    }
    else
    {
        cmd_list.set_RT(GL_NONE, 1);
    }

    if (_zb)
    {
        if (dwWidth[cmd_list.context_id] && dwHeight[cmd_list.context_id])
        {
            VERIFY(_zb->dwWidth  == dwWidth[cmd_list.context_id]);
            VERIFY(_zb->dwHeight == dwHeight[cmd_list.context_id]);
        }
        else
        {
            dwWidth[cmd_list.context_id]  = _zb->dwWidth;
            dwHeight[cmd_list.context_id] = _zb->dwHeight;
        }

        cmd_list.set_ZB(_zb->pZRT);
    }
    else
    {
        cmd_list.set_ZB(GL_NONE);
    }

    VERIFY(dwWidth[cmd_list.context_id]  != 0);
    VERIFY(dwHeight[cmd_list.context_id] != 0);

#ifdef XR_PLATFORM_WEB
    VERIFY(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
#else
    [[maybe_unused]] GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    VERIFY(status == GL_FRAMEBUFFER_COMPLETE);
#endif
    CHK_GL(glDrawBuffers(2, buffers));

#if GL_MENU_DIAG
    GLint fbo_after = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo_after);
    XR_MENU_DIAG_ONCE("[GL_MENU_DIAG] u_setrt(rt,rt,zb) EXIT: FBO_after=%u status=0x%X (COMPLETE=0x%X)",
        fbo_after, status, GL_FRAMEBUFFER_COMPLETE);
#endif
}

void CRenderTarget::u_setrt(CBackend& cmd_list, u32 W, u32 H, GLuint _1, GLuint _2, GLuint _3, GLuint zb)
{
    VERIFY(W != 0);
    VERIFY(H != 0);

    dwWidth[cmd_list.context_id]  = W;
    dwHeight[cmd_list.context_id] = H;

    const GLenum buffers[3] = {
        (GLenum)(_1 ? GL_COLOR_ATTACHMENT0 : GL_NONE),
        (GLenum)(_2 ? GL_COLOR_ATTACHMENT1 : GL_NONE),
        (GLenum)(_3 ? GL_COLOR_ATTACHMENT2 : GL_NONE)
    };

    cmd_list.set_FB(HW.pFB);

#if GL_MENU_DIAG
    GLint fbo_before = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo_before);
    XR_MENU_DIAG_ONCE("[GL_MENU_DIAG] u_setrt(W,H,GLuints) ENTRY: W=%u H=%u RT0=%u RT1=%u RT2=%u ZB=%u FBO_before=%u",
        W, H, _1, _2, _3, zb, fbo_before);
#endif

    cmd_list.set_RT(_1, 0);
    cmd_list.set_RT(_2, 1);
    cmd_list.set_RT(_3, 2);
    cmd_list.set_ZB(zb);

#ifdef XR_PLATFORM_WEB
    VERIFY(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
#else
    [[maybe_unused]] GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    VERIFY(status == GL_FRAMEBUFFER_COMPLETE);
#endif
    CHK_GL(glDrawBuffers(3, buffers));

#if GL_MENU_DIAG
    GLint fbo_after = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo_after);
    XR_MENU_DIAG_ONCE("[GL_MENU_DIAG] u_setrt(W,H,GLuints) EXIT: FBO_after=%u status=0x%X (COMPLETE=0x%X)",
        fbo_after, status, GL_FRAMEBUFFER_COMPLETE);
#endif
}
} // namespace xray::render::RENDER_NAMESPACE
