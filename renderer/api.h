#pragma once
#include <math.h>
#include <stdint.h>
// Single-producer, normalized coordinates. Text uses RGBA and UTF-16.
struct HudApi {
    void (*rect)(float,float,float,float,uint32_t);
    void (*text)(const wchar_t*,float,float,float,uint32_t,int,int);
    void (*publish)();
    void (*clear)();
    void (*handset)(float,float,float,float);
    void (*badge)(float,float,float,float);
    void (*portrait)(uint64_t,float,float,float,float,float,float,float,float);
    void (*licensePaper)(float,float,float,float);
};
using StartHud = const HudApi* (*)(const wchar_t*);

// 0.8.2 optional export "FlorinidaPoints": icons floating over places in the world. The script sends the whole
// list every frame (at most 8); they disappear 150 ms after the last call.
enum FlorinidaPointIcon : uint32_t { FlorinidaPointClock, FlorinidaPointPistol, FlorinidaPointShirt, FlorinidaPointCar, FlorinidaPointWrench,
    FlorinidaPointEvidence, FlorinidaPointAlert };
struct FlorinidaPoint {
    float x, y;                        // normalized screen position of the centre
    float size;                        // diameter as a fraction of the screen height
    float alpha;                       // 0..1
    uint32_t icon;                     // FlorinidaPointIcon
};

// 0.8.2 optional export "FlorinidaDashUnits": the patrol car's radar and, above it, the plate reader. Same thread and
// moment as FlorinidaRadial; the payload is copied. Speeds below 0 leave their window blank.
struct FlorinidaDashPayload {
    uint32_t size;                     // sizeof(FlorinidaDashPayload)
    float x, y, w;                     // the radar's top left corner and width, normalized
    float readerY;                     // the plate reader's top; same left edge and width
    int32_t target[2], closing[2];     // front and rear antenna; closing 1, away -1, unknown 0
    int32_t patrol;
    int32_t locked, lockedRow, lockedClosing; // locked speed and the antenna that had it
    wchar_t plate[2][12], lockedPlate[12];
    int32_t limit;                     // auto lock speed, 0 while it is off
};
using FlorinidaDashFn = int (*)(const FlorinidaDashPayload*);
// Heights of the two cases for a width of 1.
inline constexpr float FlorinidaRadarAspect = 185.f / 620.f, FlorinidaReaderAspect = 132.f / 620.f;

// 0.8.0 radial action wheel, an optional separate export (HudApi above is unchanged).
// Resolve with GetProcAddress(renderer,"FlorinidaRadial"); an older renderer has none, so null means
// "no wheel". Call it on the same thread as HudApi, between drawing and HudApi::publish. The renderer
// copies the payload at once: the caller may reuse or free it on return. Returns 1 if queued, 0 if
// refused (null, other version or smaller size). The wheel is centred, 64% of the shorter screen side.
enum : uint32_t {
    FlorinidaRadialVersion = 1,
    FlorinidaRadialSlots = 8,          // fixed: slot 0 at 12 o'clock, then clockwise, 45 degrees each
    FlorinidaRadialEnabled = 1u,       // FlorinidaRadialSlot::flags
    FlorinidaRadialController = 1u,    // FlorinidaRadialPayload::flags: default footer names the pad cancel
};
// Icons drawn by the renderer. Unknown values draw no glyph.
enum FlorinidaRadialIcon : uint32_t {
    FlorinidaIconNone, FlorinidaIconIdCard, FlorinidaIconPersonOut, FlorinidaIconSearchVehicle,
    FlorinidaIconTowHook, FlorinidaIconEndStop, FlorinidaIconTablet, FlorinidaIconPatrolCar, FlorinidaIconPlate,
    FlorinidaIconFreeze, FlorinidaIconCuffs, FlorinidaIconSearchPerson, FlorinidaIconEscort, FlorinidaIconSeat,
    FlorinidaIconMedical, FlorinidaIconHelicopter, FlorinidaIconRoadblock, FlorinidaIconTalk,
    FlorinidaIconDog, FlorinidaIconPaw,  // 0.8.0 K9; appended so earlier values keep their numbers
    // R30: own drawings for Pull Over, Find a new spot and the dog orders. An older renderer shows these without an icon.
    FlorinidaIconPullOver, FlorinidaIconNewSpot, FlorinidaIconDogSit, FlorinidaIconDogStay, FlorinidaIconDogLie,
    FlorinidaIconDogLeap,
    FlorinidaIconTicket, FlorinidaIconEvidence, FlorinidaIconCamera, FlorinidaIconRadar, FlorinidaIconLock, // 0.8.2, appended likewise
    FlorinidaIconCount
};
// Plain values only (no pointers): NUL-terminated UTF-16; text past the array is never read.
struct FlorinidaRadialSlot {
    uint32_t icon;                     // FlorinidaRadialIcon
    uint32_t flags;                    // FlorinidaRadialEnabled; a disabled slot is drawn muted
    wchar_t label[32];
};
struct FlorinidaRadialPayload {
    uint32_t version;                  // FlorinidaRadialVersion
    uint32_t size;                     // sizeof(FlorinidaRadialPayload)
    int32_t selected;                  // -1 none, else 0..7
    uint32_t flags;                    // FlorinidaRadialController
    wchar_t context[32];               // hub, gold, drawn upper case ("Traffic stop")
    wchar_t title[48];                 // hub, white; empty: the selected slot's label
    wchar_t target[48];                // hub, muted ("Driver"); may be empty
    wchar_t footer[48];                // empty: "Release to select    Esc to cancel" (or B with Controller)
    FlorinidaRadialSlot slots[FlorinidaRadialSlots];
};
static_assert(sizeof(wchar_t) == 2 && sizeof(FlorinidaRadialSlot) == 72 && sizeof(FlorinidaRadialPayload) == 944,
              "FlorinidaRadial payload layout is fixed");
using FlorinidaRadialFn = int (*)(const FlorinidaRadialPayload*);

// The slot under a direction from the wheel centre in screen axes (+x right, +y down): 0 at 12 o'clock,
// clockwise, each slot centred on its direction. -1 inside deadZone (same units as dx, dy) or for NaN.
inline int FlorinidaRadialSector(float dx, float dy, float deadZone) {
    if (!(dx * dx + dy * dy > deadZone * deadZone)) return -1;
    const float pi = 3.14159265358979f;
    float a = atan2f(dx, -dy);         // 0 up, clockwise positive
    if (a < 0) a += 2 * pi;
    return static_cast<int>((a + pi / 8) / (pi / 4)) % 8;
}
