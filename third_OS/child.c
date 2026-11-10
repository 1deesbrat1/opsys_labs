#define _POSIX_C_SOURCE 200809L

#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <semaphore.h>
#include <errno.h>
#include <limits.h>
#include <stddef.h>

#define SHM_BUFFER_SIZE 256

struct SharedData {
    char buffer[SHM_BUFFER_SIZE];
    size_t bytes;
    int finished;
    int input_error;
};

int write_all(int fd, const char *buffer, size_t size) {
    size_t written = 0;

    while (written < size) {
        ssize_t result = write(fd, buffer + written, size - written);

        if (result < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }

        if (result == 0) {
            return -1;
        }

        written += (size_t)result;
    }

    return 0;
}

int sem_wait_retry(sem_t *sem) {
    while (sem_wait(sem) == -1) {
        if (errno == EINTR) {
            continue;
        }
        return -1;
    }

    return 0;
}

int write_number(int fd, unsigned long long number) {
    char buffer[32];
    int index = 0;

    if (number == 0) {
        return write_all(fd, "0", 1);
    }

    while (number > 0) {
        buffer[index] = (char)('0' + number % 10);
        number /= 10;
        index++;
    }

    while (index > 0) {
        index--;
        if (write_all(fd, &buffer[index], 1) == -1) {
            return -1;
        }
    }

    return 0;
}

int write_float(int fd, float number) {
    double value = number;

    if (value < 0) {
        if (write_all(fd, "-", 1) == -1) {
            return -1;
        }
        value = -value;
    }

    value += 0.0000005;

    if (value >= (double)ULLONG_MAX) {
        return -1;
    }

    unsigned long long integer_part = (unsigned long long)value;

    if (write_number(fd, integer_part) == -1) {
        return -1;
    }

    if (write_all(fd, ".", 1) == -1) {
        return -1;
    }

    double fraction = value - (double)integer_part;

    for (int i = 0; i < 6; i++) {
        fraction *= 10.0;
        int digit = (int)fraction;

        if (digit > 9) {
            digit = 9;
        }

        char symbol = (char)('0' + digit);

        if (write_all(fd, &symbol, 1) == -1) {
            return -1;
        }

        fraction -= digit;
    }

    return 0;
}

struct ParserState {
    float current_number;
    float sum;
    float fraction_divisor;
    int sign;
    int sign_seen;
    int in_number;
    int after_dot;
    int line_has_number;
    int invalid_line;
};

void reset_number(struct ParserState *state) {
    state->current_number = 0.0f;
    state->fraction_divisor = 10.0f;
    state->sign = 1;
    state->sign_seen = 0;
    state->in_number = 0;
    state->after_dot = 0;
}

void reset_line(struct ParserState *state) {
    reset_number(state);
    state->sum = 0.0f;
    state->line_has_number = 0;
    state->invalid_line = 0;
}

void finish_number(struct ParserState *state) {
    if (state->in_number) {
        
        state->sum += state->current_number * state->sign;
        state->line_has_number = 1;
    }

    reset_number(state);
}

int write_line_result(struct ParserState *state, int file_fd) {
    int result = 0;

    if (state->invalid_line) {
        const char error_message[] = "Invalid input.\n";
        write_all(STDERR_FILENO, error_message, sizeof(error_message) - 1);

    } else if (state->line_has_number && file_fd >= 0) {
        if (write_float(file_fd, state->sum) == -1 || write_all(file_fd, "\n", 1) == -1) {
            result = -1;
        }
    }

    reset_line(state);
    return result;
}

int finish_input(struct ParserState *state, int file_fd) {
    if ((state->sign_seen || state->after_dot) && !state->in_number) {
        state->invalid_line = 1;
    }

    finish_number(state);
    return write_line_result(state, file_fd);
}

int process_symbol(struct ParserState *state, char symbol, int file_fd) {
    if (symbol == '-') {

        if (state->in_number || state->sign_seen || state->after_dot) {
            state->invalid_line = 1;

        } else {
            state->sign = -1;
            state->sign_seen = 1;

        }
    } else if (symbol == '.') {
        if (state->after_dot) {
            state->invalid_line = 1;

        } else {
            state->after_dot = 1;
        }
    } else if (symbol >= '0' && symbol <= '9') {
        int digit = symbol - '0';

        if (!state->after_dot) {

            state->current_number = state->current_number * 10.0f + digit;
        } else {

            state->current_number += digit / state->fraction_divisor;
            state->fraction_divisor *= 10.0f;
        }

        state->in_number = 1;
    } else if (symbol == ' ' || symbol == '\n') {

        if ((state->sign_seen || state->after_dot) && !state->in_number) {
            state->invalid_line = 1;
        }

        finish_number(state);

        if (symbol == '\n') {
            return write_line_result(state, file_fd);
        }
    } else {
        state->invalid_line = 1;
    }

    return 0;
}

int main(int argc, char *argv[]) {
    if (argc != 5) {
        write_all(STDERR_FILENO, "Invalid arguments\n", sizeof("Invalid arguments\n") - 1);
        return 1;
    }

    int shm_fd = shm_open(argv[2], O_RDONLY, 0);

    if (shm_fd == -1) {
        write_all(STDERR_FILENO, "shm_open error\n", sizeof("shm_open error\n") - 1);
        return 1;
    }

    struct stat info;

    if (fstat(shm_fd, &info) == -1) {
        write_all(STDERR_FILENO, "fstat error\n", sizeof("fstat error\n") - 1);
        close(shm_fd);
        return 1;
    }

    if (info.st_size < (off_t)sizeof(struct SharedData)) {
        write_all(STDERR_FILENO, "Shared memory size error\n", sizeof("Shared memory size error\n") - 1);
        close(shm_fd);
        return 1;
    }

    struct SharedData *shared_data = mmap(
        NULL,
        sizeof(struct SharedData),
        PROT_READ,
        MAP_SHARED,
        shm_fd,
        0
    );

    if (shared_data == MAP_FAILED) {
        write_all(STDERR_FILENO, "mmap error\n", sizeof("mmap error\n") - 1);
        close(shm_fd);
        return 1;
    }

    sem_t *sem_empty = sem_open(argv[3], 0);

    if (sem_empty == SEM_FAILED) {
        write_all(STDERR_FILENO, "sem_empty error\n", sizeof("sem_empty error\n") - 1);
        munmap(shared_data, sizeof(struct SharedData));
        close(shm_fd);
        return 1;
    }

    sem_t *sem_full = sem_open(argv[4], 0);

    if (sem_full == SEM_FAILED) {
        write_all(STDERR_FILENO, "sem_full error\n", sizeof("sem_full error\n") - 1);
        sem_close(sem_empty);
        munmap(shared_data, sizeof(struct SharedData));
        close(shm_fd);
        return 1;
    }

    int file_fd = open(argv[1], O_WRONLY | O_CREAT | O_TRUNC, 0644);
    int output_error = 0;

    if (file_fd == -1) {
        write_all(STDERR_FILENO, "Output file open error\n", sizeof("Output file open error\n") - 1);
        output_error = 1;
    }

    struct ParserState parser;
    reset_line(&parser);

    int exit_code = 0;

    while (1) {
        if (sem_wait_retry(sem_full) == -1) {
            write_all(STDERR_FILENO, "sem_wait full error\n", sizeof("sem_wait full error\n") - 1);
            exit_code = 1;
            break;
        }

        size_t bytes = shared_data->bytes;
        int finished = shared_data->finished;
        int input_error = shared_data->input_error;

        if (bytes > SHM_BUFFER_SIZE) {
            write_all(STDERR_FILENO, "Invalid buffer size\n", sizeof("Invalid buffer size\n") - 1);
            sem_post(sem_empty);
            exit_code = 1;
            break;
        }

        if (input_error) {
            write_all(STDERR_FILENO, "Parent input error\n", sizeof("Parent input error\n") - 1);
            sem_post(sem_empty);
            exit_code = 1;
            break;
        }

        for (size_t i = 0; i < bytes; i++) {
            char symbol = shared_data->buffer[i];

            if (process_symbol(&parser, symbol, file_fd) == -1) {
                write_all(STDERR_FILENO, "File write error\n", sizeof("File write error\n") - 1);
                output_error = 1;

                if (file_fd >= 0) {
                    close(file_fd);
                    file_fd = -1;
                }
            }
        }

        if (finished) {
            if (finish_input(&parser, file_fd) == -1) {
                write_all(STDERR_FILENO, "Final write error\n", sizeof("Final write error\n") - 1);
                output_error = 1;

                if (file_fd >= 0) {
                    close(file_fd);
                    file_fd = -1;
                }
            }
        }

        if (sem_post(sem_empty) == -1) {
            write_all(STDERR_FILENO, "sem_post empty error\n", sizeof("sem_post empty error\n") - 1);
            exit_code = 1;
            break;
        }

        if (finished) {
            break;
        }
    }

    if (output_error) {
        exit_code = 1;
    }

    if (file_fd >= 0) {
        if (close(file_fd) == -1) {
            write_all(STDERR_FILENO, "File close error\n", sizeof("File close error\n") - 1);
            exit_code = 1;
        }
    }

    if (munmap(shared_data, sizeof(struct SharedData)) == -1) {
        write_all(STDERR_FILENO, "munmap error\n", sizeof("munmap error\n") - 1);
        exit_code = 1;
    }

    if (close(shm_fd) == -1) {
        write_all(STDERR_FILENO, "close shm error\n", sizeof("close shm error\n") - 1);
        exit_code = 1;
    }

    if (sem_close(sem_empty) == -1) {
        write_all(STDERR_FILENO, "sem_close empty error\n", sizeof("sem_close empty error\n") - 1);
        exit_code = 1;
    }

    if (sem_close(sem_full) == -1) {
        write_all(STDERR_FILENO, "sem_close full error\n", sizeof("sem_close full error\n") - 1);
        exit_code = 1;
    }

    return exit_code;
}
