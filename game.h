#ifndef GAME_H
#define GAME_H

#define GUESS_OK 0
#define GUESS_BAD_LETTER 1
#define GUESS_NOT_COUNTRY 2
#define GUESS_USED 3
#define GUESS_NO_GAME 4

int game_load_countries(const char *filename);
void game_new_game(void);

int game_submit_guess(const char *guess, char *accepted_country,
                      int accepted_len);

const char *game_current_country(void);
char game_required_letter(void);
int game_round_number(void);
int game_in_progress(void);
void game_end(void);
int game_fix_dead_end(void);

#endif