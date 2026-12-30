#define _GNU_SOURCE

#include <errno.h>
#include <fcntl.h>
#include <linux/mount.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/statvfs.h>
#include <unistd.h>

extern int capsula_open_tree(const char *path, unsigned int recursive);
extern int capsula_move_mount(int tree_fd, const char *target_path);
extern int capsula_mount_setattr(const char *path, unsigned long long attr_set, unsigned int recursive);
extern int capsula_unshare_namespaces(unsigned int flags);
extern int capsula_make_root_private(void);
extern int capsula_mount_tmpfs(const char *target, unsigned int mode, unsigned long long size_bytes, unsigned int readonly);
extern int capsula_bind_mount(const char *src, const char *dst, unsigned int readonly);
extern int capsula_mkdir_p(const char *path, unsigned int mode);
extern int capsula_close_fd(int fd);
extern int capsula_drop_all_caps_and_switch_ids(unsigned int uid, unsigned int gid, int set_no_new_privs);
extern int capsula_execve(const char *prog, const unsigned char *argv_p, size_t argv_len,
                          const unsigned char *envp_p, size_t envp_len);

static int status_has(const char *needle) {
    FILE *f = fopen("/proc/self/status", "r");
    if (!f) return 0;
    char line[256];
    int found = 0;
    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, needle)) {
            found = 1;
            break;
        }
    }
    fclose(f);
    return found;
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    const char *base = argv[1];
    char secret[512], app[512], hello[512], deny[512], work[512], ok[512], masked[512];
    snprintf(secret, sizeof(secret), "%s/secret.txt", base);
    snprintf(app, sizeof(app), "%s/app", base);
    snprintf(hello, sizeof(hello), "%s/app/hello.txt", base);
    snprintf(deny, sizeof(deny), "%s/app/deny.txt", base);
    snprintf(work, sizeof(work), "%s/work", base);
    snprintf(ok, sizeof(ok), "%s/work/ok.txt", base);
    snprintf(masked, sizeof(masked), "%s/work/masked.txt", base);

    int app_fd = capsula_open_tree(app, 1);
    if (app_fd < 0) return 10;
    int work_fd = capsula_open_tree(work, 1);
    if (work_fd < 0) return 11;

    if (capsula_unshare_namespaces(7) != 0) return 12;
    if (capsula_make_root_private() != 0) return 13;
    if (capsula_mount_tmpfs(base, 0755, 16777216ULL, 0) != 0) return 14;

    if (access(secret, F_OK) == 0 || errno != ENOENT) return 15;

    if (capsula_mkdir_p(app, 0755) != 0) return 16;
    if (capsula_move_mount(app_fd, app) != 0) return 17;
    if (capsula_close_fd(app_fd) != 0) return 18;
    if (capsula_mount_setattr(app, MOUNT_ATTR_RDONLY | MOUNT_ATTR_NOSUID | MOUNT_ATTR_NODEV, 1) != 0) return 19;

    int rfd = open(hello, O_RDONLY);
    if (rfd < 0) return 20;
    close(rfd);
    errno = 0;
    int wfd = open(deny, O_CREAT | O_WRONLY, 0600);
    if (wfd >= 0 || errno != EROFS) return 21;

    if (capsula_mkdir_p(work, 0755) != 0) return 22;
    if (capsula_move_mount(work_fd, work) != 0) return 23;
    if (capsula_close_fd(work_fd) != 0) return 24;
    if (capsula_mount_setattr(work, MOUNT_ATTR_NOSUID | MOUNT_ATTR_NODEV, 1) != 0) return 25;
    int okfd = open(ok, O_CREAT | O_WRONLY, 0666);
    if (okfd < 0) return 26;
    close(okfd);

    int mfd = open(masked, O_CREAT | O_WRONLY, 0644);
    if (mfd < 0) return 27;
    if (write(mfd, "topsecret", 9) != 9) return 27;
    close(mfd);
    if (capsula_bind_mount("/dev/null", masked, 1) != 0) return 28;
    int mrd = open(masked, O_RDONLY);
    if (mrd < 0) return 29;
    char tmp[16];
    ssize_t got = read(mrd, tmp, sizeof(tmp));
    struct statvfs sv;
    int sv_ok = (fstatvfs(mrd, &sv) == 0 && (sv.f_flag & ST_RDONLY) != 0);
    close(mrd);
    if (got != 0) return 30;
    if (!sv_ok) return 31;

    if (capsula_drop_all_caps_and_switch_ids(65534, 65534, 1) != 0) return 32;
    if (getuid() != 65534 || geteuid() != 65534 || getgid() != 65534 || getegid() != 65534) return 33;
    if (!status_has("CapEff:\t0000000000000000")) return 34;
    if (!status_has("CapPrm:\t0000000000000000")) return 35;
    if (!status_has("CapInh:\t0000000000000000")) return 36;
    if (!status_has("CapBnd:\t0000000000000000")) return 37;
    if (!status_has("NoNewPrivs:\t1")) return 38;

    const unsigned char a[] = "/bin/sh\0-c\0printf '%s:%s' \"$CAPSULA_TEST\" \"$PATH\"\0";
    const unsigned char e[] = "CAPSULA_TEST=isolated_ok\0PATH=/bin:/usr/bin\0";
    capsula_execve("/bin/sh", a, sizeof(a) - 1, e, sizeof(e) - 1);
    return 39;
}
