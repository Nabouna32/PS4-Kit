#include "sys_helper.h"
#include "utils.h"

void sys_run_as_root(void(*fn)(void* arg), void* arg, int cwd_mode)
{
    struct sys_ctx ctx;
    sys_get_ctx(&ctx);
    struct sys_ctx root_ctx = ctx;
    sys_init_ctx(&root_ctx);
    switch(cwd_mode)
    {
    case CWD_KEEP:
    default:
        root_ctx.cdir = ctx.cdir;
        break;
    case CWD_ROOT:
        root_ctx.cdir = ctx.rdir;
        break;
    case CWD_RESET:
        root_ctx.cdir = root_ctx.rdir;
        break;
    }
    sys_set_ctx(&root_ctx);
    fn(arg);
    sys_set_ctx(&ctx);
}

enum { EINVAL = 22 };

#define SYSCALL(nr, fn) __attribute__((naked)) fn\
{\
    asm volatile("mov $" #nr ", %rax\nmov %rcx, %r10\nsyscall\nret");\
}

struct libok_iovec
{
    const void* ptr;
    size_t size;
};

SYSCALL(12, static int libok_chdir(char* path))
SYSCALL(22, static int libok_unmount(const char* path, int flags))
SYSCALL(136, static int libok_mkdir(const char* path, int mode))
SYSCALL(137, static int libok_rmdir(const char* path))
SYSCALL(326, static int libok_getcwd(char* buf, size_t sz))
SYSCALL(378, static int libok_nmount(struct libok_iovec* iov, unsigned int niov, int flags))

#define MAX_PATH 1024

struct mount_in_sandbox_param
{
    const char* path;
    const char* name;
    int ans;
};

static void do_mount_in_sandbox(void* op)
{
    struct mount_in_sandbox_param* p = op;
    char path[MAX_PATH+1];
    path[MAX_PATH] = 0;
    int error;
    if((error = libok_getcwd(path, MAX_PATH)))
        goto err_out;
    size_t l1 = 0;
    while(path[l1])
        l1++;
    size_t l2 = 0;
    while(p->name[l2])
        l2++;
    if(l1 + l2 + 1 >= MAX_PATH)
        goto invalid;
    path[l1] = '/';
    int dots = 1;
    for(size_t i = 0; i <= l2; i++)
    {
        if(p->name[i] == '/')
            goto invalid;
        else if(p->name[i] != '.')
            dots = 0;
        path[l1+1+i] = p->name[i];
    }
    if(dots && l2 <= 2)
        goto invalid;
    if(p->path) //mount operation
    {
        if((error = libok_mkdir(path, 0777)))
            goto err_out;
        size_t l3 = 0;
        while(p->path[l3])
            l3++;
        struct libok_iovec data[6] = {
            {"fstype", 7}, {"nullfs", 7},
            {"fspath", 7}, {path, l1+l2+2},
            {"target", 7}, {p->path, l3+1},
        };
        if((error = libok_nmount(data, 6, 0)))
        {
            libok_rmdir(path);
            goto err_out;
        }
    }
    else //unmount operation
    {
        if((error = libok_unmount(path, 0)))
            goto err_out;
        if((error = libok_rmdir(path)))
            goto err_out;
    }
    return;
invalid:
    error = EINVAL;
err_out:
    p->ans = error;
}

int sys_mount_in_sandbox(const char* system_path, const char* mnt_name)
{
    struct mount_in_sandbox_param op = {
        .path = system_path,
        .name = mnt_name,
        .ans = 0,
    };
    sys_run_as_root(do_mount_in_sandbox, &op, CWD_ROOT);
    return op.ans;
}

int sys_unmount_in_sandbox(const char* mnt_name)
{
    return sys_mount_in_sandbox(0, mnt_name);
}
