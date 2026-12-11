/*
 * net_util.c -- safe writes and line buffering for TCP sockets.
 * Drafted with help from Claude (fucntion strucutre, and what to code in each function)
 */
#include <errno.h>
#include <string.h>
#include <unistd.h>

#include "net_util.h"
#include "protocol.h"

int write_all(int fd, const char *buf, int len) {
    int sent = 0;

    while (sent < len) {
        ssize_t n = write(fd, buf + sent, len - sent);
        if (n < 0) {
            if (errno == EINTR) {
                continue;            /* interrupted by a signal: retry */
            }
            return -1;
        }
        if (n == 0) {
            return -1;               /* should not happen; avoid looping forever */
        }
        sent += (int) n;
    }
    return 0;
}

int send_line(int fd, const char *line) {
    char out[MAX_LINE + 2];
    int len = (int) strlen(line);

    if (len + 2 > (int) sizeof(out)) {
        return -1;
    }
    memcpy(out, line, len);
    out[len] = '\r';
    out[len + 1] = '\n';
    return write_all(fd, out, len + 2);   /* one write for the whole message */
}

int buf_fill(int fd, char *buf, int *buf_len) {
    int space = MAX_LINE - *buf_len;
    ssize_t n;

    if (space <= 0) {
        return -2;                   /* full, no newline: never read with size 0 */
    }

    do {
        n = read(fd, buf + *buf_len, space);
    } while (n < 0 && errno == EINTR);

    if (n > 0) {
        *buf_len += (int) n;
        buf[*buf_len] = '\0';
        return (int) n;
    }
    if (n == 0) {
        return 0;
    }
    return -1;
}

int buf_extract_line(char *buf, int *buf_len, char *line_out, int out_len) {
    int nl = -1;

    for (int i = 0; i < *buf_len; i++) {
        if (buf[i] == '\n') {
            nl = i;
            break;
        }
    }
    if (nl == -1) {
        return 0;                    /* no complete line yet */
    }

    int line_len = nl;
    if (line_len > 0 && buf[line_len - 1] == '\r') {
        line_len--;
    }
    if (line_len > out_len - 1) {
        line_len = out_len - 1;
    }
    memcpy(line_out, buf, line_len);
    line_out[line_len] = '\0';

    int consumed = nl + 1;
    memmove(buf, buf + consumed, *buf_len - consumed);
    *buf_len -= consumed;
    buf[*buf_len] = '\0';
    return 1;
}