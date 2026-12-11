// drafted with help from chatgpt (the function structure, and what to code in each function)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netdb.h>

#include "protocol.h"
#include "net_util.h"
#include "socket.h"

int has_name = 0; 
int waiting_for_name = 0;
int running = 1;

char server_buf[MAX_LINE + 1];
int server_buf_len = 0;

// display scoreboard 
 void show_scores(const char *scores){
    printf("\nScores:\n");
    while (*scores != '\0') {
        if (*scores == ',') {
            printf("\n");
        } else if (*scores == ':') {
            printf(": ");
        } else {
            putchar(*scores);
        }
        scores++;
    }
    printf("\n");
}

// message from server
 void show_server_line(const char *line){
    char cmd[MAX_LINE];
    const char *arg;

    // split message
    if(parse_line(line, cmd, sizeof(cmd), &arg) == -1){
        return; 
    }
    
    // server said name req, ok or bad
    if (strcmp(cmd, "NAMEREQ") == 0) {
        waiting_for_name = 1;
        printf("Enter username: ");
    } else if (strcmp(cmd, "NAMEOK") == 0) {
        has_name = 1;
        waiting_for_name = 0;
        printf("Welcome, %s!\n", arg);
    } else if (strcmp(cmd, "NAMEBAD") == 0) {
        has_name = 0; // no name
        waiting_for_name = 1; // still waiting
        if (strcmp(arg, "TAKEN") == 0) { 
            printf("Username already taken.\n");
        } else {
            printf("Invalid username.\n");
        }
        printf("Enter another username: ");
    } else if (strcmp(cmd, "JOIN") == 0) { // server accepted name +  player reg
        printf("%s joined the game.\n", arg);

    } else if (strcmp(cmd, "LEAVE") == 0) { // player disconnect
        printf("%s left the game.\n", arg);

    } else if (strcmp(cmd, "WAITING") == 0) { // not enough people
        printf("Waiting for %s more player(s).\n", arg);
    } else if (strcmp(cmd, "ROUND") == 0) { // game start
        int round;
        char letter;
        char country[MAX_LINE];
        // server send propper message for round
        if (sscanf(arg, "%d %c %255[^\n]", &round, &letter, country) == 3) {
            printf("\nRound %d\n", round);
            printf("Current country: %s\n", country);
            printf("Name a country starting with %c:\n", letter);
        }
    } else if (strcmp(cmd, "WRONG") == 0) { // cases for unaccepted answer
        if (strcmp(arg, "LETTER") == 0) {
            printf("Wrong starting letter.\n");
        } else if (strcmp(arg, "NOTCOUNTRY") == 0) {
            printf("Invalid country.\n");
        } else if (strcmp(arg, "USED") == 0) {
            printf("Country already used.\n");
        } else if (strcmp(arg, "NOGAME") == 0) { 
            printf("No active game.\n");
        } else {
            printf("Incorrect guess: %s\n", arg);
        }
    } else if (strcmp(cmd, "WINNER") == 0) { // someone got to 3
        char username[MAX_NAME + 1];
        char country[MAX_LINE];

        if (sscanf(arg, "%15s %255[^\n]", username, country) == 2) {
            printf("%s wins the round with %s!\n", username, country);
        }

    } else if (strcmp(cmd, "SCORES") == 0) { // print score
        show_scores(arg);

    } else if (strcmp(cmd, "GAMEOVER") == 0) { // end game 
        printf("\nGame over! %s wins!\n", arg);
    } else if (strcmp(cmd, "ERR") == 0) { // err check
        printf("Server error: %s\n", arg);

    } else { // check again
        printf("Server: %s\n", line);
    }

    fflush(stdout); // clean out the cursor 
}

// read server data and line extraction
void handle_server_data(int sockfd) {
    // call buf_fill from net_util.c 
    int result = buf_fill(sockfd, server_buf, &server_buf_len);

    if (result == 0) {
        printf("\nServer closed the connection.\n");
        running = 0;
        return;
    }
    if (result == -2) {
        fprintf(stderr, "Server message too long.\n");
        running = 0;
        return;
    }
    if (result < 0) {
        perror("read");
        running = 0;
        return;
    }
    char line[MAX_LINE + 1];
    while (buf_extract_line(server_buf, &server_buf_len, line, sizeof(line)) == 1) {
        show_server_line(line);
    }
}

// read user input and sends to server
void handle_user_line(int sockfd) {
    char input[MAX_LINE + 1];
    char message[MAX_LINE + 1];

    if (fgets(input, sizeof(input), stdin) == NULL) {
        send_line(sockfd, "QUIT");
        running = 0;
        return;
    }
    // Reject input that did not fit in the buffer
    if (strchr(input, '\n') == NULL && !feof(stdin)) {
        int c;
        while ((c = getchar()) != '\n' && c != EOF) {
            // discard leftover characters from stdin one by one until '\n' or EOF,
            // so the rest of the line isn't read as a new guess next time
        }
        printf("Input too long.\n");
        return;
    }
    input[strcspn(input, "\r\n")] = '\0';
    // check if user type quit 
    if (strcmp(input, "/quit") == 0) {
        send_line(sockfd, "QUIT");
        running = 0;
        return;
    }
    // to make sure user has username
    if (!has_name) {
        if (!waiting_for_name) {
            printf("Waiting for server response.\n");
            return;
        }
        if (!valid_username(input)) {
            printf("Invalid username. Try again: ");
            fflush(stdout);
            return;
        }
        snprintf(message, sizeof(message), "NAME %.*s", MAX_NAME, input);
        waiting_for_name = 0;
    // if they have name then its a guess in a game
    } else {
        if (strlen(input) + strlen("GUESS ") >= MAX_LINE) {
            printf("Guess too long.\n");
            return;
        }

        snprintf(message, sizeof(message), "GUESS %.*s", (int)(MAX_LINE - strlen("GUESS ") - 1), input);
    }
    // send meesage back with socket
    if (send_line(sockfd, message) == -1) {
        fprintf(stderr, "Could not send message.\n");
        running = 0;
    }
}

int main(int argc, char **argv) {
    if (argc < 2 || argc > 3) {
        fprintf(stderr, "Usage: %s hostname [port]\n", argv[0]);
        return 1;
    }

    signal(SIGPIPE, SIG_IGN);

    // Avoid buffered stdin hiding input from select().
    setvbuf(stdin, NULL, _IONBF, 0);

    // char default_port[32];
    // sprintf(default_port, "%d", PORT);

    // const char *port = default_port;

    int port = PORT;
    if (argc == 3) {
        port = atoi(argv[2]);
    }

    int sockfd = connect_to_server(port, argv[1]);
    if (sockfd == -1) {
        return 1;
    }

    if (sockfd >= FD_SETSIZE) {
        fprintf(stderr, "Socket descriptor too large.\n");
        close(sockfd);
        return 1;
    }

    printf("Connected to country chain server.\n");
    printf("Type /quit to leave.\n");

    while (running) {
        fd_set readfds;

        FD_ZERO(&readfds);
        FD_SET(STDIN_FILENO, &readfds);
        FD_SET(sockfd, &readfds);

        int maxfd = sockfd;

        if (STDIN_FILENO > maxfd) {
            maxfd = STDIN_FILENO;
        }

        int result = select(maxfd + 1, &readfds, NULL, NULL, NULL);

        if (result == -1) {
            if (errno == EINTR) {
                continue;
            }

            perror("select");
            break;
        }

        // Process server updates first.
        if (FD_ISSET(sockfd, &readfds)) {
            handle_server_data(sockfd);
        }

        if (running &&
            FD_ISSET(STDIN_FILENO, &readfds)) {
            handle_user_line(sockfd);
        }
    }
    close(sockfd);
    return 0;
}
