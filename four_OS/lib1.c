#include <math.h>
#include "contracts.h"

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

        result += sin(x) * width;
        x = next;
    }

    return (float)result;
}

static int is_prime(int n) {
    if (n < 2) {
        return 0;
    }

    for (int i = 2; i < n; i++) {
        if (n % i == 0) {
            return 0;
        }
    }

    return 1;
}

int prime_count(int a, int b) {
    if (a < 1 || b < a) {
        return -1;
    }

    int count = 0;
    int current = a;

    while (1) {
        if (is_prime(current)) {
            count++;
        }

        if (current == b) {
            break;
        }

        current++;
    }

    return count;
}