// SPDX-License-Identifier: MIT
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

enum query_result { QUERY_REPORTED, QUERY_REJECTED, QUERY_INPUT_CHANGED };

static enum query_result classify(int32_t value, bool input_intact)
{
    if (!input_intact) return QUERY_INPUT_CHANGED;
    return value > 0 ? QUERY_REPORTED : QUERY_REJECTED;
}

#ifdef __ORBIS__
#include <stddef.h>
#include <stdarg.h>
#include <orbis/PngEnc.h>
#include <orbis/Sysmodule.h>
#include <orbis/libkernel.h>

#ifndef BUILD_ID
#error BUILD_ID required
#endif
_Static_assert(sizeof(OrbisPngEncCreateParam)==16, "Unexpected PNG encoder create parameter size");
_Static_assert(offsetof(OrbisPngEncCreateParam, size)==0, "Unexpected size offset");
_Static_assert(offsetof(OrbisPngEncCreateParam, attr)==4, "Unexpected attribute offset");
_Static_assert(offsetof(OrbisPngEncCreateParam, maxImgWidth)==8, "Unexpected width offset");
_Static_assert(offsetof(OrbisPngEncCreateParam, unk4)==12, "Unexpected fourth field offset");
typedef int32_t (*query_fn)(const OrbisPngEncCreateParam *);
_Static_assert(__builtin_types_compatible_p(__typeof__(&scePngEncQueryMemorySize), query_fn),
               "Expected existing one-parameter query");

static void report(const char *fmt, ...)
{
    char line[192];
    va_list ap;
    va_start(ap,fmt);
    int n=vsnprintf(line,sizeof(line),fmt,ap);
    va_end(ap);
    if (n>=0 && (size_t)n<sizeof(line)) sceKernelDebugOutText(0,line);
}

int main(void)
{
    report("PNG QUERY BEGIN build=%s\n",BUILD_ID);
    const int32_t status=sceSysmoduleIsLoaded(ORBIS_SYSMODULE_PNG_ENC);
    report("PNG QUERY MODULE status=%d\n",status);
    bool owned=false;
    if (status!=0) {
        const int32_t loaded=sceSysmoduleLoadModule(ORBIS_SYSMODULE_PNG_ENC);
        report("PNG QUERY MODULE load=%d\n",loaded);
        if (loaded!=0) {
            report("PNG QUERY END MODULE_UNAVAILABLE\n");
            return 1;
        }
        owned=true;
    }

    // Un seul appel sur une petite configuration explicite. Le quatrième
    // champ conserve sa valeur zéro ; son nom et son unité ne sont pas
    // déduits d'une implémentation secondaire.
    const uint64_t before=UINT64_C(0x10c0ffee12345678);
    const uint64_t after=UINT64_C(0x92decafe0badbeef);
    struct guarded_param {
        uint64_t before;
        OrbisPngEncCreateParam value;
        uint64_t after;
    } guarded={before,{sizeof(OrbisPngEncCreateParam),0,16,0},after};
    _Static_assert(offsetof(struct guarded_param, after)==24,"Unexpected guard layout");
    report("PNG QUERY CALL size=%u attr=0 width=16 field4=0\n",(unsigned)guarded.value.size);
    const int32_t returned=scePngEncQueryMemorySize(&guarded.value);
    const bool intact=guarded.before==before && guarded.after==after &&
        guarded.value.size==sizeof(OrbisPngEncCreateParam) && guarded.value.attr==0 &&
        guarded.value.maxImgWidth==16 && guarded.value.unk4==0;
    const enum query_result result=classify(returned,intact);
    report("PNG QUERY RETURN raw=%d hex=0x%08x unchanged=%d\n",
           returned,(unsigned)(uint32_t)returned,(int)intact);
    int32_t unloaded=0;
    if (owned) {
        unloaded=sceSysmoduleUnloadModule(ORBIS_SYSMODULE_PNG_ENC);
        report("PNG QUERY MODULE unload=%d\n",unloaded);
    }
    const char *label=result==QUERY_REPORTED?"REPORTED_ONLY":
                      result==QUERY_REJECTED?"REJECTED":"INPUT_CHANGED";
    report("PNG QUERY END %s clean=%d\n",label,unloaded==0);
    // Aucun tampon de travail n'est alloué, aucune image ni fichier créé.
    return result!=QUERY_REPORTED || unloaded!=0;
}
#else
#include <assert.h>
#include <limits.h>
int main(void)
{
    assert(classify(1,true)==QUERY_REPORTED);
    assert(classify(INT32_MAX,true)==QUERY_REPORTED);
    assert(classify(0,true)==QUERY_REJECTED);
    assert(classify(-1,true)==QUERY_REJECTED);
    assert(classify(INT32_MIN,true)==QUERY_REJECTED);
    assert(classify(1,false)==QUERY_INPUT_CHANGED);
    assert(classify(-1,false)==QUERY_INPUT_CHANGED);
    puts("PNG query host: 7 classification cases PASS");
    return 0;
}
#endif
