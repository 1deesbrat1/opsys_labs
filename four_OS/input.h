#ifndef INPUT_H
#define INPUT_H

#include <stddef.h>

typedef enum {
    STATUS_OK,
    STATUS_INVALID_ARGUMENT,
    STATUS_INPUT_ERROR,
    STATUS_TOO_LONG,
    STATUS_EOF,
    STATUS_LIBRARY_ERROR
} Status;

typedef struct {
    int type;
    float integral_a;
    float integral_b;
    float integral_e;
    int prime_a;
    int prime_b;
} Command;

Status read_line(char *buffer, size_t size);
Status parse_command(const char *line, Command *command);

#endif