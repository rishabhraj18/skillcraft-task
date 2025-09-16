#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdint.h>

#define TOKEN_BUF 256

// Reads next token from file (ignores whitespace & comments)
int read_next_token(FILE *f, char *buf, size_t bufsz) {
    (void) bufsz;  // ignore unused parameter warning
    int c;
    
    while (1) {
        c = fgetc(f);
        if (c == EOF) return 0;
        if (isspace(c)) continue;
        if (c == '#') {
            while ((c = fgetc(f)) != EOF && c != '\n');
            continue;
        }
        break;
    }
    ungetc(c, f);
    if (fscanf(f, "%255s", buf) != 1) return 0;
    return 1;
}

// XORShift32 random generator (used for pixel permutation)
uint32_t xorshift32(uint32_t *state) {
    uint32_t x = *state;
    if (x == 0) x = 0xdeadbeef; 
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

// Generates random permutation of pixels
int *generate_permutation(size_t n, uint32_t seed) {
    size_t i;
    int *perm = malloc(sizeof(int) * n);
    if (!perm) return NULL;
    for (i = 0; i < n; ++i) perm[i] = (int)i;
    for (i = n - 1; i > 0; --i) {
        uint32_t r = xorshift32(&seed) % (uint32_t)(i + 1);
        int tmp = perm[i];
        perm[i] = perm[r];
        perm[r] = tmp;
    }
    return perm;
}

// Read PPM (P6) image
unsigned char *read_ppm(const char *filename, int *out_w, int *out_h, int *out_maxval) {
    FILE *f = fopen(filename, "rb");
    if (!f) { perror("fopen"); return NULL; }

    char magic[3] = {0};
    if (!fgets(magic, sizeof(magic), f)) { fclose(f); return NULL; }
    if (strcmp(magic, "P6") != 0 && strcmp(magic, "P6\n") != 0) {
        if (magic[0] != 'P' || magic[1] != '6') {
            fprintf(stderr, "Not a P6 PPM file\n");
            fclose(f);
            return NULL;
        }
    }

    char token[TOKEN_BUF];
    if (!read_next_token(f, token, sizeof(token))) { fclose(f); return NULL; }
    int width = atoi(token);

    if (!read_next_token(f, token, sizeof(token))) { fclose(f); return NULL; }
    int height = atoi(token);

    if (!read_next_token(f, token, sizeof(token))) { fclose(f); return NULL; }
    int maxval = atoi(token);
    if (maxval <= 0 || maxval > 255) {
        fprintf(stderr, "Unsupported maxval (must be 1..255)\n");
        fclose(f);
        return NULL;
    }

    int ch = fgetc(f);
    if (ch == EOF) { fclose(f); return NULL; }
    if (!isspace(ch)) ungetc(ch, f);

    size_t pixels = (size_t)width * (size_t)height;
    size_t datasz = pixels * 3;
    unsigned char *data = malloc(datasz);
    if (!data) { fclose(f); return NULL; }

    size_t got = fread(data, 1, datasz, f);
    if (got != datasz) {
        fprintf(stderr, "Unexpected EOF while reading image data (got %lu of %lu)\n",
                (unsigned long)got, (unsigned long)datasz);
        free(data);
        fclose(f);
        return NULL;
    }
    fclose(f);
    *out_w = width; *out_h = height; *out_maxval = maxval;
    return data;
}

// Write PPM image
int write_ppm(const char *filename, const unsigned char *data, int width, int height, int maxval) {
    FILE *f = fopen(filename, "wb");
    if (!f) { perror("fopen"); return 0; }
    fprintf(f, "P6\n%d %d\n%d\n", width, height, maxval);
    size_t pixels = (size_t)width * (size_t)height;
    size_t datasz = pixels * 3;
    if (fwrite(data, 1, datasz, f) != datasz) {
        perror("fwrite");
        fclose(f);
        return 0;
    }
    fclose(f);
    return 1;
}

// Apply XOR or ADD on each pixel channel
void apply_channel_op(unsigned char *data, size_t pixels, int key, int op_add, int decrypt) {
    for (size_t i = 0; i < pixels * 3; ++i) {
        if (op_add == 0) {
            data[i] = (unsigned char)(data[i] ^ (unsigned char)key);
        } else {
            if (decrypt) {
                data[i] = (unsigned char)((data[i] - (unsigned char)key) & 0xFF);
            } else {
                data[i] = (unsigned char)((data[i] + (unsigned char)key) & 0xFF);
            }
        }
    }
}

// Encrypt pixel order by permutation
unsigned char *apply_permutation_encrypt(const unsigned char *in, size_t pixels, const int *perm) {
    unsigned char *out = malloc(pixels * 3);
    if (!out) return NULL;
    for (size_t i = 0; i < pixels; ++i) {
        int src = perm[i];
        out[i*3 + 0] = in[src*3 + 0];
        out[i*3 + 1] = in[src*3 + 1];
        out[i*3 + 2] = in[src*3 + 2];
    }
    return out;
}

// Decrypt pixel order by inverse permutation
unsigned char *apply_permutation_decrypt(const unsigned char *in_enc, size_t pixels, const int *perm) {
    int *inv = malloc(sizeof(int) * pixels);
    if (!inv) return NULL;
    for (size_t i = 0; i < pixels; ++i) inv[i] = -1;
    for (size_t i = 0; i < pixels; ++i) {
        inv[ (size_t)perm[i] ] = (int)i;
    }
    unsigned char *out = malloc(pixels * 3);
    if (!out) { free(inv); return NULL; }
    for (size_t i = 0; i < pixels; ++i) {
        int src = inv[i];
        out[i*3 + 0] = in_enc[src*3 + 0];
        out[i*3 + 1] = in_enc[src*3 + 1];
        out[i*3 + 2] = in_enc[src*3 + 2];
    }
    free(inv);
    return out;
}

// Rotate color channels R->G->B
void rotate_channels(unsigned char *data, size_t pixels, int k, int decrypt) {
    if (k < 0) k = 0;
    k = k % 3;
    if (decrypt) {
        k = (3 - k) % 3;
    }
    if (k == 0) return;
    for (size_t i = 0; i < pixels; ++i) {
        unsigned char r = data[i*3 + 0];
        unsigned char g = data[i*3 + 1];
        unsigned char b = data[i*3 + 2];
        if (k == 1) { 
            data[i*3 + 0] = b;
            data[i*3 + 1] = r;
            data[i*3 + 2] = g;
        } else if (k == 2) { 
            data[i*3 + 0] = g;
            data[i*3 + 1] = b;
            data[i*3 + 2] = r;
        }
    }
}

// Main program
int main(void) {
    char inname[512], outname[512];
    printf("Enter input PPM (P6) filename: ");
    if (!fgets(inname, sizeof(inname), stdin)) return 1;
    inname[strcspn(inname, "\r\n")] = 0;
    printf("Enter output PPM filename: ");
    if (!fgets(outname, sizeof(outname), stdin)) return 1;
    outname[strcspn(outname, "\r\n")] = 0;

    int width, height, maxval;
    unsigned char *img = read_ppm(inname, &width, &height, &maxval);
    if (!img) { fprintf(stderr, "Failed to read input image.\n"); return 1; }

    size_t pixels = (size_t)width * (size_t)height;
    printf("Loaded image: %d x %d  (maxval=%d)\n", width, height, maxval);

    printf("Choose operation:\n");
    printf(" 1) XOR every channel with key (reversible by same key)\n");
    printf(" 2) ADD value to every channel (mod 256) (decrypt by subtracting)\n");
    printf(" 3) Pixel shuffle (permute pixels) using a seed (reversible with same seed)\n");
    printf(" 4) Rotate color channels (R,G,B) by k positions (reversible)\n");
    printf("Enter choice (1-4): ");
    int choice = 0;
    if (scanf("%d", &choice) != 1) { free(img); return 1; }
    getchar(); 

    printf("Encrypt or Decrypt? (E/D): ");
    char mode = 'E';
    if (!fgets(inname, sizeof(inname), stdin)) { free(img); return 1; }
    if (inname[0] != '\0') mode = (inname[0]=='d' || inname[0]=='D') ? 'D' : 'E';
    int decrypt = (mode == 'D');

    unsigned char *outbuf = NULL;

    if (choice == 1) {
        int key;
        printf("Enter key (0-255): ");
        if (scanf("%d", &key) != 1) { free(img); return 1; }
        key &= 0xFF;
        apply_channel_op(img, pixels, key, 0, 0);
        outbuf = img; img = NULL;
    } else if (choice == 2) {
        int key;
        printf("Enter value to ADD (0-255): ");
        if (scanf("%d", &key) != 1) { free(img); return 1; }
        key &= 0xFF;
        apply_channel_op(img, pixels, key, 1, decrypt);
        outbuf = img; img = NULL;
    } else if (choice == 3) {
        uint32_t seed;
        printf("Enter numeric seed (e.g., 12345): ");
        if (scanf("%u", &seed) != 1) { free(img); return 1; }
        int *perm = generate_permutation(pixels, seed);
        if (!perm) { fprintf(stderr, "Failed to allocate permutation\n"); free(img); return 1; }
        if (!decrypt) {
            outbuf = apply_permutation_encrypt(img, pixels, perm);
        } else {
            outbuf = apply_permutation_decrypt(img, pixels, perm);
        }
        free(perm);
        free(img); img = NULL;
    } else if (choice == 4) {
        int k;
        printf("Enter rotation k (1 or 2): ");
        if (scanf("%d", &k) != 1) { free(img); return 1; }
        rotate_channels(img, pixels, k, decrypt);
        outbuf = img; img = NULL;
    } else {
        fprintf(stderr, "Invalid choice\n");
        free(img);
        return 1;
    }

    if (!write_ppm(outname, outbuf, width, height, maxval)) {
        fprintf(stderr, "Failed to write output image\n");
        free(outbuf);
        return 1;
    }
    printf("Output written to %s\n", outname);
    free(outbuf);
    return 0;
}
