#include "stdafx.h"
#include "glLightDiag.h"
#include <cstdio>
#include <cstring>

namespace LightDiag {

static FILE* s_file = nullptr;
static bool s_identity_logged = false;

static const char* kFlagPath = "/sdcard/XRay/enable_lightdiag.txt";
static const char* kLogPath = "/sdcard/XRay/lightdiag_d0.txt";

static bool is_enabled() {
    FILE* f = fopen(kFlagPath, "r");
    if (!f) return false;
    fclose(f);
    return true;
}

static void ensure_open() {
    if (s_file) return;
    if (!is_enabled()) return;
    s_file = fopen(kLogPath, "w");
    if (!s_file) {
        s_file = stderr;
    }
}

void Open() {
    ensure_open();
    if (s_file) {
        fprintf(s_file, "# LightDiag D0 opened\n");
        fflush(s_file);
    }
}

void Close() {
    if (s_file && s_file != stderr) {
        fprintf(s_file, "# LightDiag D0 closed\n");
        fclose(s_file);
        s_file = nullptr;
    }
}

void LogIdentity() {
    if (s_identity_logged) return;
    ensure_open();
    if (!s_file) return;

    const char* vendor = (const char*)glGetString(GL_VENDOR);
    const char* renderer = (const char*)glGetString(GL_RENDERER);
    const char* version = (const char*)glGetString(GL_VERSION);
    const char* glsl = (const char*)glGetString(GL_SHADING_LANGUAGE_VERSION);

    fprintf(s_file, "IDENTITY vendor=%s renderer=%s version=%s glsl=%s\n",
            vendor ? vendor : "?",
            renderer ? renderer : "?",
            version ? version : "?",
            glsl ? glsl : "?");
    fflush(s_file);
    s_identity_logged = true;
}

void LogSamplerRequest(const char* name, int stage, int address) {
    if (!s_file) return;
    fprintf(s_file, "SAMPLER_REQ name=%s stage=%d address=%d\n", name, stage, address);
    fflush(s_file);
}

void LogSamplerBinding(int stage, unsigned sampler_id) {
    if (!s_file) return;
    static unsigned s_n = 0;
    if (s_n >= 20000) return;
    ++s_n;

    GLint wrap_s = 0, wrap_t = 0;
    if (sampler_id) {
        glGetSamplerParameteriv(sampler_id, GL_TEXTURE_WRAP_S, &wrap_s);
        glGetSamplerParameteriv(sampler_id, GL_TEXTURE_WRAP_T, &wrap_t);
    }

    fprintf(s_file, "SAMPLER_GPU stage=%d sampler_id=%u wrap_s=0x%x wrap_t=0x%x\n",
            stage, sampler_id, wrap_s, wrap_t);
    fflush(s_file);
}

void LogVertexAttribute(const char* semantic, int location, int size, int type, int normalized) {
    if (!s_file) return;
    static unsigned s_n = 0;
    if (s_n >= 20000) return;
    ++s_n;
    fprintf(s_file, "VERTEX semantic=%s location=%d size=%d type=0x%X normalized=%d\n",
            semantic, location, size, (unsigned)type, normalized);
    fflush(s_file);
}

void LogLightStatic(int bStatic, int bShadow) {
    if (!s_file) return;
    static unsigned s_n = 0;
    if (s_n >= 2000) return;
    ++s_n;
    fprintf(s_file, "LIGHT bStatic=%d bShadow=%d\n", bStatic, bShadow);
    fflush(s_file);
}

}  // namespace LightDiag
