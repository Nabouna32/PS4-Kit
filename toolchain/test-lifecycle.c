// SPDX-License-Identifier: MIT
#include <ps4-kit/lifecycle.h>
#include <assert.h>

#ifdef __ORBIS__
#include <orbis/UserService.h>
#include <orbis/Sysmodule.h>
int32_t (*volatile user_event)(OrbisUserServiceEvent *) = sceUserServiceGetEvent;
int32_t (*volatile current_user)(int32_t *) = sceUserServiceGetForegroundUser;
int32_t (*volatile loaded)(enum OrbisSysModule) = sceSysmoduleIsLoaded;
#endif

static int depth, fail_open, fail_close, releases;
static int32_t acquire(void *ctx)
{
    int id = *(int *)ctx;
    assert(id == depth + 1);
    if (id == fail_open) return -11;
    ++depth;
    return 0;
}

static int32_t release(void *ctx)
{
    int id = *(int *)ctx;
    assert(id == depth);
    ++releases;
    if (id == fail_close) return -22;
    --depth;
    return 0;
}

int main(void)
{
    int a = 1, b = 2, c = 3;
    Ps4KitResource resources[] = {{acquire, release, &a}, {acquire, release, &b},
                                  {acquire, release, &c}};
    Ps4KitSession s = {resources, 3, 0, PS4_KIT_IDLE, 0, 0};
    assert(!ps4_kit_transition(&s, PS4_KIT_RESUMED));
    fail_open = 3;
    assert(!ps4_kit_transition(&s, PS4_KIT_STARTED));
    assert(!depth && releases == 2 && s.acquire_error == -11);
    fail_open = 0;
    assert(ps4_kit_transition(&s, PS4_KIT_STARTED));
    assert(ps4_kit_transition(&s, PS4_KIT_STARTED) && depth == 3);
    assert(ps4_kit_transition(&s, PS4_KIT_USER_CHANGED) && releases == 5 && depth == 3);
    assert(ps4_kit_transition(&s, PS4_KIT_INTERRUPTED));
    assert(ps4_kit_transition(&s, PS4_KIT_INTERRUPTED) && releases == 8);
    assert(ps4_kit_transition(&s, PS4_KIT_USER_CHANGED) && !depth);
    assert(ps4_kit_transition(&s, PS4_KIT_RESUMED));
    assert(ps4_kit_transition(&s, PS4_KIT_STOPPED));
    assert(ps4_kit_transition(&s, PS4_KIT_STOPPED) && releases == 11 && !depth);
    assert(!ps4_kit_transition(&s, PS4_KIT_STARTED));
    Ps4KitSession t = {resources, 3, 0, PS4_KIT_IDLE, 0, 0};
    fail_open = 3;
    fail_close = 2;
    assert(!ps4_kit_transition(&t, PS4_KIT_STARTED));
    assert(t.phase == PS4_KIT_UNCERTAIN && t.acquire_error == -11 && t.release_error == -22);
    assert(!ps4_kit_transition(&t, PS4_KIT_STOPPED) && releases == 12 && depth == 2);
    return 0;
}
