/* Aquarium wildlife, including the event-scripted species. */
#include "assets/ast_star_wolf.h"
#include <string.h>

enum { AQ_RAPID_FRAMES = 90, AQ_CALM_FRAMES = 45, AQ_LINE_FRAMES = 105 };
typedef struct {
    u32 generation;
    bool seen;
    s32 lastPhoto;
    s32 calmTimer;
} AquasPhotoSubject;

static AquasPhotoSubject sSubjects[ARRAY_COUNT(gActors)];
static bool sBacoonPhotographed;
static s32 sExchangeFrame;

static bool AquasPhoto_Survey(void) {
    return gCurrentLevel == LEVEL_AQUAS && !gVersusMode && Campaign_IsReverse();
}

bool AquasPhoto_IsCreature(const Actor* actor) {
    switch (actor->obj.id) {
        case OBJ_ACTOR_255:
        case OBJ_ACTOR_AQ_ANGLERFISH:
        case OBJ_ACTOR_AQ_GAROA:
        case OBJ_ACTOR_AQ_SCULPIN:
        case OBJ_ACTOR_AQ_SPINDLYFISH:
        case OBJ_ACTOR_AQ_SQUID:
        case OBJ_ACTOR_AQ_JELLYFISH:
        case OBJ_ACTOR_AQ_FISHGROUP:
        case OBJ_ACTOR_AQ_OYSTER:
        case OBJ_ACTOR_AQ_CORAL:
            return true;
        case OBJ_ACTOR_EVENT:
            return actor->eventType == EVID_AQ_OYSTER || actor->eventType == EVID_AQ_STARFISH ||
                   actor->eventType == EVID_AQ_SHELL;
        default:
            return false;
    }
}

void AquasPhoto_ResetEncounters(void) {
    memset(sSubjects, 0, sizeof(sSubjects));
    sBacoonPhotographed = false;
    sExchangeFrame = 0;
}

static AquasPhotoSubject* AquasPhoto_Subject(const Actor* actor) {
    AquasPhotoSubject* subject = &sSubjects[actor->index];
    // Actor_Initialize also stamps actors that go directly to OBJ_ACTIVE.
    if (subject->generation != actor->lockOnGeneration) {
        *subject = (AquasPhotoSubject){ .generation = actor->lockOnGeneration };
    }
    return subject;
}

void AquasPhoto_UpdateTemper(const Actor* actor) {
    if (actor->obj.status == OBJ_ACTIVE && AquasPhoto_Survey()) {
        AquasPhotoSubject* subject = AquasPhoto_Subject(actor);
        if (subject->calmTimer > 0 && AquasPhoto_Exposure() < 0.1f) {
            subject->calmTimer--;
        }
    }
}

void AquasPhoto_RecordCreature(Actor* actor, bool rapid) {
    AquasPhotoSubject* subject = AquasPhoto_Subject(actor);
    bool defensive = actor->obj.id == OBJ_ACTOR_AQ_SQUID || actor->obj.id == OBJ_ACTOR_AQ_OYSTER;
    if (!subject->seen) {
        gHitCount++;
        D_ctx_80177850 = 15;
        subject->seen = true;
    } else if (defensive && rapid && gGameFrameCount - subject->lastPhoto < AQ_RAPID_FRAMES &&
               Rand_ZeroOne() < 0.5f) {
        subject->calmTimer = AQ_CALM_FRAMES;
    }
    subject->lastPhoto = gGameFrameCount;
}

static bool AquasPhoto_CanAttack(const Actor* actor) {
    return !AquasPhoto_Survey() || (!sBacoonPhotographed && AquasPhoto_Subject(actor)->calmTimer > 0);
}

bool AquasPhoto_PassiveContact(const Actor* actor) {
    return AquasPhoto_Survey() && (AquasPhoto_IsCreature(actor) || actor->obj.id == OBJ_ACTOR_256 ||
           actor->obj.id == OBJ_ACTOR_257 || actor->obj.id == OBJ_ACTOR_AQ_PEARL) && !AquasPhoto_CanAttack(actor);
}

bool AquasPhoto_BossReady(const Boss* boss) {
    return AquasPhoto_Survey() && !sBacoonPhotographed && boss->obj.status == OBJ_ACTIVE &&
           boss->obj.id == OBJ_BOSS_AQ_BACOON && boss->state >= 10 && boss->state <= 15;
}

void AquasPhoto_RecordBoss(Boss* boss) {
    if (!AquasPhoto_BossReady(boss)) {
        return;
    }
    sBacoonPhotographed = true;
    gShowBossHealth = false;
    gHitCount++;
    D_ctx_80177850 = 15;
    SEQCMD_STOP_SEQUENCE(SEQ_PLAYER_BGM, 40);
    gTeamLowHealthMsgTimer = -1;
}

static void AquasPhoto_FinishExposure(void) {
    if (sBacoonPhotographed && gPlayer[0].state == PLAYERSTATE_ACTIVE && AquasPhoto_Exposure() <= 0.0f) {
        gPlayer[0].state = PLAYERSTATE_LEVEL_COMPLETE;
        gPlayer[0].csState = 0;
    }
}

/* Keep the living Bacoon in view while its message comes through. */
bool AquasPhoto_Complete(Player* player) {
    if (!AquasPhoto_Survey() || !sBacoonPhotographed) {
        return false;
    }
    sExchangeFrame++;
    if (sExchangeFrame == 3 * AQ_LINE_FRAMES) {
        AUDIO_PLAY_BGM(NA_BGM_COURSE_CLEAR);
        gLevelClearScreenTimer = 100;
    } else if (sExchangeFrame == 3 * AQ_LINE_FRAMES + 105) {
        gShowLevelClearStatusScreen = true;
    } else if (sExchangeFrame >= 3 * AQ_LINE_FRAMES + 225) {
        gShowLevelClearStatusScreen = false;
        gFillScreenRed = gFillScreenGreen = gFillScreenBlue = 0;
        gFillScreenAlphaTarget = 255;
        gFillScreenAlphaStep = 5;
        if (gFillScreenAlpha == 255) {
            gLeveLClearStatus[LEVEL_AQUAS] = Play_CheckMedalStatus(150) + 1;
            player->state = PLAYERSTATE_NEXT;
            player->csTimer = 0;
            gFadeoutType = 4;
            Audio_FadeOutAll(10);
        }
    }
    return true;
}

static void AquasPhoto_RadioPortrait(s32 speaker, f32 x, f32 y) {
    if (speaker == RCID_WOLF) {
        RCP_SetupDL(&gMasterDisp, SETUPDL_76_POINT);
        gDPSetPrimColor(gMasterDisp++, 0, 0, 255, 255, 255, 255);
        Lib_TextureRect_RGBA16(&gMasterDisp, (u16*) D_STAR_WOLF_F00B580, 44, 44, x, y, 1, 1);
    }
}

/* Got the picture. Was that a voice? */
static u16 sWolfCall[] = {
    MSGCHAR_G, MSGCHAR_o, MSGCHAR_t, MSGCHAR_SPC, MSGCHAR_t, MSGCHAR_h, MSGCHAR_e, MSGCHAR_SPC,
    MSGCHAR_p, MSGCHAR_i, MSGCHAR_c, MSGCHAR_t, MSGCHAR_u, MSGCHAR_r, MSGCHAR_e, MSGCHAR_PRD,
    MSGCHAR_NWL, MSGCHAR_W, MSGCHAR_a, MSGCHAR_s, MSGCHAR_SPC, MSGCHAR_t, MSGCHAR_h, MSGCHAR_a,
    MSGCHAR_t, MSGCHAR_SPC, MSGCHAR_a, MSGCHAR_SPC, MSGCHAR_v, MSGCHAR_o, MSGCHAR_i, MSGCHAR_c,
    MSGCHAR_e, MSGCHAR_QST, MSGCHAR_END,
};

/* Take my likeness. Leave my children in peace. */
static u16 sBacoonReply[] = {
    MSGCHAR_T, MSGCHAR_a, MSGCHAR_k, MSGCHAR_e, MSGCHAR_SPC, MSGCHAR_m, MSGCHAR_y, MSGCHAR_SPC,
    MSGCHAR_l, MSGCHAR_i, MSGCHAR_k, MSGCHAR_e, MSGCHAR_n, MSGCHAR_e, MSGCHAR_s, MSGCHAR_s,
    MSGCHAR_PRD, MSGCHAR_NWL, MSGCHAR_L, MSGCHAR_e, MSGCHAR_a, MSGCHAR_v, MSGCHAR_e, MSGCHAR_SPC,
    MSGCHAR_m, MSGCHAR_y, MSGCHAR_SPC, MSGCHAR_c, MSGCHAR_h, MSGCHAR_i, MSGCHAR_l, MSGCHAR_d,
    MSGCHAR_r, MSGCHAR_e, MSGCHAR_n, MSGCHAR_NWL, MSGCHAR_i, MSGCHAR_n, MSGCHAR_SPC, MSGCHAR_p,
    MSGCHAR_e, MSGCHAR_a, MSGCHAR_c, MSGCHAR_e, MSGCHAR_PRD, MSGCHAR_END,
};

/* You have my word. We're surfacing. */
static u16 sWolfReply[] = {
    MSGCHAR_Y, MSGCHAR_o, MSGCHAR_u, MSGCHAR_SPC, MSGCHAR_h, MSGCHAR_a, MSGCHAR_v, MSGCHAR_e,
    MSGCHAR_SPC, MSGCHAR_m, MSGCHAR_y, MSGCHAR_SPC, MSGCHAR_w, MSGCHAR_o, MSGCHAR_r, MSGCHAR_d,
    MSGCHAR_PRD, MSGCHAR_NWL, MSGCHAR_W, MSGCHAR_e, MSGCHAR_APS, MSGCHAR_r, MSGCHAR_e, MSGCHAR_SPC,
    MSGCHAR_s, MSGCHAR_u, MSGCHAR_r, MSGCHAR_f, MSGCHAR_a, MSGCHAR_c, MSGCHAR_i, MSGCHAR_n,
    MSGCHAR_g, MSGCHAR_PRD, MSGCHAR_END,
};

bool AquasPhoto_DrawExchange(void) {
    static const RadioCustomMessage dialogue[] = {
        { "WOLF", sWolfCall, RCID_WOLF, AquasPhoto_RadioPortrait },
        { "BACOON", sBacoonReply, -1, AquasPhoto_RadioPortrait },
        { "WOLF", sWolfReply, RCID_WOLF, AquasPhoto_RadioPortrait },
    };
    if (!AquasPhoto_Survey() || gGameState != GSTATE_PLAY || !sBacoonPhotographed ||
        gPlayer[0].state != PLAYERSTATE_LEVEL_COMPLETE || sExchangeFrame >= ARRAY_COUNT(dialogue) * AQ_LINE_FRAMES) {
        return false;
    }
    if (gPlayState != PLAY_PAUSE) {
        Radio_DrawCustomDialogue(&dialogue[sExchangeFrame / AQ_LINE_FRAMES], (sExchangeFrame % AQ_LINE_FRAMES) * 2);
    }
    return true;
}
