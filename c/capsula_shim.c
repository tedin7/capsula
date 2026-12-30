#define _GNU_SOURCE

#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <limits.h>
#include <linux/capability.h>
#include <linux/mount.h>
#include <pwd.h>
#include <sched.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <unistd.h>

#define CAPSULA_NS_MOUNT 1u
#define CAPSULA_NS_IPC   2u
#define CAPSULA_NS_UTS   4u
#define CAPSULA_NS_MASK  (CAPSULA_NS_MOUNT | CAPSULA_NS_IPC | CAPSULA_NS_UTS)

#define CAPSULA_ATTR_MASK \
    (MOUNT_ATTR_RDONLY | MOUNT_ATTR_NOSUID | MOUNT_ATTR_NODEV | MOUNT_ATTR_NOEXEC)

_Static_assert(MOUNT_ATTR_RDONLY == 0x01u, "MOUNT_ATTR_RDONLY ABI mismatch");
_Static_assert(MOUNT_ATTR_NOSUID == 0x02u, "MOUNT_ATTR_NOSUID ABI mismatch");
_Static_assert(MOUNT_ATTR_NODEV  == 0x04u, "MOUNT_ATTR_NODEV ABI mismatch");
_Static_assert(MOUNT_ATTR_NOEXEC == 0x08u, "MOUNT_ATTR_NOEXEC ABI mismatch");

static int neg_errno(void) {
    return errno > 0 ? -errno : -EIO;
}

int capsula_open_tree(const char *path, uint32_t recursive) {
    if (!path || path[0] == '\0') {
        return -EINVAL;
    }
    unsigned int flags = OPEN_TREE_CLONE | OPEN_TREE_CLOEXEC | (recursive ? AT_RECURSIVE : 0u);
    long fd = syscall(SYS_open_tree, AT_FDCWD, path, flags);
    if (fd < 0) {
        return neg_errno();
    }
    // Detach peer-group propagation immediately so clones opened before unshare()
    // can never propagate subsequent mounts back into the host namespace.
    struct mount_attr attr;
    memset(&attr, 0, sizeof(attr));
    attr.propagation = MS_PRIVATE;
    unsigned int sattr_flags = AT_EMPTY_PATH | (recursive ? AT_RECURSIVE : 0u);
    if (syscall(SYS_mount_setattr, (int)fd, "", sattr_flags, &attr, sizeof(attr)) < 0) {
        int err = neg_errno();
        close((int)fd);
        return err;
    }
    return (int)fd;
}

int capsula_move_mount(int tree_fd, const char *target_path) {
    if (tree_fd < 0 || !target_path || target_path[0] == '\0') {
        return -EINVAL;
    }
    if (syscall(SYS_move_mount, tree_fd, "", AT_FDCWD, target_path, MOVE_MOUNT_F_EMPTY_PATH) < 0) {
        return neg_errno();
    }
    return 0;
}

int capsula_mount_setattr(const char *path, uint64_t attr_set, uint32_t recursive) {
    if (!path || path[0] == '\0' || (attr_set & ~CAPSULA_ATTR_MASK) != 0) {
        return -EINVAL;
    }
    struct mount_attr attr;
    memset(&attr, 0, sizeof(attr));
    attr.attr_set = attr_set;
    unsigned int flags = recursive ? AT_RECURSIVE : 0u;
    if (syscall(SYS_mount_setattr, AT_FDCWD, path, flags, &attr, sizeof(attr)) < 0) {
        return neg_errno();
    }
    return 0;
}

int capsula_unshare_namespaces(uint32_t flags) {
    if ((flags & ~CAPSULA_NS_MASK) != 0) {
        return -EINVAL;
    }
    int kflags = 0;
    if (flags & CAPSULA_NS_MOUNT) kflags |= CLONE_NEWNS;
    if (flags & CAPSULA_NS_IPC)   kflags |= CLONE_NEWIPC;
    if (flags & CAPSULA_NS_UTS)   kflags |= CLONE_NEWUTS;
    if (kflags == 0) {
        return 0;
    }
    return unshare(kflags) < 0 ? neg_errno() : 0;
}

int capsula_make_root_private(void) {
    return mount(NULL, "/", NULL, MS_REC | MS_PRIVATE, NULL) < 0 ? neg_errno() : 0;
}

int capsula_mount_tmpfs(const char *target, uint32_t mode, uint64_t size_bytes, uint32_t readonly) {
    if (!target || target[0] == '\0') {
        return -EINVAL;
    }
    char opts[128];
    int n;
    if (size_bytes > 0) {
        n = snprintf(opts, sizeof(opts), "mode=0%o,size=%llu",
                     mode & 07777u, (unsigned long long)size_bytes);
    } else {
        n = snprintf(opts, sizeof(opts), "mode=0%o", mode & 07777u);
    }
    if (n < 0 || (size_t)n >= sizeof(opts)) {
        return -EINVAL;
    }
    unsigned long mflags = MS_NOSUID | MS_NODEV | (readonly ? MS_RDONLY : 0ul);
    return mount("tmpfs", target, "tmpfs", mflags, opts) < 0 ? neg_errno() : 0;
}

int capsula_bind_mount(const char *src, const char *dst, uint32_t readonly) {
    if (!src || !dst || src[0] == '\0' || dst[0] == '\0') {
        return -EINVAL;
    }
    if (mount(src, dst, NULL, MS_BIND, NULL) < 0) {
        return neg_errno();
    }
    if (readonly) {
        int rc = capsula_mount_setattr(dst, MOUNT_ATTR_RDONLY, 0);
        if (rc < 0) {
            (void)umount2(dst, MNT_DETACH);
            return rc;
        }
    }
    return 0;
}

int capsula_mkdir_p(const char *path, uint32_t mode) {
    if (!path || path[0] != '/') {
        return -EINVAL;
    }
    size_t len = strlen(path);
    if (len >= PATH_MAX) {
        return -ENAMETOOLONG;
    }
    char buf[PATH_MAX];
    memcpy(buf, path, len + 1);
    while (len > 1 && buf[len - 1] == '/') {
        buf[--len] = '\0';
    }
    mode_t m = (mode_t)(mode & 07777u);
    for (char *p = buf + 1; *p != '\0'; p++) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(buf, m) < 0 && errno != EEXIST) {
                return neg_errno();
            }
            struct stat st;
            if (stat(buf, &st) < 0) return neg_errno();
            if (!S_ISDIR(st.st_mode)) return -ENOTDIR;
            *p = '/';
        }
    }
    if (mkdir(buf, m) < 0 && errno != EEXIST) {
        return neg_errno();
    }
    struct stat st;
    if (stat(buf, &st) < 0) return neg_errno();
    return S_ISDIR(st.st_mode) ? 0 : -ENOTDIR;
}

int capsula_close_fd(int fd) {
    if (fd < 0) {
        return -EBADF;
    }
    return close(fd) < 0 ? neg_errno() : 0;
}

int capsula_drop_all_caps_and_switch_ids(uint32_t uid, uint32_t gid, int set_no_new_privs) {
    for (int cap = 0; cap < 64; cap++) {
        if (prctl(PR_CAPBSET_DROP, (unsigned long)cap, 0, 0, 0) < 0 && errno != EINVAL) {
            return neg_errno();
        }
    }
    if (setgroups(0, NULL) < 0) return neg_errno();
    if (setresgid((gid_t)gid, (gid_t)gid, (gid_t)gid) < 0) return neg_errno();
    if (setresuid((uid_t)uid, (uid_t)uid, (uid_t)uid) < 0) return neg_errno();

    struct __user_cap_header_struct hdr;
    struct __user_cap_data_struct data[2];
    memset(&hdr, 0, sizeof(hdr));
    memset(data, 0, sizeof(data));
    hdr.version = _LINUX_CAPABILITY_VERSION_3;
    hdr.pid = 0;
    if (syscall(SYS_capset, &hdr, data) < 0) {
        return neg_errno();
    }
    if (set_no_new_privs && prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) < 0) {
        return neg_errno();
    }
    return 0;
}

int capsula_lookup_user(const char *username, uint32_t *out_uid, uint32_t *out_gid) {
    if (!username || username[0] == '\0' || !out_uid || !out_gid) {
        return -EINVAL;
    }
    long init = sysconf(_SC_GETPW_R_SIZE_MAX);
    size_t bufsize = (init > 0 && init <= 1048576L) ? (size_t)init : 16384u;
    for (;;) {
        char *buf = malloc(bufsize);
        if (!buf) return -ENOMEM;
        struct passwd pwd;
        struct passwd *result = NULL;
        int rc = getpwnam_r(username, &pwd, buf, bufsize, &result);
        if (rc == ERANGE && bufsize < 1048576u) {
            free(buf);
            bufsize *= 2u;
            continue;
        }
        if (rc != 0) {
            free(buf);
            return -rc;
        }
        if (!result) {
            free(buf);
            return -ENOENT;
        }
        *out_uid = (uint32_t)result->pw_uid;
        *out_gid = (uint32_t)result->pw_gid;
        free(buf);
        return 0;
    }
}

int capsula_chdir(const char *path) {
    if (!path || path[0] == '\0') {
        return -EINVAL;
    }
    return chdir(path) < 0 ? neg_errno() : 0;
}

static int unpack_nul(const uint8_t *packed, size_t len, char **out_copy, char ***out_vec) {
    if (len == 0) {
        char **vec = calloc(1, sizeof(char *));
        if (!vec) return -ENOMEM;
        *out_copy = NULL;
        *out_vec = vec;
        return 0;
    }
    if (!packed || packed[len - 1] != '\0') {
        return -EINVAL;
    }
    size_t count = 0;
    for (size_t i = 0; i < len; i++) {
        if (packed[i] == '\0') count++;
    }
    char *copy = malloc(len);
    char **vec = calloc(count + 1, sizeof(char *));
    if (!copy || !vec) {
        free(copy);
        free(vec);
        return -ENOMEM;
    }
    memcpy(copy, packed, len);
    size_t idx = 0;
    vec[idx++] = copy;
    for (size_t i = 0; i + 1 < len; i++) {
        if (copy[i] == '\0') {
            vec[idx++] = copy + i + 1;
        }
    }
    vec[idx] = NULL;
    *out_copy = copy;
    *out_vec = vec;
    return 0;
}

int capsula_execve(const char *prog, const uint8_t *argv_packed, size_t argv_len,
                   const uint8_t *envp_packed, size_t envp_len) {
    if (!prog || prog[0] == '\0') {
        return -EINVAL;
    }
    char *argv_copy = NULL;
    char **argv = NULL;
    char *envp_copy = NULL;
    char **envp = NULL;
    int rc = unpack_nul(argv_packed, argv_len, &argv_copy, &argv);
    if (rc < 0) return rc;
    rc = unpack_nul(envp_packed, envp_len, &envp_copy, &envp);
    if (rc < 0) {
        free(argv_copy);
        free(argv);
        return rc;
    }
    execve(prog, argv, envp);
    int err = neg_errno();
    free(argv_copy);
    free(argv);
    free(envp_copy);
    free(envp);
    return err;
}
