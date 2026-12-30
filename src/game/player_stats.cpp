#include "game/player_stats.h"

#include "game/actor_drone.h"

const float kPlayerStatBounds[31][2] = { // 0x82100658
    {1.0f, 1.0f},  {0.0f, 100.0f}, {0.0f, 100.0f}, {0.0f, 100.0f}, {0.0f, 100.0f}, {0.0f, 100.0f},
    {0.0f, 100.0f}, {0.0f, 100.0f}, {0.0f, 50.0f},  {0.0f, 50.0f},  {0.0f, 50.0f},  {0.0f, 50.0f},
    {0.0f, 100.0f}, {0.0f, 500.0f}, {0.0f, 500.0f}, {0.0f, 500.0f}, {0.0f, 500.0f}, {0.0f, 15000.0f},
    {0.0f, 15000.0f}, {0.0f, 15000.0f}, {0.0f, 15000.0f}, {0.0f, 15000.0f}, {0.0f, 15000.0f},
    {0.0f, 15000.0f}, {0.0f, 15000.0f}, {0.0f, 200.0f}, {0.0f, 200.0f}, {0.0f, 100.0f}, {0.0f, 100.0f},
    {0.0f, 50.0f},  {0.0f, 50.0f},
};

// 0x823D09D0. The entity's stat: from its stat sheet row while statRow is set, else halfway between the bounds.
float Entity_GetStat(const Entity* entity, uint8_t stat)
{
    if (const uint16_t row = entity->statRow)
        return static_cast<const float*>(entity->statLevel->statSheet)[48 * row + stat - 33];
    const float* const bounds = kPlayerStatBounds[stat - 1];
    return (bounds[1] - bounds[0]) * 0.5f + bounds[0];
}

// 0x82279920. Sets the mind's health and maxHealth to the value and clears regenerationDelay and holdsRegeneration.
// With isRecovering set, it also lowers all the invulnerableCounts and clears it.
void actorBody_SetFullHealth(ActorBody* mind, float value)
{
    mind->health = value;
    mind->maxHealth = value;
    mind->holdsRegeneration = 0;
    mind->regenerationDelay = 0.0f;
    if (mind->isRecovering)
    {
        actorBody_RemoveInvulnerability(mind, 63);
        mind->isRecovering = 0;
    }
}

// 0x823CEDC8. Sets the upgrade's level (0 speed, 1 stamina, 2 strength) and the stats that follow from it.
void actorBody_SetGymLevel(ActorBody* mind, uint32_t kind, int32_t level)
{
    mind->gymLevels[kind] = level;
    const Entity* const entity = mind->entity;
    if (kind == 0)
    {
        const float speed = Entity_GetStat(entity, static_cast<uint8_t>(level + 1));
        mind->runSpeed = speed;
        mind->baseRunSpeed = speed;
        mind->swimSpeed = Entity_GetStat(entity, static_cast<uint8_t>(level + 9));
        mind->surfaceSwimSpeed = Entity_GetStat(entity, static_cast<uint8_t>(level + 5));
    }
    else if (kind == 1)
    {
        const auto stamina = static_cast<int32_t>(Entity_GetStat(entity, static_cast<uint8_t>(level + 14)));
        actorBody_SetFullHealth(mind, static_cast<float>(stamina));
    }
    else if (kind < 3 && mind->capsule)
    {
        const float second = Entity_GetStat(entity, static_cast<uint8_t>(2 * level + 19));
        if (ActorWrenchCarry* const body = mind->capsule->carry)
        {
            body->fullStrengthMass = Entity_GetStat(entity, static_cast<uint8_t>(2 * (level + 9)));
            body->leastStrengthMass = second;
        }
    }
}
