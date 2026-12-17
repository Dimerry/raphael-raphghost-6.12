#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

extern int LZ4_compress_default(const char *src, char *dst, int srcSize, int dstCapacity);
extern int LZ4_compressBound(int inputSize);

int main(int argc, char **argv) {
    if (argc != 3) { fprintf(stderr, "usage: %s in out\n", argv[0]); return 1; }
    FILE *fi = fopen(argv[1], "rb");
    if (!fi) { perror("in"); return 1; }
    fseek(fi, 0, SEEK_END); long n = ftell(fi); fseek(fi, 0, SEEK_SET);
    if (n <= 0 || n > 8*1024*1024) { fprintf(stderr, "bad input size %ld\n", n); return 1; }
    char *src = malloc(n);
    if (fread(src, 1, n, fi) != (size_t)n) { fprintf(stderr, "read fail\n"); return 1; }
    fclose(fi);
    int cap = LZ4_compressBound((int)n) + 64;
    char *dst = malloc(cap);
    if (!dst) { fprintf(stderr, "oom\n"); return 1; }
    int c = LZ4_compress_default(src, dst, (int)n, cap);
    if (c <= 0) { fprintf(stderr, "compress fail\n"); return 1; }
    FILE *fo = fopen(argv[2], "wb");
    if (!fo) { perror("out"); return 1; }
    uint32_t magic = 0x184C2102u;
    uint32_t sz = (uint32_t)c;
    fwrite(&magic, 4, 1, fo);
    fwrite(&sz, 4, 1, fo);
    fwrite(dst, 1, c, fo);
    fclose(fo);
    fprintf(stderr, "lz4legacy: %ld -> %d (total %d)\n", n, c, c + 8);
    return 0;
}
