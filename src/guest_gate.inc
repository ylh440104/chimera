#include <pthread.h>
#include <time.h>
#include <unistd.h>

static pthread_mutex_t guest_gate = PTHREAD_MUTEX_INITIALIZER;
static _Thread_local unsigned guest_depth;

void chm_guest_lock(void)
{
    if (!guest_depth) {
        /* The gate is held across the whole guest call.  If the guest blocks
           inside a dispatch/poll path it holds this mutex and every other
           thread stops, which looks exactly like a hang with no log output.
           Detect that state instead of waiting forever. */
        struct timespec deadline;
        clock_gettime(CLOCK_REALTIME, &deadline);
        deadline.tv_sec += 5;
        if (pthread_mutex_timedlock(&guest_gate, &deadline) != 0) {
            chm_session *s = chm_foundation_session();
            if (s)
                chm_session_log(s, "gate: guest lock held elsewhere, pid %d, waiting",
                                (int)getpid());
            pthread_mutex_lock(&guest_gate);
        }
    }
    guest_depth++;
}

int chm_guest_trylock(void)
{
    if (guest_depth) { guest_depth++; return 1; }
    if (pthread_mutex_trylock(&guest_gate) == 0) { guest_depth = 1; return 1; }
    return 1; /* diagnostics/reporting must not deadlock behind a hung guest */
}

void chm_guest_unlock(void)
{
    if (!guest_depth) return;
    guest_depth--;
    if (!guest_depth) pthread_mutex_unlock(&guest_gate);
}

unsigned chm_guest_suspend(void)
{
    unsigned depth = guest_depth;
    if (depth) { guest_depth = 0; pthread_mutex_unlock(&guest_gate); }
    return depth;
}

void chm_guest_resume(unsigned depth)
{
    if (depth) { pthread_mutex_lock(&guest_gate); guest_depth = depth; }
}

static void guest_restore_depth(unsigned depth)
{
    while (guest_depth > depth) chm_guest_unlock();
}