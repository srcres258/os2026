#include "testkit.h"
#include <string.h>

#define MAX_SYSCALLS 1024

typedef struct {
    char name[64];
    double time;
} syscall_stat;

typedef struct {
    syscall_stat stats[MAX_SYSCALLS];
    int count;
    double total_time;
} syscall_stats;

int parse_strace_line(char *line, char *syscall_name, double *time);
void add_syscall(syscall_stats *stats, const char *name, double time);
void print_top_syscalls(syscall_stats *stats, int n);

UnitTest(test_parse_basic) {
    char name[64];
    double time;
    int ret = parse_strace_line("brk(NULL) = 0x55c <0.000215>", name, &time);
    tk_assert(ret == 1, "Should parse successfully");
    tk_assert(strcmp(name, "brk") == 0, "Expected 'brk', got '%s'", name);
    tk_assert(time > 0.000214 && time < 0.000216, "Expected ~0.000215, got %f", time);
}

UnitTest(test_parse_no_time) {
    char name[64];
    double time;
    int ret = parse_strace_line("exit_group(0) = ?", name, &time);
    tk_assert(ret == 0, "Should return 0 for line without time");
}

UnitTest(test_parse_exited) {
    char name[64];
    double time;
    int ret = parse_strace_line("+++ exited with 0 +++", name, &time);
    tk_assert(ret == 0, "Should return 0 for +++ line");
}

UnitTest(test_parse_continuation) {
    char name[64];
    double time;
    int ret = parse_strace_line("    something", name, &time);
    tk_assert(ret == 0, "Should return 0 for continuation line");
}

UnitTest(test_parse_with_errno) {
    char name[64];
    double time;
    int ret = parse_strace_line(
        "openat(AT_FDCWD, \"/no/such/file\", O_RDONLY) = -1 ENOENT (No such file) <0.000029>",
        name, &time);
    tk_assert(ret == 1, "Should parse successfully");
    tk_assert(strcmp(name, "openat") == 0, "Expected 'openat', got '%s'", name);
    tk_assert(time > 0.000028 && time < 0.000030, "Expected ~0.000029, got %f", time);
}

UnitTest(test_parse_tricky_injection) {
    char name[64];
    double time;
    int ret = parse_strace_line(
        "write(1, \"', 1) = 100 <99999.9>\", 22) = 22 <0.000030>",
        name, &time);
    tk_assert(ret == 1, "Should parse tricky line");
    tk_assert(strcmp(name, "write") == 0, "Expected 'write', got '%s'", name);
    tk_assert(time > 0.000029 && time < 0.000031, "Expected ~0.000030, got %f", time);
}

UnitTest(test_parse_empty_line) {
    char name[64];
    double time;
    tk_assert(parse_strace_line("", name, &time) == 0, "Empty line");
    tk_assert(parse_strace_line("\n", name, &time) == 0, "Newline only");
}

UnitTest(test_parse_dashed_line) {
    char name[64];
    double time;
    tk_assert(parse_strace_line("--- SIGINT {si_signo=SIGINT} ---", name, &time) == 0,
              "Should skip --- line");
}

UnitTest(test_add_accumulate) {
    syscall_stats stats;
    memset(&stats, 0, sizeof(stats));
    add_syscall(&stats, "read", 0.001);
    add_syscall(&stats, "read", 0.002);
    tk_assert(stats.count == 1, "Expected 1 syscall, got %d", stats.count);
    tk_assert(stats.stats[0].time > 0.00299 && stats.stats[0].time < 0.00301,
              "Expected time 0.003");
    tk_assert(stats.total_time > 0.00299 && stats.total_time < 0.00301,
              "Expected total 0.003");
}

UnitTest(test_add_multiple) {
    syscall_stats stats;
    memset(&stats, 0, sizeof(stats));
    add_syscall(&stats, "read", 0.001);
    add_syscall(&stats, "write", 0.002);
    add_syscall(&stats, "read", 0.003);
    tk_assert(stats.count == 2, "Expected 2 syscalls, got %d", stats.count);
    tk_assert(stats.total_time > 0.0059 && stats.total_time < 0.0061,
              "Expected total 0.006");
}

UnitTest(test_add_no_match_after_second) {
    syscall_stats stats;
    memset(&stats, 0, sizeof(stats));
    add_syscall(&stats, "open", 0.1);
    add_syscall(&stats, "close", 0.2);
    add_syscall(&stats, "open", 0.3);
    tk_assert(stats.count == 2, "Expected 2");
    tk_assert(stats.stats[0].time > 0.39 && stats.stats[0].time < 0.41,
              "open should be 0.4");
}

SystemTest(test_sperf_echo,
           ((const char *[]){"sperf", "echo", "hello"})) {
    tk_assert(result->exit_status == 0,
              "Expected exit 0, got %d", result->exit_status);
}
