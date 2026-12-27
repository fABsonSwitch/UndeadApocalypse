#ifndef UA_SERVER
#include "Presentation.hpp"

extern "C" __declspec(dllexport) UaApiV1 const* fABsUndeadApocalypse_GetApi(uint32_t version)
{
    return undead::presentation::api(version);
}
#endif
