#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("usage: t-list template_folder1 template_folder2 ...\nstart path with \\ or ~ to be interpreted as absolute path, otherwise used as relative\n");
        exit(0);
    }

    FILE *out = fopen("./.template_req.txt", "w");
    if (!out) {
        perror("fopen");
        return 1;
    }
    

    for (int i = 1; i < argc; i++) {
        if (*argv[i] == '/' || *argv[i] == '~') { 
            // use as absolute path
            fprintf(out, "%s\n", argv[i]);
        } else {
            fprintf(out, "./%s\n", argv[i]);
        }
    }

    fclose(out);
    return 0;
}
