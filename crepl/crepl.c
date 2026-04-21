#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include <unistd.h>
#include <sys/wait.h>

#define MAX_DECLS 256
#define MAX_LINE 4096

static char *declarations[MAX_DECLS];
static int num_decls = 0;
static int expr_counter = 0;

static bool run_gcc(const char *c_path, const char *so_path) {
    pid_t pid = fork();
    if (pid == 0) {
        execlp("gcc", "gcc", "-shared", "-fPIC", "-w",
               "-Wno-implicit-function-declaration",
               c_path, "-o", so_path, NULL);
        _exit(1);
    }
    if (pid < 0) return false;
    int status;
    waitpid(pid, &status, 0);
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static void add_declaration(const char *func_def) {
    if (num_decls >= MAX_DECLS) return;
    const char *brace = strchr(func_def, '{');
    if (!brace) return;
    int len = (int)(brace - func_def);
    while (len > 0 && (func_def[len - 1] == ' ' ||
                       func_def[len - 1] == '\t' ||
                       func_def[len - 1] == '\n'))
        len--;
    char *decl = malloc(len + 3);
    memcpy(decl, func_def, len);
    decl[len] = ';';
    decl[len + 1] = '\n';
    decl[len + 2] = '\0';
    declarations[num_decls++] = decl;
}

static void write_declarations(FILE *f) {
    for (int i = 0; i < num_decls; i++) {
        fputs(declarations[i], f);
    }
}

static bool create_temp_paths(char *c_path, char *so_path, int size) {
    char tmp[] = "/tmp/crepl_XXXXXX";
    int fd = mkstemp(tmp);
    if (fd < 0) return false;
    close(fd);
    snprintf(c_path, size, "%s.c", tmp);
    snprintf(so_path, size, "%s.so", tmp);
    rename(tmp, c_path);
    return true;
}

bool compile_and_load_function(const char *function_def) {
    char c_path[256], so_path[256];
    if (!create_temp_paths(c_path, so_path, sizeof(c_path)))
        return false;

    FILE *f = fopen(c_path, "w");
    if (!f) { unlink(c_path); return false; }

    write_declarations(f);
    fprintf(f, "%s\n", function_def);
    fclose(f);

    if (!run_gcc(c_path, so_path)) {
        unlink(c_path);
        unlink(so_path);
        return false;
    }

    void *handle = dlopen(so_path, RTLD_NOW | RTLD_GLOBAL);
    if (!handle) {
        unlink(c_path);
        unlink(so_path);
        return false;
    }

    add_declaration(function_def);
    unlink(c_path);
    unlink(so_path);
    return true;
}

bool evaluate_expression(const char *expression, int *result) {
    char c_path[256], so_path[256];
    if (!create_temp_paths(c_path, so_path, sizeof(c_path)))
        return false;

    FILE *f = fopen(c_path, "w");
    if (!f) { unlink(c_path); return false; }

    write_declarations(f);
    fprintf(f, "int __expr_wrapper_%d() { return (%s); }\n",
            expr_counter++, expression);
    fclose(f);

    if (!run_gcc(c_path, so_path)) {
        unlink(c_path);
        unlink(so_path);
        return false;
    }

    void *handle = dlopen(so_path, RTLD_NOW);
    if (!handle) {
        unlink(c_path);
        unlink(so_path);
        return false;
    }

    char sym[64];
    snprintf(sym, sizeof(sym), "__expr_wrapper_%d", expr_counter - 1);

    typedef int (*fn_t)(void);
    fn_t fn = (fn_t)dlsym(handle, sym);
    if (!fn) {
        dlclose(handle);
        unlink(c_path);
        unlink(so_path);
        return false;
    }

    *result = fn();
    dlclose(handle);
    unlink(c_path);
    unlink(so_path);
    return true;
}

int main() {
    if (getenv("TK_RUN") || getenv("TK_VERBOSE"))
        return 0;

    char line[MAX_LINE];
    while (true) {
        printf("crepl> ");
        fflush(stdout);
        if (!fgets(line, sizeof(line), stdin)) break;

        int len = strlen(line);
        if (len > 0 && line[len - 1] == '\n') line[--len] = '\0';
        if (len == 0) continue;

        if (strncmp(line, "int ", 4) == 0) {
            if (compile_and_load_function(line))
                printf("Added: %s\n", line);
            else
                printf("Compile Error.\n");
        } else {
            int result;
            if (evaluate_expression(line, &result))
                printf("(%s) == %d\n", line, result);
            else
                printf("Compile Error.\n");
        }
        fflush(stdout);
    }
    return 0;
}
