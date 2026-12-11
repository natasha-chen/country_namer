#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "players.h"


/* malloc, initialize (has_name = 0, score = 0), push on the list, 
* return the new head.
*/
struct player *player_add(struct player *top, int fd, struct in_addr addr) {
    struct player *new_player = malloc(sizeof(struct player));
    if (new_player == NULL) {
        perror("malloc");
        exit(1);
    }
    //initialize 
    new_player->fd = fd;
    new_player->ipaddr = addr;
    new_player->has_name = 0;
    new_player->score = 0;
    new_player->next = top; // push onto the list
    return new_player; // return the new head
}

/* Unlink and free (use the demo's pointer-to-pointer trick). 
Returns the new head.*/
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

/* Case-insensitive lookup among named players, else NULL.
*/
struct player *player_find_name(struct player *top, const char *name) {
    for (struct player *p = top; p != NULL; p = p->next) {
        if (p->has_name && strcasecmp(p->name, name) == 0) {
            return p;
        }
    }
    return NULL;
}

/* Number of players with has_name*/
int player_count_named(struct player *top) {
    int count = 0;
    for (struct player *p = top; p != NULL; p = p->next) {
        if (p->has_name) {
            count++;
        }
    }
    return count;
}

/*zero every score*/
void player_reset_scores(struct player *top) {
    for (struct player *p = top; p != NULL; p = p->next) {
        p->score = 0;
    }
}

/*send_line to every named player; on failure set closing = 1, 
don't remove here.*/
void boadcast_line(struct player *top, const char *line) {
    for (struct player *p = top; p != NULL; p = p->next) {
        if (p->has_name) {
            if (sendfile(p->fd, line) < 0) {
                fprintf(stderr, "Error sending to fd %d, closing\n", p->fd);
                p->closing = 1;
            }
        }
    }
}