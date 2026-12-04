#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/md5.h>
#include <openssl/md4.h>
#include <openssl/sha.h>

static const EVP_MD *cc_digest(unsigned algorithm)
{
    switch (algorithm) {
    case 1: return EVP_sha1();
    case 2: return EVP_sha256();
    case 3: return EVP_sha224();
    case 4: return EVP_sha384();
    case 5: return EVP_sha512();
    case 6: return EVP_md5();
    default: return NULL;
    }
}

static unsigned char *CC_MD5_impl(const void *data, unsigned length, unsigned char *output)
{
    MD5(data, length, output);
    return output;
}

static unsigned char *CC_MD4_impl(const void *data, unsigned length, unsigned char *output)
{
    MD4(data, length, output);
    return output;
}

static unsigned char *CC_SHA224_impl(const void *data, unsigned length, unsigned char *output)
{
    SHA224(data, length, output);
    return output;
}

static unsigned char *CC_SHA256_impl(const void *data, unsigned length, unsigned char *output)
{
    SHA256(data, length, output);
    return output;
}

static unsigned char *CC_SHA384_impl(const void *data, unsigned length, unsigned char *output)
{
    SHA384(data, length, output);
    return output;
}

static unsigned char *CC_SHA512_impl(const void *data, unsigned length, unsigned char *output)
{
    SHA512(data, length, output);
    return output;
}

static int CC_MD5_Final_impl(unsigned char *output, void *context)
{
    return MD5_Final(output, context) ? 1 : 0;
}

static int CC_MD5_Init_impl(void *context)
{
    return MD5_Init(context) ? 1 : 0;
}

static int CC_MD5_Update_impl(void *context, const void *data, unsigned length)
{
    return MD5_Update(context, data, (size_t)length) ? 1 : 0;
}

static int CC_SHA1_Init_impl(void *context)
{
    return SHA1_Init(context) ? 1 : 0;
}

static int CC_SHA1_Update_impl(void *context, const void *data, unsigned length)
{
    return SHA1_Update(context, data, (size_t)length) ? 1 : 0;
}

static int CC_SHA1_Final_impl(unsigned char *output, void *context)
{
    return SHA1_Final(output, context) ? 1 : 0;
}

static unsigned char *CCHmac_impl(unsigned algorithm, const void *key, size_t key_length,
                                  const void *data, size_t data_length, unsigned char *output)
{
    const EVP_MD *md = cc_digest(algorithm);
    unsigned int written = 0;
    if (!md || !output) return NULL;
    HMAC(md, key, (int)key_length, data, data_length, output, &written);
    return output;
}

static const EVP_CIPHER *cc_cipher(unsigned algorithm, unsigned options, int *key_length)
{
    int mode_cbc = ((options >> 1) & 1u) != 0;
    switch (algorithm) {
    case 0:
        *key_length = 16;
        return mode_cbc ? EVP_aes_128_cbc() : EVP_aes_128_ecb();
    case 1:
        *key_length = 8;
        return mode_cbc ? EVP_des_cbc() : EVP_des_ecb();
    case 2:
        *key_length = 24;
        return mode_cbc ? EVP_des_ede3_cbc() : EVP_des_ede3_ecb();
    case 4:
        *key_length = 16;
        return NULL;
    default:
        *key_length = 0;
        return NULL;
    }
}

static int CCCrypt_impl(int operation, unsigned algorithm, unsigned options, const void *key, size_t key_length,
                        const void *iv, const void *data_in, size_t data_length,
                        void *data_out, size_t data_out_available, size_t *data_out_moved)
{
    int expected_key = 0;
    const EVP_CIPHER *cipher = cc_cipher(algorithm, options, &expected_key);
    if (!cipher) return -4301;
    if ((int)key_length < expected_key) return -4301;
    EVP_CIPHER_CTX *context = EVP_CIPHER_CTX_new();
    if (!context) return -4301;
    int written = 0;
    int total = 0;
    int ok = 0;
    int encrypt = operation == 0;
    if (EVP_CipherInit_ex(context, cipher, NULL, key, iv, encrypt)) {
        EVP_CIPHER_CTX_set_padding(context, 0);
        if (EVP_CipherUpdate(context, data_out, &written, data_in, (int)data_length)) {
            total = written;
            if (EVP_CipherFinal_ex(context, (unsigned char *)data_out + total, &written)) {
                total += written;
                ok = 1;
            }
        }
    }
    EVP_CIPHER_CTX_free(context);
    if (!ok) return -4301;
    if (data_out_moved) *data_out_moved = (size_t)total;
    (void)data_out_available;
    return 0;
}

static void *CFHostCreateWithName_impl(void *allocator, void *name)
{
    (void)allocator;
    (void)name;
    static int host_token;
    return &host_token;
}

static signed char CFHostStartInfoResolution_impl(void *host, int info, void *error)
{
    (void)host;
    (void)info;
    (void)error;
    return 1;
}

static void CFHostSetClient_impl(void *host, void *callback, void *context)
{
    (void)host;
    (void)callback;
    (void)context;
}

static void CFHostScheduleWithRunLoop_impl(void *host, void *run_loop, void *mode)
{
    (void)host;
    (void)run_loop;
    (void)mode;
}

static void CFHostUnscheduleFromRunLoop_impl(void *host, void *run_loop, void *mode)
{
    (void)host;
    (void)run_loop;
    (void)mode;
}

static void *CFHostGetAddressing_impl(void *host, signed char *resolved)
{
    (void)host;
    if (resolved) *resolved = 1;
    return fo_array_new();
}

static void *CFNetworkCopySystemProxySettings_impl(void)
{
    return fo_dictionary_new();
}

static void *CFMakeCollectable_impl(void *object)
{
    return object;
}