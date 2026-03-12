#include "tools.c"
#include <libgen.h>

void template_init(char* name, char* exe_dir) {
    struct stat st = {0};
    if (stat(name, &st) == -1) mkdir(name, 0700);
    printf("%s\n", exe_dir);
    cp_folder(concat(exe_dir, "/template"), name, true);
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("usage: t-init template_name1 template_name2 ...\ninitializes empty template.\nstart path with \\ or ~ to be interpreted as absolute path, otherwise used as relative\n");
        exit(0);
    }
    
    char exe_path[PATH_MAX];
    realpath(argv[0], exe_path);
    char *exe_dir = dirname(exe_path);

    for (int i = 1; i < argc; i++) {
        if (*argv[i] == '/' || *argv[i] == '~') { 
            // use as absolute path
            template_init(argv[i], exe_dir);
        } else {
            char *x;
            asprintf(&x, "./%s", argv[i]);
            template_init(x, exe_dir);
            free(x);
        }
    }

    return 0;
}
