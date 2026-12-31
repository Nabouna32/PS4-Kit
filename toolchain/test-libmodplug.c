// SPDX-License-Identifier: MIT
#include <libmodplug/modplug.h>
#include <assert.h>
#include <stdint.h>
#include <string.h>

int main(void)
{
    // Original empty four-channel MOD: one pattern, no notes, eight zero
    // sample bytes at volume zero. This fixture contains no music.
    uint8_t mod[1084 + 1024 + 8] = {0};
    memcpy(mod, "PS4-Kit silent test", 19);
    // The upstream loader peeks at five bytes for ADPCM detection.
    mod[43] = 4;
    mod[950] = 1;
    memcpy(mod + 1080, "M.K.", 4);
    ModPlug_Settings saved, settings;
    ModPlug_GetSettings(&saved);
    settings = saved;
    settings.mFlags = 0;
    settings.mChannels = 2;
    settings.mBits = 16;
    settings.mFrequency = 44100;
    settings.mResamplingMode = MODPLUG_RESAMPLE_LINEAR;
    settings.mLoopCount = 0;
    ModPlug_SetSettings(&settings);
    assert(ModPlug_Load(mod, 3) == NULL);
    ModPlugFile *file = ModPlug_Load(mod, sizeof(mod));
    assert(file != NULL);
    assert(!strncmp(ModPlug_GetName(file), "PS4-Kit silent test", 19));
    assert(ModPlug_GetLength(file) > 0);
    int16_t pcm[2048];
    memset(pcm, 0x7f, sizeof(pcm));
    int n = ModPlug_Read(file, pcm, sizeof(pcm));
    assert(n == sizeof(pcm) && n % 4 == 0);
    for (unsigned i = 0; i < (unsigned)n / sizeof(*pcm); ++i)
        assert(pcm[i] == 0);
    ModPlug_Seek(file, 0);
    memset(pcm, 0x7f, sizeof(pcm));
    n = ModPlug_Read(file, pcm, sizeof(pcm));
    assert(n == sizeof(pcm));
    for (unsigned i = 0; i < (unsigned)n / sizeof(*pcm); ++i)
        assert(pcm[i] == 0);
    ModPlug_Unload(file);
    ModPlug_SetSettings(&saved);
    return 0;
}
