#include <math.h>
#include "contracts.h"
#include <stdlib.h>
#include <stdint.h>

float sin_integral(float a, float b, float e) {
    if (!isfinite(a) || !isfinite(b) || !isfinite(e)) {
        return NAN;
    }

    if (e <= 0 || a > b) {
        return NAN;
    }

    double result = 0.0;
    double x = a;

    while (x < b) {
        double width = e;

        if (x + width > b) {
            width = b - x;
        }

        double next = x + width;

        if (next <= x) {
            return NAN;
        }

        result += (sin(x) + sin(next)) / 2.0 * width;
        x = next;
    }

    return (float)result;
}

int prime_count(int a, int b) {
    if (a < 1 || b < a) {
        return -1;
    }

    if ((uintmax_t)b >= SIZE_MAX) {
        return -1;
    }

    size_t size = (size_t)b + 1;

    unsigned char *composite = (unsigned char *)calloc(size, sizeof(unsigned char));

    if (composite == NULL) {
        return -1;
    }

    composite[0] = 1;
    composite[1] = 1;

    for (size_t i = 2; i <= (size_t)b / i; i++) {
        if (composite[i] == 0) {
            for (size_t j = i * i; j < size; j += i) {
                composite[j] = 1;

                if (i >= size - j) {
                    break;
                }
            }
        }
    }

    int count = 0;

    for (size_t i = (size_t)a; i < size; i++) {
        if (composite[i] == 0) {
            count++;
        }
    }

    free(composite);

    return count;
}