#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <limits.h>
#include <math.h>
#include "input.h"

Status read_line(char *buffer, size_t size) {
    if (buffer == NULL || size < 2) {
        return STATUS_INVALID_ARGUMENT;
    }

    size_t length = 0;
    int ch;
    int too_long = 0;
    int invalid = 0;

    while ((ch = getchar()) != EOF && ch != '\n') {
        if (ch == '\0') {
            invalid = 1;
        }

        if (length < size - 1) {
            buffer[length] = (char)ch;
            length++;
        } else {
            too_long = 1;
        }
    }

    buffer[length] = '\0';

    if (ferror(stdin)) {
        return STATUS_INPUT_ERROR;
    }

    if (too_long) {
        return STATUS_TOO_LONG;
    }

    if (invalid) {
        return STATUS_INPUT_ERROR;
    }

    if (ch == EOF && length == 0) {
        return STATUS_EOF;
    }

    return STATUS_OK;
}

static void skip_spaces(const char **str) {
    while (isspace((unsigned char)**str)) {
        (*str)++;
    }
}

static Status parse_int(const char **str, int *result) {
    if (str == NULL || *str == NULL || result == NULL) {
        return STATUS_INVALID_ARGUMENT;
    }

    skip_spaces(str);

    char *end;
    long long value = strtoll(*str, &end, 10);

    if (end == *str) {
        return STATUS_INPUT_ERROR;
    }

    if (value < INT_MIN || value > INT_MAX) {
        return STATUS_INPUT_ERROR;
    }

    if (*end != '\0' && !isspace((unsigned char)*end)) {
        return STATUS_INPUT_ERROR;
    }

    *result = (int)value;
    *str = end;

    return STATUS_OK;
}

static Status parse_float(const char **str, float *result) {
    if (str == NULL || *str == NULL || result == NULL) {
        return STATUS_INVALID_ARGUMENT;
    }

    skip_spaces(str);

    char *end;
    float value = strtof(*str, &end);

    if (end == *str) {
        return STATUS_INPUT_ERROR;
    }

    if (!isfinite(value)) {
        return STATUS_INPUT_ERROR;
    }

    if (*end != '\0' && !isspace((unsigned char)*end)) {
        return STATUS_INPUT_ERROR;
    }

    *result = value;
    *str = end;

    return STATUS_OK;
}

Status parse_command(const char *line, Command *command) {
    if (line == NULL || command == NULL) {
        return STATUS_INVALID_ARGUMENT;
    }

    Command temp = {0};
    const char *ptr = line;

    if (parse_int(&ptr, &temp.type) != STATUS_OK) {
        return STATUS_INPUT_ERROR;
    }

    if (temp.type == 1) {
        if (parse_float(&ptr, &temp.integral_a) != STATUS_OK ||
            parse_float(&ptr, &temp.integral_b) != STATUS_OK ||
            parse_float(&ptr, &temp.integral_e) != STATUS_OK) {
            return STATUS_INPUT_ERROR;
        }
    } else if (temp.type == 2) {
        if (parse_int(&ptr, &temp.prime_a) != STATUS_OK ||
            parse_int(&ptr, &temp.prime_b) != STATUS_OK) {
            return STATUS_INPUT_ERROR;
        }
    } else if (temp.type != 0) {
        return STATUS_INPUT_ERROR;
    }

    skip_spaces(&ptr);

    if (*ptr != '\0') {
        return STATUS_INPUT_ERROR;
    }

    *command = temp;

    return STATUS_OK;
}