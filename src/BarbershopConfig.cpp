#include "BarbershopConfig.h"
#include "Config/Config.h"
#include "Log.h"
#include "ObjectMgr.h"
#include "Objects/GameObjectDefines.h"

#include <algorithm>
#include <sstream>

namespace
{
    uint32 ReadCost(char const* moduleKey, char const* coreKey, int fallback)
    {
        int value = sConfig.GetIntDefault(moduleKey, sConfig.GetIntDefault(coreKey, fallback));
        return value > 0 ? static_cast<uint32>(value) : 0;
    }
}

BarbershopConfig& BarbershopConfig::Instance()
{
    static BarbershopConfig instance;
    return instance;
}

void BarbershopConfig::Load()
{
    m_enabled = sConfig.GetBoolDefault("Barbershop.Enable", true);

    // On cores with the native BarbershopMgr, pricing is owned by mangosd.conf's
    // Barbershop.Cost.* settings (the module session manager is not used).
    // Module-prefixed keys still let standalone/legacy builds configure costs
    // without duplicating the core config keys in mod-twow-barbershop.conf.
    m_costBase   = ReadCost("Barbershop.Module.Cost.Base", "Barbershop.Cost.Base", 5);
    m_costStyle  = ReadCost("Barbershop.Module.Cost.Style", "Barbershop.Cost.Style", 100);
    m_costColor  = ReadCost("Barbershop.Module.Cost.Color", "Barbershop.Cost.Color", 50);
    m_costFacial = ReadCost("Barbershop.Module.Cost.FacialHair", "Barbershop.Cost.FacialHair", 75);
    m_maxChairDistance = sConfig.GetFloatDefault("Barbershop.MaxChairDistance", 5.0f);
    if (m_maxChairDistance <= 0.0f)
        m_maxChairDistance = 5.0f;

    m_chairEntries.clear();
    std::string chairList = sConfig.GetStringDefault("Barbershop.ChairEntries", "105180");
    std::replace(chairList.begin(), chairList.end(), ',', ' ');
    std::stringstream ss(chairList);
    uint32 entry = 0;
    while (ss >> entry)
    {
        if (entry == 0 || m_chairEntries.count(entry))
            continue;

        GameObjectInfo const* info = sObjectMgr.GetGameObjectTemplate(entry);
        if (!info)
        {
            sLog.outString(">> [Barbershop] Ignoring unknown gameobject_template entry %u in Barbershop.ChairEntries.", entry);
            continue;
        }

        if (info->type != GAMEOBJECT_TYPE_CHAIR)
        {
            sLog.outString(">> [Barbershop] Ignoring gameobject_template entry %u in Barbershop.ChairEntries: type %u is not GAMEOBJECT_TYPE_CHAIR.",
                entry, info->type);
            continue;
        }

        m_chairEntries.insert(entry);
    }

    if (m_chairEntries.empty())
        m_chairEntries.insert(105180);

    sLog.outString(">> [Barbershop] Configuration loaded: Enabled=%d, Chairs=%u, CostBase=%u, MaxDistance=%.1f",
        m_enabled ? 1 : 0, static_cast<unsigned>(m_chairEntries.size()), m_costBase, m_maxChairDistance);
}

bool BarbershopConfig::IsChairEntry(uint32 entry) const
{
    return m_chairEntries.find(entry) != m_chairEntries.end();
}
