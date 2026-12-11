/*
 * players.c,  linked list of connected players.
 *
 * player_add and player_remove are adapted from addclient/removeclient in
 * the course's simpleselect.c demo (including the pointer-to-pointer
 * removal trick). Drafted with help from Claude (Anthropic).
 */
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>

#include "players.h"
#include "net_util.h"

struct player *player_add(struct player *top, int fd, struct in_addr addr) {
    struct player *p = malloc(sizeof(struct player));
    if (p == NULL) {
        perror("malloc");
        exit(1);
    }

    p->fd = fd;
    p->buf_len = 0;
    p->buf[0] = '\0';
    p->ipaddr = addr;
    p->name[0] = '\0';
    p->has_name = 0;
    p->score = 0;
    p->closing = 0;
    p->next = top;
    return p;
}

struct player *player_remove(struct player *top, int fd) {
    struct player **p = &top;

    while (*p != NULL && (*p)->fd != fd) {
        p = &(*p)->next;
    }

    if (*p == NULL) {
        fprintf(stderr, "Trying to remove fd %d, but I don't know about it\n", fd);
        return top;
    }

    struct player *to_remove = *p;
    *p = to_remove->next;
    free(to_remove);
    return top;
}

/* 1 if a and b are equal ignoring letter case. */
static int names_equal(const char *a, const char *b) {
    int i = 0;

    while (a[i] != '\0' && b[i] != '\0') {
        if (tolower((unsigned char) a[i]) != tolower((unsigned char) b[i])) {
            return 0;
        }
        i++;
    }
    return a[i] == b[i];
}

struct player *player_find_name(struct player *top, const char *name) {
    for (struct player *p = top; p != NULL; p = p->next) {
        if (p->has_name && names_equal(p->name, name)) {
            return p;
        }
    }
    return NULL;
}

int player_count_named(struct player *top) {
    int count = 0;

    for (struct player *p = top; p != NULL; p = p->next) {
        if (p->has_name) {
            count++;
        }
    }
    return count;
}

void player_reset_scores(struct player *top) {
    for (struct player *p = top; p != NULL; p = p->next) {
        p->score = 0;
    }
}

void broadcast_line(struct player *top, const char *line) {
    for (struct player *p = top; p != NULL; p = p->next) {
        if (p->has_name && !p->closing) {
            if (send_line(p->fd, line) == -1) {
                p->closing = 1;
            }
        }
    }
}