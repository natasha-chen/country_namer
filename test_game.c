#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "game.h"

#define MAX_COUNTRY_LEN 64

// test all countries were added
static void test_load_countries(void) {
    int count = game_load_countries("countries.txt");

    assert(count == 195);

    printf("PASS: Country loading\n");
}

// test new game started
static void test_new_game(void) {
    game_new_game();

    assert(game_in_progress() == 1);
    assert(game_round_number() == 1);
    assert(game_current_country() != NULL);

    const char *country = game_current_country();
    int len = strlen(country);

    assert(game_required_letter() == country[len - 1]);

    printf("PASS: New game initialization\n");
}

// test game ends
static void test_end_game(void) {
    game_new_game();
    game_end();

    assert(game_in_progress() == 0);

    printf("PASS: Ending game\n");
}

// test game doesnt exist
static void test_no_game(void) {
    char accepted_country[MAX_COUNTRY_LEN];

    game_end();

    int result = game_submit_guess("canada", accepted_country, sizeof(accepted_country));

    assert(result == GUESS_NO_GAME);

    printf("PASS: Guess without active game\n");
}

// test wrong spelling
static void test_wrong_letter(void) {
    char accepted_country[MAX_COUNTRY_LEN];

    game_new_game();

    char guess[2];

    if (game_required_letter() == 'a') {
        guess[0] = 'b';
    } else {
        guess[0] = 'a';
    }

    guess[1] = '\0';

    int result = game_submit_guess(guess, accepted_country, sizeof(accepted_country));

    assert(result == GUESS_BAD_LETTER);
    assert(game_round_number() == 1);

    printf("PASS: Wrong starting letter\n");
}

// test fake country
static void test_invalid_country(void) {
    char accepted_country[MAX_COUNTRY_LEN];
    char guess[MAX_COUNTRY_LEN];

    game_new_game();

    guess[0] = game_required_letter();
    strcpy(guess + 1, "notarealcountry");

    int result = game_submit_guess(guess, accepted_country, sizeof(accepted_country));

    assert(result == GUESS_NOT_COUNTRY);
    assert(game_round_number() == 1);

    printf("PASS: Invalid country\n");
}

// test empty input
static void test_empty_guess(void) {
    char accepted_country[MAX_COUNTRY_LEN];

    game_new_game();

    int result = game_submit_guess("", accepted_country, sizeof(accepted_country));

    assert(result == GUESS_NOT_COUNTRY);

    printf("PASS: Empty guess\n");
}

// test countries 
static void test_valid_guess(void) {
    char country[MAX_COUNTRY_LEN];
    char accepted_country[MAX_COUNTRY_LEN];

    game_new_game();

    FILE *fp = fopen("countries.txt", "r");
    assert(fp != NULL);

    int found = 0;

    while (fgets(country, sizeof(country), fp) != NULL) {
        country[strcspn(country, "\r\n")] = '\0';

        if (country[0] == game_required_letter() &&
            strcmp(country, game_current_country()) != 0) {

            int result = game_submit_guess(country, accepted_country, sizeof(accepted_country));

            assert(result == GUESS_OK);
            assert(strcmp(country, accepted_country) == 0);
            assert(game_round_number() == 2);

            found = 1;
            break;
        }
    }

    fclose(fp);

    assert(found);

    printf("PASS: Valid guess\n");
}

int main(void) {
    srand(1); // set seed 

    test_load_countries();
    test_new_game();
    test_end_game();
    test_no_game();
    test_wrong_letter();
    test_invalid_country();
    test_empty_guess();
    test_valid_guess();

    printf("\nAll game tests passed!\n");

    return 0;
}
