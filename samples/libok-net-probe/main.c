// SPDX-License-Identifier: MIT
#include "sys_helper.h"
#include "utils.h"

#include <orbis/libkernel.h>

#include <arpa/inet.h>
#include <errno.h>
#include <dirent.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef PROBE_ELEVATE
#define PROBE_ELEVATE 0
#endif
#ifndef PROBE_SKIP_MODULES
#define PROBE_SKIP_MODULES 0
#endif
#if PROBE_ELEVATE
#define PROBE_VARIANT "persistent_privileged"
#define VARIANT_DATA_REPORT_PATH "/data/probe_result_privileged.txt"
#define VARIANT_USB_REPORT_PATH "/usb0/probe_result_privileged.txt"
#else
#define PROBE_VARIANT "normal"
#define VARIANT_DATA_REPORT_PATH "/data/probe_result_normal.txt"
#define VARIANT_USB_REPORT_PATH "/usb0/probe_result_normal.txt"
#endif

#define REPORT_CAPACITY 32768
#define DATA_REPORT_PATH "/data/probe_result.txt"
#define USB_REPORT_PATH "/usb0/probe_result.txt"

static char report_buffer[REPORT_CAPACITY];
static size_t report_length;
static int report_overflow;

static void log_message(const char* format, ...)
{
    char line[1024];
    va_list arguments;
    va_start(arguments, format);
    int length = vsnprintf(line, sizeof(line), format, arguments);
    va_end(arguments);
    if (length < 0)
        return;

    size_t available = sizeof(line) - 1;
    size_t line_length = (size_t)length < available ? (size_t)length : available;
    fwrite(line, 1, line_length, stderr);
    fflush(stderr);

    if (report_length + line_length >= sizeof(report_buffer))
    {
        report_overflow = 1;
        return;
    }
    memcpy(report_buffer + report_length, line, line_length);
    report_length += line_length;
}

static void log_call(const char* phase, const char* group, const char* step,
                     int result, int error)
{
    log_message("phase=%s group=%s step=%s rc=%d errno=%d\n",
                phase, group, step, result, error);
}

static void check_multicast(const char* phase, const char* group, uint16_t port, int use_reuse_port)
{
    char label[32];
    snprintf(label, sizeof(label), "%s:%u", group, (unsigned)port);

    errno = 0;
    int socket_fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    int error = socket_fd < 0 ? errno : 0;
    log_call(phase, label, "socket", socket_fd, error);
    if (socket_fd < 0)
        return;

    int reuse_address = 1;
    errno = 0;
    int result = setsockopt(socket_fd, SOL_SOCKET, SO_REUSEADDR,
                            &reuse_address, sizeof(reuse_address));
    error = result < 0 ? errno : 0;
    log_call(phase, label, "SO_REUSEADDR", result, error);
    if (result != 0)
        goto close_socket;

    if (use_reuse_port)
    {
#ifdef SO_REUSEPORT
        int reuse_port = 1;
        errno = 0;
        result = setsockopt(socket_fd, SOL_SOCKET, SO_REUSEPORT,
                            &reuse_port, sizeof(reuse_port));
        error = result < 0 ? errno : 0;
        log_call(phase, label, "SO_REUSEPORT", result, error);
        if (result != 0)
            goto close_socket;
#else
        log_call(phase, label, "SO_REUSEPORT_UNAVAILABLE", -1, ENOTSUP);
        goto close_socket;
#endif
    }

    struct sockaddr_in local_address;
    memset(&local_address, 0, sizeof(local_address));
    local_address.sin_len = sizeof(local_address);
    local_address.sin_family = AF_INET;
    local_address.sin_port = htons(port);
    local_address.sin_addr.s_addr = htonl(INADDR_ANY);

    errno = 0;
    result = bind(socket_fd, (struct sockaddr*)&local_address, sizeof(local_address));
    error = result < 0 ? errno : 0;
    log_call(phase, label, "bind", result, error);
    if (result != 0)
        goto close_socket;

    struct ip_mreq membership;
    memset(&membership, 0, sizeof(membership));
    errno = 0;
    int address_result = inet_pton(AF_INET, group, &membership.imr_multiaddr);
    error = address_result != 1 ? errno : 0;
    log_call(phase, label, "inet_pton", address_result, error);
    if (address_result != 1)
        goto close_socket;
    membership.imr_interface.s_addr = htonl(INADDR_ANY);

    errno = 0;
    result = setsockopt(socket_fd, IPPROTO_IP, IP_ADD_MEMBERSHIP,
                        &membership, sizeof(membership));
    error = result < 0 ? errno : 0;
    log_call(phase, label, "IP_ADD_MEMBERSHIP", result, error);

close_socket:
    errno = 0;
    result = close(socket_fd);
    error = result < 0 ? errno : 0;
    log_call(phase, label, "close", result, error);
}

#if !PROBE_SKIP_MODULES
static void copy_module_to_data(void)
{
    const char* source_path = "/app0/sce_module/libKitProbeData.prx";
    const char* destination_path = "/data/probe_libKitProbeData.prx";
    errno = 0;
    int source = open(source_path, O_RDONLY);
    int error = source < 0 ? errno : 0;
    log_message("phase=module path=%s step=open_source rc=%d errno=%d\n",
                source_path, source, error);
    if (source < 0)
        return;

    errno = 0;
    int destination = open(destination_path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    error = destination < 0 ? errno : 0;
    log_message("phase=module path=%s step=open_destination rc=%d errno=%d\n",
                destination_path, destination, error);
    if (destination < 0)
    {
        close(source);
        return;
    }

    unsigned char buffer[4096];
    int failed = 0;
    for (;;)
    {
        errno = 0;
        ssize_t count = read(source, buffer, sizeof(buffer));
        error = count < 0 ? errno : 0;
        log_message("phase=module path=%s step=read_copy rc=%d errno=%d\n",
                    source_path, (int)count, error);
        if (count < 0)
        {
            failed = 1;
            break;
        }
        if (count == 0)
            break;

        ssize_t offset = 0;
        while (offset < count)
        {
            errno = 0;
            ssize_t written = write(destination, buffer + offset, (size_t)(count - offset));
            error = written < 0 ? errno : 0;
            log_message("phase=module path=%s step=write_copy rc=%d errno=%d\n",
                        destination_path, (int)written, error);
            if (written <= 0)
            {
                failed = 1;
                break;
            }
            offset += written;
        }
        if (failed)
            break;
    }

    errno = 0;
    int close_result = close(source);
    error = close_result < 0 ? errno : 0;
    log_call("module", source_path, "close_source", close_result, error);
    errno = 0;
    close_result = close(destination);
    error = close_result < 0 ? errno : 0;
    log_call("module", destination_path, "close_destination", close_result, error);
    log_message("phase=module step=copy_complete success=%d\n", !failed);
}

static void check_module(const char* label, const char* path)
{
    errno = 0;
    int32_t handle = (int32_t)sceKernelLoadStartModule(path, 0, NULL, 0, NULL, NULL);
    int error = handle < 0 ? errno : 0;
    log_message("phase=module path=%s label=%s step=load rc=%d hex=0x%08x errno=%d\n",
                path, label, handle, (unsigned)handle, error);
    if (handle < 0)
        return;

    void* address = NULL;
    errno = 0;
    int32_t resolved = sceKernelDlsym((OrbisKernelModule)handle,
                                      "ps4kit_module_probe", &address);
    error = resolved != 0 ? errno : 0;
    log_message("phase=module path=%s label=%s step=resolve rc=%d errno=%d address=%p\n",
                path, label, resolved, error, address);
    int success = 0;
    if (resolved == 0 && address != NULL)
    {
        typedef uint32_t (*probe_function)(uint32_t);
        probe_function probe = NULL;
        _Static_assert(sizeof(probe) == sizeof(address), "Unsupported function-pointer ABI");
        memcpy(&probe, &address, sizeof(probe));
        uint32_t input = UINT32_C(0x2468ace0);
        uint32_t expected = input ^ UINT32_C(0x13579bdf);
        uint32_t actual = probe(input);
        success = actual == expected;
        log_message("phase=module path=%s label=%s step=call actual=%08x expected=%08x success=%d\n",
                    path, label, (unsigned)actual, (unsigned)expected, success);
    }

    int32_t stop_result = 0;
    errno = 0;
    int32_t unloaded = sceKernelStopUnloadModule((OrbisKernelModule)handle,
                                                  0, NULL, 0, NULL, &stop_result);
    error = unloaded != 0 ? errno : 0;
    log_message("phase=module path=%s label=%s step=unload rc=%d result=%d errno=%d\n",
                path, label, unloaded, stop_result, error);
}

static void check_modules(void)
{
    check_module("packaged_app0", "/app0/sce_module/libKitProbeApp0.prx");
    copy_module_to_data();
    check_module("copied_user_data", "/data/probe_libKitProbeData.prx");
}

#endif
static void check_disk_context(const char* phase, const struct sys_ctx* expected)
{
    struct sys_ctx current;
    memset(&current, 0, sizeof(current));
    errno = 0;
    int result = sys_get_ctx(&current);
    int error = result != 0 ? errno : 0;
    log_message("phase=%s step=sys_get_ctx rc=%d errno=%d uid=%u ruid=%u svuid=%u rgid=%u svgid=%u sceProcCap=%016llx sceProcType=%016llx sonyctx=%016llx node=%016llx cdir=%016llx rdir=%016llx jdir=%016llx\n",
                phase, result, error, current.uid, current.ruid, current.svuid,
                current.rgid, current.svgid, (unsigned long long)current.sceProcCap,
                (unsigned long long)current.sceProcType, (unsigned long long)current.sonyctx,
                (unsigned long long)current.node, (unsigned long long)current.cdir,
                (unsigned long long)current.rdir, (unsigned long long)current.jdir);
    if (result == 0 && expected)
        log_message("phase=%s context_check uid_zero=%d caps_privileged=%d node_unchanged=%d cdir_unchanged=%d rdir_unchanged=%d jdir_unchanged=%d\n",
                    phase, current.uid == 0,
                    current.sceProcCap == 0xffffffffffffffff &&
                    current.sceProcType == 0x3801000000000013 &&
                    current.sonyctx == 0xffffffffffffffff,
                    current.node == expected->node, current.cdir == expected->cdir,
                    current.rdir == expected->rdir, current.jdir == expected->jdir);
}

static void check_usb_contents(void)
{
    errno = 0;
    DIR* directory = opendir("/usb0");
    int error = directory ? 0 : errno;
    log_message("phase=disk path=/usb0 step=opendir rc=%d errno=%d\n",
                directory ? 0 : -1, error);
    if (!directory)
        return;

    int entries = 0;
    int read_tested = 0;
    struct dirent* entry;
    for (;;)
    {
        errno = 0;
        entry = readdir(directory);
        error = entry ? 0 : errno;
        if (!entry)
        {
            log_message("phase=disk path=/usb0 step=readdir_end rc=%d errno=%d entries=%d\n",
                        error == 0 ? 0 : -1, error, entries);
            break;
        }
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;

        entries++;
        if (read_tested)
            continue;

        char file_path[1024];
        int path_length = snprintf(file_path, sizeof(file_path), "/usb0/%s", entry->d_name);
        if (path_length < 0 || (size_t)path_length >= sizeof(file_path))
        {
            log_message("phase=disk path=/usb0 step=entry_path rc=-1 errno=%d\n", ENAMETOOLONG);
            read_tested = 1;
            continue;
        }

        struct stat status;
        errno = 0;
        int result = stat(file_path, &status);
        error = result != 0 ? errno : 0;
        log_message("phase=disk path=%s step=stat rc=%d errno=%d\n",
                    file_path, result, error);
        if (result != 0 || !S_ISREG(status.st_mode))
            continue;

        errno = 0;
        int file = open(file_path, O_RDONLY);
        error = file < 0 ? errno : 0;
        log_message("phase=disk path=%s step=open_readonly rc=%d errno=%d\n",
                    file_path, file, error);
        if (file >= 0)
        {
            unsigned char byte;
            errno = 0;
            ssize_t count = read(file, &byte, sizeof(byte));
            error = count < 0 ? errno : 0;
            log_message("phase=disk path=%s step=read_one_byte rc=%d errno=%d\n",
                        file_path, (int)count, error);
            close(file);
        }
        read_tested = 1;
    }
    closedir(directory);
}

static void check_app0(void)
{
    errno = 0;
    int app_fd = open("/app0", O_RDONLY | O_DIRECTORY);
    int error = app_fd < 0 ? errno : 0;
    log_call("after", "/app0", "open_directory", app_fd, error);
    if (app_fd < 0)
        return;

    struct stat status;
    errno = 0;
    int result = fstat(app_fd, &status);
    error = result < 0 ? errno : 0;
    log_call("after", "/app0", "fstat", result, error);

    errno = 0;
    result = close(app_fd);
    error = result < 0 ? errno : 0;
    log_call("after", "/app0", "close", result, error);
}

static int save_report(const char* path)
{
    errno = 0;
    FILE* file = fopen(path, "w");
    if (!file)
        return errno;

    int error = 0;
    if (fwrite(report_buffer, 1, report_length, file) != report_length)
        error = errno ? errno : EIO;
    if (fflush(file) != 0 && error == 0)
        error = errno ? errno : EIO;
    if (fclose(file) != 0 && error == 0)
        error = errno ? errno : EIO;
    return error;
}

int main(void)
{
    log_message("libok-net-probe begin variant=%s\n", PROBE_VARIANT);

    check_multicast("before", "239.255.255.250", 1900, 0);
    check_multicast("before", "224.0.0.251", 5353, 0);
    check_multicast("before", "224.0.0.251", 5353, 1);

    struct sys_ctx before;
    memset(&before, 0, sizeof(before));
    errno = 0;
    int before_result = sys_get_ctx(&before);
    int before_errno = before_result != 0 ? errno : 0;
    log_message("phase=before step=sys_get_ctx rc=%d errno=%d uid=%u ruid=%u svuid=%u rgid=%u svgid=%u sceProcCap=%016llx sceProcType=%016llx sonyctx=%016llx node=%016llx cdir=%016llx rdir=%016llx jdir=%016llx\n",
                before_result, before_errno, before.uid, before.ruid, before.svuid,
                before.rgid, before.svgid, (unsigned long long)before.sceProcCap,
                (unsigned long long)before.sceProcType, (unsigned long long)before.sonyctx,
                (unsigned long long)before.node, (unsigned long long)before.cdir,
                (unsigned long long)before.rdir, (unsigned long long)before.jdir);

#if PROBE_ELEVATE
    errno = 0;
    int caps_result = sys_init_net_caps();
    int caps_errno = caps_result != 0 ? errno : 0;
    log_message("phase=apply mode=persistent_privileged step=sys_init_net_caps rc=%d errno=%d\n",
                caps_result, caps_errno);
#else
    log_message("phase=apply mode=normal step=sys_init_net_caps skipped=1\n");
#endif

    struct sys_ctx after;
    memset(&after, 0, sizeof(after));
    errno = 0;
    int after_result = sys_get_ctx(&after);
    int after_errno = after_result != 0 ? errno : 0;
    log_message("phase=after step=sys_get_ctx rc=%d errno=%d uid=%u ruid=%u svuid=%u rgid=%u svgid=%u sceProcCap=%016llx sceProcType=%016llx sonyctx=%016llx node=%016llx cdir=%016llx rdir=%016llx jdir=%016llx\n",
                after_result, after_errno, after.uid, after.ruid, after.svuid,
                after.rgid, after.svgid, (unsigned long long)after.sceProcCap,
                (unsigned long long)after.sceProcType, (unsigned long long)after.sonyctx,
                (unsigned long long)after.node, (unsigned long long)after.cdir,
                (unsigned long long)after.rdir, (unsigned long long)after.jdir);

    if (before_result == 0 && after_result == 0)
    {
        log_message("context_check uid_zero=%d sceProcCap_privileged=%d sceProcType_privileged=%d sonyctx_privileged=%d node_unchanged=%d cdir_unchanged=%d rdir_unchanged=%d jdir_unchanged=%d\n",
                    after.uid == 0,
                    after.sceProcCap == 0xffffffffffffffff,
                    after.sceProcType == 0x3801000000000013,
                    after.sonyctx == 0xffffffffffffffff,
                    before.node == after.node, before.cdir == after.cdir,
                    before.rdir == after.rdir, before.jdir == after.jdir);
    }
    else
        log_message("context_check comparable=0 reason=context_read_failed\n");

    check_multicast("after", "239.255.255.250", 1900, 0);
    check_multicast("after", "224.0.0.251", 5353, 0);
    check_multicast("after", "224.0.0.251", 5353, 1);
#if PROBE_SKIP_MODULES
    log_message("phase=module skipped=1 reason=privileged_load_hang_observed_v102\n");
#else
    check_modules();
#endif

    log_message("phase=disk step=usb_state require_attached=1 hotplug_test=0\n");
    errno = 0;
    int mount_result = sys_mount_in_sandbox("/mnt/usb0", "usb0");
    int mount_errno = mount_result != 0 ? errno : 0;
    log_message("phase=after path=/mnt/usb0 target=/usb0 step=sys_mount_in_sandbox rc=%d error_code=%d errno=%d\n",
                mount_result, mount_result < 0 ? -1 : mount_result, mount_errno);
    check_disk_context("disk_before_reassert", &after);
#if PROBE_ELEVATE
    errno = 0;
    int disk_caps_result = sys_init_net_caps();
    int disk_caps_errno = disk_caps_result != 0 ? errno : 0;
    log_message("phase=disk step=sys_init_net_caps rc=%d errno=%d\n",
                disk_caps_result, disk_caps_errno);
    check_disk_context("disk_after_reassert", &after);
#else
    log_message("phase=disk step=sys_init_net_caps skipped=1 reason=normal_variant\n");
    check_disk_context("disk_after_no_persistent_elevation", &after);
#endif
    if (mount_result == 0)
        check_usb_contents();
    check_app0();

    log_message("libok-net-probe end status=complete\n");
    if (report_overflow)
        fprintf(stderr, "report_buffer_overflow=1\n");

    int data_error = save_report(DATA_REPORT_PATH);
    fprintf(stderr, "report path=%s write_errno=%d\n", DATA_REPORT_PATH, data_error);
    fflush(stderr);
    int variant_data_error = save_report(VARIANT_DATA_REPORT_PATH);
    fprintf(stderr, "report path=%s write_errno=%d\n",
            VARIANT_DATA_REPORT_PATH, variant_data_error);
    fflush(stderr);
    if (mount_result == 0)
    {
        int usb_error = save_report(USB_REPORT_PATH);
        fprintf(stderr, "report path=%s write_errno=%d\n", USB_REPORT_PATH, usb_error);
        fflush(stderr);
        int variant_usb_error = save_report(VARIANT_USB_REPORT_PATH);
        fprintf(stderr, "report path=%s write_errno=%d\n",
                VARIANT_USB_REPORT_PATH, variant_usb_error);
        fflush(stderr);
    }

    return 0;
}
