#ifndef AQUAS_ENCOUNTERS_H
#define AQUAS_ENCOUNTERS_H
#include "sf64object.h"
#include "sf64player.h"

bool AquasPhoto_IsCreature(const Actor* actor);
bool AquasPhoto_BossReady(const Boss* boss);
void AquasPhoto_RecordCreature(Actor* actor, bool rapid);
void AquasPhoto_RecordBoss(Boss* boss);
void AquasPhoto_ResetEncounters(void);
void AquasPhoto_UpdateTemper(const Actor* actor);
bool AquasPhoto_PassiveContact(const Actor* actor);
bool AquasPhoto_DrawExchange(void);
bool AquasPhoto_Complete(Player* player);

#endif
