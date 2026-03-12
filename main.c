/***

Goal here:
- Parse YAML metadata for variables
- parse text for:
     * use of variables as {{variable}}
        + replace with: variable value
        + Low priority!!
     * obsidian ![[embeds]]
        + replace with: already parsed file
        + Low priority!!
     * obsidian [[links]]
        + replace with: 
            [[Note Name]]   →   [Note Name](Note%20Name.html)
        + regex necessary

***/


/* This is most probably fixed, but not fully backtested yet: */
/*** WARNING:
 MEMORY LEAKAGE
 If markdown file ends with a link and too few newlines (<6?), garbage gets read. bug to be fixed!!!
 ***/


#include <libgen.h>
#include <stdbool.h>
#include <stdio.h>

#include "tools.c"



void put_in(char* a, char** p, FILE* o) {
    *(*p) = '\0';
    fwrite(a,1,*p-a,o);
    memset(a, 0, LINE_BUF);
    *p = a;
}

Type add_inline(Stack *inside, char** bufpointer, Type expected, char* descriptor) {
    Type t = peek(inside);
    if (t == expected) { // if inside already
            *bufpointer += sprintf(*bufpointer, "</%s>", descriptor);
            return pop(inside);
    } else {
        *bufpointer += sprintf(*bufpointer, "<%s>", descriptor);
        return push(inside, expected);
    }
}


int preprocess(const char *inname, FILE* out) {
    FILE *in = fopen(inname, "r");
    if (!in) {
        perror("File open failed");
        exit(1);
    }
    

    Stack insideof;
    stack_init(&insideof);
    int current = peek(&insideof);


    char buffer[LINE_BUF], line[LINE_BUF];
    char *bufptr = buffer;
    
    Link l;
    link_init(&l);
    size_t bytes_read; // To check when the file is over
    while ((bytes_read = fread(line, 1, sizeof(line)-1, in)) > 0) {
        line[bytes_read] = '\0';
        for (int i = 0; i < strlen(line)-1; i++) {

            if (bufptr-buffer > LINE_BUF - 4) {
                // REMOVE? Never called in this version
                printf("buffer almost full\n");
                put_in(buffer, &bufptr, out);
            }
            
            if (line[i]=='\\') { // escape next character
                *bufptr++ = line[++i];
                continue;
            }
            switch (current) { // (!(current == BLOCK_CODE || current == BLOCK_MATH || current == BLOCK_YAML 
                               // || current == INLINE_LINK_NAME || current=INLINE_LINK_LINK || current == INLINE_TAG)) {
                               // look for links/tags/...
                case EMPTY:
                    switch (line[i]) {
                        case '[':
                            *bufptr++ = '[';
                            put_in(buffer, &bufptr, out); // empty buffer first
                            if (line[++i] != '[') {
                                *(l.link + l.namesize++) = line[i];
                            }
                            current = push(&insideof, INLINE_LINK_LINK);
                            break;
                        case '!': // Not done yet
                            if (line[i+1] == '[' && line[i+2] == '[') {
                                // embed
                            } else {
                                *bufptr++ = '!';
                            }
                            break;
                        case '#':
                            if (line[++i] == ' ' || line [i] == '#') {
                                *bufptr++ = '#';                               
                                *bufptr++ = line[i];
                            } else {
                                put_in(buffer, &bufptr, out); // empty buffer first
                                current = add_inline(&insideof, &bufptr, INLINE_TAG, "div class=tag");
                                *bufptr++ = line[i];
                            }
                            break;

                        // case '\'':
                        //     *bufptr++ = '\'';
                        //     if (line[++i] == '\'' && line[i+1] == '\'') {
                        //         current == 


                            // ''' for code, $ or $$ for math, --- for YAML, #for tag

                        default:
                            *bufptr++ = line[i];
                            break;
                    }
                    break;
               

                case INLINE_LINK_LINK:
                    switch (line[i]) {
                        case '|':
                            pop(&insideof);
                            current = push(&insideof, INLINE_LINK_NAME);
                            *(l.link + l.namesize) = '\0';
                            break;
                        case ']':
                            *(l.link + l.namesize) = '\0';
                            if (line[i+1] == ']') {
                                bufptr += snprintf(buffer, LINE_BUF, "%s](%s)", l.link, l.link);
                                i++;
                            } else { // Link not obsidian-style
                                bufptr += snprintf(buffer, LINE_BUF, "%s]", l.link);
                            }
                            l.namesize = 0;
                            current = pop(&insideof);
                            break;
                        default:
                            *(l.link + l.namesize++) = line[i];
                            break;
                    }
                    break;
                
                
                case INLINE_LINK_NAME:
                    if (line[i] == ']' && line[i+1]==']') {
                        *(l.name + l.linksize) = '\0';
                        bufptr += snprintf(buffer, LINE_BUF-strlen(buffer), "%s](%s)", l.name, l.link);
                        i++;
                        l.namesize = 0;
                        l.linksize = 0;
                        current = pop(&insideof);
                    } else {
                        *(l.name + l.linksize++) = line[i];
                    }
                    break;

                case INLINE_TAG:
                    if (line[i] == ' ' || line[i] == '\n') {
                        *(l.name + l.namesize) = '\0';
                        bufptr += snprintf(bufptr, LINE_BUF-(bufptr-buffer), "%s", l.name); // Append instead
                        l.namesize = 0;
                        current = add_inline(&insideof, &bufptr, INLINE_TAG, "div class=tag");
                        *bufptr++ = ' ';
                    } else { 
                        *(l.name + l.namesize++) = line[i];
                    }
                    break;
            }
        }
    }

    put_in(buffer, &bufptr, out);

    fclose(in);
    return 0;
}



int convert_file(char* filename, char* contentdir, char* exe_dir, char* template) {
    char* pandoc;
    size_t len = strlen(filename);
    char *fname = strdup(filename);
    fname[len-3] = '\0';

    // Which flags? I forgot
    asprintf(&pandoc, "pandoc -f markdown -t html -M title=\"%s\" \
            --template=\"%s/template.html\" \
            --css=\"../assets%s/template.css\" \
            --variable=title="" \
            --lua-filter=%s/meta-if-not-yaml.lua \
            --lua-filter=%s/sectionize.lua \
            -o %s/%s.html -s ", 
            fname+2, template, strrchr(template, '/'), exe_dir, exe_dir, contentdir, fname+2);
    FILE *p = popen(pandoc, "w");
    free(fname); free(pandoc);

    if (preprocess(filename,p)){
        return 1;
    }
   
    pclose(p);
    return 0;
}

char** pass_template_list(working_dir* d, char* std_template) {
    char** omit = malloc(sizeof *omit);
    omit[0] = NULL;
    struct stat st = {0};
    
    char *fileloc = concat(d->assets, strrchr(std_template, '/'));
    if (stat(fileloc, &st) == -1) mkdir(fileloc, 0700);
    cp_folder(std_template, fileloc, false);
    free(fileloc);
    list_add(&omit, std_template);


    if (stat("./.template_req.txt", &st) == -1) return omit;

    FILE *file = fopen("./.template_req.txt", "r");
    if (file == NULL) { // if it exists but cannot be opened
        perror("Error opening file");
        return omit;
    }

    char buffer[1024];
    
    while (fgets(buffer, sizeof(buffer), file) != NULL) {
        buffer[strcspn(buffer, "\n")] = 0;
        char *fileloc = concat(d->assets, strrchr(buffer, '/'));

        if (stat(fileloc, &st) == -1) mkdir(fileloc, 0700);

        cp_folder(buffer, fileloc, false);

        list_add(&omit, buffer);
    }
    fclose(file);
    return omit;
}


int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s dest_directory [template]\n", argv[0]);
        return 1;
    }

    // Make working directory //
    working_dir directory;
    working_dir_init(&directory);
    asprintf(&(directory.content), "%s/content", argv[1]);
    asprintf(&(directory.assets), "%s/assets", argv[1]);
    struct stat st = {0};

    if (stat(argv[1], &st) == -1) {
        mkdir(argv[1], 0700);
    }
    if (stat(directory.content, &st) == -1) {
        mkdir(directory.content, 0700);
    }
    if (stat(directory.assets, &st) == -1) {
        mkdir(directory.assets, 0700);
    }
    
    // Get path for filters and templates //
    char exe_path[PATH_MAX];
    realpath(argv[0], exe_path);
    char *exe_dir = dirname(exe_path); // installation directory
    
    char *t;
    if (argc > 2) { // Template provided
        if (*argv[2] == '/' || *argv[2] == '~') { 
            // use as absolute path
            asprintf(&t, "%s", argv[2]);
        } else {
            asprintf(&t, "%s/%s", exe_dir, argv[2]);
        }
    } else {
        asprintf(&t, "%s/%s", exe_dir, "template");
    }

    // Add necessary templates //
    char **t_list = pass_template_list(&directory, t);
    char **omit = malloc(sizeof *omit);
    omit[0] = NULL;
    const char *x[] = {
        ".git",
        "node_modules",
        "dist",
        argv[1], // location of output
        NULL
    };
        
    // t_list gets freed in there already (due to malloc)
    omit = concat_refs(t_list, x);

    // Walk dir and preprocess+pandoc //
    Node *start = malloc(sizeof(Node));
    start->path = NULL;
    start->next = NULL;
    Node *chain = scan_dir(".", start, "", true, omit);


    while (chain->next) {

        size_t len = strlen(chain->name);
        if ((len > 4 && (strcmp(chain->name + len - 3, ".md")))){
            // Non-Markdown files only get copied //
            cp(chain->path, concat(directory.content, concat("/", chain->name)));
        } else {
           convert_file(chain->path, directory.content, exe_dir, t);
        }
        Node *h = chain;
        chain = chain->next;
        free(h);
    }
    return 0;
}
