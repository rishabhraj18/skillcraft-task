#include <stdio.h>
#include <string.h>
#include <ctype.h>

int checkPasswordStrength(char password[]) {
    int length = strlen(password);
    int hasUpper = 0, hasLower = 0, hasDigit = 0, hasSpecial = 0;
    for (int i = 0; i < length; i++) {
        if (isupper(password[i])) hasUpper = 1;
        else if (islower(password[i])) hasLower = 1;
        else if (isdigit(password[i])) hasDigit = 1;
        else hasSpecial = 1;
    }
    int score = 0;
    if (length >= 8) score++;
    if (hasUpper) score++;
    if (hasLower) score++;
    if (hasDigit) score++;
    if (hasSpecial) score++;
    return score;
}

int main() {
    char password[100];
    printf("Enter your password: ");
    scanf("%s", password);
    int strength = checkPasswordStrength(password);
    if (strength <= 2)
        printf("Weak Password\n");
    else if (strength == 3 || strength == 4)
        printf("Medium Password\n");
    else
        printf("Strong Password\n");
    return 0;
}