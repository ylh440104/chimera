#define _GNU_SOURCE
#include <assert.h>
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#define KEY_LIMIT 1024
#define ITERATIONS 4
#define INDEX_MASK 1023
#define GENERATION_MAX 0x003fffff
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int allocated[KEY_LIMIT];
static uint32_t generations[KEY_LIMIT];
static void (*destructors[KEY_LIMIT])(void *);
static pthread_key_t values_key;
static pthread_key_t guard_key;
static pthread_once_t values_once = PTHREAD_ONCE_INIT;
static pthread_once_t guard_once = PTHREAD_ONCE_INIT;
static int values_error;
static int guard_error;
typedef struct {
    void *values[KEY_LIMIT];
    uint32_t generations[KEY_LIMIT];
} values;
static void values_destroy(void *value);
static void values_init(void)
{
    values_error = pthread_key_create(&values_key, values_destroy);
}
static void guard_init(void)
{
    guard_error = pthread_key_create(&guard_key, NULL);
}
static values *values_get(int create)
{
    pthread_once(&guard_once, guard_init);
    if (guard_error)
        return NULL;
    pthread_once(&values_once, values_init);
    if (values_error)
        return NULL;
    values *state = pthread_getspecific(values_key);
    if (!state && create) {
        state = calloc(1, sizeof(*state));
        if (!state || pthread_setspecific(values_key, state)) {
            free(state);
            return NULL;
        }
    }
    return state;
}
static int key_decode(uint64_t key, unsigned *index, uint32_t *generation)
{
    if (!key || key > UINT32_MAX)
        return EINVAL;
    uint32_t value = (uint32_t)key;
    *index = value & INDEX_MASK;
    *generation = value >> 10;
    return *generation && *generation <= GENERATION_MAX ? 0 : EINVAL;
}
static int key_lookup(uint64_t key, unsigned *index, uint32_t *generation, void (**destructor)(void *))
{
    if (key_decode(key, index, generation))
        return 0;
    pthread_mutex_lock(&lock);
    int valid = allocated[*index] && generations[*index] == *generation;
    if (destructor)
        *destructor = valid ? destructors[*index] : NULL;
    pthread_mutex_unlock(&lock);
    return valid;
}
static void values_destroy(void *value)
{
    values *state = value;
    if (!state)
        return;
    if (pthread_setspecific(guard_key, state)) {
        free(state);
        return;
    }
    if (pthread_setspecific(values_key, NULL)) {
        pthread_setspecific(guard_key, NULL);
        free(state);
        return;
    }
    for (int iteration = 0; iteration < ITERATIONS; ++iteration) {
        if (pthread_setspecific(guard_key, state))
            break;
        int called = 0;
        for (unsigned index = 0; index < KEY_LIMIT; ++index) {
            void *item = state->values[index];
            uint32_t generation = state->generations[index];
            if (!item)
                continue;
            state->values[index] = NULL;
            state->generations[index] = 0;
            void (*destructor)(void *) = NULL;
            key_lookup((generation << 10) | index, &index, &generation, &destructor);
            if (destructor) {
                called = 1;
                destructor(item);
            }
        }
        if (!called)
            break;
    }
    free(state);
}
static int key_create(uint64_t *key, void (*destructor)(void *))
{
    if (!key)
        return EINVAL;
    pthread_mutex_lock(&lock);
    for (unsigned index = 0; index < KEY_LIMIT; ++index) {
        if (allocated[index])
            continue;
        generations[index] = generations[index] % GENERATION_MAX + 1;
        allocated[index] = 1;
        destructors[index] = destructor;
        *key = (generations[index] << 10) | index;
        pthread_mutex_unlock(&lock);
        return 0;
    }
    pthread_mutex_unlock(&lock);
    return EAGAIN;
}
static int key_delete(uint64_t key)
{
    unsigned index;
    uint32_t generation;
    if (key_decode(key, &index, &generation))
        return EINVAL;
    pthread_mutex_lock(&lock);
    if (!allocated[index] || generations[index] != generation) {
        pthread_mutex_unlock(&lock);
        return EINVAL;
    }
    allocated[index] = 0;
    destructors[index] = NULL;
    pthread_mutex_unlock(&lock);
    return 0;
}
static void *key_get(uint64_t key)
{
    unsigned index;
    uint32_t generation;
    if (!key_lookup(key, &index, &generation, NULL))
        return NULL;
    values *state = values_get(0);
    return state && state->generations[index] == generation ? state->values[index] : NULL;
}
static int key_set(uint64_t key, const void *value)
{
    unsigned index;
    uint32_t generation;
    if (!key_lookup(key, &index, &generation, NULL))
        return EINVAL;
    values *state = values_get(value != NULL);
    if (!state && value)
        return ENOMEM;
    if (state) {
        state->values[index] = (void *)value;
        state->generations[index] = value ? generation : 0;
    }
    return 0;
}
static uint64_t key_one;
static uint64_t key_two;
static uint64_t key_destroy;
static uint64_t key_reuse;
static int destroy_count;
static void count_destroy(void *value)
{
    assert(value == (void *)(uintptr_t)0x4321);
    destroy_count++;
}
static void reuse_destroy(void *value)
{
    long iteration = (long)value;
    if (iteration < 2)
        assert(key_set(key_reuse, (void *)(iteration + 1)) == 0);
}
static void *worker(void *context)
{
    (void)context;
    assert(key_get(key_one) == NULL);
    assert(key_set(key_one, (void *)(uintptr_t)0x1234) == 0);
    assert(key_set(key_two, (void *)(uintptr_t)0x5678) == 0);
    assert(key_get(key_one) == (void *)(uintptr_t)0x1234);
    assert(key_set(key_destroy, (void *)(uintptr_t)0x4321) == 0);
    assert(key_set(key_reuse, (void *)0) == 0);
    return NULL;
}
int main(void)
{
    pthread_t thread;
    uint64_t deleted, stale;
    assert(key_create(&key_one, NULL) == 0);
    assert(key_create(&key_two, NULL) == 0);
    assert(key_create(&key_destroy, count_destroy) == 0);
    assert(key_create(&key_reuse, reuse_destroy) == 0);
    assert(key_create(&deleted, NULL) == 0);
    assert(key_delete(deleted) == 0);
    assert(key_set(deleted, (void *)1) == EINVAL);
    stale = key_one;
    assert(key_delete(key_one) == 0);
    assert(key_create(&key_one, NULL) == 0);
    assert(stale != key_one && key_set(stale, (void *)2) == EINVAL && key_get(stale) == NULL);
    assert(pthread_create(&thread, NULL, worker, NULL) == 0);
    assert(pthread_join(thread, NULL) == 0);
    pthread_once(&guard_once, guard_init);
    values *main_values = pthread_getspecific(guard_key);
    if (main_values)
        values_destroy(main_values);
    assert(destroy_count == 1);
    assert(key_get(key_one) == NULL);
    assert(key_delete(key_one) == 0);
    assert(key_delete(key_two) == 0);
    assert(key_delete(key_destroy) == 0);
    assert(key_delete(key_reuse) == 0);
    return 0;
}