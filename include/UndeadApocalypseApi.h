#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define UA_PRESENTATION_VERSION 1u
enum UaMotionV1 {
    UA_MOTION_NONE = 0, UA_MOTION_VANILLA = 1, UA_MOTION_BUNDLED = 2,
    UA_MOTION_EXTERNAL = 3, UA_MOTION_ACTIONS = 4
};
enum UaVisualFlagsV1 {
    UA_SKINS = 1u, UA_ENTITY = 2u, UA_EMISSIVE = 4u, UA_MISSING_LIMBS = 8u,
    UA_VOICES = 16u, UA_CUSTOM_ANIMATIONS_DISABLED = 32u
};
typedef struct UaPresentationV1 {
    uint32_t family;  /* zombie 0, husk 1, drowned 2, zombie villager 3 */
    uint32_t flags;
    uint32_t motion;  /* UaMotionV1 */
    int32_t skinBase; /* subtract from SkinId for the one-based slot, zero if unused */
} UaPresentationV1;

/* Returns 1 for a recognized family after stack selection. Input length in
   bytes, excluding any terminator. The caller owns both buffers. */
typedef int32_t (*UaQueryV1)(const char*,uint32_t,UaPresentationV1*,uint32_t);
typedef struct UaApiV1 {
    uint32_t version;
    uint32_t size;
    UaQueryV1 query;
} UaApiV1;
typedef const UaApiV1* (*UaGetApiFn)(uint32_t);

#ifdef __cplusplus
}
#endif
