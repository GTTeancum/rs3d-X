// Compile-time physical raster bounds. CPU shell ABI and N64 safe view are
// distinct. Native-HD builds refuse unavailable 720p instead of falling to 480.
#pragma once
#if defined(RS3D_NV2A_NATIVE_HD720) && RS3D_NV2A_NATIVE_HD720
#define XBOX_RASTER_W 1280
#define XBOX_RASTER_H 720
#define XBOX_RASTER_WF 1280.0f
#define XBOX_RASTER_HF 720.0f
#define XBOX_RASTER_W_EPS 1280.001f
#define XBOX_RASTER_H_EPS 720.001f
#else
#define XBOX_RASTER_W 640
#define XBOX_RASTER_H 480
#define XBOX_RASTER_WF 640.0f
#define XBOX_RASTER_HF 480.0f
#define XBOX_RASTER_W_EPS 640.001f
#define XBOX_RASTER_H_EPS 480.001f
#endif
