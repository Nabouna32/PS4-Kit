/* SPDX-License-Identifier: MIT */
/* Signaux numeriques de diagnostic originaux, sans fichier ni musique. */
#include <soxr.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr,"SoXR witness: %s\n",#c); return 1; } } while (0)
#define IN 4410
#define OUT 4800
static double input[IN], output[OUT+32];
static float stereo_in[4800*2], stereo_out[4442*2];
static int stream(soxr_t s, const double *samples, size_t count, double *out,
                  size_t capacity, size_t *written)
{
    size_t read = 0, produced = 0;
    while (read < count) {
        size_t used = 0, made = 0, chunk = count-read;
        if (chunk > 137) chunk = 137;
        if (produced >= capacity ||
            soxr_process(s, samples+read, chunk, &used, out+produced,
                         capacity-produced, &made) ||
            used > chunk || made > capacity-produced || (!used && !made))
            return 1;
        read += used;
        produced += made;
    }
    for (;;) {
        size_t made = 0;
        if (produced >= capacity ||
            soxr_process(s, NULL, 0, NULL, out+produced, capacity-produced, &made) ||
            made > capacity-produced) return 1;
        produced += made;
        if (!made) break;
    }
    *written = produced;
    return 0;
}
int main(void)
{
    CHECK(strcmp(soxr_version(), "libsoxr-0.1.3") == 0);
    soxr_error_t error = NULL;
    soxr_io_spec_t io = soxr_io_spec(SOXR_FLOAT64_I, SOXR_FLOAT64_I);
    soxr_quality_spec_t quality = soxr_quality_spec(SOXR_VHQ, 0);
    soxr_runtime_spec_t runtime = soxr_runtime_spec(1);
    soxr_t s = soxr_create(44100, 48000, 1, &error, &io, &quality, &runtime);
    CHECK(s && !error);
    const double tau = 6.2831853071795864769;
    for (size_t i=0; i<IN; ++i) input[i]=0.5*sin(tau*1000.0*(double)i/44100.0);
    size_t made=0;
    CHECK(!stream(s,input,IN,output,OUT+32,&made) && made==OUT);
    double max_error=0;
    for (size_t i=0; i<made; ++i) {
        CHECK(isfinite(output[i]));
        if (i>=512 && i+512<made) {
            double e=fabs(output[i]-0.5*sin(tau*1000.0*(double)i/48000.0));
            if (e>max_error) max_error=e;
        }
    }
    CHECK(max_error<=0.00005 && *soxr_num_clips(s)==0 && fabs(soxr_delay(s))<0.00001);
    printf("SoXR VHQ %s : 4410->4800, erreur %.9g\n",soxr_engine(s),max_error);
    CHECK(!soxr_clear(s));
    memset(input,0,sizeof(input));
    CHECK(!stream(s,input,IN,output,OUT+32,&made) && made==OUT);
    for(size_t i=0;i<made;++i) CHECK(output[i]==0.0);
    soxr_delete(s);

    stereo_in[2400*2]=1.0f;
    size_t used=0;
    quality=soxr_quality_spec(SOXR_HQ,0);
    io=soxr_io_spec(SOXR_FLOAT32_I,SOXR_FLOAT32_I);
    CHECK(!soxr_oneshot(48000,44100,2,stereo_in,4800,&used,stereo_out,4442,&made,&io,&quality,&runtime));
    CHECK(used==4800 && made==4410);
    double energy=0, peak=0; size_t peak_at=0;
    for(size_t i=0;i<made;++i) {
        CHECK(stereo_out[2*i+1]==0.0f && isfinite(stereo_out[2*i]));
        double v=fabs(stereo_out[2*i]); energy+=v*v;
        if(v>peak){peak=v;peak_at=i;}
    }
    CHECK(peak_at==2205 && peak>0.5 && peak<1.01 && energy>0.1 && energy<2.0);
    printf("SoXR HQ stereo impulsion : 4800->4410, peak %zu %.7g, energie %.7g; canal droit nul\n",peak_at,peak,energy);
    quality=soxr_quality_spec(SOXR_HQ,SOXR_VR);
    io=soxr_io_spec(SOXR_FLOAT64_I,SOXR_FLOAT64_I);
    s=soxr_create(2,1,1,&error,&io,&quality,&runtime);
    CHECK(s && !error && !soxr_set_io_ratio(s,1.0,0));
    for(size_t i=0;i<4096;++i) input[i]=0.25;
    size_t first=0, second=0, n=0, consumed=0;
    CHECK(!soxr_process(s,input,2048,&consumed,output,OUT,&first) && consumed==2048);
    CHECK(!soxr_set_io_ratio(s,2.0,128));
    CHECK(!soxr_process(s,input+2048,2048,&consumed,output+first,OUT-first,&second) && consumed==2048);
    made=first+second;
    do {
        CHECK(made<OUT && !soxr_process(s,NULL,0,NULL,output+made,OUT-made,&n));
        made+=n;
    } while(n);
    CHECK(made>=2800 && made<=3300 && *soxr_num_clips(s)==0);
    for(size_t i=0;i<made;++i) {
        CHECK(isfinite(output[i]));
        if(i>256 && i+256<made) CHECK(fabs(output[i]-0.25)<0.002);
    }
    printf("SoXR VR %s : transition ratio 1->2, 4096->%zu, DC conserve\n",soxr_engine(s),made);
    soxr_delete(s);
    return 0;
}
