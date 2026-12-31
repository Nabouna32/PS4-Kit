// SPDX-License-Identifier: MIT
#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sodium.h>

int main(void)
{
    static const unsigned char message[] = "fixture";
    unsigned char hash[crypto_hash_sha256_BYTES];
    char hex[2 * sizeof hash + 1];
    unsigned char key[crypto_aead_xchacha20poly1305_ietf_KEYBYTES];
    unsigned char nonce[crypto_aead_xchacha20poly1305_ietf_NPUBBYTES];
    unsigned char ciphertext[sizeof message + crypto_aead_xchacha20poly1305_ietf_ABYTES];
    unsigned char decoded[sizeof message];
    unsigned long long bytes = 0, plain = 0;
    unsigned char pk[crypto_sign_PUBLICKEYBYTES], sk[crypto_sign_SECRETKEYBYTES];
    unsigned char signature[crypto_sign_BYTES], seed[crypto_sign_SEEDBYTES] = {0};
    unsigned char salt[crypto_pwhash_SALTBYTES] = {0};
    unsigned char password_key[32], repeated[32];
    unsigned char random[513];
    assert(sodium_init() >= 0);
    assert(strcmp(sodium_version_string(), "1.0.23") == 0);
    assert(sodium_library_minimal() == 1);

    assert(crypto_hash_sha256(hash, (const unsigned char *) "abc", 3) == 0);
    sodium_bin2hex(hex, sizeof hex, hash, sizeof hash);
    assert(strcmp(hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0);

    randombytes_buf(key, sizeof key);
    randombytes_buf(nonce, sizeof nonce);
    randombytes_buf(random, sizeof random);
    assert(randombytes_uniform(17) < 17);
    assert(crypto_aead_xchacha20poly1305_ietf_encrypt(ciphertext, &bytes, message, sizeof message,
           NULL, 0, NULL, nonce, key) == 0);
    assert(bytes == sizeof ciphertext);
    assert(crypto_aead_xchacha20poly1305_ietf_decrypt(decoded, &plain, NULL, ciphertext, bytes,
           NULL, 0, nonce, key) == 0);
    assert(plain == sizeof message && memcmp(decoded, message, sizeof message) == 0);
    ciphertext[0] ^= 1U;
    assert(crypto_aead_xchacha20poly1305_ietf_decrypt(decoded, &plain, NULL, ciphertext, bytes,
           NULL, 0, nonce, key) == -1);

    assert(crypto_sign_seed_keypair(pk, sk, seed) == 0);
    assert(crypto_sign_detached(signature, NULL, message, sizeof message, sk) == 0);
    assert(crypto_sign_verify_detached(signature, message, sizeof message, pk) == 0);
    signature[0] ^= 1U;
    assert(crypto_sign_verify_detached(signature, message, sizeof message, pk) == -1);

    /* The current upstream high-level hybrid KEM and ML-DSA API. */
    unsigned char kem_pk[crypto_kem_PUBLICKEYBYTES], kem_sk[crypto_kem_SECRETKEYBYTES];
    unsigned char kem_ct[crypto_kem_CIPHERTEXTBYTES];
    unsigned char shared[crypto_kem_SHAREDSECRETBYTES], received[crypto_kem_SHAREDSECRETBYTES];
    assert(crypto_kem_keypair(kem_pk, kem_sk) == 0);
    assert(crypto_kem_enc(kem_ct, shared, kem_pk) == 0);
    assert(crypto_kem_dec(received, kem_ct, kem_sk) == 0);
    assert(sodium_memcmp(shared, received, sizeof shared) == 0);
    kem_ct[0] ^= 1U;
    memset(received, 0, sizeof received);
    int kem_error = crypto_kem_dec(received, kem_ct, kem_sk);
    assert(kem_error == -1 || (kem_error == 0 && sodium_memcmp(shared, received, sizeof shared) != 0));
    unsigned char pqpk[crypto_pqsign_mldsa44_PUBLICKEYBYTES], pqsk[crypto_pqsign_mldsa44_SECRETKEYBYTES];
    unsigned char pqsig[crypto_pqsign_mldsa44_BYTES];
    assert(crypto_pqsign_mldsa44_keypair(pqpk, pqsk) == 0);
    assert(crypto_pqsign_mldsa44_detached(pqsig, NULL, message, sizeof message, pqsk) == 0);
    assert(crypto_pqsign_mldsa44_verify_detached(pqsig, message, sizeof message, pqpk) == 0);
    pqsig[0] ^= 1U;
    assert(crypto_pqsign_mldsa44_verify_detached(pqsig, message, sizeof message, pqpk) == -1);
    sodium_memzero(kem_sk, sizeof kem_sk);
    sodium_memzero(shared, sizeof shared);
    sodium_memzero(received, sizeof received);
    sodium_memzero(pqsk, sizeof pqsk);

    /* Small synthetic fixture only; not a recommended password cost. */
    assert(crypto_pwhash(password_key, sizeof password_key, "fixture", 7, salt,
           crypto_pwhash_OPSLIMIT_MIN, crypto_pwhash_MEMLIMIT_MIN, crypto_pwhash_ALG_DEFAULT) == 0);
    assert(crypto_pwhash(repeated, sizeof repeated, "fixture", 7, salt,
           crypto_pwhash_OPSLIMIT_MIN, crypto_pwhash_MEMLIMIT_MIN, crypto_pwhash_ALG_DEFAULT) == 0);
    assert(sodium_memcmp(password_key, repeated, sizeof repeated) == 0);
    sodium_memzero(password_key, sizeof password_key);
    sodium_memzero(repeated, sizeof repeated);
    sodium_memzero(sk, sizeof sk);
    sodium_memzero(key, sizeof key);
    assert(sodium_is_zero(password_key, sizeof password_key));
    assert(sodium_is_zero(repeated, sizeof repeated));
    assert(sodium_is_zero(sk, sizeof sk) && sodium_is_zero(key, sizeof key));

#ifdef SODIUM_LIBRARY_PS4_KIT_ORBIS
    assert(strcmp(randombytes_implementation_name(), "ps4kit-getrandom") == 0);
    errno = 0;
    assert(sodium_malloc(32) == NULL && errno == ENOSYS);
    errno = 0;
    assert(sodium_allocarray(2, 16) == NULL && errno == ENOSYS);
    errno = 0;
    assert(sodium_mlock(random, sizeof random) == -1 && errno == ENOSYS);
    errno = 0;
    assert(sodium_mprotect_noaccess(random) == -1 && errno == ENOSYS);
    sodium_free(NULL);
#else
    void *memory = sodium_malloc(32);
    assert(memory != NULL);
    memset(memory, 0x5a, 32);
    assert(sodium_mprotect_readonly(memory) == 0);
    assert(sodium_mprotect_readwrite(memory) == 0);
    sodium_free(memory);
#endif
    puts("Sodium : SHA-256, AEAD, Ed25519, KEM, ML-DSA, Argon2 et mémoire PASS");
    return 0;
}
