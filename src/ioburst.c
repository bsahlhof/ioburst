/* SPDX-License-Identifier: Apache-2.0 */
/* SPDX-FileCopyrightText: 2026 Brad Sahlhoff */
/*
 * ioburst: copy stdin in discrete memory bursts to a durable file target.
 *
 * A successful sync only confirms that the operating system accepted the
 * flush request.  It cannot override filesystem, controller, or hardware
 * cache behavior.
 */
#if defined(_WIN32)
#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#include <malloc.h>
#include <sys/stat.h>
typedef int io_count_t;
#else
#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
typedef ssize_t io_count_t;
#endif

#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#define close _close
#ifndef STDIN_FILENO
#define STDIN_FILENO _fileno(stdin)
#endif
#ifndef STDOUT_FILENO
#define STDOUT_FILENO _fileno(stdout)
#endif
#endif

#define PROGRAM_NAME "ioburst"
#define PROGRAM_VERSION "1.0.0"
#define DEFAULT_MEMORY (64ULL * 1024ULL * 1024ULL)
#define MIN_MEMORY 4096ULL

typedef enum { SYNC_AUTO, SYNC_FULL, SYNC_NONE } sync_mode;

typedef struct {
    size_t memory_size;
    const char *output_path;
    sync_mode sync;
    bool tee;
    bool force;
    bool quiet;
} config;

#if !defined(_WIN32)
static volatile sig_atomic_t stop_requested = 0;
static void request_stop(int signal_number) { (void)signal_number; stop_requested = 1; }
#endif

static void print_usage(FILE *stream) {
    (void)fprintf(stream,
        "Usage: ioburst [OPTIONS] < input > output\n\n"
        "Copy stdin in complete memory bursts. Input is not read while a burst is\n"
        "written and synchronized. Durable synchronization requires a regular file.\n\n"
        "Options:\n"
        "  -m, --memory SIZE       Burst size (bytes, KiB, MiB, GiB); default: 64 MiB\n"
        "  -o, --output PATH       Create new durable output file (refuses overwrite)\n"
        "      --force             Permit --output to replace an existing file\n"
        "      --tee               After syncing --output, also write the burst to stdout\n"
        "      --sync MODE         auto (default), full, or none\n"
        "      --no-sync           Alias for --sync=none\n"
        "  -q, --quiet             Suppress progress telemetry\n"
        "  -h, --help              Show this help\n"
        "  -V, --version           Show version\n\n"
        "Examples:\n"
        "  zfs send pool/data@snap | ioburst --memory 256MiB > snapshot.zfs\n"
        "  producer | ioburst > output.bin\n"
        "  producer | ioburst --output archive.bin\n"
        "  producer | ioburst --output archive.bin --tee | consumer\n");
}

static bool parse_size(const char *text, size_t *result) {
    char *end = NULL;
    unsigned long long base;
    unsigned long long multiplier = 1ULL;
    errno = 0;
    if (text == NULL || *text == '\0' || *text == '-') return false;
    base = strtoull(text, &end, 10);
    if (errno == ERANGE || end == text) return false;
    if (*end != '\0') {
        if (strcmp(end, "K") == 0 || strcmp(end, "KB") == 0 || strcmp(end, "KiB") == 0) multiplier = 1024ULL;
        else if (strcmp(end, "M") == 0 || strcmp(end, "MB") == 0 || strcmp(end, "MiB") == 0) multiplier = 1024ULL * 1024ULL;
        else if (strcmp(end, "G") == 0 || strcmp(end, "GB") == 0 || strcmp(end, "GiB") == 0) multiplier = 1024ULL * 1024ULL * 1024ULL;
        else return false;
    }
    if (base > ULLONG_MAX / multiplier || base * multiplier < MIN_MEMORY || base * multiplier > SIZE_MAX) return false;
    *result = (size_t)(base * multiplier);
    return true;
}

static bool parse_sync(const char *text, sync_mode *result) {
    if (strcmp(text, "auto") == 0) *result = SYNC_AUTO;
    else if (strcmp(text, "full") == 0) *result = SYNC_FULL;
    else if (strcmp(text, "none") == 0) *result = SYNC_NONE;
    else return false;
    return true;
}

static int parse_args(int argc, char **argv, config *settings) {
    int index;
    *settings = (config){ .memory_size = (size_t)DEFAULT_MEMORY, .sync = SYNC_AUTO };
    for (index = 1; index < argc; ++index) {
        const char *argument = argv[index];
        const char *value = NULL;
        if (strcmp(argument, "--") == 0) { ++index; break; }
        if (strcmp(argument, "-h") == 0 || strcmp(argument, "--help") == 0) { print_usage(stdout); return 1; }
        if (strcmp(argument, "-V") == 0 || strcmp(argument, "--version") == 0) { (void)printf("%s %s\n", PROGRAM_NAME, PROGRAM_VERSION); return 1; }
        if (strcmp(argument, "-q") == 0 || strcmp(argument, "--quiet") == 0) { settings->quiet = true; continue; }
        if (strcmp(argument, "--force") == 0) { settings->force = true; continue; }
        if (strcmp(argument, "--tee") == 0) { settings->tee = true; continue; }
        if (strcmp(argument, "--no-sync") == 0) { settings->sync = SYNC_NONE; continue; }
        if (strcmp(argument, "-m") == 0 || strcmp(argument, "--memory") == 0) {
            if (++index >= argc) { (void)fprintf(stderr, "%s: %s requires a value\n", PROGRAM_NAME, argument); return -1; }
            value = argv[index];
            if (!parse_size(value, &settings->memory_size)) { (void)fprintf(stderr, "%s: invalid memory size: %s\n", PROGRAM_NAME, value); return -1; }
            continue;
        }
        if (strcmp(argument, "-o") == 0 || strcmp(argument, "--output") == 0) {
            if (++index >= argc) { (void)fprintf(stderr, "%s: %s requires a value\n", PROGRAM_NAME, argument); return -1; }
            settings->output_path = argv[index];
            continue;
        }
        if (strcmp(argument, "--sync") == 0) {
            if (++index >= argc) { (void)fprintf(stderr, "%s: %s requires a value\n", PROGRAM_NAME, argument); return -1; }
            value = argv[index];
            if (!parse_sync(value, &settings->sync)) { (void)fprintf(stderr, "%s: invalid sync mode: %s\n", PROGRAM_NAME, value); return -1; }
            continue;
        }
        (void)fprintf(stderr, "%s: unknown option: %s\n", PROGRAM_NAME, argument);
        return -1;
    }
    if (index != argc || (settings->tee && settings->output_path == NULL)) { (void)fprintf(stderr, "%s: --tee requires --output\n", PROGRAM_NAME); return -1; }
    return 0;
}

static double monotonic_seconds(void) {
#if defined(_WIN32)
    LARGE_INTEGER frequency, counter;
    if (!QueryPerformanceFrequency(&frequency) || !QueryPerformanceCounter(&counter)) return 0.0;
    return (double)counter.QuadPart / (double)frequency.QuadPart;
#else
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) return 0.0;
    return (double)now.tv_sec + (double)now.tv_nsec / 1000000000.0;
#endif
}

static bool is_regular_file(int fd) {
#if defined(_WIN32)
    struct _stat status;
    return _fstat(fd, &status) == 0 && (status.st_mode & _S_IFMT) == _S_IFREG;
#else
    struct stat status;
    return fstat(fd, &status) == 0 && S_ISREG(status.st_mode);
#endif
}

static int create_output(const config *settings) {
    if (settings->output_path == NULL) return STDOUT_FILENO;
#if defined(_WIN32)
    return _open(settings->output_path, _O_WRONLY | _O_BINARY | _O_CREAT | (settings->force ? _O_TRUNC : _O_EXCL), _S_IREAD | _S_IWRITE);
#else
    return open(settings->output_path, O_WRONLY | O_CREAT | (settings->force ? O_TRUNC : O_EXCL), 0644);
#endif
}

static io_count_t read_retry(int fd, void *buffer, size_t count) {
    for (;;) {
#if defined(_WIN32)
        return _read(fd, buffer, (unsigned int)(count > UINT_MAX ? UINT_MAX : count));
#else
        io_count_t result = read(fd, buffer, count);
        if (result < 0 && errno == EINTR && !stop_requested) continue;
        return result;
#endif
    }
}

static int write_all(int fd, const char *buffer, size_t count) {
    size_t completed = 0U;
    while (completed < count) {
        io_count_t written;
#if defined(_WIN32)
        written = _write(fd, buffer + completed, (unsigned int)((count - completed) > UINT_MAX ? UINT_MAX : (count - completed)));
#else
        written = write(fd, buffer + completed, count - completed);
        if (written < 0 && errno == EINTR && !stop_requested) continue;
#endif
        if (written <= 0) { if (written == 0) errno = EIO; return -1; }
        completed += (size_t)written;
    }
    return 0;
}

static int sync_output(int fd, sync_mode mode) {
    if (mode == SYNC_NONE) return 0;
#if defined(_WIN32)
    intptr_t native_handle = _get_osfhandle(fd);
    if (native_handle == -1 || !FlushFileBuffers((HANDLE)native_handle)) { errno = EIO; return -1; }
    return 0;
#else
    for (;;) {
        int result = mode == SYNC_FULL ? fsync(fd) : fdatasync(fd);
        if (result != 0 && errno == EINTR && !stop_requested) continue;
        return result;
    }
#endif
}

static void print_error(const char *operation) { (void)fprintf(stderr, "%s: %s: %s\n", PROGRAM_NAME, operation, strerror(errno)); }

int main(int argc, char **argv) {
    config settings;
    char *buffer = NULL;
    int output_fd = -1;
    uint64_t total = 0U;
    unsigned long chunk = 0U;
    double started, finished;
    int parsed = parse_args(argc, argv, &settings);
    if (parsed > 0) return EXIT_SUCCESS;
    if (parsed < 0) { print_usage(stderr); return 64; }
#if !defined(_WIN32)
    (void)signal(SIGINT, request_stop);
    (void)signal(SIGTERM, request_stop);
#endif
    output_fd = create_output(&settings);
    if (output_fd < 0) { print_error("opening output"); return 73; }
    if (settings.sync != SYNC_NONE && !is_regular_file(output_fd)) {
        (void)fprintf(stderr, "%s: synchronized output must be a regular file; use --sync=none for streams\n", PROGRAM_NAME);
        if (settings.output_path != NULL) (void)close(output_fd);
        return 65;
    }
#if defined(_WIN32)
    buffer = _aligned_malloc(settings.memory_size, 4096U);
#else
    if (posix_memalign((void **)&buffer, 4096U, settings.memory_size) != 0) buffer = NULL;
#endif
    if (buffer == NULL) { (void)fprintf(stderr, "%s: unable to allocate %zu bytes\n", PROGRAM_NAME, settings.memory_size); if (settings.output_path != NULL) (void)close(output_fd); return 71; }
    started = monotonic_seconds();
    for (;;) {
        size_t available = 0U;
        double read_started = monotonic_seconds();
        while (available < settings.memory_size) {
            io_count_t received = read_retry(STDIN_FILENO, buffer + available, settings.memory_size - available);
            if (received < 0) { print_error("reading input"); goto failed; }
            if (received == 0) break;
            available += (size_t)received;
        }
        if (available == 0U) break;
        double read_elapsed = monotonic_seconds() - read_started;
        double write_started = monotonic_seconds();
        if (write_all(output_fd, buffer, available) != 0) { print_error("writing output"); goto failed; }
        if (sync_output(output_fd, settings.sync) != 0) { print_error("synchronizing output"); goto failed; }
        if (settings.tee && write_all(STDOUT_FILENO, buffer, available) != 0) { print_error("writing tee output"); goto failed; }
        if (UINT64_MAX - total < available) { (void)fprintf(stderr, "%s: transferred byte count overflow\n", PROGRAM_NAME); goto failed; }
        total += available;
        ++chunk;
        if (!settings.quiet) {
            double write_elapsed = monotonic_seconds() - write_started;
            double mib = (double)available / (1024.0 * 1024.0);
            (void)fprintf(stderr, "chunk %lu: %.2f MiB read in %.3fs; write/sync in %.3fs\n", chunk, mib, read_elapsed, write_elapsed);
        }
        if (
#if defined(_WIN32)
            false
#else
            stop_requested
#endif
        ) { (void)fprintf(stderr, "%s: interrupted after a completed burst\n", PROGRAM_NAME); goto interrupted; }
    }
    finished = monotonic_seconds();
    if (!settings.quiet) { double elapsed = finished - started; double mib = (double)total / (1024.0 * 1024.0); (void)fprintf(stderr, "complete: %.2f MiB in %.3fs (%.2f MiB/s)\n", mib, elapsed, elapsed > 0.0 ? mib / elapsed : 0.0); }
#if defined(_WIN32)
    _aligned_free(buffer);
#else
    free(buffer);
#endif
    if (settings.output_path != NULL) (void)close(output_fd);
    return EXIT_SUCCESS;
interrupted:
#if defined(_WIN32)
    _aligned_free(buffer);
#else
    free(buffer);
#endif
    if (settings.output_path != NULL) (void)close(output_fd);
    return 130;
failed:
#if defined(_WIN32)
    _aligned_free(buffer);
#else
    free(buffer);
#endif
    if (settings.output_path != NULL) (void)close(output_fd);
    return 74;
}
