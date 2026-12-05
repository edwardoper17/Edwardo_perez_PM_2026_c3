#include "chess.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Basic square helpers                                                */
/* ------------------------------------------------------------------ */

int file_of(int sq) { return sq & 7; }
int rank_of(int sq) { return sq >> 3; }
int square(int file, int rank) { return rank * 8 + file; }

int is_white_piece(char c) { return c >= 'A' && c <= 'Z'; }
int is_black_piece(char c) { return c >= 'a' && c <= 'z'; }
int is_side(char c, char side) {
    if (c == ' ') return 0;
    return side == 'w' ? is_white_piece(c) : is_black_piece(c);
}

/* ------------------------------------------------------------------ */
/* FEN                                                                 */
/* ------------------------------------------------------------------ */

int position_from_fen(Position *p, const char *fen) {
    int i;
    const char *s = fen;
    int rank = 7, file = 0;

    memset(p, 0, sizeof(*p));
    for (i = 0; i < 64; i++) p->board[i] = ' ';
    p->ep = -1;
    p->side = 'w';
    p->fullmove = 1;

    while (*s && *s != ' ') {
        char c = *s++;
        if (c == '/') {
            rank--;
            file = 0;
        } else if (c >= '1' && c <= '8') {
            file += c - '0';
        } else {
            if (rank < 0 || rank > 7 || file < 0 || file > 7) return 0;
            p->board[rank * 8 + file] = c;
            file++;
        }
    }
    while (*s == ' ') s++;
    if (*s == 'w' || *s == 'b') p->side = *s++;
    else return 0;

    while (*s == ' ') s++;
    p->castling = 0;
    while (*s && *s != ' ') {
        if (*s == 'K') p->castling |= 1;
        else if (*s == 'Q') p->castling |= 2;
        else if (*s == 'k') p->castling |= 4;
        else if (*s == 'q') p->castling |= 8;
        s++;
    }

    while (*s == ' ') s++;
    if (*s == '-') {
        p->ep = -1;
        s++;
    } else if (*s >= 'a' && *s <= 'h') {
        int f = *s - 'a';
        s++;
        if (*s >= '1' && *s <= '8') {
            int r = *s - '1';
            s++;
            p->ep = r * 8 + f;
        }
    }

    while (*s == ' ') s++;
    p->halfmove = 0;
    while (*s >= '0' && *s <= '9') {
        p->halfmove = p->halfmove * 10 + (*s - '0');
        s++;
    }

    while (*s == ' ') s++;
    p->fullmove = 1;
    while (*s >= '0' && *s <= '9') {
        p->fullmove = p->fullmove * 10 + (*s - '0');
        s++;
    }
    return 1;
}

void position_start(Position *p) {
    position_from_fen(p,
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
}

/* ------------------------------------------------------------------ */
/* Attack detection                                                    */
/* ------------------------------------------------------------------ */

static const int KNIGHT_OFF[8][2] = {
    {1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}
};
static const int KING_OFF[8][2] = {
    {1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}
};
static const int BISHOP_DIR[4][2] = {
    {1, 1}, {1, -1}, {-1, 1}, {-1, -1}
};
static const int ROOK_DIR[4][2] = {
    {1, 0}, {-1, 0}, {0, 1}, {0, -1}
};

int square_attacked(const Position *p, int sq, char by) {
    int tf = file_of(sq), tr = rank_of(sq);
    int d, df;

    /* Pawns: a `by` pawn attacks diagonally forward. */
    {
        int pdir = (by == 'w') ? 1 : -1;
        for (df = -1; df <= 1; df += 2) {
            int f = tf + df, r = tr - pdir;
            if (f >= 0 && f < 8 && r >= 0 && r < 8) {
                char c = p->board[r * 8 + f];
                if (c == (by == 'w' ? 'P' : 'p')) return 1;
            }
        }
    }

    /* Knights */
    for (d = 0; d < 8; d++) {
        int f = tf + KNIGHT_OFF[d][0], r = tr + KNIGHT_OFF[d][1];
        if (f >= 0 && f < 8 && r >= 0 && r < 8) {
            char c = p->board[r * 8 + f];
            if (c == (by == 'w' ? 'N' : 'n')) return 1;
        }
    }

    /* King */
    for (d = 0; d < 8; d++) {
        int f = tf + KING_OFF[d][0], r = tr + KING_OFF[d][1];
        if (f >= 0 && f < 8 && r >= 0 && r < 8) {
            char c = p->board[r * 8 + f];
            if (c == (by == 'w' ? 'K' : 'k')) return 1;
        }
    }

    /* Bishops / queens */
    for (d = 0; d < 4; d++) {
        int f = tf + BISHOP_DIR[d][0], r = tr + BISHOP_DIR[d][1];
        while (f >= 0 && f < 8 && r >= 0 && r < 8) {
            char c = p->board[r * 8 + f];
            if (c != ' ') {
                if (is_side(c, by) &&
                    (toupper((unsigned char)c) == 'B' ||
                     toupper((unsigned char)c) == 'Q'))
                    return 1;
                break;
            }
            f += BISHOP_DIR[d][0];
            r += BISHOP_DIR[d][1];
        }
    }

    /* Rooks / queens */
    for (d = 0; d < 4; d++) {
        int f = tf + ROOK_DIR[d][0], r = tr + ROOK_DIR[d][1];
        while (f >= 0 && f < 8 && r >= 0 && r < 8) {
            char c = p->board[r * 8 + f];
            if (c != ' ') {
                if (is_side(c, by) &&
                    (toupper((unsigned char)c) == 'R' ||
                     toupper((unsigned char)c) == 'Q'))
                    return 1;
                break;
            }
            f += ROOK_DIR[d][0];
            r += ROOK_DIR[d][1];
        }
    }

    return 0;
}

int in_check(const Position *p, char side) {
    char king = (side == 'w') ? 'K' : 'k';
    int s;
    for (s = 0; s < 64; s++) {
        if (p->board[s] == king)
            return square_attacked(p, s, side == 'w' ? 'b' : 'w');
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* Move generation                                                     */
/* ------------------------------------------------------------------ */

static void add_move(Move *out, int *n, int from, int to, char promo,
                     unsigned char flags) {
    if (*n >= MAX_MOVES) return;
    out[*n].from = from;
    out[*n].to = to;
    out[*n].promo = promo;
    out[*n].flags = flags;
    (*n)++;
}

static void gen_pawn(const Position *p, int from, Move *out, int *n) {
    int f = file_of(from), r = rank_of(from);
    char pc = p->board[from];
    int white = is_white_piece(pc);
    int dir = white ? 1 : -1;
    int start = white ? 1 : 6;
    int promo_rank = white ? 7 : 0;
    char side = white ? 'w' : 'b';
    int df;

    /* Forward pushes */
    if (r + dir >= 0 && r + dir < 8) {
        int to = square(f, r + dir);
        if (p->board[to] == ' ') {
            if (r + dir == promo_rank) {
                add_move(out, n, from, to, 'q', 0);
                add_move(out, n, from, to, 'r', 0);
                add_move(out, n, from, to, 'b', 0);
                add_move(out, n, from, to, 'n', 0);
            } else {
                add_move(out, n, from, to, 0, 0);
                if (r == start) {
                    int to2 = square(f, r + 2 * dir);
                    if (p->board[to2] == ' ')
                        add_move(out, n, from, to2, 0, MF_DOUBLE);
                }
            }
        }
    }

    /* Diagonal captures and en passant */
    for (df = -1; df <= 1; df += 2) {
        int nf = f + df, nr = r + dir;
        int to;
        char cap;
        if (nf < 0 || nf > 7 || nr < 0 || nr > 7) continue;
        to = square(nf, nr);
        cap = p->board[to];
        if (cap != ' ' && !is_side(cap, side)) {
            if (nr == promo_rank) {
                add_move(out, n, from, to, 'q', MF_CAPTURE);
                add_move(out, n, from, to, 'r', MF_CAPTURE);
                add_move(out, n, from, to, 'b', MF_CAPTURE);
                add_move(out, n, from, to, 'n', MF_CAPTURE);
            } else {
                add_move(out, n, from, to, 0, MF_CAPTURE);
            }
        } else if (to == p->ep && cap == ' ') {
            add_move(out, n, from, to, 0, MF_CAPTURE | MF_EP);
        }
    }
}

static void gen_leaper(const Position *p, int from, const int off[][2],
                       int count, Move *out, int *n) {
    int f = file_of(from), r = rank_of(from);
    int i;
    for (i = 0; i < count; i++) {
        int nf = f + off[i][0], nr = r + off[i][1];
        int to;
        char c;
        if (nf < 0 || nf > 7 || nr < 0 || nr > 7) continue;
        to = nr * 8 + nf;
        c = p->board[to];
        if (c != ' ' && is_side(c, p->side)) continue;
        add_move(out, n, from, to, 0, c != ' ' ? MF_CAPTURE : 0);
    }
}

static void gen_slider(const Position *p, int from, const int dirs[][2],
                       int count, Move *out, int *n) {
    int f = file_of(from), r = rank_of(from);
    int d;
    for (d = 0; d < count; d++) {
        int nf = f + dirs[d][0], nr = r + dirs[d][1];
        while (nf >= 0 && nf < 8 && nr >= 0 && nr < 8) {
            int to = nr * 8 + nf;
            char c = p->board[to];
            if (c == ' ') {
                add_move(out, n, from, to, 0, 0);
            } else {
                if (!is_side(c, p->side))
                    add_move(out, n, from, to, 0, MF_CAPTURE);
                break;
            }
            nf += dirs[d][0];
            nr += dirs[d][1];
        }
    }
}

static void gen_castle(const Position *p, int from, Move *out, int *n) {
    char k = p->board[from];
    char opp = is_white_piece(k) ? 'b' : 'w';

    if (is_white_piece(k)) {
        if (from != 4) return;
        if ((p->castling & 1) && p->board[7] == 'R' &&
            p->board[5] == ' ' && p->board[6] == ' ' &&
            !square_attacked(p, 4, opp) &&
            !square_attacked(p, 5, opp) &&
            !square_attacked(p, 6, opp))
            add_move(out, n, 4, 6, 0, MF_CASTLE);
        if ((p->castling & 2) && p->board[0] == 'R' &&
            p->board[1] == ' ' && p->board[2] == ' ' && p->board[3] == ' ' &&
            !square_attacked(p, 4, opp) &&
            !square_attacked(p, 3, opp) &&
            !square_attacked(p, 2, opp))
            add_move(out, n, 4, 2, 0, MF_CASTLE);
    } else {
        if (from != 60) return;
        if ((p->castling & 4) && p->board[63] == 'r' &&
            p->board[61] == ' ' && p->board[62] == ' ' &&
            !square_attacked(p, 60, opp) &&
            !square_attacked(p, 61, opp) &&
            !square_attacked(p, 62, opp))
            add_move(out, n, 60, 62, 0, MF_CASTLE);
        if ((p->castling & 8) && p->board[56] == 'r' &&
            p->board[57] == ' ' && p->board[58] == ' ' && p->board[59] == ' ' &&
            !square_attacked(p, 60, opp) &&
            !square_attacked(p, 59, opp) &&
            !square_attacked(p, 58, opp))
            add_move(out, n, 60, 58, 0, MF_CASTLE);
    }
}

int generate_pseudo(const Position *p, Move *out) {
    int n = 0, s;
    for (s = 0; s < 64; s++) {
        char c = p->board[s];
        if (c == ' ' || !is_side(c, p->side)) continue;
        switch (toupper((unsigned char)c)) {
        case 'P': gen_pawn(p, s, out, &n); break;
        case 'N': gen_leaper(p, s, KNIGHT_OFF, 8, out, &n); break;
        case 'K':
            gen_leaper(p, s, KING_OFF, 8, out, &n);
            gen_castle(p, s, out, &n);
            break;
        case 'B': gen_slider(p, s, BISHOP_DIR, 4, out, &n); break;
        case 'R': gen_slider(p, s, ROOK_DIR, 4, out, &n); break;
        case 'Q':
            gen_slider(p, s, BISHOP_DIR, 4, out, &n);
            gen_slider(p, s, ROOK_DIR, 4, out, &n);
            break;
        }
    }
    return n;
}

int generate_legal(Position *p, Move *out) {
    Move pseudo[MAX_MOVES];
    Move legal[MAX_MOVES];
    int n = generate_pseudo(p, pseudo);
    int m = 0, i;
    char mover = p->side;

    for (i = 0; i < n; i++) {
        Undo u;
        make_move(p, pseudo[i], &u);
        if (!in_check(p, mover))
            legal[m++] = pseudo[i];
        unmake_move(p, pseudo[i], &u);
    }
    if (out) {
        for (i = 0; i < m; i++) out[i] = legal[i];
    }
    return m;
}

/* ------------------------------------------------------------------ */
/* Make / unmake                                                       */
/* ------------------------------------------------------------------ */

void make_move(Position *p, Move m, Undo *u) {
    int from = m.from, to = m.to;
    char piece = p->board[from];
    int white = is_white_piece(piece);

    u->castling = p->castling;
    u->ep = p->ep;
    u->halfmove = p->halfmove;
    u->fullmove = p->fullmove;
    u->flags = m.flags;
    u->captured = 0;
    u->captured_sq = -1;

    if (m.flags & MF_EP) {
        int cap_sq = to + (white ? -8 : 8);
        u->captured = p->board[cap_sq];
        u->captured_sq = cap_sq;
        p->board[cap_sq] = ' ';
    } else if (p->board[to] != ' ') {
        u->captured = p->board[to];
        u->captured_sq = to;
    }

    p->board[to] = piece;
    p->board[from] = ' ';
    if (m.promo) {
        p->board[to] = white ? (char)toupper((unsigned char)m.promo)
                             : (char)tolower((unsigned char)m.promo);
    }

    if (m.flags & MF_CASTLE) {
        if (to > from) {
            int rf = white ? 7 : 63, rt = white ? 5 : 61;
            p->board[rt] = p->board[rf];
            p->board[rf] = ' ';
        } else {
            int rf = white ? 0 : 56, rt = white ? 3 : 59;
            p->board[rt] = p->board[rf];
            p->board[rf] = ' ';
        }
    }

    if (piece == 'K') p->castling &= ~(1 | 2);
    if (piece == 'k') p->castling &= ~(4 | 8);
    if (from == 0 || to == 0) p->castling &= ~2;
    if (from == 7 || to == 7) p->castling &= ~1;
    if (from == 56 || to == 56) p->castling &= ~8;
    if (from == 63 || to == 63) p->castling &= ~4;

    p->ep = -1;
    if (m.flags & MF_DOUBLE)
        p->ep = white ? from + 8 : from - 8;

    if (piece == 'P' || piece == 'p' || u->captured)
        p->halfmove = 0;
    else
        p->halfmove++;

    if (!white) p->fullmove++;
    p->side = white ? 'b' : 'w';
}

void unmake_move(Position *p, Move m, const Undo *u) {
    int from = m.from, to = m.to;
    char piece = p->board[to];
    int white = is_white_piece(piece);

    if (m.promo) {
        piece = white ? 'P' : 'p';
        p->board[to] = piece;
    }
    p->board[from] = piece;
    p->board[to] = ' ';

    if (m.flags & MF_CASTLE) {
        if (to > from) {
            int rf = white ? 7 : 63, rt = white ? 5 : 61;
            p->board[rf] = p->board[rt];
            p->board[rt] = ' ';
        } else {
            int rf = white ? 0 : 56, rt = white ? 3 : 59;
            p->board[rf] = p->board[rt];
            p->board[rt] = ' ';
        }
    }

    if (u->captured_sq >= 0)
        p->board[u->captured_sq] = u->captured;

    p->castling = u->castling;
    p->ep = u->ep;
    p->halfmove = u->halfmove;
    p->fullmove = u->fullmove;
    p->side = white ? 'w' : 'b';
}

/* ------------------------------------------------------------------ */
/* Game status                                                         */
/* ------------------------------------------------------------------ */

int insufficient_material(const Position *p) {
    int knights = 0, bishops = 0, bishop_color = -1, s;
    for (s = 0; s < 64; s++) {
        char c = p->board[s];
        if (c == ' ' || c == 'K' || c == 'k') continue;
        switch (toupper((unsigned char)c)) {
        case 'P':
        case 'R':
        case 'Q':
            return 0;
        case 'N':
            knights++;
            break;
        case 'B': {
            int color = (file_of(s) + rank_of(s)) & 1;
            if (bishop_color < 0) bishop_color = color;
            else if (bishop_color != color) return 0;
            bishops++;
            break;
        }
        }
    }
    if (knights + bishops <= 1) return 1;
    if (knights == 0 && bishops > 0) return 1;
    return 0;
}

int game_status(Position *p) {
    int check = in_check(p, p->side);
    int n = generate_legal(p, NULL);
    if (n == 0) return check ? 2 : 3;
    if (p->halfmove >= 100) return 4;
    if (insufficient_material(p)) return 4;
    return check ? 1 : 0;
}

void move_notation(const Position *before, Move m, char *out) {
    int idx = 0;
    if (m.flags & MF_CASTLE) {
        strcpy(out, m.to > m.from ? "O-O" : "O-O-O");
        return;
    }
    {
        char piece = before->board[m.from];
        if (toupper((unsigned char)piece) != 'P')
            out[idx++] = (char)toupper((unsigned char)piece);
    }
    out[idx++] = (char)('a' + file_of(m.from));
    out[idx++] = (char)('1' + rank_of(m.from));
    out[idx++] = (m.flags & MF_CAPTURE) ? 'x' : '-';
    out[idx++] = (char)('a' + file_of(m.to));
    out[idx++] = (char)('1' + rank_of(m.to));
    if (m.promo) {
        out[idx++] = '=';
        out[idx++] = (char)toupper((unsigned char)m.promo);
    }
    out[idx] = '\0';
}

/* ------------------------------------------------------------------ */
/* Perft                                                               */
/* ------------------------------------------------------------------ */

uint64_t perft(Position *p, int depth) {
    Move list[MAX_MOVES];
    int n, i;
    uint64_t total = 0;
    if (depth == 0) return 1;
    n = generate_legal(p, list);
    if (depth == 1) return (uint64_t)n;
    for (i = 0; i < n; i++) {
        Undo u;
        make_move(p, list[i], &u);
        total += perft(p, depth - 1);
        unmake_move(p, list[i], &u);
    }
    return total;
}

/* ------------------------------------------------------------------ */
/* Simple engine                                                       */
/* ------------------------------------------------------------------ */

static const int PAWN_PST[64] = {
     0,  0,  0,  0,  0,  0,  0,  0,
    50, 50, 50, 50, 50, 50, 50, 50,
    10, 10, 20, 30, 30, 20, 10, 10,
     5,  5, 10, 25, 25, 10,  5,  5,
     0,  0,  0, 20, 20,  0,  0,  0,
     5, -5,-10,  0,  0,-10, -5,  5,
     5, 10, 10,-20,-20, 10, 10,  5,
     0,  0,  0,  0,  0,  0,  0,  0
};
static const int KNIGHT_PST[64] = {
    -50,-40,-30,-30,-30,-30,-40,-50,
    -40,-20,  0,  0,  0,  0,-20,-40,
    -30,  0, 10, 15, 15, 10,  0,-30,
    -30,  5, 15, 20, 20, 15,  5,-30,
    -30,  0, 15, 20, 20, 15,  0,-30,
    -30,  5, 10, 15, 15, 10,  5,-30,
    -40,-20,  0,  5,  5,  0,-20,-40,
    -50,-40,-30,-30,-30,-30,-40,-50
};
static const int BISHOP_PST[64] = {
    -20,-10,-10,-10,-10,-10,-10,-20,
    -10,  0,  0,  0,  0,  0,  0,-10,
    -10,  0,  5, 10, 10,  5,  0,-10,
    -10,  5,  5, 10, 10,  5,  5,-10,
    -10,  0, 10, 10, 10, 10,  0,-10,
    -10, 10, 10, 10, 10, 10, 10,-10,
    -10,  5,  0,  0,  0,  0,  5,-10,
    -20,-10,-10,-10,-10,-10,-10,-20
};
static const int ROOK_PST[64] = {
      0,  0,  0,  0,  0,  0,  0,  0,
      5, 10, 10, 10, 10, 10, 10,  5,
     -5,  0,  0,  0,  0,  0,  0, -5,
     -5,  0,  0,  0,  0,  0,  0, -5,
     -5,  0,  0,  0,  0,  0,  0, -5,
     -5,  0,  0,  0,  0,  0,  0, -5,
     -5,  0,  0,  0,  0,  0,  0, -5,
      0,  0,  0,  5,  5,  0,  0,  0
};
static const int QUEEN_PST[64] = {
    -20,-10,-10, -5, -5,-10,-10,-20,
    -10,  0,  0,  0,  0,  0,  0,-10,
    -10,  0,  5,  5,  5,  5,  0,-10,
     -5,  0,  5,  5,  5,  5,  0, -5,
      0,  0,  5,  5,  5,  5,  0, -5,
    -10,  5,  5,  5,  5,  5,  0,-10,
    -10,  0,  5,  0,  0,  0,  0,-10,
    -20,-10,-10, -5, -5,-10,-10,-20
};
static const int KING_PST[64] = {
    -30,-40,-40,-50,-50,-40,-40,-30,
    -30,-40,-40,-50,-50,-40,-40,-30,
    -30,-40,-40,-50,-50,-40,-40,-30,
    -30,-40,-40,-50,-50,-40,-40,-30,
    -20,-30,-30,-40,-40,-30,-30,-20,
    -10,-20,-20,-20,-20,-20,-20,-10,
     20, 20,  0,  0,  0,  0, 20, 20,
     20, 30, 10,  0,  0, 10, 30, 20
};

static int base_value(char t) {
    switch (t) {
    case 'P': return 100;
    case 'N': return 320;
    case 'B': return 330;
    case 'R': return 500;
    case 'Q': return 900;
    case 'K': return 20000;
    }
    return 0;
}

static int evaluate(const Position *p) {
    int score = 0, s;
    for (s = 0; s < 64; s++) {
        char c = p->board[s];
        int white, t, idx, pst = 0, v;
        if (c == ' ') continue;
        white = is_white_piece(c);
        t = (char)toupper((unsigned char)c);
        v = base_value((char)t);
        idx = white ? (7 - rank_of(s)) * 8 + file_of(s)
                    : rank_of(s) * 8 + file_of(s);
        switch (t) {
        case 'P': pst = PAWN_PST[idx]; break;
        case 'N': pst = KNIGHT_PST[idx]; break;
        case 'B': pst = BISHOP_PST[idx]; break;
        case 'R': pst = ROOK_PST[idx]; break;
        case 'Q': pst = QUEEN_PST[idx]; break;
        case 'K': pst = KING_PST[idx]; break;
        }
        score += white ? (v + pst) : -(v + pst);
    }
    return score;
}

static int move_order_score(const Position *p, Move m) {
    int sc = 0;
    char mover = p->board[m.from];
    if (m.flags & MF_CAPTURE) {
        char cap;
        if (m.flags & MF_EP)
            cap = is_white_piece(mover) ? 'p' : 'P';
        else
            cap = p->board[m.to];
        sc += 10 * base_value((char)toupper((unsigned char)cap));
        sc -= base_value((char)toupper((unsigned char)mover)) / 10;
    }
    if (m.promo) sc += 800;
    return sc;
}

static void order_moves(const Position *p, Move *list, int n) {
    int i, j;
    for (i = 1; i < n; i++) {
        Move key = list[i];
        int key_score = move_order_score(p, key);
        j = i - 1;
        while (j >= 0 && move_order_score(p, list[j]) < key_score) {
            list[j + 1] = list[j];
            j--;
        }
        list[j + 1] = key;
    }
}

#define MATE 30000

static int negamax(Position *p, int depth, int alpha, int beta) {
    Move list[MAX_MOVES];
    int n, i, best = -32000;
    n = generate_legal(p, list);
    if (n == 0)
        return in_check(p, p->side) ? -MATE : 0;
    if (depth == 0)
        return (p->side == 'w' ? 1 : -1) * evaluate(p);

    order_moves(p, list, n);
    for (i = 0; i < n; i++) {
        Undo u;
        int sc;
        make_move(p, list[i], &u);
        sc = -negamax(p, depth - 1, -beta, -alpha);
        unmake_move(p, list[i], &u);
        if (sc > best) best = sc;
        if (best > alpha) alpha = best;
        if (alpha >= beta) break;
    }
    return best;
}

Move ai_best_move(Position *p, int depth) {
    Move list[MAX_MOVES];
    int scores[MAX_MOVES];
    int n = generate_legal(p, list);
    int i, best = -32000, chosen = 0;

    if (n == 0) {
        Move none;
        none.from = none.to = 0;
        none.promo = 0;
        none.flags = 0;
        return none;
    }

    order_moves(p, list, n);
    for (i = 0; i < n; i++) {
        Undo u;
        make_move(p, list[i], &u);
        scores[i] = -negamax(p, depth - 1, -32000, 32000);
        unmake_move(p, list[i], &u);
        if (scores[i] > best) best = scores[i];
    }

    /* Pick randomly among moves that are nearly as good. */
    {
        int candidates[MAX_MOVES];
        int nc = 0;
        for (i = 0; i < n; i++) {
            if (scores[i] >= best - 10)
                candidates[nc++] = i;
        }
        if (nc > 0) chosen = candidates[rand() % nc];
    }
    return list[chosen];
}

/* ------------------------------------------------------------------ */
/* Self test                                                           */
/* ------------------------------------------------------------------ */

static int check_perft(const char *name, const char *fen, int depth,
                       uint64_t expected) {
    Position p;
    uint64_t got;
    int ok;
    if (!position_from_fen(&p, fen)) {
        printf("%-10s depth %d: FEN INVALIDO\n", name, depth);
        return 1;
    }
    got = perft(&p, depth);
    ok = (got == expected);
    printf("%-10s depth %d: %-8llu esperado %-8llu %s\n",
           name, depth,
           (unsigned long long)got, (unsigned long long)expected,
           ok ? "OK" : "FALLO");
    return ok ? 0 : 1;
}

static int check_status(const char *name, const char *fen, int expected) {
    Position p;
    int st;
    if (!position_from_fen(&p, fen)) {
        printf("%-12s FEN INVALIDO\n", name);
        return 1;
    }
    st = game_status(&p);
    printf("%-12s estado %d esperado %d %s\n", name, st, expected,
           st == expected ? "OK" : "FALLO");
    return st == expected ? 0 : 1;
}

static int check_ai(void) {
    Position p;
    Move m, legal[MAX_MOVES];
    int n, i, ok = 0;
    position_start(&p);
    m = ai_best_move(&p, 2);
    n = generate_legal(&p, legal);
    for (i = 0; i < n; i++) {
        if (legal[i].from == m.from && legal[i].to == m.to &&
            legal[i].promo == m.promo) {
            ok = 1;
            break;
        }
    }
    printf("%-12s movimiento legal %s\n", "ia", ok ? "OK" : "FALLO");
    return ok ? 0 : 1;
}

int chess_selftest(void) {
    int fails = 0;
    const char *start =
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
    const char *kiwipete =
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1";
    const char *pos3 =
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1";
    const char *pos4 =
        "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1";
    const char *pos5 =
        "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8";

    fails += check_perft("inicial", start, 1, 20);
    fails += check_perft("inicial", start, 2, 400);
    fails += check_perft("inicial", start, 3, 8902);
    fails += check_perft("inicial", start, 4, 197281);
    fails += check_perft("kiwipete", kiwipete, 1, 48);
    fails += check_perft("kiwipete", kiwipete, 2, 2039);
    fails += check_perft("kiwipete", kiwipete, 3, 97862);
    fails += check_perft("pos3", pos3, 1, 14);
    fails += check_perft("pos3", pos3, 2, 191);
    fails += check_perft("pos3", pos3, 3, 2812);
    fails += check_perft("pos4", pos4, 1, 6);
    fails += check_perft("pos4", pos4, 2, 264);
    fails += check_perft("pos4", pos4, 3, 9467);
    fails += check_perft("pos5", pos5, 1, 44);
    fails += check_perft("pos5", pos5, 2, 1486);
    fails += check_perft("pos5", pos5, 3, 62379);

    fails += check_status("inicio", start, 0);
    fails += check_status("mate-loco",
        "rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3", 2);
    fails += check_status("ahogado",
        "7k/5Q2/6K1/8/8/8/8/8 b - - 0 1", 3);
    fails += check_status("material",
        "8/8/8/4k3/8/8/8/4K2B w - - 0 1", 4);

    fails += check_ai();

    if (fails == 0)
        printf("\nTodos los tests pasaron.\n");
    else
        printf("\n%d test(s) fallaron.\n", fails);
    return fails ? 1 : 0;
}
