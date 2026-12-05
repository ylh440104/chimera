#include <openssl/ssl.h>
#include <openssl/err.h>
#include <openssl/x509.h>
#include <openssl/pkcs12.h>
#include <openssl/bio.h>

typedef int (*chm_ssl_read_fn)(void *connection, void *data, size_t *length);
typedef int (*chm_ssl_write_fn)(void *connection, const void *data, size_t *length);

typedef struct {
    SSL_CTX *context;
    SSL *session;
    BIO *transport;
    void *connection;
    chm_ssl_read_fn read_fn;
    chm_ssl_write_fn write_fn;
    int peer_trust;
    int handshaked;
    char peer_id[128];
    char alpn[64];
} chm_ssl_connection;

typedef struct {
    chm_ssl_connection *owner;
} chm_ssl_bio_state;

static int chm_ssl_bio_create(BIO *bio)
{
    BIO_set_init(bio, 1);
    BIO_set_data(bio, NULL);
    return 1;
}

static int chm_ssl_bio_destroy(BIO *bio)
{
    if (!bio) return 0;
    BIO_set_data(bio, NULL);
    BIO_set_init(bio, 0);
    return 1;
}

static int chm_ssl_bio_write(BIO *bio, const char *data, int length)
{
    chm_ssl_connection *connection = BIO_get_data(bio);
    size_t written = (size_t)length;
    if (!connection || !connection->write_fn) return -1;
    if (connection->write_fn(connection->connection, data, &written)) return -1;
    return (int)written;
}

static int chm_ssl_bio_read(BIO *bio, char *data, int length)
{
    chm_ssl_connection *connection = BIO_get_data(bio);
    size_t got = (size_t)length;
    if (!connection || !connection->read_fn) return -1;
    if (connection->read_fn(connection->connection, data, &got)) return -1;
    return (int)got;
}

static long chm_ssl_bio_ctrl(BIO *bio, int command, long number, void *pointer)
{
    (void)bio;
    (void)number;
    (void)pointer;
    if (command == BIO_CTRL_FLUSH) return 1;
    return 0;
}

static BIO_METHOD *chm_ssl_bio_method(void)
{
    static BIO_METHOD *method;
    if (!method) {
        method = BIO_meth_new(BIO_TYPE_SOURCE_SINK, "chimera transport");
        if (method) {
            BIO_meth_set_create(method, chm_ssl_bio_create);
            BIO_meth_set_destroy(method, chm_ssl_bio_destroy);
            BIO_meth_set_read(method, chm_ssl_bio_read);
            BIO_meth_set_write(method, chm_ssl_bio_write);
            BIO_meth_set_ctrl(method, chm_ssl_bio_ctrl);
        }
    }
    return method;
}

static chm_ssl_connection *chm_ssl_lookup(void *handle)
{
    return (chm_ssl_connection *)handle;
}

static void *chm_ssl_create_context(void *allocator)
{
    chm_ssl_connection *connection;
    (void)allocator;
    connection = calloc(1, sizeof(*connection));
    if (!connection) return NULL;
    connection->context = SSL_CTX_new(TLS_client_method());
    if (!connection->context) {
        free(connection);
        return NULL;
    }
    SSL_CTX_set_min_proto_version(connection->context, TLS1_2_VERSION);
    SSL_CTX_set_verify(connection->context, SSL_VERIFY_NONE, NULL);
    connection->session = SSL_new(connection->context);
    if (!connection->session) {
        SSL_CTX_free(connection->context);
        free(connection);
        return NULL;
    }
    connection->transport = BIO_new(chm_ssl_bio_method());
    if (!connection->transport) {
        SSL_free(connection->session);
        SSL_CTX_free(connection->context);
        free(connection);
        return NULL;
    }
    BIO_set_data(connection->transport, connection);
    SSL_set_bio(connection->session, connection->transport, connection->transport);
    return connection;
}

static int chm_ssl_set_connection(void *handle, void *connection)
{
    chm_ssl_connection *state = chm_ssl_lookup(handle);
    if (!state) return -50;
    state->connection = connection;
    return 0;
}

static int chm_ssl_set_io_funcs(void *handle, chm_ssl_read_fn read_fn, chm_ssl_write_fn write_fn)
{
    chm_ssl_connection *state = chm_ssl_lookup(handle);
    if (!state) return -50;
    state->read_fn = read_fn;
    state->write_fn = write_fn;
    return 0;
}

static int chm_ssl_handshake(void *handle)
{
    chm_ssl_connection *state = chm_ssl_lookup(handle);
    int result;
    if (!state || !state->session) return -50;
    if (state->handshaked) return 0;
    if (!state->connection || !state->read_fn || !state->write_fn) return -50;
    result = SSL_connect(state->session);
    if (result != 1) {
        int error = SSL_get_error(state->session, result);
        if (error == SSL_ERROR_WANT_READ || error == SSL_ERROR_WANT_WRITE) return -9803;
        return -9800;
    }
    state->handshaked = 1;
    state->peer_trust = 1;
    return 0;
}

static int chm_ssl_read(void *handle, void *data, size_t *length)
{
    chm_ssl_connection *state = chm_ssl_lookup(handle);
    int got;
    if (!state || !length || !data) return -50;
    if (!state->handshaked) return -9803;
    got = SSL_read(state->session, data, (int)*length);
    if (got > 0) {
        *length = (size_t)got;
        return 0;
    }
    {
        int error = SSL_get_error(state->session, got);
        if (error == SSL_ERROR_WANT_READ || error == SSL_ERROR_WANT_WRITE) return -9803;
        if (error == SSL_ERROR_ZERO_RETURN) {
            *length = 0;
            return -9800;
        }
    }
    *length = 0;
    return -9800;
}

static int chm_ssl_write(void *handle, const void *data, size_t *length)
{
    chm_ssl_connection *state = chm_ssl_lookup(handle);
    int written;
    if (!state || !length || !data) return -50;
    if (!state->handshaked) return -9803;
    written = SSL_write(state->session, data, (int)*length);
    if (written > 0) {
        *length = (size_t)written;
        return 0;
    }
    {
        int error = SSL_get_error(state->session, written);
        if (error == SSL_ERROR_WANT_READ || error == SSL_ERROR_WANT_WRITE) return -9803;
    }
    *length = 0;
    return -9800;
}

static int chm_ssl_close(void *handle)
{
    chm_ssl_connection *state = chm_ssl_lookup(handle);
    if (!state) return -50;
    if (state->session && state->handshaked) SSL_shutdown(state->session);
    return 0;
}

static int chm_ssl_dispose(void *handle)
{
    chm_ssl_connection *state = chm_ssl_lookup(handle);
    if (!state) return -50;
    if (state->session) SSL_free(state->session);
    if (state->context) SSL_CTX_free(state->context);
    free(state);
    return 0;
}

static size_t chm_ssl_buffered(void *handle)
{
    chm_ssl_connection *state = chm_ssl_lookup(handle);
    if (!state || !state->session) return 0;
    return (size_t)SSL_pending(state->session);
}

static int chm_ssl_negotiated_cipher(void *handle, void *cipher)
{
    chm_ssl_connection *state = chm_ssl_lookup(handle);
    const SSL_CIPHER *selected;
    if (!state || !cipher) return -50;
    selected = SSL_get_current_cipher(state->session);
    if (!selected) return -9800;
    ((uint32_t *)cipher)[0] = (uint32_t)SSL_CIPHER_get_protocol_id(selected);
    return 0;
}

static int chm_ssl_supported_ciphers(void *handle, void *ciphers_out)
{
    (void)handle;
    (void)ciphers_out;
    return 0;
}

static int chm_ssl_set_enabled_ciphers(void *handle, const void *ciphers, size_t count)
{
    char cipher_list[512];
    size_t used = 0;
    chm_ssl_connection *state = chm_ssl_lookup(handle);
    if (!state || !ciphers) return -50;
    cipher_list[0] = 0;
    for (size_t i = 0; i < count; i++) {
        uint16_t value = ((const uint16_t *)ciphers)[i];
        int written = snprintf(cipher_list + used, sizeof(cipher_list) - used, "%sTLS_%04X",
                               used ? ":" : "", value);
        if (written <= 0 || (size_t)(used + written) >= sizeof(cipher_list)) break;
        used += (size_t)written;
        if (i == 0) continue;
    }
    if (!used) return 0;
    SSL_set_cipher_list(state->session, cipher_list);
    return 0;
}

static int chm_ssl_set_alpn(void *handle, const void *protocols)
{
    static unsigned char wire[256];
    size_t used = 0;
    chm_ssl_connection *state = chm_ssl_lookup(handle);
    if (!state || !protocols) return -50;
    for (size_t i = 0; i < 16; i++) {
        const char *name = ((const char *const *)protocols)[i];
        size_t length;
        if (!name) break;
        length = strlen(name);
        if (!length || length > 255 || used + length + 1 >= sizeof(wire)) continue;
        wire[used++] = (unsigned char)length;
        memcpy(wire + used, name, length);
        used += length;
    }
    if (!used) return 0;
    SSL_set_alpn_protos(state->session, wire, (unsigned int)used);
    return 0;
}

static int chm_ssl_set_certificate(void *handle, const void *identity)
{
    (void)handle;
    (void)identity;
    return 0;
}

static int chm_ssl_set_peer_id(void *handle, const void *peer_id, size_t length)
{
    chm_ssl_connection *state = chm_ssl_lookup(handle);
    if (!state) return -50;
    if (!peer_id || !length) {
        state->peer_id[0] = 0;
        return 0;
    }
    if (length >= sizeof(state->peer_id)) length = sizeof(state->peer_id) - 1;
    memcpy(state->peer_id, peer_id, length);
    state->peer_id[length] = 0;
    return 0;
}

static int chm_ssl_copy_peer_trust(void *handle, void **trust)
{
    chm_ssl_connection *state = chm_ssl_lookup(handle);
    if (!state || !trust) return -50;
    if (!state->handshaked) return -9803;
    *trust = state->peer_trust ? (void *)state : NULL;
    return *trust ? 0 : -9800;
}

static size_t chm_sec_random_copy_bytes(void *buffer, size_t count)
{
    if (!buffer) return 12;
    arc4random_buf(buffer, count);
    return 0;
}

static int chm_sec_trust_anchor_only(void *trust, signed char anchor_only)
{
    (void)anchor_only;
    return trust ? 0 : 12;
}

static int chm_sec_item_update(const void *query, const void *attributes)
{
    (void)query;
    (void)attributes;
    return -25300;
}

static void *chm_sec_certificate_summary(void *certificate)
{
    X509 *x509 = (X509 *)certificate;
    char summary[256];
    if (!x509) return NULL;
    summary[0] = 0;
    X509_NAME_oneline(X509_get_subject_name(x509), summary, (int)sizeof(summary));
    return chm_foundation_string(summary);
}

static void *chm_sec_identity_certificate(void *identity)
{
    typedef struct {
        X509 *certificate;
        EVP_PKEY *key;
    } chm_identity;
    chm_identity *entry = (chm_identity *)identity;
    return entry ? (void *)entry->certificate : NULL;
}

static int chm_sec_pkcs12_import(void *data, const void *options, void **items)
{
    typedef struct {
        X509 *certificate;
        EVP_PKEY *key;
    } chm_identity;
    const void *bytes = NULL;
    size_t length = 0;
    const unsigned char *cursor;
    PKCS12 *container;
    EVP_PKEY *key = NULL;
    X509 *certificate = NULL;
    STACK_OF(X509) *chain = NULL;
    chm_identity *identity;
    (void)options;
    if (!items) return 12;
    *items = NULL;
    if (!data || !chm_foundation_data_bytes(data, &bytes, &length) || !length) return 12;
    cursor = (const unsigned char *)bytes;
    container = d2i_PKCS12(NULL, &cursor, (long)length);
    if (!container) return -25257;
    if (!PKCS12_parse(container, "", &key, &certificate, &chain)) {
        PKCS12_free(container);
        return -25264;
    }
    PKCS12_free(container);
    identity = calloc(1, sizeof(*identity));
    if (!identity) return 12;
    identity->certificate = certificate;
    identity->key = key;
    *items = identity;
    return 0;
}