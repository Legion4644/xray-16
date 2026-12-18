#pragma once

#include "Include/xrRender/UIRender.h"

namespace xray::render::RENDER_NAMESPACE
{
class dxUIRender : public IUIRender
{
public:
    dxUIRender() : PrimitiveType(ptNone), m_PointType(pttNone) { ; }
    virtual void CreateUIGeom();
    virtual void DestroyUIGeom();

    virtual void SetShader(IUIShader& shader);
    virtual void SetAlphaRef(int aref);
    virtual void ResetTextureStage(u32 stage);
    //.	virtual void StartTriList(u32 iMaxVerts);
    //.	virtual void FlushTriList();
    //.	virtual void StartTriFan(u32 iMaxVerts);
    //.	virtual void FlushTriFan();
    // virtual void StartTriStrip(u32 iMaxVerts);
    // virtual void FlushTriStrip();
    //.	virtual void StartLineStrip(u32 iMaxVerts);
    //.	virtual void FlushLineStrip();
    //.	virtual void StartLineList(u32 iMaxVerts);
    //.	virtual void FlushLineList();
    virtual void SetScissor(Irect* rect = nullptr);

    //.	virtual void PushPoint(float x, float y, u32 c, float u, float v);
    //	virtual void PushPoint(int x, int y, u32 c, float u, float v);
    virtual void PushPoint(float x, float y, float z, u32 C, float u, float v);

    virtual void StartPrimitive(u32 iMaxVerts, ePrimitiveType primType, ePointType pointType);
    virtual void FlushPrimitive();

    virtual LPCSTR UpdateShaderName(LPCSTR tex_name, LPCSTR sh_name);

    virtual void CacheSetXformWorld(const Fmatrix& M);
    virtual void CacheSetCullMode(CullMode);
    // --- Build 5 static batching overrides ---
    virtual void BeginStaticBatch() override;
    virtual void EndStaticBatch() override;
    virtual void BeginStaticPrimitive() override;
    virtual bool IsStaticBatching() const override;

private:
    ref_geom hGeom_TL;
    ref_geom hGeom_LIT;

    ePrimitiveType PrimitiveType;
    ePointType m_PointType;

    //	Vertex buffer attributes
    u32 m_iMaxVerts;
    u32 vOffset;

    FVF::TL* TL_start_pv;
    FVF::TL* TL_pv;

    FVF::LIT* LIT_start_pv;
    FVF::LIT* LIT_pv;
    // --- Build 5 static batching state ---
    enum BatchLimits
    {
        MAX_STATIC_RANGES = 1024,
        BATCH_STAGING_VERTS = 2048
    };
    bool m_bBatchScope = false;
    bool m_bStaticPrim = false;
    IUIRender::ePointType m_batchPointType = IUIRender::pttNone;
    u32 m_batchUsedVerts = 0;
    u32 m_batchBaseOffset = 0;
    u32 m_pendingStartOff = 0;
    IUIShader* m_currentBatchShader = nullptr;
    struct StaticRange
    {
        IUIShader* shader = nullptr;
        u32 vertexOffset = 0;
        u32 primCount = 0;
        IUIRender::ePrimitiveType primType = IUIRender::ptNone;
    };
    StaticRange m_staticRanges[MAX_STATIC_RANGES];
    u32 m_staticRangeCount = 0;
    FVF::TL  m_stagTL[BATCH_STAGING_VERTS];
    FVF::LIT m_stagLIT[BATCH_STAGING_VERTS];
    FVF::TL*  m_stagTLPtr  = nullptr;
    FVF::LIT* m_stagLITPtr = nullptr;
    u32 m_cntBatches = 0, m_cntFlushes = 0, m_cntMaps = 0, m_cntRanges = 0;
    u32 m_cntDraws = 0, m_cntMerged = 0, m_cntVerts = 0, m_cntSkip = 0;
    void FlushCurrentBatch();
};

extern dxUIRender UIRenderImpl;
} // namespace xray::render::RENDER_NAMESPACE
