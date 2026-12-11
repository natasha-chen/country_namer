/*
 * net_util.h: safe writing and line buffering over TCP sockets.
 * Used by both the server and the client.
 Structure drafted from Claude
 */
#ifndef NET_UTIL_H
#define NET_UTIL_H

/* Write exactly len bytes (looping over partial writes). 0 on success, -1 on error. */
int write_all(int fd, const char *buf, int len);

/* Send line followed by "\r\n". 0 on success, -1 on error or if line is too long. */
int send_line(int fd, const char *line);

/*
 * Do ONE read into the free space of buf (which must be at least
 * MAX_LINE + 1 bytes), appending after the *buf_len bytes already there.
 * Returns bytes read (> 0), 0 if the peer closed, -1 on error, or -2 if
 * buf is already full with no complete line (line too long).
 * Callers must extract all complete lines before calling again.
 */
int buf_fill(int fd, char *buf, int *buf_len);

/*
 * If buf holds a complete line (ending in '\n', optional '\r' before it),
 * copy it into line_out without the terminator, remove it from buf,
 * shrink *buf_len, and return 1. Otherwise return 0.
 */
int buf_extract_line(char *buf, int *buf_len, char *line_out, int out_len);

#endif