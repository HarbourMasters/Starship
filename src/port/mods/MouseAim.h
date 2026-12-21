#pragma once

// "Follow Cursor to Mouse": the Arwing's lasers fly to wherever the mouse cursor points and the
// targeting reticle is drawn under the cursor. The mouse never steers the ship.
// Enabled by the CVar "gMouseAim" (Enhancements > Gameplay).

#include "global.h"

#ifdef __cplusplus
extern "C" {
#endif

bool MouseAim_IsEnabled(void);
// Display_Update, right after the camera's Matrix_LookAt: remember the camera orientation.
void MouseAim_SetCamera(Vec3f* eye, Vec3f* at, Vec3f* up);
// Display_Reticle, before drawing: moves the two reticle points (camera space) onto the cursor.
void MouseAim_UpdateReticle(Player* player, Vec3f* reticle);
// End of Player_SetupArwingShot: points the new shot at the cursor.
void MouseAim_AimShot(Player* player, PlayerShot* shot);

#ifdef __cplusplus
};
#endif
