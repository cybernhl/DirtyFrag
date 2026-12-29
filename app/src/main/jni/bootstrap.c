#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

#define BLKROSET   0x125d
#define PREFS_PATH "/data/user_de/0/df.root/shared_prefs/dfroot.xml"
#define MODULES_DIR "/data/adb/modules"
#define MARKER_DIR "/data/user_de/0/df.root"

static int pref_true(const char *buf, const char *key)
{
    char needle[64];
    snprintf(needle, sizeof(needle), "name=\"%s\"", key);
    char *p = strstr(buf, needle);
    if (!p) return 0;
    char *tag_end = strchr(p, '>');
    char *v = strstr(p, "value=\"true\"");
    return v && tag_end && v < tag_end;
}

static int read_prefs(char *su_manager, size_t su_manager_size, int *soft_reboot,
        int *disable_modules)
{
    int fd = open(PREFS_PATH, O_RDONLY);
    if (fd < 0) return -1;

    char buf[4096];
    int n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    if (n <= 0) return -1;
    buf[n] = '\0';

    char *p = strstr(buf, "name=\"su_manager\">");
    if (!p) return -1;
    p += strlen("name=\"su_manager\">");
    char *end = strchr(p, '<');
    if (!end) return -1;
    size_t len = end - p;
    if (len == 0 || len >= su_manager_size) return -1;
    memcpy(su_manager, p, len);
    su_manager[len] = '\0';

    *soft_reboot = pref_true(buf, "soft_reboot");
    *disable_modules = pref_true(buf, "disable_modules");

    return 0;
}

static int adopt_zygote_env(void)
{
    FILE *f = popen("pidof zygote64 zygote", "r");
    if (!f) return -1;
    int pid = 0;
    fscanf(f, "%d", &pid);
    pclose(f);
    if (!pid) return -1;

    char path[32];
    snprintf(path, sizeof(path), "/proc/%d/environ", pid);
    int fd = open(path, O_RDONLY);
    if (fd < 0) return -1;
    static char buf[16384];
    int n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    if (n <= 0) return -1;
    buf[n] = '\0';
    for (char *p = buf, *end = buf + n; p < end; p += strlen(p) + 1)
        putenv(p);
    return 0;
}

static int should_ro(const char *name)
{
    size_t len = strlen(name);
    if (!strcmp(name, "super"))  return 1;
    if (!strcmp(name, "misc"))   return 1;
    if (!strcmp(name, "steady")) return 1;
    if (len >= 2 && name[len - 2] == '_' &&
            (name[len - 1] == 'a' || name[len - 1] == 'b'))
        return 1;
    return 0;
}

static int set_partitions_ro(void)
{
    DIR *dir = opendir("/dev/block/by-name");
    if (!dir)
        return -1;

    struct dirent *ent;
    while ((ent = readdir(dir))) {
        if (!should_ro(ent->d_name))
            continue;

        char path[128];
        snprintf(path, sizeof(path), "/dev/block/by-name/%s", ent->d_name);

        int fd = open(path, O_RDONLY);
        if (fd < 0)
            continue;

        struct stat st;
        if (fstat(fd, &st) == 0 && S_ISBLK(st.st_mode)) {
            int on = 1;
            ioctl(fd, BLKROSET, &on);
        }
        close(fd);
    }

    closedir(dir);
    return 0;
}

static int late_load_running(void)
{
    DIR *d = opendir("/proc");
    if (!d)
        return 0;
    struct dirent *e;
    char path[64], buf[256];
    int found = 0;
    while ((e = readdir(d)) != NULL) {
        char *end;
        strtol(e->d_name, &end, 10);
        if (*end) continue;
        snprintf(path, sizeof(path), "/proc/%s/cmdline", e->d_name);
        int fd = open(path, O_RDONLY | O_CLOEXEC);
        if (fd < 0) continue;
        int n = read(fd, buf, sizeof(buf) - 1);
        close(fd);
        if (n <= 0) continue;
        buf[n] = '\0';
        for (int i = 0; i < n; i++)
            if (!buf[i]) buf[i] = ' ';
        /* The staged binary is named apd on APatch and ksud on KernelSU;
         * matching only "ksud" skipped the wait entirely on APatch. */
        if (strstr(buf, "late-load") &&
                (strstr(buf, "ksud") || strstr(buf, "apd"))) {
            found = 1;
            break;
        }
    }
    closedir(d);
    return found;
}

static int spawn_ctx(const char *ctx, char *const argv[])
{
    pid_t pid = fork();
    if (pid < 0)
        return -1;
    if (pid == 0) {
        if (ctx) {
            int fd = open("/proc/self/attr/exec", O_WRONLY);
            if (fd >= 0) { write(fd, ctx, strlen(ctx)); close(fd); }
        }
        execv(argv[0], argv);
        _exit(127);
    }
    return pid;
}

static int run_ctx(const char *ctx, char *const argv[])
{
    pid_t pid = spawn_ctx(ctx, argv);
    if (pid < 0)
        return -1;
    int status;
    waitpid(pid, &status, 0);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static int run_ctx_timeout(const char *ctx, char *const argv[], int timeout_ms,
        int *timed_out)
{
    int status = 0;
    *timed_out = 0;
    pid_t pid = spawn_ctx(ctx, argv);
    if (pid < 0)
        return -1;
    for (int waited = 0; waited < timeout_ms; waited += 20) {
        pid_t r = waitpid(pid, &status, WNOHANG);
        if (r == pid)
            return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
        if (r < 0)
            return -1;
        usleep(20000);
    }
    *timed_out = 1;
    kill(pid, SIGKILL);
    waitpid(pid, &status, 0);
    return 124;
}

/* KernelPatch supercall (syscall 45): command 0x1113 clears
 * selinux_state.enforcing so the init-domain bootstrap can keep writing marker
 * files after apd late-load switches SELinux back to enforcing. */
#define KP_SC_VER 0x1158
#define KP_SC_SELINUX_PERMISSIVE 0x1113
static long kp_selinux_permissive(void)
{
    return syscall(45, "su",
            ((long)KP_SC_VER << 16) | KP_SC_SELINUX_PERMISSIVE,
            0L, 0L, 0L);
}

/* Restore the enforcing state apd late-load left behind once bootstrap has
 * finished its init-domain marker writes and soft-reboot spawn.  The spawned
 * apd runs in u:r:magisk:s0, which APatch's policy keeps permissive, so it and
 * its module-script children stay unrestricted even after enforcing is back. */
static void set_selinux_enforcing(void)
{
    int fd = open("/sys/fs/selinux/enforce", O_WRONLY | O_CLOEXEC);
    if (fd >= 0) {
        ssize_t n = write(fd, "1", 1);
        (void)n;
        close(fd);
    }
}

static void touch(const char *path)
{
    int fd = open(path, O_CREAT | O_WRONLY, 0666);
    if (fd >= 0)
        close(fd);
}

/* Record which kernel boot this run rooted.  Under APatch's mount namespace
 * isolation the app process cannot see /dev/df or /system/bin/su, so
 * BootReceiver uses this boot_id to tell "already rooted this boot" from
 * "autorun still needs to run".  /proc/sys/kernel/random/boot_id survives an
 * emulated soft reboot (only the framework/zygote restarts) and changes on a
 * real reboot, which is exactly the boundary autorun cares about. */
static void write_rooted_boot_id(void)
{
    char id[128];
    int fd = open("/proc/sys/kernel/random/boot_id", O_RDONLY);
    if (fd < 0)
        return;
    int n = read(fd, id, sizeof(id) - 1);
    close(fd);
    if (n <= 0)
        return;
    while (n > 0 && (id[n - 1] == '\n' || id[n - 1] == '\r' || id[n - 1] == ' '))
        n--;
    if (n <= 0)
        return;
    int out = open(MARKER_DIR "/df_rooted_boot_id",
            O_CREAT | O_WRONLY | O_TRUNC, 0644);
    if (out < 0)
        return;
    (void)write(out, id, n);
    close(out);
}

static void kmsg_log(const char *msg)
{
    int fd = open("/dev/kmsg", O_WRONLY | O_CLOEXEC);
    if (fd >= 0) {
        write(fd, msg, strlen(msg));
        close(fd);
    }
}

/* Root-only debug snapshots for kernel module init failures; the shell user
 * cannot read dmesg (dmesg_restrict / SELinux) after the exploit run. */
static void dump_dmesg(const char *name)
{
    char path[256];
    snprintf(path, sizeof(path), MARKER_DIR "/%s", name);
    FILE *out = fopen(path, "w");
    if (!out)
        return;
    FILE *in = popen("/system/bin/dmesg", "r");
    if (in) {
        char buf[4096];
        size_t n;
        while ((n = fread(buf, 1, sizeof(buf), in)) > 0)
            fwrite(buf, 1, n, out);
        pclose(in);
    }
    fflush(out);
    fsync(fileno(out));
    fclose(out);
    chmod(path, 0644);
    sync();
}

/* Preserve the previous boot's panic trace (pstore/ramoops) before this run
 * can panic the kernel again. */
static void dump_pstore(void)
{
    DIR *d = opendir("/sys/fs/pstore");
    if (!d)
        return;
    char path[256];
    snprintf(path, sizeof(path), MARKER_DIR "/pstore_dump.txt");
    FILE *out = fopen(path, "w");
    if (!out) {
        closedir(d);
        return;
    }
    struct dirent *ent;
    while ((ent = readdir(d))) {
        if (ent->d_name[0] == '.')
            continue;
        char src[512];
        snprintf(src, sizeof(src), "/sys/fs/pstore/%s", ent->d_name);
        struct stat st;
        if (stat(src, &st) != 0 || !S_ISREG(st.st_mode))
            continue;
        FILE *in = fopen(src, "r");
        if (!in)
            continue;
        fprintf(out, "===== %s =====\n", ent->d_name);
        char buf[4096];
        size_t n;
        while ((n = fread(buf, 1, sizeof(buf), in)) > 0)
            fwrite(buf, 1, n, out);
        fputc('\n', out);
        fclose(in);
    }
    closedir(d);
    fflush(out);
    fsync(fileno(out));
    fclose(out);
    chmod(path, 0644);
    sync();
}

/* Mark every installed module disabled before ksud runs. A broken module
 * otherwise loads on the next boot and bootloops the device. */
static int disable_modules(void)
{
    DIR *dir = opendir(MODULES_DIR);
    if (!dir) {
        /* A manager that has never had a module installed has no MODULES_DIR at all, and this step
         * exists only so that no module is left enabled - which an absent directory already
         * satisfies. Returning -1 here used to cost the entire root: main() touches dfme1 and exits
         * before ksud is ever started, so a user who switched the Modules card off on such a device
         * could not get root at all, and KernelSU with no modules installed is the ordinary state of
         * an untouched install. Anything other than ENOENT - permission, I/O - is a real failure and
         * still aborts. Nothing is logged: bootstrap has no stdout channel, its only voice is the
         * dfm and dfme nodes exp.c polls, and "there was nothing to disable" has nothing to say. */
        if (errno == ENOENT)
            return 0;
        return -1;
    }

    struct dirent *ent;
    while ((ent = readdir(dir))) {
        if (ent->d_name[0] == '.')
            continue;
        char path[256];
        snprintf(path, sizeof(path), MODULES_DIR "/%s/disable", ent->d_name);
        touch(path);
    }
    closedir(dir);
    return 0;
}

int main(void)
{
    dump_pstore();
    touch(MARKER_DIR "/dfm1");
    sync();

    struct stat st;
    if (stat("/vendor/lib64/libstagefrighthw.so", &st) == 0) touch(MARKER_DIR "/dfm_target_ok");
    else touch(MARKER_DIR "/dfm_target_missing");

    if (stat("/data/user_de/0/df.root/bootstrap", &st) == 0) touch(MARKER_DIR "/dfm_boot_ok");
    else touch(MARKER_DIR "/dfm_boot_missing");

    char stage_path[256];
    snprintf(stage_path, sizeof(stage_path), "/data/user_de/0/df.root/apd");
    if (access(stage_path, F_OK) != 0) {
        snprintf(stage_path, sizeof(stage_path), "/data/user_de/0/df.root/ksud");
    }
    if (access(stage_path, F_OK) == 0) touch(MARKER_DIR "/dfm_ksud_ok");
    else touch(MARKER_DIR "/dfm_ksud_missing");

    char su_manager[256];
    int soft_reboot, disable_mods;
    if (read_prefs(su_manager, sizeof(su_manager), &soft_reboot, &disable_mods) != 0) {
        touch(MARKER_DIR "/dfme0");
        return 1;
    }

    touch(MARKER_DIR "/dfm2");
    if (adopt_zygote_env())
        touch(MARKER_DIR "/dfmw0");

    touch(MARKER_DIR "/dfm3");
    if (set_partitions_ro())
        touch(MARKER_DIR "/dfmw1");

    if (disable_mods) {
        touch(MARKER_DIR "/dfm4");
        if (disable_modules()) {
            touch(MARKER_DIR "/dfme1");
            return 1;
        }
    }

    touch(MARKER_DIR "/dfm5");
    dump_dmesg("df_before_insmod_dmesg.txt");
    int kp_rc = run_ctx(NULL, (char *[]){ "/system/bin/insmod", "/data/user_de/0/df.root/kernelpatch.ko", NULL });
    if (kp_rc == 0) {
        touch(MARKER_DIR "/dfm_kp_ok");
    } else {
        touch(MARKER_DIR "/dfm_kp_fail");
    }
    dump_dmesg("df_kp_insmod_dmesg.txt");
    sync();

    // APatch's apd refuses a bare `late-load` on non-GKI kernels: it tries to
    // derive a KMI name (androidX-Y.Z) from uname and bails with "cannot detect
    // kernel KMI" before it ever checks /sys/module/kernelpatch. Passing the
    // already-staged module path ({root}/kernelpatch.ko) skips KMI detection
    // and also lets apd load the module itself with its no-version-check
    // loader if the strict insmod above failed.
    int is_apd = strstr(stage_path, "/apd") != NULL;
    int late_rc;
    int apd_timed_out = 0;
    if (is_apd) {
        late_rc = run_ctx_timeout(NULL, (char *[]){ stage_path, "late-load",
                        "--package-name", su_manager,
                        "--module", "/data/user_de/0/df.root/kernelpatch.ko",
                        NULL },
                4000, &apd_timed_out);
    } else {
        late_rc = run_ctx_timeout(NULL, (char *[]){ stage_path, "late-load",
                        "--package-name", su_manager, NULL },
                4000, &apd_timed_out);
    }

    /* apd late-load daemonizes at once: run_ctx_timeout only sees the short-lived
     * parent exit 0 while the real worker ("... late-load ...") is still loading
     * kernelpatch and applying magisk policy.  Wait for that worker before
     * touching SELinux or starting soft-reboot; otherwise the late-load worker
     * writes enforce=1 after our permissive call and races the soft reboot. */
    if (late_rc == 0) {
        int waited = 0;
        while (late_load_running()) {
            if (waited >= 30) {
                kmsg_log("dfroot bootstrap: WARNING late-load wait timed out\n");
                break;
            }
            sleep(1);
            waited++;
        }
    }

    /* apd late-load writes 1 to /sys/fs/selinux/enforce before attempting its
     * manager restart (am start).  In init context that am call can block,
     * and enforcing would deny the init-domain marker writes below.  Clear
     * enforcing through our supercall and kill nothing else: the sepolicy
     * policy load has already happened inside apd by this point. */
    long sc_ret = kp_selinux_permissive();

    int jailbreak_ok = (access("/data/adb/ap/jailbreak", F_OK) == 0);
    int success = (late_rc == 0) || jailbreak_ok;

    {
        char rbuf[512];
        int rlen = snprintf(rbuf, sizeof(rbuf),
                "kp_rc=%d late_rc=%d timed_out=%d jailbreak=%d "
                "sc_permissive_ret=%ld is_apd=%d\n",
                kp_rc, late_rc, apd_timed_out, jailbreak_ok,
                sc_ret, is_apd);
        char kbuf[600];
        snprintf(kbuf, sizeof(kbuf),
                "dfroot bootstrap: kp_rc=%d late_rc=%d timed_out=%d "
                "jailbreak=%d sc_ret=%ld is_apd=%d\n",
                kp_rc, late_rc, apd_timed_out, jailbreak_ok, sc_ret, is_apd);
        kmsg_log(kbuf);
        int rfd = open(MARKER_DIR "/df_apd_result.txt",
                O_CREAT | O_WRONLY | O_TRUNC, 0666);
        if (rfd >= 0) {
            write(rfd, rbuf, rlen);
            close(rfd);
        }
    }

    if (success) {
        /* Write the boot_id marker before dfm6: ExploitRunner treats dfm6 as
         * success and BootReceiver immediately checks the marker in resolved(). */
        write_rooted_boot_id();
        touch(MARKER_DIR "/dfm6");
        if (soft_reboot) {
            char su_bin[256];
            snprintf(su_bin, sizeof(su_bin), "/data/adb/apd");
            if (access(su_bin, F_OK) != 0) {
                snprintf(su_bin, sizeof(su_bin), "/data/adb/ksud");
            }
            /* App-only APatch/KernelSU installs (jailbreak mode) have no
             * /data/adb daemon; fall back to the binary staged in the app's
             * device-protected dir, which late-load just used successfully. */
            if (access(su_bin, F_OK) != 0) {
                snprintf(su_bin, sizeof(su_bin), "%s", stage_path);
            }
            /* APatch's policy has no u:r:ksu:s0; its all-allow root domain is
             * u:r:magisk:s0 (kept permissive by APatch's sepolicy).  SELinux is
             * globally permissive right now, so init can write the exec context
             * even though there is no init->magisk transition rule. */
            const char *su_ctx = is_apd ? "u:r:magisk:s0" : "u:r:ksu:s0";
            int srb_rc = run_ctx(su_ctx, (char *[]){ su_bin, "soft-reboot", NULL });
            char kbuf[256];
            snprintf(kbuf, sizeof(kbuf),
                    "dfroot bootstrap: soft-reboot ctx=%s rc=%d\n",
                    su_ctx, srb_rc);
            kmsg_log(kbuf);
        }
    } else {
        touch(MARKER_DIR "/dfme2");
    }
    dump_dmesg("df_kp_apd_dmesg.txt");
    sync();
    set_selinux_enforcing();
    return 0;
}
