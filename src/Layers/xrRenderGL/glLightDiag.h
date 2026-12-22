#pragma once

namespace LightDiag {
    void Open();
    void Close();
    void LogIdentity();
    void LogSamplerRequest(const char* name, int stage, int address);
    void LogSamplerBinding(int stage, unsigned sampler_id);
    void LogVertexAttribute(const char* semantic, int location, int size, int type, int normalized);
    void LogLightStatic(int bStatic, int bShadow);
}
