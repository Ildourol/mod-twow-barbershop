#include "BarbershopCommon.h"
#include "BarbershopConfig.h"
#include "ModBarbershopMgr.h"

#ifdef MOD_TWOW_BARBERSHOP_HAS_CORE_MANAGER
#include "BarbershopMgr.h"
#endif

#include "Chat.h"
#include "GameObject.h"
#include "Opcodes.h"
#include "Player.h"
#include "ScriptObjects.h"
#include "WorldPacket.h"
#include "WorldSession.h"

#include <cstring>
#include <string>

namespace
{
    bool HandleChairUse(Player* player, GameObject* chair)
    {
        if (!player || !chair)
            return false;

        if (!sBarbershopConfig.IsEnabled() || !sBarbershopConfig.IsChairEntry(chair->GetEntry()))
            return false;

#ifdef MOD_TWOW_BARBERSHOP_HAS_CORE_MANAGER
        // The core's BarbershopMgr opens every spawn of its chair entry from
        // GameObject::Use. Returning false lets the core seat the player and
        // manage the session itself instead of opening a second session here.
        if (BarbershopMgr::IsBarberChair(chair->GetEntry()))
            return false;
#endif

        if (!player->IsAlive() || player->IsInCombat())
            return true;

        // Seat the player in the closest chair slot
        float slotX = 0.0f;
        float slotY = 0.0f;
        int32 const slot = chair->GetClosestChairSlotPosition(player, slotX, slotY);
        if (slot < 0)
        {
            ChatHandler(player).SendSysMessage("This seat is taken.");
            return true;
        }
        chair->SetChairSlotUser(slot, player->GetObjectGuid());
        player->NearTeleportTo(slotX, slotY, chair->GetPositionZ(), chair->GetOrientation(),
            TELE_TO_NOT_LEAVE_COMBAT | TELE_TO_NOT_UNSUMMON_PET);

        GameObjectInfo const* info = chair->GetGOInfo();
        uint8 chairHeight = info ? info->chair.height : 0;
        player->SetStandState(UNIT_STAND_STATE_SIT_LOW_CHAIR + chairHeight);

        // Open the barbershop session
#ifdef MOD_TWOW_BARBERSHOP_HAS_CORE_MANAGER
        sBarbershopMgr.Open(player, chair);
#else
        sModBarbershopMgr.Open(player, chair);
#endif
        return true;
    }
}

class BarberChairScript : public GameObjectScript
{
public:
    BarberChairScript() : GameObjectScript("go_barber_chair") {}

    bool OnGossipHello(Player* player, GameObject* chair) override
    {
        return HandleChairUse(player, chair);
    }
};

class BarberAllGameObjectScript : public AllGameObjectScript
{
public:
    BarberAllGameObjectScript() : AllGameObjectScript("BarberAllGameObjectScript") {}

    bool CanGameObjectGossipHello(Player* player, GameObject* go) override
    {
        if (!player || !go || go->GetGoType() != GAMEOBJECT_TYPE_CHAIR)
            return false;

        return HandleChairUse(player, go);
    }
};

class BarbershopServerScript : public ServerScript
{
public:
    BarbershopServerScript() : ServerScript("BarbershopServerScript", { SERVERHOOK_CAN_PACKET_RECEIVE }) {}

    bool CanPacketReceive(WorldSession* session, WorldPacket const& packet) override
    {
        if (!sBarbershopConfig.IsEnabled() || !session || !session->GetPlayer())
            return true;

        if (packet.GetOpcode() == CMSG_MESSAGECHAT)
        {
            try
            {
                WorldPacket copy = packet;
                copy.rpos(0);

                uint32 type = 0;
                uint32 language = 0;
                copy >> type >> language;

                if (language == LANG_ADDON)
                {
                    std::string msg;
                    if (type == CHAT_MSG_WHISPER)
                    {
                        std::string to;
                        copy >> to >> msg;
                    }
                    else if (type == CHAT_MSG_CHANNEL)
                    {
                        std::string channel;
                        copy >> channel >> msg;
                    }
                    else
                    {
                        copy >> msg;
                    }

                    size_t tabPos = msg.find('\t');
                    std::string prefix = (tabPos != std::string::npos) ? msg.substr(0, tabPos) : msg;
                    std::string payload = (tabPos != std::string::npos) ? msg.substr(tabPos + 1) : "";

                    if (prefix == Barbershop::Prefix)
                    {
                        sModBarbershopMgr.HandleAddonMessage(session->GetPlayer(), payload);
                        return false; // Intercept and consume packet, bypassing core guild drop for guildless players
                    }
                }
            }
            catch (ByteBufferException const&)
            {
            }
        }

        return true;
    }
};

class BarberPlayerScript : public PlayerScript
{
public:
    BarberPlayerScript()
        : PlayerScript("BarberPlayerScript",
            {
                PLAYERHOOK_ON_LOGOUT,
                PLAYERHOOK_ON_UPDATE,
                PLAYERHOOK_ON_ADDON_MESSAGE
            })
    {
    }

    void OnLogout(Player* player) override
    {
        sModBarbershopMgr.OnLogout(player);
    }

    void OnUpdate(Player* player, uint32 /*diff*/) override
    {
        sModBarbershopMgr.Update(player);
    }

    bool OnAddonMessage(Player* from, std::string const& msg) override
    {
        if (!from || !sBarbershopConfig.IsEnabled())
            return false;

        size_t tabPos = msg.find('\t');
        std::string prefix = (tabPos != std::string::npos) ? msg.substr(0, tabPos) : msg;
        std::string payload = (tabPos != std::string::npos) ? msg.substr(tabPos + 1) : "";

        if (prefix == Barbershop::Prefix)
        {
            return sModBarbershopMgr.HandleAddonMessage(from, payload);
        }

        return false;
    }
};

void AddBarbershopScripts()
{
    // AllGameObjectScript intercepts every configured chair entry in memory
    // without requiring a gameobject_template script_name binding.
    new BarberAllGameObjectScript();

    // Legacy/manual script_name bindings ("go_barber_chair") are only
    // registered when the database actually assigns that name. On the stock
    // world database entry 105180 has an empty script_name (the core's
    // BarbershopMgr owns it); registering unconditionally makes
    // ScriptRegistry::AddAfterDatabaseLoadScripts log
    // "Script named go_barber_chair is not assigned in the database.".
    if (sScriptMgr.GetScriptId("go_barber_chair") != 0)
        new BarberChairScript();
#ifndef MOD_TWOW_BARBERSHOP_HAS_CORE_MANAGER
    // When the core owns the barbershop protocol, it already answers
    // TW_BARBERSHOP and runs the session lifecycle; do not register a second
    // addon/player hook or the two managers would race on the same messages.
    new BarberPlayerScript();
    new BarbershopServerScript();
#endif
}
