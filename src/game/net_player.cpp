#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <sstream>
#include <string>

#include "core/memory.h"
#include "game/audio.h"
#include "game/multiplayer.h"
#include "game/network.h"
#include "game/profiles.h"

namespace
{
constexpr uint16_t kPlayerClass = 1;
constexpr int32_t kLocalPlay = 3; // a party's mode for local play, where players get no voice

static_assert(sizeof(XnAddr) == sizeof(ProfileCreateArg), "a remote profile's unk30 is its peer's address");

// The session slot entry for the player, to join or to leave.
PendingSessionPlayer SlotEntry(MultiplayerObject* player, bool join, bool privateSlot)
{
    PlayerNetFields* const fields = PlayerFields(player);
    PendingSessionPlayer entry{};
    entry.joins = join ? 1 : 0;
    entry.isPrivateSlot = privateSlot ? 1 : 0;
    entry.isLocal = NetObj_IsLocal(player) ? 1 : 0;
    entry.userIndex = static_cast<uint8_t>(fields->userIndex()->vf14());
    fields->xuid()->vf15(&entry.xuid);
    return entry;
}

// Hands the entry on now, or queues it while a call is under way.
void SubmitSlotEntry(MultiplayerSession* party, const PendingSessionPlayer& entry)
{
    if (MultiplayerSession_IsBusy(party))
        party->pendingSessionPlayers.push_back(entry);
    else
        MultiplayerSession_ApplyPendingPlayer(party, &entry);
}
} // namespace

// 0x82692A68
PlayerNetObject::PlayerNetObject(MultiplayerSession* party, Profile* profile, bool privateSlot)
    : MultiplayerObject(party, kPlayerClass)
{
    this->profile = profile;
    PlayerNetFields* const fields = Fields();
    NetField_SetBytes8(fields->xuid(), reinterpret_cast<const uint8_t*>(&profile->xuid));
    uint8_t name[16] = {};
    std::memcpy(name, profile->userName.data(), std::min(profile->userName.size(), sizeof(name)));
    NetField_SetBytes16(fields->gamerTag(), name);
    NetField_SetByteInRange(fields->userIndex(), static_cast<uint8_t>(profile->padIndex));
    NetField_SetBool(fields->isPrivateSlot(), privateSlot);
    NetField_SetBool(fields->isAi(), profile->isAI != 0);
    NetField_SetBool(fields->hasGamercard(), Profile_HasGamercard(profile));
    NetField_SetBool(fields->isGuest(), profile->isGuest != 0);
    PlayerNetObject_JoinParty(this);
}

// 0x82692BD8. Without the owner's peer the profile maker gets a null address.
PlayerNetObject::PlayerNetObject(const RemoteObjectParams* params) : MultiplayerObject(params)
{
    const NetPeer* const peer = Network_FindPeer(static_cast<uint32_t>(this->fields->owner->peerId));
    const auto* const address = peer ? reinterpret_cast<const ProfileCreateArg*>(&peer->xnAddress) : nullptr;
    PlayerNetFields* const fields = Fields();
    uint64_t xuid;
    fields->xuid()->vf15(&xuid);
    const auto user = static_cast<uint8_t>(fields->userIndex()->vf14());
    profile = Profile_AcquireRemote(NetPlayer_GetName(this), &xuid, user, address);
    profile->remoteHasGamercard = static_cast<uint8_t>(fields->hasGamercard()->vf14());
    PlayerNetObject_JoinParty(this);
}

// 0x82692B70 without the free
PlayerNetObject::~PlayerNetObject()
{
    PlayerNetObject_LeaveParty(this);
}

// 0x82692B70
void PlayerNetObject::vf0(int32_t flags)
{
    this->~PlayerNetObject();
    if (flags & 1)
        Mem_Free(this);
}

// 0x824B11A0
Object* PlayerNetObject::vf1()
{
    return reinterpret_cast<Object*>(fields);
}

// 0x824B11A0
uint8_t* PlayerNetObject::vf2()
{
    return reinterpret_cast<uint8_t*>(fields);
}

// 0x826B9BD0
bool PlayerNetObject::vf3()
{
    return true;
}

// 0x826933E8. The XUID's bytes print in the Xbox's order, high byte first.
std::string PlayerNetObject::vf4(bool html)
{
    PlayerNetFields* const fields = Fields();
    uint64_t xuid;
    fields->xuid()->vf15(&xuid);
    char hex[24];
    std::snprintf(hex, sizeof(hex), "0x%016llX", static_cast<unsigned long long>(xuid));
    const char* const kind = static_cast<uint8_t>(fields->isAi()->vf14()) ? "AI" : "human";
    const char* const side = NetObj_IsLocal(this) ? "local" : "remote";
    const auto user = static_cast<unsigned long>(static_cast<uint8_t>(fields->userIndex()->vf14()));
    const std::string name = NetPlayer_GetName(this);
    std::ostringstream text;
    if (html)
        text << "<font color=blue>PLAYER</font>{<font color=green>" << name << "</font>, " << side << ", " << kind
             << ", UserIndex=" << user << ", XUID=" << hex << "}";
    else
        text << "PLAYER: {'" << name << "'" << side << ", " << kind << " , UserIndex=" << user << ", XUID=" << hex
             << "}";
    return text.str();
}

// 0x826B9BC8
bool PlayerNetObject::vf5()
{
    return false;
}

// 0x8227F418
float PlayerNetObject::vf6()
{
    return 2.0f;
}

// 0x826B9BD0
bool PlayerNetObject::vf7()
{
    return true;
}

// 0x82357AB8
NetObjOwnershipPermission PlayerNetObject::vf8()
{
    return {0, 1};
}

// 0x824E3AD0
void PlayerNetObject::vf9(NetMachine*) {}

// 0x824E3AD0
void PlayerNetObject::vf10(NetPriorityOrigin*) {}

// 0x82357AA8
NetObjHandoverPriority PlayerNetObject::vf11()
{
    return {0.0f};
}

// 0x826B9BC8
bool PlayerNetObject::vf12()
{
    return false;
}

// 0x826B9BD0
bool PlayerNetObject::vf13(NetMachine*)
{
    return true;
}

// 0x826B9BD0
uint16_t PlayerNetObject::vf14()
{
    return kPlayerClass;
}

// 0x826B9BD0
bool PlayerNetObject::vf15()
{
    return true;
}

// Slots 16 to 26 aren't in the Xbox vtable; a call through them would run whatever follows it.
bool PlayerNetObject::vf16()
{
    std::abort();
}

bool PlayerNetObject::vf17()
{
    std::abort();
}

intptr_t PlayerNetObject::vf18()
{
    std::abort();
}

bool PlayerNetObject::vf19()
{
    std::abort();
}

void PlayerNetObject::vf20()
{
    std::abort();
}

void PlayerNetObject::vf21()
{
    std::abort();
}

void PlayerNetObject::vf22()
{
    std::abort();
}

bool PlayerNetObject::vf23(int32_t)
{
    std::abort();
}

int32_t PlayerNetObject::vf24()
{
    std::abort();
}

uint32_t PlayerNetObject::vf25()
{
    std::abort();
}

bool PlayerNetObject::vf26()
{
    std::abort();
}

// 0x8235F490
void PlayerNetObject_Create(RemoteObjectParams* params)
{
    if (void* const block = Mem_Alloc(sizeof(PlayerNetObject)))
        new (block) PlayerNetObject(params);
}

// 0x82693788
void PlayerNetObject_JoinParty(PlayerNetObject* player)
{
    PlayerNetFields* const fields = player->Fields();
    if (static_cast<uint8_t>(fields->isAi()->vf14()))
        return;
    if (player->party->mode != kLocalPlay)
        VoiceChat_AddPlayer(VoiceChat_GetInstance(), player);
    MultiplayerSession_SubmitPlayerJoin(player->party, player, static_cast<uint8_t>(fields->isPrivateSlot()->vf14()) != 0);
    player->fields->owner->players.insert(player);
}

// 0x82693850. The Xbox erases what its find gives, even the end when the player isn't there.
void PlayerNetObject_LeaveParty(PlayerNetObject* player)
{
    PlayerNetFields* const fields = player->Fields();
    if (static_cast<uint8_t>(fields->isAi()->vf14()))
        return;
    if (player->party->mode != kLocalPlay)
        VoiceChat_RemovePlayer(VoiceChat_GetInstance(), player);
    MultiplayerSession_SubmitPlayerLeave(player->party, player, static_cast<uint8_t>(fields->isPrivateSlot()->vf14()) != 0);
    player->fields->owner->players.erase(player);
}

// 0x82693C90
void MultiplayerSession_SubmitPlayerJoin(MultiplayerSession* party, MultiplayerObject* player, bool privateSlot)
{
    SubmitSlotEntry(party, SlotEntry(player, true, privateSlot));
}

// 0x82693D78
void MultiplayerSession_SubmitPlayerLeave(MultiplayerSession* party, MultiplayerObject* player, bool privateSlot)
{
    SubmitSlotEntry(party, SlotEntry(player, false, privateSlot));
}
