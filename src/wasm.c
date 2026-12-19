#include "compiler.h"
#include <stdio.h>
#include <string.h>

/* One UTF-8 line per instruction at most, including the terminating LF. */
static unsigned char data[MAX_CODE * 128];
static unsigned length;
static void collect(const char *line) {
    size_t n = strlen(line);
    memcpy(data + length, line, n);
    length += (unsigned)n;
    data[length++] = '\n';
}

static unsigned leb(unsigned char *out, unsigned n, int positive_signed) {
    unsigned i = 0;
    do {
        unsigned byte = n & 127;
        n >>= 7;
        int more = n || (positive_signed && (byte & 64));
        out[i++] = byte | (more ? 128 : 0);
        if (!more) return i;
    } while (1);
}

int emit_wasm(const char *path) {
    execute(0, collect);
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); return 1; }
    /* Two types, imported env.write(i32,i32), run(), memory and exports. */
    unsigned char header[] = {
        0,'a','s','m',1,0,0,0,
        1,9,2, 0x60,2,0x7f,0x7f,0, 0x60,0,0,
        2,13,1,3,'e','n','v',5,'w','r','i','t','e',0,0,
        3,2,1,1,
        5,3,1,0,(unsigned char)(1 + length / 65536),
        7,16,2,6,'m','e','m','o','r','y',2,0,3,'r','u','n',0,1
    };
    fwrite(header, 1, sizeof header, f);
    /* run calls write(0, length). */
    unsigned char num[5];
    unsigned n = leb(num, length, 1);
    unsigned char body[] = {10,9+n,1,7+n,0,0x41,0,0x41};
    fwrite(body, 1, sizeof body, f);
    fwrite(num, 1, n, f);
    unsigned char tail[] = {0x10,0,0x0b,11};
    fwrite(tail, 1, sizeof tail, f);
    n = leb(num, length, 0);
    unsigned char size[5];
    unsigned bytes = leb(size, 5+n+length, 0);
    fwrite(size, 1, bytes, f);
    unsigned char segment[] = {1,0,0x41,0,0x0b};
    fwrite(segment, 1, sizeof segment, f);
    fwrite(num, 1, n, f);
    fwrite(data, 1, length, f);
    int failed = ferror(f);
    if (fclose(f) || failed) { perror(path); return 1; }
    return 0;
}
