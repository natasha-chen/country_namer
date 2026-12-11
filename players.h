/*
 * players.h, the server's list of connected players.
 strucutre generated from Claude
 */
#ifndef PLAYERS_H
#define PLAYERS_H

#include <netinet/in.h>
#include "protocol.h"

struct player {
    int fd;
    char buf[MAX_LINE + 1];   /* +1 so the data can always be NUL-terminated */
    int buf_len;
    struct in_addr ipaddr;
    char name[MAX_NAME + 1];
    int has_name;             /* 0 until NAME is accepted */
    int score;
    int closing;              /* set when a write fails; swept after the loop */
    struct player *next;
};

/* Add a new player at the front of the list. Returns the new head. */
struct player *player_add(struct player *top, int fd, struct in_addr addr);

/* Remove and free the player with this fd. Returns the (possibly new) head. */
struct player *player_remove(struct player *top, int fd);

/* Case-insensitive lookup among named players. NULL if not found. */
struct player *player_find_name(struct player *top, const char *name);

/* Number of players who have registered a username. */
int player_count_named(struct player *top);

/* Set every player's score to 0. */
void player_reset_scores(struct player *top);

/*
 * Send line to every named player. A failed write sets that player's
 * closing flag; nobody is removed here.
 */
void broadcast_line(struct player *top, const char *line);

#endif