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

#if defined(XRAY_PIXELREAD_DEBUG)
extern void pixelread_dump_precombine(unsigned int, int, int);
extern void pixelread_dump_postcombine(unsigned int, int, int);
#endif

// Temporary diagnostics for GL menu rendering
#if defined(USE_OGL)
#   define GL_MENU_DIAG 1
#else
#   define GL_MENU_DIAG 0
#endif

#include "xrCore/Threading/TaskManager.hpp"

#include "xrEngine/IGame_Persistent.h"
#include "xrEngine/CustomHUD.h"
#include "xrEngine/xr_object.h"

#include "Layers/xrRender/FBasicVisual.h"

#include <chrono>

#ifndef XR_MENU_PHASE_PROBES
#   define XR_MENU_PHASE_PROBES 1
#endif

namespace xray::render::RENDER_NAMESPACE
{
void CRender::RenderMenu()
{
#if XR_MENU_PHASE_PROBES
    static bool s_menu_win_init = false;
    static std::chrono::steady_clock::time_point s_menu_win_start{};
    static u32 s_menu_frames = 0;
    static double s_menu_ui_sum = 0.0;
    static double s_menu_pp_sum = 0.0;
    static double s_menu_comp_sum = 0.0;
    static double s_menu_total_sum = 0.0;
    static u32 s_menu_calls_sum = 0;
    static u32 s_menu_verts_sum = 0;
    static u32 s_menu_tex_sum = 0;
    static u32 s_menu_rt_sum = 0;
    static u32 s_menu_state_sum = 0;
    const auto menu_t0 = std::chrono::steady_clock::now();
    const u32 menu_c0 = RCache.stat.render.calls;
    const u32 menu_v0 = RCache.stat.render.verts;
    const u32 menu_tb0 = RCache.stat.textures;
    const u32 menu_rt0 = RCache.stat.target_rt;
    const u32 menu_st0 = RCache.stat.states;
#endif
#if defined(USE_DX11)
    TracyD3D11Zone(HW.profiler_ctx, "render_menu");
#endif
    PIX_EVENT(render_menu);

    RCache.set_MenuDrawing(true);

#if GL_MENU_DIAG
    // --- RenderMenu entry diagnostics ---
    XR_MENU_DIAG_ONCE("[GL_MENU_DIAG] RenderMenu: START");
    XR_MENU_DIAG_ONCE("[GL_MENU_DIAG]   rt_Generic_0: %s (surf=%u)",
        Target->rt_Generic_0 ? "valid" : "NULL",
        Target->rt_Generic_0 ? Target->rt_Generic_0->pRT : 0);
    XR_MENU_DIAG_ONCE("[GL_MENU_DIAG]   rt_Generic_1: %s (surf=%u)",
        Target->rt_Generic_1 ? "valid" : "NULL",
        Target->rt_Generic_1 ? Target->rt_Generic_1->pRT : 0);
    XR_MENU_DIAG_ONCE("[GL_MENU_DIAG]   rt_Base_Depth: %s (surf=%u)",
        Target->rt_Base_Depth ? "valid" : "NULL",
        Target->rt_Base_Depth ? Target->rt_Base_Depth->pZRT : 0);
    XR_MENU_DIAG_ONCE("[GL_MENU_DIAG]   s_menu: %s",
        Target->s_menu ? "loaded" : "NULL");
    XR_MENU_DIAG_ONCE("[GL_MENU_DIAG]   g_menu: %s (vb_stride=%u)",
        Target->g_menu ? "created" : "NULL",
        Target->g_menu ? Target->g_menu->vb_stride : 0);
    XR_MENU_DIAG_ONCE("[GL_MENU_DIAG]   get_base_rt(): %u", Target->get_base_rt());
    XR_MENU_DIAG_ONCE("[GL_MENU_DIAG]   get_base_zb(): %u", Target->get_base_zb());
    XR_MENU_DIAG_ONCE("[GL_MENU_DIAG]   Device.dwWidth=%u, dwHeight=%u", Device.dwWidth, Device.dwHeight);
#endif

    //	Globals
    RCache.set_CullMode(CULL_CCW);
    RCache.set_Stencil(FALSE);
    RCache.set_ColorWriteEnable();

    // Main Render
    {
        Target->u_setrt(RCache, Target->rt_Generic_0, nullptr, nullptr, Target->rt_Base_Depth); // LDR RT
        g_pGamePersistent->OnRenderPPUI_main(); // PP-UI
    }
#if XR_MENU_PHASE_PROBES
    const auto menu_t1 = std::chrono::steady_clock::now();
#endif
#if GL_MENU_DIAG
    XR_MENU_DIAG_ONCE("[GL_MENU_DIAG] After Main Render u_setrt: FBO bound check in GL backend");
#endif
    // Distort
    {
        Target->u_setrt(RCache, Target->rt_Generic_1, nullptr, nullptr, Target->rt_Base_Depth); // Now RT is a distortion mask
        RCache.ClearRT(Target->rt_Generic_1, color_rgba(127, 127, 0, 127));
        g_pGamePersistent->OnRenderPPUI_PP(); // PP-UI
    }
#if XR_MENU_PHASE_PROBES
    const auto menu_t2 = std::chrono::steady_clock::now();
#endif
#if GL_MENU_DIAG
    XR_MENU_DIAG_ONCE("[GL_MENU_DIAG] After Distort u_setrt: FBO bound check in GL backend");
#endif

#if GL_MENU_DIAG
    XR_MENU_DIAG_ONCE("[GL_MENU_DIAG] Before Actual Display u_setrt(base_rt, base_zb)");
#endif

    // [GL_MENU_DIAG] Ensure g_menu is valid for GL (lazy fix after CRenderTarget construction)
#if defined(USE_OGL)
    Target->ensure_g_menu_valid();
#endif

    // Actual Display
    Target->u_setrt(RCache, Device.dwWidth, Device.dwHeight, Target->get_base_rt(), 0, 0, Target->get_base_zb());
#if GL_MENU_DIAG
    XR_MENU_DIAG_ONCE("[GL_MENU_DIAG] After Actual Display u_setrt: FBO bound check in GL backend");
#endif
    RCache.set_Shader(Target->s_menu);
    RCache.set_Geometry(Target->g_menu);
    if (Target->s_menu && Target->s_menu->E[0] && !Target->s_menu->E[0]->passes.empty())
    {
        ref_pass p = Target->s_menu->E[0]->passes[0];
        if (p && p->T)
        {
            CTexture* stage0_tex = nullptr;
            for (u32 i = 0; i < p->T->size(); ++i)
            {
                if ((*p->T)[i].first == 0)
                {
                    stage0_tex = (*p->T)[i].second._get();
                    break;
                }
            }
            XR_MENU_DIAG_ONCE("[COMPOSITE] frame=%u s_menu=%p T_sz=%d stage0_tex=%p(%s) rt_G0=%p rt_G1=%p base=%p",
                Device.dwFrame, (void*)(Target->s_menu._get()), p->T ? (int)p->T->size() : 0,
                (void*)stage0_tex, stage0_tex ? stage0_tex->cName.c_str() : "NULL",
                (void*)Target->rt_Generic_0._get(), (void*)Target->rt_Generic_1._get(),
                (void*)Target->get_base_rt());
        }
    }

    Fvector2 p0, p1;
    u32 Offset;
    u32 C = color_rgba(255, 255, 255, 255);
    float _w = float(Device.dwWidth);
    float _h = float(Device.dwHeight);
    float d_Z = EPS_S;
    float d_W = 1.f;
    p0.set(.5f / _w, .5f / _h);
    p1.set((_w + .5f) / _w, (_h + .5f) / _h);

    FVF::TL* pv = (FVF::TL*)RImplementation.Vertex.Lock(4, Target->g_menu->vb_stride, Offset);
#if defined(USE_DX11)
    pv->set(EPS, float(_h + EPS), d_Z, d_W, C, p0.x, p1.y);
    pv++;
    pv->set(EPS, EPS, d_Z, d_W, C, p0.x, p0.y);
    pv++;
    pv->set(float(_w + EPS), float(_h + EPS), d_Z, d_W, C, p1.x, p1.y);
    pv++;
    pv->set(float(_w + EPS), EPS, d_Z, d_W, C, p1.x, p0.y);
    pv++;
#elif defined(USE_OGL)
    // Note: GL vertex winding order differs from D3D (see original code)
    pv->set(EPS, EPS, d_Z, d_W, C, p0.x, p0.y);
    pv++;
    pv->set(EPS, float(_h + EPS), d_Z, d_W, C, p0.x, p1.y);
    pv++;
    pv->set(float(_w + EPS), EPS, d_Z, d_W, C, p1.x, p0.y);
    pv++;
    pv->set(float(_w + EPS), float(_h + EPS), d_Z, d_W, C, p1.x, p1.y);
    pv++;
#else
#   error No graphics API selected or enabled!
#endif
    RImplementation.Vertex.Unlock(4, Target->g_menu->vb_stride);
#if GL_MENU_DIAG
    XR_MENU_DIAG_ONCE("[GL_MENU_DIAG] RenderMenu: END (draw call issued)");
#endif
    RCache.Render(D3DPT_TRIANGLELIST, Offset, 0, 4, 0, 2);
#if XR_MENU_PHASE_PROBES
    const auto menu_t3 = std::chrono::steady_clock::now();
    const u32 menu_c1 = RCache.stat.render.calls;
    const u32 menu_v1 = RCache.stat.render.verts;
    const u32 menu_tb1 = RCache.stat.textures;
    const u32 menu_rt1 = RCache.stat.target_rt;
    const u32 menu_st1 = RCache.stat.states;
    const double menu_ui_ms = std::chrono::duration<double, std::milli>(menu_t1 - menu_t0).count();
    const double menu_pp_ms = std::chrono::duration<double, std::milli>(menu_t2 - menu_t1).count();
    const double menu_comp_ms = std::chrono::duration<double, std::milli>(menu_t3 - menu_t2).count();
    const double menu_total_ms = std::chrono::duration<double, std::milli>(menu_t3 - menu_t0).count();
    if (!s_menu_win_init) { s_menu_win_start = menu_t0; s_menu_win_init = true; }
    ++s_menu_frames;
    s_menu_ui_sum += menu_ui_ms;
    s_menu_pp_sum += menu_pp_ms;
    s_menu_comp_sum += menu_comp_ms;
    s_menu_total_sum += menu_total_ms;
    s_menu_calls_sum += (menu_c1 - menu_c0);
    s_menu_verts_sum += (menu_v1 - menu_v0);
    s_menu_tex_sum += (menu_tb1 - menu_tb0);
    s_menu_rt_sum += (menu_rt1 - menu_rt0);
    s_menu_state_sum += (menu_st1 - menu_st0);
    const u32 menu_elapsed_ms = (u32)std::chrono::duration_cast<std::chrono::milliseconds>(menu_t0 - s_menu_win_start).count();
    if (menu_elapsed_ms >= 1000 && s_menu_frames > 0) {
        const double mf = (double)s_menu_frames;
        Msg("[MENU_MS] frames=%u elapsed_ms=%u ui_ms=%.2f pp_ms=%.2f comp_ms=%.2f total_ms=%.2f menu_draws=%.1f menu_verts=%.1f texbinds=%.1f setrt=%.1f statechg=%.1f",
            s_menu_frames, menu_elapsed_ms,
            s_menu_ui_sum / mf, s_menu_pp_sum / mf, s_menu_comp_sum / mf, s_menu_total_sum / mf,
            (double)s_menu_calls_sum / mf, (double)s_menu_verts_sum / mf,
            (double)s_menu_tex_sum / mf, (double)s_menu_rt_sum / mf, (double)s_menu_state_sum / mf);
        s_menu_win_start = menu_t0;
        s_menu_frames = 0;
        s_menu_ui_sum = 0.0; s_menu_pp_sum = 0.0; s_menu_comp_sum = 0.0; s_menu_total_sum = 0.0;
        s_menu_calls_sum = 0; s_menu_verts_sum = 0; s_menu_tex_sum = 0; s_menu_rt_sum = 0; s_menu_state_sum = 0;
    }
#endif
    RCache.set_MenuDrawing(false);
}

extern u32 g_r;
void CRender::Render()
{
    ZoneScoped;
#if defined(USE_DX11)
    TracyD3D11Zone(HW.profiler_ctx, "Render");
#endif
    PIX_EVENT(CRender_Render);

    g_r = 1;

    rmNormal(RCache);

    IMainMenu* pMainMenu = g_pGamePersistent ? g_pGamePersistent->m_pMainMenu : 0;
    bool bMenu = pMainMenu ? pMainMenu->CanSkipSceneRendering() : false;

    // XXX: do we need to handle case when there is level, but HUD isn't loaded yet?
    // if (!(g_pGameLevel && g_hud) || bMenu)
    if (!g_pGameLevel || bMenu)
    {
        Target->u_setrt(RCache, Device.dwWidth, Device.dwHeight, Target->get_base_rt(), 0, 0, Target->get_base_zb());
        return;
    }

    if (m_bFirstFrameAfterReset)
    {
        m_bFirstFrameAfterReset = false;
        return;
    }

    //.	VERIFY					(g_pGameLevel && g_pGameLevel->pHUD);
    auto& dsgraph = get_imm_context();

    //******* Z-prefill calc - DEFERRER RENDERER
    if (ps_r2_ls_flags.test(R2FLAG_ZFILL))
    {
        PIX_EVENT(DEFER_Z_FILL);
        BasicStats.Culling.Begin();
        float z_distance = ps_r2_zfill;
        Fmatrix m_zfill, m_project;
        m_project.build_projection(deg2rad(Device.fFOV /* *Device.fASPECT*/), Device.fASPECT, VIEWPORT_NEAR,
            z_distance * g_pGamePersistent->Environment().CurrentEnv.far_plane);
        m_zfill.mul(m_project, Device.mView);

        if (last_sector_id != IRender_Sector::INVALID_SECTOR_ID)
        {
            dsgraph.o.phase = PHASE_SMAP;
            dsgraph.r_pmask(true, false); // enable priority "0"
            dsgraph.set_Recorder(nullptr);
            dsgraph.o.use_hom = true;
            dsgraph.o.is_main_pass = true;
            dsgraph.o.sector_id = last_sector_id;
            dsgraph.o.portal_traverse_flags = CPortalTraverser::VQ_HOM | CPortalTraverser::VQ_SSA | CPortalTraverser::VQ_FADE;
            dsgraph.o.spatial_traverse_flags = ISpatial_DB::O_ORDERED;
            dsgraph.o.spatial_types = STYPE_RENDERABLE | STYPE_LIGHTSOURCE;
            dsgraph.o.view_pos = Device.vCameraPosition;
            dsgraph.o.xform = m_zfill;
            dsgraph.o.view_frustum = ViewBase;
            dsgraph.o.query_box_side = VIEWPORT_NEAR + EPS_L;
            dsgraph.o.precise_portals = true;

            dsgraph.build_subspace();
        }
        BasicStats.Culling.End();
    }

    //*******
    // Sync point
    BasicStats.WaitS.Begin();
    {
        q_sync_point.Wait(ps_r2_wait_sleep, ps_r2_wait_timeout);
    }
    BasicStats.WaitS.End();
    q_sync_point.End();

    r_main.sync();

    if (ps_r2_ls_flags.test(R2FLAG_ZFILL))
    {
        // flush
        Target->phase_scene_prepare();
        dsgraph.cmd_list.set_ColorWriteEnable(FALSE);
        dsgraph.render_graph(0);
        dsgraph.cmd_list.set_ColorWriteEnable();
    }
    else
    {
        Target->phase_scene_prepare();
    }

    BOOL split_the_scene_to_minimize_wait = FALSE;
    if (ps_r2_ls_flags.test(R2FLAG_EXP_SPLIT_SCENE))
        split_the_scene_to_minimize_wait = TRUE;

    //******* Main render :: PART-0	-- first
#ifdef USE_OGL
    if (psDeviceFlags.test(rsWireframe))
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
#endif
    if (!split_the_scene_to_minimize_wait)
    {
        PIX_EVENT(DEFER_PART0_NO_SPLIT);
        // level, DO NOT SPLIT
        Target->phase_scene_begin();
        dsgraph.render_hud();
        dsgraph.render_graph(0);
        dsgraph.render_lods(true, true);
        if (Details)
            Details->Render(dsgraph.cmd_list);
        Target->phase_scene_end();
    }
    else
    {
        PIX_EVENT(DEFER_PART0_SPLIT);
        // level, SPLIT
        Target->phase_scene_begin();
        dsgraph.render_graph(0);
        Target->disable_aniso();
    }
#ifdef USE_OGL
    if (psDeviceFlags.test(rsWireframe))
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
#endif

    //******* Occlusion testing of volume-limited light-sources
    Target->phase_occq();
    LP_normal.clear();
    LP_pending.clear();
    if (o.msaa)
    {
#if defined(USE_DX11)
        dsgraph.cmd_list.set_ZB(Target->rt_MSAADepth->pZRT[dsgraph.cmd_list.context_id]);
#elif defined(USE_OGL)
        dsgraph.cmd_list.set_ZB(Target->rt_MSAADepth->pZRT);
#endif
    }
    {
        PIX_EVENT(DEFER_TEST_LIGHT_VIS);
        light_Package& LP = Lights.package;

        // stats
        Stats.l_shadowed = LP.v_shadowed.size();
        Stats.l_unshadowed = LP.v_point.size() + LP.v_spot.size();
        Stats.l_total = Stats.l_shadowed + Stats.l_unshadowed;

        // perform tests
        size_t count = 0;
        count = _max(count, LP.v_point.size());
        count = _max(count, LP.v_spot.size());
        count = _max(count, LP.v_shadowed.size());
        for (size_t it = 0; it < count; it++)
        {
            if (it < LP.v_point.size())
            {
                light* L = LP.v_point[it];
                L->vis_prepare(dsgraph.cmd_list);
                if (L->vis.pending)
                    LP_pending.v_point.push_back(L);
                else
                    LP_normal.v_point.push_back(L);
            }
            if (it < LP.v_spot.size())
            {
                light* L = LP.v_spot[it];
                L->vis_prepare(dsgraph.cmd_list);
                if (L->vis.pending)
                    LP_pending.v_spot.push_back(L);
                else
                    LP_normal.v_spot.push_back(L);
            }
            if (it < LP.v_shadowed.size())
            {
                light* L = LP.v_shadowed[it];
                L->vis_prepare(dsgraph.cmd_list);
                if (L->vis.pending)
                    LP_pending.v_shadowed.push_back(L);
                else
                    LP_normal.v_shadowed.push_back(L);
            }
        }
    }
    LP_normal.sort();
    LP_pending.sort();

    //******* Main render :: PART-1 (second)
    if (split_the_scene_to_minimize_wait)
    {
        PIX_EVENT(DEFER_PART1_SPLIT);
        // skybox can be drawn here
        if (false)
        {
            Target->u_setrt(dsgraph.cmd_list, Target->rt_Generic_0_r, Target->rt_Generic_1_r, nullptr, Target->rt_MSAADepth);
            dsgraph.cmd_list.set_CullMode(CULL_NONE);
            dsgraph.cmd_list.set_Stencil(FALSE);

            // draw skybox
            dsgraph.cmd_list.set_ColorWriteEnable();
            dsgraph.cmd_list.set_Z(false);
            g_pGamePersistent->Environment().RenderSky();
            dsgraph.cmd_list.set_Z(true);
        }

        // level
        Target->phase_scene_begin();
        dsgraph.render_hud();
        dsgraph.render_lods(true, true);
        if (Details)
            Details->Render(dsgraph.cmd_list);
        Target->phase_scene_end();
    }

    if (g_pGameLevel->pHUD && g_pGameLevel->pHUD->RenderActiveItemUIQuery())
    {
        Target->phase_wallmarks();
        dsgraph.render_hud_ui();
    }

    // Wall marks
    if (Wallmarks)
    {
        PIX_EVENT(DEFER_WALLMARKS);
        Target->phase_wallmarks();
        g_r = 0;
        Wallmarks->Render(); // wallmarks has priority as normal geometry
    }

    // Update incremental shadowmap-visibility solver
    {
        PIX_EVENT(DEFER_FLUSH_OCCLUSION);
        u32 it = 0;
        for (it = 0; it < Lights_LastFrame.size(); it++)
        {
            if (0 == Lights_LastFrame[it])
                continue;
            try
            {
                for (int id = 0; id < 3; ++id)
                    Lights_LastFrame[it]->svis[id].flushoccq();
            }
            catch (...)
            {
                Msg("! Failed to flush-OCCq on light [%d] %X", it, *(u32*)(&Lights_LastFrame[it]));
            }
        }
        Lights_LastFrame.clear();
    }

    // full screen pass to mark msaa-edge pixels in highest stencil bit
    if (o.msaa)
    {
        PIX_EVENT(MARK_MSAA_EDGES);
        Target->mark_msaa_edges();
    }

    r_rain.sync();

    // Directional light - fucking sun
    {
        PIX_EVENT(DEFER_SUN);
        Stats.l_visible++;
        if (!RImplementation.o.oldshadowcascades)
            r_sun.sync();
        else
            r_sun_old.sync();
        Target->accum_direct_blend(dsgraph.cmd_list);
    }

    {
        PIX_EVENT(DEFER_SELF_ILLUM);
        Target->phase_accumulator(dsgraph.cmd_list);
        // Render emissive geometry, stencil - write 0x0 at pixel pos
        dsgraph.cmd_list.set_xform_project(Device.mProject);
        dsgraph.cmd_list.set_xform_view(Device.mView);
        // Stencil - write 0x1 at pixel pos -
        if (!o.msaa)
        {
            dsgraph.cmd_list.set_Stencil(TRUE, D3DCMP_ALWAYS, 0x01, 0xff, 0xff,
                D3DSTENCILOP_KEEP, D3DSTENCILOP_REPLACE, D3DSTENCILOP_KEEP);
        }
        else
        {
            dsgraph.cmd_list.set_Stencil(TRUE, D3DCMP_ALWAYS, 0x01, 0xff, 0x7f,
                D3DSTENCILOP_KEEP, D3DSTENCILOP_REPLACE, D3DSTENCILOP_KEEP);
        }
        dsgraph.cmd_list.set_CullMode(CULL_CCW);
        dsgraph.cmd_list.set_ColorWriteEnable();
        dsgraph.render_emissive();
    }

    // Lighting, non dependant on OCCQ
    {
        PIX_EVENT(DEFER_LIGHT_NO_OCCQ);
        render_lights(LP_normal);
    }

    // Lighting, dependant on OCCQ
    {
        PIX_EVENT(DEFER_LIGHT_OCCQ);
        render_lights(LP_pending);
    }

    // Postprocess
    {
        PIX_EVENT(DEFER_LIGHT_COMBINE);
#if defined(XRAY_PIXELREAD_DEBUG)
        pixelread_dump_precombine(Target->get_base_rt(), Device.dwWidth, Device.dwHeight);
#endif
        Target->phase_combine();
#if defined(XRAY_PIXELREAD_DEBUG)
        pixelread_dump_postcombine(Target->get_base_rt(), Device.dwWidth, Device.dwHeight);
#endif
    }

    VERIFY(dsgraph.mapDistort.empty());
}

void CRender::render_forward()
{
    ZoneScoped;
    auto& dsgraph = get_imm_context();

    //******* Main render - second order geometry (the one, that doesn't support deffering)
    //.todo: should be done inside "combine" with estimation of of luminance, tone-mapping, etc.
    {
        //	Igor: we don't want to render old lods on next frame.
        dsgraph.mapLOD.clear();
        dsgraph.render_graph(1); // normal level, secondary priority
        dsgraph.PortalTraverser.fade_render(); // faded-portals
        dsgraph.render_sorted(); // strict-sorted geoms
        g_pGamePersistent->Environment().RenderLast(); // rain/thunder-bolts
    }
}

// Перед началом рендера мира --#SM+#--
void CRender::BeforeWorldRender() {}

// После рендера мира и пост-эффектов --#SM+#--
void CRender::AfterWorldRender() {}
} // namespace xray::render::RENDER_NAMESPACE
