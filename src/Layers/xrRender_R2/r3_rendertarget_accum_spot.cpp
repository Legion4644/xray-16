#include <stdio.h>
#include "stdafx.h"
#include "log_light_diag.h"
#include "Layers/xrRender/du_cone.h"
#include "Layers/xrRender/du_sphere.h"

namespace xray::render::RENDER_NAMESPACE
{
// extern Fvector du_cone_vertices[DU_CONE_NUMVERTEX];

void CRenderTarget::accum_spot(CBackend& cmd_list, light* L)
{
    // FORCE-PP-diag: gate to reroute ALL shadowed OMNIPART through point-style path.
    static bool g_omni_force_point_path = false;
    static bool g_omni_force_point_path_checked = false;
    if (!g_omni_force_point_path_checked)
    {
        FILE* _f = fopen("/storage/emulated/0/XRay/force_omni_point_path.txt", "rb");
        g_omni_force_point_path = (_f != nullptr);
        if (_f) fclose(_f);
        g_omni_force_point_path_checked = true;
    }
    phase_accumulator(cmd_list);
    // C16-FIX: hoist point-path flag to function scope so it is visible after the mask block.
    bool c16_use_point_path_near_omni = false;
    static u32 g_omni_shadowed_entries = 0;
    static u32 g_omni_near_point_path_entries = 0;
    static u32 g_omni_r1_duplicate_skips = 0;
    static u32 g_omni_spot_projective_entries = 0;
    static u32 g_omni_full_sphere_entries = 0;
    RImplementation.Stats.l_visible++;

    // *** assume accumulator already setup ***
    // *****************************	Mask by stencil		*************************************
        ++g_omni_shadowed_entries;
    // C14-diag: force standard s_accum_point for near-camera shadowed OMNIPART, bypass L->s_point custom shader.
    bool c14_force_standard_point_shader = false;
#if defined(__ANDROID__) || defined(ANDROID) || defined(PLATFORM_ANDROID)
    if (L && L->flags.bShadow && L->flags.type == IRender_Light::OMNIPART)
    {
        Fvector c14_viewpos;
        Device.mView.transform_tiny(c14_viewpos, L->position);
        float c14_dist = _sqrt(_sqr(c14_viewpos.x) + _sqr(c14_viewpos.y) + _sqr(c14_viewpos.z));
        if (c14_dist < 2.0f)
        {
            c14_force_standard_point_shader = true;
            static bool g_c14_force_standard_point_shader_logged = false;
            if (!g_c14_force_standard_point_shader_logged)
            {
                Msg("[C14] force_standard_point_shader_near_omni_shadowed=1 type=%d shadow=%d dist=%.2f range=%.2f marker=%u smap=(%d,%d,%d,%d)",
                    static_cast<int>(L->flags.type),
                    static_cast<int>(L->flags.bShadow),
                    c14_dist,
                    L->range,
                    static_cast<unsigned>(dwLightMarkerID),
                    static_cast<int>(L->X.S.posX),
                    static_cast<int>(L->X.S.posY),
                    static_cast<int>(L->X.S.size),
                    static_cast<int>(L->X.S.transluent));
                g_c14_force_standard_point_shader_logged = true;
            }
        }
    }
#endif

    ref_shader shader;
    ref_shader* shader_msaa;
    if (IRender_Light::OMNIPART == L->flags.type)
    {
        if (c14_force_standard_point_shader)
        {
            shader = s_accum_point;
            shader_msaa = s_accum_point_msaa;
        }
        else
        {
            shader = L->s_point;
            shader_msaa = L->s_point_msaa;
            if (!shader)
            {
                shader = s_accum_point;
                shader_msaa = s_accum_point_msaa;
            }
        }
    }
    else
    {
        shader = L->s_spot;
        shader_msaa = L->s_spot_msaa;
        if (!shader)
        {
            shader = s_accum_spot;
            shader_msaa = s_accum_spot_msaa;
        }
    }

    {
        // setup xform
        L->xform_calc();
        cmd_list.set_xform_world(L->m_xform);
        cmd_list.set_xform_view(Device.mView);
#if defined(__ANDROID__) || defined(ANDROID) || defined(PLATFORM_ANDROID)
        static int g_spot_log_budget = 0;
        if (g_spot_log_budget < 600)
        {
            Fvector dbg_Lpos;
            Device.mView.transform_tiny(dbg_Lpos, L->position);
            float dbg_dist = _sqrt(_sqr(dbg_Lpos.x) + _sqr(dbg_Lpos.y) + _sqr(dbg_Lpos.z));

            const char* dbg_type = "UNKNOWN";
            if (L->flags.type == IRender_Light::REFLECTED) dbg_type = "REFLECTED";
            else if (L->flags.type == IRender_Light::POINT) dbg_type = "POINT";
            else if (L->flags.type == IRender_Light::SPOT) dbg_type = "SPOT";
            else if (L->flags.type == IRender_Light::OMNIPART) dbg_type = "OMNIPART";

            Msg("[SPOTLIGHT3] frame=%u type=%d(%s) shadow=%d volumetric=%d range=%.2f dist=%.2f pos=(%.2f,%.2f,%.2f) view=(%.2f,%.2f,%.2f) dir=(%.2f,%.2f,%.2f) cone=%.2f vsize=%.2f color=(%.2f,%.2f,%.2f) marker=%u smap=(%d,%d,%d,%d)",
                Device.dwFrame,
                static_cast<int>(L->flags.type),
                dbg_type,
                static_cast<int>(L->flags.bShadow),
                static_cast<int>(L->flags.bVolumetric),
                L->range,
                dbg_dist,
                L->position.x,
                L->position.y,
                L->position.z,
                dbg_Lpos.x,
                dbg_Lpos.y,
                dbg_Lpos.z,
                L->direction.x,
                L->direction.y,
                L->direction.z,
                L->cone,
                L->virtual_size,
                L->color.r,
                L->color.g,
                L->color.b,
                static_cast<unsigned>(dwLightMarkerID),
                static_cast<int>(L->X.S.posX),
                static_cast<int>(L->X.S.posY),
                static_cast<int>(L->X.S.size),
                static_cast<int>(L->X.S.transluent));
            ++g_spot_log_budget;
        }
#endif
        log_light_diag_impl("spot", L->flags.type, L->position.x, L->position.y, L->position.z, L->range, L->color.r, L->color.g, L->color.b, L->flags.bShadow, Device.dwFrame);
        enable_scissor(L);
        enable_dbt_bounds(L);
        // C12-diag: clear scissor for near-camera shadowed OMNIPART to test rectangular scissor artifact.
        bool c12_clear_scissor_near_omni = false;
#if defined(__ANDROID__) || defined(ANDROID) || defined(PLATFORM_ANDROID)
        if (L && L->flags.bShadow && L->flags.type == IRender_Light::OMNIPART)
        {
            Fvector c12_viewpos;
            Device.mView.transform_tiny(c12_viewpos, L->position);
            float c12_dist = _sqrt(_sqr(c12_viewpos.x) + _sqr(c12_viewpos.y) + _sqr(c12_viewpos.z));
            if (c12_dist < 2.0f)
            {
                c12_clear_scissor_near_omni = true;
                static bool g_c12_clear_scissor_near_omni_logged = false;
                if (!g_c12_clear_scissor_near_omni_logged)
                {
                    Msg("[C12] clear_scissor_near_omni_shadowed=1 type=%d shadow=%d dist=%.2f range=%.2f marker=%u smap=(%d,%d,%d,%d)",
                        static_cast<int>(L->flags.type),
                        static_cast<int>(L->flags.bShadow),
                        c12_dist,
                        L->range,
                        static_cast<unsigned>(dwLightMarkerID),
                        static_cast<int>(L->X.S.posX),
                        static_cast<int>(L->X.S.posY),
                        static_cast<int>(L->X.S.size),
                        static_cast<int>(L->X.S.transluent));
                    g_c12_clear_scissor_near_omni_logged = true;
                }
            }
        }
#endif
        if (c12_clear_scissor_near_omni)
            cmd_list.set_Scissor(0);

        // *** similar to "Carmack's reverse", but assumes convex, non intersecting objects,
        // *** thus can cope without stencil clear with 127 lights
        // *** in practice, 'cause we "clear" it back to 0x1 it usually allows us to > 200 lights :)
        //	Done in blender!
        // cmd_list.set_ColorWriteEnable		(FALSE);
    // C16-diag: route near-camera shadowed OMNIPART through point-style mask/shade to avoid spot projective shadow path.
    // C16-FIX: declaration hoisted to function scope; assign here only.
#if defined(__ANDROID__) || defined(ANDROID) || defined(PLATFORM_ANDROID)
    if (L && L->flags.bShadow && L->flags.type == IRender_Light::OMNIPART)
    {
        Fvector c16_viewpos;
        Device.mView.transform_tiny(c16_viewpos, L->position);
        float c16_dist = _sqrt(_sqr(c16_viewpos.x) + _sqr(c16_viewpos.y) + _sqr(c16_viewpos.z));
            if (g_omni_force_point_path) c14_force_standard_point_shader = true;
        if (c16_dist < 2.0f || g_omni_force_point_path)
        {
            c16_use_point_path_near_omni = true;
            ++g_omni_near_point_path_entries;
            static bool g_c16_use_point_path_near_omni_logged = false;
            if (!g_c16_use_point_path_near_omni_logged)
            {
                Msg("[C16] use_point_path_near_omni_shadowed=1 type=%d shadow=%d dist=%.2f range=%.2f marker=%u smap=(%d,%d,%d,%d)",
                    static_cast<int>(L->flags.type),
                    static_cast<int>(L->flags.bShadow),
                    c16_dist,
                    L->range,
                    static_cast<unsigned>(dwLightMarkerID),
                    static_cast<int>(L->X.S.posX),
                    static_cast<int>(L->X.S.posY),
                    static_cast<int>(L->X.S.size),
                    static_cast<int>(L->X.S.transluent));
                g_c16_use_point_path_near_omni_logged = true;
            }
        }
    }
#endif
    // R1-diag: dedup near-OMNI faces to eliminate 5x brightness multiplier.
    // Token = Device.dwFrame (confirmed in Light_DB.cpp add_light and r3_R_rain.cpp).
    // Group key = dwFrame + position + range + color (6 omnipart faces share these; differ only in direction/right).
    // Squared-diff comparison: zero dependency on _abs/fabsf macros.
    if (c16_use_point_path_near_omni)
    {
        static u32 g_r1_last_frame = 0;
        static bool g_r1_skip_logged = false;
        static Fvector g_r1_last_pos;
        static float g_r1_last_range = 0.f;
        static Fvector g_r1_last_color;

        u32 cur_frame = Device.dwFrame;
        bool same_group = false;

        if (cur_frame == g_r1_last_frame)
        {
            float dx = L->position.x - g_r1_last_pos.x;
            float dy = L->position.y - g_r1_last_pos.y;
            float dz = L->position.z - g_r1_last_pos.z;
            float d2 = dx*dx + dy*dy + dz*dz;
            float dr = L->range - g_r1_last_range;
            float dcx = L->color.r - g_r1_last_color.x;
            float dcy = L->color.g - g_r1_last_color.y;
            float dcz = L->color.b - g_r1_last_color.z;

            same_group = (d2 < 0.01f && dr*dr < 0.0001f &&
                          dcx*dcx < 0.0001f && dcy*dcy < 0.0001f && dcz*dcz < 0.0001f);
        }

        if (same_group)
        {
            if (!g_r1_skip_logged)
            {
                Msg("[R1] skip_duplicate_near_omni=1 frame=%u pos=(%.2f,%.2f,%.2f) range=%.2f marker=%u",
                    static_cast<unsigned>(cur_frame),
                    L->position.x, L->position.y, L->position.z,
                    L->range,
                    static_cast<unsigned>(dwLightMarkerID));
                g_r1_skip_logged = true;
            }
            ++g_omni_r1_duplicate_skips;
            return;
        }

        g_r1_last_frame = cur_frame;
        g_r1_last_pos.x = L->position.x;
        g_r1_last_pos.y = L->position.y;
        g_r1_last_pos.z = L->position.z;
        g_r1_last_range = L->range;
        g_r1_last_color.x = L->color.r;
        g_r1_last_color.y = L->color.g;
        g_r1_last_color.z = L->color.b;
    }


    if (c16_use_point_path_near_omni)
    {
        cmd_list.set_Element(s_accum_mask->E[SE_MASK_POINT]); // masker point-style for near OMNIPART
    }
    else
    {
        cmd_list.set_Element(s_accum_mask->E[SE_MASK_SPOT]); // masker
    }

        // backfaces: if (stencil>=1 && zfail)			stencil = light_id
        cmd_list.set_CullMode(CULL_CW);
        if (!RImplementation.o.msaa)
        {
            cmd_list.set_Stencil(TRUE, D3DCMP_LESSEQUAL, dwLightMarkerID, 0x01, 0xff,
                D3DSTENCILOP_KEEP, D3DSTENCILOP_KEEP, D3DSTENCILOP_REPLACE);
        }
        else
        {
            cmd_list.set_Stencil(TRUE, D3DCMP_LESSEQUAL, dwLightMarkerID, 0x01, 0x7f,
                D3DSTENCILOP_KEEP, D3DSTENCILOP_KEEP, D3DSTENCILOP_REPLACE);
        }
        if (c16_use_point_path_near_omni)
        {
            cmd_list.log_stencil_diag("P3-omni-mask-back");
            // T2-diag: mask draws full sphere (no flat cap) for near OMNIPART, eliminate inconsistent cap winding.
            cmd_list.set_Geometry(g_accum_point);
            ++g_omni_full_sphere_entries;
            cmd_list.Render(D3DPT_TRIANGLELIST, 0, 0, DU_SPHERE_NUMVERTEX, 0, DU_SPHERE_NUMFACES);
        }
        else
        {
            if (L && L->flags.bShadow && L->flags.type == IRender_Light::OMNIPART && !c16_use_point_path_near_omni)
                cmd_list.log_stencil_diag("P3-omni-far-mask-back");
            draw_volume(cmd_list, L);
        }

        // frontfaces: if (stencil>=light_id && zfail)	stencil = 0x1
        cmd_list.set_CullMode(CULL_CCW);
        if (!RImplementation.o.msaa)
        {
            cmd_list.set_Stencil(TRUE, D3DCMP_LESSEQUAL, 0x01, 0xff, 0xff,
                D3DSTENCILOP_KEEP, D3DSTENCILOP_KEEP, D3DSTENCILOP_REPLACE);
        }
        else
        {
            cmd_list.set_Stencil(TRUE, D3DCMP_LESSEQUAL, 0x01, 0x7f, 0x7f,
                D3DSTENCILOP_KEEP, D3DSTENCILOP_KEEP, D3DSTENCILOP_REPLACE);
        }
        if (c16_use_point_path_near_omni)
        {
            cmd_list.log_stencil_diag("P3-omni-mask-front");
            // T2-diag: mask draws full sphere (no flat cap) for near OMNIPART, eliminate inconsistent cap winding.
            cmd_list.set_Geometry(g_accum_point);
            cmd_list.Render(D3DPT_TRIANGLELIST, 0, 0, DU_SPHERE_NUMVERTEX, 0, DU_SPHERE_NUMFACES);
        }
        else
        {
            if (L && L->flags.bShadow && L->flags.type == IRender_Light::OMNIPART && !c16_use_point_path_near_omni)
                cmd_list.log_stencil_diag("P3-omni-far-mask-front");
            draw_volume(cmd_list, L);
        }
    }

    // nv-stencil recompression
    if (RImplementation.o.nvstencil)
        u_stencil_optimize(cmd_list);

    // *****************************	Minimize overdraw	*************************************
    // Select shader (front or back-faces), *** back, if intersect near plane
    cmd_list.set_ColorWriteEnable();
    cmd_list.set_CullMode(CULL_CW); // back

    // 2D texgens
    Fmatrix m_Texgen;
    u_compute_texgen_screen(cmd_list, m_Texgen);
    Fmatrix m_Texgen_J;
    u_compute_texgen_jitter(cmd_list, m_Texgen_J);

    // Shadow xform (+texture adjustment matrix)
    Fmatrix m_Shadow, m_Lmap;
    {
        float smapsize = float(RImplementation.o.smapsize);
        float fTexelOffs = (.5f / smapsize);
        float view_dim = float(L->X.S.size - 2) / smapsize;
        float view_sx = float(L->X.S.posX + 1) / smapsize;
        float view_sy = float(L->X.S.posY + 1) / smapsize;
        float fRange = float(1.f) * ps_r2_ls_depth_scale;
        float fBias = ps_r2_ls_depth_bias;
#ifdef USE_DX11
        Fmatrix m_TexelAdjust =
        {
            view_dim / 2.f, 0.0f, 0.0f, 0.0f,
            0.0f, -view_dim / 2.f, 0.0f, 0.0f,
            0.0f, 0.0f, fRange, 0.0f,
            view_dim / 2.f + view_sx + fTexelOffs, view_dim / 2.f + view_sy + fTexelOffs, fBias, 1.0f
        };
#elif defined(USE_OGL)
        Fmatrix m_TexelAdjust =
        {
            view_dim / 2.f, 0.0f, 0.0f, 0.0f,
            0.0f, view_dim / 2.f, 0.0f, 0.0f,
            0.0f, 0.0f, 0.5f * fRange, 0.0f,
            view_dim / 2.f + view_sx + fTexelOffs, view_dim / 2.f + view_sy + fTexelOffs, 0.5f + fBias, 1.0f
        };
#else
#   error No graphics API selected or enabled!
#endif
        // compute xforms
        Fmatrix xf_view = L->X.S.view;
        Fmatrix xf_project;
        xf_project.mul(m_TexelAdjust, L->X.S.project);
        m_Shadow.mul(xf_view, Device.mInvView);
        m_Shadow.mulA_44(xf_project);

        // lmap
        view_dim = 1.f;
        view_sx = 0.f;
        view_sy = 0.f;
#ifdef USE_DX11
        Fmatrix m_TexelAdjust2 =
        {
            view_dim / 2.f, 0.0f, 0.0f, 0.0f,
            0.0f, -view_dim / 2.f, 0.0f, 0.0f,
            0.0f, 0.0f, fRange, 0.0f,
            view_dim / 2.f + view_sx + fTexelOffs, view_dim / 2.f + view_sy + fTexelOffs, fBias, 1.0f
        };
#elif defined(USE_OGL)
        Fmatrix m_TexelAdjust2 =
        {
            view_dim / 2.f, 0.0f, 0.0f, 0.0f,
            0.0f, view_dim / 2.f, 0.0f, 0.0f,
            0.0f, 0.0f, 0.5f * fRange, 0.0f,
            view_dim / 2.f + view_sx + fTexelOffs, view_dim / 2.f + view_sy + fTexelOffs, 0.5f + fBias, 1.0f
        };
#else
#   error No graphics API selected or enabled!
#endif

        // compute xforms
        xf_project.mul(m_TexelAdjust2, L->X.S.project);
        m_Lmap.mul(xf_view, Device.mInvView);
        m_Lmap.mulA_44(xf_project);
    }

    // Common constants
    Fvector L_dir, L_clr, L_pos;
    float L_spec;
    L_clr.set(L->color.r, L->color.g, L->color.b);
    L_clr.mul(L->get_LOD());
    L_spec = u_diffuse2s(L_clr);
    Device.mView.transform_tiny(L_pos, L->position);
    Device.mView.transform_dir(L_dir, L->direction);
    L_dir.normalize();

    // C15-diag: skip shade/draw_volume and blend-copy for near-camera shadowed OMNIPART to isolate mask vs shade.
    bool c15_skip_shade_near_omni = false;
#if defined(__ANDROID__) || defined(ANDROID) || defined(PLATFORM_ANDROID)
    if (L && L->flags.bShadow && L->flags.type == IRender_Light::OMNIPART)
    {
        Fvector c15_viewpos;
        Device.mView.transform_tiny(c15_viewpos, L->position);
        float c15_dist = _sqrt(_sqr(c15_viewpos.x) + _sqr(c15_viewpos.y) + _sqr(c15_viewpos.z));
        if (c15_dist < 2.0f)
        {
            c15_skip_shade_near_omni = true;
            static bool g_c15_skip_shade_near_omni_logged = false;
            if (!g_c15_skip_shade_near_omni_logged)
            {
                Msg("[C15] skip_shade_near_omni_shadowed=1 type=%d shadow=%d dist=%.2f range=%.2f marker=%u smap=(%d,%d,%d,%d)",
                    static_cast<int>(L->flags.type),
                    static_cast<int>(L->flags.bShadow),
                    c15_dist,
                    L->range,
                    static_cast<unsigned>(dwLightMarkerID),
                    static_cast<int>(L->X.S.posX),
                    static_cast<int>(L->X.S.posY),
                    static_cast<int>(L->X.S.size),
                    static_cast<int>(L->X.S.transluent));
                g_c15_skip_shade_near_omni_logged = true;
            }
        }
    }
#endif

    if (c16_use_point_path_near_omni)
    {
        c15_skip_shade_near_omni = false;
    }

    // Draw volume with projective texgen
    if (!c15_skip_shade_near_omni)
    {
        // Select shader
        u32 _id = 0;

        // C10-diag: force near-camera shadowed OMNIPART to use unshadowed shade while preserving mask/marker.
        bool c10_force_omni_unshadowed = false;
#if defined(__ANDROID__) || defined(ANDROID) || defined(PLATFORM_ANDROID)
        if (L && L->flags.bShadow && L->flags.type == IRender_Light::OMNIPART)
        {
            Fvector c10_viewpos;
            Device.mView.transform_tiny(c10_viewpos, L->position);
            float c10_dist = _sqrt(_sqr(c10_viewpos.x) + _sqr(c10_viewpos.y) + _sqr(c10_viewpos.z));
            if (c10_dist < 2.0f)
            {
                c10_force_omni_unshadowed = true;
                static bool g_c10_force_omni_unshadowed_logged = false;
                if (!g_c10_force_omni_unshadowed_logged)
                {
                    Msg("[C10] force_omni_shadowed_to_unshadowed_shade=1 type=%d shadow=%d dist=%.2f range=%.2f marker=%u smap=(%d,%d,%d,%d)",
                        static_cast<int>(L->flags.type),
                        static_cast<int>(L->flags.bShadow),
                        c10_dist,
                        L->range,
                        static_cast<unsigned>(dwLightMarkerID),
                        static_cast<int>(L->X.S.posX),
                        static_cast<int>(L->X.S.posY),
                        static_cast<int>(L->X.S.size),
                        static_cast<int>(L->X.S.transluent));
                    g_c10_force_omni_unshadowed_logged = true;
                }
            }
        }
#endif

        if (c10_force_omni_unshadowed)
        {
            _id = SE_L_UNSHADOWED;
            m_Shadow = m_Lmap;
        }
        else if (L->flags.bShadow)
        {
            bool bFullSize = (L->X.S.size == RImplementation.o.smapsize);
            if (L->X.S.transluent)
                _id = SE_L_TRANSLUENT;
            else if (bFullSize)
                _id = SE_L_FULLSIZE;
            else
                _id = SE_L_NORMAL;
        }
        else
        {
            _id = SE_L_UNSHADOWED;
            m_Shadow = m_Lmap;
        }
        cmd_list.set_Element(shader->E[_id]);

        cmd_list.set_CullMode(CULL_CW); // back

        // Constants
        float att_R = L->range * .95f;
        float att_factor = 1.f / (att_R * att_R);
        cmd_list.set_c("Ldynamic_pos", L_pos.x, L_pos.y, L_pos.z, att_factor);
        cmd_list.set_c("Ldynamic_color", L_clr.x, L_clr.y, L_clr.z, L_spec);
        if (c16_use_point_path_near_omni)
        {
            // C16: point-style shade constants, no projective shadow/lmap/jitter.
            cmd_list.set_c("m_texgen", m_Texgen);
        }
        else
        {
            cmd_list.set_c("m_texgen", m_Texgen);
            cmd_list.set_c("m_texgen_J", m_Texgen_J);
            cmd_list.set_c("m_shadow", m_Shadow);
            cmd_list.set_ca("m_lmap", 0, m_Lmap._11, m_Lmap._21, m_Lmap._31, m_Lmap._41);
            cmd_list.set_ca("m_lmap", 1, m_Lmap._12, m_Lmap._22, m_Lmap._32, m_Lmap._42);
        }

        // Fetch4 : enable
        //		if (RImplementation.o.HW_smap_FETCH4)	{
        //. we hacked the shader to force smap on S0
        //#			define FOURCC_GET4  MAKEFOURCC('G','E','T','4')
        //			HW.pDevice->SetSamplerState	( 0, D3DSAMP_MIPMAPLODBIAS, FOURCC_GET4 );
        //		}

        if (!RImplementation.o.msaa)
        {
            if (c16_use_point_path_near_omni)
            {
                // C18A-diag: force camera projection for point-style near OMNIPART shade, isolate shadow/projective xform.
                cmd_list.set_xform_project(Device.mProject);
                static bool g_c18a_force_camera_projection_logged = false;
                if (!g_c18a_force_camera_projection_logged)
                {
                    Msg("[C18A] force_camera_projection_for_point_path_near_omni=1 type=%d shadow=%d marker=%u",
                        static_cast<int>(L->flags.type),
                        static_cast<int>(L->flags.bShadow),
                        static_cast<unsigned>(dwLightMarkerID));
                    g_c18a_force_camera_projection_logged = true;
                }
            }
            cmd_list.set_Stencil(TRUE, D3DCMP_LESSEQUAL, dwLightMarkerID, 0xff, 0x00);
            if (c16_use_point_path_near_omni)
            {
                cmd_list.log_stencil_diag("P3-omni-shade");
                // T2-diag: shade draws full sphere (no flat cap) for near OMNIPART, eliminate inconsistent cap winding.
                cmd_list.set_Geometry(g_accum_point);
                cmd_list.Render(D3DPT_TRIANGLELIST, 0, 0, DU_SPHERE_NUMVERTEX, 0, DU_SPHERE_NUMFACES);
                static bool g_t2_full_sphere_logged = false;
                if (!g_t2_full_sphere_logged)
                {
                    Msg("[T2] full_sphere_mask_and_shade_for_point_path_near_omni=1 type=%d shadow=%d marker=%u",
                        static_cast<int>(L->flags.type),
                        static_cast<int>(L->flags.bShadow),
                        static_cast<unsigned>(dwLightMarkerID));
                    g_t2_full_sphere_logged = true;
                }
            }
            else
            {
                if (L && L->flags.bShadow && L->flags.type == IRender_Light::OMNIPART && !c16_use_point_path_near_omni)
                    cmd_list.log_stencil_diag("P3-omni-far-shade-nonmsaa");
                draw_volume(cmd_list, L);
                ++g_omni_spot_projective_entries;
            }
        }
        else
        {
            // per pixel
            cmd_list.set_Element(shader->E[_id]);
            cmd_list.set_Stencil(TRUE, D3DCMP_EQUAL, dwLightMarkerID, 0xff, 0x00);
            cmd_list.set_CullMode(D3DCULL_CW);
            draw_volume(cmd_list, L);

            // per sample
            if (RImplementation.o.msaa_opt)
            {
                cmd_list.set_Element(shader_msaa[0]->E[_id]);
                cmd_list.set_Stencil(TRUE, D3DCMP_EQUAL, dwLightMarkerID | 0x80, 0xff, 0x00);
                cmd_list.set_CullMode(D3DCULL_CW);
                draw_volume(cmd_list, L);
            }
            else // checked Holger
            {
#ifdef USE_DX11
                for (u32 i = 0; i < RImplementation.o.msaa_samples; ++i)
                {
                    cmd_list.set_Element(shader_msaa[i]->E[_id]);
                    cmd_list.StateManager.SetSampleMask(u32(1) << i);
                    cmd_list.set_Stencil(TRUE, D3DCMP_EQUAL, dwLightMarkerID | 0x80, 0xff, 0x00);
                    cmd_list.set_CullMode(D3DCULL_CW);
                    draw_volume(cmd_list, L);
                }
                cmd_list.StateManager.SetSampleMask(0xffffffff);
#elif defined(USE_OGL)
                VERIFY(!"Only optimized MSAA is supported in OpenGL");
#else
#   error No graphics API selected or enabled!
#endif
            }
            cmd_list.set_Stencil(TRUE, D3DCMP_LESSEQUAL, dwLightMarkerID, 0xff, 0x00);
        }

        // Fetch4 : disable
        //		if (RImplementation.o.HW_smap_FETCH4)	{
        //. we hacked the shader to force smap on S0
        //#			define FOURCC_GET1  MAKEFOURCC('G','E','T','1')
        //			HW.pDevice->SetSamplerState	( 0, D3DSAMP_MIPMAPLODBIAS, FOURCC_GET1 );
        //		}
    }

    // blend-copy
    if (!RImplementation.o.fp16_blend && !c15_skip_shade_near_omni && !c16_use_point_path_near_omni)
    {
        u_setrt(cmd_list, rt_Accumulator, nullptr, nullptr, rt_MSAADepth);
        cmd_list.set_Element(s_accum_mask->E[SE_MASK_ACCUM_VOL]);
        cmd_list.set_c("m_texgen", m_Texgen);
        cmd_list.set_c("m_texgen_J", m_Texgen_J);
        if (!RImplementation.o.msaa)
        {
            cmd_list.set_Stencil(TRUE, D3DCMP_EQUAL, dwLightMarkerID, 0xff, 0x00);
            draw_volume(cmd_list, L);
        }
        else // checked Holger
        {
            // per pixel
            cmd_list.set_Element(s_accum_mask->E[SE_MASK_ACCUM_VOL]);
            cmd_list.set_Stencil(TRUE, D3DCMP_EQUAL, dwLightMarkerID, 0xff, 0x00);
            draw_volume(cmd_list, L);
            // per sample
            if (RImplementation.o.msaa_opt)
            {
                cmd_list.set_Element(s_accum_mask_msaa[0]->E[SE_MASK_ACCUM_VOL]);
                cmd_list.set_Stencil(TRUE, D3DCMP_EQUAL, dwLightMarkerID | 0x80, 0xff, 0x00);
                draw_volume(cmd_list, L);
            }
            else // checked Holger
            {
#ifdef USE_DX11
                for (u32 i = 0; i < RImplementation.o.msaa_samples; ++i)
                {
                    cmd_list.set_Element(s_accum_mask_msaa[i]->E[SE_MASK_ACCUM_VOL]);
                    cmd_list.StateManager.SetSampleMask(u32(1) << i);
                    cmd_list.set_Stencil(TRUE, D3DCMP_EQUAL, dwLightMarkerID | 0x80, 0xff, 0x00);
                    draw_volume(cmd_list, L);
                }
                cmd_list.StateManager.SetSampleMask(0xffffffff);
#elif defined(USE_OGL)
                VERIFY(!"Only optimized MSAA is supported in OpenGL");
#else
#   error No graphics API selected or enabled!
#endif
            }
            cmd_list.set_Stencil(TRUE, D3DCMP_EQUAL, dwLightMarkerID, 0xff, 0x00);
        }
    }

    cmd_list.set_Scissor(0);
    // dwLightMarkerID					+=	2;	// keep lowest bit always setted up
    increment_light_marker(cmd_list);

    u_DBT_disable();
}

void CRenderTarget::accum_volumetric(CBackend& cmd_list, light* L)
{
    // if (L->flags.type != IRender_Light::SPOT) return;
    if (!L->flags.bVolumetric)
        return;

    phase_vol_accumulator(cmd_list);

    ref_shader shader;
    //ref_shader* shader_msaa;

    shader = L->s_volumetric;
    //shader_msaa = L->s_volumetric_msaa;
    if (!shader)
    {
        shader = s_accum_volume;
        //shader_msaa = s_accum_volume_msaa;
    }

    // *** assume accumulator setted up ***
    // *****************************	Mask by stencil		*************************************
    {
        // setup xform
        L->xform_calc();
        cmd_list.set_xform_world(L->m_xform);
        cmd_list.set_xform_view(Device.mView);
        cmd_list.set_xform_project(Device.mProject);
        enable_scissor(L);

        // enable_dbt_bounds				(L);
    }

    cmd_list.set_ColorWriteEnable();
    cmd_list.set_CullMode(CULL_NONE); // back

    // 2D texgens
    Fmatrix m_Texgen;
    u_compute_texgen_screen(cmd_list, m_Texgen);
    Fmatrix m_Texgen_J;
    u_compute_texgen_jitter(cmd_list, m_Texgen_J);

    // Shadow xform (+texture adjustment matrix)
    Fmatrix m_Shadow, m_Lmap;
    Fmatrix mFrustumSrc;
    CFrustum ClipFrustum;
    {
        float smapsize = float(RImplementation.o.smapsize);
        float fTexelOffs = (.5f / smapsize);
        float view_dim = float(L->X.S.size - 2) / smapsize;
        float view_sx = float(L->X.S.posX + 1) / smapsize;
        float view_sy = float(L->X.S.posY + 1) / smapsize;
        float fRange = float(1.f) * ps_r2_ls_depth_scale;
        float fBias = ps_r2_ls_depth_bias;
#ifdef USE_DX11
        Fmatrix m_TexelAdjust =
        {
            view_dim / 2.f, 0.0f, 0.0f, 0.0f,
            0.0f, -view_dim / 2.f, 0.0f, 0.0f,
            0.0f, 0.0f, fRange, 0.0f,
            view_dim / 2.f + view_sx + fTexelOffs, view_dim / 2.f + view_sy + fTexelOffs, fBias, 1.0f
        };
#elif defined(USE_OGL)
        Fmatrix m_TexelAdjust =
        {
            view_dim / 2.f, 0.0f, 0.0f, 0.0f,
            0.0f, view_dim / 2.f, 0.0f, 0.0f,
            0.0f, 0.0f, 0.5f * fRange, 0.0f,
            view_dim / 2.f + view_sx + fTexelOffs, view_dim / 2.f + view_sy + fTexelOffs, 0.5f + fBias, 1.0f
        };
#else
#   error No graphics API selected or enabled!
#endif

        // compute xforms
        Fmatrix xf_view = L->X.S.view;
        Fmatrix xf_project;
        xf_project.mul(m_TexelAdjust, L->X.S.project);
        m_Shadow.mul(xf_view, Device.mInvView);
        m_Shadow.mulA_44(xf_project);

        // lmap
        view_dim = 1.f;
        view_sx = 0.f;
        view_sy = 0.f;
#ifdef USE_DX11
        Fmatrix m_TexelAdjust2 =
        {
            view_dim / 2.f, 0.0f, 0.0f, 0.0f,
            0.0f, -view_dim / 2.f, 0.0f, 0.0f,
            0.0f, 0.0f, fRange, 0.0f,
            view_dim / 2.f + view_sx + fTexelOffs, view_dim / 2.f + view_sy + fTexelOffs, fBias, 1.0f
        };
#elif defined(USE_OGL)
        Fmatrix m_TexelAdjust2 =
        {
            view_dim / 2.f, 0.0f, 0.0f, 0.0f,
            0.0f, view_dim / 2.f, 0.0f, 0.0f,
            0.0f, 0.0f, 0.5f * fRange, 0.0f,
            view_dim / 2.f + view_sx + fTexelOffs, view_dim / 2.f + view_sy + fTexelOffs, 0.5f + fBias, 1.0f
        };
#else
#   error No graphics API selected or enabled!
#endif

        // compute xforms
        xf_project.mul(m_TexelAdjust2, L->X.S.project);
        m_Lmap.mul(xf_view, Device.mInvView);
        m_Lmap.mulA_44(xf_project);

        // Compute light frustum in world space
        mFrustumSrc.mul(L->X.S.project, xf_view);
        ClipFrustum.CreateFromMatrix(mFrustumSrc, FRUSTUM_P_ALL);
        //	Adjust frustum far plane
        //	4 - far, 5 - near
        ClipFrustum.planes[4].d -= (ClipFrustum.planes[4].d + ClipFrustum.planes[5].d) * (1 - L->m_volumetric_distance);
    }

    //	Calculate camera space AABB
    // xform BB
    /*
    Fbox	BB;
    Fvector	rr; rr.set(L->spatial.sphere.R,L->spatial.sphere.R,L->spatial.sphere.R);
    BB.setb	(L->spatial.sphere.P, rr);

    Fbox	bbp; bbp.invalidate();
    for (u32 i=0; i<8; i++)		{
        Fvector		pt;
        BB.getpoint	(i,pt);
        //Device.mFullTransform.transform	(pt);
        Device.mFullTransform.transform	(mView);
        bbp.modify	(pt);
    }
    */

    //	Calculate camera space AABB
    //	Adjust AABB according to the adjusted distance for the light volume
    Fbox aabb;

    // float	scaledRadius = L->spatial.sphere.R * (1+L->m_volumetric_distance)*0.5f;
    float scaledRadius = L->spatial.sphere.R * L->m_volumetric_distance;
    Fvector rr = Fvector().set(scaledRadius, scaledRadius, scaledRadius);
    Fvector pt = L->spatial.sphere.P;
    pt.sub(L->position);
    pt.mul(L->m_volumetric_distance);
    pt.add(L->position);
    //	Don't adjust AABB
    // float	scaledRadius = L->spatial.sphere.R;
    // Fvector	rr = Fvector().set(scaledRadius,scaledRadius,scaledRadius);
    // Fvector pt = L->spatial.sphere.P;
    Device.mView.transform(pt);
    aabb.setb(pt, rr);
    /*
        //	Calculate presise AABB assuming we are drawing for the spot light
        {
            aabb.invalidate();
            Fmatrix	transform;
            transform.mul( Device.mView, L->m_xform);
            for (u32 i=0; i<DU_CONE_NUMVERTEX; ++i)
            {
                Fvector		pt = du_cone_vertices[i];
                transform.transform(pt);
                aabb.modify(pt);
            }
        }
    */
    // Common constants
    float fQuality = L->m_volumetric_quality;
    int iNumSlises = int(float(VOLUMETRIC_SLICES) * fQuality);
    //			min 10 surfaces
    iNumSlises = _max(10, iNumSlises);
    //	Adjust slice intensity
    fQuality = float(iNumSlises) / float(VOLUMETRIC_SLICES);
    Fvector L_dir, L_clr, L_pos;
    float L_spec;
    L_clr.set(L->color.r, L->color.g, L->color.b);
    L_clr.mul(L->m_volumetric_intensity);
    L_clr.mul(L->m_volumetric_distance);
    L_clr.mul(1 / fQuality);
    L_clr.mul(L->get_LOD());
    L_spec = u_diffuse2s(L_clr);
    Device.mView.transform_tiny(L_pos, L->position);
    Device.mView.transform_dir(L_dir, L->direction);
    L_dir.normalize();

    // Draw volume with projective texgen
    {
        /*
        // Select shader
        u32		_id					= 0;
        if (L->flags.bShadow)		{
            bool	bFullSize			= (L->X.S.size == RImplementation.o.smapsize);
            if (L->X.S.transluent)	_id	= SE_L_TRANSLUENT;
            else if		(bFullSize)	_id	= SE_L_FULLSIZE;
            else					_id	= SE_L_NORMAL;
        } else {
            _id						= SE_L_UNSHADOWED;
            m_Shadow				= m_Lmap;
        }
        cmd_list.set_Element			(shader->E[ _id ]	);
        */

        cmd_list.set_Element(shader->E[0]);

        // Constants
        float att_R = L->m_volumetric_distance * L->range * .95f;
        float att_factor = 1.f / (att_R * att_R);
        cmd_list.set_c("Ldynamic_pos", L_pos.x, L_pos.y, L_pos.z, att_factor);
        cmd_list.set_c("Ldynamic_color", L_clr.x, L_clr.y, L_clr.z, L_spec);
        cmd_list.set_c("m_texgen", m_Texgen);
        cmd_list.set_c("m_texgen_J", m_Texgen_J);
        cmd_list.set_c("m_shadow", m_Shadow);
        cmd_list.set_ca("m_lmap", 0, m_Lmap._11, m_Lmap._21, m_Lmap._31, m_Lmap._41);
        cmd_list.set_ca("m_lmap", 1, m_Lmap._12, m_Lmap._22, m_Lmap._32, m_Lmap._42);
        cmd_list.set_c("vMinBounds", aabb.x1, aabb.y1, aabb.z1, 0.f);
        //	Increase camera-space aabb z size to compensate decrease of slices number
        cmd_list.set_c("vMaxBounds", aabb.x2, aabb.y2, aabb.z1 + (aabb.z2 - aabb.z1) / fQuality, 0.f);

        //	Set up user clip planes
        {
            static shared_str strFrustumClipPlane("FrustumClipPlane");
            //	TODO: DX11: Check if it's equivalent to the previouse code.
            // cmd_list.set_ClipPlanes (TRUE,ClipFrustum.planes,ClipFrustum.p_count);

            //	Transform frustum to clip space
            Fmatrix PlaneTransform;
            PlaneTransform.transpose(Device.mInvFullTransform);
            // HW.pDevice->SetRenderState(D3DRS_CLIPPLANEENABLE, 0x3F);

            for (int i = 0; i < 6; ++i)
            {
                Fvector4& ClipPlane = *(Fvector4*)&ClipFrustum.planes[i].n.x;
                Fvector4 TransformedPlane;
                PlaneTransform.transform(TransformedPlane, ClipPlane);
                TransformedPlane.mul(-1.0f);
                cmd_list.set_ca(strFrustumClipPlane, i, TransformedPlane);
                // HW.pDevice->SetClipPlane( i, &TransformedPlane.x);
            }
            /*
            for ( int i=0; i<6; ++i)
            {
                Fvector4	TransformedPlane;
                ClipTransform.transform(TransformedPlane, UnitClipPlanes[i]);
                TransformedPlane.normalize_as_plane();
                cmd_list.set_ca(strOOBBClipPlane, i, TransformedPlane);
            }
            */

            /*
            //	Transform frustum to clip space
            Fmatrix PlaneTransform;
            PlaneTransform.transpose(Device.mInvFullTransform);
            HW.pDevice->SetRenderState(D3DRS_CLIPPLANEENABLE, 0x3F);

            for ( int i=0; i<6; ++i)
            {
                Fvector4	&ClipPlane = *(Fvector4*)&ClipFrustum.planes[i].n.x;
                Fvector4	TransformedPlane;
                PlaneTransform.transform(TransformedPlane, ClipPlane);
                TransformedPlane.mul(-1.0f);
                HW.pDevice->SetClipPlane( i, &TransformedPlane.x);
            }
            */
        }

        /*
        float	clip[4];
        clip[0] = 1;
        clip[1] =
        clip[2] =
        clip[3] = 0;
        HW.pDevice->SetClipPlane( 0, clip);
        */

        // Fetch4 : enable
        //		if (RImplementation.o.HW_smap_FETCH4)	{
        //. we hacked the shader to force smap on S0
        //#			define FOURCC_GET4  MAKEFOURCC('G','E','T','4')
        //			HW.pDevice->SetSamplerState	( 0, D3DSAMP_MIPMAPLODBIAS, FOURCC_GET4 );
        //		}

        cmd_list.set_ColorWriteEnable(D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);

        cmd_list.set_Geometry(g_accum_volumetric);
        //	Igor: no need to do it per sub-sample. Plain AA will go just fine.
        cmd_list.Render(D3DPT_TRIANGLELIST, 0, 0, VOLUMETRIC_SLICES * 4, 0, VOLUMETRIC_SLICES * 2);

        /*
        if( !RImplementation.o.msaa )
            cmd_list.Render(D3DPT_TRIANGLELIST,0,0,iNumSlises*4,0,iNumSlises*2);
        else
        {
            // per pixel
            cmd_list.set_Element(shader->E[0]);
            cmd_list.set_Stencil(TRUE,D3DCMP_EQUAL,dwLightMarkerID,0xff,0x00);
            cmd_list.Render(D3DPT_TRIANGLELIST,0,0,iNumSlises*4,0,iNumSlises*2);

            // per sample
            if( RImplementation.o.msaa_opt )
            {
                // per sample
                cmd_list.set_Element	(shader_msaa[0]->E[0]);
                cmd_list.set_Stencil(TRUE,D3DCMP_EQUAL,dwLightMarkerID|0x80,0xff,0x00);
                cmd_list.Render(D3DPT_TRIANGLELIST,0,0,iNumSlises*4,0,iNumSlises*2);
            }
            else
            {
#ifdef USE_DX11
                for( u32 i = 0; i < RImplementation.o.msaa_samples; ++i )
                {
                    cmd_list.set_Element	      (shader_msaa[i]->E[0]);
                    StateManager.SetSampleMask ( u32(1) << i );
                    cmd_list.set_Stencil         (TRUE,D3DCMP_EQUAL,dwLightMarkerID|0x80,0xff,0x00);
                    cmd_list.Render(D3DPT_TRIANGLELIST,0,0,iNumSlises*4,0,iNumSlises*2);
                }
                StateManager.SetSampleMask( 0xffffffff );
#elif defined(USE_OGL)
                VERIFY(!"Only optimized MSAA is supported in OpenGL");
#else
#   error No graphics API selected or enabled!
#endif
            }
        }*/

        cmd_list.set_ColorWriteEnable();

        // Fetch4 : disable
        //		if (RImplementation.o.HW_smap_FETCH4)	{
        //. we hacked the shader to force smap on S0
        //#			define FOURCC_GET1  MAKEFOURCC('G','E','T','1')
        //			HW.pDevice->SetSamplerState	( 0, D3DSAMP_MIPMAPLODBIAS, FOURCC_GET1 );
        //		}

        //	Restore clip planes
        cmd_list.set_ClipPlanes(FALSE, (Fmatrix*)0, 0);
    }
    /*
        // blend-copy
        if (!RImplementation.o.fp16_blend)	{
            u_setrt						(rt_Accumulator,NULL,NULL,get_base_zb());
            cmd_list.set_Element			(s_accum_mask->E[SE_MASK_ACCUM_VOL]	);
            cmd_list.set_c				("m_texgen",		m_Texgen);
            cmd_list.set_c				("m_texgen_J",		m_Texgen_J	);
            draw_volume					(L);
        }
    */
    cmd_list.set_Scissor(0);
}
} // namespace xray::render::RENDER_NAMESPACE
