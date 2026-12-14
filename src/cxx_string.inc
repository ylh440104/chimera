/* Apple-flavoured std::string (libc++ alternate layout).
   Unity links libc++ statically on iOS and imports these helpers from
   libc++.1.dylib, which Android does not ship.  Forwarding them to the NDK
   libc++ hands Apple-layout objects to a data/size/capability layout that
   disagrees, so the shim below owns the object and keeps one layout:

       long : { char *data; size_t size; size_t cap; }
       short: { char data[23]; uint8_t size_and_flag; }   flag bit 7 = long */

#define CHM_STR_NPOS ((size_t)-1)
#define CHM_STR_SHORT_CAP 23u

typedef struct {
    char *data;
    size_t size;
    size_t cap;
} chm_str_long;

static int chm_str_is_long(const void *self)
{
    return (((const unsigned char *)self)[CHM_STR_SHORT_CAP] & 0x80u) != 0;
}

static char *chm_str_data(const void *self)
{
    return chm_str_is_long(self) ? ((chm_str_long *)self)->data : (char *)(uintptr_t)self;
}

static size_t chm_str_size(const void *self)
{
    return chm_str_is_long(self) ? ((chm_str_long *)self)->size
                                 : (size_t)(((const unsigned char *)self)[CHM_STR_SHORT_CAP] & 0x7fu);
}

static size_t chm_str_cap(const void *self)
{
    return chm_str_is_long(self) ? ((chm_str_long *)self)->cap : CHM_STR_SHORT_CAP;
}

static void chm_str_set_size(void *self, size_t size)
{
    if (chm_str_is_long(self)) {
        ((chm_str_long *)self)->size = size;
    } else {
        unsigned char *flag = (unsigned char *)self + CHM_STR_SHORT_CAP;
        *flag = (unsigned char)((*flag & 0x80u) | (size & 0x7fu));
    }
    chm_str_data(self)[size] = 0;
}

static void chm_str_init_empty(void *self)
{
    unsigned char *bytes = self;
    memset(bytes, 0, 24);
    bytes[0] = 0;
    bytes[CHM_STR_SHORT_CAP] = 0;
}

static int chm_str_reserve(void *self, size_t want)
{
    char *old;
    char *fresh;
    size_t size;
    size_t cap;
    size_t next;

    if (!self) return 0;
    if (want <= chm_str_cap(self)) return 1;
    size = chm_str_size(self);
    old = chm_str_data(self);
    cap = chm_str_cap(self);
    next = cap * 2;
    if (next < want) next = want;
    if (next < CHM_STR_SHORT_CAP + 1) next = CHM_STR_SHORT_CAP + 1;
    fresh = malloc(next + 1);
    if (!fresh) return 0;
    if (size) memcpy(fresh, old, size);
    fresh[size] = 0;
    if (chm_str_is_long(self)) free(((chm_str_long *)self)->data);
    ((chm_str_long *)self)->data = fresh;
    ((chm_str_long *)self)->size = size;
    ((chm_str_long *)self)->cap = next;
    ((unsigned char *)self)[CHM_STR_SHORT_CAP] = 0x80u;
    return 1;
}

static void chm_str_set_bytes(void *self, const char *bytes, size_t length)
{
    if (!self) return;
    if (!bytes) {
        chm_str_init_empty(self);
        return;
    }
    if (!chm_str_reserve(self, length)) return;
    if (length) memcpy(chm_str_data(self), bytes, length);
    chm_str_set_size(self, length);
}

static void chm_str_init_bytes(void *self, const char *bytes, size_t length)
{
    if (!self) return;
    chm_str_init_empty(self);
    if (!bytes) return;
    if (length <= CHM_STR_SHORT_CAP) {
        if (length) memcpy(self, bytes, length);
        chm_str_set_size(self, length);
        return;
    }
    chm_str_reserve(self, length);
    if (chm_str_is_long(self)) {
        if (length) memcpy(((chm_str_long *)self)->data, bytes, length);
        chm_str_set_size(self, length);
    }
}

static void chm_str_append_bytes(void *self, const char *bytes, size_t length)
{
    size_t size;
    if (!self || !bytes || !length) return;
    size = chm_str_size(self);
    if (!chm_str_reserve(self, size + length)) return;
    memmove(chm_str_data(self) + size, bytes, length);
    chm_str_set_size(self, size + length);
}

static void chm_str_append_fill(void *self, size_t count, char value)
{
    size_t size;
    if (!self || !count) return;
    size = chm_str_size(self);
    if (!chm_str_reserve(self, size + count)) return;
    memset(chm_str_data(self) + size, (unsigned char)value, count);
    chm_str_set_size(self, size + count);
}

static void chm_str_erase_range(void *self, size_t position, size_t count)
{
    size_t size;
    if (!self) return;
    size = chm_str_size(self);
    if (position > size) return;
    if (count == CHM_STR_NPOS || count > size - position) count = size - position;
    memmove(chm_str_data(self) + position, chm_str_data(self) + position + count,
            size - position - count);
    chm_str_set_size(self, size - count);
}

static void chm_str_insert_bytes(void *self, size_t position, const char *bytes, size_t length)
{
    size_t size;
    if (!self || !bytes || !length) return;
    size = chm_str_size(self);
    if (position > size) position = size;
    if (!chm_str_reserve(self, size + length)) return;
    memmove(chm_str_data(self) + position + length, chm_str_data(self) + position,
            size - position);
    memcpy(chm_str_data(self) + position, bytes, length);
    chm_str_set_size(self, size + length);
}

/* ---- the imported libc++ entry points ---- */

static void *chm_str_init(void *self, const char *bytes, size_t length);
static void *chm_str_init(void *self, const char *bytes, size_t length)
{
    chm_str_init_bytes(self, bytes, length);
    return self;
}

static void *chm_str_append_cstr(void *self, const char *bytes)
{
    chm_str_append_bytes(self, bytes, bytes ? strlen(bytes) : 0);
    return self;
}

static void *chm_str_append_len(void *self, const char *bytes, size_t length)
{
    chm_str_append_bytes(self, bytes, length);
    return self;
}

static void *chm_str_append_range(void *self, const void *other, size_t position, size_t length)
{
    const char *bytes;
    size_t size;
    if (!self || !other) return self;
    bytes = chm_str_data(other);
    size = chm_str_size(other);
    if (position > size) return self;
    if (length == CHM_STR_NPOS || length > size - position) length = size - position;
    chm_str_append_bytes(self, bytes + position, length);
    return self;
}

static void *chm_str_append_fill_entry(void *self, size_t count, char value)
{
    chm_str_append_fill(self, count, value);
    return self;
}

static void *chm_str_assign_cstr(void *self, const char *bytes)
{
    chm_str_set_bytes(self, bytes, bytes ? strlen(bytes) : 0);
    return self;
}

static void *chm_str_assign_len(void *self, const char *bytes, size_t length)
{
    chm_str_set_bytes(self, bytes, length);
    return self;
}

static void *chm_str_assign_string(void *self, const void *other)
{
    if (!self || !other || self == other) return self;
    chm_str_set_bytes(self, chm_str_data(other), chm_str_size(other));
    return self;
}

static void *chm_str_assign_char(void *self, char value)
{
    chm_str_set_bytes(self, &value, 1);
    return self;
}

static void *chm_str_copy(void *self, const void *other)
{
    if (!self) return self;
    if (!other) { chm_str_init_empty(self); return self; }
    chm_str_init_bytes(self, chm_str_data(other), chm_str_size(other));
    return self;
}

static void *chm_str_substr_copy(void *self, const void *other, size_t position,
                                 size_t length, const void *allocator)
{
    const char *bytes;
    size_t size;
    (void)allocator;
    if (!self) return self;
    if (!other) { chm_str_init_empty(self); return self; }
    bytes = chm_str_data(other);
    size = chm_str_size(other);
    if (position > size) position = size;
    if (length == CHM_STR_NPOS || length > size - position) length = size - position;
    chm_str_init_bytes(self, bytes + position, length);
    return self;
}

static void chm_str_destroy(void *self)
{
    if (!self) return;
    if (chm_str_is_long(self)) {
        free(((chm_str_long *)self)->data);
        chm_str_init_empty(self);
    }
}

static void *chm_str_insert_cstr(void *self, size_t position, const char *bytes)
{
    chm_str_insert_bytes(self, position, bytes, bytes ? strlen(bytes) : 0);
    return self;
}

static void *chm_str_replace_range(void *self, size_t position, size_t count,
                                   const char *bytes, size_t length)
{
    size_t size;
    if (!self) return self;
    size = chm_str_size(self);
    if (position > size) position = size;
    if (count == CHM_STR_NPOS || count > size - position) count = size - position;
    chm_str_erase_range(self, position, count);
    chm_str_insert_bytes(self, position, bytes, length);
    return self;
}

static void *chm_str_resize(void *self, size_t size, char value)
{
    size_t current;
    if (!self) return self;
    current = chm_str_size(self);
    if (size > current) chm_str_append_fill(self, size - current, value);
    else if (size < current) {
        if (!chm_str_reserve(self, size)) return self;
        chm_str_set_size(self, size);
    }
    return self;
}

static void *chm_str_reserve_entry(void *self, size_t want)
{
    chm_str_reserve(self, want);
    return self;
}

static void *chm_str_push_back(void *self, char value)
{
    chm_str_append_fill(self, 1, value);
    return self;
}

static void *chm_str_grow_by(void *self, size_t old_cap, size_t delta, size_t old_size,
                             size_t copy, size_t erase, size_t add)
{
    (void)old_cap;
    (void)old_size;
    (void)copy;
    (void)erase;
    (void)add;
    chm_str_reserve(self, chm_str_size(self) + delta);
    return self;
}

static void *chm_str_at(void *self, size_t position)
{
    if (!self || position >= chm_str_size(self)) return NULL;
    return chm_str_data(self) + position;
}

static size_t chm_str_find(void *self, char value, size_t position)
{
    size_t size;
    const char *bytes;
    const char *hit;
    if (!self) return CHM_STR_NPOS;
    size = chm_str_size(self);
    if (position >= size) return CHM_STR_NPOS;
    bytes = chm_str_data(self);
    hit = memchr(bytes + position, (unsigned char)value, size - position);
    return hit ? (size_t)(hit - bytes) : CHM_STR_NPOS;
}

static size_t chm_str_rfind(void *self, char value, size_t position)
{
    size_t size;
    const char *bytes;
    if (!self) return CHM_STR_NPOS;
    size = chm_str_size(self);
    if (!size) return CHM_STR_NPOS;
    if (position >= size) position = size - 1;
    bytes = chm_str_data(self);
    while (position + 1) {
        if (bytes[position] == value) return position;
        if (!position) break;
        position--;
    }
    return CHM_STR_NPOS;
}

static int chm_str_compare_cstr(void *self, const char *other)
{
    size_t size;
    size_t other_size;
    int order;
    if (!self || !other) return 0;
    size = chm_str_size(self);
    other_size = strlen(other);
    order = memcmp(chm_str_data(self), other, size < other_size ? size : other_size);
    if (order) return order;
    return size < other_size ? -1 : size > other_size ? 1 : 0;
}

static int chm_str_compare_range(void *self, size_t position, size_t count,
                                 const char *other, size_t other_length)
{
    size_t size;
    const char *bytes;
    size_t span;
    int order;
    if (!self) return 0;
    size = chm_str_size(self);
    bytes = chm_str_data(self);
    if (position > size) position = size;
    if (count == CHM_STR_NPOS || count > size - position) count = size - position;
    span = count < other_length ? count : other_length;
    order = memcmp(bytes + position, other, span);
    if (order) return order;
    return count < other_length ? -1 : count > other_length ? 1 : 0;
}

static void chm_str_throw(const char *what)
{
    chm_session *session = chm_foundation_session();
    if (session) chm_session_log(session, "cxx string: %s", what);
}

static void chm_str_throw_length(void) { chm_str_throw("length error ignored"); }
static void chm_str_throw_range(void) { chm_str_throw("range error ignored"); }

/* operator+(const char*, const basic_string&) returns by value (sret in x8). */
static void chm_str_concat(void *result, const char *left, const void *right)
{
    size_t left_size = left ? strlen(left) : 0;
    size_t right_size = right ? chm_str_size(right) : 0;
    chm_str_init_bytes(result, left, left_size);
    if (right_size) chm_str_append_bytes(result, chm_str_data(right), right_size);
}
