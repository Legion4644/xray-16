#pragma once
// xrMenuDebug.h - debug de menu. PADRAO OFF. touch /sdcard/XRay/tests/menu_debug.flag p/ ligar.
#include <cstdio>
namespace MenuDebug { inline bool enabled() {
    static int c=-1; if(c==-1){FILE*f=fopen("/sdcard/XRay/tests/menu_debug.flag","rb");c=f?1:0;if(f)fclose(f);} return c==1; } }
#define MENU_DBG(...) do { if (MenuDebug::enabled()) Msg(__VA_ARGS__); } while(0)
