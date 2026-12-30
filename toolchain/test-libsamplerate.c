// SPDX-License-Identifier: MIT
#include <samplerate.h>
#include <assert.h>
#include <math.h>
#include <string.h>
#include <stdio.h>

int main(void)
{
    // Échantillons numériques constants, aucun morceau ni fichier sonore.
    float input[1024], output[2048];
    for (unsigned i=0; i<1024; ++i) input[i]=0.25f;
    const int converters[] = {SRC_LINEAR, SRC_ZERO_ORDER_HOLD, SRC_SINC_FASTEST,
                              SRC_SINC_MEDIUM_QUALITY, SRC_SINC_BEST_QUALITY};
    for (unsigned j=0; j<sizeof(converters)/sizeof(converters[0]); ++j) {
        SRC_DATA data;
        memset(&data,0,sizeof(data));
        memset(output,0,sizeof(output));
        data.data_in=input; data.input_frames=1024;
        data.data_out=output; data.output_frames=2048;
        data.src_ratio=1.5; data.end_of_input=1;
        assert(src_get_name(converters[j]));
        assert(src_simple(&data,converters[j],1)==0);
        fprintf(stderr,"%s: consumed=%ld produced=%ld middle=%g\n",src_get_name(converters[j]),data.input_frames_used,data.output_frames_gen,(double)output[768]);
        assert(data.input_frames_used>=1023 && data.input_frames_used<=1024);
        assert(data.output_frames_gen>=1534 && data.output_frames_gen<=1538);
        for (long i=0; i<data.output_frames_gen; ++i) assert(isfinite(output[i]));
        assert(fabsf(output[768]-0.25f)<0.01f);
        data.src_ratio=0;
        assert(src_simple(&data,converters[j],1)!=0);
    }
    return 0;
}
