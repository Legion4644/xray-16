add_subdirectory(xrAPI)

option(XR_ANDROID_GLRENDER "Experimental Android GL renderer compile-only probe" OFF)

if (WIN32)
    add_subdirectory(xrRenderPC_R4)
endif()

add_subdirectory(xrRenderPC_GL)
