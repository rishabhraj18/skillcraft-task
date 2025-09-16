#include <stdio.h>
#include <string.h>

#define MAXLEN 1000

void remove_newline(char *s) {
    size_t len = strlen(s);
    if (len > 0 && s[len-1] == '\n') s[len-1] = '\0';
}

void caesar_shift(const char *input, char *output, int shift) {
    for (size_t i = 0; input[i] != '\0'; ++i) {
        char c = input[i];
        if (c >= 'A' && c <= 'Z') {
            output[i] = (char) ( ( (c - 'A') + shift ) % 26 + 'A' );
        } else if (c >= 'a' && c <= 'z') {
            output[i] = (char) ( ( (c - 'a') + shift ) % 26 + 'a' );
        } else {
        
            output[i] = c;
        }
    }
    output[strlen(input)] = '\0';
}

int main() {
    char message[MAXLEN];
    char encrypted[MAXLEN];
    char decrypted[MAXLEN];
    int shift;

    printf("Enter message: ");
    if (!fgets(message, sizeof(message), stdin)) return 1;
    remove_newline(message);

    printf("Enter shift value (integer, can be negative or >26): ");
    if (scanf("%d", &shift) != 1) return 1;

    shift = shift % 26;
    if (shift < 0) shift += 26;

    caesar_shift(message, encrypted, shift);

    caesar_shift(encrypted, decrypted, (26 - shift) % 26);

    printf("\nOriginal : %s\n", message);
    printf("Encrypted: %s\n", encrypted);
    printf("Decrypted: %s\n", decrypted);

    return 0;
}
