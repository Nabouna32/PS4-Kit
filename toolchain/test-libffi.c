/* SPDX-License-Identifier: MIT */
#include <ffi.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct { uint64_t value; double weight; } Mixed;
static Mixed combine(uint64_t a, double b, uint32_t c)
{
    Mixed result = { a + c, b + (double)c };
    return result;
}
#if !defined(__ORBIS__) && !defined(PS4KIT_FFI_CALL_ONLY)
static void callback(ffi_cif *cif, void *ret, void **args, void *user_data)
{
    (void)cif;
    const uint32_t bias = *(const uint32_t *)user_data;
    *(Mixed *)ret = combine(*(uint64_t *)args[0], *(double *)args[1], *(uint32_t *)args[2] + bias);
}
#endif

int main(int argc, char **argv)
{
    if (argc > 2 || (argc == 2 && strcmp(argv[1], "--closure") != 0 &&
                     strcmp(argv[1], "--call-only") != 0)) return 7;
#if defined(__ORBIS__) || defined(PS4KIT_FFI_CALL_ONLY)
    if (argc == 2 && strcmp(argv[1], "--closure") == 0) {
        fputs("libffi: executable closures not qualified for Orbis\n", stderr);
        return 6;
    }
#endif
    ffi_type *elements[] = { &ffi_type_uint64, &ffi_type_double, NULL };
    ffi_type mixed;
    memset(&mixed, 0, sizeof(mixed));
    mixed.type = FFI_TYPE_STRUCT;
    mixed.elements = elements;
    ffi_cif cif;
    ffi_type *types[] = { &ffi_type_uint64, &ffi_type_double, &ffi_type_uint32 };
    ffi_cif rejected;
    if (ffi_prep_cif(&rejected, FFI_LAST_ABI, 3, &mixed, types) != FFI_BAD_ABI) return 8;
    if (ffi_prep_cif(&cif, FFI_DEFAULT_ABI, 3, &mixed, types) != FFI_OK ||
        mixed.size != sizeof(Mixed)) return 1;
    uint64_t a = UINT64_C(0x100000005);
    double b = 1.25;
    uint32_t c = 7;
    void *args[] = { &a, &b, &c };
    Mixed result;
    ffi_call(&cif, FFI_FN(combine), &result, args);
    if (result.value != a + c || result.weight != b + c) return 2;
#if defined(__ORBIS__) || defined(PS4KIT_FFI_CALL_ONLY)
    puts("libffi: mixed ABI only: OK");
    return 0;
#else
    if (argc == 2 && strcmp(argv[1], "--call-only") == 0) return 0;
    void *code = NULL;
    ffi_closure *closure = (ffi_closure *)ffi_closure_alloc(sizeof(ffi_closure), &code);
    if (!closure || !code) {
        if (closure) ffi_closure_free(closure);
        return 3;
    }
    uint32_t bias = 4;
    if (ffi_prep_closure_loc(closure, &cif, callback, &bias, code) != FFI_OK) {
        ffi_closure_free(closure);
        return 4;
    }
    typedef Mixed (*Function)(uint64_t, double, uint32_t);
    Function function;
    if (sizeof(function) != sizeof(code)) {
        ffi_closure_free(closure);
        return 9;
    }
    memcpy(&function, &code, sizeof(function));
    result = function(a, b, c);
    ffi_closure_free(closure);
    if (result.value != a + c + bias || result.weight != b + c + bias) return 5;
    puts("libffi: mixed ABI and callback: OK");
    return 0;
#endif
}
