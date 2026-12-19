#!/usr/bin/env python3
"""Exercise the actual GNM batch boundary in the private Mesa delta."""
from pathlib import Path
import subprocess
import tempfile

patch = Path(__file__).parent / "mesa-orbis-native-patches/0006-Orbis-close-idle-gnm-batch.patch"
text = "\n".join(line[1:] for line in patch.read_text().splitlines() if line.startswith(("+", " ")))
body = text[text.index("      bool finish_batch"):text.index("      if (r) {")]
source = """
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <limits.h>
#include <pthread.h>
#include <assert.h>
static pthread_mutex_t ps4_job_lock = PTHREAD_MUTEX_INITIALIZER;
static int calls;
static int done(void) {
  assert(!pthread_mutex_trylock(&ps4_job_lock));
  pthread_mutex_unlock(&ps4_job_lock);
  calls++;
  return 0;
}
static void run(unsigned ps4_job_head, unsigned ps4_job_tail, bool flip, int64_t now) {
  static int64_t last_done;
  struct Job {bool flip;} entry={flip}, *job=&entry;
  struct Dev {int (*submit_done)(void);} obj={done}, *dev=&obj;
  (void)ps4_job_head;
  (void)ps4_job_tail;
""" + body + """
}
int main(void) {
  run(0,3,false,5000000); assert(calls==1);
  run(1,3,false,5000001); assert(calls==1);
  run(2,3,false,5000002);
#ifdef HAVE_PS4_ORBIS_VIDEOOUT
  assert(calls==2);
  run(UINT_MAX,0,false,5000003); assert(calls==3);
#else
  assert(calls==1);
#endif
  int before=calls;
  run(0,2,true,5000004); assert(calls==before+1);
  run(1,3,false,9000004); assert(calls==before+2);
}
"""
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "gnm"
    for flags in ([], ["-DHAVE_PS4_ORBIS_VIDEOOUT"]):
        subprocess.run(["gcc", "-Wall", "-Wextra", "-Werror", "-pthread", "-fsanitize=undefined",
                        *flags, "-x", "c", "-", "-o", exe], input=source, text=True, check=True)
        subprocess.run([exe], check=True, timeout=5)
print("GNM batch test PASS, native and reference paths")
