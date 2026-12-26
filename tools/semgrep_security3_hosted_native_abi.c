/* First-party hosted native ABI query only. No supplier, policy or scanner.
 * Only newly authored original expression owned by Efstratios Mitridis is
 * designated under LICENSES/Flitz-Noncommercial-1.0.txt. Standard interfaces,
 * dependencies, historical grants and combined products retain their terms.
 * No title, distribution or release claim.
 */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <linux/landlock.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/sysmacros.h>
#include <sys/types.h>
#include <unistd.h>

#if !defined(__linux__) || !defined(__x86_64__) || defined(__ILP32__)
#error "Exact hosted Linux x86_64 ABI only"
#endif
_Static_assert(SYS_landlock_create_ruleset == 444, "fixed Linux x86_64 syscall role");
_Static_assert(LANDLOCK_CREATE_RULESET_VERSION == 1U, "fixed Linux version query flag");

enum { STATUS_CAP = 16384, MAPS_CAP = 131072, PATH_CAP = 1024, MIB = 1024 * 1024 };
enum outcome {
    BOUNDARY,
    LIMITS,
    IMAGE,
    MAPS,
    TASKS,
    STDIO,
    FDS,
    UNSUPPORTED_SYSCALL,
    UNSUPPORTED_KERNEL,
    POLICY_REFUSED,
    QUERY_OTHER,
    ABI_UNSUPPORTED,
    OBSERVED
};

static const char* label(enum outcome value) {
    switch (value) {
    case BOUNDARY:
        return "process-boundary";
    case LIMITS:
        return "resource-limits";
    case IMAGE:
        return "native-image";
    case MAPS:
        return "native-map-roles";
    case TASKS:
        return "single-thread";
    case STDIO:
        return "standard-streams";
    case FDS:
        return "closed-descriptors";
    case UNSUPPORTED_SYSCALL:
        return "unsupported-syscall";
    case UNSUPPORTED_KERNEL:
        return "unsupported-kernel";
    case POLICY_REFUSED:
        return "query-refused";
    case QUERY_OTHER:
        return "query-other";
    case ABI_UNSUPPORTED:
        return "abi-unsupported";
    case OBSERVED:
        return "abi-only";
    }
    return "internal";
}

static int receipt(enum outcome value, unsigned int abi) {
    char body[384];
    const bool success = value == OBSERVED;
    const int count =
        snprintf(body, sizeof body,
                 "FLITZ_SECURITY3_NATIVE_ABI_R1 state=%s predicate=%s abi_observed=%u "
                 "policy_applied=NO seccomp_applied=NO network=NO supplier_execution=NO "
                 "supplementary_groups=UNASSESSED inherited_no_new_privs=UNASSESSED inherited_seccomp=UNASSESSED\n",
                 success ? "OBSERVED_ABI_ONLY" : "HOLD", label(value), abi);
    if (count < 1 || (size_t)count >= sizeof body || write(STDOUT_FILENO, body, (size_t)count) != (ssize_t)count) {
        return 78;
    }
    return success ? 0 : 78;
}

/* The paths here are fixed own-process virtual files, not user inputs.
 * Bounded bytes, one owned descriptor, one close; no foreign FD close.
 */
static bool read_own(const char* path, char* out, size_t cap) {
    const int fd = open(path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0)
        return false;
    bool ok = true;
    size_t total = 0;
    while (total < cap) {
        const ssize_t observed = read(fd, out + total, cap - total);
        if (observed < 0) {
            ok = false;
            break;
        }
        if (observed == 0)
            break;
        total += (size_t)observed;
    }
    if (ok && total == cap) {
        char extra = 0;
        ok = read(fd, &extra, 1) == 0;
    }
    if (close(fd) != 0)
        ok = false;
    if (!ok || total == 0 || memchr(out, '\0', total) != NULL)
        return false;
    out[total] = '\0';
    return true;
}

static bool exact_status(void) {
    char raw[STATUS_CAP + 1];
    if (!read_own("/proc/self/status", raw, STATUS_CAP))
        return false;
    const char* keys[] = {"CapInh:", "CapPrm:", "CapEff:", "CapAmb:", "Threads:"};
    unsigned int seen = 0;
    for (char* line = raw; *line != '\0';) {
        char* end = strchr(line, '\n');
        if (end == NULL)
            return false;
        *end = '\0';
        for (size_t i = 0; i < sizeof keys / sizeof keys[0]; ++i) {
            const size_t n = strlen(keys[i]);
            if (strncmp(line, keys[i], n) != 0)
                continue;
            const unsigned int bit = 1U << i;
            if ((seen & bit) != 0U)
                return false;
            const char* value = line + n;
            while (*value == ' ' || *value == '\t')
                ++value;
            if (strcmp(value, i == 4 ? "1" : "0000000000000000") != 0)
                return false;
            seen |= bit;
        }
        line = end + 1;
    }
    return seen == 31U;
}

static bool exact_limits(void) {
    const struct {
        int role;
        rlim_t value;
    } limits[] = {{RLIMIT_AS, (rlim_t)(768 * MIB)},
                  {RLIMIT_CPU, (rlim_t)60},
                  {RLIMIT_FSIZE, (rlim_t)MIB},
                  {RLIMIT_NOFILE, (rlim_t)128},
                  {RLIMIT_CORE, (rlim_t)0}};
    for (size_t i = 0; i < sizeof limits / sizeof limits[0]; ++i) {
        struct rlimit observed = {0, 0};
        if (getrlimit(limits[i].role, &observed) != 0 || observed.rlim_cur != limits[i].value ||
            observed.rlim_max != limits[i].value)
            return false;
    }
    return true;
}

static bool scalar(const char* s, unsigned int base, uint64_t* result) {
    if (*s == '\0')
        return false;
    uint64_t n = 0;
    for (; *s != '\0'; ++s) {
        unsigned int d = 0;
        if (*s >= '0' && *s <= '9')
            d = (unsigned int)(*s - '0');
        else if (*s >= 'a' && *s <= 'f')
            d = (unsigned int)(*s - 'a') + 10U;
        else
            return false;
        if (d >= base || n > (UINT64_MAX - d) / base)
            return false;
        n = n * base + d;
    }
    *result = n;
    return true;
}

static bool exact_image_path(char path[PATH_CAP]) {
    const ssize_t n = readlink("/proc/self/exe", path, PATH_CAP - 1);
    if (n <= 0 || n >= (ssize_t)(PATH_CAP - 1))
        return false;
    path[(size_t)n] = '\0';
    const char prefix[] = "/home/runner/work/_temp/flitz-security3-hosted-native-abi-";
    const char suffix[] = "/probe";
    const size_t size = (size_t)n;
    const size_t a = sizeof prefix - 1, b = sizeof suffix - 1;
    if (size <= a + b || strncmp(path, prefix, a) != 0 || strcmp(path + size - b, suffix) != 0)
        return false;
    for (size_t i = a; i < size - b; ++i) {
        const char ch = path[i];
        if (!((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_' ||
              ch == '-'))
            return false;
    }
    return true;
}

static bool ordinary_role(const char* path, uid_t owner, bool own, struct stat* row) {
    if (lstat(path, row) != 0 || !S_ISREG(row->st_mode) || row->st_uid != owner || row->st_nlink != 1 ||
        (row->st_mode & 07022U) != 0U || row->st_size < 1)
        return false;
    if (own && (row->st_gid != getgid() || (row->st_mode & 0777U) != 0700U))
        return false;
    return true;
}

static char* field(char** cursor) {
    char* start = *cursor;
    while (*start == ' ')
        ++start;
    if (*start == '\0')
        return NULL;
    char* end = start;
    while (*end != '\0' && *end != ' ')
        ++end;
    if (*end != '\0') {
        *end = '\0';
        ++end;
    }
    *cursor = end;
    return start;
}

static bool split_pair(char* text, char delimiter, unsigned int base, uint64_t* left, uint64_t* right) {
    char* mid = strchr(text, delimiter);
    if (mid == NULL || strchr(mid + 1, delimiter) != NULL)
        return false;
    *mid = '\0';
    return scalar(text, base, left) && scalar(mid + 1, base, right);
}

static bool fixed_perms(const char* s) {
    return strlen(s) == 4 && (s[0] == 'r' || s[0] == '-') && (s[1] == 'w' || s[1] == '-') &&
           (s[2] == 'x' || s[2] == '-') && (s[3] == 'p' || s[3] == 's') && !(s[1] == 'w' && s[2] == 'x');
}

static bool kernel_map(const char* path, bool exec) {
    if (*path == '\0')
        return !exec;
    if (strcmp(path, "[vdso]") == 0 || strcmp(path, "[vsyscall]") == 0)
        return exec;
    return !exec && (strcmp(path, "[vvar]") == 0 || strcmp(path, "[vvar_vclock]") == 0 || strcmp(path, "[heap]") == 0 ||
                     strcmp(path, "[stack]") == 0);
}

/* Exact mapped role evidence from this process only. The outer independently
 * protects/hashes the same named executable and fixed stock files. No raw
 * paths, addresses, inode/device values, or range counts leave the probe.
 */
static bool exact_maps(const char* image) {
    const char* paths[] = {image, "/usr/lib/x86_64-linux-gnu/libc.so.6",
                           "/usr/lib/x86_64-linux-gnu/ld-linux-x86-64.so.2"};
    struct stat rows[3];
    for (size_t i = 0; i < 3; ++i) {
        if (!ordinary_role(paths[i], i == 0 ? getuid() : 0U, i == 0, &rows[i]))
            return false;
    }
    char raw[MAPS_CAP + 1];
    if (!read_own("/proc/self/maps", raw, MAPS_CAP))
        return false;
    unsigned int covered = 0, executable = 0;
    size_t line_count = 0;
    for (char* line = raw; *line != '\0';) {
        char* end = strchr(line, '\n');
        if (end == NULL || ++line_count > 256)
            return false;
        *end = '\0';
        char* cursor = line;
        char *range = field(&cursor), *perms = field(&cursor), *offset = field(&cursor);
        char *device = field(&cursor), *inode = field(&cursor);
        if (range == NULL || perms == NULL || offset == NULL || device == NULL || inode == NULL)
            return false;
        uint64_t lo = 0, hi = 0, off = 0, dev_major = 0, dev_minor = 0, ino = 0;
        if (!split_pair(range, '-', 16U, &lo, &hi) || lo >= hi || !fixed_perms(perms) || !scalar(offset, 16U, &off) ||
            !split_pair(device, ':', 16U, &dev_major, &dev_minor) || !scalar(inode, 10U, &ino))
            return false;
        while (*cursor == ' ')
            ++cursor;
        const bool exec = perms[2] == 'x';
        if (*cursor == '/') {
            size_t i = 0;
            while (i < 3 && strcmp(cursor, paths[i]) != 0)
                ++i;
            if (i == 3 || ino != (uint64_t)rows[i].st_ino || dev_major != (uint64_t)major(rows[i].st_dev) ||
                dev_minor != (uint64_t)minor(rows[i].st_dev))
                return false;
            covered |= 1U << i;
            if (exec)
                executable |= 1U << i;
        } else if (ino != 0 || dev_major != 0 || dev_minor != 0 || !kernel_map(cursor, exec)) {
            return false;
        }
        line = end + 1;
    }
    if (covered != 7U || executable != 7U)
        return false;
    for (size_t i = 0; i < 3; ++i) {
        struct stat again;
        if (!ordinary_role(paths[i], i == 0 ? getuid() : 0U, i == 0, &again) || again.st_dev != rows[i].st_dev ||
            again.st_ino != rows[i].st_ino || again.st_mode != rows[i].st_mode || again.st_uid != rows[i].st_uid ||
            again.st_gid != rows[i].st_gid || again.st_size != rows[i].st_size ||
            again.st_mtim.tv_sec != rows[i].st_mtim.tv_sec || again.st_mtim.tv_nsec != rows[i].st_mtim.tv_nsec ||
            again.st_ctim.tv_sec != rows[i].st_ctim.tv_sec || again.st_ctim.tv_nsec != rows[i].st_ctim.tv_nsec)
            return false;
    }
    return true;
}

/* Exactly the one own numeric task entry and the two directory pseudo names. */
static bool exact_tasks(void) {
    char pid[32];
    const int n = snprintf(pid, sizeof pid, "%ld", (long)getpid());
    if (n <= 0 || (size_t)n >= sizeof pid)
        return false;
    DIR* dir = opendir("/proc/self/task");
    if (dir == NULL)
        return false;
    unsigned int seen = 0;
    bool ok = true;
    for (;;) {
        errno = 0;
        struct dirent* entry = readdir(dir);
        if (entry == NULL) {
            ok = errno == 0;
            break;
        }
        unsigned int bit = 0;
        if (strcmp(entry->d_name, ".") == 0)
            bit = 1U;
        else if (strcmp(entry->d_name, "..") == 0)
            bit = 2U;
        else if (strcmp(entry->d_name, pid) == 0)
            bit = 4U;
        if (bit == 0 || (seen & bit) != 0) {
            ok = false;
            break;
        }
        seen |= bit;
    }
    if (closedir(dir) != 0)
        ok = false;
    return ok && seen == 7U;
}

static bool stream_access(int fd, int expected) {
    const int flags = fcntl(fd, F_GETFL);
    return flags >= 0 && (flags & O_ACCMODE) == expected && (flags & O_PATH) == 0;
}

static bool standard_streams(void) {
    struct stat input, null_device, output, error;
    if (fstat(STDIN_FILENO, &input) != 0 || lstat("/dev/null", &null_device) != 0 ||
        fstat(STDOUT_FILENO, &output) != 0 || fstat(STDERR_FILENO, &error) != 0)
        return false;
    return S_ISCHR(input.st_mode) && S_ISCHR(null_device.st_mode) && input.st_dev == null_device.st_dev &&
           input.st_ino == null_device.st_ino && input.st_rdev == null_device.st_rdev && S_ISFIFO(output.st_mode) &&
           S_ISFIFO(error.st_mode) && (output.st_dev != error.st_dev || output.st_ino != error.st_ino) &&
           stream_access(STDIN_FILENO, O_RDONLY) && stream_access(STDOUT_FILENO, O_WRONLY) &&
           stream_access(STDERR_FILENO, O_WRONLY);
}

/* Refuse a fifth numeric entry; close only the owned directory stream. */
static bool closed_descriptors(void) {
    DIR* dir = opendir("/proc/self/fd");
    if (dir == NULL)
        return false;
    const int owned = dirfd(dir);
    unsigned int seen = 0;
    bool ok = owned >= 3;
    while (ok) {
        errno = 0;
        struct dirent* entry = readdir(dir);
        if (entry == NULL) {
            ok = errno == 0;
            break;
        }
        unsigned int bit = 0;
        if (strcmp(entry->d_name, ".") == 0)
            bit = 1U;
        else if (strcmp(entry->d_name, "..") == 0)
            bit = 2U;
        else {
            uint64_t value = 0;
            if (!scalar(entry->d_name, 10U, &value) || (entry->d_name[0] == '0' && entry->d_name[1] != '\0')) {
                ok = false;
                break;
            }
            if (value <= 2U)
                bit = 1U << ((unsigned int)value + 2U);
            else if (value == (uint64_t)owned)
                bit = 32U;
        }
        if (bit == 0 || (seen & bit) != 0) {
            ok = false;
            break;
        }
        seen |= bit;
    }
    if (closedir(dir) != 0)
        return false;
    if (!ok || seen != 63U)
        return false;
    errno = 0;
    return fcntl(owned, F_GETFD) == -1 && errno == EBADF;
}

int main(int argc, char** argv) {
    (void)argv;
    if (argc != 1 || getuid() == 0 || getuid() != geteuid() || getgid() != getegid() || getpgrp() != getpid() ||
        getsid(0) != getpid() || !exact_status())
        return receipt(BOUNDARY, 0U);
    if (!exact_limits())
        return receipt(LIMITS, 0U);
    char image[PATH_CAP];
    if (!exact_image_path(image))
        return receipt(IMAGE, 0U);
    if (!exact_maps(image))
        return receipt(MAPS, 0U);
    if (!exact_tasks())
        return receipt(TASKS, 0U);
    if (!standard_streams())
        return receipt(STDIO, 0U);
    if (!closed_descriptors())
        return receipt(FDS, 0U);
    errno = 0;
    const long abi =
        syscall(SYS_landlock_create_ruleset, (void*)NULL, (size_t)0, (unsigned long)LANDLOCK_CREATE_RULESET_VERSION);
    const int failure = errno;
    if (abi < 0) {
        if (failure == ENOSYS)
            return receipt(UNSUPPORTED_SYSCALL, 0U);
        if (failure == EOPNOTSUPP)
            return receipt(UNSUPPORTED_KERNEL, 0U);
        if (failure == EACCES || failure == EPERM)
            return receipt(POLICY_REFUSED, 0U);
        return receipt(QUERY_OTHER, 0U);
    }
    if (abi < 1 || abi > 64)
        return receipt(ABI_UNSUPPORTED, 0U);
    if (abi != 6 && abi != 7)
        return receipt(ABI_UNSUPPORTED, (unsigned int)abi);
    return receipt(OBSERVED, (unsigned int)abi);
}
