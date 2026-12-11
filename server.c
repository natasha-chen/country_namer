/*
 * server.c -- Country Chain Game server
 *
 * A single-process, select()-based TCP server. Players connect, register a
 * username, then race to name a country whose first letter is the last letter
 * of the current country. First valid answer wins the round; first to
 * WIN_SCORE points wins the game. The wire protocol is in PROTOCOL.md.
 *
 * Build (see Makefile):
 *   gcc -Wall -Werror -g -o server server.c players.c net_util.c \
 *       protocol.c game.c socket.c
 *
 * Run:   ./server          (listens on PORT from protocol.h)
 *
 * Citations:
 *   - The select loop, accept handling, FD_SET/FD_CLR bookkeeping and
 *     bindandlisten() are adapted from the course's simpleselect.c demo.
 *   - socket.c / socket.h are the course-provided helpers, unchanged.
 *
 * Interfaces this file relies on:
 *   players.h   struct player, player_add, player_remove, player_find_name,
 *               player_count_named, player_reset_scores, broadcast_line
 *   net_util.h  send_line, buf_fill, buf_extract_line
 *   protocol.h  MAX_LINE, MAX_NAME, WIN_SCORE, MIN_PLAYERS, PORT,
 *               parse_line, valid_username, fmt_round, fmt_winner, fmt_scores
 *   game.h      game_load_countries, game_new_game, game_submit_guess,
 *               game_current_country, game_required_letter,
 *               game_round_number, game_in_progress, game_end,
 *               game_fix_dead_end, enum guess_result
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include "socket.h"
#include "protocol.h"
#include "players.h"
#include "net_util.h"
#include "game.h"

#define LISTEN_BACKLOG 5
#define COUNTRY_FILE "countries.txt"

/* Server state shared by the helper functions below. */
static struct player *head = NULL;   /* linked list of connected players */
static fd_set allset;                /* every fd we want select() to watch */
static int maxfd;                    /* largest fd in allset */
static int listenfd;                 /* the listening socket */

static int bindandlisten(void);
static void accept_new_player(void);
static int handle_player_input(struct player *p);
static int dispatch_line(struct player *p, const char *line);
static void handle_name(struct player *p, const char *arg);
static void handle_guess(struct player *p, const char *arg);
static void finish_round(struct player *winner, const char *country);
static void end_game(struct player *winner);
static void maybe_start_game(struct player *joiner);
static void send_to(struct player *p, const char *line);
static void send_round(struct player *p);
static void broadcast_round(void);
static void drop_player(struct player *p);
static void sweep_closing(void);
static void recompute_maxfd(void);

int main(void) {
    struct player *p;
    fd_set rset;
    int nready;

    /* Writing to a socket the peer already closed raises SIGPIPE, which
     * would kill the whole server. Ignore it and check write() results. */
    signal(SIGPIPE, SIG_IGN);
    srand((unsigned int) time(NULL));

    if (game_load_countries(COUNTRY_FILE) <= 0) {
        fprintf(stderr, "Could not load countries from %s\n", COUNTRY_FILE);
        exit(1);
    }

    listenfd = bindandlisten();
    fprintf(stderr, "Server listening on port %d\n", PORT);

    FD_ZERO(&allset);
    FD_SET(listenfd, &allset);
    maxfd = listenfd;

    while (1) {
        rset = allset;               /* select() modifies its argument */

        nready = select(maxfd + 1, &rset, NULL, NULL, NULL);
        if (nready == -1) {
            if (errno != EINTR) {
                perror("select");
            }
            continue;
        }

        if (FD_ISSET(listenfd, &rset)) {
            accept_new_player();
        }

        /* Players are only flagged here, never removed, so walking the
         * list while handling input is safe. Removal happens in
         * sweep_closing() once the walk is finished. */
        for (p = head; p != NULL; p = p->next) {
            if (!p->closing && FD_ISSET(p->fd, &rset)) {
                if (handle_player_input(p) == -1) {
                    p->closing = 1;
                }
            }
        }

        sweep_closing();
    }

    return 0;
}

/*
 * Create the listening socket. Adapted from simpleselect.c.
 * Aborts on error (set_up_server_socket exits on failure).
 */
static int bindandlisten(void) {
    struct sockaddr_in *self = init_server_addr(PORT);
    int fd = set_up_server_socket(self, LISTEN_BACKLOG);
    free(self);
    return fd;
}

/*
 * Accept a new connection, add it to the player list and ask for a name.
 * A failed accept is not fatal: log it and keep serving everyone else.
 */
static void accept_new_player(void) {
    struct sockaddr_in q;
    socklen_t len = sizeof(q);
    int clientfd = accept(listenfd, (struct sockaddr *) &q, &len);

    if (clientfd < 0) {
        perror("accept");
        return;
    }
    if (clientfd >= FD_SETSIZE) {
        fprintf(stderr, "Too many connections; rejecting fd %d\n", clientfd);
        close(clientfd);
        return;
    }

    FD_SET(clientfd, &allset);
    if (clientfd > maxfd) {
        maxfd = clientfd;
    }

    head = player_add(head, clientfd, q.sin_addr);
    printf("Connection from %s (fd %d)\n", inet_ntoa(q.sin_addr), clientfd);

    send_to(head, "NAMEREQ");        /* head is the player just added */
}

/*
 * Read whatever is available from p and process every complete line.
 * Returns 0 normally, -1 if the connection must be dropped (peer closed,
 * read error, line too long, QUIT, or a failed write).
 */
static int handle_player_input(struct player *p) {
    char line[MAX_LINE + 1];
    int n = buf_fill(p->fd, p->buf, &p->buf_len);

    if (n == 0) {
        printf("fd %d closed the connection\n", p->fd);
        return -1;
    }
    if (n == -1) {
        perror("read");
        return -1;
    }
    if (n == -2) {
        send_to(p, "ERR TOOLONG");
        return -1;
    }

    /* One read may contain several lines, or only part of one. */
    while (buf_extract_line(p->buf, &p->buf_len, line, sizeof(line))) {
        if (dispatch_line(p, line) == -1 || p->closing) {
            return -1;
        }
    }
    return 0;
}

/*
 * Route one complete line to its handler. Returns -1 if the player asked
 * to leave (QUIT), 0 otherwise.
 */
static int dispatch_line(struct player *p, const char *line) {
    char cmd[MAX_LINE + 1];
    const char *arg = "";

    if (parse_line(line, cmd, sizeof(cmd), &arg) == -1) {
        return 0;                    /* blank line: ignore */
    }

    if (strcmp(cmd, "NAME") == 0) {
        handle_name(p, arg);
    } else if (strcmp(cmd, "GUESS") == 0) {
        handle_guess(p, arg);
    } else if (strcmp(cmd, "QUIT") == 0) {
        return -1;
    } else {
        send_to(p, "ERR UNKNOWN");
    }
    return 0;
}

/*
 * NAME <username>: validate, make sure it is unused, then register.
 */
static void handle_name(struct player *p, const char *arg) {
    char out[MAX_LINE];

    if (p->has_name) {
        send_to(p, "ERR UNKNOWN");
        return;
    }
    if (!valid_username(arg)) {
        send_to(p, "NAMEBAD INVALID");
        return;
    }
    if (player_find_name(head, arg) != NULL) {
        send_to(p, "NAMEBAD TAKEN");
        return;
    }

    snprintf(p->name, sizeof(p->name), "%s", arg);
    p->has_name = 1;
    printf("fd %d registered as %s\n", p->fd, p->name);

    snprintf(out, sizeof(out), "NAMEOK %s", p->name);
    send_to(p, out);
    snprintf(out, sizeof(out), "JOIN %s", p->name);
    broadcast_line(head, out);

    if (game_in_progress()) {
        send_round(p);               /* late joiner catches up */
    } else {
        maybe_start_game(p);
    }
}

/*
 * GUESS <country>: ask the game rules, then either reject privately or
 * finish the round.
 */
static void handle_guess(struct player *p, const char *arg) {
    char canon[MAX_LINE];

    if (!p->has_name) {
        send_to(p, "ERR NONAME");
        return;
    }
    if (!game_in_progress()) {
        send_to(p, "WRONG NOGAME");
        return;
    }

    switch (game_submit_guess(arg, canon, sizeof(canon))) {
    case GUESS_OK:
        finish_round(p, canon);
        break;
    case GUESS_BAD_LETTER:
        send_to(p, "WRONG LETTER");
        break;
    case GUESS_NOT_COUNTRY:
        send_to(p, "WRONG NOTCOUNTRY");
        break;
    case GUESS_USED:
        send_to(p, "WRONG USED");
        break;
    default:
        send_to(p, "WRONG NOGAME");
        break;
    }
}

/*
 * The winner's country was accepted (the game state already advanced).
 * Award the point, announce WINNER and SCORES, then either end the game
 * or announce the next ROUND.
 */
static void finish_round(struct player *winner, const char *country) {
    char out[MAX_LINE];

    winner->score++;
    printf("%s won with %s (score %d)\n", winner->name, country, winner->score);

    if (fmt_winner(out, sizeof(out), winner->name, country) != -1) {
        broadcast_line(head, out);
    }
    if (fmt_scores(out, sizeof(out), head) != -1) {
        broadcast_line(head, out);
    }

    if (winner->score >= WIN_SCORE) {
        end_game(winner);
    } else {
        game_fix_dead_end();         /* handles letters with no countries left */
        broadcast_round();
    }
}

/*
 * Announce the game winner, reset scores, and start a fresh game if there
 * are enough players.
 */
static void end_game(struct player *winner) {
    char out[MAX_LINE];

    snprintf(out, sizeof(out), "GAMEOVER %s", winner->name);
    broadcast_line(head, out);

    game_end();
    player_reset_scores(head);
    maybe_start_game(NULL);
}

/*
 * Start a new game if none is running and enough named players are
 * connected. Otherwise tell joiner (if any) how many more are needed.
 */
static void maybe_start_game(struct player *joiner) {
    char out[MAX_LINE];
    int named = player_count_named(head);

    if (game_in_progress()) {
        return;
    }
    if (named >= MIN_PLAYERS) {
        game_new_game();
        broadcast_round();
    } else if (joiner != NULL) {
        snprintf(out, sizeof(out), "WAITING %d", MIN_PLAYERS - named);
        send_to(joiner, out);
    }
}

/* Send a line to one player; a failed write flags them for removal. */
static void send_to(struct player *p, const char *line) {
    if (send_line(p->fd, line) == -1) {
        p->closing = 1;
    }
}

/* Send the current ROUND line to a single player. 
*/
static void send_round(struct player *p) {
    char out[MAX_LINE];

    if (fmt_round(out, sizeof(out), game_round_number(),
                  game_required_letter(), game_current_country()) != -1) {
        send_to(p, out);
    }
}

/* Broadcast the current ROUND line to every named player. */
static void broadcast_round(void) {
    char out[MAX_LINE];

    if (fmt_round(out, sizeof(out), game_round_number(),
                  game_required_letter(), game_current_country()) != -1) {
        broadcast_line(head, out);
    }
}

/*
 * Remove a player completely: stop watching the fd, close it, free the
 * list node, tell the others, and return to the lobby if too few players
 * remain mid-game.
 */
static void drop_player(struct player *p) {
    char out[MAX_LINE];
    char name[MAX_NAME + 1];
    int fd = p->fd;
    int was_named = p->has_name;

    snprintf(name, sizeof(name), "%s", p->name);

    FD_CLR(fd, &allset);
    close(fd);
    head = player_remove(head, fd);   /* p is freed; don't use it again */
    recompute_maxfd();

    if (was_named) {
        printf("%s left\n", name);
        snprintf(out, sizeof(out), "LEAVE %s", name);
        broadcast_line(head, out);
    }

    if (game_in_progress() && player_count_named(head) < MIN_PLAYERS) {
        game_end();
        player_reset_scores(head);
        snprintf(out, sizeof(out), "WAITING %d",
                 MIN_PLAYERS - player_count_named(head));
        broadcast_line(head, out);
    }
}

/*
 * Remove every player flagged closing. Dropping one player can flag others
 * , so repeat until none are left.
 */
static void sweep_closing(void) {
    struct player *p;

    for (;;) {
        for (p = head; p != NULL && !p->closing; p = p->next) {
            ;
        }
        if (p == NULL) {
            break;
        }
        drop_player(p);
    }
}

/* Recompute maxfd after a player is removed. */
static void recompute_maxfd(void) {
    struct player *p;

    maxfd = listenfd;
    for (p = head; p != NULL; p = p->next) {
        if (p->fd > maxfd) {
            maxfd = p->fd;
        }
    }
}