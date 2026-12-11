
#ifndef PROTOCOL_H
#define PROTOCOL_H

#define MAX_LINE 256
#define MAX_NAME 15
#define WIN_SCORE 3
#define MIN_PLAYERS 2

#ifndef PORT
#define PORT 50995 
// NEED TO ADD PORT AHHHHH (ze 5 numbers)
#endif

struct player;

int parse_line(const char *line, char *cmd, int cmd_len, const char **arg);

int valid_username(const char *name);

int fmt_round(char *out, int n, int round, char letter, const char *country);

int fmt_winner(char *out, int n, const char *user, const char *country);

int fmt_scores(char *out, int n, struct player *top);

#endif
