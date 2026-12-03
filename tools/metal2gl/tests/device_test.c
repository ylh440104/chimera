#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef int (*probe_fn)(const unsigned char *, size_t, char **);
typedef int (*tr_fn)(const unsigned char *, size_t, const char *, const char *, char **, char **);
typedef void (*free_fn)(char *);

int main(int argc, char **argv) {
    if (argc < 3) {
        printf("usage: %s lib.so file.metallib [entry]\n", argv[0]);
        return 2;
    }
    FILE *f = fopen(argv[2], "rb");
    if (!f) {
        printf("open failed: %s\n", argv[2]);
        return 2;
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *buf = malloc((size_t)n);
    if (fread(buf, 1, (size_t)n, f) != (size_t)n) {
        printf("read failed\n");
        return 2;
    }
    fclose(f);

    void *h = dlopen(argv[1], RTLD_NOW);
    if (!h) {
        printf("dlopen failed: %s\n", dlerror());
        return 1;
    }
    probe_fn probe = (probe_fn)dlsym(h, "m2g_probe");
    tr_fn tr = (tr_fn)dlsym(h, "m2g_translate");
    free_fn rel = (free_fn)dlsym(h, "m2g_free");
    if (!probe || !tr || !rel) {
        printf("missing symbols\n");
        return 1;
    }
    char *summary = NULL;
    int rc = probe(buf, (size_t)n, &summary);
    printf("probe rc=%d\n%s\n", rc, summary ? summary : "(null)");
    if (summary) rel(summary);

    const char *entry = argc > 3 ? argv[3] : NULL;
    char *glsl = NULL;
    char *err = NULL;
    rc = tr(buf, (size_t)n, entry, NULL, &glsl, &err);
    printf("translate rc=%d err=%s\n", rc, err ? err : "(none)");
    if (glsl) {
        printf("--- glsl %zu bytes\n%s\n", strlen(glsl), glsl);
        rel(glsl);
    }
    if (err) rel(err);
    return rc;
}