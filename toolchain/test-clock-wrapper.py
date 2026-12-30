#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compile the actual bounded clock wrapper against deterministic doubles."""
from pathlib import Path
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
MAJOR = dict(line.split("=", 1) for line in (ROOT / "toolchain/orbis-runtime.lock").read_text().splitlines() if line)["LLVM_VERSION"].split(".")[0]
source = (ROOT / "runtime/ps4_runtime.cpp").read_text()
start = source.index("unsigned long long ps4_clock_reads = 0;")
end = source.index("// --- Threads", start)
exact = source[start:end]
prefix = r'''
#include "ps4_clock_math.h"
#include <cerrno>
#include <cassert>
#include <string_view>
#include <thread>
#include <array>
static uint64_t ticks=100, frequency=1000000000ull;
static unsigned calls;
static bool fail;
static struct timespec kernel{3,5};
static std::string_view mode;
uint64_t ps4k_sceKernelGetTscFrequency() {return frequency;}
uint64_t fake_read() {return ticks;}
#define __builtin_ia32_rdtsc() fake_read()
int __real_clock_gettime(clockid_t id,struct timespec* out) {
  ++calls;
  if (!out) {errno=EFAULT;return -1;}
  if (fail) {errno=EIO;return -1;}
  assert(id==CLOCK_MONOTONIC || id==CLOCK_REALTIME);
  *out=kernel;
  if (mode=="bad-anchor" && calls==1) out->tv_nsec=-1;
  return 0;
}
'''
suffix = r'''
int main(int argc,char** argv) {
  assert(argc==2);mode=argv[1];struct timespec out{77,88};
  if (mode=="null") {
    assert(__wrap_clock_gettime(CLOCK_MONOTONIC,nullptr)==-1 && errno==EFAULT && calls==1);
    assert(__wrap_clock_gettime(CLOCK_REALTIME,&out)==0 && calls==2 && out.tv_sec==3);
    return 0;
  }
  if (mode=="frequency") frequency=0;
  if (mode=="failure") fail=true;
  if (mode=="failure") {
    assert(__wrap_clock_gettime(CLOCK_MONOTONIC,&out)==-1 && errno==EIO);
    assert(calls==2 && out.tv_sec==77 && out.tv_nsec==88);return 0;
  }
  ps4_kit_set_count_clock_reads(1);
  assert(__wrap_clock_gettime(CLOCK_MONOTONIC,&out)==0);
  assert(out.tv_sec==3 && out.tv_nsec==5);
  if (mode=="frequency" || mode=="bad-anchor") {
    assert(calls==(mode=="frequency"?1u:2u));assert(ps4_clock_reads==0);return 0;
  }
  assert(calls==1 && ps4_clock_reads==1);
  if (mode=="concurrent") {
    std::array<std::thread,4> threads;
    for (auto& thread : threads) thread=std::thread([] {
      for (int i=0;i<1000;++i) {
        struct timespec value{};
        assert(__wrap_clock_gettime(CLOCK_MONOTONIC,&value)==0 && value.tv_sec==3);
      }
    });
    for (auto& thread : threads) thread.join();
    assert(calls==1 && __atomic_load_n(&ps4_clock_reads,__ATOMIC_RELAXED)==4001);
    return 0;
  }
  if (mode=="backward") {
    --ticks;kernel={4,0};
    assert(__wrap_clock_gettime(CLOCK_MONOTONIC,&out)==0 && calls==2);
    assert(out.tv_sec==4 && out.tv_nsec==0 && ps4_clock_reads==1);
    return 0;
  }
  ticks+=10;
  assert(__wrap_clock_gettime(CLOCK_MONOTONIC,&out)==0 && calls==1);
  assert(out.tv_sec==3 && out.tv_nsec==15 && ps4_clock_reads==2);
  ps4_kit_set_count_clock_reads(0);
  assert(__wrap_clock_gettime(CLOCK_MONOTONIC,&out)==0 && ps4_clock_reads==2);
}
'''
with tempfile.TemporaryDirectory(prefix="kit-clock-wrapper-") as temporary:
    source_path = Path(temporary) / "clock.cpp"
    source_path.write_text(prefix + exact + suffix)
    exe = Path(temporary) / "clock"
    subprocess.run([os.environ.get("HOST_CXX", f"clang++-{MAJOR}"), "-std=c++20",
                    "-Wall", "-Wextra", "-Werror", "-fsanitize=address,undefined",
                    "-fno-sanitize-recover=all", "-I", ROOT / "runtime", source_path,
                    "-pthread", "-o", exe], check=True)
    for case in ("normal", "backward", "bad-anchor", "frequency", "failure", "null", "concurrent"):
        subprocess.run([exe, case], check=True, timeout=5)
print("PASS real clock wrapper: seven kernel fallback, fast path and diagnostic counter cases")
