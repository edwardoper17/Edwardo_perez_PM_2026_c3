#ifndef CHESS_H
#define CHESS_H

#include <stdint.h>

#define MAX_MOVES 256

/* Move flags */
enum {
    MF_NONE    = 0,
    MF_CAPTURE = 1,
    MF_EP      = 2,
    MF_CASTLE  = 4,
    MF_DOUBLE  = 8
};

typedef struct {
    int from;
    int to;
    char promo;            /* 0, 'q', 'r', 'b', 'n' */
    unsigned char flags;
} Move;

typedef struct {
    char board[64];        /* a1 = 0 ... h8 = 63; uppercase = white */
    char side;             /* 'w' or 'b' */
    int castling;          /* 1=WK 2=WQ 4=BK 8=BQ */
    int ep;                /* en-passant target square or -1 */
    int halfmove;
    int fullmove;
} Position;

typedef struct {
    int castling;
    int ep;
    int halfmove;
    int fullmove;
    int captured_sq;
    char captured;
    unsigned char flags;
} Undo;

void position_start(Position *p);
int  position_from_fen(Position *p, const char *fen);

int  file_of(int sq);
int  rank_of(int sq);
int  square(int file, int rank);

int  is_white_piece(char c);
int  is_black_piece(char c);
int  is_side(char c, char side);

int  in_check(const Position *p, char side);
int  square_attacked(const Position *p, int sq, char by);

int  generate_pseudo(const Position *p, Move *out);
int  generate_legal(Position *p, Move *out);

void make_move(Position *p, Move m, Undo *u);
void unmake_move(Position *p, Move m, const Undo *u);

/* 0 = playing, 1 = check, 2 = checkmate, 3 = stalemate, 4 = draw */
int  game_status(Position *p);
int  insufficient_material(const Position *p);

void move_notation(const Position *before, Move m, char *out);

uint64_t perft(Position *p, int depth);

/* Simple engine (material + piece-square tables, alpha-beta). */
Move ai_best_move(Position *p, int depth);

/* Runs perft self-tests and prints results. Returns 0 if all pass. */
int  chess_selftest(void);

#endif
