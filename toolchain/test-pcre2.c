/* SPDX-License-Identifier: MIT */
#define PCRE2_CODE_UNIT_WIDTH 0
#include <pcre2.h>
#include <pcre2posix.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "PCRE2 ligne %d : %s\n", __LINE__, #expr); return 1; } } while (0)
#define TEST_WIDTH(W, TYPE, SUBJECT, PATTERN, EXPECT_END, EXPECT_CAPTURE) \
    do { \
        int error = 0; PCRE2_SIZE offset = 0; uint32_t jit = 1, unicode = 0; \
        CHECK(pcre2_config_##W(PCRE2_CONFIG_JIT, &jit) == 0 && jit == 0); \
        CHECK(pcre2_config_##W(PCRE2_CONFIG_UNICODE, &unicode) == 0 && unicode == 1); \
        pcre2_code_##W *code = pcre2_compile_##W(PATTERN, PCRE2_ZERO_TERMINATED, PCRE2_UTF | PCRE2_UCP, &error, &offset, NULL); \
        CHECK(code != NULL); \
        pcre2_match_data_##W *data = pcre2_match_data_create_from_pattern_##W(code, NULL); \
        CHECK(data != NULL); \
        CHECK(pcre2_match_##W(code, SUBJECT, PCRE2_ZERO_TERMINATED, 0, 0, data, NULL) == 3); \
        PCRE2_SIZE *vec = pcre2_get_ovector_pointer_##W(data); \
        CHECK(vec[0] == 0 && vec[1] == EXPECT_END && vec[2] == 0 && vec[3] == EXPECT_CAPTURE && vec[4] == EXPECT_CAPTURE + 1 && vec[5] == EXPECT_END); \
        const TYPE missing[] = {'n','o',0}; \
        CHECK(pcre2_match_##W(code, missing, PCRE2_ZERO_TERMINATED, 0, 0, data, NULL) == PCRE2_ERROR_NOMATCH); \
        pcre2_match_data_free_##W(data); pcre2_code_free_##W(code); \
    } while (0)

int main(void)
{
    /* Mot Unicode BMP, caractère supplémentaire U+10400, séparateur et chiffres. */
    const PCRE2_UCHAR8 subject8[] = {0xc3,0xa9,0xf0,0x90,0x90,0x80,'-','4','2',0};
    const PCRE2_UCHAR16 subject16[] = {0xe9,0xd801,0xdc00,'-','4','2',0};
    const PCRE2_UCHAR32 subject32[] = {0xe9,0x10400,'-','4','2',0};
    const PCRE2_UCHAR8 pattern8[] = {'^','(','\\','p','{','L','}','+',')','-','(','[','0','-','9',']','+',')','$',0};
    const PCRE2_UCHAR16 pattern16[] = {'^','(','\\','p','{','L','}','+',')','-','(','[','0','-','9',']','+',')','$',0};
    const PCRE2_UCHAR32 pattern32[] = {'^','(','\\','p','{','L','}','+',')','-','(','[','0','-','9',']','+',')','$',0};
    TEST_WIDTH(8, PCRE2_UCHAR8, subject8, pattern8, 9, 6);
    TEST_WIDTH(16, PCRE2_UCHAR16, subject16, pattern16, 6, 3);
    TEST_WIDTH(32, PCRE2_UCHAR32, subject32, pattern32, 5, 2);
    regex_t re;
    regmatch_t matches[2];
    CHECK(pcre2_regcomp(&re, "([0-9]+)", REG_EXTENDED) == 0);
    CHECK(pcre2_regexec(&re, "sample 42", 2, matches, 0) == 0);
    CHECK(matches[0].rm_so == 7 && matches[0].rm_eo == 9 && matches[1].rm_so == 7 && matches[1].rm_eo == 9);
    pcre2_regfree(&re);
    puts("PCRE2 : Unicode 8/16/32, groupes/offsets, NOMATCH, POSIX et JIT absent");
    return 0;
}
