#include "stdafx.h"
#include "xrMenuDebug.h"
#include "xrTheora_Surface.h"
#include "xrTheora_Stream.h"

CTheoraSurface::CTheoraSurface()
{
    ready = false;
    // streams
    m_rgb = 0;
    m_alpha = 0;
    // timing
    tm_play = 0;
    tm_total = 0;
// sdl
#ifdef SDL_OUTPUT
    sdl_screen = 0;
    sdl_yuv_overlay = 0;
#endif
    // controls
    playing = false;
    looped = false;
    bShaderYUV2RGB = true;
    prefetch = -2;
}

CTheoraSurface::~CTheoraSurface()
{
    xr_delete(m_rgb);
    xr_delete(m_alpha);
#ifdef SDL_OUTPUT
    SDL_Quit();
#endif
}

void CTheoraSurface::Reset()
{
    if (m_rgb)
        m_rgb->Reset();
    if (m_alpha)
        m_alpha->Reset();
    tm_play = 0;
}

bool CTheoraSurface::Valid() { return ready; }
void CTheoraSurface::Play(bool _looped, u32 _time)
{
    playing = true;
    looped = _looped;
    tm_start = _time;
    prefetch = -2;
}

bool CTheoraSurface::Update(u32 _time)
{
    ZoneScoped;

    VERIFY(Valid());
    bool redraw = false;

    if (prefetch < 0) // fake. first updated frame is data loading
    {
        ++prefetch;
        if (prefetch == 0)
            tm_start = _time;

        tm_play = 0;
    }
    else
    {
        if (playing)
            tm_play = _time - tm_start;
    }
    if (playing)
    {
        if (tm_play >= tm_total)
        {
            if (looped)
            {
                tm_start = tm_start + tm_total;
                Reset();
            }
            else
            {
                Stop();
                return false;
            }
        }
        if (m_rgb)
            redraw |= m_rgb->Decode(tm_play);
        if (m_alpha)
            redraw |= m_alpha->Decode(tm_play);
    }

    return redraw;
}

bool CTheoraSurface::Load(const char* fname)
{
    VERIFY(false == ready);
    m_rgb = xr_new<CTheoraStream>();
    bool res = m_rgb->Load(fname);
    if (res)
    {
        string_path alpha, ext;
        xr_strcpy(alpha, fname);
        pstr pext = strext(alpha);
        if (pext)
        {
            xr_strcpy(ext, pext);
            *pext = 0;
        }
        strconcat(sizeof(alpha), alpha, alpha, "#alpha", ext);
        if (FS.exist(alpha))
        {
            m_alpha = xr_new<CTheoraStream>();
            if (!m_alpha->Load(alpha))
                res = false;
        }
    }
    if (res)
    {
#ifdef DEBUG
        if (m_alpha)
        {
            VERIFY(m_rgb->tm_total == m_alpha->tm_total);
            VERIFY(m_rgb->t_info.frame_width == m_alpha->t_info.frame_width);
            VERIFY(m_rgb->t_info.frame_height == m_alpha->t_info.frame_height);
            VERIFY(m_rgb->t_info.pixelformat == m_alpha->t_info.pixelformat);
        }
#endif
        //. VERIFY3 (btwIsPow2(m_rgb->t_info.frame_width)&&btwIsPow2(m_rgb->t_info.frame_height),"Invalid size.",fname);
        Msg("[VIDEODIAG] LOAD name=%s frame=%dx%d offset=(%d,%d) alpha=%d",
            fname,
            m_rgb->t_info.frame_width, m_rgb->t_info.frame_height,
            m_rgb->t_info.offset_x, m_rgb->t_info.offset_y,
            m_alpha ? 1 : 0);
        tm_total = m_rgb->tm_total;
        VERIFY(0 != tm_total);
        // reset playback
        Reset();
// open SDL video
#ifdef SDL_OUTPUT
        open_sdl_video();
#endif
        ready = true;
    }
    else
    {
        xr_delete(m_rgb);
        xr_delete(m_alpha);
    }
    if (res)
    {
// TODO: get shader version here for theora surface
// VERIFY(0);

// u32 v_dev = CAP_VERSION(HW.Caps.raster_major, HW.Caps.raster_minor);
// u32 v_need = CAP_VERSION(2,0);
// bShaderYUV2RGB = (v_dev>=v_need);
#ifndef _EDITOR
        R_ASSERT(GEnv.Render);
        bShaderYUV2RGB = GEnv.Render->HWSupportsShaderYUV2RGB();
#else // _EDITOR
        bShaderYUV2RGB = false;
#endif // _EDITOR
    }
    return res;
}

u32 CTheoraSurface::Width(bool bRealSize)
{
    // return m_rgb->t_info.frame_width;

    if (bRealSize)
        return m_rgb->t_info.frame_width;
    else
        return btwPow2_Ceil((u32)m_rgb->t_info.frame_width);
}

u32 CTheoraSurface::Height(bool bRealSize)
{
    // return m_rgb->t_info.frame_height;

    if (bRealSize)
        return m_rgb->t_info.frame_height;
    else
        return btwPow2_Ceil((u32)m_rgb->t_info.frame_height);
    ;
}

void CTheoraSurface::GetTelemetry(TheoraTelemetry& out)
{
    if (!m_rgb)
        return;

    yuv_buffer* yuv = m_rgb->CurrentFrame();
    out.d_frame = static_cast<u32>(m_rgb->GetDecodedFrame());
    out.granulepos = m_rgb->GetGranulePos();
    out.width = Width(true);
    out.height = Height(true);

    if (yuv)
    {
        out.y_stride = yuv->y_stride;
        out.uv_stride = yuv->uv_stride;
        out.y_ptr = yuv->y;
        out.u_ptr = yuv->u;
        out.v_ptr = yuv->v;
    }
}

void CTheoraSurface::DecompressFrame(u32* data, u32 _width, int& _pos)
{
    VERIFY(m_rgb);
    yuv_buffer* yuv_rgb = m_rgb->CurrentFrame();
    yuv_buffer* yuv_alpha = m_alpha ? m_alpha->CurrentFrame() : 0;

    u32 width = Width(true);
    u32 height = Height(true);

#if defined(__ANDROID__)
    // GLES UI shader does NOT convert YUV->RGB, so we must always take the CPU path.
    const bool kGlesForceCpuYuv2Rgb = false; // DBG-CURE-B: CPU converte YUV->RGB; shader vira COPY (sem dupla conversao).
#else
    const bool kGlesForceCpuYuv2Rgb = false;
#endif

    static bool s_logged_platform_info = false;
    if (!s_logged_platform_info)
    {
        Msg("[VIDEODIAG] TheoraSurface: bShaderYUV2RGB=%d, kGlesForceCpuYuv2Rgb=%d, __ANDROID__=1, XR_PLATFORM_GLES=%d, XR_PLATFORM_ANDROID=%d",
            bShaderYUV2RGB, kGlesForceCpuYuv2Rgb,
#ifdef XR_PLATFORM_GLES
            1
#else
            0
#endif
#ifdef XR_PLATFORM_ANDROID
            , 1
#else
            , 0
#endif
        );
        s_logged_platform_info = true;
    }

    static const float K = 0.256788f + 0.504129f + 0.097906f;

    // we use ffmpeg2theora for encoding, so only OC_PF_420 valid
    // u32 pixelformat = m_rgb->t_info.pixelformat;

    // rgb
    if (yuv_rgb)
    {
        yuv_buffer& yuv = *yuv_rgb;

        u32 pos = 0;

        if (!bShaderYUV2RGB || kGlesForceCpuYuv2Rgb)
        {
            for (u32 h = 0; h < height; ++h)
            {
                u32 uv_stride_add = yuv.uv_stride * (h >> 1);
                u8* Y = yuv.y + yuv.y_stride * h;
                u8* U = yuv.u + uv_stride_add;
                u8* V = yuv.v + uv_stride_add;

                for (u32 w = 0; w < width; ++w)
                {
                    u32 uv_idx = w >> 1;
                    u8 y = Y[w];
                    u8 u = U[uv_idx];
                    u8 v = V[uv_idx];

                    int C = y - 16;
                    int D = u - 128;
                    int E = v - 128;

                    int R = clampr((298 * C + 409 * E + 128) >> 8, 0, 255);
                    int G = clampr((298 * C - 100 * D - 208 * E + 128) >> 8, 0, 255);
                    int B = clampr((298 * C + 516 * D + 128) >> 8, 0, 255);

                    data[pos] = color_rgba(R, G, B, 255);

                    pos++;
                }
                pos += _width;
            }
        }
        else
        {
            u32 buff_step = width + _width;
            u32 buff_double_step = buff_step << 1;

            for (u32 y_h = 0, uv_h = 0; y_h < height; y_h += 2, ++uv_h, pos += buff_double_step)
            {
                u32 uv_stride_add = yuv.uv_stride * uv_h;
                u8* Y0 = yuv.y + yuv.y_stride * y_h;
                u8* U = yuv.u + uv_stride_add;
                u8* Y1 = Y0 + yuv.y_stride;
                u8* V = yuv.v + uv_stride_add;

                for (u32 y_w = 0, uv_w = 0; y_w < width; y_w += 2, ++uv_w)
                {
                    u32 y00 = Y0[y_w] << 16;
                    u32 y01 = Y0[y_w + 1] << 16;

                    u32 y10 = Y1[y_w] << 16;
                    u32 y11 = Y1[y_w + 1] << 16;

                    u8 u = U[uv_w];
                    u8 v = V[uv_w];

                    u32 idx = pos + y_w;

                    u32 common_part = 255 << 24 | u << 8 | v;

                    data[idx] = (common_part | y00);
                    data[idx + 1] = (common_part | y01);

                    idx += buff_step;

                    data[idx] = (common_part | y10);
                    data[idx + 1] = (common_part | y11);
                }
            }
        }
        _pos = pos;
    }

    // DBG-MED-SCAN: varredura vertical plano->pack nos pixels verdes. NAO e cura.
    {
        static int s_medscan = 0;
        if (MenuDebug::enabled() && s_medscan < 3 && yuv_rgb)
        {
            ++s_medscan;
            const u32 mw = width, mh = height;
            const int ys = (int)yuv_rgb->y_stride, uvs = (int)yuv_rgb->uv_stride;
            Msg("[DBG-MED] scan start dims=%ux%u y_stride=%d uv_stride=%d",
                mw, mh, ys, uvs);
            const u32 xs[3] = { mw / 4u, mw / 2u, (mw * 3u) / 4u };
            for (int ci = 0; ci < 3; ++ci)
            {
                const u32 x = xs[ci];
                for (u32 y = 0; y < mh; y += 8u)
                {
                    const u32 yi = (u32)y * (u32)ys + x;
                    const u32 ui = (u32)(y >> 1) * (u32)uvs + (x >> 1);
                    const u8 Yr = yuv_rgb->y[yi];
                    const u8 Ur = yuv_rgb->u[ui];
                    const u8 Vr = yuv_rgb->v[ui];
                    const u32 pk = data[(u32)y * mw + x];
                    Msg("[DBG-MED] col=%d x=%u y=%u Yr=%u Ur=%u Vr=%u pack=%08x",
                        ci, x, y, (u32)Yr, (u32)Ur, (u32)Vr, (u32)pk);
                }
            }
            Msg("[DBG-MED] scan end");
        }
    }
    // alpha
    // DBG-P1: 8 amostras da matriz CPU (bits manuais). Gated OFF.
    static int s_p1=0;
    if (MenuDebug::enabled() && s_p1<3) {
        s_p1++;
        u32 n = width * height;
        if (n > 0) {
            u32 half = n / 2;
            u32 ix[8];
            ix[0] = 0u;
            ix[1] = (n > 1u) ? 1u : 0u;
            ix[2] = (n > 2u) ? 2u : 0u;
            ix[3] = (n > 3u) ? 3u : 0u;
            ix[4] = (half > 0u) ? (half - 1u) : 0u;
            ix[5] = half;
            ix[6] = (half + 1u < n) ? (half + 1u) : (n - 1u);
            ix[7] = n - 1u;
            for (int k=0;k<8;k++) { u32 px=data[ix[k]];
                Msg("[DBG-P1] f=%d i=%u RGBA=(%d,%d,%d,%d)", s_p1, ix[k],
                    (px>>16)&0xff,(px>>8)&0xff,px&0xff,(px>>24)&0xff); }
        }
    }
    if (yuv_alpha)
    {
        yuv_buffer& yuv = *yuv_alpha;
        u32 pos = 0;
        for (u32 h = 0; h < height; ++h)
        {
            u8* Y = yuv.y + yuv.y_stride * h;
            for (u32 w = 0; w < width; ++w)
            {
                u8 y = Y[w];
                u32& clr = data[++pos];
                clr = subst_alpha(clr, iFloor(float((y - 16)) / K));
            }
        }
    }
}

#ifdef SDL_OUTPUT
void CTheoraSurface::open_sdl_video()
{
    VERIFY(m_rgb);
    theora_info& t_info = m_rgb->t_info;

    if (SDL_Init(SDL_INIT_VIDEO) < 0)
    {
        msg("Unable to init SDL: %s", SDL_GetError());
        return;
    }

    sdl_screen = SDL_SetVideoMode(t_info.frame_width, t_info.frame_height, 0, SDL_SWSURFACE);
    if (sdl_screen == NULL)
    {
        msg("Unable to set %dx%d video: %s", t_info.frame_width, t_info.frame_height, SDL_GetError());
        return;
    }

    sdl_yuv_overlay = SDL_CreateYUVOverlay(t_info.frame_width, t_info.frame_height, SDL_YV12_OVERLAY, sdl_screen);
    if (sdl_yuv_overlay == NULL)
    {
        msg("SDL: Couldn't create SDL_yuv_overlay: %s", SDL_GetError());
        return;
    }
    sdl_rect.x = 0;
    sdl_rect.y = 0;
    sdl_rect.w = t_info.frame_width;
    sdl_rect.h = t_info.frame_height;

    SDL_DisplayYUVOverlay(sdl_yuv_overlay, &sdl_rect);
}

void CTheoraSurface::write_sdl_video()
{
    VERIFY(m_rgb);
    theora_info& t_info = m_rgb->t_info;
    yuv_buffer& t_yuv_buffer = *m_rgb->current_yuv_buffer();
    int i;
    int crop_offset;
    // Lock SDL_yuv_overlay
    if (SDL_MUSTLOCK(sdl_screen))
        if (SDL_LockSurface(sdl_screen) < 0)
            return;
    if (SDL_LockYUVOverlay(sdl_yuv_overlay) < 0)
        return;
    // let's draw the data (*yuv[3]) on a SDL screen (*screen)
    // deal with border stride
    // reverse u and v for SDL
    // and crop input properly, respecting the encoded frame rect
    crop_offset = t_info.offset_x + t_yuv_buffer.y_stride * t_info.offset_y;
    for (i = 0; i < sdl_yuv_overlay->h; i++)
        mem_copy(sdl_yuv_overlay->pixels[0] + sdl_yuv_overlay->pitches[0] * i,
            t_yuv_buffer.y + crop_offset + t_yuv_buffer.y_stride * i, sdl_yuv_overlay->w);
    crop_offset = (t_info.offset_x / 2) + (t_yuv_buffer.uv_stride) * (t_info.offset_y / 2);
    for (i = 0; i < sdl_yuv_overlay->h / 2; i++)
    {
        mem_copy(sdl_yuv_overlay->pixels[1] + sdl_yuv_overlay->pitches[1] * i,
            t_yuv_buffer.v + crop_offset + t_yuv_buffer.uv_stride * i, sdl_yuv_overlay->w / 2);
        mem_copy(sdl_yuv_overlay->pixels[2] + sdl_yuv_overlay->pitches[2] * i,
            t_yuv_buffer.u + crop_offset + t_yuv_buffer.uv_stride * i, sdl_yuv_overlay->w / 2);
    }
    // Unlock SDL_yuv_overlay
    if (SDL_MUSTLOCK(sdl_screen))
        SDL_UnlockSurface(sdl_screen);
    SDL_UnlockYUVOverlay(sdl_yuv_overlay);
    // Show, baby, show!
    SDL_DisplayYUVOverlay(sdl_yuv_overlay, &sdl_rect);
}
#endif
