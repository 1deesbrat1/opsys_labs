#define _POSIX_C_SOURCE 200809L

#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <semaphore.h>
#include <errno.h>
#include <limits.h>
#include <stddef.h>
#include <signal.h>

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

int make_name(char *buffer, size_t capacity, const char *prefix, unsigned long number) {
    size_t position = 0;

    while (prefix[position] != '\0') {
        if (position + 1 >= capacity) {
            return -1;
        }
        buffer[position] = prefix[position];
        position++;
    }

    char reversed[sizeof(unsigned long) * CHAR_BIT];
    size_t count = 0;

    do {
        reversed[count] = (char)('0' + number % 10);
        count++;
        number /= 10;
    } while (number > 0);

    while (count > 0) {
        if (position + 1 >= capacity) {
            return -1;
        }
        buffer[position] = reversed[--count];
        position++;
    }

    buffer[position] = '\0';
    return 0;
}

int read_filename(char *filename, size_t capacity) {
    size_t length = 0;
    int too_long = 0;

    while (1) {
        char symbol;
        ssize_t result = read(STDIN_FILENO, &symbol, 1);

        if (result < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }

        if (result == 0 || symbol == '\n') {
            break;
        }

        if (length + 1 < capacity) {
            filename[length] = symbol;
            length++;
        } else {
            too_long = 1;
        }
    }

    if (too_long || length == 0) {
        return -1;
    }

    filename[length] = '\0';
    return 0;
}

int main(void) {
    char filename[256];
    char shm_name[64];
    char sem_empty_name[64];
    char sem_full_name[64];

    const char filename_prompt[] = "Enter output filename: ";

    if (write_all(STDOUT_FILENO, filename_prompt, sizeof(filename_prompt) - 1) == -1) {
        return 1;
    }

    if (read_filename(filename, sizeof(filename)) == -1) {
        write_all(STDERR_FILENO, "Filename error\n", sizeof("Filename error\n") - 1);
        return 1;
    }

    unsigned long pid_number = (unsigned long)getpid();

    if (make_name(shm_name, sizeof(shm_name), "/oslab_shm_", pid_number) == -1
        || make_name(sem_empty_name, sizeof(sem_empty_name), "/oslab_empty_", pid_number) == -1
        || make_name(sem_full_name, sizeof(sem_full_name), "/oslab_full_", pid_number) == -1) {

        write_all(STDERR_FILENO, "Name creation error\n", sizeof("Name creation error\n") - 1);
        return 1;
    }

    int shm_fd = shm_open(shm_name, O_CREAT | O_EXCL | O_RDWR, 0600);

    if (shm_fd == -1) {
        write_all(STDERR_FILENO, "shm_open error\n", sizeof("shm_open error\n") - 1);
        return 1;
    }

    if (ftruncate(shm_fd, (off_t)sizeof(struct SharedData)) == -1) {
        write_all(STDERR_FILENO, "ftruncate error\n", sizeof("ftruncate error\n") - 1);
        close(shm_fd);
        shm_unlink(shm_name);
        return 1;
    }

    struct SharedData *shared_data = mmap(
        NULL,
        sizeof(struct SharedData),
        PROT_READ | PROT_WRITE,
        MAP_SHARED,
        shm_fd,
        0
    );

    if (shared_data == MAP_FAILED) {
        write_all(STDERR_FILENO, "mmap error\n", sizeof("mmap error\n") - 1);
        close(shm_fd);
        shm_unlink(shm_name);
        return 1;
    }

    shared_data->bytes = 0;
    shared_data->finished = 0;
    shared_data->input_error = 0;

    sem_t *sem_empty = sem_open(sem_empty_name, O_CREAT | O_EXCL, 0600, 1);

    if (sem_empty == SEM_FAILED) {
        write_all(STDERR_FILENO, "sem_empty error\n", sizeof("sem_empty error\n") - 1);
        munmap(shared_data, sizeof(struct SharedData));
        close(shm_fd);
        shm_unlink(shm_name);
        return 1;
    }

    sem_t *sem_full = sem_open(sem_full_name, O_CREAT | O_EXCL, 0600, 0);

    if (sem_full == SEM_FAILED) {
        write_all(STDERR_FILENO, "sem_full error\n", sizeof("sem_full error\n") - 1);
        sem_close(sem_empty);
        sem_unlink(sem_empty_name);
        munmap(shared_data, sizeof(struct SharedData));
        close(shm_fd);
        shm_unlink(shm_name);
        return 1;
    }

    pid_t pid = fork();

    if (pid == -1) {
        write_all(STDERR_FILENO, "fork error\n", sizeof("fork error\n") - 1);
        sem_close(sem_empty);
        sem_close(sem_full);
        sem_unlink(sem_empty_name);
        sem_unlink(sem_full_name);
        munmap(shared_data, sizeof(struct SharedData));
        close(shm_fd);
        shm_unlink(shm_name);
        return 1;
    }

    if (pid == 0) {
        if (sem_close(sem_empty) == -1
            || sem_close(sem_full) == -1
            || munmap(shared_data, sizeof(struct SharedData)) == -1
            || close(shm_fd) == -1) {
            _exit(126);
        }

        char *child_argv[] = {
            "./child",
            filename,
            shm_name,
            sem_empty_name,
            sem_full_name,
            NULL
        };

        char *child_envp[] = {NULL};

        execve("./child", child_argv, child_envp);

        write_all(STDERR_FILENO, "execve error\n", sizeof("execve error\n") - 1);
        _exit(127);
    }

    const char input_prompt[] = "Enter numbers (Ctrl+D to finish):\n";

    int transfer_error = 0;
    int terminate_child = 0;

    if (write_all(STDOUT_FILENO, input_prompt, sizeof(input_prompt) - 1) == -1) {
        transfer_error = 1;
        terminate_child = 1;
    }

    while (!terminate_child) {
        if (sem_wait_retry(sem_empty) == -1) { 
            write_all(STDERR_FILENO, "sem_wait empty error\n", sizeof("sem_wait empty error\n") - 1);
            transfer_error = 1;
            terminate_child = 1;
            break;
        }

        ssize_t bytes;

        do {
            bytes = read(STDIN_FILENO, shared_data->buffer, SHM_BUFFER_SIZE);
        } while (bytes == -1 && errno == EINTR);

        if (bytes < 0) {
            shared_data->bytes = 0;
            shared_data->finished = 1;
            shared_data->input_error = 1;

            if (sem_post(sem_full) == -1) {
                terminate_child = 1;
            }

            transfer_error = 1;
            break;
        }

        shared_data->bytes = (size_t)bytes;
        shared_data->finished = (bytes == 0);
        shared_data->input_error = 0;

        if (sem_post(sem_full) == -1) {
            write_all(STDERR_FILENO, "sem_post full error\n", sizeof("sem_post full error\n") - 1);
            terminate_child = 1;
            transfer_error = 1;
            break;
        }

        if (bytes == 0) {
            break;
        }
    }

    if (terminate_child) {
        kill(pid, SIGTERM);
    }

    int status;
    pid_t result;

    do {
        result = waitpid(pid, &status, 0);
    } while (result == -1 && errno == EINTR);

    int exit_code = transfer_error;

    if (result == -1) {
        write_all(STDERR_FILENO, "waitpid error\n", sizeof("waitpid error\n") - 1);
        exit_code = 1;
    } else if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        write_all(STDERR_FILENO, "Child finished with error\n", sizeof("Child finished with error\n") - 1);
        exit_code = 1;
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

    if (shm_unlink(shm_name) == -1) {
        write_all(STDERR_FILENO, "shm_unlink error\n", sizeof("shm_unlink error\n") - 1);
        exit_code = 1;
    }

    if (sem_unlink(sem_empty_name) == -1) {
        write_all(STDERR_FILENO, "sem_unlink empty error\n", sizeof("sem_unlink empty error\n") - 1);
        exit_code = 1;
    }

    if (sem_unlink(sem_full_name) == -1) {
        write_all(STDERR_FILENO, "sem_unlink full error\n", sizeof("sem_unlink full error\n") - 1);
        exit_code = 1;
    }

    return exit_code;
}
