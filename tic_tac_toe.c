/*
 * Tic-Tac-Toe for Solaris
 *
 * Compilation on Solaris:
 *   gcc -std=c99 -D_POSIX_C_SOURCE=200809L -o tic_tac_toe tic_tac_toe.c
 *   or
 *   cc -std=c99 -D_POSIX_C_SOURCE=200809L -o tic_tac_toe tic_tac_toe.c
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <sys/types.h>
#include <sys/wait.h>

// Global variables
char board[3][3];
pid_t child_pid;
volatile sig_atomic_t child_response = 0; // 0: none, 1: X, 2: O
volatile sig_atomic_t game_over_signal = 0;

// Function prototypes
void init_board();
void print_board();
int check_win(); // Returns 1 if win, 0 if draw, -1 if continue
void parent_process();
void child_process();
void handle_parent_signal(int sig);
void handle_child_signal(int sig);
int get_random_empty_spot(int *row, int *col);

void init_board() {
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            board[i][j] = ' ';
        }
    }
}

void print_board() {
    printf("\n");
    for (int i = 0; i < 3; i++) {
        printf(" %c | %c | %c \n", board[i][0], board[i][1], board[i][2]);
        if (i < 2) printf("---|---|---\n");
    }
    printf("\n");
}

// Returns 1 if someone won, 0 if draw, -1 if game continues
int check_win() {
    // Check rows and cols
    for (int i = 0; i < 3; i++) {
        if (board[i][0] != ' ' && board[i][0] == board[i][1] && board[i][1] == board[i][2]) return 1;
        if (board[0][i] != ' ' && board[0][i] == board[1][i] && board[1][i] == board[2][i]) return 1;
    }
    // Check diagonals36
    if (board[0][0] != ' ' && board[0][0] == board[1][1] && board[1][1] == board[2][2]) return 1;
    if (board[0][2] != ' ' && board[0][2] == board[1][1] && board[1][1] == board[2][0]) return 1;

    // Check draw
    int empty = 0;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            if (board[i][j] == ' ') empty++;
        }
    }
    if (empty == 0) return 0;

    return -1;
}

void handle_parent_signal(int sig) {
    if (sig == SIGUSR1) {
        child_response = 1; // Child wants X
    } else if (sig == SIGUSR2) {
        child_response = 2; // Child wants O
    }
}

void handle_child_signal(int sig) {
    if (sig == SIGUSR1) {
        // Request move
    } else if (sig == SIGUSR2) {
        game_over_signal = 1;
    }
}

int get_random_empty_spot(int *row, int *col) {
    int empty_spots[9][2];
    int count = 0;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            if (board[i][j] == ' ') {
                empty_spots[count][0] = i;
                empty_spots[count][1] = j;
                count++;
            }
        }
    }
    if (count == 0) return 0;
    
    int r = rand() % count;
    *row = empty_spots[r][0];
    *col = empty_spots[r][1];
    return 1;
}

void parent_process() {
    struct sigaction sa;
    sa.sa_handler = handle_parent_signal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGUSR1, &sa, NULL);
    sigaction(SIGUSR2, &sa, NULL);

    srand(time(NULL));
    init_board();

    printf("Parent: Game Started!\n");
    print_board();

    while (1) {
        // --- Parent's Turn ---
        int row, col;
        while (1) {
            printf("Enter your move (row col, 0-2): ");
            if (scanf("%d %d", &row, &col) != 2) {
                while (getchar() != '\n'); // Clear buffer
                printf("Invalid input. Try again.\n");
                continue;
            }
            if (row < 0 || row > 2 || col < 0 || col > 2) {
                printf("Coordinates out of bounds (0-2). Try again.\n");
                continue;
            }
            if (board[row][col] != ' ') {
                printf("Spot taken. Try again.\n");
                continue;
            }
            break;
        }

        time_t t = time(NULL);
        char symbol = (t % 2 == 0) ? 'X' : 'O';
        board[row][col] = symbol;
        printf("Parent placed %c at (%d, %d)\n", symbol, row, col);
        print_board();

        int result = check_win();
        if (result != -1) {
            printf("Parent: Game Over! %s\n", result == 1 ? "Winner declared!" : "Draw!");
            kill(child_pid, SIGUSR2); // Tell child game over
            wait(NULL);
            exit(0);
        }

        // --- Child's Turn ---
        printf("Parent: Requesting Child's move...\n");
        kill(child_pid, SIGUSR1);
        
        // Wait for response
        pause(); 
        
        char child_symbol = (child_response == 1) ? 'X' : 'O';
        printf("Parent: Child wants to place %c\n", child_symbol);

        if (!get_random_empty_spot(&row, &col)) {
             // This case might happen if board filled up exactly before child move? 
             // But check_win should catch it.
             break; 
        }
        
        board[row][col] = child_symbol;
        printf("Parent placed Child's %c at (%d, %d)\n", child_symbol, row, col);
        print_board();

        result = check_win();
        if (result != -1) {
            printf("Parent: Game Over! %s\n", result == 1 ? "Winner declared!" : "Draw!");
            kill(child_pid, SIGUSR2);
            wait(NULL);
            exit(0);
        }
    }
}

void child_process() {
    struct sigaction sa;
    sa.sa_handler = handle_child_signal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGUSR1, &sa, NULL);
    sigaction(SIGUSR2, &sa, NULL);

    srand(time(NULL) ^ getpid()); // Different seed

    while (1) {
        pause(); // Wait for signal

        if (game_over_signal) {
            printf("Child: Game Over signal received. Terminating.\n");
            exit(0);
        }

        // If we are here, it must be SIGUSR1 (request move)
        // Note: In standard pause(), it returns after signal handler. 
        // We need to check if we should move.
        
        // Since we only have one other signal (SIGUSR2 for game over), 
        // and we check game_over_signal, we can assume this is a move request.
        
        printf("Child: Deciding move...\n");
        time_t t = time(NULL);
        if (t % 2 == 0) {
            kill(getppid(), SIGUSR1); // Send X
        } else {
            kill(getppid(), SIGUSR2); // Send O
        }
    }
}

int main() {
    child_pid = fork();

    if (child_pid < 0) {
        perror("Fork failed");
        exit(1);
    }

    if (child_pid == 0) {
        child_process();
    } else {
        parent_process();
    }

    return 0;
}
