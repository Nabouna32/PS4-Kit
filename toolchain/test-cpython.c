/* SPDX-License-Identifier: MIT */
/* Témoin d'intégration CPython. Ne pas exécuter un OELF sur l'hôte. */
#include <Python.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifdef PS4KIT_TEST_FD_POLICY
#include <ps4kit_fd_policy.h>
static int reject_compatibility(const Ps4KitPythonFdRequest *request, void *data)
{
    (void)request;
    (void)data;
    return 0;
}
#endif


static int fail_status(PyConfig *config, PyStatus status)
{
    fprintf(stderr, "Initialisation CPython: %s\n", status.err_msg ? status.err_msg : "statut exceptionnel");
    PyConfig_Clear(config);
    return 1;
}

static int run(const char *zip, int argc, char **argv)
{
    PyConfig config;
    PyConfig_InitIsolatedConfig(&config);
    config.site_import = 0;
    config.write_bytecode = 0;
    config.install_signal_handlers = 0;
    config.module_search_paths_set = 1;
    config.parse_argv = 0;
    PyStatus status = PyConfig_SetBytesString(&config, &config.program_name, "ps4kit-python-probe");
    if (PyStatus_Exception(status)) return fail_status(&config, status);
    wchar_t *path = Py_DecodeLocale(zip, NULL);
    if (!path) {
        PyConfig_Clear(&config);
        return 2;
    }
    status = PyWideStringList_Append(&config.module_search_paths, path);
    PyMem_RawFree(path);
    if (PyStatus_Exception(status)) return fail_status(&config, status);
    status = PyConfig_SetBytesArgv(&config, argc, argv);
    if (PyStatus_Exception(status)) return fail_status(&config, status);
    status = Py_InitializeFromConfig(&config);
    if (PyStatus_Exception(status)) return fail_status(&config, status);
    PyConfig_Clear(&config);
#ifdef PS4KIT_TEST_FD_POLICY
    if (PyPS4Kit_SetFdCompatibilityPolicy(NULL, NULL) != -1 || errno != EBUSY) {
        Py_FinalizeEx();
        return 5;
    }
#endif

    const char *code =
        "import sys, sysconfig, importlib, importlib.resources, importlib.machinery, importlib.util\n"
        "import bz2, zlib, lzma, sqlite3, ssl, hashlib, pyexpat, decimal, threading\n"
        "from compression import zstd\n"
        "import xml.etree.ElementTree as ET\n"
        "assert sys.version_info[:3] == (3, 14, 11)\n"
        "assert ssl.OPENSSL_VERSION.startswith('OpenSSL 3.5.10 ')\n"
        "assert sqlite3.sqlite_version == '3.55.0'\n"
        "assert pyexpat.EXPAT_VERSION == 'expat_2.11.0'\n"
        "assert zstd.zstd_version_info == (1, 6, 0)\n"
        "assert zlib.ZLIB_VERSION == zlib.ZLIB_RUNTIME_VERSION == '1.4'\n"
        "assert sysconfig.get_config_var('SOABI') is not None\n"
        "assert not importlib.machinery.EXTENSION_SUFFIXES\n"
        "assert importlib.util.find_spec('_remote_debugging') is None\n"
        "assert importlib.util.find_spec('_uuid') is None\n"
        "assert importlib.resources.files('encodings').joinpath('aliases.py').read_bytes()\n"
        "import os, errno, socket\n"
#ifndef __ORBIS__
        "import platform\n"
        "assert platform.uname().system == os.uname().sysname\n"
        "saved_uname = os.uname\n"
        "def fail_uname(): raise OSError(errno.ENOSYS, 'synthetic uname')\n"
        "try:\n"
        "    platform._uname_cache = None; os.uname = fail_uname\n"
        "    try: platform.uname()\n"
        "    except OSError as exc: assert exc.errno == errno.ENOSYS\n"
        "    else: raise AssertionError('uname OSError hidden')\n"
        "    del os.uname; platform._uname_cache = None\n"
        "    assert platform.uname().system == sys.platform\n"
        "finally: os.uname = saved_uname; platform._uname_cache = None\n"
        "assert os.uname().sysname == platform.uname().system\n"
        "print('CPython uname : host normal, erreur propagee, absence stock OK')\n"
#elif !defined(HAVE_UNAME)
        "import platform\n"
        "assert not hasattr(os, 'uname')\n"
        "u = platform.uname()\n"
        "assert u.system == sys.platform and u.release == u.version == u.machine == ''\n"
        "print('CPython uname : primitive non exposee, informations inconnues visibles')\n"
#endif
        "with open(sys.path[0], 'rb') as resource:\n"
        "    assert not os.get_inheritable(resource.fileno())\n"
        "    assert resource.read(4) == b'PK\\x03\\x04'\n"
        "fd = os.open(sys.path[0], os.O_RDONLY)\n"
        "assert not os.get_inheritable(fd)\n"
        "os.close(fd)\n"
        "try: os.set_inheritable(fd, False)\n"
        "except OSError as exc: assert exc.errno == errno.EBADF\n"
        "else: raise AssertionError('closed FD accepted')\n"
        "with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as local:\n"
        "    assert not os.get_inheritable(local.fileno())\n"
        "payload = bytes(range(256)) * 29\n"
        "for mod in (bz2, zlib, lzma, zstd):\n"
        "    encoded = mod.compress(payload)\n"
        "    assert mod.decompress(encoded) == payload\n"
        "    try: mod.decompress(b'not compressed')\n"
        "    except Exception: pass\n"
        "    else: raise AssertionError('corrupt stream accepted: ' + mod.__name__)\n"
        "import io, zipfile\n"
        "for method in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED, zipfile.ZIP_BZIP2, zipfile.ZIP_LZMA, zipfile.ZIP_ZSTANDARD):\n"
        "    memory = io.BytesIO()\n"
        "    with zipfile.ZipFile(memory, 'w', compression=method) as archive:\n"
        "        archive.writestr('nested/original.bin', payload)\n"
        "    with zipfile.ZipFile(memory) as restored:\n"
        "        assert restored.read('nested/original.bin') == payload and restored.testzip() is None\n"
        "assert hashlib.sha256(b'abc').hexdigest() == 'ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad'\n"
        "assert ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT).verify_mode == ssl.CERT_REQUIRED\n"
        "if len(sys.argv) == 4:\n"
        "    cert, key = sys.argv[2:]\n"
        "    server_context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)\n"
        "    server_context.load_cert_chain(cert, key)\n"
        "    client_context = ssl.create_default_context(cafile=cert)\n"
        "    failures, received = [], []\n"
        "    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as listener:\n"
        "        listener.bind(('127.0.0.1', 0)); listener.listen(2); listener.settimeout(5)\n"
        "        address = listener.getsockname()\n"
        "        def serve():\n"
        "            try:\n"
        "                for _ in range(2):\n"
        "                    raw, _ = listener.accept()\n"
        "                    with raw:\n"
        "                        raw.settimeout(5)\n"
        "                        try:\n"
        "                            with server_context.wrap_socket(raw, server_side=True) as tls:\n"
        "                                received.append(tls.recv(4)); tls.sendall(b'pong')\n"
        "                        except ssl.SSLError as exc: failures.append(exc)\n"
        "            except Exception as exc: failures.append(exc)\n"
        "        server = threading.Thread(target=serve); server.start()\n"
        "        with socket.create_connection(address, timeout=5) as raw:\n"
        "            with client_context.wrap_socket(raw, server_hostname='localhost') as tls:\n"
        "                tls.sendall(b'ping'); assert tls.recv(4) == b'pong'\n"
        "        try:\n"
        "            with socket.create_connection(address, timeout=5) as raw:\n"
        "                with client_context.wrap_socket(raw, server_hostname='wrong.invalid'): pass\n"
        "        except ssl.SSLCertVerificationError: pass\n"
        "        else: raise AssertionError('TLS hostname mismatch accepted')\n"
        "        server.join(8)\n"
        "        assert not server.is_alive() and received == [b'ping']\n"
        "        assert len(failures) == 1 and isinstance(failures[0], ssl.SSLError)\n"
        "    print('CPython TLS loopback : chaine/nom valide, mauvais nom refuse')\n"
        "assert ET.fromstring('<root><name>Orbis</name></root>').findtext('name') == 'Orbis'\n"
        "try: ET.fromstring('<root>')\n"
        "except ET.ParseError: pass\n"
        "else: raise AssertionError('invalid XML accepted')\n"
        "db = sqlite3.connect(':memory:')\n"
        "db.execute('CREATE TABLE t(v)')\n"
        "db.execute('INSERT INTO t VALUES (7)')\n"
        "assert db.execute('SELECT v FROM t').fetchone() == (7,)\n"
        "db.close()\n"
        "assert decimal.Decimal('0.1') + decimal.Decimal('0.2') == decimal.Decimal('0.3')\n"
        "try: importlib.import_module('_ctypes')\n"
        "except ImportError: pass\n"
        "else: raise AssertionError('unqualified _ctypes exposed')\n"
        "answer = []\n"
        "worker = threading.Thread(target=lambda: answer.append(42))\n"
        "worker.start(); worker.join(5)\n"
        "assert not worker.is_alive() and answer == [42]\n"
        "print('CPython 3.14.11: modules, ZIP, ABI et erreurs OK')\n";
    int rc = PyRun_SimpleString(code);
    int final = Py_FinalizeEx();
    if (rc != 0 || final != 0 || Py_IsInitialized()) return 3;
    return 0;
}

int main(int argc, char **argv)
{
    if ((argc != 2 && argc != 4) || !argv[1][0]) return 2;
#ifdef __ORBIS__
    static_assert(sizeof(wchar_t) == 2, "ABI Orbis wchar_t");
    static_assert(sizeof(void *) == 8, "ABI Orbis pointeur");
#endif
    if (strncmp(Py_GetVersion(), "3.14.11", 7) != 0) return 4;
#ifdef PS4KIT_TEST_FD_POLICY
    if (PyPS4Kit_SetFdCompatibilityPolicy(reject_compatibility, NULL) != 0) return 5;
#endif
    int rc = run(argv[1], argc, argv);
    return rc ? rc : run(argv[1], argc, argv);
}
