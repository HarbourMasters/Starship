// Reverse Aquas survey camera. All durations use the game's 30 Hz simulation clock.
enum {
    PHOTO_FOCUS_FRAMES = 6,
    PHOTO_RISE_FRAMES = 22,
    PHOTO_WHITE_FRAMES = 15,
    PHOTO_FADE_FRAMES = 27,
    PHOTO_RAPID_FRAMES = 90,
};
#define PHOTO_REACH 3600.0f
#define PHOTO_FAR_RADIUS 294.0f

static struct {
    Vec3f lamps[2];
    Vec3f direction;
    bool positioned;
    s32 focus;
    s32 focusId;
    s32 steadyFrames;
    bool usedLock;
    bool autoMode;
    bool exposing;
    s32 whiteFrames;
    s32 sinceShutter;
    f32 exposure;
} sSurveyCamera;

static void AquasPhoto_Reset(void) {
    memset(&sSurveyCamera, 0, sizeof(sSurveyCamera));
    sSurveyCamera.autoMode = true;
    sSurveyCamera.sinceShutter = PHOTO_RAPID_FRAMES;
    AquasPhoto_ResetEncounters();
}

bool AquasPhoto_Active(void) {
    return gCurrentLevel == LEVEL_AQUAS && !gVersusMode &&
           gPlayer[0].state == PLAYERSTATE_ACTIVE && gPlayer[0].form == FORM_BLUE_MARINE;
}

bool AquasPhoto_AutoEnabled(void) {
    return sSurveyCamera.autoMode;
}

f32 AquasPhoto_Exposure(void) {
    return sSurveyCamera.exposure;
}

bool AquasPhoto_GetBeam(s32 index, Vec3f* origin, Vec3f* end, f32* endRadius) {
    if (!sSurveyCamera.positioned || index < 0 || index >= 2 || !AquasPhoto_Active()) {
        return false;
    }
    *origin = sSurveyCamera.lamps[index];
    end->x = origin->x + sSurveyCamera.direction.x * PHOTO_REACH;
    end->y = origin->y + sSurveyCamera.direction.y * PHOTO_REACH;
    end->z = origin->z + sSurveyCamera.direction.z * PHOTO_REACH;
    *endRadius = PHOTO_FAR_RADIUS;
    return true;
}

static f32 AquasPhoto_BeamStrength(const Vec3f* pos) {
    f32 strength = 0.0f;
    Vec3f dir = sSurveyCamera.direction;
    for (s32 i = 0; i < 2; i++) {
        Vec3f start = sSurveyCamera.lamps[i];
        f32 x = pos->x - start.x, y = pos->y - start.y, z = pos->z - start.z;
        f32 depth = x * dir.x + y * dir.y + z * dir.z;
        if (depth >= 0.0f && depth <= PHOTO_REACH) {
            f32 radius = AQUAS_PHOTO_NEAR_RADIUS + (PHOTO_FAR_RADIUS - AQUAS_PHOTO_NEAR_RADIUS) * depth / PHOTO_REACH;
            f32 radialSq = SQ(x - depth * dir.x) + SQ(y - depth * dir.y) + SQ(z - depth * dir.z);
            if (radialSq <= SQ(0.75f * radius)) {
                return 1.0f;
            }
            if (radialSq < SQ(radius)) {
                f32 falloff = 4.0f * (1.0f - sqrtf(radialSq) / radius);
                if (falloff > strength) {
                    strength = falloff;
                }
            }
        }
    }
    return strength;
}

f32 AquasPhoto_LightStrength(const Vec3f* pos) {
    return (sSurveyCamera.positioned && AquasPhoto_Active()) ? AquasPhoto_BeamStrength(pos) : 0.0f;
}

static void AquasPhoto_Aim(Player* player) {
    Vec3f localForward = { 0.0f, 0.0f, -1.0f };
    Vec3f target;
    Vec3f* dir = &sSurveyCamera.direction;
    Matrix_RotateY(gCalcMatrix, (player->yRot_114 + player->rot.y) * M_DTOR, MTXF_NEW);
    Matrix_RotateX(gCalcMatrix, player->rot.x * M_DTOR, MTXF_APPLY);
    Matrix_MultVec3fNoTranslate(gCalcMatrix, &localForward, &target);
    if (sSurveyCamera.positioned) {
        dir->x += (target.x - dir->x) * 0.22f;
        dir->y += (target.y - dir->y) * 0.22f;
        dir->z += (target.z - dir->z) * 0.22f;
        f32 length = sqrtf(SQ(dir->x) + SQ(dir->y) + SQ(dir->z));
        dir->x /= length;
        dir->y /= length;
        dir->z /= length;
    } else {
        *dir = target;
    }
    // Use the same hull attitude and mount offsets as Aquas_BlueMarine_Draw.
    Matrix_RotateY(gCalcMatrix, (player->yRot_114 + player->rot.y + player->damageShake) * M_DTOR, MTXF_NEW);
    Matrix_RotateX(gCalcMatrix, (player->xRot_120 + player->rot.x + player->aerobaticPitch + player->damageShake) *
                   M_DTOR, MTXF_APPLY);
    Matrix_RotateZ(gCalcMatrix, (player->bankAngle + player->rockAngle + player->damageShake) * M_DTOR, MTXF_APPLY);
    for (s32 i = 0; i < 2; i++) {
        Vec3f mount = { (i == 0 ? -19.0f : 19.0f) - player->xShake, -3.6f + player->yBob, 41.2f };
        Vec3f* origin = &sSurveyCamera.lamps[i];
        Matrix_MultVec3fNoTranslate(gCalcMatrix, &mount, origin);
        origin->x += player->pos.x;
        origin->y += player->pos.y;
        origin->z += player->trueZpos;
    }
    sSurveyCamera.positioned = true;
}

// Bacoon spans several beam widths. Use the same four visible features as the stock reticle.
static bool AquasPhoto_BossInFrame(Boss* boss, Vec3f* focus) {
    if (!AquasPhoto_BossReady(boss)) {
        return false;
    }
    static const s32 offsets[] = { 119, 129, 139, 169 };
    if (boss->info.hitbox != NULL) {
        for (s32 i = 0; i < ARRAY_COUNT(offsets); i++) {
            f32* box = &boss->info.hitbox[offsets[i]];
            Vec3f point = { boss->obj.pos.x + box[4], boss->obj.pos.y + box[2], boss->obj.pos.z + box[0] };
            if (AquasPhoto_BeamStrength(&point) > 0.0f) {
                *focus = point;
                return true;
            }
        }
    }
    *focus = boss->obj.pos;
    return AquasPhoto_BeamStrength(focus) > 0.0f;
}

static void AquasPhoto_Update(Player* player) {
    AquasPhoto_Aim(player);
    if (gInputPress->button & A_BUTTON) {
        sSurveyCamera.autoMode = !sSurveyCamera.autoMode;
        sSurveyCamera.steadyFrames = 0;
        sSurveyCamera.usedLock = false;
    }
    if (sSurveyCamera.sinceShutter < PHOTO_RAPID_FRAMES) {
        sSurveyCamera.sinceShutter++;
    }

    // Collect exactly the subjects inside the beams on this simulation tick.
    Actor* subjects[ARRAY_COUNT(gActors)];
    s32 numSubjects = 0;
    Vec3f* dir = &sSurveyCamera.direction;
    Vec3f focus = { player->pos.x + dir->x * 1200, player->pos.y + dir->y * 1200, player->trueZpos + dir->z * 1200 };
    f32 closest = PHOTO_REACH + 100.0f;
    s32 target = 0;
    s32 targetId = 0;
    for (s32 i = 0; i < ARRAY_COUNT(gActors); i++) {
        Actor* actor = &gActors[i];
        if (actor->obj.status != OBJ_ACTIVE || !AquasPhoto_IsCreature(actor) ||
            AquasPhoto_BeamStrength(&actor->obj.pos) <= 0.0f) {
            continue;
        }
        subjects[numSubjects++] = actor;
        f32 distance = player->trueZpos - actor->obj.pos.z;
        if (distance < closest) {
            closest = distance;
            focus = actor->obj.pos;
            target = i + 1;
            targetId = actor->obj.id;
        }
    }
    Vec3f bossPoint;
    bool bossInFrame = AquasPhoto_BossInFrame(&gBosses[0], &bossPoint);
    if (bossInFrame) {
        focus = bossPoint;
        target = 777; // Aquas boss reticle convention
        targetId = OBJ_BOSS_AQ_BACOON;
    }
    D_i3_801C41B8[0] = focus.x;
    D_i3_801C41B8[1] = focus.y;
    D_i3_801C41B8[2] = focus.z;
    D_i3_801C4190[0] = target;
    if (target != sSurveyCamera.focus || targetId != sSurveyCamera.focusId) {
        sSurveyCamera.focus = target;
        sSurveyCamera.focusId = targetId;
        sSurveyCamera.steadyFrames = 0;
        sSurveyCamera.usedLock = false;
    }
    if (sSurveyCamera.autoMode && target && sSurveyCamera.steadyFrames < PHOTO_FOCUS_FRAMES) {
        sSurveyCamera.steadyFrames++;
    }
    bool locked = !sSurveyCamera.usedLock && sSurveyCamera.steadyFrames == PHOTO_FOCUS_FRAMES;
    if (!sSurveyCamera.exposing && sExchangePage < ARRAY_COUNT(sAquasExchange) && AquasPhoto_ShutterReady() &&
        (locked || (gInputPress->button & B_BUTTON))) {
        sSurveyCamera.exposing = true;
        sSurveyCamera.usedLock = true;
    }
    if (sSurveyCamera.exposing) {
        // Resume from the current brightness when retaking during the fade.
        sSurveyCamera.exposure += 1.0f / PHOTO_RISE_FRAMES;
        if (sSurveyCamera.exposure >= 1.0f - 0.000001f) {
            sSurveyCamera.exposure = 1.0f;
            sSurveyCamera.exposing = false;
            sSurveyCamera.whiteFrames = PHOTO_WHITE_FRAMES;
            AquasPhoto_PlayShutter();
            bool rapid = sSurveyCamera.sinceShutter < PHOTO_RAPID_FRAMES;
            bool newSubject = bossInFrame;
            for (s32 i = 0; i < numSubjects; i++) {
                if (AquasPhoto_RecordCreature(subjects[i], rapid)) {
                    newSubject = true;
                }
            }
            if (bossInFrame) {
                AquasPhoto_RecordBoss(&gBosses[0]);
            }
            if (newSubject) {
                gHitCount += 5;
                D_ctx_80177850 = 15;
            }
            if (numSubjects || bossInFrame) {
                sSurveyCamera.usedLock = true;
                AUDIO_PLAY_SFX(NA_SE_RING_PASS, gDefaultSfxSource, 4);
            }
            sSurveyCamera.sinceShutter = 0;
        }
    } else if (sSurveyCamera.whiteFrames > 0) {
        sSurveyCamera.whiteFrames--;
    } else {
        sSurveyCamera.exposure = fmaxf(0.0f, sSurveyCamera.exposure - 1.0f / PHOTO_FADE_FRAMES);
    }
    AquasPhoto_UpdateExchange(player);
}
