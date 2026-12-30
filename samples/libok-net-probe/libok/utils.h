#pragma once
#include <stdint.h>
#include "defs.h"

enum { CWD_KEEP, CWD_ROOT, CWD_RESET };

void sys_run_as_root(void(*fn)(void* arg), void* arg, int cwd_mode);
int sys_mount_in_sandbox(const char* system_path, const char* mnt_name);
int sys_unmount_in_sandbox(const char* mnt_name);
