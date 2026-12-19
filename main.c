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


#include <ctype.h>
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

void emit(char* a, char** p, FILE* o, const char* s) {
    while (*s) {
        if (*p - a >= LINE_BUF - 4) put_in(a, p, o);
        *(*p)++ = *s++;
    }
}

int url_safe(char c) {
    return isalnum((unsigned char)c) || strchr("-_.~/", c) != NULL;
}

/* [[Note Name#Some Heading]] -> Note%20Name.html#some-heading
   Wikilink targets are relative to the vault root, hrefs are relative to the
   page, so a page nested `up` directories deep needs that many ../ */
void emit_href(char* a, char** p, FILE* o, const char* link, int up) {
    char esc[8];
    if (strstr(link, "://")) { // external URL, leave it alone
        emit(a, p, o, link);
        return;
    }
    const char *frag = strchr(link, '#');
    size_t plen = frag ? (size_t)(frag - link) : strlen(link);

    char path[LINK_BUF];
    snprintf(path, sizeof path, "%.*s", (int)plen, link);

    if (!strchr(path, '/') && !is_image(path)) {
        // bare note name: find where it actually lives in the vault
        char *real = resolve_note(path);
        if (real) {
            char *rel = real + (strncmp(real, "./", 2) ? 0 : 2);
            snprintf(path, sizeof path, "%s", rel);
            free(real);
        }
    }
    // the source extension never survives into the href, whatever form the
    // target was written in
    if (has_ext(path, ".md")) path[strlen(path) - 3] = '\0';

    if (is_image(path)) { // images are copied into content/ flat
        const char *b = strrchr(path, '/');
        if (b) memmove(path, b + 1, strlen(b));
    }
    for (int d = 0; d < up; d++) emit(a, p, o, "../");

    for (const char *s = path; *s; s++) {
        if (url_safe(*s)) {
            snprintf(esc, sizeof esc, "%c", *s);
        } else {
            snprintf(esc, sizeof esc, "%%%02X", (unsigned char)*s);
        }
        emit(a, p, o, esc);
    }
    if (!has_ext(path, ".html") && !is_image(path))
        emit(a, p, o, ".html");

    if (frag) { // mimic pandoc's auto identifiers so the anchor resolves
        emit(a, p, o, "#");
        for (const char *s = frag + 1; *s; s++) {
            char c = (*s == ' ') ? '-' : (char)tolower((unsigned char)*s);
            if (!isalnum((unsigned char)c) && !strchr("-_.", c)) continue;
            snprintf(esc, sizeof esc, "%c", c);
            emit(a, p, o, esc);
        }
    }
}

Type add_inline(Stack *inside, char* a, char** bufpointer, FILE* o, Type expected, char* descriptor) {
    Type t = peek(inside);
    if (t == expected) { // if inside already
            emit(a, bufpointer, o, "</");
            emit(a, bufpointer, o, descriptor);
            emit(a, bufpointer, o, ">");
            return pop(inside);
    } else {
        emit(a, bufpointer, o, "<");
        emit(a, bufpointer, o, descriptor);
        emit(a, bufpointer, o, ">");
        return push(inside, expected);
    }
}


typedef struct Open { const char *path; struct Open *prev; } Open;

int is_open(Open *o, const char *path) {
    for (; o; o = o->prev) if (strcmp(o->path, path) == 0) return 1;
    return 0;
}

void skip_yaml(FILE* in) {
    char head[LINE_BUF];
    if (!fgets(head, sizeof head, in)) return;
    if (strncmp(head, "---", 3) || (head[3] && head[3] != '\n' && head[3] != '\r')) {
        rewind(in);
        return;
    }
    while (fgets(head, sizeof head, in))
        if (!strncmp(head, "---", 3) || !strncmp(head, "...", 3)) return;
}

int preprocess(const char *inname, FILE* out, Open *open, int depth, int up);

void embed_file(const char *name, FILE* out, Open *open, int depth, int up) {
    if (is_image(name)) {
        fprintf(out, "![](%s)", name);
        return;
    }
    if (depth >= MAX_EMBED_DEPTH) {
        fprintf(stderr, "flunky: embed depth limit (%d) reached at ![[%s]]\n", MAX_EMBED_DEPTH, name);
        return;
    }

    char *path = resolve_note(name);
    if (!path) {
        fprintf(stderr, "flunky: cannot resolve embed ![[%s]]\n", name);
        fprintf(out, "![[%s]]", name);
        return;
    }

    char real[PATH_MAX];
    if (!realpath(path, real)) snprintf(real, sizeof real, "%s", path);
    if (is_open(open, real)) {
        fprintf(stderr, "flunky: circular embed of %s\n", path);
        free(path);
        return;
    }

    Open me = { real, open };
    fputc('\n', out);
    preprocess(path, out, &me, depth + 1, up);
    fputc('\n', out);
    free(path);
}

int preprocess(const char *inname, FILE* out, Open *open, int depth, int up) {
    FILE *in = fopen(inname, "r");
    if (!in) {
        perror("File open failed");
        exit(1);
    }

    char self[PATH_MAX];
    if (!realpath(inname, self)) snprintf(self, sizeof self, "%s", inname);
    Open me = { self, open };

    if (depth > 0) skip_yaml(in);

    int embed = 0, warned = 0, fence = 0, prev = '\n';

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
        bool more = !feof(in);
        size_t limit = (more && bytes_read > 2) ? bytes_read - 2 : bytes_read;
        int i;
        for (i = 0; i < (int)limit; i++) {

            if (bufptr-buffer > LINE_BUF - 4) {
                put_in(buffer, &bufptr, out);
            }
            
            switch (current) { // (!(current == BLOCK_CODE || current == BLOCK_MATH || current == BLOCK_YAML 
                               // || current == INLINE_LINK_NAME || current=INLINE_LINK_LINK || current == INLINE_TAG)) {
                               // look for links/tags/...
                case EMPTY:
                    if (line[i] == '\\') { // escape next character, pandoc resolves it
                        *bufptr++ = '\\';
                        if (i + 1 < (int)bytes_read) *bufptr++ = line[++i];
                        break;
                    }
                    switch (line[i]) {
                        case '`':
                        case '~':
                            if (prev == '\n' && i + 2 < (int)bytes_read
                                && line[i+1] == line[i] && line[i+2] == line[i]) {
                                fence = line[i];
                                *bufptr++ = line[i];
                                *bufptr++ = line[i];
                                *bufptr++ = line[i];
                                i += 2;
                                current = push(&insideof, BLOCK_CODE);
                            } else if (line[i] == '`') {
                                *bufptr++ = '`';
                                current = push(&insideof, INLINE_CODE);
                            } else {
                                *bufptr++ = '~';
                            }
                            break;
                        case '[':
                            *bufptr++ = '[';
                            if (i + 1 < (int)bytes_read && line[i+1] == '[') {
                                i++;
                                put_in(buffer, &bufptr, out); // empty buffer first
                                current = push(&insideof, INLINE_LINK_LINK);
                            }
                            break;
                        case '!':
                            if (i + 2 < (int)bytes_read && line[i+1] == '[' && line[i+2] == '[') {
                                i += 2;
                                put_in(buffer, &bufptr, out); // empty buffer first
                                embed = 1;
                                current = push(&insideof, INLINE_LINK_LINK);
                            } else {
                                *bufptr++ = '!';
                            }
                            break;
                        case '#': { // a tag needs a word boundary before and a word character after
                            char nx = (i + 1 < (int)bytes_read) ? line[i+1] : '\0';
                            if ((prev == '\n' || prev == ' ' || prev == '\t')
                                && nx && nx != '#' && nx != ' ' && nx != '\t'
                                && nx != '\n' && nx != '\r') {
                                i++;
                                put_in(buffer, &bufptr, out); // empty buffer first
                                current = add_inline(&insideof, buffer, &bufptr, out, INLINE_TAG, "div class=tag");
                                *bufptr++ = line[i];
                            } else {
                                *bufptr++ = '#';
                            }
                            break;
                        }

                            // $ or $$ for math, --- for YAML

                        default:
                            *bufptr++ = line[i];
                            break;
                    }
                    break;


                case INLINE_CODE:
                    *bufptr++ = line[i];
                    if (line[i] == '`') current = pop(&insideof);
                    break;


                case BLOCK_CODE:
                    *bufptr++ = line[i];
                    if (prev == '\n' && line[i] == fence && i + 2 < (int)bytes_read
                        && line[i+1] == fence && line[i+2] == fence) {
                        *bufptr++ = fence;
                        *bufptr++ = fence;
                        i += 2;
                        fence = 0;
                        current = pop(&insideof);
                    }
                    break;
               

                case INLINE_LINK_LINK:
                    switch (line[i]) {
                        case '|':
                            pop(&insideof);
                            current = push(&insideof, INLINE_LINK_NAME);
                            *(l.link + l.linksize) = '\0';
                            break;
                        case ']':
                            *(l.link + l.linksize) = '\0';
                            if (line[i+1] == ']') {
                                if (embed) {
                                    embed_file(l.link, out, &me, depth, up);
                                } else {
                                    emit(buffer, &bufptr, out, l.link);
                                    emit(buffer, &bufptr, out, "](");
                                    emit_href(buffer, &bufptr, out, l.link, up);
                                    emit(buffer, &bufptr, out, ")");
                                }
                                i++;
                            } else { // malformed, pass through verbatim
                                emit(buffer, &bufptr, out, embed ? "![[" : "[");
                                emit(buffer, &bufptr, out, l.link);
                                emit(buffer, &bufptr, out, "]");
                            }
                            embed = 0;
                            l.namesize = 0;
                            l.linksize = 0;
                            current = pop(&insideof);
                            break;
                        default:
                            if (l.linksize < (int)sizeof(l.link) - 1)
                                *(l.link + l.linksize++) = line[i];
                            else if (!warned++)
                                fprintf(stderr, "flunky: %s: link target over %d chars, truncated\n", inname, (int)sizeof(l.link) - 1);
                            break;
                    }
                    break;
                
                
                case INLINE_LINK_NAME:
                    if (line[i] == ']' && line[i+1]==']') {
                        *(l.name + l.namesize) = '\0';
                        if (embed) {
                            embed_file(l.link, out, &me, depth, up);
                        } else {
                            emit(buffer, &bufptr, out, l.name);
                            emit(buffer, &bufptr, out, "](");
                            emit_href(buffer, &bufptr, out, l.link, up);
                            emit(buffer, &bufptr, out, ")");
                        }
                        i++;
                        embed = 0;
                        l.namesize = 0;
                        l.linksize = 0;
                        current = pop(&insideof);
                    } else {
                        if (l.namesize < (int)sizeof(l.name) - 1)
                            *(l.name + l.namesize++) = line[i];
                        else if (!warned++)
                            fprintf(stderr, "flunky: %s: link text over %d chars, truncated\n", inname, (int)sizeof(l.name) - 1);
                    }
                    break;

                case INLINE_TAG:
                    if (line[i] == ' ' || line[i] == '\n') {
                        *(l.name + l.namesize) = '\0';
                        emit(buffer, &bufptr, out, l.name);
                        l.namesize = 0;
                        current = add_inline(&insideof, buffer, &bufptr, out, INLINE_TAG, "div class=tag");
                        *bufptr++ = ' ';
                    } else { 
                        if (l.namesize < (int)sizeof(l.name) - 1)
                            *(l.name + l.namesize++) = line[i];
                        else if (!warned++)
                            fprintf(stderr, "flunky: %s: tag over %d chars, truncated\n", inname, (int)sizeof(l.name) - 1);
                    }
                    break;
            }
            prev = line[i];
        }
        if (more) fseek(in, (long)i - (long)bytes_read, SEEK_CUR);
    }

    put_in(buffer, &bufptr, out);

    fclose(in);
    return 0;
}



int path_depth(const char *rel) {
    int d = 0;
    for (const char *s = rel; *s; s++) if (*s == '/') d++;
    return d;
}

int convert_file(char* filename, char* contentdir, char* exe_dir, char* template) {
    char* pandoc;
    size_t len = strlen(filename);
    char *fname = strdup(filename);
    fname[len-3] = '\0';

    // links and assets have to climb out of however deep this page sits
    int depth = path_depth(fname+2);
    char up[PATH_MAX] = "", home[PATH_MAX] = "";
    for (int d = 0; d < depth; d++) strcat(home, "../");
    strcat(home, HOME_PAGE ".html");
    for (int d = 0; d <= depth; d++) strcat(up, "../"); // assets sit beside content/

    // only wire up the window script if this template ships one
    char *script, *scriptvar;
    struct stat sst;
    asprintf(&script, "%s/drag.js", template);
    if (stat(script, &sst) == 0)
        asprintf(&scriptvar, "-V script=\"%sassets%s/drag.js\"", up, strrchr(template, '/'));
    else
        scriptvar = strdup("");
    free(script);

    // project-wide defaults; a note's own front matter still wins over these
    char *metavar;
    if (stat(PROJECT_FILE, &sst) == 0)
        asprintf(&metavar, "--metadata-file=\"%s\"", PROJECT_FILE);
    else
        metavar = strdup("");

    // Which flags? I forgot
    asprintf(&pandoc, "pandoc -f markdown -t html -M fallbacktitle=\"%s\" \
            --template=\"%s/template.html\" \
            --css=\"%sassets%s/template.css\" \
            -V root=\"%s\" %s \
            -M homelink=\"%s\" -M homelabel=\"%s\" %s \
            --lua-filter=\"%s/meta-if-not-yaml.lua\" \
            --lua-filter=\"%s/pagelinks.lua\" \
            --toc --section-divs \
            -o \"%s/%s.html\" -s ", 
            fname+2, template, up, strrchr(template, '/'), up, metavar,
            home, HOME_PAGE, scriptvar,
            exe_dir, exe_dir, contentdir, fname+2);
    free(scriptvar); free(metavar);
    FILE *p = popen(pandoc, "w");
    free(fname); free(pandoc);

    if (preprocess(filename, p, NULL, 0, path_depth(filename + 2))){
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

        if (!has_ext(chain->name, ".md")) {
            // Non-Markdown files only get copied //
            char *dest;
            asprintf(&dest, "%s/%s", directory.content, chain->name);
            cp(chain->path, dest);
            free(dest);
        } else {
           convert_file(chain->path, directory.content, exe_dir, t);
        }
        Node *h = chain;
        chain = chain->next;
        free(h->path); free(h->name); free(h->deep_path);
        free(h);
    }
    return 0;
}
