/* SPDX-License-Identifier: MIT */
/* Les doubles valident la logique du vrai pilote, pas les ABI natives. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef int SDL_bool;
typedef uint8_t Uint8;
typedef uint16_t Uint16;
typedef uint32_t Uint32;
typedef int16_t Sint16;
typedef int SDL_JoystickID;
typedef struct { unsigned char bytes[16]; } SDL_JoystickGUID;
typedef struct {
    SDL_JoystickID instance_id;
    struct joystick_hwdata *hwdata;
    int nbuttons, naxes, nhats, epowerlevel;
    int16_t axes[6];
    uint8_t buttons[12], hat;
} SDL_Joystick;
enum { EMappingKind_None, EMappingKind_Button, EMappingKind_Axis, EMappingKind_Hat };
typedef struct { int kind, target; } SDL_InputMapping;
typedef struct {
    SDL_InputMapping a,b,x,y,back,guide,start,leftstick,rightstick,leftshoulder,rightshoulder;
    SDL_InputMapping dpup,dpdown,dpleft,dpright,leftx,lefty,rightx,righty,lefttrigger,righttrigger,touchpad;
} SDL_GamepadMapping;
typedef struct {
    int (*Init)(void), (*GetCount)(void);
    void (*Detect)(void);
    const char *(*Name)(int), *(*Path)(int);
    int (*SteamSlot)(int), (*Player)(int);
    void (*SetPlayer)(int,int);
    SDL_JoystickGUID (*GUID)(int);
    SDL_JoystickID (*Instance)(int);
    int (*Open)(SDL_Joystick *,int);
    int (*Rumble)(SDL_Joystick *,Uint16,Uint16), (*Triggers)(SDL_Joystick *,Uint16,Uint16);
    Uint32 (*Capabilities)(SDL_Joystick *);
    int (*LED)(SDL_Joystick *,Uint8,Uint8,Uint8), (*Effect)(SDL_Joystick *,const void *,int);
    int (*Sensors)(SDL_Joystick *, SDL_bool);
    void (*Update)(SDL_Joystick *), (*Close)(SDL_Joystick *), (*Quit)(void);
    SDL_bool (*Mapping)(int,SDL_GamepadMapping *);
} SDL_JoystickDriver;

#define SDL_TRUE 1
#define SDL_FALSE 0
#define SDL_INLINE inline
#define SDL_PRINTF_VARARG_FUNC(x)
#define SDL_vsnprintf vsnprintf
#define SDL_zero(x) memset(&(x),0,sizeof(x))
#define SDL_HARDWARE_BUS_BLUETOOTH 5
#define USB_VENDOR_SONY 0x54c
#define USB_PRODUCT_SONY_DS4 0x5c4
#define SDL_JOYSTICK_POWER_UNKNOWN -1
#define SDL_JOYCAP_LED 1
#define SDL_JOYCAP_RUMBLE 2
#define SDL_JOYSTICK_AXIS_MIN INT16_MIN
#define SDL_PRESSED 1
#define SDL_RELEASED 0
#define SDL_HAT_CENTERED 0
#define SDL_HAT_UP 1
#define SDL_HAT_RIGHT 2
#define SDL_HAT_DOWN 4
#define SDL_HAT_LEFT 8
#define ORBIS_USER_SERVICE_MAX_LOGIN_USERS 4
#define ORBIS_USER_SERVICE_USER_ID_INVALID -1
#define ORBIS_USER_SERVICE_USER_ID_SYSTEM 255
#define ORBIS_USER_SERVICE_ERROR_ALREADY_INITIALIZED (-201)
#define ORBIS_KERNEL_PRIO_FIFO_LOWEST 100
#define ORBIS_PAD_PORT_TYPE_STANDARD 0
enum {
    ORBIS_PAD_BUTTON_CROSS=1, ORBIS_PAD_BUTTON_CIRCLE=2,
    ORBIS_PAD_BUTTON_SQUARE=4, ORBIS_PAD_BUTTON_TRIANGLE=8,
    ORBIS_PAD_BUTTON_L1=16, ORBIS_PAD_BUTTON_R1=32,
    ORBIS_PAD_BUTTON_L3=64, ORBIS_PAD_BUTTON_R3=128,
    ORBIS_PAD_BUTTON_OPTIONS=256, ORBIS_PAD_BUTTON_TOUCH_PAD=512,
    ORBIS_PAD_BUTTON_L2=1024, ORBIS_PAD_BUTTON_R2=2048,
    ORBIS_PAD_BUTTON_UP=4096, ORBIS_PAD_BUTTON_RIGHT=8192,
    ORBIS_PAD_BUTTON_DOWN=16384, ORBIS_PAD_BUTTON_LEFT=32768
};
typedef struct { int priority; } OrbisUserServiceInitializeParams;
typedef struct { int32_t userId[4]; } OrbisUserServiceLoginUserIdList;
typedef struct { uint8_t lgMotor, smMotor; } OrbisPadVibeParam;
typedef struct { uint8_t r,g,b,a; } OrbisPadColor;
typedef struct {
    uint8_t connected;
    uint32_t buttons;
    struct { uint8_t x,y; } leftStick,rightStick;
    struct { uint8_t l2,r2; } analogButtons;
} OrbisPadData;

static int user_rc, pad_rc, list_rc, initial_rc, read_rc, vibration_rc, close_rc;
static int users, init_calls, opens, closes, reads, vibrations, added, removed, reports, last_id;
static Uint32 ticks;
static Uint32 SDL_GetTicks(void) { return ticks; }
static OrbisPadData sample, sample2;
static int second_port, listed7=1, listed8=1, list_calls;
static OrbisPadVibeParam last_vibration;
static int SDL_SetError(const char *fmt,...) { (void)fmt; return -1; }
static int SDL_Unsupported(void) { return -1; }
static void SDL_Log(const char *fmt,...) { (void)fmt; }
static SDL_JoystickID SDL_GetNextJoystickInstanceID(void) { return ++last_id; }
static void SDL_PrivateJoystickAdded(SDL_JoystickID id) { assert(id==last_id); ++added; }
static void SDL_PrivateJoystickRemoved(SDL_JoystickID id) { assert(id<=last_id); ++removed; }
static SDL_JoystickGUID SDL_CreateJoystickGUID(int bus,int vendor,int product,int version,
    const char *vendor_name,const char *name,int driver,int data)
{ (void)bus;(void)vendor;(void)product;(void)version;(void)vendor_name;(void)name;(void)driver;(void)data; SDL_JoystickGUID guid={{0}}; return guid; }
static void SDL_PrivateJoystickButton(SDL_Joystick *j,Uint8 index,Uint8 value)
{ assert(index<12);j->buttons[index]=value;++reports; }
static void SDL_PrivateJoystickAxis(SDL_Joystick *j,Uint8 index,Sint16 value)
{ assert(index<6);j->axes[index]=value;++reports; }
static void SDL_PrivateJoystickHat(SDL_Joystick *j,Uint8 index,Uint8 value)
{ assert(index==0);j->hat=value;++reports; }
static int32_t sceUserServiceInitialize(OrbisUserServiceInitializeParams *p)
{ assert(p->priority==100);++users;return user_rc; }
static int32_t scePadInit(void) { ++init_calls;return pad_rc; }
static int32_t sceUserServiceGetInitialUser(int32_t *id) { *id=7;return initial_rc; }
static int32_t sceUserServiceGetLoginUserIdList(OrbisUserServiceLoginUserIdList *list)
{
    assert(list->userId[0]==-1 && list->userId[1]==-1 && list->userId[2]==-1 && list->userId[3]==-1);
    ++list_calls;
    if (listed7) list->userId[0]=7;
    if (listed8) list->userId[1]=8;
    list->userId[2]=255;return list_rc;
}
static int32_t scePadOpen(int32_t user,int32_t type,int32_t index,void *params)
{
    assert(type==0 && index==0 && !params && (user==7 || user==8));
    ++opens;
    return user==7 ? 17 : (second_port ? 18 : -204); /* ne jamais emprunter */
}
static int32_t scePadClose(int32_t handle) { assert(handle==17 || handle==18);++closes;return close_rc; }
static int32_t scePadReadState(int32_t handle,OrbisPadData *data)
{ assert(handle==17 || handle==18);++reads;if (read_rc>=0) *data=handle==17 ? sample : sample2;return read_rc; }
static int32_t scePadSetVibration(int32_t handle,const OrbisPadVibeParam *v)
{ assert(handle==17);++vibrations;if (vibration_rc>=0) last_vibration=*v;return vibration_rc; }
static int32_t scePadSetLightBar(int32_t handle,OrbisPadColor *c)
{ assert(handle==17 && c->a==255);return 0; }

#include "sdl2-pad-orbis.inc"

int main(void)
{
    SDL_JoystickDriver *d=&SDL_ORBIS_JoystickDriver;
    user_rc=-10;
    assert(d->Init()<0 && users==1 && !init_calls && !opens);
    ticks=1000;d->Detect();assert(!list_calls && !opens);ticks=0;
    user_rc=ORBIS_USER_SERVICE_ERROR_ALREADY_INITIALIZED;pad_rc=-11;
    assert(d->Init()<0 && init_calls==1 && !opens);
    pad_rc=0;initial_rc=-12;list_rc=-13;
    assert(d->Init()<0 && init_calls==2 && !opens);
    initial_rc=0;list_rc=0;
    assert(d->Init()==0 && init_calls==2 && opens==2 && d->GetCount()==0 && added==0);
    assert(orbis_pads[0].connection_known && !orbis_pads[0].connected);
    sample.connected=1;ticks=249;d->Detect();assert(added==0 && reads==1);
    ticks=250;d->Detect();assert(added==1 && reads==2 && d->GetCount()==1);
    SDL_Joystick j={0};
    assert(d->Open(&j,1)<0);
    assert(d->Open(&j,0)==0 && j.epowerlevel==SDL_JOYSTICK_POWER_UNKNOWN);
    sample.connected=1;sample.buttons=ORBIS_PAD_BUTTON_CROSS|ORBIS_PAD_BUTTON_UP;
    sample.leftStick.x=128;sample.leftStick.y=0;sample.rightStick.x=255;sample.rightStick.y=128;
    sample.analogButtons.l2=0;sample.analogButtons.r2=255;
    d->Update(&j);
    assert(j.axes[0]==0 && j.axes[1]==INT16_MIN && j.axes[2]==INT16_MAX && j.axes[3]==0);
    assert(j.axes[4]==INT16_MIN && j.axes[5]==INT16_MAX && j.buttons[0]==1 && j.hat==SDL_HAT_UP);
    for (unsigned i=1;i<256;++i) assert(ORBISPAD_StickToAxis(i)>ORBISPAD_StickToAxis(i-1));
    read_rc=-14;d->Update(&j);int saved=reports;
    assert(j.buttons[0]==0 && j.axes[0]==0 && j.hat==0 && orbis_pads[0].connected);
    d->Update(&j);assert(reports==saved && orbis_pads[0].connected);
    read_rc=0;sample.connected=0;d->Update(&j);
    assert(!orbis_pads[0].connected && removed==1 && d->GetCount()==0 && !orbis_pads[0].opened);
    assert(d->Rumble(&j,65535,65535)<0 && vibrations==0);
    d->Update(&j);assert(reads==6); /* instance retirée : aucun accès au port */
    sample.connected=1;ticks=500;d->Detect();assert(added==2 && d->GetCount()==1 && reads==7);
    SDL_Joystick reconnected={0};
    assert(d->Open(&reconnected,0)==0 && reconnected.instance_id!=j.instance_id);
    d->Close(&j);assert(!j.hwdata && orbis_pads[0].opened);
    j=reconnected;d->Update(&j);assert(j.buttons[0]==1 && reads==8);
    ticks=750;d->Detect();assert(reads==8); /* pas de double lecture du port ouvert */
    SDL_GamepadMapping mapping;
    memset(&mapping,0xff,sizeof(mapping));assert(d->Mapping(0,&mapping));
    assert(mapping.back.kind==EMappingKind_None && mapping.touchpad.kind==EMappingKind_Button && mapping.touchpad.target==9);

    assert(d->Rumble(&j,65535,32768)==0 && last_vibration.lgMotor==255 && last_vibration.smMotor==128);
    vibration_rc=-15;
    assert(d->Rumble(&j,0,0)<0 && orbis_pads[0].vibe.lgMotor==255 && orbis_pads[0].vibration_uncertain);
    d->Close(&j);assert(!j.hwdata && orbis_pads[0].vibration_uncertain);
    vibration_rc=0;d->Quit();assert(closes==1 && vibrations==4 && last_vibration.lgMotor==0 && d->GetCount()==0);
    d->Quit();assert(closes==1);
    listed8=0;sample2.connected=1;ticks=UINT32_MAX-100;
    assert(d->Init()==0 && opens==3 && added==3 && init_calls==2 && d->GetCount()==1);
    SDL_JoystickID first=d->Instance(0);
    int prior=reads;int prior_lists=list_calls;
    ticks=148;d->Detect();assert(reads==prior);
    ticks=149;d->Detect();assert(reads==prior+1 && list_calls==prior_lists);
    listed8=1;ticks=899;d->Detect();assert(opens==4 && list_calls==prior_lists+1 && d->GetCount()==1);
    second_port=1;ticks=1899;d->Detect();assert(opens==4 && d->GetCount()==1); /* reprise bornée */
    ticks=5899;d->Detect();assert(opens==5 && added==4 && d->GetCount()==2);
    SDL_JoystickID second=d->Instance(1);
    assert(first!=second && d->Player(0)==0 && d->Player(1)==1);

    assert(d->Open(&j,0)==0 && j.instance_id==first);
    listed7=0;list_rc=-19;ticks=6899;d->Detect();
    assert(closes==1 && d->GetCount()==2 && d->Instance(0)==first); /* échec != logout */
    list_rc=0;ticks=7899;d->Detect();
    assert(closes==2 && d->GetCount()==1 && d->Instance(0)==second);
    assert(d->Player(0)==1 && removed==2);
    listed7=1;ticks=8899;d->Detect();
    assert(opens==6 && d->GetCount()==2 && d->Instance(0)==second && d->Instance(1)!=first && d->Player(1)==0);
    SDL_Joystick fresh={0};assert(d->Open(&fresh,1)==0);
    assert(d->Rumble(&j,65535,65535)<0);
    d->Close(&j);assert(orbis_pads[0].opened);
    d->Close(&fresh);close_rc=-16;d->Quit();assert(closes==4);
    d->Quit();assert(closes==4);
    assert(d->Init()<0 && opens==6);
    prior_lists=list_calls;ticks=10899;d->Detect();assert(list_calls==prior_lists && opens==6);
    return 0;
}
