#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <time.h>
#include <fcntl.h>
#include <errno.h>

extern char **environ;

#define MAX_SYSCALLS 1024
#define TOP_N 5

typedef struct {
    char name[64];
    double time;
} syscall_stat;

typedef struct {
    syscall_stat stats[MAX_SYSCALLS];
    int count;
    double total_time;
} syscall_stats;

int parse_strace_line(char *line, char *syscall_name, double *time) {
    if (line[0] == ' ' || line[0] == '\t' || line[0] == '\n' || line[0] == '\0')
        return 0;
    if (line[0] == '+' || line[0] == '-')
        return 0;

    char *paren = strchr(line, '(');
    if (!paren)
        return 0;

    int name_len = paren - line;
    if (name_len <= 0 || name_len >= 64)
        return 0;

    char *last_lt = NULL;
    char *p = paren;
    while ((p = strchr(p, '<')) != NULL) {
        last_lt = p;
        p++;
    }
    if (!last_lt)
        return 0;

    char *last_gt = NULL;
    p = last_lt;
    while ((p = strchr(p, '>')) != NULL) {
        last_gt = p;
        p++;
    }
    if (!last_gt || last_gt < last_lt)
        return 0;

    char after_gt = *(last_gt + 1);
    if (after_gt != '\0' && after_gt != '\n' && after_gt != '\r')
        return 0;

    int tlen = last_gt - last_lt - 1;
    if (tlen <= 0 || tlen >= 64)
        return 0;

    char time_str[64];
    memcpy(time_str, last_lt + 1, tlen);
    time_str[tlen] = '\0';

    char *endptr;
    double t = strtod(time_str, &endptr);
    if (endptr == time_str)
        return 0;

    memcpy(syscall_name, line, name_len);
    syscall_name[name_len] = '\0';
    *time = t;
    return 1;
}

void add_syscall(syscall_stats *stats, const char *name, double time) {
    for (int i = 0; i < stats->count; i++) {
        if (strcmp(stats->stats[i].name, name) == 0) {
            stats->stats[i].time += time;
            stats->total_time += time;
            return;
        }
    }
    if (stats->count < MAX_SYSCALLS) {
        strncpy(stats->stats[stats->count].name, name, 63);
        stats->stats[stats->count].name[63] = '\0';
        stats->stats[stats->count].time = time;
        stats->count++;
        stats->total_time += time;
    }
}

static int cmp_stat(const void *a, const void *b) {
    double diff = ((const syscall_stat *)b)->time - ((const syscall_stat *)a)->time;
    return (diff > 0) ? 1 : ((diff < 0) ? -1 : 0);
}

void print_top_syscalls(syscall_stats *stats, int n) {
    if (stats->count == 0 || stats->total_time <= 0)
        return;

    qsort(stats->stats, stats->count, sizeof(syscall_stat), cmp_stat);

    int limit = n < stats->count ? n : stats->count;
    for (int i = 0; i < limit; i++) {
        int ratio = (int)(stats->stats[i].time / stats->total_time * 100 + 0.5);
        printf("%s (%d%%)\n", stats->stats[i].name, ratio);
    }

    char zeros[80];
    memset(zeros, 0, 80);
    fwrite(zeros, 1, 80, stdout);
    fflush(stdout);
}

static int find_executable(const char *name, char *path, size_t size) {
    const char *candidates[] = {
        "/run/current-system/sw/bin/",
        "/usr/bin/",
        "/bin/",
        "/usr/local/bin/",
        NULL
    };

    for (int i = 0; candidates[i]; i++) {
        snprintf(path, size, "%s%s", candidates[i], name);
        if (access(path, X_OK) == 0)
            return 1;
    }

    const char *path_env = getenv("PATH");
    if (path_env) {
        char path_copy[4096];
        strncpy(path_copy, path_env, sizeof(path_copy) - 1);
        path_copy[sizeof(path_copy) - 1] = '\0';
        char *saveptr;
        char *dir = strtok_r(path_copy, ":", &saveptr);
        while (dir) {
            snprintf(path, size, "%s/%s", dir, name);
            if (access(path, X_OK) == 0)
                return 1;
            dir = strtok_r(NULL, ":", &saveptr);
        }
    }

    return 0;
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s COMMAND [ARGS...]\n", argv[0]);
        return 1;
    }

    char strace_path[512];
    if (!find_executable("strace", strace_path, sizeof(strace_path))) {
        fprintf(stderr, "strace not found\n");
        return 1;
    }

    int pipefd[2];
    if (pipe(pipefd) < 0) {
        perror("pipe");
        return 1;
    }

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return 1;
    }

    if (pid == 0) {
        close(pipefd[0]);
        dup2(pipefd[1], STDERR_FILENO);
        close(pipefd[1]);

        int devnull = open("/dev/null", O_WRONLY);
        if (devnull >= 0) {
            dup2(devnull, STDOUT_FILENO);
            close(devnull);
        }

        int strace_argc = 2 + (argc - 1);
        char **strace_argv = malloc((strace_argc + 1) * sizeof(char *));
        strace_argv[0] = "strace";
        strace_argv[1] = "-T";
        for (int i = 1; i < argc; i++)
            strace_argv[1 + i] = argv[i];
        strace_argv[strace_argc] = NULL;

        execve(strace_path, strace_argv, environ);
        perror("execve");
        _exit(1);
    }

    close(pipefd[1]);

    FILE *fp = fdopen(pipefd[0], "r");
    if (!fp) {
        perror("fdopen");
        close(pipefd[0]);
        waitpid(pid, NULL, 0);
        return 1;
    }

    syscall_stats stats;
    memset(&stats, 0, sizeof(stats));

    char line[4096];
    struct timespec last_print;
    clock_gettime(CLOCK_MONOTONIC, &last_print);

    while (fgets(line, sizeof(line), fp)) {
        char name[64];
        double time;
        if (parse_strace_line(line, name, &time)) {
            add_syscall(&stats, name, time);
        }

        struct timespec now;
        clock_gettime(CLOCK_MONOTONIC, &now);
        double elapsed = (now.tv_sec - last_print.tv_sec)
                       + (now.tv_nsec - last_print.tv_nsec) / 1e9;
        if (elapsed >= 0.1 && stats.count > 0) {
            print_top_syscalls(&stats, TOP_N);
            last_print = now;
        }
    }

    if (stats.count > 0)
        print_top_syscalls(&stats, TOP_N);

    fclose(fp);

    int status;
    waitpid(pid, &status, 0);

    return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}
