#include <dirent.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "constants.c"

typedef enum {
    EMPTY,
    BLOCK_CODE,
    INLINE_CODE,
    BLOCK_MATH,
    BLOCK_YAML,
    INLINE_LINK_LINK,
    INLINE_LINK_NAME,
    INLINE_TAG,
    INLINE_MATH   
} Type;

typedef struct {
    char link[LINK_BUF];
    int linksize;
    char name[LINE_BUF];
    int namesize;
} Link;

void link_init(Link *l) {
    l->namesize = 0;
    l->linksize = 0;
}

typedef struct {
    Type arr[MAX_STACK_SIZE];
    int top;
} Stack;

void stack_init(Stack  *stack) {
    stack->top=-1;
};

int StackIsFull(Stack *stack) {
    return stack->top == MAX_STACK_SIZE - 1;  
}

Type push(Stack *stack, Type val) {
    if (StackIsFull(stack)) {
        printf("More than %d types opened.\n", MAX_STACK_SIZE);
        return val;
    }
    stack->arr[++stack->top] = val;
    return val;
};

Type peek(Stack *stack) {
    if (stack->top==-1) return EMPTY;
    return stack->arr[stack->top];
};

Type pop(Stack *stack) {
    if (stack->top > 0) {
        return stack->arr[--stack->top];
    } else {
        stack->top--;
        return EMPTY;
    }
};

typedef struct Node {
    char *path;
    char *name;
    char *deep_path;
    struct Node *next;
} Node;


char * concat(char* a, char* b) {
        char *out;
        asprintf(&out, "%s%s", a, b);
        return out;
}

char **concat_refs(char **a, const char **b)
{
    size_t na = 0, nb = 0;
    while (a && a[na]) na++;
    while (b && b[nb]) nb++;

    char **res = realloc(a, (na + nb + 1) * sizeof *res);
    if (!res) return NULL;

    for (size_t i = 0; i < nb; i++)
        res[na + i] = (char *)b[i];

    res[na + nb] = NULL;
    return res;
}

void free_list(char **list)
{
    if (!list) return;
    for (size_t i = 0; list[i]; i++){
        printf("%s", list[i]);
    }
    free(list);
}

int list_add(char ***list, const char *s)
{
    size_t n = 0;
    while (*list && (*list)[n])
        n++;

    char **tmp = realloc(*list, (n + 2) * sizeof *tmp);
    if (!tmp)
        return -1;

    tmp[n] = strdup(s);
    if (!tmp[n]) {
        free(tmp);
        return -1;
    }

    tmp[n + 1] = NULL;
    *list = tmp;
    return 0;
}



int cp(const char *src, const char *dst)
{
    FILE *in = fopen(src, "rb");
    FILE *out = fopen(dst, "wb");
    if (!in || !out) return -1;

    char buf[4096];
    size_t n; //will get freed before return, right?
    while ((n = fread(buf, 1, sizeof buf, in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) {
            fclose(in);
            fclose(out);
            return -1;
        }
    }

    fclose(in);
    fclose(out);
    return 0;
}


int has_ext(const char* s, const char* ext) {
    size_t n = strlen(s), m = strlen(ext);
    return n >= m && strcasecmp(s + n - m, ext) == 0;
}

int is_image(const char* s) {
    return has_ext(s, ".png") || has_ext(s, ".jpg") || has_ext(s, ".jpeg")
        || has_ext(s, ".gif") || has_ext(s, ".webp") || has_ext(s, ".svg");
}

char* find_file(const char* dir, const char* name) {
    DIR *d = opendir(dir);
    if (!d) return NULL;

    struct dirent *e;
    char *found = NULL;
    while (!found && (e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.') continue;

        char *p;
        asprintf(&p, "%s/%s", dir, e->d_name);
        struct stat st;
        if (stat(p, &st) == -1) { free(p); continue; }

        if (S_ISDIR(st.st_mode)) {
            found = find_file(p, name);
            free(p);
        } else if (strcasecmp(e->d_name, name) == 0) {
            found = p;
        } else {
            free(p);
        }
    }
    closedir(d);
    return found;
}

char* resolve_note(const char* name) {
    struct stat st;
    char *p;

    if (stat(name, &st) == 0 && S_ISREG(st.st_mode)) return strdup(name);
    if (!has_ext(name, ".md")) {
        asprintf(&p, "%s.md", name);
        if (stat(p, &st) == 0 && S_ISREG(st.st_mode)) return p;
        free(p);
    }

    const char *base = strrchr(name, '/');
    base = base ? base + 1 : name;
    char *want;
    if (has_ext(base, ".md")) want = strdup(base);
    else asprintf(&want, "%s.md", base);

    p = find_file(".", want);
    free(want);
    return p;
}


typedef struct {
    char* content;
    char* assets;
} working_dir;

void working_dir_init(working_dir* w) {
    w->content = "";
    w->assets = "";
}


int list_contains(char *const *list, const char *x)
{
    for (size_t i = 0; list && list[i]; i++) {
        if (strcasecmp(list[i], x) == 0)
            return 1;
    }
    return 0;
}

Node* scan_dir(const char *path, Node* n, char *old_path, bool only_md, char** omit) {
    DIR *d = opendir(path);
    if (!d) return n;
    
    Node* current = n;
    struct dirent *entry;
    while ((entry = readdir(d)) != NULL) {
        // Skip . and ..
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;

        char fullpath[1024];
        snprintf(fullpath, sizeof(fullpath), "%s/%s", path, entry->d_name);

        struct stat st;
        if (stat(fullpath, &st) == -1) continue;

        if (S_ISDIR(st.st_mode)) {
            // It's a directory, recurse
            if (list_contains(omit, entry->d_name)) continue;
            char* p;
            asprintf(&p, "%s/%s", old_path, entry->d_name);
            current = scan_dir(fullpath, current, p, only_md, omit);
            free(p);
        } else {
            // Check for .md files
            if (only_md) {
                size_t len = strlen(entry->d_name);
                if (!((len > 4 && (strcmp(entry->d_name + len - 3, ".md")
                    && strcmp(entry->d_name + len - 4, ".png") \
                    && strcmp(entry->d_name + len - 4, ".jpg") \
                    && strcmp(entry->d_name + len - 4, ".gif"))) \
                    && (len > 5 && (strcmp(entry->d_name + len - 4, ".jpeg")\
                    && strcmp(entry->d_name + len - 4, ".webp"))))
                    == 0) continue;
                // skip non-md and non-image files
            }
            Node *f = malloc(sizeof(Node));  
            f->path = strdup(fullpath);
            f->deep_path = strdup(old_path);
            f->name = strdup(entry->d_name);
            f->next = current;
            current = f;
        }
    }
    closedir(d);
    return current;
}



void cp_folder (char* t, char* assets, bool with_tmp) {
    // Walk t directory //

    Node *start = malloc(sizeof(Node));
    start->path = NULL;
    start->next = NULL;
    char *omit[] = { ".git", "build", "node_modules", "dist", NULL };
    Node *chain = scan_dir(t, start, "", false, omit);

    struct stat st = {0}; // This gets freed at the end as well right?
    while (chain->next) {
        char* x;
        if (strcmp(chain->name, "template.html") || with_tmp) {
            if (strcmp(chain->deep_path, "")){
                asprintf(&x, "%s%s", assets, chain->deep_path);
                if (stat(chain->deep_path, &st) == -1) mkdir(x, 0700);
            }
            asprintf(&x, "%s%s/%s", assets, chain->deep_path, chain->name);
            

            cp(chain->path, x);
        }
        Node *h = chain;
        chain = chain->next;
        free(h);
    }
}


