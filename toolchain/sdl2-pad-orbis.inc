/* PS4 (Orbis) DualShock 4 through libScePad.
 * Adaptation PS4 Kit: each opened standard port has exactly one owner.
 * Logical user slots persist while a controller sleeps, not across SDL quit.
 * A failed native read is not proof of disconnection. Battery and transport
 * are not measured by this driver. Report only successful native connection
 * samples to SDL; physical hotplug remains to test on the console.
 */
#include "SDL_error.h"
#include "SDL_events.h"
#include "SDL_joystick.h"
#include "SDL_log.h"
#include "SDL_timer.h"
#include "../SDL_sysjoystick.h"
#include "../SDL_joystick_c.h"
#include "../usb_ids.h"

#include <stdarg.h>
#include <stdint.h>

#include <orbis/Pad.h>
#include <orbis/UserService.h>

#include <ps4-kit/pad.h>

#define ORBIS_PAD_NAME       "PS4 Controller"
#define ORBIS_PAD_MAX        ORBIS_USER_SERVICE_MAX_LOGIN_USERS
#define ORBIS_PAD_NBUTTONS   12
#define ORBIS_PAD_NAXES      6

/* The Bluetooth bus and a DualShock 4 VID/PID in the GUID make
   SDL_GameControllerGetType() report SDL_CONTROLLER_TYPE_PS4. The GUID string is
   "050000004c050000c405000000000000" (CRC field zeroed, as the database expects). */
#define ORBIS_PAD_BUS        SDL_HARDWARE_BUS_BLUETOOTH
#define ORBIS_PAD_VENDOR     USB_VENDOR_SONY
#define ORBIS_PAD_PRODUCT    USB_PRODUCT_SONY_DS4

static const uint32_t orbis_button_map[ORBIS_PAD_NBUTTONS] = {
    ORBIS_PAD_BUTTON_CROSS,
    ORBIS_PAD_BUTTON_CIRCLE,
    ORBIS_PAD_BUTTON_SQUARE,
    ORBIS_PAD_BUTTON_TRIANGLE,
    ORBIS_PAD_BUTTON_L1,
    ORBIS_PAD_BUTTON_R1,
    ORBIS_PAD_BUTTON_L3,
    ORBIS_PAD_BUTTON_R3,
    ORBIS_PAD_BUTTON_OPTIONS,
    ORBIS_PAD_BUTTON_TOUCH_PAD,
    ORBIS_PAD_BUTTON_L2,
    ORBIS_PAD_BUTTON_R2
};

typedef struct OrbisPadSlot
{
    int32_t user_id;
    int32_t handle;
    SDL_bool occupied, owned, tried_open;
    Uint32 last_open;
    int32_t open_error;
    SDL_JoystickID instance_id;
    SDL_bool connected;      /* as last reported by scePadReadState */
    SDL_bool connection_known;
    SDL_bool announced;
    SDL_bool opened;
    SDL_bool vibration_uncertain;
    SDL_bool read_failing;   /* last scePadReadState returned an error */
    OrbisPadVibeParam vibe;
} OrbisPadSlot;

static OrbisPadSlot orbis_pads[ORBIS_PAD_MAX];
static int orbis_num_pads = 0; /* owned native handles */
static OrbisPadSlot *orbis_visible[ORBIS_PAD_MAX];
static int orbis_visible_count;
static Uint32 orbis_last_detect, orbis_last_users;
static SDL_bool orbis_list_failed;

static void ORBISPAD_StopRumble(OrbisPadSlot *slot);
static void ORBISPAD_ReportReleased(SDL_Joystick *joystick);
static SDL_bool orbis_pad_lib_up = SDL_FALSE;
static SDL_bool orbis_driver_active = SDL_FALSE;
static SDL_bool orbis_close_uncertain = SDL_FALSE;

static void ORBISPAD_Log(const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(1);
static void ORBISPAD_Log(const char *fmt, ...)
{
    char line[256];
    va_list ap;

    va_start(ap, fmt);
    SDL_vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);

    SDL_Log("SDL_ORBIS_PAD: %s", line);
}

static SDL_bool ORBISPAD_ValidUser(int32_t user_id)
{
    return user_id >= 0 && user_id != ORBIS_USER_SERVICE_USER_ID_SYSTEM;
}

static void ORBISPAD_TryOpen(OrbisPadSlot *slot, Uint32 now)
{
    int32_t handle;
    if (slot->owned || orbis_close_uncertain ||
        (slot->tried_open && now - slot->last_open < 5000)) {
        return;
    }
    slot->last_open = now;
    handle = scePadOpen(slot->user_id, ORBIS_PAD_PORT_TYPE_STANDARD, 0, NULL);
    if (handle < 0) {
        if (!slot->tried_open || slot->open_error != handle) {
            ORBISPAD_Log("scePadOpen failed: 0x%08x", (unsigned)handle);
        }
        slot->tried_open = SDL_TRUE;
        slot->open_error = handle;
        /* ALREADY_OPENED may belong to another component; never borrow it. */
        return;
    }
    if (slot->tried_open) {
        ORBISPAD_Log("scePadOpen recovered");
    }
    slot->owned = SDL_TRUE;
    slot->handle = handle;
    orbis_num_pads++;
}

static void ORBISPAD_AddSlot(int32_t user_id, Uint32 now)
{
    int i, free_index = -1;
    OrbisPadSlot *slot;
    if (!ORBISPAD_ValidUser(user_id)) {
        return;
    }
    for (i = 0; i < ORBIS_PAD_MAX; ++i) {
        if (orbis_pads[i].occupied && orbis_pads[i].user_id == user_id) {
            ORBISPAD_TryOpen(&orbis_pads[i], now);
            return;
        }
        if (!orbis_pads[i].occupied && free_index < 0) {
            free_index = i;
        }
    }
    if (free_index < 0 || orbis_close_uncertain) {
        return;
    }
    slot = &orbis_pads[free_index];
    SDL_zero(*slot);
    slot->occupied = SDL_TRUE;
    slot->user_id = user_id;
    ORBISPAD_TryOpen(slot, now);
}

/* SDL serializes Init/Detect/Update under its joystick lock. Native slots
 * never move, whereas visible indices compact only on a real removal and
 * new instances append to the list. */
static OrbisPadSlot *ORBISPAD_Device(int index)
{
    if (index < 0 || index >= orbis_visible_count) {
        return NULL;
    }
    return orbis_visible[index];
}

static void ORBISPAD_Announce(OrbisPadSlot *slot)
{
    if (slot->announced) {
        return;
    }
    ORBISPAD_StopRumble(slot); /* bounded retry of an uncertain stop on reconnect */
    slot->instance_id = SDL_GetNextJoystickInstanceID();
    slot->announced = SDL_TRUE;
    orbis_visible[orbis_visible_count++] = slot;
    SDL_PrivateJoystickAdded(slot->instance_id);
}

static void ORBISPAD_Withdraw(OrbisPadSlot *slot)
{
    int i;
    const SDL_JoystickID removed_id = slot->instance_id;
    if (!slot->announced) {
        return;
    }
    ORBISPAD_StopRumble(slot);
    for (i = 0; i < orbis_visible_count; ++i) {
        if (orbis_visible[i] == slot) {
            for (; i + 1 < orbis_visible_count; ++i) {
                orbis_visible[i] = orbis_visible[i+1];
            }
            orbis_visible[--orbis_visible_count] = NULL;
            break;
        }
    }
    slot->announced = SDL_FALSE;
    slot->opened = SDL_FALSE;
    SDL_PrivateJoystickRemoved(removed_id);
}

/* Read errors release input for an opened instance without inventing a
 * physical removal. Only successful samples change the visible device list. */
static SDL_bool ORBISPAD_ReadSlot(OrbisPadSlot *slot, OrbisPadData *data, SDL_Joystick *joystick)
{
    int32_t rc;
    SDL_zero(*data);
    rc = scePadReadState(slot->handle, data);
    if (rc < 0) {
        if (!slot->read_failing) {
            ORBISPAD_Log("scePadReadState failed: 0x%08x", (unsigned)rc);
            slot->read_failing = SDL_TRUE;
            if (joystick) {
                ORBISPAD_ReportReleased(joystick);
            }
        }
        return SDL_FALSE;
    }
    if (slot->read_failing) {
        ORBISPAD_Log("scePadReadState recovered");
        slot->read_failing = SDL_FALSE;
    }

    slot->connection_known = SDL_TRUE;
    slot->connected = data->connected ? SDL_TRUE : SDL_FALSE;
    if (slot->connected) {
        ORBISPAD_Announce(slot);
    } else {
        if (slot->announced && joystick) {
            ORBISPAD_ReportReleased(joystick);
        }
        ORBISPAD_Withdraw(slot);
    }
    return slot->connected;
}

static void ORBISPAD_CloseSlot(OrbisPadSlot *slot)
{
    if (slot->owned) {
        int32_t rc;
        if (slot->announced) {
            ORBISPAD_Withdraw(slot);
        } else {
            ORBISPAD_StopRumble(slot);
        }
        rc = scePadClose(slot->handle);
        if (rc < 0) {
            orbis_close_uncertain = SDL_TRUE;
            ORBISPAD_Log("scePadClose failed: 0x%08x; no reopen", (unsigned)rc);
        }
        --orbis_num_pads;
    }
    SDL_zero(*slot);
}

static SDL_bool ORBISPAD_UserListed(const OrbisUserServiceLoginUserIdList *users, int32_t id)
{
    int i;
    for (i = 0; i < ORBIS_PAD_MAX; ++i) {
        if (users->userId[i] == id) {
            return SDL_TRUE;
        }
    }
    return SDL_FALSE;
}

static int32_t ORBISPAD_ReadUsers(OrbisUserServiceLoginUserIdList *users)
{
    int i;
    for (i = 0; i < ORBIS_PAD_MAX; ++i) {
        users->userId[i] = ORBIS_USER_SERVICE_USER_ID_INVALID;
    }
    return sceUserServiceGetLoginUserIdList(users);
}

/* Only a successful authoritative list can retire a user. A partial failed
 * call is not a logout. Slots never move, even if a different user arrives. */
static void ORBISPAD_SyncUsers(const OrbisUserServiceLoginUserIdList *users, Uint32 now)
{
    int i;
    for (i = 0; i < ORBIS_PAD_MAX; ++i) {
        OrbisPadSlot *slot = &orbis_pads[i];
        if (slot->occupied && !ORBISPAD_UserListed(users, slot->user_id)) {
            ORBISPAD_CloseSlot(slot);
        }
    }
    for (i = 0; i < ORBIS_PAD_MAX; ++i) {
        ORBISPAD_AddSlot(users->userId[i], now);
    }
}

static int ORBISPAD_JoystickInit(void)
{
    OrbisUserServiceInitializeParams params;
    OrbisUserServiceLoginUserIdList users;
    int32_t user_rc, pad_rc, initial_rc, list_rc;
    int32_t initial_user = ORBIS_USER_SERVICE_USER_ID_INVALID;
    int i;
    Uint32 now;

    if (orbis_close_uncertain) {
        return SDL_SetError("Previous Orbis pad close failed, ownership uncertain");
    }
    if (!orbis_pad_lib_up) {
        SDL_zero(params);
        params.priority = ORBIS_KERNEL_PRIO_FIFO_LOWEST;
        user_rc = sceUserServiceInitialize(&params);
        if (user_rc < 0 && user_rc != (int32_t)ORBIS_USER_SERVICE_ERROR_ALREADY_INITIALIZED) {
            return SDL_SetError("sceUserServiceInitialize failed: 0x%08x", (unsigned)user_rc);
        }
        pad_rc = scePadInit();
        if (pad_rc < 0) {
            return SDL_SetError("scePadInit failed: 0x%08x", (unsigned)pad_rc);
        }
        orbis_pad_lib_up = SDL_TRUE;
    }

    now = SDL_GetTicks();
    initial_rc = sceUserServiceGetInitialUser(&initial_user);
    list_rc = ORBISPAD_ReadUsers(&users);
    if (list_rc < 0 && initial_rc < 0) {
        return SDL_SetError("Orbis user enumeration failed: 0x%08x / 0x%08x",
                            (unsigned)initial_rc, (unsigned)list_rc);
    }
    if (initial_rc >= 0 && (list_rc < 0 || ORBISPAD_UserListed(&users, initial_user))) {
        ORBISPAD_AddSlot(initial_user, now);
    } else if (initial_rc < 0) {
        ORBISPAD_Log("sceUserServiceGetInitialUser failed: 0x%08x", (unsigned)initial_rc);
    }
    orbis_list_failed = list_rc < 0;
    if (list_rc >= 0) {
        ORBISPAD_SyncUsers(&users, now);
    } else {
        ORBISPAD_Log("sceUserServiceGetLoginUserIdList failed: 0x%08x", (unsigned)list_rc);
    }

    for (i = 0; i < ORBIS_PAD_MAX; i++) {
        OrbisPadData data;
        if (orbis_pads[i].owned) {
            ORBISPAD_ReadSlot(&orbis_pads[i], &data, NULL);
        }
    }
    orbis_last_users = orbis_last_detect = now;
    orbis_driver_active = SDL_TRUE;
    ORBISPAD_Log("init: %d native port(s), %d connected", orbis_num_pads, orbis_visible_count);
    return 0;
}

static int ORBISPAD_JoystickGetCount(void)
{
    return orbis_visible_count;
}

static void ORBISPAD_JoystickDetect(void)
{
    int i;
    const Uint32 now = SDL_GetTicks();
    if (!orbis_driver_active) {
        return;
    }
    /* Unsigned subtraction tolerates the 32-bit SDL tick wrap. Open
     * instances are sampled by Update; only other ports need polling. */
    if (now - orbis_last_users >= 1000) {
        OrbisUserServiceLoginUserIdList users;
        int32_t rc;
        orbis_last_users = now;
        rc = ORBISPAD_ReadUsers(&users);
        if (rc >= 0) {
            if (orbis_list_failed) {
                ORBISPAD_Log("sceUserServiceGetLoginUserIdList recovered");
            }
            orbis_list_failed = SDL_FALSE;
            ORBISPAD_SyncUsers(&users, now);
        } else if (!orbis_list_failed) {
            orbis_list_failed = SDL_TRUE;
            ORBISPAD_Log("sceUserServiceGetLoginUserIdList failed: 0x%08x", (unsigned)rc);
        }
    }
    if (now - orbis_last_detect < 250) {
        return;
    }
    orbis_last_detect = now;
    for (i = 0; i < ORBIS_PAD_MAX; ++i) {
        OrbisPadData data;
        if (orbis_pads[i].owned && !orbis_pads[i].opened) {
            ORBISPAD_ReadSlot(&orbis_pads[i], &data, NULL);
        }
    }
}

static const char *ORBISPAD_JoystickGetDeviceName(int device_index)
{
    if (!ORBISPAD_Device(device_index)) {
        SDL_SetError("No joystick available with that index");
        return NULL;
    }
    return ORBIS_PAD_NAME;
}

static const char *ORBISPAD_JoystickGetDevicePath(int device_index)
{
    return NULL;
}

static int ORBISPAD_JoystickGetDeviceSteamVirtualGamepadSlot(int device_index)
{
    return -1;
}

static int ORBISPAD_JoystickGetDevicePlayerIndex(int device_index)
{
    OrbisPadSlot *slot = ORBISPAD_Device(device_index);
    return slot ? (int)(slot - orbis_pads) : -1;
}

static void ORBISPAD_JoystickSetDevicePlayerIndex(int device_index, int player_index)
{
}

static SDL_JoystickGUID ORBISPAD_JoystickGetDeviceGUID(int device_index)
{
    return SDL_CreateJoystickGUID(ORBIS_PAD_BUS, ORBIS_PAD_VENDOR, ORBIS_PAD_PRODUCT, 0,
                                  NULL, ORBIS_PAD_NAME, 0, 0);
}

static SDL_JoystickID ORBISPAD_JoystickGetDeviceInstanceID(int device_index)
{
    OrbisPadSlot *slot = ORBISPAD_Device(device_index);
    return slot ? slot->instance_id : -1;
}

static OrbisPadSlot *ORBISPAD_SlotFor(SDL_Joystick *joystick)
{
    OrbisPadSlot *slot = (OrbisPadSlot *)joystick->hwdata;
    if (!slot || !slot->owned || !slot->announced || !slot->opened || slot->instance_id != joystick->instance_id) {
        return NULL;
    }
    return slot;
}

static int ORBISPAD_JoystickOpen(SDL_Joystick *joystick, int device_index)
{
    OrbisPadSlot *slot = ORBISPAD_Device(device_index);
    if (!slot || slot->opened) {
        return SDL_SetError("No unopened joystick available with that index");
    }

    slot->opened = SDL_TRUE;
    joystick->instance_id = slot->instance_id;
    joystick->hwdata = (struct joystick_hwdata *)slot;
    joystick->nbuttons = ORBIS_PAD_NBUTTONS;
    joystick->naxes = ORBIS_PAD_NAXES;
    joystick->nhats = 1;
    joystick->epowerlevel = SDL_JOYSTICK_POWER_UNKNOWN;
    slot->read_failing = SDL_FALSE;

    ORBISPAD_Log("open: device %d instance=%d", device_index, (int)joystick->instance_id);
    return 0;
}

static int ORBISPAD_JoystickRumble(SDL_Joystick *joystick, Uint16 low_frequency_rumble, Uint16 high_frequency_rumble)
{
    OrbisPadSlot *slot = ORBISPAD_SlotFor(joystick);
    OrbisPadVibeParam requested;
    int32_t rc;

    if (!slot) {
        return SDL_SetError("Joystick not open");
    }

    /* 8-bit motors; the large one is the low-frequency motor. */
    SDL_zero(requested);
    requested.lgMotor = (uint8_t)(((uint32_t)low_frequency_rumble * 255 + 32767) / 65535);
    requested.smMotor = (uint8_t)(((uint32_t)high_frequency_rumble * 255 + 32767) / 65535);
    rc = scePadSetVibration(slot->handle, &requested);
    if (rc < 0) {
        slot->vibration_uncertain = SDL_TRUE;
        return SDL_SetError("scePadSetVibration failed: 0x%08x", (unsigned)rc);
    }
    slot->vibe = requested;
    slot->vibration_uncertain = SDL_FALSE;
    return 0;
}

static int ORBISPAD_JoystickRumbleTriggers(SDL_Joystick *joystick, Uint16 left_rumble, Uint16 right_rumble)
{
    return SDL_Unsupported();
}

static Uint32 ORBISPAD_JoystickGetCapabilities(SDL_Joystick *joystick)
{
    return SDL_JOYCAP_LED | SDL_JOYCAP_RUMBLE;
}

static int ORBISPAD_JoystickSetLED(SDL_Joystick *joystick, Uint8 red, Uint8 green, Uint8 blue)
{
    OrbisPadSlot *slot = ORBISPAD_SlotFor(joystick);
    OrbisPadColor color;
    int32_t rc;

    if (!slot) {
        return SDL_SetError("Joystick not open");
    }

    color.r = red;
    color.g = green;
    color.b = blue;
    color.a = 0xFF;
    rc = scePadSetLightBar(slot->handle, &color);
    if (rc < 0) {
        return SDL_SetError("scePadSetLightBar failed: 0x%08x", (unsigned)rc);
    }
    return 0;
}

static int ORBISPAD_JoystickSendEffect(SDL_Joystick *joystick, const void *data, int size)
{
    return SDL_Unsupported();
}

static int ORBISPAD_JoystickSetSensorsEnabled(SDL_Joystick *joystick, SDL_bool enabled)
{
    return SDL_Unsupported();
}

/* Generic Kit normalization, with SDL's exact negative endpoint. */
static SDL_INLINE Sint16 ORBISPAD_StickToAxis(uint8_t v)
{
    int16_t normalized = 0;
    (void)ps4_kit_pad_axis(v, 128, 0, &normalized); /* constant valid geometry */
    return v == 0 ? SDL_JOYSTICK_AXIS_MIN : normalized;
}

static SDL_INLINE Sint16 ORBISPAD_TriggerToAxis(uint8_t v)
{
    return (Sint16)((int)v * 257 - 32768);
}

static void ORBISPAD_ReportReleased(SDL_Joystick *joystick)
{
    int i;

    for (i = 0; i < ORBIS_PAD_NBUTTONS; i++) {
        SDL_PrivateJoystickButton(joystick, (Uint8)i, SDL_RELEASED);
    }
    for (i = 0; i < 4; i++) {
        SDL_PrivateJoystickAxis(joystick, (Uint8)i, 0);
    }
    SDL_PrivateJoystickAxis(joystick, 4, SDL_JOYSTICK_AXIS_MIN);
    SDL_PrivateJoystickAxis(joystick, 5, SDL_JOYSTICK_AXIS_MIN);
    SDL_PrivateJoystickHat(joystick, 0, SDL_HAT_CENTERED);
}

static void ORBISPAD_JoystickUpdate(SDL_Joystick *joystick)
{
    OrbisPadSlot *slot = ORBISPAD_SlotFor(joystick);
    OrbisPadData data;
    uint32_t buttons;
    Uint8 hat = SDL_HAT_CENTERED;
    int i;

    if (!slot || !ORBISPAD_ReadSlot(slot, &data, joystick)) {
        return;
    }

    buttons = data.buttons;
    for (i = 0; i < ORBIS_PAD_NBUTTONS; i++) {
        SDL_PrivateJoystickButton(joystick, (Uint8)i, (buttons & orbis_button_map[i]) ? SDL_PRESSED : SDL_RELEASED);
    }

    if (buttons & ORBIS_PAD_BUTTON_UP) {
        hat |= SDL_HAT_UP;
    }
    if (buttons & ORBIS_PAD_BUTTON_RIGHT) {
        hat |= SDL_HAT_RIGHT;
    }
    if (buttons & ORBIS_PAD_BUTTON_DOWN) {
        hat |= SDL_HAT_DOWN;
    }
    if (buttons & ORBIS_PAD_BUTTON_LEFT) {
        hat |= SDL_HAT_LEFT;
    }
    SDL_PrivateJoystickHat(joystick, 0, hat);

    SDL_PrivateJoystickAxis(joystick, 0, ORBISPAD_StickToAxis(data.leftStick.x));
    SDL_PrivateJoystickAxis(joystick, 1, ORBISPAD_StickToAxis(data.leftStick.y));
    SDL_PrivateJoystickAxis(joystick, 2, ORBISPAD_StickToAxis(data.rightStick.x));
    SDL_PrivateJoystickAxis(joystick, 3, ORBISPAD_StickToAxis(data.rightStick.y));
    SDL_PrivateJoystickAxis(joystick, 4, ORBISPAD_TriggerToAxis(data.analogButtons.l2));
    SDL_PrivateJoystickAxis(joystick, 5, ORBISPAD_TriggerToAxis(data.analogButtons.r2));
}

static void ORBISPAD_StopRumble(OrbisPadSlot *slot)
{
    OrbisPadVibeParam stopped;
    int32_t rc;
    if (!slot->vibration_uncertain && !slot->vibe.lgMotor && !slot->vibe.smMotor) {
        return;
    }
    SDL_zero(stopped);
    rc = scePadSetVibration(slot->handle, &stopped);
    if (rc < 0) {
        slot->vibration_uncertain = SDL_TRUE;
        ORBISPAD_Log("Stop vibration failed: 0x%08x", (unsigned)rc);
    } else {
        slot->vibe = stopped;
        slot->vibration_uncertain = SDL_FALSE;
    }
}

static void ORBISPAD_JoystickClose(SDL_Joystick *joystick)
{
    OrbisPadSlot *slot = ORBISPAD_SlotFor(joystick);
    if (slot) {
        ORBISPAD_StopRumble(slot);
        slot->opened = SDL_FALSE;
    }
    joystick->hwdata = NULL;
}

static void ORBISPAD_JoystickQuit(void)
{
    int i;
    orbis_driver_active = SDL_FALSE;
    for (i = 0; i < ORBIS_PAD_MAX; i++) {
        orbis_pads[i].announced = SDL_FALSE;
        ORBISPAD_CloseSlot(&orbis_pads[i]);
    }
    orbis_num_pads = 0;
    orbis_visible_count = 0;
    SDL_zero(orbis_visible);
}

static SDL_bool ORBISPAD_JoystickGetGamepadMapping(int device_index, SDL_GamepadMapping *out)
{
    /* Fallback only: SDL_gamecontrollerdb.h carries the same layout for this GUID. */
    if (!ORBISPAD_Device(device_index)) {
        return SDL_FALSE;
    }
    SDL_zero(*out);
    out->a.kind = EMappingKind_Button;
    out->a.target = 0;
    out->b.kind = EMappingKind_Button;
    out->b.target = 1;
    out->x.kind = EMappingKind_Button;
    out->x.target = 2;
    out->y.kind = EMappingKind_Button;
    out->y.target = 3;
    out->leftshoulder.kind = EMappingKind_Button;
    out->leftshoulder.target = 4;
    out->rightshoulder.kind = EMappingKind_Button;
    out->rightshoulder.target = 5;
    out->leftstick.kind = EMappingKind_Button;
    out->leftstick.target = 6;
    out->rightstick.kind = EMappingKind_Button;
    out->rightstick.target = 7;
    out->start.kind = EMappingKind_Button;
    out->start.target = 8;
    out->touchpad.kind = EMappingKind_Button;
    out->touchpad.target = 9;

    out->dpup.kind = EMappingKind_Hat;
    out->dpup.target = 0x01;
    out->dpright.kind = EMappingKind_Hat;
    out->dpright.target = 0x02;
    out->dpdown.kind = EMappingKind_Hat;
    out->dpdown.target = 0x04;
    out->dpleft.kind = EMappingKind_Hat;
    out->dpleft.target = 0x08;

    out->leftx.kind = EMappingKind_Axis;
    out->leftx.target = 0;
    out->lefty.kind = EMappingKind_Axis;
    out->lefty.target = 1;
    out->rightx.kind = EMappingKind_Axis;
    out->rightx.target = 2;
    out->righty.kind = EMappingKind_Axis;
    out->righty.target = 3;
    out->lefttrigger.kind = EMappingKind_Axis;
    out->lefttrigger.target = 4;
    out->righttrigger.kind = EMappingKind_Axis;
    out->righttrigger.target = 5;
    return SDL_TRUE;
}

SDL_JoystickDriver SDL_ORBIS_JoystickDriver = {
    ORBISPAD_JoystickInit,
    ORBISPAD_JoystickGetCount,
    ORBISPAD_JoystickDetect,
    ORBISPAD_JoystickGetDeviceName,
    ORBISPAD_JoystickGetDevicePath,
    ORBISPAD_JoystickGetDeviceSteamVirtualGamepadSlot,
    ORBISPAD_JoystickGetDevicePlayerIndex,
    ORBISPAD_JoystickSetDevicePlayerIndex,
    ORBISPAD_JoystickGetDeviceGUID,
    ORBISPAD_JoystickGetDeviceInstanceID,

    ORBISPAD_JoystickOpen,

    ORBISPAD_JoystickRumble,
    ORBISPAD_JoystickRumbleTriggers,

    ORBISPAD_JoystickGetCapabilities,
    ORBISPAD_JoystickSetLED,
    ORBISPAD_JoystickSendEffect,
    ORBISPAD_JoystickSetSensorsEnabled,

    ORBISPAD_JoystickUpdate,
    ORBISPAD_JoystickClose,
    ORBISPAD_JoystickQuit,
    ORBISPAD_JoystickGetGamepadMapping,
};

