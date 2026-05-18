/** **************************************************************************
 * crypto_compat.h
 *
 * Platform-independent HMAC-SHA256 and SHA256 abstraction for libs3.
 *
 * - macOS:   CommonCrypto
 * - Windows: self-contained implementation (no OpenSSL needed)
 * - Linux:   OpenSSL
 ************************************************************************** **/

#ifndef CRYPTO_COMPAT_H
#define CRYPTO_COMPAT_H

#include <stdint.h>
#include <string.h>

#ifdef __APPLE__

#include <CommonCrypto/CommonHMAC.h>
#define S3_SHA256_DIGEST_LENGTH CC_SHA256_DIGEST_LENGTH

#define s3_sha256(data, len, out) CC_SHA256((data), (unsigned int)(len), (out))

#define s3_hmac_sha256(key, keylen, data, datalen, out) \
    CCHmac(kCCHmacAlgSHA256, (key), (keylen), (data), (datalen), (out))

#elif defined(_WIN32)

/* Self-contained SHA-256 + HMAC-SHA256 — no OpenSSL dependency on Windows */

#define S3_SHA256_DIGEST_LENGTH 32
#define S3_SHA256_BLOCK_SIZE    64

/* ---------- SHA-256 ---------- */

typedef struct {
    uint64_t tot_len;
    uint64_t len;
    uint8_t  block[2 * S3_SHA256_BLOCK_SIZE];
    uint32_t h[8];
} s3_sha256_ctx;

static const uint32_t s3_sha256_k[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5,
    0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3,
    0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
    0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7,
    0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
    0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
    0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5,
    0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
    0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
};

static const uint32_t s3_sha256_h0[8] = {
    0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
    0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19
};

#define S3_SHFR(x, n)    ((x) >> (n))
#define S3_ROTR(x, n)    (((x) >> (n)) | ((x) << (32 - (n))))
#define S3_CH(x, y, z)   (((x) & (y)) ^ (~(x) & (z)))
#define S3_MAJ(x, y, z)  (((x) & (y)) ^ ((x) & (z)) ^ ((y) & (z)))
#define S3_EP0(x)         (S3_ROTR(x, 2)  ^ S3_ROTR(x, 13) ^ S3_ROTR(x, 22))
#define S3_EP1(x)         (S3_ROTR(x, 6)  ^ S3_ROTR(x, 11) ^ S3_ROTR(x, 25))
#define S3_SIG0(x)        (S3_ROTR(x, 7)  ^ S3_ROTR(x, 18) ^ S3_SHFR(x, 3))
#define S3_SIG1(x)        (S3_ROTR(x, 17) ^ S3_ROTR(x, 19) ^ S3_SHFR(x, 10))

#define S3_PACK32(b, s) do {                        \
    *(s) = ((uint32_t)(b)[0] << 24)                 \
         | ((uint32_t)(b)[1] << 16)                 \
         | ((uint32_t)(b)[2] << 8)                  \
         | ((uint32_t)(b)[3]);                      \
} while (0)

#define S3_UNPACK32(s, b) do {                      \
    (b)[0] = (uint8_t)((s) >> 24);                  \
    (b)[1] = (uint8_t)((s) >> 16);                  \
    (b)[2] = (uint8_t)((s) >> 8);                   \
    (b)[3] = (uint8_t)((s));                        \
} while (0)

static void s3_sha256_transf(s3_sha256_ctx *ctx, const uint8_t *msg, uint64_t block_nb)
{
    uint32_t w[64], wv[8], t1, t2;
    const uint8_t *sub;
    uint64_t i;
    int j;

    for (i = 0; i < block_nb; i++) {
        sub = msg + (i * S3_SHA256_BLOCK_SIZE);
        for (j = 0; j < 16; j++) S3_PACK32(&sub[j << 2], &w[j]);
        for (j = 16; j < 64; j++) w[j] = S3_SIG1(w[j-2]) + w[j-7] + S3_SIG0(w[j-15]) + w[j-16];
        for (j = 0; j < 8; j++) wv[j] = ctx->h[j];
        for (j = 0; j < 64; j++) {
            t1 = wv[7] + S3_EP1(wv[4]) + S3_CH(wv[4],wv[5],wv[6]) + s3_sha256_k[j] + w[j];
            t2 = S3_EP0(wv[0]) + S3_MAJ(wv[0],wv[1],wv[2]);
            wv[7]=wv[6]; wv[6]=wv[5]; wv[5]=wv[4]; wv[4]=wv[3]+t1;
            wv[3]=wv[2]; wv[2]=wv[1]; wv[1]=wv[0]; wv[0]=t1+t2;
        }
        for (j = 0; j < 8; j++) ctx->h[j] += wv[j];
    }
}

static void s3_sha256_init(s3_sha256_ctx *ctx)
{
    int i;
    for (i = 0; i < 8; i++) ctx->h[i] = s3_sha256_h0[i];
    ctx->len = 0;
    ctx->tot_len = 0;
}

static void s3_sha256_update(s3_sha256_ctx *ctx, const uint8_t *msg, uint64_t len)
{
    uint64_t tmp_len = S3_SHA256_BLOCK_SIZE - ctx->len;
    uint64_t rem_len = len < tmp_len ? len : tmp_len;
    memcpy(&ctx->block[ctx->len], msg, (size_t)rem_len);
    if (ctx->len + len < S3_SHA256_BLOCK_SIZE) { ctx->len += len; return; }
    uint64_t new_len = len - rem_len;
    uint64_t block_nb = new_len / S3_SHA256_BLOCK_SIZE;
    const uint8_t *shifted = msg + rem_len;
    s3_sha256_transf(ctx, ctx->block, 1);
    s3_sha256_transf(ctx, shifted, block_nb);
    rem_len = new_len % S3_SHA256_BLOCK_SIZE;
    memcpy(ctx->block, &shifted[block_nb * S3_SHA256_BLOCK_SIZE], (size_t)rem_len);
    ctx->len = rem_len;
    ctx->tot_len += (block_nb + 1) * S3_SHA256_BLOCK_SIZE;
}

static void s3_sha256_final(s3_sha256_ctx *ctx, uint8_t *digest)
{
    uint64_t block_nb = (1 + ((S3_SHA256_BLOCK_SIZE - 9) < (ctx->len % S3_SHA256_BLOCK_SIZE)));
    uint64_t len_b = (ctx->tot_len + ctx->len) << 3;
    uint64_t pm_len = block_nb * S3_SHA256_BLOCK_SIZE;
    int i;
    memset(&ctx->block[ctx->len], 0, (size_t)(pm_len - ctx->len));
    ctx->block[ctx->len] = 0x80;
    S3_UNPACK32((uint32_t)(len_b >> 32), &ctx->block[pm_len - 8]);  /* big-endian 64-bit length */
    S3_UNPACK32((uint32_t)len_b, &ctx->block[pm_len - 4]);
    s3_sha256_transf(ctx, ctx->block, block_nb);
    for (i = 0; i < 8; i++) S3_UNPACK32(ctx->h[i], &digest[i << 2]);
}

static void s3_sha256(const uint8_t *data, uint64_t len, uint8_t *digest)
{
    s3_sha256_ctx ctx;
    s3_sha256_init(&ctx);
    s3_sha256_update(&ctx, data, len);
    s3_sha256_final(&ctx, digest);
}

/* ---------- HMAC-SHA256 ---------- */

static void s3_hmac_sha256(const void *key, size_t keylen,
                           const void *data, size_t datalen,
                           uint8_t *out)
{
    uint8_t k_pad[S3_SHA256_BLOCK_SIZE];
    uint8_t k_ipad[S3_SHA256_BLOCK_SIZE];
    uint8_t k_opad[S3_SHA256_BLOCK_SIZE];
    uint8_t inner_hash[S3_SHA256_DIGEST_LENGTH];
    s3_sha256_ctx ctx;
    int i;

    if (keylen > S3_SHA256_BLOCK_SIZE) {
        s3_sha256((const uint8_t *)key, keylen, k_pad);
        memset(k_pad + S3_SHA256_DIGEST_LENGTH, 0, S3_SHA256_BLOCK_SIZE - S3_SHA256_DIGEST_LENGTH);
    } else {
        memcpy(k_pad, key, keylen);
        memset(k_pad + keylen, 0, S3_SHA256_BLOCK_SIZE - keylen);
    }
    for (i = 0; i < S3_SHA256_BLOCK_SIZE; i++) {
        k_ipad[i] = k_pad[i] ^ 0x36;
        k_opad[i] = k_pad[i] ^ 0x5c;
    }
    s3_sha256_init(&ctx);
    s3_sha256_update(&ctx, k_ipad, S3_SHA256_BLOCK_SIZE);
    s3_sha256_update(&ctx, (const uint8_t *)data, datalen);
    s3_sha256_final(&ctx, inner_hash);

    s3_sha256_init(&ctx);
    s3_sha256_update(&ctx, k_opad, S3_SHA256_BLOCK_SIZE);
    s3_sha256_update(&ctx, inner_hash, S3_SHA256_DIGEST_LENGTH);
    s3_sha256_final(&ctx, out);
}

#else  /* Linux / others: use OpenSSL */

#include <openssl/hmac.h>
#include <openssl/sha.h>
#define S3_SHA256_DIGEST_LENGTH SHA256_DIGEST_LENGTH

#define s3_sha256(data, len, out) SHA256((const unsigned char*)(data), (size_t)(len), (out))

static void s3_hmac_sha256(const void *key, size_t keylen,
                           const void *data, size_t datalen,
                           uint8_t *out)
{
    const EVP_MD *sha256evp = EVP_sha256();
    HMAC(sha256evp, key, (int)keylen,
         (const unsigned char *)data, datalen, out, NULL);
}

#endif /* platform selection */

#endif /* CRYPTO_COMPAT_H */
