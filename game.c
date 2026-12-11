// drafted with help from chatgpt (the function structure, and what to code in each function)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "game.h"

#define MAX_COUNTRIES 200
#define MAX_COUNTRY_LEN 64

char countries[MAX_COUNTRIES][MAX_COUNTRY_LEN];
int used[MAX_COUNTRIES];

int country_count = 0;
int current_country = -1;
int round_number = 0;
int in_progress = 0;
char required_letter;

int game_load_countries(const char *filename) {
    FILE *fp = fopen(filename, "r");

    if (fp == NULL) {
        perror("fopen");
        return -1;
    }

    country_count = 0;
    char line[MAX_COUNTRY_LEN];

    while (country_count < MAX_COUNTRIES &&
           fgets(line, sizeof(line), fp) != NULL) {

        // remove trailing \n or \r
        line[strcspn(line, "\r\n")] = '\0';

        // skip empty lines
        if (line[0] == '\0') {
            continue;
        }

        strcpy(countries[country_count], line);
        country_count++;
    }

    if (ferror(fp)) {
        perror("fgets");
        fclose(fp);
        country_count = 0;
        return -1;
    }

    fclose(fp);
    return country_count;
}

void game_new_game(void) {
    if (country_count == 0) {
        return;
    }

    // reset all countries to unused
    for (int i = 0; i < country_count; i++) {
        used[i] = 0;
    }

    // randomly select the starting country
    current_country = rand() % country_count;

    // set the starting country as used
    used[current_country] = 1;

    // get the last letter of the starting country
    int len = strlen(countries[current_country]);
    required_letter = countries[current_country][len - 1];

    // initialize the game state
    round_number = 1;
    in_progress = 1;

    // make sure the starting country has a valid next guess
    game_fix_dead_end();
}

const char *game_current_country(void) {
    if (current_country == -1) {
        return NULL;
    }

    return countries[current_country];
}

char game_required_letter(void) {
    return required_letter;
}

int game_round_number(void) {
    return round_number;
}

int game_in_progress(void) {
    return in_progress;
}

void game_end(void) {
    in_progress = 0;
}

int game_submit_guess(const char *guess, char *accepted_country, int accepted_len) {

    // check whether a game is active
    if (!in_progress) {
        return GUESS_NO_GAME;
    }

    // skip leading whitespace
    while (isspace((unsigned char)*guess)) {
        guess++;
    }

    // find the length without trailing whitespace
    int len = strlen(guess);

    while (len > 0 && isspace((unsigned char)guess[len - 1])) {
        len--;
    }

    // reject empty or excessively long guesses
    if (len == 0 || len >= MAX_COUNTRY_LEN) {
        return GUESS_NOT_COUNTRY;
    }

    // convert the guess to lowercase
    char normalized[MAX_COUNTRY_LEN];

    for (int i = 0; i < len; i++) {
        normalized[i] = tolower((unsigned char)guess[i]);
    }

    normalized[len] = '\0';

    // check the required starting letter
    if (normalized[0] != required_letter) {
        return GUESS_BAD_LETTER;
    }

    // search for the country
    for (int i = 0; i < country_count; i++) {
        if (strcmp(normalized, countries[i]) == 0) {

            // check whether the country has already been used
            if (used[i]) {
                return GUESS_USED;
            }

            // copy the accepted country into the output buffer
            if (accepted_len <= len) {
                return GUESS_NOT_COUNTRY;
            }

            // commit the valid guess
            used[i] = 1;
            current_country = i;
            required_letter = countries[i][len - 1];
            round_number++;

            // copy the accepted country
            strcpy(accepted_country, countries[i]);
            return GUESS_OK;
        }
    }
    return GUESS_NOT_COUNTRY;
}

int game_fix_dead_end(void) {
    if (!in_progress || country_count == 0) {
        return 0;
    }

    // check whether there is still a valid guess
    for (int i = 0; i < country_count; i++) {
        if (!used[i] && countries[i][0] == required_letter) {
            return 0;
        }
    }

    int available[MAX_COUNTRIES];
    int available_count = 0;

    // find unused countries that have a valid next guess
    for (int i = 0; i < country_count; i++) {
        if (used[i]) {
            continue;
        }

        int len = strlen(countries[i]);
        char last_letter = countries[i][len - 1];

        for (int j = 0; j < country_count; j++) {
            if (i != j && !used[j] &&
                countries[j][0] == last_letter) {

                available[available_count] = i;
                available_count++;
                break;
            }
        }
    }

    // reset used countries if no playable countries are left
    if (available_count == 0) {
        for (int i = 0; i < country_count; i++) {
            used[i] = 0;
        }
        for (int i = 0; i < country_count; i++) {
            int len = strlen(countries[i]);
            char last_letter = countries[i][len - 1];

            for (int j = 0; j < country_count; j++) {
                if (i != j && countries[j][0] == last_letter) {
                    available[available_count] = i;
                    available_count++;
                    break;
                }
            }
        }
    }

    // end when no more countries are avaliable
    if (available_count == 0) {
        game_end();
        return 0;
    }

    // randomly choose an avaliable replacement country
    current_country = available[rand() % available_count];
    used[current_country] = 1;

    int len = strlen(countries[current_country]);
    required_letter = countries[current_country][len - 1];

    return 1;
}
