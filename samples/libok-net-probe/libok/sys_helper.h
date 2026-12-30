#pragma once
#include <stdint.h>
#include "defs.h"

struct sys_ctx
{
    uid_t uid;
    uid_t ruid;
    uid_t svuid;
    gid_t rgid;
    gid_t svgid;
    uintptr_t node;
    uintptr_t cdir;
    uintptr_t rdir;
    uintptr_t jdir;
    uint64_t sceProcType;
    uint64_t sonyctx;
    uint64_t sceProcCap;
};


uintptr_t sys_get_node0(void);
uintptr_t sys_get_base_dir(void);
int sys_get_ctx(struct sys_ctx*);
int sys_init_ctx(struct sys_ctx*);
int sys_set_ctx(const struct sys_ctx*);
int sys_init_net_caps(void);
