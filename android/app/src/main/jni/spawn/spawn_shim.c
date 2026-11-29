#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <sched.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

typedef struct spawn_action {
    int kind;
    int fd;
    int target;
    char *path;
    int flags;
    mode_t mode;
    struct spawn_action *next;
} spawn_action;

typedef struct {
    spawn_action *actions;
    int count;
} spawn_file_actions;

typedef struct {
    short flags;
    pid_t pgroup;
    int policy;
    struct sched_param param;
    sigset_t sigmask;
    sigset_t sigdefault;
} spawn_attributes;

typedef void *posix_spawn_file_actions_t;
typedef void *posix_spawnattr_t;

int posix_spawn_file_actions_init(posix_spawn_file_actions_t *actions)
{
    if (!actions) return EINVAL;
    spawn_file_actions *value = calloc(1, sizeof(*value));
    if (!value) return ENOMEM;
    *actions = value;
    return 0;
}

int posix_spawn_file_actions_destroy(posix_spawn_file_actions_t *actions)
{
    if (!actions || !*actions) return EINVAL;
    spawn_file_actions *value = *actions;
    while (value->actions) {
        spawn_action *next = value->actions->next;
        free(value->actions->path);
        free(value->actions);
        value->actions = next;
    }
    free(value);
    *actions = NULL;
    return 0;
}

static spawn_action *spawn_action_add(posix_spawn_file_actions_t *actions, int kind)
{
    if (!actions || !*actions) return NULL;
    spawn_file_actions *value = *actions;
    spawn_action *action = calloc(1, sizeof(*action));
    if (!action) return NULL;
    action->kind = kind;
    spawn_action **link = &value->actions;
    while (*link) link = &(*link)->next;
    *link = action;
    value->count++;
    return action;
}

int posix_spawn_file_actions_addopen(posix_spawn_file_actions_t *actions, int fd, const char *path, int flags, mode_t mode)
{
    spawn_action *action = spawn_action_add(actions, 1);
    if (!action || fd < 0) return EINVAL;
    action->fd = fd;
    action->path = path ? strdup(path) : NULL;
    action->flags = flags;
    action->mode = mode;
    return action->path ? 0 : ENOMEM;
}

int posix_spawn_file_actions_adddup2(posix_spawn_file_actions_t *actions, int fd, int target)
{
    spawn_action *action = spawn_action_add(actions, 2);
    if (!action || fd < 0 || target < 0) return EINVAL;
    action->fd = fd;
    action->target = target;
    return 0;
}

int posix_spawn_file_actions_addclose(posix_spawn_file_actions_t *actions, int fd)
{
    spawn_action *action = spawn_action_add(actions, 3);
    if (!action || fd < 0) return EINVAL;
    action->fd = fd;
    return 0;
}

int posix_spawn_file_actions_addchdir_np(posix_spawn_file_actions_t *actions, const char *path)
{
    spawn_action *action = spawn_action_add(actions, 4);
    if (!action || !path) return EINVAL;
    action->path = strdup(path);
    return action->path ? 0 : ENOMEM;
}

int posix_spawnattr_init(posix_spawnattr_t *attributes)
{
    if (!attributes) return EINVAL;
    spawn_attributes *value = calloc(1, sizeof(*value));
    if (!value) return ENOMEM;
    *attributes = value;
    return 0;
}

int posix_spawnattr_destroy(posix_spawnattr_t *attributes)
{
    if (!attributes || !*attributes) return EINVAL;
    free(*attributes);
    *attributes = NULL;
    return 0;
}

int posix_spawnattr_setflags(posix_spawnattr_t *attributes, short flags)
{
    if (!attributes || !*attributes) return EINVAL;
    ((spawn_attributes *)*attributes)->flags = flags;
    return 0;
}

int posix_spawnattr_getflags(const posix_spawnattr_t *attributes, short *flags)
{
    if (!attributes || !*attributes || !flags) return EINVAL;
    *flags = ((spawn_attributes *)*attributes)->flags;
    return 0;
}

int posix_spawnattr_setpgroup(posix_spawnattr_t *attributes, pid_t group)
{
    if (!attributes || !*attributes) return EINVAL;
    ((spawn_attributes *)*attributes)->pgroup = group;
    return 0;
}

int posix_spawnattr_getpgroup(const posix_spawnattr_t *attributes, pid_t *group)
{
    if (!attributes || !*attributes || !group) return EINVAL;
    *group = ((spawn_attributes *)*attributes)->pgroup;
    return 0;
}

int posix_spawnattr_setsigmask(posix_spawnattr_t *attributes, const sigset_t *mask)
{
    if (!attributes || !*attributes || !mask) return EINVAL;
    ((spawn_attributes *)*attributes)->sigmask = *mask;
    return 0;
}

int posix_spawnattr_getsigmask(const posix_spawnattr_t *attributes, sigset_t *mask)
{
    if (!attributes || !*attributes || !mask) return EINVAL;
    *mask = ((spawn_attributes *)*attributes)->sigmask;
    return 0;
}

int posix_spawnattr_setsigdefault(posix_spawnattr_t *attributes, const sigset_t *mask)
{
    return posix_spawnattr_setsigmask(attributes, mask);
}

int posix_spawnattr_getsigdefault(const posix_spawnattr_t *attributes, sigset_t *mask)
{
    return posix_spawnattr_getsigmask(attributes, mask);
}

int posix_spawnattr_setsigmask64(posix_spawnattr_t *attributes, const void *mask)
{
    return posix_spawnattr_setsigmask(attributes, mask);
}

int posix_spawnattr_getsigmask64(const posix_spawnattr_t *attributes, void *mask)
{
    return posix_spawnattr_getsigmask(attributes, mask);
}

int posix_spawnattr_setsigdefault64(posix_spawnattr_t *attributes, const void *mask)
{
    return posix_spawnattr_setsigmask(attributes, mask);
}

int posix_spawnattr_getsigdefault64(const posix_spawnattr_t *attributes, void *mask)
{
    return posix_spawnattr_getsigmask(attributes, mask);
}

int posix_spawnattr_setschedpolicy(posix_spawnattr_t *attributes, int policy)
{
    if (!attributes || !*attributes) return EINVAL;
    ((spawn_attributes *)*attributes)->policy = policy;
    return 0;
}

int posix_spawnattr_getschedpolicy(const posix_spawnattr_t *attributes, int *policy)
{
    if (!attributes || !*attributes || !policy) return EINVAL;
    *policy = ((spawn_attributes *)*attributes)->policy;
    return 0;
}

int posix_spawnattr_setschedparam(posix_spawnattr_t *attributes, const struct sched_param *param)
{
    if (!attributes || !*attributes || !param) return EINVAL;
    ((spawn_attributes *)*attributes)->param = *param;
    return 0;
}

int posix_spawnattr_getschedparam(const posix_spawnattr_t *attributes, struct sched_param *param)
{
    if (!attributes || !*attributes || !param) return EINVAL;
    *param = ((spawn_attributes *)*attributes)->param;
    return 0;
}

static void spawn_apply_actions(spawn_action *action)
{
    for (; action; action = action->next) {
        if (action->kind == 1) {
            int fd = open(action->path, action->flags, action->mode);
            if (fd < 0) _exit(127);
            if (fd != action->fd) {
                if (dup2(fd, action->fd) < 0) _exit(127);
                close(fd);
            }
        } else if (action->kind == 2) {
            if (dup2(action->fd, action->target) < 0) _exit(127);
        } else if (action->kind == 3) {
            close(action->fd);
        } else if (action->kind == 4) {
            if (chdir(action->path) != 0) _exit(127);
        }
    }
}

int posix_spawn(pid_t *pid, const char *path, const posix_spawn_file_actions_t *actions,
                const posix_spawnattr_t *attributes, char *const argv[], char *const envp[])
{
    spawn_attributes *attr = attributes ? *attributes : NULL;
    spawn_file_actions *file_actions = actions ? (spawn_file_actions *)*actions : NULL;
    pid_t child = fork();
    if (child < 0) return errno;
    if (child == 0) {
        if (attr) {
            if (attr->flags & 0x0002) setpgid(0, attr->pgroup);
            if (attr->flags & 0x0008) sigprocmask(SIG_SETMASK, &attr->sigmask, NULL);
            if (attr->policy) sched_setscheduler(0, attr->policy, &attr->param);
        }
        if (file_actions) spawn_apply_actions(file_actions->actions);
        if (envp) execve(path, argv, envp);
        else execv(path, argv);
        _exit(127);
    }
    if (pid) *pid = child;
    if (!attr || !(attr->flags & 0x0040)) {
        int status = 0;
        while (waitpid(child, &status, 0) < 0 && errno == EINTR) {}
    }
    return 0;
}

int posix_spawnp(pid_t *pid, const char *file, const posix_spawn_file_actions_t *actions,
                 const posix_spawnattr_t *attributes, char *const argv[], char *const envp[])
{
    return posix_spawn(pid, file, actions, attributes, argv, envp);
}