/* Aquarium wildlife, including the event-scripted species. */
#include "assets/ast_common.h"
#include "assets/ast_star_wolf.h"
#include "port/audio/CrewChatter.h"
#include <string.h>

enum { AQ_RAPID_FRAMES = 90, AQ_CALM_FRAMES = 45 };
typedef struct {
    u32 generation;
    bool seen;
    s32 lastPhoto;
    s32 calmTimer;
} AquasPhotoSubject;

static AquasPhotoSubject sSubjects[ARRAY_COUNT(gActors)];
static bool sBacoonPhotographed;
static bool sBacoonSettled;
static f32 sBacoonViewBlend;
static s32 sExchangePage;
static s32 sExchangeFrame;
static s32 sExchangeLength;
static s32 sExchangeVisible;
static u16 sExchangeText[96];

static bool AquasPhoto_Survey(void) {
    return gCurrentLevel == LEVEL_AQUAS && !gVersusMode;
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
    sBacoonSettled = false;
    sBacoonViewBlend = 0.0f;
    sExchangePage = 0;
    sExchangeFrame = 0;
    sExchangeLength = 0;
    sExchangeVisible = 0;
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

bool AquasPhoto_RecordCreature(Actor* actor, bool rapid) {
    AquasPhotoSubject* subject = AquasPhoto_Subject(actor);
    bool firstPhoto = !subject->seen;
    bool defensive = actor->obj.id == OBJ_ACTOR_AQ_SQUID || actor->obj.id == OBJ_ACTOR_AQ_OYSTER;
    if (subject->seen && defensive && rapid && gGameFrameCount - subject->lastPhoto < AQ_RAPID_FRAMES &&
        Rand_ZeroOne() < 0.5f) {
        subject->calmTimer = AQ_CALM_FRAMES;
    }
    subject->seen = true;
    subject->lastPhoto = gGameFrameCount;
    return firstPhoto;
}

static bool AquasPhoto_CanAttack(const Actor* actor) {
    return !AquasPhoto_Survey() || (!sBacoonPhotographed && AquasPhoto_Subject(actor)->calmTimer > 0);
}

bool AquasPhoto_PassiveContact(const Actor* actor) {
    if (!AquasPhoto_Survey()) {
        return false;
    }
    if (actor->obj.id == OBJ_ACTOR_AQ_PEARL || actor->obj.id == OBJ_ACTOR_255) {
        return sBacoonPhotographed;
    }
    return (AquasPhoto_IsCreature(actor) || actor->obj.id == OBJ_ACTOR_256 ||
            actor->obj.id == OBJ_ACTOR_257) && !AquasPhoto_CanAttack(actor);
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
    gRadioState = 0;
    Audio_ClearVoice();
    SEQCMD_STOP_SEQUENCE(SEQ_PLAYER_BGM, 40);
    SEQCMD_STOP_SEQUENCE(SEQ_PLAYER_FANFARE, 40);
    gTeamLowHealthMsgTimer = -1;
}

enum { AQ_RADIO_BACOON = -1, AQ_RADIO_PAGE_HOLD = 32 };

typedef struct {
    const char* name;
    s32 speaker;
    const char* text;
    s32 holdFrames;
} AquasRadioPage;

static const AquasRadioPage sAquasExchange[] = {
    { "WOLF", RCID_FOX, "I got a photo of the creature!\nAre y'all seeing this?", 60 },
    { "BACOON", AQ_RADIO_BACOON, "Invaders! Go... Away! If you\nshoot at me I will fuck you\nup!", 0 },
    { "WOLF", RCID_FOX, "Oh great, it talks!", 0 },
    { "KRYSTAL", RCID_PEPPY, "It ... what? Wolf's got\ndamned nitrogen narcosis!", 30 },
    { "KAMI", RCID_SLIPPY, "Wait a minute, what if it's\ntelepathic? This is good!", 0 },
    { "KAMI", RCID_SLIPPY, "Wolf: express that you mean\nno harm, and then surface\nslowly.", 0 },
    { "BACOON", AQ_RADIO_BACOON, "You are not firing?", 0 },
    { "WOLF", RCID_FOX, "Easy there, we are just here\nto take pictures of the\npollution, I was just leaving.", 0 },
    { "BACOON", AQ_RADIO_BACOON, "Taking ... my picture? Not\nfor hydrocarbon speculation?", 0 },
    { "WOLF", RCID_FOX, "I know some of those words,\nbut really, I am here just to\ntake pictures.", 0 },
    { "WOLF", RCID_FOX, "The sub has no weapons.", 0 },
};

static u16 AquasPhoto_RadioGlyph(char ch) {
    if (ch >= 'A' && ch <= 'Z') return MSGCHAR_A + ch - 'A';
    if (ch >= 'a' && ch <= 'z') return MSGCHAR_a + ch - 'a';
    switch (ch) {
        case '\n': return MSGCHAR_NWL;
        case '!': return MSGCHAR_EXM;
        case '?': return MSGCHAR_QST;
        case ',': return MSGCHAR_CMA;
        case '.': return MSGCHAR_PRD;
        case '\'': return MSGCHAR_APS;
        case ':': return MSGCHAR_CLN;
        default: return MSGCHAR_SPC;
    }
}

bool AquasPhoto_ExchangeActive(void) {
    return gGameState == GSTATE_PLAY && AquasPhoto_Survey() && sBacoonPhotographed &&
           gPlayer[0].state == PLAYERSTATE_ACTIVE;
}

static Boss* AquasPhoto_EncounterBoss(void) {
    Boss* boss = &gBosses[0];
    if (AquasPhoto_ExchangeActive() && boss->obj.status == OBJ_ACTIVE && boss->obj.id == OBJ_BOSS_AQ_BACOON) {
        return boss;
    }
    return NULL;
}

static void AquasPhoto_UpdateExchange(Player* player) {
    if (!AquasPhoto_ExchangeActive()) {
        return;
    }
    if (sExchangePage == ARRAY_COUNT(sAquasExchange)) {
        // Match the stock handoff to the surface sequence, after fading out of playable Aquas.
        gFillScreenRed = gFillScreenGreen = gFillScreenBlue = 0;
        gFillScreenAlphaTarget = 255;
        gFillScreenAlphaStep = 8;
        if (gFillScreenAlpha == 255) {
            gRadioState = 0;
            player->state = PLAYERSTATE_LEVEL_COMPLETE;
            player->csState = 10;
            gCsFrameCount = 280;
        }
        return;
    }

    const AquasRadioPage* page = &sAquasExchange[sExchangePage];
    if (sExchangeFrame == 0) {
        sExchangeLength = strlen(page->text);
        for (s32 i = 0; i < sExchangeLength; i++) {
            sExchangeText[i] = AquasPhoto_RadioGlyph(page->text[i]);
        }
        sExchangeText[sExchangeLength] = MSGCHAR_END;
        sExchangeVisible = 0;
    }

    s32 ticksPerGlyph = page->speaker == AQ_RADIO_BACOON ? 2 : 1;
    s32 visible = MIN(sExchangeLength, sExchangeFrame / ticksPerGlyph + 1);
    if (visible > sExchangeVisible && page->speaker == AQ_RADIO_BACOON) {
        AquasPhoto_BacoonBlip(sExchangeText[visible - 1]);
    }
    sExchangeVisible = visible;
    s32 holdFrames = page->holdFrames > 0 ? page->holdFrames : AQ_RADIO_PAGE_HOLD;
    s32 pageFrames = sExchangeLength * ticksPerGlyph + holdFrames;
    if (++sExchangeFrame >= pageFrames) {
        if ((sExchangePage == ARRAY_COUNT(sAquasExchange) - 1) && !sBacoonSettled && AquasPhoto_EncounterBoss()) {
            sExchangeFrame = pageFrames;
            return;
        }
        sExchangePage++;
        sExchangeFrame = 0;
    }
}

static void AquasPhoto_RadioPortrait(s32 speaker, f32 x, f32 y) {
    const char* textureName = NULL;
    bool talking = sExchangeVisible < sExchangeLength && (sExchangeFrame & 4);
    switch (speaker) {
        case RCID_FOX:
            textureName = talking ? "roster/wolf/v0/portrait-open" : "roster/wolf/v0/portrait";
            break;
        case RCID_PEPPY:
            textureName = talking ? "roster/krystal/v0/portrait-open" : "roster/krystal/v0/portrait";
            break;
        case RCID_SLIPPY:
            textureName = talking ? "roster/kami/v0/portrait-open" : "roster/kami/v0/portrait";
            break;
    }
    u16* portrait = textureName ? ResourceGetDataByName(textureName) : (u16*) D_1008D60;
    if (!portrait) portrait = (u16*) D_STAR_WOLF_F00B580;

    RCP_SetupDL(&gMasterDisp, SETUPDL_76_POINT);
    gDPSetPrimColor(gMasterDisp++, 0, 0, 255, 255, 255, 255);
    Lib_TextureRect_RGBA16(&gMasterDisp, portrait, 44, 44, x, y, 1, 1);
}

bool AquasPhoto_DrawExchange(void) {
    if (!AquasPhoto_ExchangeActive()) {
        return false;
    }
    if (gPlayState != PLAY_PAUSE && sExchangeFrame > 0 && sExchangePage < ARRAY_COUNT(sAquasExchange)) {
        const AquasRadioPage* page = &sAquasExchange[sExchangePage];
        RadioCustomMessage dialogue = { page->name, sExchangeText, page->speaker, AquasPhoto_RadioPortrait, 7.05f };
        Radio_DrawCustomDialogue(&dialogue, sExchangeVisible);
        if (page->speaker != AQ_RADIO_BACOON) {
            CrewChatter_Observe(page->speaker, page, sExchangeVisible, sExchangeText[sExchangeVisible - 1],
                                gVolumeSettings[AUDIO_TYPE_VOICE] / 99.0f);
        }
    }
    return true;
}
