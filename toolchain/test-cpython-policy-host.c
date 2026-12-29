/* SPDX-License-Identifier: MIT */
/* Host-only fault injection against actual patched CPython objects. */
#include <Python.h>
#include <ps4kit_fd_policy.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <fcntl.h>

extern PyObject *PyInit__socket(void);
extern int __real_fcntl64(int, int, ...);
static int fault, injected, callbacks, allow;
static const char *fixture;

int __wrap_fcntl64(int fd, int command, ...)
{
    if (command == F_GETFD && fault) {
        errno = fault;
        fault = 0;
        ++injected;
        return -1;
    }
    if (command == F_GETFD || command == F_GETFL)
        return __real_fcntl64(fd, command);
    if (command == F_SETFD || command == F_SETFL || command == F_DUPFD
#ifdef F_DUPFD_CLOEXEC
        || command == F_DUPFD_CLOEXEC
#endif
    ) {
        va_list args;
        va_start(args, command);
        int value = va_arg(args, int);
        va_end(args);
        return __real_fcntl64(fd, command, value);
    }
    /* The fixture never issues unrelated fcntl operations. */
    errno = ENOTSUP;
    return -1;
}

static int choose(const Ps4KitPythonFdRequest *request, void *userdata)
{
    ++callbacks;
    if (userdata != &allow || !allow)
        return 0;
    if (request->kind == PS4_KIT_PYTHON_FD_READONLY_FILE)
        return request->path && strcmp(request->path, fixture) == 0;
    return request->kind == PS4_KIT_PYTHON_FD_NEW_SOCKET
        && request->family == AF_INET && request->socket_type == SOCK_STREAM;
}

static int run_injected(const char *code, int error, int expected_callbacks)
{
    int old_calls = callbacks, old_injected = injected;
    fault = error;
    if (PyRun_SimpleString(code) != 0 || fault || injected != old_injected + 1
        || callbacks != old_calls + expected_callbacks) {
        fprintf(stderr, "FD fixture failed: injected=%d callback delta=%d pending=%d\n",
                injected - old_injected, callbacks - old_calls, fault);
        return 1;
    }
    return 0;
}

static int initialize(const char *lib, const char *modules)
{
    PyConfig config;
    PyConfig_InitIsolatedConfig(&config);
    config.site_import = 0;
    config.write_bytecode = 0;
    config.install_signal_handlers = 0;
    config.module_search_paths_set = 1;
    const char *paths[] = {lib, modules};
    for (unsigned i = 0; i < 2; ++i) {
        wchar_t *path = Py_DecodeLocale(paths[i], NULL);
        if (!path) { PyConfig_Clear(&config); return 1; }
        PyStatus status = PyWideStringList_Append(&config.module_search_paths, path);
        PyMem_RawFree(path);
        if (PyStatus_Exception(status)) { PyConfig_Clear(&config); return 1; }
    }
    PyStatus status = Py_InitializeFromConfig(&config);
    if (PyStatus_Exception(status)) {
        fprintf(stderr, "Python initialization: %s\n", status.err_msg);
        PyConfig_Clear(&config);
        return 1;
    }
    PyConfig_Clear(&config);
    PyObject *main = PyImport_AddModule("__main__");
    PyObject *path = PyUnicode_FromString(fixture);
    if (!main || !path || PyDict_SetItemString(PyModule_GetDict(main), "fixture", path) < 0) {
        Py_XDECREF(path); return 1;
    }
    Py_DECREF(path);
    return PyRun_SimpleString("import io, os, socket, _socket, errno\n"
                             "assert _socket.__spec__.origin == 'built-in'\n");
}

int main(int argc, char **argv)
{
    if (argc != 4) return 2;
    fixture = argv[3];
    if (PyImport_AppendInittab("_socket", PyInit__socket) < 0) return 2;
    if (initialize(argv[1], argv[2])) return 2;
    const char *denied =
        "try: io.FileIO(fixture, 'r')\n"
        "except OSError as e: assert e.errno == errno.EINVAL\n"
        "else: raise AssertionError('FD error hidden')\n";
    if (run_injected(denied, EINVAL, 0) || Py_FinalizeEx() != 0) return 3;
    if (PyPS4Kit_SetFdCompatibilityPolicy(choose, &allow) != 0 ||
        initialize(argv[1], argv[2])) return 4;
    if (PyPS4Kit_SetFdCompatibilityPolicy(NULL, NULL) != -1 || errno != EBUSY) return 5;
    allow = 1;
    if (run_injected("with io.FileIO(fixture, 'r') as f: assert f.read() == b'policy-fixture'\n", EINVAL, 1)) return 6;
    if (run_injected("try: io.FileIO(fixture, 'r')\n"
                     "except OSError as e: assert e.errno == errno.EACCES\n"
                     "else: raise AssertionError('EACCES hidden')\n", EACCES, 0)) return 7;
    allow = 0;
    if (run_injected(denied, EINVAL, 1)) return 8;
    allow = 1;
    if (run_injected("try: io.FileIO(fixture, 'r+')\n"
                     "except OSError as e: assert e.errno == errno.EINVAL\n"
                     "else: raise AssertionError('write exemption')\n", EINVAL, 0)) return 9;
    if (PyRun_SimpleString("descriptor = os.open(fixture, os.O_RDONLY)\n")) return 10;
    if (run_injected("try: io.FileIO(fixture, 'r', opener=lambda *_: descriptor)\n"
                     "except OSError as e: assert e.errno == errno.EINVAL\n"
                     "else: raise AssertionError('custom opener exemption')\n", EINVAL, 0)) return 11;
    if (run_injected("with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s: assert s.fileno() >= 0\n", EINVAL, 1)) return 12;
    if (run_injected("try: socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)\n"
                     "except OSError as e: assert e.errno == errno.EINVAL\n"
                     "else: raise AssertionError('non-INET exemption')\n", EINVAL, 0)) return 13;
    if (run_injected("try: socket.socketpair()\n"
                     "except OSError as e: assert e.errno == errno.EINVAL\n"
                     "else: raise AssertionError('socketpair exemption')\n", EINVAL, 0)) return 14;
    if (Py_FinalizeEx() != 0 || PyPS4Kit_SetFdCompatibilityPolicy(NULL, NULL) != 0) return 15;
    puts("CPython actual host objects: default strict, direct read/INET opt-in, errors preserved");
    return 0;
}
