/* patch_cli <shellui.elf> <layout.json> <out>: what the console does to the file, for the tests. GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include "../src/patch.h"
static char *rd(const char *p, size_t *n) { FILE *f = fopen(p, "rb"); if (!f) exit(2); fseek(f, 0, SEEK_END); *n = (size_t)ftell(f); rewind(f); char *b = malloc(*n + 1); if (fread(b, 1, *n, f) != *n) exit(2); b[*n] = 0; fclose(f); return b; }
int main(int c, char **v)
{
    size_t n, k; long room; char why[200] = ""; char *e = rd(v[1], &n), *j = rd(v[2], &k);
    if (!json_object_ok(j, k)) { puts("bad json"); return 3; }
    char *o = patch_make(e, n, j, &room, why, sizeof why);
    printf("%s: room %ld %s\n", v[2], room, why);
    if (!o) return 1;
    FILE *f = fopen(v[3], "wb"); fwrite(o, 1, n, f); fclose(f);
    printf("supported again: %d, present: %d\n", patch_supported(o, n, why, sizeof why), patch_present(o, n)); free(o); free(e); free(j); return 0;
}
