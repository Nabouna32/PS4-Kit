/* SPDX-License-Identifier: MIT */
#include <FLAC++/encoder.h>
#include <FLAC++/metadata.h>
#include <FLAC/stream_decoder.h>
#include <cstdio>
#include <vector>
#include <cstring>
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "FLAC++ ligne %d : %s\n", __LINE__, #expr); return 1; } } while (0)
class Encoder final : public FLAC::Encoder::Stream
{
public:
    std::vector<FLAC__byte> bytes;
protected:
    ::FLAC__StreamEncoderWriteStatus write_callback(const FLAC__byte data[], size_t count,
        uint32_t, uint32_t) override
    {
        bytes.insert(bytes.end(),data,data+count);
        return FLAC__STREAM_ENCODER_WRITE_STATUS_OK;
    }
};
int main()
{
    FLAC::Metadata::StreamInfo info;
    CHECK(info.is_valid());
    info.set_channels(1); info.set_sample_rate(48000);
    info.set_bits_per_sample(16); info.set_total_samples(256);
    CHECK(info.get_channels()==1 && info.get_sample_rate()==48000 &&
          info.get_bits_per_sample()==16 && info.get_total_samples()==256);
    Encoder e;
    CHECK(e.is_valid() && e.set_channels(1) && e.set_sample_rate(48000) &&
          e.set_bits_per_sample(16) && e.set_verify(true) && e.set_total_samples_estimate(256));
    CHECK(e.init()==FLAC__STREAM_ENCODER_INIT_STATUS_OK);
    FLAC__int32 source[256];
    for(unsigned i=0;i<256;++i) source[i]=(FLAC__int32)(i*127)-16384;
    CHECK(e.process_interleaved(source,256) && e.finish());
    CHECK(e.bytes.size()>4 && std::memcmp(e.bytes.data(),"fLaC",4)==0);
    std::printf("FLAC++ API mémoire, %zu octets, vérification encodeur active\n",e.bytes.size());
    return 0;
}
