#include <stdio.h>
#include <math.h>
#include <dlfcn.h>
#include "input.h"

#ifdef __APPLE__
#define LIB1_PATH "./lib1.dylib"
#define LIB2_PATH "./lib2.dylib"
#else
#define LIB1_PATH "./lib1.so"
#define LIB2_PATH "./lib2.so"
#endif

typedef struct {
    void *handle;
    float (*integral)(float, float, float);
    int (*prime)(int, int);
    int number;
} Library;

static Status close_library(Library *library) {
    if (library == NULL || library->handle == NULL) {
        return STATUS_INVALID_ARGUMENT;
    }

    if (dlclose(library->handle) != 0) {
        fprintf(stderr, "%s\n", dlerror());
        return STATUS_LIBRARY_ERROR;
    }

    library->handle = NULL;
    library->integral = NULL;
    library->prime = NULL;
    library->number = 0;

    return STATUS_OK;
}

static Status load_library(int number, Library *library) {
    if (library == NULL || library->handle != NULL) {
        return STATUS_INVALID_ARGUMENT;
    }

    const char *path;

    if (number == 1) {
        path = LIB1_PATH;
    } else if (number == 2) {
        path = LIB2_PATH;
    } else {
        return STATUS_INVALID_ARGUMENT;
    }

    Library temp = {0};

    temp.handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);

    if (temp.handle == NULL) {
        fprintf(stderr, "%s\n", dlerror());
        return STATUS_LIBRARY_ERROR;
    }

    dlerror();

    temp.integral = (float (*)(float, float, float))dlsym(temp.handle, "sin_integral");

    const char *error = dlerror();

    if (error != NULL || temp.integral == NULL) {
        if (error != NULL) {
            fprintf(stderr, "%s\n", error);
        }

        close_library(&temp);
        return STATUS_LIBRARY_ERROR;
    }

    dlerror();

    temp.prime = (int (*)(int, int))dlsym(temp.handle, "prime_count");

    error = dlerror();

    if (error != NULL || temp.prime == NULL) {
        if (error != NULL) {
            fprintf(stderr, "%s\n", error);
        }

        close_library(&temp);
        return STATUS_LIBRARY_ERROR;
    }

    temp.number = number;

    *library = temp;

    return STATUS_OK;
}

static Status switch_library(Library *library) {
    if (library == NULL || library->handle == NULL) {
        return STATUS_INVALID_ARGUMENT;
    }

    int next_number;

    if (library->number == 1) {
        next_number = 2;
    } else {
        next_number = 1;
    }

    Library temp = {0};

    Status status = load_library(next_number, &temp);

    if (status != STATUS_OK) {
        return status;
    }

    status = close_library(library);

    if (status != STATUS_OK) {
        close_library(&temp);
        return status;
    }

    *library = temp;

    return STATUS_OK;
}

int main(void) {
    Library library = {0};

    Status status = load_library(1, &library);

    if (status != STATUS_OK) {
        fprintf(stderr, "Error: cannot load library\n");
        return 1;
    }

    char buffer[256];
    Command command;
    int result_code = 0;

    printf("Library %d is active\n", library.number);
    printf("0 - switch library\n");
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
            result_code = 1;
            break;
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

        if (command.type == 0) {
            status = switch_library(&library);

            if (status != STATUS_OK) {
                printf("Error: library switching failed\n");
            } else {
                printf("Library %d is active\n", library.number);
            }
        } else if (command.type == 1) {
            float result = library.integral(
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
            int result = library.prime(
                command.prime_a,
                command.prime_b
            );

            if (result < 0) {
                printf("Error: prime count failed\n");
            } else {
                printf("Prime count: %d\n", result);
            }
        }
    }

    if (close_library(&library) != STATUS_OK) {
        return 1;
    }

    return result_code;
}