//useful functions

/*Loops on write until all len bytes are sent. 
Returns 0 for success, or -1 on error. 
Drafted with help from Claude (the function structure, and what to code in each function)
*/
int write_all(int fd, const char *buf, int len) {
    int counter = 0;
    while (counter < len) {
        int n = write(fd, buf + counter, len-counter);
        if (n == 0) {
            // This should not happen
            fprintf(stderr, "write returned 0, unexpected behavior\n");
            return -1;
        }
        if (n < 0) {
            if (errno == EINTR) {
                // Interrupted by signal, try again
                continue;
            } else {
                // Some other error occurred
                perror("write");
                return -1;
            }
        }
        counter += n; // add how much it wrote to the counter

    }
    return 0;
}

/*Builds line + "\r\n" into one buffer and calls write_all. Returns 0 or -1.
*/
int send_line(int fd, const char *line) {
    char *buf = malloc(strlen(line) + 3); // +3 for \r\n and null terminator
    if (buf == NULL) {
        perror("malloc");
        return -1;
    }
    //return 0 or -1
    return write_all(fd, strcat(strcpy(buf, line), "\r\n"), strlen(line) + 2);
}

/*One read into the free space of buf. Returns bytes read (>0), 0 on close, 
-1 on error, -2 if the buffer is full with no newline (line too long). 
Never reads with size 0.
*/
int buf_fill(int fd, char *buf, int *buf_len) {
    int free = MAX_BUF - *buf_len - 1; // -1 for null terminator
    // if the buffer is full w no \n, return -2
    if (free == 0) {
        if (buf[*buf_len - 1] != '\n') {
            return -2;
        }
        return 0; // buffer is full but has a newline, so we can process it
    }
    ssize_t n = read(fd, buf + *buf_len, free);
    if (n > 0) {// read stuff
        *buf_len += n;
        buf[*buf_len] = '\0'; // null terminate
        retturn n;
    }

    if (n == 0) { // doesn't read
        return 0;
    } 
    else if (n < 0) {
        if (errno == EINTR) {
            // interrupted by signal
            return buf_fill(fd, buf, buf_len);
        } else {
            // other
            perror("read");
            return -1;
        }
    }
}

/*If buf holds a complete line, copies it (without \r\n) into line_out, 
memmoves the remainder to the front, shrinks buf_len, returns 1. 
Otherwise returns 0. Call in a loop to handle several lines in one read.*/
int buf_extract_line(char *buf, int *buf_len, char *line_out, int out_len) {
    // look for \n in buf
    char *newline = memchr(buf, '\n', *buf_len);
    if (newline == NULL) {
        return 0; // no complete line
    }
    int line_len = newline - buf + 1; // include \n
    if (line_len > out_len - 1) { // -1 for null terminator
        fprintf(stderr, "Line too long to extract\n");
        return -1;
    }
    memcpy(line_out, buf, line_len);
    line_out[line_len] = '\0'; // null terminate

    // remove the extracted line from buf
    memmove(buf, buf + line_len, *buf_len - line_len);
    *buf_len -= line_len;
    return 1;

}