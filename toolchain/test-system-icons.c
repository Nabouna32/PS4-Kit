// SPDX-License-Identifier: MIT
#include "../runtime/ps4-kit/system_icons.h"
#include <assert.h>
#include <string.h>
int main(void)
{
    unsigned count=0;
    for(uint32_t c=0xe000;c<=0xf8ff;++c) count+=(unsigned)ps4_kit_ps4icon_observed(c);
    assert(count==88 && ps4_kit_ps4icon_observed(PS4_KIT_ICON_FACE_BUTTONS_GROUP));
    assert(ps4_kit_ps4icon_observed(PS4_KIT_ICON_DPAD_GROUP));
    for(uint32_t c=0xf880;c<=0xf892;++c) assert(!ps4_kit_ps4icon_observed(c));
    char out[4]={'a','b','c','d'};
    assert(!ps4_kit_ps4icon_utf8(0xf880,out,sizeof(out)) && !memcmp(out,"abcd",4));
    assert(!ps4_kit_ps4icon_utf8(PS4_KIT_ICON_HEART,out,3) && !memcmp(out,"abcd",4));
    assert(ps4_kit_ps4icon_utf8(PS4_KIT_ICON_HEART,out,sizeof(out))==3);
    assert((unsigned char)out[0]==0xef && (unsigned char)out[1]==0xa1 && (unsigned char)out[2]==0xb5 && out[3]==0);
    assert(!ps4_kit_ps4icon_utf8(PS4_KIT_ICON_HEART,NULL,4));
    return 0;
}
