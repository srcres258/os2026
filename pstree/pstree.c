#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <ctype.h>
#include <unistd.h>
#include <getopt.h>
#include <sys/types.h>

#define MAX_PROCESSES 65536
#define MAX_NAME_LEN 256

static int show_pids = 0;
static int numeric_sort = 0;

typedef struct Process {
    pid_t pid;
    pid_t ppid;
    char comm[MAX_NAME_LEN];
    int nchildren;
    struct Process **children;
} Process;

static Process *processes[MAX_PROCESSES];
static int nprocesses = 0;

static void print_usage(const char *prog) {
    fprintf(stderr, "Usage: %s [OPTIONS]\n", prog);
    fprintf(stderr, "Options:\n");
    fprintf(stderr, "  -p, --show-pids      show PIDs in parentheses\n");
    fprintf(stderr, "  -n, --numeric-sort   sort children by PID (numeric)\n");
    fprintf(stderr, "  -V, --version        show version information\n");
    fprintf(stderr, "  -h, --help           show this help message\n");
}

static void print_version(void) {
    printf("pstree (OS2026 M2) 1.0\n");
}

static void free_processes(void) {
    for (int i = 0; i < nprocesses; i++) {
        if (processes[i]) {
            free(processes[i]->children);
            free(processes[i]);
        }
    }
    nprocesses = 0;
}

static int compare_pid(const void *a, const void *b) {
    const Process *pa = *(const Process **)a;
    const Process *pb = *(const Process **)b;
    return (int)(pa->pid - pb->pid);
}

static void sort_children(Process *parent) {
    if (parent->nchildren > 1 && numeric_sort) {
        qsort(parent->children, parent->nchildren, sizeof(Process *), compare_pid);
    }
}

static Process *find_process_by_pid(pid_t pid) {
    for (int i = 0; i < nprocesses; i++) {
        if (processes[i]->pid == pid) {
            return processes[i];
        }
    }
    return NULL;
}

static int read_process_info(pid_t pid, Process *proc) {
    char path[64];
    char line[4096];
    FILE *f;

    proc->pid = pid;
    proc->nchildren = 0;
    proc->children = NULL;

    snprintf(path, sizeof(path), "/proc/%d/comm", pid);
    f = fopen(path, "r");
    if (!f) return -1;
    if (!fgets(proc->comm, sizeof(proc->comm), f)) {
        fclose(f);
        return -1;
    }
    proc->comm[strcspn(proc->comm, "\n")] = 0;
    fclose(f);

    snprintf(path, sizeof(path), "/proc/%d/stat", pid);
    f = fopen(path, "r");
    if (!f) {
        proc->ppid = -1;
        return 0;
    }
    if (!fgets(line, sizeof(line), f)) {
        fclose(f);
        proc->ppid = -1;
        return 0;
    }
    fclose(f);

    int id;
    char comm[256], state;
    if (sscanf(line, "%d (%255[^)]) %c %d", &id, comm, &state, &proc->ppid) != 4) {
        proc->ppid = -1;
    }

    return 0;
}

static int read_all_processes(void) {
    DIR *d = opendir("/proc");
    if (!d) {
        perror("opendir /proc");
        return -1;
    }

    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (!isdigit((unsigned char)de->d_name[0])) continue;

        pid_t pid = (pid_t)atoi(de->d_name);
        if (pid <= 0) continue;

        Process *proc = malloc(sizeof(Process));
        if (!proc) continue;

        if (read_process_info(pid, proc) == 0) {
            if (nprocesses < MAX_PROCESSES) {
                processes[nprocesses++] = proc;
            } else {
                free(proc);
            }
        } else {
            free(proc);
        }
    }

    closedir(d);
    return 0;
}

static void build_process_tree(void) {
    for (int i = 0; i < nprocesses; i++) {
        processes[i]->children = malloc(sizeof(Process *) * nprocesses);
        processes[i]->nchildren = 0;
    }

    for (int i = 0; i < nprocesses; i++) {
        Process *p = processes[i];
        if (p->ppid <= 0) continue;

        Process *parent = find_process_by_pid(p->ppid);
        if (parent) {
            parent->children[parent->nchildren++] = p;
        }
    }

    for (int i = 0; i < nprocesses; i++) {
        sort_children(processes[i]);
    }
}

static Process *find_root(void) {
    for (int i = 0; i < nprocesses; i++) {
        if (processes[i]->pid == 1) {
            return processes[i];
        }
    }

    for (int i = 0; i < nprocesses; i++) {
        if (processes[i]->ppid == 0) {
            return processes[i];
        }
    }

    return nprocesses > 0 ? processes[0] : NULL;
}

static void print_tree_recursive(Process *root, int depth) {
    if (!root) return;

    if (depth == 0) {
        if (show_pids) {
            printf("%s(%d)\n", root->comm, root->pid);
        } else {
            printf("%s\n", root->comm);
        }
    } else {
        for (int i = 0; i < depth - 1; i++) {
            printf(" |");
        }
        printf(" +--");
        if (show_pids) {
            printf("%s(%d)-\n", root->comm, root->pid);
        } else {
            printf("%s-\n", root->comm);
        }
    }

    if (root->nchildren == 0) return;

    for (int i = 0; i < root->nchildren; i++) {
        for (int j = 0; j < depth; j++) {
            printf(" |");
        }
        printf("\n");
        print_tree_recursive(root->children[i], depth + 1);
    }
}

static void print_tree(Process *root) {
    if (!root) {
        fprintf(stderr, "No root process found\n");
        return;
    }
    print_tree_recursive(root, 0);
}

int main(int argc, char *argv[]) {
    static struct option long_options[] = {
        {"show-pids", no_argument, 0, 'p'},
        {"numeric-sort", no_argument, 0, 'n'},
        {"version", no_argument, 0, 'V'},
        {"help", no_argument, 0, 'h'},
        {0, 0, 0, 0}
    };

    int opt;
    while ((opt = getopt_long(argc, argv, "pnVh", long_options, NULL)) != -1) {
        switch (opt) {
            case 'p':
                show_pids = 1;
                break;
            case 'n':
                numeric_sort = 1;
                break;
            case 'V':
                print_version();
                return 0;
            case 'h':
                print_usage(argv[0]);
                return 0;
            default:
                print_usage(argv[0]);
                return 1;
        }
    }

    if (optind < argc) {
        fprintf(stderr, "Error: unexpected argument\n");
        print_usage(argv[0]);
        return 1;
    }

    if (read_all_processes() != 0) {
        fprintf(stderr, "Failed to read processes\n");
        return 1;
    }

    build_process_tree();

    Process *root = find_root();
    print_tree(root);

    free_processes();
    return 0;
}
