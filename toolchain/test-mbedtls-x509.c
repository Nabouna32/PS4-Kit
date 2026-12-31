// SPDX-License-Identifier: MIT
#include <psa/crypto.h>
#include <mbedtls/x509_crt.h>
#include <assert.h>
#include <stdio.h>
int main(int argc, char **argv)
{
    assert(argc == 4 && psa_crypto_init() == PSA_SUCCESS);
    mbedtls_x509_crt leaf, trust, foreign;
    mbedtls_x509_crt_init(&leaf); mbedtls_x509_crt_init(&trust); mbedtls_x509_crt_init(&foreign);
    assert(mbedtls_x509_crt_parse_file(&leaf, argv[1]) == 0);
    assert(mbedtls_x509_crt_parse_file(&trust, argv[2]) == 0);
    assert(mbedtls_x509_crt_parse_file(&foreign, argv[3]) == 0);
    uint32_t flags=0;
    assert(mbedtls_x509_crt_verify(&leaf,&trust,NULL,"kit.test",&flags,NULL,NULL)==0 && !flags);
    flags=0;
    assert(mbedtls_x509_crt_verify(&leaf,&trust,NULL,"wrong.test",&flags,NULL,NULL)!=0);
    assert(flags & MBEDTLS_X509_BADCERT_CN_MISMATCH);
    flags=0;
    assert(mbedtls_x509_crt_verify(&leaf,&foreign,NULL,"kit.test",&flags,NULL,NULL)!=0);
    assert(flags & MBEDTLS_X509_BADCERT_NOT_TRUSTED);
    mbedtls_x509_crt_free(&leaf); mbedtls_x509_crt_free(&trust); mbedtls_x509_crt_free(&foreign);
    puts("PASS X.509 trusted name, wrong name and foreign CA refusal");
}
