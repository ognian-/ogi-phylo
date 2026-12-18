// Linux wait4 accounting for one process tree. Keep the command's stdout
// and stderr untouched. Return success when the measurement is complete,
// recording child failures as data. This file is benchmark tooling only.
#define _GNU_SOURCE
#include <errno.h>
#include <stdio.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static long long nanos(void) {
    struct timespec time;
    if (clock_gettime(CLOCK_MONOTONIC, &time)) return -1;
    return time.tv_sec * 1000000000LL + time.tv_nsec;
}

static long long micros(struct timeval v) {
    return v.tv_sec * 1000000LL + v.tv_usec;
}

int main(int argc, char **argv) {
    if (argc < 3 || argv[2][0] != '/') return 1;
    long long start = nanos();
    pid_t pid = fork();
    if (pid < 0) return 1;
    if (!pid) {
        char *const env[] = {"PATH=/nonexistent", "LC_ALL=C", NULL};
        execve(argv[2], argv + 2, env);
        perror("execve");
        _exit(127);
    }
    int status;
    struct rusage ru;
    while (wait4(pid, &status, 0, &ru) < 0)
        if (errno != EINTR) return 1;
    long long end = nanos();
    if (start < 0 || end < start || (!WIFEXITED(status) && !WIFSIGNALED(status))) return 1;
    int code = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
    FILE *f = fopen(argv[1], "wx");
    if (!f) return 1;
    int n = fprintf(f, "%d\t%lld\t%lld\t%lld\t%ld\t%ld\t%ld\n",
                    code, end - start, micros(ru.ru_utime), micros(ru.ru_stime),
                    ru.ru_maxrss, ru.ru_inblock, ru.ru_oublock);
    return n <= 0 || fclose(f) != 0;
}
