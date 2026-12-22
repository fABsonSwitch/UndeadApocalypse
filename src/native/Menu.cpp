#ifndef UA_SERVER
#include "Menu.hpp"
#include <Windows.h>

namespace undead
{
ModMenuApi const *modMenuApi()
{
    auto dll=GetModuleHandleW(L"ModMenuBE.dll");
    if (!dll) return nullptr;
    auto get=reinterpret_cast<ModMenu_GetApiFn>(GetProcAddress(dll,"ModMenu_GetApi"));
    return get?get(MODMENU_API_VERSION):nullptr;
}
}
#endif
