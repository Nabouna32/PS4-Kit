/* SPDX-License-Identifier: MIT */
/* Témoin d'intégration : chemins explicites, sentinelle venv et erreurs d'import. */
#include <Python.h>
#include <stdio.h>
#include <string.h>

#define SET(field,value) do { status=PyConfig_SetBytesString(&config,&config.field,value); if(PyStatus_Exception(status)) goto fail; } while(0)

int main(int argc, char **argv)
{
    if (argc != 6) return 2;
    const char *zip = argv[1], *root = argv[2], *exe = argv[3], *expected = argv[4];
    const int explicit = strcmp(argv[5], "explicit") == 0;
    if (!explicit && strcmp(argv[5], "partial") != 0) return 2;
    PyConfig config;
    PyConfig_InitIsolatedConfig(&config);
    config.site_import = 0;
    config.write_bytecode = 0;
    config.install_signal_handlers = 0;
    config.parse_argv = 0;
    config.module_search_paths_set = 1;
    PyStatus status;
    SET(program_name, exe);
    SET(home, root);
    SET(executable, exe);
    SET(base_executable, exe);
    SET(prefix, root);
    SET(exec_prefix, root);
    if (explicit) {
        SET(base_prefix, root);
    }
    SET(base_exec_prefix, root);
    SET(stdlib_dir, root);
    wchar_t *wide = Py_DecodeLocale(zip, NULL);
    if (!wide) { PyConfig_Clear(&config); return 1; }
    status = PyWideStringList_Append(&config.module_search_paths, wide);
    PyMem_RawFree(wide);
    if (PyStatus_Exception(status)) goto fail;
    status = Py_InitializeFromConfig(&config);
    if (PyStatus_Exception(status)) goto fail;
    PyConfig_Clear(&config);
    const char *names[] = {"prefix", "exec_prefix", "base_prefix", "base_exec_prefix", "executable", "_base_executable"};
    int rc = 0;
    for (unsigned i = 0; i < sizeof(names)/sizeof(names[0]); ++i) {
        PyObject *value = PySys_GetObject(names[i]);
        const char *text = value ? PyUnicode_AsUTF8(value) : NULL;
        const char *want = i < 2 ? expected : i < 4 ? root : exe;
        if (!text || strcmp(text, want)) {
            fprintf(stderr, "CPython path unexpected: %s\n", names[i]);
            rc = 3;
        }
    }
    PyObject *paths = PySys_GetObject("path");
    if (!paths || PyList_Size(paths) != 1) rc = 4;
    else {
        const char *path = PyUnicode_AsUTF8(PyList_GetItem(paths, 0));
        if (!path || strcmp(path, zip)) rc = 4;
    }
    if (!rc) printf("CPython path runtime %s: PASS\n", explicit ? "explicit" : "partial venv");
    return Py_FinalizeEx() ? 5 : rc;
fail:
    fprintf(stderr, "CPython path initialization failed: %s\n", status.err_msg ? status.err_msg : "exceptional status");
    PyConfig_Clear(&config);
    return 1;
}
