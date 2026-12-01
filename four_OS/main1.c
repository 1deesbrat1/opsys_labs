#include <stdio.h>
#include <math.h>
#include "contracts.h"
#include "input.h"

int main(void) {
    char buffer[256];
    Command command;
    Status status;

    printf("Library 1 is active\n");
    printf("1 a b e - calculate integral\n");
    printf("2 a b - count prime numbers\n");
    printf("Ctrl+D - exit\n");

    while (1) {
        status = read_line(buffer, sizeof(buffer));

        if (status == STATUS_EOF) {
            break;
        }

        if (ferror(stdin)) {
            fprintf(stderr, "Input stream error\n");
            return 1;
        }

        if (status == STATUS_TOO_LONG) {
            printf("Error: command is too long\n");
            continue;
        }

        if (status != STATUS_OK) {
            printf("Error: invalid input\n");
            continue;
        }

        status = parse_command(buffer, &command);

        if (status != STATUS_OK) {
            printf("Error: invalid command\n");
            continue;
        }

        if (command.type == 1) {
            float result = sin_integral(
                command.integral_a,
                command.integral_b,
                command.integral_e
            );

            if (isnan(result)) {
                printf("Error: integral calculation failed\n");
            } else {
                printf("Integral: %f\n", result);
            }
        } else if (command.type == 2) {
            int result = prime_count(
                command.prime_a,
                command.prime_b
            );

            if (result < 0) {
                printf("Error: prime count failed\n");
            } else {
                printf("Prime count: %d\n", result);
            }
        } else if (command.type == 0) {
            printf("Error: library switching is unavailable\n");
        }
    }

    return 0;
}