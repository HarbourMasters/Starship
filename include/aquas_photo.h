#ifndef AQUAS_PHOTO_H
#define AQUAS_PHOTO_H

#include "sf64math.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define AQUAS_PHOTO_NEAR_RADIUS 8.0f

// Beam endpoints use the same on-rails coordinates as actor positions.
bool AquasPhoto_Active(void);
bool AquasPhoto_GetBeam(s32 index, Vec3f* origin, Vec3f* end, f32* endRadius);
f32 AquasPhoto_LightStrength(const Vec3f* pos);
bool AquasPhoto_AutoEnabled(void);
f32 AquasPhoto_Exposure(void);
bool AquasPhoto_ShutterReady(void);
void AquasPhoto_PlayShutter(void);
void AquasPhoto_BacoonBlip(u16 glyph);

#ifdef __cplusplus
}
#endif

#endif
