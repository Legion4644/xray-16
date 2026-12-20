#include "stdafx.h"

#include <chrono>
#include <cstring>

#ifndef XR_UI_STATIC_BATCH
#   define XR_UI_STATIC_BATCH 1
#endif
#include "dxUIRender.h"

#include "dxUIShader.h"

namespace xray::render::RENDER_NAMESPACE
{
dxUIRender UIRenderImpl;

void dxUIRender::CreateUIGeom()
{
    hGeom_TL.create(FVF::F_TL, RImplementation.Vertex.Buffer(), 0);
    hGeom_LIT.create(FVF::F_LIT, RImplementation.Vertex.Buffer(), 0);
}

void dxUIRender::DestroyUIGeom()
{
    hGeom_TL = NULL;
    hGeom_LIT = NULL;
}

void dxUIRender::SetShader(IUIShader& shader)
{
#if XR_UI_STATIC_BATCH
    if (m_bStaticPrim) { m_currentBatchShader = &shader; return; }
    if (m_bBatchScope) FlushCurrentBatch();
#endif
    dxUIShader* pShader = (dxUIShader*)&shader;
    const bool vtx_inited = shader.inited();
    static int s_vtx_set = 0; // DBG-VTX-BUILD
    if (s_vtx_set < 30)
    {
        ++s_vtx_set;
        Msg("[DBG-VTX] dxUIRender.SetShader inited=%d", vtx_inited ? 1 : 0);
    }
    VERIFY(&pShader);
    VERIFY(pShader->hShader);
    RCache.set_Shader(pShader->hShader);
}

void dxUIRender::SetAlphaRef(int aref)
{
#if XR_UI_STATIC_BATCH
    if (m_bBatchScope) FlushCurrentBatch();
#endif
    // CHK_DX(HW.pDevice->SetRenderState(D3DRS_ALPHAREF,aref));
    RCache.set_AlphaRef(aref);
}

void dxUIRender::ResetTextureStage(u32 stage)
{
#if XR_UI_STATIC_BATCH
    if (m_bBatchScope) FlushCurrentBatch();
#endif
    if (stage >= CTexture::mtMaxPixelShaderTextures)
        return;

#ifdef USE_OGL
    CHK_GL(glActiveTexture(GL_TEXTURE0 + stage));
    CHK_GL(glBindTexture(GL_TEXTURE_2D, 0));
#endif
    RCache.dbg_LogTextureStage(stage);
}
/*
void dxUIRender::StartTriList(u32 iMaxVerts)
{
    VERIFY(PrimitiveType==ptNone);
    m_PointType = pttLIT;
    m_iMaxVerts = iMaxVerts;
    start_pv	= (FVF::LIT*)RImplementation.Vertex.Lock	(m_iMaxVerts,hGeom_fan.stride(),vOffset);
    pv			= start_pv;
    PrimitiveType = ptTriList;
}

void dxUIRender::FlushTriList()
{
    VERIFY(PrimitiveType==ptTriList);
    VERIFY(u32(pv-start_pv)<=m_iMaxVerts);

    std::ptrdiff_t p_cnt		= (pv-start_pv)/3;
    RImplementation.Vertex.Unlock		(u32(pv-start_pv),hGeom_fan.stride());
    RCache.set_Geometry			(hGeom_fan);
    if (p_cnt!=0)RCache.Render	(D3DPT_TRIANGLELIST,vOffset,u32(p_cnt));

    PrimitiveType = ptNone;
}

void dxUIRender::StartTriFan(u32 iMaxVerts)
{
    VERIFY(PrimitiveType==ptNone);
    m_iMaxVerts = iMaxVerts;
    start_pv	= (FVF::LIT*)RImplementation.Vertex.Lock	(m_iMaxVerts,hGeom_fan.stride(),vOffset);
    pv			= start_pv;
    PrimitiveType = ptTriFan;
    m_PointType	= pttLIT;

}

void dxUIRender::FlushTriFan()
{
    VERIFY(PrimitiveType==ptTriFan);
    VERIFY(u32(pv-start_pv)<=m_iMaxVerts);

    std::ptrdiff_t p_cnt		= pv-start_pv;
    RImplementation.Vertex.Unlock		(u32(p_cnt),hGeom_fan.stride());
    RCache.set_Geometry	 		(hGeom_fan);
    if (p_cnt>2) RCache.Render	(D3DPT_TRIANGLEFAN,vOffset,u32(p_cnt-2));

    PrimitiveType = ptNone;
}

void dxUIRender::StartTriStrip(u32 iMaxVerts)
{
    VERIFY(PrimitiveType==ptNone);
    m_iMaxVerts = iMaxVerts;
    start_pv	= (FVF::TL*)RImplementation.Vertex.Lock	(m_iMaxVerts,hGeom_fan.stride(),vOffset);
    pv			= start_pv;
    PrimitiveType = ptTriStrip;
}

void dxUIRender::FlushTriStrip()
{
}


void dxUIRender::StartLineStrip(u32 iMaxVerts)
{
    VERIFY(PrimitiveType==ptNone);
    m_iMaxVerts = iMaxVerts;
    start_pv	= (FVF::LIT*)RImplementation.Vertex.Lock	(m_iMaxVerts,hGeom_fan.stride(),vOffset);
    pv			= start_pv;
    PrimitiveType = ptLineStrip;
    m_PointType = pttLIT;
}

void dxUIRender::FlushLineStrip()
{
    VERIFY(PrimitiveType==ptLineStrip);
    VERIFY(u32(pv-start_pv)<=m_iMaxVerts);

    std::ptrdiff_t p_cnt		= pv-start_pv;
    RImplementation.Vertex.Unlock		(u32(p_cnt),hGeom_fan.stride());
    RCache.set_Geometry	 		(hGeom_fan);
    if (p_cnt>1) RCache.Render	(D3DPT_LINESTRIP,vOffset,u32(p_cnt-1));

    PrimitiveType = ptNone;
}

void dxUIRender::StartLineList(u32 iMaxVerts)
{
    VERIFY(PrimitiveType==ptNone);
    m_iMaxVerts = iMaxVerts;
    start_pv	= (FVF::LIT*)RImplementation.Vertex.Lock	(m_iMaxVerts,hGeom_fan.stride(),vOffset);
    pv			= start_pv;
    PrimitiveType = ptLineList;
}

void dxUIRender::FlushLineList()
{
    VERIFY(PrimitiveType==ptLineList);
    VERIFY(u32(pv-start_pv)<=m_iMaxVerts);

    std::ptrdiff_t p_cnt		= pv-start_pv;
    RImplementation.Vertex.Unlock		(u32(p_cnt),hGeom_fan.stride());
    RCache.set_Geometry	 		(hGeom_fan);
    if (p_cnt>1) RCache.Render	(D3DPT_LINELIST,vOffset,u32(p_cnt)/2);

    PrimitiveType = ptNone;
}
*/
void dxUIRender::SetScissor(Irect* rect)
{
#if XR_UI_STATIC_BATCH
    if (m_bBatchScope) FlushCurrentBatch();
#endif
#if (RENDER == R_R3) || (RENDER == R_R4)
    RCache.set_Scissor(rect);
    RCache.StateManager.OverrideScissoring(rect ? true : false, TRUE);
#else //	(RENDER == R_R3) || (RENDER == R_R4)
    RCache.set_Scissor(rect);
#endif //	(RENDER == R_R3) || (RENDER == R_R4)
}

LPCSTR dxUIRender::UpdateShaderName(LPCSTR tex_name, LPCSTR sh_name)
{
    string_path buff;
    u32 v_dev = CAP_VERSION(HW.Caps.raster_major, HW.Caps.raster_minor);
    u32 v_need = CAP_VERSION(2, 0);
    const bool ogm = FS.exist(buff, "$game_textures$", tex_name, ".ogm");
    const bool use_movie = (v_dev >= v_need) && ogm;
    static int s_vtx_usn = 0; // DBG-VTX-BUILD
    if (s_vtx_usn < 20)
    {
        ++s_vtx_usn;
        Msg("[DBG-VTX] UpdateShaderName tex=%s in=%s out=%s ogm=%d v_dev=%u v_need=%u",
            tex_name ? tex_name : "", sh_name ? sh_name : "",
            use_movie ? "hud/movie" : (sh_name ? sh_name : ""),
            ogm ? 1 : 0, v_dev, v_need);
    }
    if (use_movie)
        return "hud" DELIMITER "movie";
    else
        return sh_name;
}
/*
void dxUIRender::PushPoint(float x, float y, u32 c, float u, float v)
{
    VERIFY(m_PointType==pttNone);
    pv->set(x, y, 0.0f, c, u, v);
    ++pv;
}
*/
/*
void dxUIRender::PushPoint(int x, int y, u32 c, float u, float v)
{
    VERIFY(m_PointType==pttNone);
    pv->set(x, y, 0, c, u, v);
    ++pv;
}
*/

void dxUIRender::PushPoint(float x, float y, float z, u32 C, float u, float v)
{
    //.	VERIFY(m_PointType==pttLIT);
    switch (m_PointType)
    {
    case pttLIT:
        LIT_pv->set(x, y, z, C, u, v);
        ++LIT_pv;
        break;
    case pttTL:
        TL_pv->set(x, y, C, u, v);
        ++TL_pv;
        break;
    }
}

void dxUIRender::StartPrimitive(u32 iMaxVerts, ePrimitiveType primType, ePointType pointType)
{
    VERIFY(PrimitiveType == ptNone);
    VERIFY(m_PointType == pttNone);
    //.	R_ASSERT(pointType==pttLIT);

    m_iMaxVerts = iMaxVerts;
    PrimitiveType = primType;
    m_PointType = pointType;
#if XR_UI_STATIC_BATCH
    if (m_bStaticPrim && (pointType == IUIRender::pttTL || pointType == IUIRender::pttLIT))
    {
        IUIShader* preservedBatchShader = m_currentBatchShader; // XR_UI_BATCH_PRESERVE_SHADER: SetShader ran before StartPrimitive; internal flush must not discard it
        if (m_batchPointType != pointType) { FlushCurrentBatch(); m_batchPointType = pointType; }
        if (m_staticRangeCount >= MAX_STATIC_RANGES || m_batchUsedVerts + iMaxVerts > BATCH_STAGING_VERTS)
            FlushCurrentBatch();
        m_currentBatchShader = preservedBatchShader; // XR_UI_BATCH_PRESERVE_SHADER
        m_pendingStartOff = m_batchUsedVerts;
        if (pointType == IUIRender::pttTL) { TL_start_pv = m_stagTLPtr; TL_pv = m_stagTLPtr; }
        else { LIT_start_pv = m_stagLITPtr; LIT_pv = m_stagLITPtr; }
        m_iMaxVerts = iMaxVerts; PrimitiveType = primType; m_PointType = pointType;
        return;
    }
    if (m_bBatchScope) { ++m_cntSkip; FlushCurrentBatch(); }
#endif

    switch (m_PointType)
    {
    case pttLIT:
        LIT_start_pv = (FVF::LIT*)RImplementation.Vertex.Lock(m_iMaxVerts, hGeom_LIT.stride(), vOffset);
        LIT_pv = LIT_start_pv;
        break;
    case pttTL:
        TL_start_pv = (FVF::TL*)RImplementation.Vertex.Lock(m_iMaxVerts, hGeom_TL.stride(), vOffset);
        TL_pv = TL_start_pv;
        break;
    }
}

void dxUIRender::FlushPrimitive()
{
#if XR_UI_STATIC_BATCH
    if (m_bStaticPrim && (m_PointType == IUIRender::pttTL || m_PointType == IUIRender::pttLIT))
    {
        std::ptrdiff_t p_cnt = (m_PointType == IUIRender::pttTL) ? (TL_pv - TL_start_pv) : (LIT_pv - LIT_start_pv);
        VERIFY(u32(p_cnt) <= m_iMaxVerts);
        u32 primCount = 0;
        switch (PrimitiveType) {
        case IUIRender::ptTriStrip: primCount = (u32)(p_cnt - 2); break;
        case IUIRender::ptTriList:  primCount = (u32)(p_cnt / 3); break;
        case IUIRender::ptLineStrip:primCount = (u32)(p_cnt - 1); break;
        case IUIRender::ptLineList: primCount = (u32)(p_cnt / 2); break;
        default: NODEFAULT; }
        if (primCount > 0 && m_staticRangeCount < MAX_STATIC_RANGES) {
            const u32 startOff = m_pendingStartOff;
            bool merged = false;
#if 0 // XR_UI_BATCH_MERGE_OFF: diagnostic test, disable merge to isolate whether merge causes visual corruption
            if (m_staticRangeCount > 0 && PrimitiveType == IUIRender::ptTriList && m_currentBatchShader) {
                StaticRange& prev = m_staticRanges[m_staticRangeCount - 1];
                if (prev.shader == m_currentBatchShader && prev.primType == IUIRender::ptTriList &&
                    prev.vertexOffset + prev.primCount * 3 == startOff) {
                    prev.primCount += primCount; ++m_cntMerged; merged = true; }
            }
#endif
            if (!merged) {
                StaticRange& r = m_staticRanges[m_staticRangeCount++];
                r.shader = m_currentBatchShader; r.vertexOffset = startOff;
                r.primCount = primCount; r.primType = PrimitiveType; ++m_cntRanges; }
        }
        m_batchUsedVerts += (u32)p_cnt;
        if (m_PointType == IUIRender::pttTL) m_stagTLPtr += p_cnt; else m_stagLITPtr += p_cnt;
        m_bStaticPrim = false; PrimitiveType = ptNone; m_PointType = pttNone;
        return;
    }
#endif
    u32 primCount = 0;
    _D3DPRIMITIVETYPE d3dPrimType = D3DPT_FORCE_DWORD;
    std::ptrdiff_t p_cnt = 0;

    switch (m_PointType)
    {
    case pttLIT:
        p_cnt = LIT_pv - LIT_start_pv;
        VERIFY(u32(p_cnt) <= m_iMaxVerts);

        RImplementation.Vertex.Unlock(u32(p_cnt), hGeom_LIT.stride());
        RCache.set_Geometry(hGeom_LIT);
        break;
    case pttTL:
        p_cnt = TL_pv - TL_start_pv;
        VERIFY(u32(p_cnt) <= m_iMaxVerts);

        RImplementation.Vertex.Unlock(u32(p_cnt), hGeom_TL.stride());
        RCache.set_Geometry(hGeom_TL);
        break;
    default: NODEFAULT;
    }

    //	Update data for primitive type
    switch (PrimitiveType)
    {
    case ptTriStrip:
        primCount = (u32)(p_cnt - 2);
        d3dPrimType = D3DPT_TRIANGLESTRIP;
        break;
    case ptTriList:
        primCount = (u32)(p_cnt / 3);
        d3dPrimType = D3DPT_TRIANGLELIST;
        break;
    case ptLineStrip:
        primCount = (u32)(p_cnt - 1);
        d3dPrimType = D3DPT_LINESTRIP;
        break;
    case ptLineList:
        primCount = (u32)(p_cnt / 2);
        d3dPrimType = D3DPT_LINELIST;
        break;
    default: NODEFAULT;
    }

    if (primCount > 0)
        RCache.Render(d3dPrimType, vOffset, primCount);

    PrimitiveType = ptNone;
    m_PointType = pttNone;
}

void dxUIRender::CacheSetXformWorld(const Fmatrix& M)
{
#if XR_UI_STATIC_BATCH
    if (m_bBatchScope) { ++m_cntSkip; FlushCurrentBatch(); }
#endif
    RCache.set_xform_world(M);
}
void dxUIRender::CacheSetCullMode(CullMode m)
{
#if XR_UI_STATIC_BATCH
    if (m_bBatchScope) { ++m_cntSkip; FlushCurrentBatch(); }
#endif
    RCache.set_CullMode(CULL_NONE + m);
}

void dxUIRender::BeginStaticBatch()
{
#if XR_UI_STATIC_BATCH
    if (m_bBatchScope) EndStaticBatch();
    m_bBatchScope = true; m_bStaticPrim = false;
    m_batchPointType = IUIRender::pttNone; m_batchUsedVerts = 0; m_batchBaseOffset = 0;
    m_staticRangeCount = 0; m_currentBatchShader = nullptr;
    m_stagTLPtr = m_stagTL; m_stagLITPtr = m_stagLIT; ++m_cntBatches;
#endif
}

void dxUIRender::BeginStaticPrimitive()
{
#if XR_UI_STATIC_BATCH
    if (m_bBatchScope) m_bStaticPrim = true;
#endif
}

bool dxUIRender::IsStaticBatching() const
{
#if XR_UI_STATIC_BATCH
    return m_bBatchScope;
#else
    return false;
#endif
}

void dxUIRender::EndStaticBatch()
{
#if XR_UI_STATIC_BATCH
    if (!m_bBatchScope) return;
    FlushCurrentBatch();
    m_bBatchScope = false; m_bStaticPrim = false;
    static std::chrono::steady_clock::time_point ws{}; static bool wi=false;
    static u32 wf=0,wBa=0,wFl=0,wMa=0,wRa=0,wDr=0,wMe=0,wVe=0,wSk=0;
    ++wf; wBa+=m_cntBatches; wFl+=m_cntFlushes; wMa+=m_cntMaps; wRa+=m_cntRanges;
    wDr+=m_cntDraws; wMe+=m_cntMerged; wVe+=m_cntVerts; wSk+=m_cntSkip;
    m_cntBatches=m_cntFlushes=m_cntMaps=m_cntRanges=m_cntDraws=m_cntMerged=m_cntVerts=m_cntSkip=0;
    const auto now = std::chrono::steady_clock::now();
    if(!wi){ws=now;wi=true;}
    const u32 el=(u32)std::chrono::duration_cast<std::chrono::milliseconds>(now-ws).count();
    if(el>=1000 && wf>0){
        const double f=(double)wf;
        Msg("[UI_BATCH] frames=%u elapsed_ms=%u batches_pf=%.2f flushes_pf=%.2f map_unlocks_pf=%.2f ranges_pf=%.2f draws_pf=%.2f merged_pf=%.2f verts_pf=%.2f skipped_legacy_pf=%.2f",
            wf,el,wBa/f,wFl/f,wMa/f,wRa/f,wDr/f,wMe/f,wVe/f,wSk/f);
        ws=now; wf=0; wBa=wFl=wMa=wRa=wDr=wMe=wVe=wSk=0;
    }
#endif
}

void dxUIRender::FlushCurrentBatch()
{
#if XR_UI_STATIC_BATCH
    if (!m_bBatchScope) return;

    if (m_staticRangeCount == 0 || m_batchUsedVerts == 0) {
        m_staticRangeCount = 0;
        m_batchUsedVerts = 0;
        m_currentBatchShader = nullptr;
        m_stagTLPtr = m_stagTL;
        m_stagLITPtr = m_stagLIT;
        return;
    }

    ++m_cntFlushes;

    const bool isTL = (m_batchPointType == IUIRender::pttTL);
    const u32 stride = isTL ? hGeom_TL.stride() : hGeom_LIT.stride();

    void* gpu = RImplementation.Vertex.Lock(m_batchUsedVerts, stride, m_batchBaseOffset);
    VERIFY(gpu);

    memcpy(
        gpu,
        isTL ? (void*)m_stagTL : (void*)m_stagLIT,
        (size_t)m_batchUsedVerts * (size_t)stride
    );

    RImplementation.Vertex.Unlock(m_batchUsedVerts, stride);
    ++m_cntMaps;

    IUIShader* applied = nullptr;
    bool geometryApplied = false;

    for (u32 i = 0; i < m_staticRangeCount; ++i) {
        const StaticRange& r = m_staticRanges[i];

        if (!r.shader || r.primCount == 0)
            continue;

        if (r.shader != applied) {
            dxUIShader* ps = (dxUIShader*)r.shader;
            VERIFY(ps && ps->hShader);
            RCache.set_Shader(ps->hShader);
            applied = r.shader;

            // Conservador: se o shader mudou, re-aplica geometry antes do render.
            // Isso alinha com a ordem original SetShader -> set_Geometry -> Render.
            geometryApplied = false;
        }

        if (!geometryApplied) {
            if (isTL)
                RCache.set_Geometry(hGeom_TL);
            else
                RCache.set_Geometry(hGeom_LIT);

            geometryApplied = true;
        }

        _D3DPRIMITIVETYPE dt = D3DPT_FORCE_DWORD;

        switch (r.primType) {
        case IUIRender::ptTriList:   dt = D3DPT_TRIANGLELIST;  break;
        case IUIRender::ptTriStrip:  dt = D3DPT_TRIANGLESTRIP; break;
        case IUIRender::ptLineStrip: dt = D3DPT_LINESTRIP;     break;
        case IUIRender::ptLineList:  dt = D3DPT_LINELIST;      break;
        default: NODEFAULT;
        }

        RCache.Render(dt, m_batchBaseOffset + r.vertexOffset, r.primCount);

        ++m_cntDraws;
        m_cntVerts += r.primCount * 3;
    }

    m_staticRangeCount = 0;
    m_batchUsedVerts = 0;
    m_currentBatchShader = nullptr;
    m_stagTLPtr = m_stagTL;
    m_stagLITPtr = m_stagLIT;
#endif
}
} // namespace xray::render::RENDER_NAMESPACE
