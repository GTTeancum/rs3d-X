// The 4-byte input is passed by address so a second translation unit cannot
// constant-fold the independent comparison or lose a signalling-NaN payload.
#include "xbox/float_bits.h"
int RS3D_PROBE_NAME(const float *value) { return !!xbox_Finite32(*value); }
