#include "MouseAim.h"
#include <math.h>

// Cursor position from the window, in units of half the window height measured from the middle
// (x right, y up). The game's projection keeps its vertical field of view at any aspect ratio,
// so these map straight onto the camera's view: x/-z = u * tan(fovy / 2), y/-z = v * tan(fovy / 2).
extern bool GameEngine_GetMouseAimCursor(f32* u, f32* v);

// Camera orientation (columns of the inverse view rotation), as passed to Matrix_LookAt.
static Vec3f sCamRight, sCamUp, sCamBack;
static bool sCamValid = false;

// Where the ship is in camera space and how deep its two reticles sit, taken from the points
// Display_Arwing computes before we move them.
static Vec3f sShipView;
static f32 sNearDepth, sFarDepth;
static bool sShipValid = false;
static Vec3f sWritten[2];

bool MouseAim_IsEnabled(void) {
    return CVarGetInteger("gMouseAim", 0) != 0;
}

static f32 Vec_Length(Vec3f* v) {
    return sqrtf(SQ(v->x) + SQ(v->y) + SQ(v->z));
}

static bool Vec_Normalize(Vec3f* v) {
    f32 len = Vec_Length(v);

    if (len < 0.0001f) {
        return false;
    }
    v->x /= len;
    v->y /= len;
    v->z /= len;
    return true;
}

static void Vec_Cross(Vec3f* a, Vec3f* b, Vec3f* out) {
    out->x = (a->y * b->z) - (a->z * b->y);
    out->y = (a->z * b->x) - (a->x * b->z);
    out->z = (a->x * b->y) - (a->y * b->x);
}

static bool Vec_Equal(Vec3f* a, Vec3f* b) {
    return (a->x == b->x) && (a->y == b->y) && (a->z == b->z);
}

// Same basis guLookAtF builds: camera space x = right, y = up, z = back (the camera looks down -z).
void MouseAim_SetCamera(Vec3f* eye, Vec3f* at, Vec3f* up) {
    Vec3f back = { eye->x - at->x, eye->y - at->y, eye->z - at->z };
    Vec3f right;
    Vec3f camUp;

    sCamValid = false;
    if (!Vec_Normalize(&back)) {
        return;
    }
    Vec_Cross(up, &back, &right);
    if (!Vec_Normalize(&right)) {
        return;
    }
    Vec_Cross(&back, &right, &camUp);
    sCamRight = right;
    sCamUp = camUp;
    sCamBack = back;
    sCamValid = true;
}

// The point on the cursor's line of sight at a given depth in front of the camera.
static void MouseAim_CursorPoint(f32 u, f32 v, f32 depth, Vec3f* out) {
    f32 tanHalfFov = tanf(gFovY * M_DTOR * 0.5f);

    out->x = u * tanHalfFov * depth;
    out->y = v * tanHalfFov * depth;
    out->z = -depth;
}

void MouseAim_UpdateReticle(Player* player, Vec3f* reticle) {
    Vec3f forward;
    f32 len;
    f32 u;
    f32 v;

    if (!MouseAim_IsEnabled() || (player->form != FORM_ARWING) || (player->num != gPlayerNum)) {
        sShipValid = false;
        return;
    }

    // Display_Arwing put the reticles 1200 and 2400(+charge pulse) units ahead of the ship.
    // If they are still the ones we wrote last frame, the ship wasn't drawn: keep the old values.
    if (!Vec_Equal(&reticle[0], &sWritten[0]) || !Vec_Equal(&reticle[1], &sWritten[1])) {
        forward.x = reticle[1].x - reticle[0].x;
        forward.y = reticle[1].y - reticle[0].y;
        forward.z = reticle[1].z - reticle[0].z;
        len = Vec_Length(&forward);
        if (len > 1.0f) {
            sShipView.x = reticle[0].x - (forward.x / len) * 1200.0f;
            sShipView.y = reticle[0].y - (forward.y / len) * 1200.0f;
            sShipView.z = reticle[0].z - (forward.z / len) * 1200.0f;
            sNearDepth = -reticle[0].z;
            sFarDepth = -reticle[1].z;
            sShipValid = (sNearDepth > 20.0f) && (sFarDepth > 20.0f);
        }
    }

    if (!sShipValid || !GameEngine_GetMouseAimCursor(&u, &v)) {
        return;
    }

    MouseAim_CursorPoint(u, v, sNearDepth, &reticle[0]);
    MouseAim_CursorPoint(u, v, sFarDepth, &reticle[1]);
    sWritten[0] = reticle[0];
    sWritten[1] = reticle[1];
}

void MouseAim_AimShot(Player* player, PlayerShot* shot) {
    Vec3f target;
    Vec3f dirView;
    Vec3f dir;
    f32 speed;
    f32 u;
    f32 v;
    f32 xRot;
    f32 yRot;

    if (!MouseAim_IsEnabled() || !sShipValid || !sCamValid || (player->form != FORM_ARWING) ||
        (player->num != gPlayerNum) || (gCurrentLevel == LEVEL_AQUAS)) {
        return;
    }

    switch (shot->obj.id) {
        case PLAYERSHOT_SINGLE_LASER:
        case PLAYERSHOT_TWIN_LASER:
        case PLAYERSHOT_LOCK_SEARCH:
        case PLAYERSHOT_LOCK_ON:
            break;
        default:
            return;
    }

    if (!GameEngine_GetMouseAimCursor(&u, &v)) {
        return;
    }

    // Fly from the ship to the point under the cursor at the far reticle's depth.
    MouseAim_CursorPoint(u, v, sFarDepth, &target);
    dirView.x = target.x - sShipView.x;
    dirView.y = target.y - sShipView.y;
    dirView.z = target.z - sShipView.z;

    dir.x = (sCamRight.x * dirView.x) + (sCamUp.x * dirView.y) + (sCamBack.x * dirView.z);
    dir.y = (sCamRight.y * dirView.x) + (sCamUp.y * dirView.y) + (sCamBack.y * dirView.z);
    dir.z = (sCamRight.z * dirView.x) + (sCamUp.z * dirView.y) + (sCamBack.z * dirView.z);
    if (!Vec_Normalize(&dir)) {
        return;
    }

    speed = Vec_Length(&shot->vel);
    if (shot->obj.id != PLAYERSHOT_LOCK_SEARCH) {
        // Player_SetupArwingShot starts the shot 1.2 frames of travel ahead of the guns.
        shot->obj.pos.x += (dir.x * speed - shot->vel.x) * 1.2f;
        shot->obj.pos.y += (dir.y * speed - shot->vel.y) * 1.2f;
        shot->obj.pos.z += (dir.z * speed - shot->vel.z) * 1.2f;
    }
    shot->vel.x = dir.x * speed;
    shot->vel.y = dir.y * speed;
    shot->vel.z = dir.z * speed;

    // Same angle convention as the shot setup: vel = RotY(yRot + 180) * RotX(-xRot) * (0, 0, speed).
    xRot = RAD_TO_DEG(atan2f(dir.y, sqrtf(SQ(dir.x) + SQ(dir.z))));
    yRot = RAD_TO_DEG(atan2f(-dir.x, -dir.z));
    shot->obj.rot.x = xRot;
    shot->obj.rot.y = yRot;
    if (shot->obj.id == PLAYERSHOT_LOCK_ON) {
        // The charged shot steers by these; unlocked, it keeps flying this way.
        shot->vec_2C.x = xRot;
        shot->vec_2C.y = yRot;
    }
}
