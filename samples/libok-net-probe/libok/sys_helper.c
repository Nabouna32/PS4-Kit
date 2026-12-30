#include "defs.h"
#include "kernelrw.h"
#include "sys_helper.h"

asm("open:\nmov $5, %rax\nmov %rcx, %r10\nsyscall\nret");
asm("close:\nmov $6, %rax\nmov %rcx, %r10\nsyscall\nret");

int open(const char*, int);
int close(int);

static uintptr_t node0;
static uintptr_t base_dir;

static int resolve(void)
{
restart:;
    uintptr_t td = sys_krw_get_td();
    uintptr_t proc = sys_krw_read64(td+8, KERNEL_HEAP);
    for(;;)
    {
        int pid;
        if(sys_krw_memcpy((uintptr_t)&pid, proc+0xb0, sizeof(pid), KERNEL_HEAP))
            goto restart;
        if(pid == 1)
            break;
        uintptr_t proc2 = sys_krw_read64(proc, KERNEL_HEAP);
        uintptr_t proc1 = sys_krw_read64(proc2+8, KERNEL_HEAP);
        if(proc1 != proc)
            goto restart;
        proc = proc2;
    }
    uintptr_t pid1_uctx = sys_krw_read64(proc+0x40, KERNEL_HEAP);
    uintptr_t pid1_fd = sys_krw_read64(proc+0x48, KERNEL_HEAP);
    if(sys_krw_memcpy((uintptr_t)&node0, pid1_uctx+0x30, sizeof(node0), KERNEL_HEAP))
        return -1;
    if(sys_krw_memcpy((uintptr_t)&base_dir, pid1_fd+0x18, sizeof(base_dir), KERNEL_HEAP))
    {
        node0 = 0;
        return -1;
    }
    return 0;
}

uintptr_t sys_get_node0(void)
{
    if(!node0)
        resolve();
    return node0;
}

uintptr_t sys_get_base_dir(void)
{
    if(!base_dir)
        resolve();
    return base_dir;
}

static inline int ppcopyout(void* u1, void* u2, uintptr_t k)
{
    return sys_krw_memcpy((uintptr_t)u1, k, (uintptr_t)u2-(uintptr_t)u1, KERNEL_HEAP);
}

static inline int ppcopyin(const void* u1, const void* u2, uintptr_t k)
{
    return sys_krw_memcpy(k, (uintptr_t)u1, (uintptr_t)u2-(uintptr_t)u1, KERNEL_HEAP);
}

int sys_get_ctx(struct sys_ctx* ans)
{
    uintptr_t td = sys_krw_get_td();
    uintptr_t proc = sys_krw_read64(td + 8, KERNEL_HEAP);
    uintptr_t uctx = sys_krw_read64(proc + 0x40, KERNEL_HEAP);
    uintptr_t fd = sys_krw_read64(proc + 0x48, KERNEL_HEAP);

    if (ppcopyout(&ans->uid, 1 + &ans->svuid, uctx + 4)
        || ppcopyout(&ans->rgid, 1 + &ans->svgid, uctx + 20)
        || ppcopyout(&ans->node, 1 + &ans->node, uctx + 0x30)
        || ppcopyout(&ans->cdir, 1 + &ans->jdir, fd + 0x10)
        || ppcopyout(&ans->sceProcType, 1 + &ans->sceProcCap, uctx + 88))
        return -1;

    return 0;
}

static int sys_set_ctx_internal(const struct sys_ctx* ans)
{
    uintptr_t td = sys_krw_get_td();
    uintptr_t proc = sys_krw_read64(td + 8, KERNEL_HEAP);
    uintptr_t uctx = sys_krw_read64(proc + 0x40, KERNEL_HEAP);
    uintptr_t fd = sys_krw_read64(proc + 0x48, KERNEL_HEAP);

    if (ppcopyin(&ans->uid, 1 + &ans->svuid, uctx + 4)
        || ppcopyin(&ans->rgid, 1 + &ans->svgid, uctx + 20)
        || ppcopyin(&ans->node, 1 + &ans->node, uctx + 0x30)
        || ppcopyin(&ans->cdir, 1 + &ans->jdir, fd + 0x10) 
        || ppcopyin(&ans->sceProcType, 1 + &ans->sceProcCap, uctx + 88))
        return -1;
    return 0;
}

int sys_init_net_caps(void)
{
    struct sys_ctx ctx;
    if (sys_get_ctx(&ctx) != 0)
        return -1;

    ctx.uid = ctx.ruid = ctx.svuid = 0;
    ctx.rgid = ctx.svgid = 0;
    ctx.sceProcCap = 0xffffffffffffffff;
    ctx.sceProcType = 0x3801000000000013;
    ctx.sonyctx = 0xffffffffffffffff;

    return sys_set_ctx(&ctx) == 0 ? 0 : -1;
}

int sys_init_ctx(struct sys_ctx* ans)
{
    uintptr_t node0 = sys_get_node0();
    if (!node0)
        return -1;
    uintptr_t base_dir = sys_get_base_dir();
    if (!base_dir)
        return -1;

    //without some modules wont load like Apputils
    ans->sceProcCap = 0xffffffffffffffff;
    ans->sceProcType = 0x3801000000000013;
    ans->sonyctx = 0xffffffffffffffff;

    ans->uid = ans->ruid = ans->svuid = ans->rgid = ans->svgid = 0;
    ans->node = node0;
    ans->cdir = ans->rdir = ans->jdir = base_dir;
    return 0;
}

static int sys_open_this(const struct sys_ctx* ctx0, uintptr_t vnode)
{
    if(!vnode)
        return -1;
    struct sys_ctx ctx = *ctx0;
    sys_init_ctx(&ctx);
    ctx.cdir = ctx.rdir = ctx.jdir = vnode;
    sys_set_ctx_internal(&ctx);
    int ans = open("/", 0);
    sys_set_ctx_internal(ctx0);
    return ans;
}

static int swap64(uintptr_t p1, KmemKind k1, uintptr_t p2, KmemKind k2)
{
    uintptr_t v1 = sys_krw_read64(p1, k1);
    uintptr_t v2 = sys_krw_read64(p2, k2);
    if(ppcopyin(&v2, 1+&v2, p1)
    || ppcopyin(&v1, 1+&v1, p2))
        return -1;
    return 0;
}

static int return0(void)
{
    return 0;
}

static void* fake_vtable[16] = {};

int sys_set_ctx(const struct sys_ctx* newp)
{
    struct sys_ctx old, neww = *newp;
    if(sys_get_ctx(&old))
        return -1;
    if(old.cdir && !neww.cdir)
        neww.cdir = sys_get_base_dir();
    if(old.rdir && !neww.rdir)
        neww.rdir = sys_get_base_dir();
    if(old.jdir && !neww.jdir)
        neww.jdir = sys_get_base_dir();
    int cdir_fd = sys_open_this(&old, neww.cdir);
    int rdir_fd = sys_open_this(&old, neww.rdir);
    int jdir_fd = sys_open_this(&old, neww.jdir);
    struct sys_ctx elevated = neww;
    elevated.cdir = old.cdir;
    elevated.jdir = old.jdir;
    elevated.rdir = old.rdir;
    //this offset is the same in 5.05-9.60, probably safe to use
    uint32_t rc;
    if(elevated.node)
    {
        if(sys_krw_memcpy((uintptr_t)&rc, elevated.node+0x14, sizeof(rc), KERNEL_HEAP)
        && sys_krw_memcpy((uintptr_t)&rc, elevated.node+0x14, sizeof(rc), KERNEL_TEXT))
            return -1;
        rc++;
        if(sys_krw_memcpy(elevated.node+0x14, (uintptr_t)&rc, sizeof(rc), KERNEL_HEAP)
        && sys_krw_memcpy(elevated.node+0x14, (uintptr_t)&rc, sizeof(rc), KERNEL_TEXT))
            return -1;
    }
    if(sys_set_ctx_internal(&elevated))
        return -1;
    if(old.node)
    {
        if(sys_krw_memcpy((uintptr_t)&rc, old.node+0x14, sizeof(rc), KERNEL_HEAP)
        && sys_krw_memcpy((uintptr_t)&rc, old.node+0x14, sizeof(rc), KERNEL_TEXT))
            return -1;
        rc--;
        if(sys_krw_memcpy(old.node+0x14, (uintptr_t)&rc, sizeof(rc), KERNEL_HEAP)
        && sys_krw_memcpy(old.node+0x14, (uintptr_t)&rc, sizeof(rc), KERNEL_TEXT))
            return -1;
    }
    uintptr_t td = sys_krw_get_td();
    uintptr_t proc = sys_krw_read64(td + 8, KERNEL_HEAP);
    uintptr_t uctx = sys_krw_read64(proc + 0x40, KERNEL_HEAP);
    uintptr_t fd = sys_krw_read64(proc + 0x48, KERNEL_HEAP);
    uintptr_t ofiles = sys_krw_read64(fd, KERNEL_HEAP);
    int fds[3] = {cdir_fd, rdir_fd, jdir_fd};
    for(int i = 0; i < 3; i++)
    {
        if(fds[i] < 0)
            continue;
        uintptr_t file = sys_krw_read64(ofiles+8*fds[i], KERNEL_HEAP);
        if(swap64(file, KERNEL_HEAP, fd+0x10+8*i, KERNEL_HEAP))
            return -1;
        if(sys_krw_read64(file, KERNEL_HEAP) == 0)
        {
            if(!fake_vtable[0])
                for(int i = 0; i < sizeof(fake_vtable) / sizeof(fake_vtable[0]); i++)
                    fake_vtable[i] = return0;
            uintptr_t p = (uintptr_t)fake_vtable;
            if(ppcopyin(&p, 1+&p, file+8))
                return -1;
        }
        close(fds[i]);
    }
    return 0;
}
