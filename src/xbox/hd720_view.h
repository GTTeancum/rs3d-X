// Map authored 640x480 logical vertices directly to native 720p raster.
// This is coordinate mapping before native triangle rasterization, never image scaling.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "xbox/raster_size.h"
static inline float xbox_HdXScale(bool mission){return mission?2.0f:1.5f;}
static inline float xbox_HdXOffset(bool mission){return mission?0.0f:160.0f;}
static inline float xbox_HdRasterX(float x,bool mission){return x*xbox_HdXScale(mission)+xbox_HdXOffset(mission);}
static inline float xbox_HdRasterY(float y){return y*1.5f;}
// These integer maps are for already-validated nonnegative inclusive/exclusive viewport edges.
static inline int32_t xbox_HdEdgeX(int32_t x,bool mission){return mission?2*x:160+(3*x)/2;}
static inline int32_t xbox_HdEdgeY(int32_t y){return (3*y)/2;}
