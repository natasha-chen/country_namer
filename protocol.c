// drafted with help from chatgpt (the function structure, and what to code in each function)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "protocol.h"
#include "players.h"

// split the message into a command and argument
int parse_line(const char *line, char *cmd, int cmd_len, const char **arg) {
    int i = 0;

    if (cmd_len <= 1) {
        return -1;
    }

    // Skip leading spaces
    while (*line == ' ') {
        line++;
    }

    // Copy the command
    while (line[i] != '\0' && line[i] != ' ') {
        if (i >= cmd_len - 1) {
            return -1;
        }

        cmd[i] = line[i];
        i++;
    }

    if (i == 0) {
        return -1;
    }
    cmd[i] = '\0';

    // move past the command
    line += i;

    // skip spaces separating the command and argument
    while (*line == ' ') {
        line++;
    }
    *arg = line;
    return 0;
}

// usernames of len 1 to MAX_NAME, contains letters, digits or underscores
int valid_username(const char *name) {
    int len = strlen(name);

    if (len == 0 || len > MAX_NAME) {
        return 0;
    }

    for (int i = 0; i < len; i++) {
        char c = name[i];

        if (!((c >= 'a' && c <= 'z') ||
              (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') ||
              c == '_')) {
            return 0;
        }
    }
    return 1;
}

// append text only if it fits in the destination 
static int append_text(char *out, int n, const char *text) {
    if (n <= 0) {
        return -1;
    }
    int current_len = strlen(out);
    int text_len = strlen(text);

    if (current_len + text_len >= n) {
        return -1;
    }
    strcat(out, text);
    return 0;
}

// build ROUND <round> <letter> <country> for game
int fmt_round(char *out, int n, int round, char letter, const char *country) {
    char number[32];
    char letter_text[2];
    if (n <= 0) {
        return -1;
    }

    sprintf(number, "%d", round);

    letter_text[0] = letter;
    letter_text[1] = '\0';

    out[0] = '\0';

    if (append_text(out, n, "ROUND ") == -1 ||
        append_text(out, n, number) == -1 ||
        append_text(out, n, " ") == -1 ||
        append_text(out, n, letter_text) == -1 ||
        append_text(out, n, " ") == -1 ||
        append_text(out, n, country) == -1) {
        return -1;
    }
    return 0;
}
// build WINNER <username> <country> when game ends
int fmt_winner(char *out, int n, const char *user, const char *country) {
    if (n <= 0) {
        return -1;
    }
    out[0] = '\0';

    if (append_text(out, n, "WINNER ") == -1 ||
        append_text(out, n, user) == -1 ||
        append_text(out, n, " ") == -1 ||
        append_text(out, n, country) == -1) {
        return -1;
    }
    return 0;
}

// build SCORES alice:2,bob:1 for game
int fmt_scores(char *out, int n, struct player *top) {
    if (n <= 0) {
        return -1;
    }
    out[0] = '\0';

    if (append_text(out, n, "SCORES ") == -1) {
        return -1;
    }

    int first = 1;
    struct player *current = top;

    while (current != NULL) {
        if (current->has_name) {
            char score[32];

            sprintf(score, "%d", current->score);

            if (!first) {
                if (append_text(out, n, ",") == -1) {
                    return -1;
                }
            }

            if (append_text(out, n, current->name) == -1 ||
                append_text(out, n, ":") == -1 ||
                append_text(out, n, score) == -1) {
                return -1;
            }

            first = 0;
        }

        current = current->next;
    }

    return 0;
}
