// SPDX-License-Identifier: MIT
#include <jxl/decode.h>
#include <jxl/encode.h>
#include <jxl/thread_parallel_runner.h>
#include <cstdint>
#include <cstdio>
#include <vector>

int main()
{
    constexpr std::size_t w=19, h=11, size=w*h*3;
    std::vector<std::uint8_t> rgb(size);
    for (std::size_t i=0;i<size;++i) rgb[i]=static_cast<std::uint8_t>((i*29+i/3)%256);
    JxlPixelFormat format{3,JXL_TYPE_UINT8,JXL_NATIVE_ENDIAN,0};
    std::vector<std::uint8_t> coded(65536);
    auto* runner=JxlThreadParallelRunnerCreate(nullptr,2);
    auto* enc=JxlEncoderCreate(nullptr);
    if (!runner||!enc) return 1;
    if (JxlEncoderSetParallelRunner(enc,JxlThreadParallelRunner,runner)!=JXL_ENC_SUCCESS) return 2;
    JxlBasicInfo info;
    JxlEncoderInitBasicInfo(&info);
    info.xsize=w;info.ysize=h;info.bits_per_sample=8;info.num_color_channels=3;
    info.uses_original_profile=JXL_TRUE;
    JxlColorEncoding color;
    JxlColorEncodingSetToSRGB(&color,JXL_FALSE);
    if (JxlEncoderSetBasicInfo(enc,&info)!=JXL_ENC_SUCCESS ||
        JxlEncoderSetColorEncoding(enc,&color)!=JXL_ENC_SUCCESS) return 3;
    auto* frame=JxlEncoderFrameSettingsCreate(enc,nullptr);
    if (JxlEncoderSetFrameLossless(frame,JXL_TRUE)!=JXL_ENC_SUCCESS ||
        JxlEncoderAddImageFrame(frame,&format,rgb.data(),rgb.size())!=JXL_ENC_SUCCESS) return 4;
    JxlEncoderCloseInput(enc);
    auto* next=coded.data();std::size_t avail=coded.size();
    if (JxlEncoderProcessOutput(enc,&next,&avail)!=JXL_ENC_SUCCESS) return 5;
    coded.resize(coded.size()-avail);
    JxlEncoderDestroy(enc);
    auto* dec=JxlDecoderCreate(nullptr);
    if (!dec || JxlDecoderSetParallelRunner(dec,JxlThreadParallelRunner,runner)!=JXL_DEC_SUCCESS ||
        JxlDecoderSubscribeEvents(dec,JXL_DEC_BASIC_INFO|JXL_DEC_FULL_IMAGE)!=JXL_DEC_SUCCESS ||
        JxlDecoderSetInput(dec,coded.data(),coded.size())!=JXL_DEC_SUCCESS) return 6;
    JxlDecoderCloseInput(dec);
    std::vector<std::uint8_t> decoded(size);
    bool full=false,done=false,basic=false;
    for (unsigned i=0;i<16;++i)
    {
        auto status=JxlDecoderProcessInput(dec);
        if (status==JXL_DEC_BASIC_INFO)
        {
            JxlBasicInfo read;
            if (JxlDecoderGetBasicInfo(dec,&read)!=JXL_DEC_SUCCESS ||
                read.xsize!=w || read.ysize!=h) return 7;
            basic=true;
        }
        else if (status==JXL_DEC_NEED_IMAGE_OUT_BUFFER)
        {
            std::size_t n=0;
            if (JxlDecoderImageOutBufferSize(dec,&format,&n)!=JXL_DEC_SUCCESS ||
                n!=size || JxlDecoderSetImageOutBuffer(dec,&format,decoded.data(),decoded.size())!=JXL_DEC_SUCCESS) return 8;
        }
        else if (status==JXL_DEC_FULL_IMAGE) full=true;
        else if (status==JXL_DEC_SUCCESS) {done=true;break;}
        else return 9;
    }
    JxlDecoderDestroy(dec);
    if (!basic || !full || !done || decoded!=rgb) return 10;
    dec=JxlDecoderCreate(nullptr);
    if (!dec || JxlDecoderSetInput(dec,coded.data(),1)!=JXL_DEC_SUCCESS) return 11;
    JxlDecoderCloseInput(dec);
    const auto invalid=JxlDecoderProcessInput(dec);
    JxlDecoderDestroy(dec);
    JxlThreadParallelRunnerDestroy(runner);
    if (invalid!=JXL_DEC_ERROR) return 12;
    std::printf("PASS JXL lossless %zu -> %zu bytes; truncated rejected\n",size,coded.size());
    return 0;
}
