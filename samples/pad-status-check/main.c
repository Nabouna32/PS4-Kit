// SPDX-License-Identifier: MIT
#include <float.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// Contrat de sonde. Ne pas convertir des coordonnées en gestes Kodi ni
// interpréter les composantes de mouvement avant qualification matérielle.
typedef struct { uint16_t x, y; uint8_t id; } Touch;
enum { TOUCH_INVALID=-1, TOUCH_NO_BOUNDS=0, TOUCH_VALID=1 };
static int touch_status(unsigned count, const Touch touch[2], unsigned width, unsigned height)
{
    if (count > 2 || (count && !touch)) return TOUCH_INVALID;
    if (!count) return TOUCH_VALID;
    if (count == 2 && touch[0].id == touch[1].id) return TOUCH_INVALID;
    if (!width || !height) return TOUCH_NO_BOUNDS;
    for (unsigned i=0; i<count; ++i)
        if (touch[i].x >= width || touch[i].y >= height) return TOUCH_INVALID;
    return TOUCH_VALID;
}

// IEEE 754 binaire32 ; inspection des bits, indépendante d'un éventuel
// réglage fast-math. 0 et -0 sont finis mais ne prouvent aucun mouvement.
_Static_assert(sizeof(float) == sizeof(uint32_t) && FLT_RADIX == 2 &&
               FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128, "binary32 ABI required");
static int vector_status(const float *values, unsigned count)
{
    if (!values || (count != 3 && count != 4)) return -1;
    int any = 0;
    for (unsigned i=0; i<count; ++i) {
        uint32_t bits;
        memcpy(&bits, values+i, sizeof(bits));
        if ((bits & UINT32_C(0x7f800000)) == UINT32_C(0x7f800000)) return -1;
        any |= (bits & UINT32_C(0x7fffffff)) != 0;
    }
    return any;
}

static int guard_intact(const unsigned char *tail, size_t count)
{
    for (size_t i=0; i<count; ++i) if (tail[i]!=0xa5) return 0;
    return 1;
}

#ifdef __ORBIS__
#include <orbis/Pad.h>
#include <orbis/UserService.h>
#include <orbis/libkernel.h>
#include <stdarg.h>
#include <unistd.h>
#ifndef BUILD_ID
#error BUILD_ID required
#endif
_Static_assert(sizeof(OrbisPadData)==120 && sizeof(OrbisPadInformation)==28, "Pad ABI candidate");
_Static_assert(offsetof(OrbisPadData,touch)==52 && offsetof(OrbisPadData,connected)==76,
               "Pad touch ABI candidate");
_Static_assert(offsetof(OrbisPadTouchData,touch)==8 && sizeof(OrbisPadTouch)==8,
               "Pad contact ABI candidate");
_Static_assert(offsetof(OrbisPadData,quat)==12 && offsetof(OrbisPadData,vel)==28 &&
               offsetof(OrbisPadData,acell)==40, "Pad motion ABI candidate");

static void report(const char *fmt, ...)
{
    char line[256]; va_list ap; va_start(ap,fmt);
    int n = vsnprintf(line,sizeof(line),fmt,ap); va_end(ap);
    if (n>=0 && (size_t)n<sizeof(line)) sceKernelDebugOutText(0,line);
}


struct Counters { unsigned invalid, zero, nonzero; };
static void count_vector(struct Counters *c, const float *v, unsigned n)
{
    int status=vector_status(v,n);
    if (status<0) ++c->invalid; else if (!status) ++c->zero; else ++c->nonzero;
}

int main(void)
{
    report("PAD217 BEGIN build=%s\n",BUILD_ID);
    int32_t rc=sceUserServiceInitialize(NULL);
    report("PAD217 user-init rc=%d\n",rc);
    if (rc!=0 && (uint32_t)rc!=ORBIS_USER_SERVICE_ERROR_ALREADY_INITIALIZED) return 1;
    int32_t user=0;
    rc=sceUserServiceGetInitialUser(&user);
    report("PAD217 user rc=%d\n",rc);
    if (rc) return 1;
    rc=scePadInit(); report("PAD217 init rc=%d\n",rc); if (rc<0) return 1;
    const int32_t handle=scePadOpen(user,ORBIS_PAD_PORT_TYPE_STANDARD,0,NULL);
    report("PAD217 open rc=%d\n",handle<0?handle:0); if (handle<0) return 1;
    struct { OrbisPadInformation value; unsigned char guard[64]; } info;
    memset(&info.value,0,sizeof(info.value)); memset(info.guard,0xa5,sizeof(info.guard));
    rc=scePadGetControllerInformation(handle,&info.value);
    const int info_guard=guard_intact(info.guard,sizeof(info.guard));
    const int bounds=rc==0 && info_guard && info.value.touchResolutionX && info.value.touchResolutionY;
    report("PAD217 information rc=%d guard=%d bounds=%d width=%u height=%u\n",
           rc,info_guard,bounds,bounds?(unsigned)info.value.touchResolutionX:0,
           bounds?(unsigned)info.value.touchResolutionY:0);
    unsigned polls=0, connected=0, disconnected=0, one=0, two=0, click=0, invalid=0, unknown=0;
    struct Counters q={0}, v={0}, a={0};
    int failed=!info_guard;
    // 15 secondes nominales maximum : aucun contrôle du moteur ou de la radio.
    for (; !failed && polls<150; ++polls) {
        struct { OrbisPadData value; unsigned char guard[64]; } sample;
        memset(&sample.value,0,sizeof(sample.value)); memset(sample.guard,0xa5,sizeof(sample.guard));
        rc=scePadReadState(handle,&sample.value);
        if (rc<0 || !guard_intact(sample.guard,sizeof(sample.guard))) {
            report("PAD217 read-failure rc=%d guard=%d\n",rc,guard_intact(sample.guard,sizeof(sample.guard)));
            failed=1; break;
        }
        const OrbisPadData *d=&sample.value;
        if (d->connected>1) { ++invalid; failed=1; break; }
        if (!d->connected) { ++disconnected; usleep(100000); continue; }
        ++connected;
        Touch contacts[2];
        for (unsigned i=0; i<2; ++i) {
            contacts[i].x=d->touch.touch[i].x; contacts[i].y=d->touch.touch[i].y;
            contacts[i].id=d->touch.touch[i].finger;
        }
        int status=touch_status(d->touch.fingers,contacts,
                                bounds?info.value.touchResolutionX:0,bounds?info.value.touchResolutionY:0);
        if (status<0) ++invalid;
        else if (!status) ++unknown;
        else if (d->touch.fingers==1) ++one;
        else if (d->touch.fingers==2) ++two;
        click+=(d->buttons & ORBIS_PAD_BUTTON_TOUCH_PAD)!=0;
        const float quat[]={d->quat.x,d->quat.y,d->quat.z,d->quat.w};
        const float velocity[]={d->vel.x,d->vel.y,d->vel.z};
        const float accel[]={d->acell.x,d->acell.y,d->acell.z};
        count_vector(&q,quat,4); count_vector(&v,velocity,3); count_vector(&a,accel,3);
        usleep(100000);
    }
    rc=scePadClose(handle); report("PAD217 close rc=%d\n",rc);
    report("PAD217 touch polls=%u connected=%u disconnected=%u one=%u two=%u click=%u invalid=%u no-bounds=%u\n",
           polls,connected,disconnected,one,two,click,invalid,unknown);
    report("PAD217 motion quat=%u/%u/%u velocity=%u/%u/%u acceleration=%u/%u/%u invalid/zero/nonzero\n",
           q.invalid,q.zero,q.nonzero,v.invalid,v.zero,v.nonzero,a.invalid,a.zero,a.nonzero);
    report("PAD217 END rc=%d\n",failed || rc<0);
    return failed || rc<0;
}
#else
#include <assert.h>
int main(void)
{
    Touch t[2]={{0,0,1},{1919,941,2}};
    assert(touch_status(0,NULL,0,0)==TOUCH_VALID);
    assert(touch_status(1,t,1920,942)==TOUCH_VALID);
    assert(touch_status(2,t,1920,942)==TOUCH_VALID);
    assert(touch_status(3,t,1920,942)==TOUCH_INVALID);
    assert(touch_status(1,NULL,1920,942)==TOUCH_INVALID);
    assert(touch_status(1,t,0,942)==TOUCH_NO_BOUNDS);
    assert(touch_status(1,t,1920,0)==TOUCH_NO_BOUNDS);
    assert(touch_status(2,t,1919,942)==TOUCH_INVALID);
    assert(touch_status(2,t,1920,941)==TOUCH_INVALID);
    t[1].id=t[0].id;
    assert(touch_status(2,t,1920,942)==TOUCH_INVALID);
    assert(touch_status(2,t,0,0)==TOUCH_INVALID);
    float vec[4]={0,-0.0f,0,0};
    assert(vector_status(vec,3)==0 && vector_status(vec,4)==0);
    assert(vector_status(NULL,3)==-1 && vector_status(vec,2)==-1 && vector_status(vec,5)==-1);
    vec[2]=1.0f; assert(vector_status(vec,3)==1);
    uint32_t nan=UINT32_C(0x7fc00000), inf=UINT32_C(0x7f800000);
    memcpy(&vec[3],&nan,sizeof(nan)); assert(vector_status(vec,4)==-1 && vector_status(vec,3)==1);
    memcpy(&vec[1],&inf,sizeof(inf)); assert(vector_status(vec,3)==-1);
    unsigned char guard[64]; memset(guard,0xa5,sizeof(guard));
    assert(guard_intact(guard,sizeof(guard)));
    guard[sizeof(guard)-1]=0; assert(!guard_intact(guard,sizeof(guard)));
    puts("PAD217 host: touch bounds, count, duplicates, motion finiteness, guard PASS");
    return 0;
}
#endif
