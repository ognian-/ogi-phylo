// Fork after this small executable has replaced the Python measurement driver.
// This keeps the driver's large address space out of the loader's RSS history.
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

namespace {
double seconds(const timespec& value) {
  return static_cast<double>(value.tv_sec) + static_cast<double>(value.tv_nsec) * 1e-9;
}
double seconds(const timeval& value) {
  return static_cast<double>(value.tv_sec) + static_cast<double>(value.tv_usec) * 1e-6;
}
}

int main(int argc, char** argv) {
  if (argc < 4 || __builtin_strcmp(argv[1], "--metrics-fd")) {
    fprintf(stderr, "usage: ogi_phylo_measure --metrics-fd FD COMMAND [ARG ...]\n");
    return 2;
  }
  char* end = nullptr;
  errno = 0;
  long descriptor = strtol(argv[2], &end, 10);
  if (errno || !end || *end || descriptor < 3 || descriptor > INT_MAX) {
    fprintf(stderr, "invalid measurement descriptor\n");
    return 2;
  }
  timespec start{}, finish{};
  if (clock_gettime(CLOCK_MONOTONIC, &start)) { perror("clock_gettime"); return 1; }
  pid_t child = fork();
  if (child < 0) { perror("fork"); return 1; }
  if (!child) {
    close(static_cast<int>(descriptor));
    execv(argv[3], argv + 3);
    perror("loader execv");
    _exit(127);
  }
  int status = 0;
  rusage usage{};
  pid_t waited;
  do { waited = wait4(child, &status, 0, &usage); } while (waited < 0 && errno == EINTR);
  if (waited != child) { perror("wait4"); return 1; }
  if (clock_gettime(CLOCK_MONOTONIC, &finish)) { perror("clock_gettime"); return 1; }
  if (dprintf(static_cast<int>(descriptor),
              "process_wall_seconds\t%.9f\npeak_rss_kib\t%ld\nuser_seconds\t%.9f\nsystem_seconds\t%.9f\n",
              seconds(finish) - seconds(start), usage.ru_maxrss,
              seconds(usage.ru_utime), seconds(usage.ru_stime)) < 0) {
    perror("measurement write"); return 1;
  }
  if (WIFEXITED(status)) return WEXITSTATUS(status);
  return WIFSIGNALED(status) ? 128 + WTERMSIG(status) : 1;
}
