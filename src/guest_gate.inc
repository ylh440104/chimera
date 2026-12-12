#include <pthread.h>
#include <time.h>
#include <unistd.h>

static _Thread_local unsigned guest_depth;

/* The guest gate only tracks re-entrancy of guest calls on the current
   thread.  It deliberately does not serialize threads: Unity runs real guest
   pthreads, and if one of them blocks (semaphore, poll, condition) while
   holding a process-wide gate, every other thread including the one that has
   to satisfy the wait stops.  That is a guaranteed deadlock, so the gate is
   per-thread only. */
void chm_guest_lock(void)
{
    guest_depth++;
}
int chm_guest_trylock(void)
{
    guest_depth++;
    return 1;
}
void chm_guest_unlock(void)
{
    if (guest_depth) guest_depth--;
}
unsigned chm_guest_suspend(void)
{
    unsigned depth = guest_depth;
    guest_depth = 0;
    return depth;
}
void chm_guest_resume(unsigned depth)
{
    guest_depth = depth;
}

static void guest_restore_depth(unsigned depth)
{
    while (guest_depth > depth) chm_guest_unlock();
}