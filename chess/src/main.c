#include <ctype.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#include <conio.h>
#endif

#define MAX_MOVES 256
#define MAX_HISTORY 2048
#define MATE 100000
#define INF 1000000
#define SEARCH_DEPTH 3

#define KEY_UP 1001
#define KEY_DOWN 1002
#define KEY_LEFT 1003
#define KEY_RIGHT 1004
#define KEY_RESIZE 1005
#define KEY_ENTER 1006

static int COLS = 80;
static int LINES = 25;
static int g_term_ready;

static void term_update_size(void)
{
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &csbi)) {
        COLS = csbi.srWindow.Right - csbi.srWindow.Left + 1;
        LINES = csbi.srWindow.Bottom - csbi.srWindow.Top + 1;
    }
}

static void term_init(void)
{
    term_update_size();
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_CURSOR_INFO ci;
    if (GetConsoleCursorInfo(out, &ci)) {
        ci.bVisible = FALSE;
        SetConsoleCursorInfo(out, &ci);
    }
    g_term_ready = 1;
}

static void term_shutdown(void)
{
    if (!g_term_ready)
        return;
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_CURSOR_INFO ci;
    if (GetConsoleCursorInfo(out, &ci)) {
        ci.bVisible = TRUE;
        SetConsoleCursorInfo(out, &ci);
    }
    printf("\x1b[0m\x1b[2J\x1b[H");
    fflush(stdout);
    g_term_ready = 0;
}

static void term_sleep(int ms)
{
    Sleep((DWORD)ms);
}

static int term_getch(void)
{
    term_update_size();
    int c = _getch();
    if (c == 0 || c == 224) {
        int k = _getch();
        switch (k) {
        case 72: return KEY_UP;
        case 80: return KEY_DOWN;
        case 75: return KEY_LEFT;
        case 77: return KEY_RIGHT;
        default: return 0;
        }
    }
    return c;
}

enum { WHITE = 0, BLACK = 1 };
enum { EMPTY = 0, PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING };

enum {
    MF_CAPTURE = 1,
    MF_EP = 2,
    MF_CASTLE_K = 4,
    MF_CASTLE_Q = 8,
    MF_DOUBLE = 16
};

enum {
    CASTLE_WK = 1,
    CASTLE_WQ = 2,
    CASTLE_BK = 4,
    CASTLE_BQ = 8
};

enum {
    ST_PLAYING,
    ST_CHECK,
    ST_CHECKMATE,
    ST_STALEMATE,
    ST_DRAW_50,
    ST_DRAW_MATERIAL,
    ST_DRAW_REPETITION
};

typedef struct {
    int r, g, b;
} RGB;

typedef struct {
    signed char type;
    signed char color;
} Piece;

typedef struct {
    Piece b[64];
    int turn;
    int castling;
    int ep;
    int halfmove;
    int fullmove;
    int king[2];
    int captured[2][7];
} Position;

typedef struct {
    int from, to, promo, flags;
} Move;

typedef struct {
    Position prev;
    Move mv;
    char san[16];
} HistEntry;

typedef struct {
    Position pos;
    HistEntry hist[MAX_HISTORY];
    int hcount;
    uint64_t keys[MAX_HISTORY + 1];
    int kcount;
    Move last;
    int has_last;
    int status;
    int game_over;
    int winner;
    int thinking;
    int cpu_enabled;
    int human_color;
    int flip;
} Game;

typedef struct {
    int cursor_dr, cursor_dc;
    int selected;
    unsigned char target[64];
    unsigned char capture[64];
    int promo_pending;
    int promo_from, promo_to;
    Move promo_moves[4];
    int promo_count;
    int dirty;
} UI;

typedef struct {
    char *s;
    size_t len, cap;
} Buf;

typedef struct {
    Buf *b;
    int inner;
    int col;
} PanelRow;

static const RGB C_SCREEN = {10, 15, 22};
static const RGB C_FRAME = {196, 160, 80};
static const RGB C_TITLE = {242, 193, 78};
static const RGB C_SUB = {159, 179, 200};
static const RGB C_FOOT = {143, 161, 179};
static const RGB C_PANEL_BG = {22, 33, 46};
static const RGB C_PANEL_BORDER = {201, 162, 39};
static const RGB C_PANEL_TEXT = {230, 233, 239};
static const RGB C_PANEL_DIM = {143, 161, 179};
static const RGB C_ACCENT = {242, 193, 78};
static const RGB C_WHITE_TXT = {255, 248, 225};
static const RGB C_BLACK_TXT = {176, 190, 197};
static const RGB C_LIGHT_SQ = {233, 214, 176};
static const RGB C_DARK_SQ = {196, 154, 108};
static const RGB C_PIECE = {43, 26, 14};
static const RGB C_SEL_BG = {111, 207, 151};
static const RGB C_CURSOR_BG = {100, 181, 246};
static const RGB C_TARGET_LIGHT = {214, 236, 192};
static const RGB C_TARGET_DARK = {165, 214, 167};
static const RGB C_CAPTURE_BG = {244, 162, 140};
static const RGB C_LAST_LIGHT = {240, 224, 150};
static const RGB C_LAST_DARK = {201, 178, 94};
static const RGB C_CHECK_BG = {198, 40, 40};
static const RGB C_CHECK_FG = {255, 243, 224};
static const RGB C_DOT_GREEN = {27, 94, 32};
static const RGB C_DOT_RED = {183, 28, 28};
static const RGB C_DOT_LIGHT_GREEN = {185, 246, 202};
static const RGB C_DOT_LIGHT_RED = {255, 205, 210};
static const RGB C_RED_STATUS = {255, 138, 101};

static const char *const GLYPH_UNICODE[2][7] = {
    {"", "♙", "♘", "♗", "♖", "♕", "♔"},
    {"", "♟", "♞", "♝", "♜", "♛", "♚"}
};

static const char *const GLYPH_ASCII[2][7] = {
    {"", "P", "N", "B", "R", "Q", "K"},
    {"", "p", "n", "b", "r", "q", "k"}
};

static const int PIECE_VALUE[7] = {0, 100, 320, 330, 500, 900, 0};

static int unicode_pieces = 1;

static const int PST_PAWN[64] = {
     0,  0,  0,  0,  0,  0,  0,  0,
    50, 50, 50, 50, 50, 50, 50, 50,
    10, 10, 20, 30, 30, 20, 10, 10,
     5,  5, 10, 25, 25, 10,  5,  5,
     0,  0,  0, 20, 20,  0,  0,  0,
     5, -5,-10,  0,  0,-10, -5,  5,
     5, 10, 10,-20,-20, 10, 10,  5,
     0,  0,  0,  0,  0,  0,  0,  0
};

static const int PST_KNIGHT[64] = {
   -50,-40,-30,-30,-30,-30,-40,-50,
   -40,-20,  0,  0,  0,  0,-20,-40,
   -30,  0, 10, 15, 15, 10,  0,-30,
   -30,  5, 15, 20, 20, 15,  5,-30,
   -30,  0, 15, 20, 20, 15,  0,-30,
   -30,  5, 10, 15, 15, 10,  5,-30,
   -40,-20,  0,  5,  5,  0,-20,-40,
   -50,-40,-30,-30,-30,-30,-40,-50
};

static const int PST_BISHOP[64] = {
   -20,-10,-10,-10,-10,-10,-10,-20,
   -10,  0,  0,  0,  0,  0,  0,-10,
   -10,  0,  5, 10, 10,  5,  0,-10,
   -10,  5,  5, 10, 10,  5,  5,-10,
   -10,  0, 10, 10, 10, 10,  0,-10,
   -10, 10, 10, 10, 10, 10, 10,-10,
   -10,  5,  0,  0,  0,  0,  5,-10,
   -20,-10,-10,-10,-10,-10,-10,-20
};

static const int PST_ROOK[64] = {
     0,  0,  0,  0,  0,  0,  0,  0,
     5, 10, 10, 10, 10, 10, 10,  5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
     0,  0,  0,  5,  5,  0,  0,  0
};

static const int PST_QUEEN[64] = {
   -20,-10,-10, -5, -5,-10,-10,-20,
   -10,  0,  0,  0,  0,  0,  0,-10,
   -10,  0,  5,  5,  5,  5,  0,-10,
    -5,  0,  5,  5,  5,  5,  0, -5,
     0,  0,  5,  5,  5,  5,  0, -5,
   -10,  5,  5,  5,  5,  5,  0,-10,
   -10,  0,  5,  0,  0,  0,  0,-10,
   -20,-10,-10, -5, -5,-10,-10,-20
};

static const int PST_KING_MID[64] = {
   -30,-40,-40,-50,-50,-40,-40,-30,
   -30,-40,-40,-50,-50,-40,-40,-30,
   -30,-40,-40,-50,-50,-40,-40,-30,
   -30,-40,-40,-50,-50,-40,-40,-30,
   -20,-30,-30,-40,-40,-30,-30,-20,
   -10,-20,-20,-20,-20,-20,-20,-10,
    20, 20,  0,  0,  0,  0, 20, 20,
    20, 30, 10,  0,  0, 10, 30, 20
};

static const int PST_KING_END[64] = {
   -50,-40,-30,-20,-20,-30,-40,-50,
   -30,-20,-10,  0,  0,-10,-20,-30,
   -30,-10, 20, 30, 30, 20,-10,-30,
   -30,-10, 30, 40, 40, 30,-10,-30,
   -30,-10, 30, 40, 40, 30,-10,-30,
   -30,-10, 20, 30, 30, 20,-10,-30,
   -30,-30,  0,  0,  0,  0,-30,-30,
   -50,-30,-30,-30,-30,-30,-30,-50
};

static const int DIR_ROOK[4][2] = {{1,0},{-1,0},{0,1},{0,-1}};
static const int DIR_BISHOP[4][2] = {{1,1},{1,-1},{-1,1},{-1,-1}};

static int imax(int a, int b) { return a > b ? a : b; }

static int row_of(int s) { return s >> 3; }
static int col_of(int s) { return s & 7; }
static int sq(int r, int c) { return r * 8 + c; }
static int on_board(int r, int c) { return r >= 0 && r < 8 && c >= 0 && c < 8; }

static int u8width(const char *s)
{
    int w = 0;
    while (*s) {
        if (((unsigned char)*s & 0xC0) != 0x80)
            w++;
        s++;
    }
    return w;
}

static void copy_width(char *dst, size_t cap, const char *src, int maxw)
{
    size_t n = 0;
    int w = 0;
    while (*src && w < maxw) {
        unsigned char c = (unsigned char)*src;
        size_t step = 1;
        if ((c & 0x80) == 0)
            step = 1;
        else if ((c & 0xE0) == 0xC0)
            step = 2;
        else if ((c & 0xF0) == 0xE0)
            step = 3;
        else if ((c & 0xF8) == 0xF0)
            step = 4;
        if (n + step + 1 > cap)
            break;
        memcpy(dst + n, src, step);
        n += step;
        src += step;
        w++;
    }
    dst[n] = 0;
}

static void buf_reserve(Buf *b, size_t extra)
{
    if (b->len + extra + 1 <= b->cap)
        return;
    size_t nc = b->cap ? b->cap : 4096;
    while (nc < b->len + extra + 1)
        nc *= 2;
    char *ns = (char *)realloc(b->s, nc);
    if (!ns) {
        fputs("out of memory\n", stderr);
        exit(1);
    }
    b->s = ns;
    b->cap = nc;
}

static void buf_append_n(Buf *b, const char *s, size_t n)
{
    buf_reserve(b, n);
    memcpy(b->s + b->len, s, n);
    b->len += n;
    b->s[b->len] = 0;
}

static void buf_append(Buf *b, const char *s)
{
    buf_append_n(b, s, strlen(s));
}

static void buf_printf(Buf *b, const char *fmt, ...)
{
    char tmp[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (n < 0)
        return;
    if ((size_t)n < sizeof(tmp)) {
        buf_append_n(b, tmp, (size_t)n);
    } else {
        buf_reserve(b, (size_t)n);
        va_start(ap, fmt);
        vsnprintf(b->s + b->len, (size_t)n + 1, fmt, ap);
        va_end(ap);
        b->len += (size_t)n;
    }
}

static void buf_free(Buf *b)
{
    free(b->s);
    b->s = NULL;
    b->len = b->cap = 0;
}

static void b_cup(Buf *b, int y, int x)
{
    buf_printf(b, "\x1b[%d;%dH", y + 1, x + 1);
}

static void b_sgr(Buf *b, RGB fg, RGB bg, int bold)
{
    buf_printf(b, "\x1b[0m\x1b[38;2;%d;%d;%dm\x1b[48;2;%d;%d;%dm",
               fg.r, fg.g, fg.b, bg.r, bg.g, bg.b);
    if (bold)
        buf_append(b, "\x1b[1m");
}

static void b_fg(Buf *b, RGB c)
{
    buf_printf(b, "\x1b[38;2;%d;%d;%dm", c.r, c.g, c.b);
}

static void b_bold(Buf *b, int on)
{
    buf_append(b, on ? "\x1b[1m" : "\x1b[22m");
}

static void b_reset(Buf *b)
{
    buf_append(b, "\x1b[0m");
}

static int type_from_char(char ch)
{
    switch (tolower((unsigned char)ch)) {
    case 'p': return PAWN;
    case 'n': return KNIGHT;
    case 'b': return BISHOP;
    case 'r': return ROOK;
    case 'q': return QUEEN;
    case 'k': return KING;
    default: return EMPTY;
    }
}

static char piece_letter(int type)
{
    switch (type) {
    case PAWN: return 'P';
    case KNIGHT: return 'C';
    case BISHOP: return 'A';
    case ROOK: return 'T';
    case QUEEN: return 'D';
    case KING: return 'R';
    default: return '?';
    }
}

static void clear_position(Position *p)
{
    memset(p, 0, sizeof(*p));
    for (int i = 0; i < 64; i++) {
        p->b[i].type = EMPTY;
        p->b[i].color = -1;
    }
    p->turn = WHITE;
    p->ep = -1;
    p->halfmove = 0;
    p->fullmove = 1;
    p->king[0] = p->king[1] = -1;
}

static void init_position(Position *p)
{
    static const char *rows[8] = {
        "rnbqkbnr",
        "pppppppp",
        "........",
        "........",
        "........",
        "........",
        "PPPPPPPP",
        "RNBQKBNR"
    };
    clear_position(p);
    for (int r = 0; r < 8; r++) {
        for (int c = 0; c < 8; c++) {
            char ch = rows[r][c];
            if (ch == '.')
                continue;
            int color = (ch >= 'A' && ch <= 'Z') ? WHITE : BLACK;
            int type = type_from_char(ch);
            p->b[sq(r, c)].type = (signed char)type;
            p->b[sq(r, c)].color = (signed char)color;
            if (type == KING)
                p->king[color] = sq(r, c);
        }
    }
    p->castling = CASTLE_WK | CASTLE_WQ | CASTLE_BK | CASTLE_BQ;
}

static int parse_fen(Position *p, const char *fen)
{
    char copy[256];
    char board[128];
    char *tok;
    int r = 0, c = 0;

    if (strlen(fen) >= sizeof(copy))
        return 0;
    strcpy(copy, fen);
    clear_position(p);

    tok = strtok(copy, " ");
    if (!tok || strlen(tok) >= sizeof(board))
        return 0;
    strcpy(board, tok);

    for (char *s = board; *s; s++) {
        if (*s == '/') {
            r++;
            c = 0;
        } else if (*s >= '1' && *s <= '8') {
            c += *s - '0';
        } else {
            int color = (*s >= 'A' && *s <= 'Z') ? WHITE : BLACK;
            int type = type_from_char(*s);
            if (type == EMPTY || !on_board(r, c))
                return 0;
            p->b[sq(r, c)].type = (signed char)type;
            p->b[sq(r, c)].color = (signed char)color;
            if (type == KING)
                p->king[color] = sq(r, c);
            c++;
        }
    }

    tok = strtok(NULL, " ");
    if (!tok)
        return 0;
    p->turn = (tok[0] == 'w') ? WHITE : BLACK;

    tok = strtok(NULL, " ");
    if (!tok)
        return 0;
    for (char *s = tok; *s; s++) {
        if (*s == 'K') p->castling |= CASTLE_WK;
        else if (*s == 'Q') p->castling |= CASTLE_WQ;
        else if (*s == 'k') p->castling |= CASTLE_BK;
        else if (*s == 'q') p->castling |= CASTLE_BQ;
    }

    tok = strtok(NULL, " ");
    if (!tok)
        return 0;
    if (tok[0] != '-') {
        int ec = tok[0] - 'a';
        int er = 7 - (tok[1] - '1');
        if (on_board(er, ec))
            p->ep = sq(er, ec);
    }

    tok = strtok(NULL, " ");
    if (tok)
        p->halfmove = atoi(tok);
    tok = strtok(NULL, " ");
    if (tok)
        p->fullmove = atoi(tok);

    return 1;
}

static int square_attacked(const Position *p, int r, int c, int by)
{
    int dr = (by == WHITE) ? 1 : -1;
    int pr = r + dr;
    for (int dc = -1; dc <= 1; dc += 2) {
        int pc = c + dc;
        if (on_board(pr, pc)) {
            Piece q = p->b[sq(pr, pc)];
            if (q.type == PAWN && q.color == by)
                return 1;
        }
    }

    static const int kn[8][2] = {
        {1,2},{1,-2},{-1,2},{-1,-2},
        {2,1},{2,-1},{-2,1},{-2,-1}
    };
    for (int i = 0; i < 8; i++) {
        int rr = r + kn[i][0];
        int cc = c + kn[i][1];
        if (on_board(rr, cc)) {
            Piece q = p->b[sq(rr, cc)];
            if (q.type == KNIGHT && q.color == by)
                return 1;
        }
    }

    for (int rr = r - 1; rr <= r + 1; rr++) {
        for (int cc = c - 1; cc <= c + 1; cc++) {
            if (rr == r && cc == c)
                continue;
            if (on_board(rr, cc)) {
                Piece q = p->b[sq(rr, cc)];
                if (q.type == KING && q.color == by)
                    return 1;
            }
        }
    }

    for (int d = 0; d < 4; d++) {
        int rr = r + DIR_ROOK[d][0];
        int cc = c + DIR_ROOK[d][1];
        while (on_board(rr, cc)) {
            Piece q = p->b[sq(rr, cc)];
            if (q.type != EMPTY) {
                if (q.color == by && (q.type == ROOK || q.type == QUEEN))
                    return 1;
                break;
            }
            rr += DIR_ROOK[d][0];
            cc += DIR_ROOK[d][1];
        }
    }

    for (int d = 0; d < 4; d++) {
        int rr = r + DIR_BISHOP[d][0];
        int cc = c + DIR_BISHOP[d][1];
        while (on_board(rr, cc)) {
            Piece q = p->b[sq(rr, cc)];
            if (q.type != EMPTY) {
                if (q.color == by && (q.type == BISHOP || q.type == QUEEN))
                    return 1;
                break;
            }
            rr += DIR_BISHOP[d][0];
            cc += DIR_BISHOP[d][1];
        }
    }

    return 0;
}

static int in_check(const Position *p, int color)
{
    int k = p->king[color];
    if (k < 0 || k >= 64)
        return 0;
    return square_attacked(p, row_of(k), col_of(k), 1 - color);
}

static void apply_move(Position *p, Move m)
{
    int from = m.from;
    int to = m.to;
    Piece pc = p->b[from];
    int color = pc.color;
    Piece cap = p->b[to];

    if (cap.type == EMPTY && (m.flags & MF_EP)) {
        int cap_sq = sq(row_of(from), col_of(to));
        cap = p->b[cap_sq];
        p->b[cap_sq].type = EMPTY;
        p->b[cap_sq].color = -1;
        if (cap.type != EMPTY && cap.color >= 0)
            p->captured[cap.color][cap.type]++;
    } else if (cap.type != EMPTY) {
        if (cap.color >= 0)
            p->captured[cap.color][cap.type]++;
    }

    p->b[from].type = EMPTY;
    p->b[from].color = -1;

    if (m.promo) {
        p->b[to].type = (signed char)m.promo;
        p->b[to].color = (signed char)color;
    } else {
        p->b[to] = pc;
    }

    if (m.flags & MF_CASTLE_K) {
        int r = row_of(from);
        p->b[sq(r, 5)] = p->b[sq(r, 7)];
        p->b[sq(r, 7)].type = EMPTY;
        p->b[sq(r, 7)].color = -1;
    } else if (m.flags & MF_CASTLE_Q) {
        int r = row_of(from);
        p->b[sq(r, 3)] = p->b[sq(r, 0)];
        p->b[sq(r, 0)].type = EMPTY;
        p->b[sq(r, 0)].color = -1;
    }

    if (pc.type == KING) {
        p->king[color] = to;
        p->castling &= ~(color == WHITE ? (CASTLE_WK | CASTLE_WQ)
                                        : (CASTLE_BK | CASTLE_BQ));
    }

    if (pc.type == ROOK) {
        if (color == WHITE) {
            if (from == sq(7, 0)) p->castling &= ~CASTLE_WQ;
            else if (from == sq(7, 7)) p->castling &= ~CASTLE_WK;
        } else {
            if (from == sq(0, 0)) p->castling &= ~CASTLE_BQ;
            else if (from == sq(0, 7)) p->castling &= ~CASTLE_BK;
        }
    }

    if (cap.type == ROOK) {
        if (cap.color == WHITE) {
            if (to == sq(7, 0)) p->castling &= ~CASTLE_WQ;
            else if (to == sq(7, 7)) p->castling &= ~CASTLE_WK;
        } else if (cap.color == BLACK) {
            if (to == sq(0, 0)) p->castling &= ~CASTLE_BQ;
            else if (to == sq(0, 7)) p->castling &= ~CASTLE_BK;
        }
    }

    if (m.flags & MF_DOUBLE)
        p->ep = (from + to) / 2;
    else
        p->ep = -1;

    if (pc.type == PAWN || cap.type != EMPTY)
        p->halfmove = 0;
    else
        p->halfmove++;

    if (color == BLACK)
        p->fullmove++;

    p->turn = 1 - color;
}

static void add_move(Move *m, int *n, int from, int to, int promo, int flags)
{
    if (*n >= MAX_MOVES)
        return;
    m[*n].from = from;
    m[*n].to = to;
    m[*n].promo = promo;
    m[*n].flags = flags;
    (*n)++;
}

static void gen_pawn_moves(const Position *p, int from, int color, Move *out, int *n)
{
    int r = row_of(from);
    int c = col_of(from);
    int dir = (color == WHITE) ? -1 : 1;
    int start = (color == WHITE) ? 6 : 1;
    int promo_row = (color == WHITE) ? 0 : 7;
    int nr = r + dir;

    if (nr >= 0 && nr < 8) {
        int to = sq(nr, c);
        if (p->b[to].type == EMPTY) {
            if (nr == promo_row) {
                add_move(out, n, from, to, QUEEN, 0);
                add_move(out, n, from, to, ROOK, 0);
                add_move(out, n, from, to, BISHOP, 0);
                add_move(out, n, from, to, KNIGHT, 0);
            } else {
                add_move(out, n, from, to, 0, 0);
                if (r == start) {
                    int nr2 = r + 2 * dir;
                    int to2 = sq(nr2, c);
                    if (p->b[to2].type == EMPTY)
                        add_move(out, n, from, to2, 0, MF_DOUBLE);
                }
            }
        }
    }

    for (int dc = -1; dc <= 1; dc += 2) {
        int nc = c + dc;
        if (!on_board(nr, nc))
            continue;
        int to = sq(nr, nc);
        Piece q = p->b[to];
        if (q.type != EMPTY && q.color != color && q.type != KING) {
            if (nr == promo_row) {
                add_move(out, n, from, to, QUEEN, MF_CAPTURE);
                add_move(out, n, from, to, ROOK, MF_CAPTURE);
                add_move(out, n, from, to, BISHOP, MF_CAPTURE);
                add_move(out, n, from, to, KNIGHT, MF_CAPTURE);
            } else {
                add_move(out, n, from, to, 0, MF_CAPTURE);
            }
        } else if (p->ep == to) {
            int cap_sq = sq(r, nc);
            Piece cp = p->b[cap_sq];
            if (cp.type == PAWN && cp.color != color)
                add_move(out, n, from, to, 0, MF_EP | MF_CAPTURE);
        }
    }
}

static void gen_knight_moves(const Position *p, int from, int color, Move *out, int *n)
{
    static const int off[8][2] = {
        {1,2},{1,-2},{-1,2},{-1,-2},
        {2,1},{2,-1},{-2,1},{-2,-1}
    };
    int r = row_of(from);
    int c = col_of(from);
    for (int i = 0; i < 8; i++) {
        int rr = r + off[i][0];
        int cc = c + off[i][1];
        if (!on_board(rr, cc))
            continue;
        Piece q = p->b[sq(rr, cc)];
        if (q.type == EMPTY || (q.color != color && q.type != KING))
            add_move(out, n, from, sq(rr, cc), 0, q.type != EMPTY ? MF_CAPTURE : 0);
    }
}

static void gen_slider_moves(const Position *p, int from, int color,
                             const int dirs[][2], int ndir, Move *out, int *n)
{
    int r = row_of(from);
    int c = col_of(from);
    for (int d = 0; d < ndir; d++) {
        int rr = r + dirs[d][0];
        int cc = c + dirs[d][1];
        while (on_board(rr, cc)) {
            Piece q = p->b[sq(rr, cc)];
            if (q.type == EMPTY) {
                add_move(out, n, from, sq(rr, cc), 0, 0);
            } else {
                if (q.color != color && q.type != KING)
                    add_move(out, n, from, sq(rr, cc), 0, MF_CAPTURE);
                break;
            }
            rr += dirs[d][0];
            cc += dirs[d][1];
        }
    }
}

static void gen_king_moves(const Position *p, int from, int color, Move *out, int *n)
{
    int r = row_of(from);
    int c = col_of(from);
    for (int dr = -1; dr <= 1; dr++) {
        for (int dc = -1; dc <= 1; dc++) {
            if (dr == 0 && dc == 0)
                continue;
            int rr = r + dr;
            int cc = c + dc;
            if (!on_board(rr, cc))
                continue;
            Piece q = p->b[sq(rr, cc)];
            if (q.type == EMPTY || (q.color != color && q.type != KING))
                add_move(out, n, from, sq(rr, cc), 0, q.type != EMPTY ? MF_CAPTURE : 0);
        }
    }
}

static void gen_castling(const Position *p, int from, int color, Move *out, int *n)
{
    int row = (color == WHITE) ? 7 : 0;
    if (from != sq(row, 4) || in_check(p, color))
        return;

    int king_flag = (color == WHITE) ? CASTLE_WK : CASTLE_BK;
    int queen_flag = (color == WHITE) ? CASTLE_WQ : CASTLE_BQ;
    int enemy = 1 - color;

    if (p->castling & king_flag) {
        if (p->b[sq(row, 5)].type == EMPTY &&
            p->b[sq(row, 6)].type == EMPTY &&
            p->b[sq(row, 7)].type == ROOK &&
            p->b[sq(row, 7)].color == color &&
            !square_attacked(p, row, 5, enemy) &&
            !square_attacked(p, row, 6, enemy)) {
            add_move(out, n, from, sq(row, 6), 0, MF_CASTLE_K);
        }
    }

    if (p->castling & queen_flag) {
        if (p->b[sq(row, 1)].type == EMPTY &&
            p->b[sq(row, 2)].type == EMPTY &&
            p->b[sq(row, 3)].type == EMPTY &&
            p->b[sq(row, 0)].type == ROOK &&
            p->b[sq(row, 0)].color == color &&
            !square_attacked(p, row, 3, enemy) &&
            !square_attacked(p, row, 2, enemy)) {
            add_move(out, n, from, sq(row, 2), 0, MF_CASTLE_Q);
        }
    }
}

static void generate_pseudo(const Position *p, int color, Move *out, int *n)
{
    *n = 0;
    for (int from = 0; from < 64; from++) {
        Piece pc = p->b[from];
        if (pc.type == EMPTY || pc.color != color)
            continue;
        switch (pc.type) {
        case PAWN:
            gen_pawn_moves(p, from, color, out, n);
            break;
        case KNIGHT:
            gen_knight_moves(p, from, color, out, n);
            break;
        case BISHOP:
            gen_slider_moves(p, from, color, DIR_BISHOP, 4, out, n);
            break;
        case ROOK:
            gen_slider_moves(p, from, color, DIR_ROOK, 4, out, n);
            break;
        case QUEEN:
            gen_slider_moves(p, from, color, DIR_ROOK, 4, out, n);
            gen_slider_moves(p, from, color, DIR_BISHOP, 4, out, n);
            break;
        case KING:
            gen_king_moves(p, from, color, out, n);
            gen_castling(p, from, color, out, n);
            break;
        }
    }
}

static int generate_moves(const Position *p, Move *out, int *n, int color)
{
    Move pseudo[MAX_MOVES];
    int pn = 0;
    generate_pseudo(p, color, pseudo, &pn);
    int k = 0;
    for (int i = 0; i < pn; i++) {
        Position c = *p;
        apply_move(&c, pseudo[i]);
        if (!in_check(&c, color))
            out[k++] = pseudo[i];
    }
    *n = k;
    return k;
}

static uint64_t position_key_with_ep(const Position *p, int ep)
{
    uint64_t h = 1469598103934665603ULL;
    for (int i = 0; i < 64; i++) {
        int code = 0;
        if (p->b[i].type != EMPTY && p->b[i].color >= 0)
            code = p->b[i].type | (p->b[i].color ? 8 : 0);
        h ^= (uint64_t)(unsigned)code;
        h *= 1099511628211ULL;
    }
    h ^= (uint64_t)(unsigned)(p->turn + 1);
    h *= 1099511628211ULL;
    h ^= (uint64_t)(unsigned)(p->castling + 1);
    h *= 1099511628211ULL;
    h ^= (uint64_t)(unsigned)(ep + 1);
    h *= 1099511628211ULL;
    return h;
}

static int ep_relevant(const Position *p, int ep)
{
    if (ep < 0)
        return 0;
    int er = row_of(ep);
    int ec = col_of(ep);
    int pr = er + ((p->turn == WHITE) ? 1 : -1);
    for (int dc = -1; dc <= 1; dc += 2) {
        int pc = ec + dc;
        if (on_board(pr, pc)) {
            Piece q = p->b[sq(pr, pc)];
            if (q.type == PAWN && q.color == p->turn)
                return 1;
        }
    }
    return 0;
}

static uint64_t position_key(const Position *p)
{
    int ep = p->ep;
    if (ep >= 0 && !ep_relevant(p, ep))
        ep = -1;
    return position_key_with_ep(p, ep);
}

static int insufficient_material(const Position *p)
{
    int minor = 0;
    int bishops_w = 0, bishops_b = 0;
    int bishop_square_w = -1, bishop_square_b = -1;

    for (int i = 0; i < 64; i++) {
        Piece q = p->b[i];
        if (q.type == EMPTY)
            continue;
        if (q.type == PAWN || q.type == ROOK || q.type == QUEEN)
            return 0;
        if (q.type == KNIGHT) {
            minor++;
        } else if (q.type == BISHOP) {
            minor++;
            if (q.color == WHITE) {
                bishops_w++;
                bishop_square_w = (row_of(i) + col_of(i)) & 1;
            } else {
                bishops_b++;
                bishop_square_b = (row_of(i) + col_of(i)) & 1;
            }
        }
    }

    if (minor <= 1)
        return 1;
    if (minor == 2 && bishops_w == 1 && bishops_b == 1 &&
        bishop_square_w == bishop_square_b)
        return 1;
    return 0;
}

static int repetition_count(const Game *g)
{
    if (g->kcount <= 0)
        return 0;
    uint64_t k = g->keys[g->kcount - 1];
    int count = 0;
    for (int i = 0; i < g->kcount; i++) {
        if (g->keys[i] == k)
            count++;
    }
    return count;
}

static void update_status(Game *g)
{
    Move moves[MAX_MOVES];
    int n = 0;
    generate_moves(&g->pos, moves, &n, g->pos.turn);
    int chk = in_check(&g->pos, g->pos.turn);

    g->winner = -2;
    if (n == 0) {
        g->game_over = 1;
        if (chk) {
            g->status = ST_CHECKMATE;
            g->winner = 1 - g->pos.turn;
        } else {
            g->status = ST_STALEMATE;
            g->winner = -1;
        }
        return;
    }

    if (g->pos.halfmove >= 100) {
        g->status = ST_DRAW_50;
        g->game_over = 1;
        g->winner = -1;
    } else if (insufficient_material(&g->pos)) {
        g->status = ST_DRAW_MATERIAL;
        g->game_over = 1;
        g->winner = -1;
    } else if (repetition_count(g) >= 3) {
        g->status = ST_DRAW_REPETITION;
        g->game_over = 1;
        g->winner = -1;
    } else if (chk) {
        g->status = ST_CHECK;
        g->game_over = 0;
    } else {
        g->status = ST_PLAYING;
        g->game_over = 0;
    }
}

static void make_san(const Position *p, Move m, char *out, size_t cap)
{
    char buf[32];
    int k = 0;
    Piece pc = p->b[m.from];
    int capture = (m.flags & MF_CAPTURE) || p->b[m.to].type != EMPTY;

    if (m.flags & MF_CASTLE_K) {
        snprintf(out, cap, "O-O");
    } else if (m.flags & MF_CASTLE_Q) {
        snprintf(out, cap, "O-O-O");
    } else {
        if (pc.type != PAWN)
            buf[k++] = piece_letter(pc.type);
        if (pc.type == PAWN && capture)
            buf[k++] = (char)('a' + col_of(m.from));

        if (pc.type != PAWN) {
            Move legal[MAX_MOVES];
            int ln = 0;
            int others = 0;
            int same_file = 0, same_rank = 0;
            generate_moves(p, legal, &ln, p->turn);
            for (int i = 0; i < ln; i++) {
                if (legal[i].from == m.from || legal[i].to != m.to)
                    continue;
                Piece other = p->b[legal[i].from];
                if (other.type != pc.type || other.color != pc.color)
                    continue;
                others++;
                if (col_of(legal[i].from) == col_of(m.from))
                    same_file = 1;
                if (row_of(legal[i].from) == row_of(m.from))
                    same_rank = 1;
            }
            if (others) {
                if (!same_file) {
                    buf[k++] = (char)('a' + col_of(m.from));
                } else if (!same_rank) {
                    buf[k++] = (char)('8' - row_of(m.from));
                } else {
                    buf[k++] = (char)('a' + col_of(m.from));
                    buf[k++] = (char)('8' - row_of(m.from));
                }
            }
        }

        if (capture)
            buf[k++] = 'x';

        buf[k++] = (char)('a' + col_of(m.to));
        buf[k++] = (char)('8' - row_of(m.to));

        if (m.promo) {
            buf[k++] = '=';
            buf[k++] = piece_letter(m.promo);
        }
        buf[k] = 0;
        snprintf(out, cap, "%s", buf);
    }

    Position c = *p;
    apply_move(&c, m);
    if (in_check(&c, c.turn)) {
        Move replies[MAX_MOVES];
        int rn = 0;
        generate_moves(&c, replies, &rn, c.turn);
        size_t len = strlen(out);
        if (len + 1 < cap) {
            out[len++] = (rn == 0) ? '#' : '+';
            out[len] = 0;
        }
    }
}

static void init_game(Game *g, int mode)
{
    memset(g, 0, sizeof(*g));
    init_position(&g->pos);

    if (mode == 0) {
        g->cpu_enabled = 1;
        g->human_color = WHITE;
        g->flip = 0;
    } else if (mode == 1) {
        g->cpu_enabled = 1;
        g->human_color = BLACK;
        g->flip = 1;
    } else {
        g->cpu_enabled = 0;
        g->human_color = WHITE;
        g->flip = 0;
    }

    g->hcount = 0;
    g->kcount = 0;
    g->keys[g->kcount++] = position_key(&g->pos);
    g->has_last = 0;
    g->last.from = -1;
    g->last.to = -1;
    g->thinking = 0;
    g->winner = -2;
    update_status(g);
}

static void commit_move(Game *g, Move m)
{
    if (g->hcount >= MAX_HISTORY)
        return;

    HistEntry *h = &g->hist[g->hcount];
    h->prev = g->pos;
    h->mv = m;
    make_san(&g->pos, m, h->san, sizeof(h->san));
    apply_move(&g->pos, m);
    g->hcount++;
    g->last = m;
    g->has_last = 1;
    if (g->kcount < MAX_HISTORY + 1)
        g->keys[g->kcount++] = position_key(&g->pos);
    update_status(g);
}

static int undo_one(Game *g)
{
    if (g->hcount <= 0)
        return 0;
    g->hcount--;
    g->pos = g->hist[g->hcount].prev;
    g->kcount = g->hcount + 1;
    if (g->hcount > 0) {
        g->last = g->hist[g->hcount - 1].mv;
        g->has_last = 1;
    } else {
        g->has_last = 0;
    }
    g->thinking = 0;
    update_status(g);
    return 1;
}

static int pst_value(int type, int color, int index, int endgame)
{
    int r = row_of(index);
    int idx = (color == WHITE) ? index : sq(7 - r, col_of(index));
    switch (type) {
    case PAWN: return PST_PAWN[idx];
    case KNIGHT: return PST_KNIGHT[idx];
    case BISHOP: return PST_BISHOP[idx];
    case ROOK: return PST_ROOK[idx];
    case QUEEN: return PST_QUEEN[idx];
    case KING: return endgame ? PST_KING_END[idx] : PST_KING_MID[idx];
    default: return 0;
    }
}

static int evaluate(const Position *p)
{
    int total = 0;
    for (int i = 0; i < 64; i++) {
        int t = p->b[i].type;
        if (t != EMPTY && t != PAWN && t != KING)
            total += PIECE_VALUE[t];
    }
    int endgame = total <= 1300;
    int score = 0;
    int bishops_w = 0, bishops_b = 0;

    for (int i = 0; i < 64; i++) {
        Piece q = p->b[i];
        if (q.type == EMPTY)
            continue;
        if (q.type == BISHOP) {
            if (q.color == WHITE) bishops_w++;
            else bishops_b++;
        }
        int v = PIECE_VALUE[q.type] + pst_value(q.type, q.color, i, endgame);
        if (q.color == WHITE)
            score += v;
        else
            score -= v;
    }

    if (bishops_w >= 2) score += 30;
    if (bishops_b >= 2) score -= 30;
    return score;
}

static int move_order_score(const Position *p, Move m)
{
    int s = 0;
    int victim = p->b[m.to].type;
    int attacker = p->b[m.from].type;
    if (m.flags & MF_EP)
        victim = PAWN;
    if (victim != EMPTY)
        s += 1000 + PIECE_VALUE[victim] * 10 - PIECE_VALUE[attacker];
    if (m.promo)
        s += 800 + PIECE_VALUE[m.promo];
    if (m.flags & (MF_CASTLE_K | MF_CASTLE_Q))
        s += 50;
    return s;
}

static void order_moves(const Position *p, Move *moves, int n)
{
    int scores[MAX_MOVES];
    for (int i = 0; i < n; i++)
        scores[i] = move_order_score(p, moves[i]);
    for (int i = 1; i < n; i++) {
        Move tm = moves[i];
        int ts = scores[i];
        int j = i - 1;
        while (j >= 0 && scores[j] < ts) {
            moves[j + 1] = moves[j];
            scores[j + 1] = scores[j];
            j--;
        }
        moves[j + 1] = tm;
        scores[j + 1] = ts;
    }
}

static int quiesce(Position *p, int alpha, int beta, int qdepth, int ply, int *nodes)
{
    (*nodes)++;

    Move moves[MAX_MOVES];
    int n = 0;
    generate_moves(p, moves, &n, p->turn);
    if (n == 0)
        return in_check(p, p->turn) ? -MATE + ply : 0;

    int chk = in_check(p, p->turn);
    if (!chk) {
        int stand = evaluate(p);
        if (p->turn == BLACK)
            stand = -stand;
        if (stand >= beta)
            return beta;
        if (stand > alpha)
            alpha = stand;
    }

    if (qdepth <= 0)
        return alpha;

    order_moves(p, moves, n);
    for (int i = 0; i < n; i++) {
        if (!chk && !(moves[i].flags & MF_CAPTURE) && moves[i].promo == 0)
            continue;
        Position c = *p;
        apply_move(&c, moves[i]);
        int score = -quiesce(&c, -beta, -alpha, qdepth - 1, ply + 1, nodes);
        if (score >= beta)
            return beta;
        if (score > alpha)
            alpha = score;
    }
    return alpha;
}

static int negamax(Position *p, int depth, int alpha, int beta, int ply, int *nodes)
{
    (*nodes)++;

    Move moves[MAX_MOVES];
    int n = 0;
    generate_moves(p, moves, &n, p->turn);
    if (n == 0)
        return in_check(p, p->turn) ? -MATE + ply : 0;

    if (depth <= 0)
        return quiesce(p, alpha, beta, 4, ply, nodes);

    order_moves(p, moves, n);
    int best = -INF;
    for (int i = 0; i < n; i++) {
        Position c = *p;
        apply_move(&c, moves[i]);
        int score = -negamax(&c, depth - 1, -beta, -alpha, ply + 1, nodes);
        if (score > best)
            best = score;
        if (best > alpha)
            alpha = best;
        if (alpha >= beta)
            break;
    }
    return best;
}

static int choose_cpu_move(const Position *p, Move *best, int *out_nodes)
{
    Move moves[MAX_MOVES];
    int n = 0;
    generate_moves(p, moves, &n, p->turn);
    if (n == 0)
        return 0;

    order_moves(p, moves, n);
    int best_score = -INF;
    int best_index = 0;
    int nodes = 0;

    for (int i = 0; i < n; i++) {
        Position c = *p;
        apply_move(&c, moves[i]);
        int score = -negamax(&c, SEARCH_DEPTH - 1, -INF, INF, 1, &nodes);
        if (score > best_score ||
            (score == best_score && (rand() & 1))) {
            best_score = score;
            best_index = i;
        }
    }

    *best = moves[best_index];
    if (out_nodes)
        *out_nodes = nodes;
    return 1;
}

static uint64_t perft(Position *p, int depth)
{
    if (depth <= 0)
        return 1;
    Move moves[MAX_MOVES];
    int n = 0;
    generate_moves(p, moves, &n, p->turn);
    uint64_t total = 0;
    for (int i = 0; i < n; i++) {
        Position c = *p;
        apply_move(&c, moves[i]);
        total += perft(&c, depth - 1);
    }
    return total;
}

static void run_perft_tests(void)
{
    struct Test {
        const char *name;
        const char *fen;
        int depth;
        uint64_t expect;
    } tests[] = {
        {"Inicial", NULL, 4, 197281ULL},
        {"Kiwipete d1", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 1, 48ULL},
        {"Kiwipete d2", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 2, 2039ULL},
        {"Kiwipete", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 3, 97862ULL},
        {"Posicion 3", "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 4, 43238ULL},
        {"Posicion 4", "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 3, 9467ULL},
        {"Posicion 5", "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 3, 62379ULL}
    };

    int passed = 0;
    int total = (int)(sizeof(tests) / sizeof(tests[0]));

    for (int i = 0; i < total; i++) {
        Position p;
        if (tests[i].fen)
            parse_fen(&p, tests[i].fen);
        else
            init_position(&p);

        clock_t start = clock();
        uint64_t got = perft(&p, tests[i].depth);
        double sec = (double)(clock() - start) / CLOCKS_PER_SEC;
        int ok = got == tests[i].expect;
        if (ok)
            passed++;
        printf("%-12s d%d: %llu esperado %llu  %s  %.2fs\n",
               tests[i].name, tests[i].depth,
               (unsigned long long)got,
               (unsigned long long)tests[i].expect,
               ok ? "OK" : "FALLO", sec);
    }

    printf("\nPerft: %d/%d pruebas correctas\n", passed, total);
}

static void run_bench(void)
{
    Position p;
    parse_fen(&p, "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    Move m;
    int nodes = 0;
    clock_t start = clock();
    choose_cpu_move(&p, &m, &nodes);
    double sec = (double)(clock() - start) / CLOCKS_PER_SEC;
    char san[16];
    make_san(&p, m, san, sizeof(san));
    printf("CPU: %s  nodos=%d  tiempo=%.3fs\n", san, nodes, sec);
}

static void run_moves(void)
{
    Position p;
    parse_fen(&p, "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    Move moves[MAX_MOVES];
    int n = 0;
    generate_moves(&p, moves, &n, p.turn);
    for (int i = 0; i < n; i++) {
        char san[16];
        make_san(&p, moves[i], san, sizeof(san));
        printf("%2d  %c%d%c%d -> %c%d%c%d  %s%s\n",
               i + 1,
               'a' + col_of(moves[i].from), 8 - row_of(moves[i].from),
               'a' + col_of(moves[i].to), 8 - row_of(moves[i].to),
               'a' + col_of(moves[i].from), 8 - row_of(moves[i].from),
               'a' + col_of(moves[i].to), 8 - row_of(moves[i].to),
               san, (moves[i].flags & MF_CASTLE_K) ? " K" :
                    (moves[i].flags & MF_CASTLE_Q) ? " Q" : "");
    }
    printf("total=%d\n", n);
}

static const char *piece_glyph(int color, int type)
{
    if (unicode_pieces)
        return GLYPH_UNICODE[color][type];
    return GLYPH_ASCII[color][type];
}

static void draw_text_fit(Buf *b, int y, int x, const char *text, RGB fg, RGB bg, int bold)
{
    if (x < 0 || y < 0 || y >= LINES || x >= COLS)
        return;
    int maxw = COLS - x;
    if (maxw <= 0)
        return;
    char tmp[512];
    int w = u8width(text);
    if (w > maxw) {
        copy_width(tmp, sizeof(tmp), text, maxw);
        text = tmp;
    }
    b_cup(b, y, x);
    b_sgr(b, fg, bg, bold);
    buf_append(b, text);
    b_reset(b);
}

static void draw_centered(Buf *b, int y, const char *text, RGB fg, RGB bg, int bold)
{
    int w = u8width(text);
    int maxw = COLS - 2;
    if (maxw < 1)
        return;
    char tmp[512];
    if (w > maxw) {
        copy_width(tmp, sizeof(tmp), text, maxw);
        text = tmp;
        w = maxw;
    }
    int x = (COLS - w) / 2;
    if (x < 1)
        x = 1;
    draw_text_fit(b, y, x, text, fg, bg, bold);
}

static void draw_frame(Buf *b)
{
    if (LINES < 2 || COLS < 2)
        return;
    b_cup(b, 0, 0);
    b_sgr(b, C_FRAME, C_SCREEN, 0);
    buf_append(b, "╔");
    for (int i = 0; i < COLS - 2; i++)
        buf_append(b, "═");
    buf_append(b, "╗");

    for (int y = 1; y < LINES - 1; y++) {
        b_cup(b, y, 0);
        b_sgr(b, C_FRAME, C_SCREEN, 0);
        buf_append(b, "║");
        b_cup(b, y, COLS - 1);
        b_sgr(b, C_FRAME, C_SCREEN, 0);
        buf_append(b, "║");
    }

    b_cup(b, LINES - 1, 0);
    b_sgr(b, C_FRAME, C_SCREEN, 0);
    buf_append(b, "╚");
    for (int i = 0; i < COLS - 2; i++)
        buf_append(b, "═");
    buf_append(b, "╝");
    b_reset(b);
}

static void draw_box(Buf *b, int x, int y, int w, int h, const char *title)
{
    if (w < 6 || h < 2)
        return;
    int tw = u8width(title);
    int fill = w - 5 - tw;
    if (fill < 0)
        fill = 0;

    b_cup(b, y, x);
    b_sgr(b, C_PANEL_BORDER, C_PANEL_BG, 0);
    buf_append(b, "╭─ ");
    buf_append(b, title);
    buf_append(b, " ");
    for (int i = 0; i < fill; i++)
        buf_append(b, "─");
    buf_append(b, "╮");

    for (int r = 1; r < h - 1; r++) {
        b_cup(b, y + r, x);
        b_sgr(b, C_PANEL_BORDER, C_PANEL_BG, 0);
        buf_append(b, "│");
        for (int i = 0; i < w - 2; i++)
            buf_append(b, " ");
        buf_append(b, "│");
    }

    b_cup(b, y + h - 1, x);
    b_sgr(b, C_PANEL_BORDER, C_PANEL_BG, 0);
    buf_append(b, "╰");
    for (int i = 0; i < w - 2; i++)
        buf_append(b, "─");
    buf_append(b, "╯");
    b_reset(b);
}

static void draw_separator(Buf *b, int x, int y, int w, const char *title)
{
    int tw = u8width(title);
    int fill = w - 5 - tw;
    if (fill < 0)
        fill = 0;
    b_cup(b, y, x);
    b_sgr(b, C_PANEL_BORDER, C_PANEL_BG, 0);
    buf_append(b, "├─ ");
    buf_append(b, title);
    buf_append(b, " ");
    for (int i = 0; i < fill; i++)
        buf_append(b, "─");
    buf_append(b, "┤");
    b_reset(b);
}

static void draw_panel_line(Buf *b, int x, int y, int w, const char *text, RGB fg)
{
    int inner = w - 2;
    int tw = u8width(text);
    char tmp[256];
    if (tw > inner) {
        copy_width(tmp, sizeof(tmp), text, inner);
        text = tmp;
        tw = inner;
    }
    int pad = inner - tw;
    b_cup(b, y, x + 1);
    b_sgr(b, fg, C_PANEL_BG, 0);
    buf_append(b, text);
    for (int i = 0; i < pad; i++)
        buf_append(b, " ");
    b_reset(b);
}

static void panel_begin(PanelRow *pr, Buf *b, int x, int y, int w)
{
    pr->b = b;
    pr->inner = w - 2;
    pr->col = 0;
    b_cup(b, y, x + 1);
    b_sgr(b, C_PANEL_TEXT, C_PANEL_BG, 0);
}

static void panel_set(PanelRow *pr, RGB fg)
{
    b_fg(pr->b, fg);
}

static void panel_text(PanelRow *pr, const char *text)
{
    int remain = pr->inner - pr->col;
    if (remain <= 0)
        return;
    int w = u8width(text);
    char tmp[256];
    if (w > remain) {
        copy_width(tmp, sizeof(tmp), text, remain);
        text = tmp;
        w = remain;
    }
    buf_append(pr->b, text);
    pr->col += w;
}

static void panel_spaces(PanelRow *pr, int n)
{
    while (n-- > 0 && pr->col < pr->inner) {
        buf_append(pr->b, " ");
        pr->col++;
    }
}

static void panel_end(PanelRow *pr)
{
    panel_spaces(pr, pr->inner - pr->col);
    b_reset(pr->b);
}

static void draw_cell(Buf *b, int y, int x, const Piece *pc, RGB bg, RGB fg,
                      int bold, int target, int capture, int cursor)
{
    b_cup(b, y, x);
    b_sgr(b, fg, bg, bold);
    if (pc->type != EMPTY) {
        buf_append(b, piece_glyph(pc->color, pc->type));
        if (target && capture) {
            b_bold(b, 0);
            b_fg(b, cursor ? C_DOT_LIGHT_RED : C_DOT_RED);
            buf_append(b, "×");
        } else {
            buf_append(b, " ");
        }
    } else if (target) {
        b_fg(b, capture ? (cursor ? C_DOT_LIGHT_RED : C_DOT_RED)
                        : (cursor ? C_DOT_LIGHT_GREEN : C_DOT_GREEN));
        buf_append(b, capture ? "× " : "• ");
    } else {
        buf_append(b, "  ");
    }
    b_reset(b);
}

static void draw_board(Buf *b, Game *g, UI *ui, int board_x, int board_y)
{
    int top = board_y - 1;
    int bottom = board_y + 8;

    b_cup(b, top, board_x - 1);
    b_sgr(b, C_FRAME, C_SCREEN, 0);
    buf_append(b, "╔");
    for (int i = 0; i < 16; i++)
        buf_append(b, "═");
    buf_append(b, "╗");

    for (int dr = 0; dr < 8; dr++) {
        int br = g->flip ? 7 - dr : dr;
        b_cup(b, board_y + dr, board_x - 1);
        b_sgr(b, C_FRAME, C_SCREEN, 0);
        buf_append(b, "║");

        for (int dc = 0; dc < 8; dc++) {
            int bc = g->flip ? 7 - dc : dc;
            int s = sq(br, bc);
            Piece pc = g->pos.b[s];
            int is_cursor = (ui->cursor_dr == dr && ui->cursor_dc == dc);
            int is_sel = (ui->selected == s);
            int is_target = ui->target[s] != 0;
            int is_capture = ui->capture[s] != 0;
            int is_last = g->has_last && (g->last.from == s || g->last.to == s);
            int is_check = (g->status == ST_CHECK || g->status == ST_CHECKMATE) &&
                           g->pos.king[g->pos.turn] == s;
            int dark = (br + bc) & 1;
            RGB bg;
            RGB fg = C_PIECE;

            if (is_sel) {
                bg = C_SEL_BG;
            } else if (is_check) {
                bg = C_CHECK_BG;
                fg = C_CHECK_FG;
            } else if (is_cursor) {
                bg = C_CURSOR_BG;
            } else if (is_capture) {
                bg = C_CAPTURE_BG;
            } else if (is_target) {
                bg = dark ? C_TARGET_DARK : C_TARGET_LIGHT;
            } else if (is_last) {
                bg = dark ? C_LAST_DARK : C_LAST_LIGHT;
            } else {
                bg = dark ? C_DARK_SQ : C_LIGHT_SQ;
            }

            draw_cell(b, board_y + dr, board_x + dc * 2, &pc, bg, fg,
                      pc.type != EMPTY, is_target, is_capture, is_cursor);
        }

        b_cup(b, board_y + dr, board_x + 16);
        b_sgr(b, C_FRAME, C_SCREEN, 0);
        buf_append(b, "║");
    }

    b_cup(b, bottom, board_x - 1);
    b_sgr(b, C_FRAME, C_SCREEN, 0);
    buf_append(b, "╚");
    for (int i = 0; i < 16; i++)
        buf_append(b, "═");
    buf_append(b, "╝");

    for (int dr = 0; dr < 8; dr++) {
        char rank[2];
        rank[0] = (char)('0' + (g->flip ? dr + 1 : 8 - dr));
        rank[1] = 0;
        draw_text_fit(b, board_y + dr, board_x - 3, rank, C_SUB, C_SCREEN, 0);
    }

    for (int dc = 0; dc < 8; dc++) {
        char file[2];
        file[0] = (char)((g->flip ? 'h' : 'a') + (g->flip ? -dc : dc));
        file[1] = 0;
        draw_text_fit(b, board_y + 9, board_x + dc * 2, file, C_SUB, C_SCREEN, 0);
    }
}

static const char *status_text(const Game *g)
{
    if (g->thinking)
        return "Pensando...";
    switch (g->status) {
    case ST_CHECK: return "Jaque";
    case ST_CHECKMATE: return "Jaque mate";
    case ST_STALEMATE: return "Tablas: ahogado";
    case ST_DRAW_50: return "Tablas: 50 mov.";
    case ST_DRAW_MATERIAL: return "Tablas: material";
    case ST_DRAW_REPETITION: return "Tablas: repetición";
    default: return "En juego";
    }
}

static RGB status_color(const Game *g)
{
    if (g->thinking)
        return C_ACCENT;
    switch (g->status) {
    case ST_CHECK: return C_RED_STATUS;
    case ST_CHECKMATE: return C_ACCENT;
    case ST_STALEMATE:
    case ST_DRAW_50:
    case ST_DRAW_MATERIAL:
    case ST_DRAW_REPETITION:
        return C_ACCENT;
    default:
        return C_PANEL_TEXT;
    }
}

static int display_material(const Position *p)
{
    static const int val[7] = {0, 1, 3, 3, 5, 9, 0};
    int score = 0;
    for (int i = 0; i < 64; i++) {
        Piece q = p->b[i];
        if (q.type != EMPTY && q.type != KING) {
            if (q.color == WHITE) score += val[q.type];
            else score -= val[q.type];
        }
    }
    return score;
}

static void material_text(const Game *g, char *out, size_t cap)
{
    int diff = display_material(&g->pos);
    if (diff == 0)
        snprintf(out, cap, "igual");
    else if (diff > 0)
        snprintf(out, cap, "B +%d", diff);
    else
        snprintf(out, cap, "N +%d", -diff);
}

static void draw_turn_row(Buf *b, Game *g, int x, int y, int w)
{
    PanelRow pr;
    char right[32];
    material_text(g, right, sizeof(right));
    panel_begin(&pr, b, x, y, w);

    if (g->game_over) {
        if (g->winner == -1) {
            panel_set(&pr, C_PANEL_DIM);
            panel_text(&pr, "Resultado: ");
            panel_set(&pr, C_ACCENT);
            panel_text(&pr, "Tablas");
        } else {
            int color = g->winner;
            panel_set(&pr, C_PANEL_DIM);
            panel_text(&pr, "Ganan: ");
            panel_set(&pr, color == WHITE ? C_WHITE_TXT : C_BLACK_TXT);
            panel_text(&pr, piece_glyph(color, KING));
            panel_text(&pr, " ");
            panel_text(&pr, color == WHITE ? "BLANCAS" : "NEGRAS");
        }
    } else {
        int color = g->pos.turn;
        panel_set(&pr, C_PANEL_DIM);
        panel_text(&pr, "Turno: ");
        panel_set(&pr, color == WHITE ? C_WHITE_TXT : C_BLACK_TXT);
        panel_text(&pr, piece_glyph(color, KING));
        panel_text(&pr, " ");
        panel_text(&pr, color == WHITE ? "BLANCAS" : "NEGRAS");
    }

    int rw = u8width(right);
    int pad = pr.inner - pr.col - rw;
    if (pad < 0)
        pad = 0;
    panel_spaces(&pr, pad);
    panel_set(&pr, C_ACCENT);
    panel_text(&pr, right);
    panel_end(&pr);
}

static void draw_status_row(Buf *b, Game *g, int x, int y, int w)
{
    PanelRow pr;
    panel_begin(&pr, b, x, y, w);
    panel_set(&pr, C_PANEL_DIM);
    panel_text(&pr, "Estado: ");
    panel_set(&pr, status_color(g));
    panel_text(&pr, status_text(g));
    panel_end(&pr);
}

static void build_captures(const Game *g, int captured_color, char *out, size_t cap)
{
    size_t n = 0;
    int count = 0;
    if (cap == 0)
        return;
    for (int t = PAWN; t <= QUEEN; t++) {
        int c = g->pos.captured[captured_color][t];
        for (int i = 0; i < c && n + 8 < cap; i++) {
            const char *gl = piece_glyph(captured_color, t);
            size_t glen = strlen(gl);
            if (n + glen + 1 > cap)
                break;
            memcpy(out + n, gl, glen);
            n += glen;
            count++;
        }
    }
    if (count == 0) {
        const char *dash = "—";
        size_t dlen = strlen(dash);
        if (dlen + 1 > cap)
            dlen = 0;
        memcpy(out, dash, dlen);
        n = dlen;
    }
    out[n] = 0;
}

static void draw_capture_row(Buf *b, Game *g, int captured_color,
                             const char *label, int x, int y, int w)
{
    PanelRow pr;
    char caps[512];
    build_captures(g, captured_color, caps, sizeof(caps));
    panel_begin(&pr, b, x, y, w);
    panel_set(&pr, C_PANEL_DIM);
    panel_text(&pr, label);
    if (strcmp(caps, "—") == 0)
        panel_set(&pr, C_PANEL_DIM);
    else
        panel_set(&pr, captured_color == WHITE ? C_WHITE_TXT : C_BLACK_TXT);
    panel_text(&pr, caps);
    panel_end(&pr);
}

static void draw_sidebar(Buf *b, Game *g, UI *ui, int x, int y, int w, int h)
{
    (void)ui;
    char title[64];
    if (g->cpu_enabled)
        snprintf(title, sizeof(title), "PARTIDA · CPU");
    else
        snprintf(title, sizeof(title), "PARTIDA · 2 JUGADORES");

    draw_box(b, x, y, w, h, title);
    draw_turn_row(b, g, x, y + 1, w);
    draw_status_row(b, g, x, y + 2, w);
    draw_separator(b, x, y + 3, w, "JUGADAS");

    int move_rows = h - 8;
    if (move_rows < 1)
        move_rows = 1;

    int total_full = (g->hcount + 1) / 2;
    int start_full = total_full - move_rows + 1;
    if (start_full < 1)
        start_full = 1;

    for (int i = 0; i < move_rows; i++) {
        int full = start_full + i;
        int line_y = y + 4 + i;
        if (g->hcount == 0) {
            if (i == 0)
                draw_panel_line(b, x, line_y, w, "  (sin jugadas)", C_PANEL_DIM);
            else
                draw_panel_line(b, x, line_y, w, "", C_PANEL_TEXT);
            continue;
        }
        if (full > total_full) {
            draw_panel_line(b, x, line_y, w, "", C_PANEL_TEXT);
            continue;
        }

        int wi = (full - 1) * 2;
        int bi = wi + 1;
        char line[64];
        const char *wmove = wi < g->hcount ? g->hist[wi].san : "";
        const char *bmove = bi < g->hcount ? g->hist[bi].san : "";
        snprintf(line, sizeof(line), "%2d. %-9s %-9s", full, wmove, bmove);

        int last_full = (g->hcount - 1) / 2 + 1;
        RGB fg = (full == last_full) ? C_ACCENT : C_PANEL_TEXT;
        draw_panel_line(b, x, line_y, w, line, fg);
    }

    int sep_y = y + 4 + move_rows;
    draw_separator(b, x, sep_y, w, "CAPTURAS");
    draw_capture_row(b, g, BLACK, "Blancas: ", x, sep_y + 1, w);
    draw_capture_row(b, g, WHITE, "Negras:  ", x, sep_y + 2, w);
}

static char *result_hint(const Game *g, char *buf, size_t cap)
{
    if (g->thinking) {
        snprintf(buf, cap, "La CPU está pensando...");
    } else if (g->game_over) {
        switch (g->status) {
        case ST_CHECKMATE:
            if (g->winner == WHITE)
                snprintf(buf, cap, "Jaque mate · Ganan las blancas · N nueva");
            else
                snprintf(buf, cap, "Jaque mate · Ganan las negras · N nueva");
            break;
        case ST_STALEMATE:
            snprintf(buf, cap, "Tablas por ahogado · N nueva partida");
            break;
        case ST_DRAW_50:
            snprintf(buf, cap, "Tablas por 50 movimientos · N nueva");
            break;
        case ST_DRAW_MATERIAL:
            snprintf(buf, cap, "Tablas por material insuficiente · N nueva");
            break;
        case ST_DRAW_REPETITION:
            snprintf(buf, cap, "Tablas por repetición · N nueva");
            break;
        default:
            snprintf(buf, cap, "Partida terminada · N nueva");
            break;
        }
    } else if (cap > 0) {
        buf[0] = 0;
    }
    return buf;
}

static void game_hint(const Game *g, UI *ui, char *buf, size_t cap)
{
    if (g->thinking) {
        snprintf(buf, cap, "La CPU está pensando...");
        return;
    }
    if (g->game_over) {
        result_hint(g, buf, cap);
        return;
    }
    if (ui->promo_pending) {
        snprintf(buf, cap, "Elige la pieza de promoción");
        return;
    }
    if (ui->selected >= 0) {
        snprintf(buf, cap, "Elige una casilla destino · Esc para cancelar");
        return;
    }
    if (g->status == ST_CHECK) {
        snprintf(buf, cap, "¡Jaque! Selecciona una pieza");
        return;
    }
    if (g->cpu_enabled) {
        if (g->pos.turn == g->human_color)
            snprintf(buf, cap, "Tu turno · Selecciona una pieza");
        else
            snprintf(buf, cap, "Turno de la CPU");
    } else {
        snprintf(buf, cap, "Turno de las %s · Selecciona una pieza",
                 g->pos.turn == WHITE ? "blancas" : "negras");
    }
}

static void draw_promo(Buf *b, Game *g, UI *ui)
{
    int w = 28;
    int h = 6;
    int x = (COLS - w) / 2;
    int y = (LINES - h) / 2;
    if (x < 1) x = 1;
    if (y < 1) y = 1;

    (void)ui;
    draw_box(b, x, y, w, h, "PROMOCIÓN");

    int color = g->pos.turn;
    char line[128];
    draw_panel_line(b, x, y + 1, w, " Elige pieza:", C_PANEL_TEXT);
    snprintf(line, sizeof(line), "  [D] %s     [T] %s",
             piece_glyph(color, QUEEN), piece_glyph(color, ROOK));
    draw_panel_line(b, x, y + 2, w, line, C_PANEL_TEXT);
    snprintf(line, sizeof(line), "  [A] %s     [C] %s",
             piece_glyph(color, BISHOP), piece_glyph(color, KNIGHT));
    draw_panel_line(b, x, y + 3, w, line, C_PANEL_TEXT);
    draw_panel_line(b, x, y + 4, w, "  Esc cancelar", C_PANEL_DIM);
}

static void draw_footer(Buf *b, Game *g, UI *ui)
{
    (void)g;
    (void)ui;
    char line1[128];
    char line2[128];
    if (unicode_pieces) {
        snprintf(line1, sizeof(line1), "←↑↓→ mover   Enter seleccionar   U deshacer");
    } else {
        snprintf(line1, sizeof(line1), "Flechas mover   Enter seleccionar   U deshacer");
    }
    snprintf(line2, sizeof(line2), "N nueva   M modo   P piezas   Q salir");
    draw_centered(b, LINES - 3, line1, C_FOOT, C_SCREEN, 0);
    draw_centered(b, LINES - 2, line2, C_FOOT, C_SCREEN, 0);
}

static void render_game(Game *g, UI *ui)
{
    Buf b = {0};
    char hint[256];

    buf_append(&b, "\x1b[0m");
    b_sgr(&b, C_SCREEN, C_SCREEN, 0);
    buf_append(&b, "\x1b[2J\x1b[H");

    draw_frame(&b);

    if (unicode_pieces)
        draw_centered(&b, 1, "♞  AJEDREZ  ♞", C_TITLE, C_SCREEN, 1);
    else
        draw_centered(&b, 1, "AJEDREZ", C_TITLE, C_SCREEN, 1);

    game_hint(g, ui, hint, sizeof(hint));
    draw_centered(&b, 2, hint, g->game_over ? C_ACCENT : C_SUB, C_SCREEN, 0);

    int left = imax(2, (COLS - 56) / 2);
    int board_x = left + 3;
    int board_y = 4;
    int sidebar_x = left + 22;
    int sidebar_h = LINES - 6;
    if (sidebar_h < 8)
        sidebar_h = 8;

    draw_board(&b, g, ui, board_x, board_y);
    draw_sidebar(&b, g, ui, sidebar_x, 3, 34, sidebar_h);
    draw_footer(&b, g, ui);

    if (ui->promo_pending)
        draw_promo(&b, g, ui);

    buf_append(&b, "\x1b[0m");
    fwrite(b.s, 1, b.len, stdout);
    fflush(stdout);
    buf_free(&b);
}

static void render_too_small(void)
{
    Buf b = {0};
    char line[128];
    buf_append(&b, "\x1b[0m");
    b_sgr(&b, C_SCREEN, C_SCREEN, 0);
    buf_append(&b, "\x1b[2J\x1b[H");

    if (LINES >= 3 && COLS >= 20)
        draw_frame(&b);

    draw_centered(&b, imax(1, LINES / 2 - 3), "TERMINAL DEMASIADO PEQUEÑA",
                  C_ACCENT, C_SCREEN, 1);
    draw_centered(&b, imax(2, LINES / 2 - 1), "Mínimo: 60 columnas × 20 filas",
                  C_SUB, C_SCREEN, 0);
    snprintf(line, sizeof(line), "Actual: %d × %d", COLS, LINES);
    draw_centered(&b, imax(3, LINES / 2), line, C_SUB, C_SCREEN, 0);
    draw_centered(&b, imax(4, LINES / 2 + 2), "Amplía la ventana o pulsa Q",
                  C_FOOT, C_SCREEN, 0);

    buf_append(&b, "\x1b[0m");
    fwrite(b.s, 1, b.len, stdout);
    fflush(stdout);
    buf_free(&b);
}

static void render_menu(void)
{
    Buf b = {0};
    int deco_y = imax(1, (LINES - 16) / 2);
    int title_y = deco_y + 2;
    int sub_y = title_y + 1;
    int panel_y = sub_y + 2;
    int panel_w = 46;
    int panel_h = 9;
    int panel_x = (COLS - panel_w) / 2;
    if (panel_x < 1) panel_x = 1;

    buf_append(&b, "\x1b[0m");
    b_sgr(&b, C_SCREEN, C_SCREEN, 0);
    buf_append(&b, "\x1b[2J\x1b[H");

    draw_frame(&b);
    draw_centered(&b, deco_y, "♜ ♞ ♝ ♛ ♚ ♝ ♞ ♜", C_FRAME, C_SCREEN, 0);
    draw_centered(&b, title_y, "♞  AJEDREZ  ♞", C_TITLE, C_SCREEN, 1);
    draw_centered(&b, sub_y, "TUI · C · ncurses", C_SUB, C_SCREEN, 0);

    draw_box(&b, panel_x, panel_y, panel_w, panel_h, "NUEVA PARTIDA");

    draw_panel_line(&b, panel_x, panel_y + 1, panel_w, "", C_PANEL_TEXT);
    draw_panel_line(&b, panel_x, panel_y + 2, panel_w,
                    "  1   Blancas  vs  CPU", C_PANEL_TEXT);
    draw_panel_line(&b, panel_x, panel_y + 3, panel_w,
                    "  2   Negras   vs  CPU", C_PANEL_TEXT);
    draw_panel_line(&b, panel_x, panel_y + 4, panel_w,
                    "  3   Dos jugadores", C_PANEL_TEXT);
    draw_panel_line(&b, panel_x, panel_y + 5, panel_w, "", C_PANEL_TEXT);
    draw_panel_line(&b, panel_x, panel_y + 6, panel_w,
                    "  Q   Salir", C_PANEL_DIM);
    draw_panel_line(&b, panel_x, panel_y + 7, panel_w, "", C_PANEL_TEXT);

    draw_centered(&b, LINES - 2, "Pulsa 1, 2, 3 o Q", C_FOOT, C_SCREEN, 0);

    buf_append(&b, "\x1b[0m");
    fwrite(b.s, 1, b.len, stdout);
    fflush(stdout);
    buf_free(&b);
}

static int run_menu(void)
{
    for (;;) {
        if (COLS < 60 || LINES < 20) {
            render_too_small();
            int ch = term_getch();
            if (ch == 'q' || ch == 'Q')
                return -1;
            if (ch == KEY_RESIZE) {
                term_update_size();
                continue;
            }
            continue;
        }
        render_menu();
        int ch = term_getch();
        if (ch == KEY_RESIZE) {
            term_update_size();
            continue;
        }
        if (ch == '1') return 0;
        if (ch == '2') return 1;
        if (ch == '3') return 2;
        if (ch == 'q' || ch == 'Q') return -1;
    }
}

static void clear_selection(UI *ui)
{
    ui->selected = -1;
    memset(ui->target, 0, sizeof(ui->target));
    memset(ui->capture, 0, sizeof(ui->capture));
}

static void init_ui(UI *ui, const Game *g)
{
    memset(ui, 0, sizeof(*ui));
    ui->selected = -1;
    if (g->flip) {
        ui->cursor_dr = 6;
        ui->cursor_dc = 3;
    } else {
        ui->cursor_dr = 6;
        ui->cursor_dc = 4;
    }
    ui->dirty = 1;
}

static void select_square(Game *g, UI *ui, int s)
{
    ui->selected = s;
    memset(ui->target, 0, sizeof(ui->target));
    memset(ui->capture, 0, sizeof(ui->capture));

    Move moves[MAX_MOVES];
    int n = 0;
    generate_moves(&g->pos, moves, &n, g->pos.turn);
    for (int i = 0; i < n; i++) {
        if (moves[i].from == s) {
            ui->target[moves[i].to] = 1;
            if (moves[i].flags & MF_CAPTURE)
                ui->capture[moves[i].to] = 1;
        }
    }
    ui->dirty = 1;
}

static int disp_to_board(const Game *g, int dr, int dc)
{
    int br = g->flip ? 7 - dr : dr;
    int bc = g->flip ? 7 - dc : dc;
    return sq(br, bc);
}

static void handle_enter(Game *g, UI *ui)
{
    if (g->game_over)
        return;
    if (g->cpu_enabled && g->pos.turn != g->human_color)
        return;

    int s = disp_to_board(g, ui->cursor_dr, ui->cursor_dc);
    if (ui->selected < 0) {
        Piece q = g->pos.b[s];
        if (q.type != EMPTY && q.color == g->pos.turn)
            select_square(g, ui, s);
        return;
    }

    if (s == ui->selected) {
        clear_selection(ui);
        ui->dirty = 1;
        return;
    }

    if (ui->target[s]) {
        Move cand[4];
        int cn = 0;
        Move legal[MAX_MOVES];
        int ln = 0;
        generate_moves(&g->pos, legal, &ln, g->pos.turn);
        for (int i = 0; i < ln; i++) {
            if (legal[i].from == ui->selected && legal[i].to == s) {
                if (cn < 4)
                    cand[cn++] = legal[i];
            }
        }
        if (cn == 0) {
            clear_selection(ui);
            ui->dirty = 1;
        } else if (cn == 1) {
            commit_move(g, cand[0]);
            clear_selection(ui);
            ui->dirty = 1;
        } else {
            ui->promo_pending = 1;
            ui->promo_from = ui->selected;
            ui->promo_to = s;
            ui->promo_count = cn;
            memcpy(ui->promo_moves, cand, sizeof(Move) * (size_t)cn);
            ui->dirty = 1;
        }
        return;
    }

    Piece q = g->pos.b[s];
    if (q.type != EMPTY && q.color == g->pos.turn) {
        select_square(g, ui, s);
    } else {
        clear_selection(ui);
        ui->dirty = 1;
    }
}

static void handle_promo_key(Game *g, UI *ui, int ch)
{
    if (ch == 27) {
        ui->promo_pending = 0;
        ui->dirty = 1;
        return;
    }

    int promo = 0;
    switch (tolower((unsigned char)ch)) {
    case 'd': promo = QUEEN; break;
    case 't': promo = ROOK; break;
    case 'a': promo = BISHOP; break;
    case 'c': promo = KNIGHT; break;
    default: return;
    }

    for (int i = 0; i < ui->promo_count; i++) {
        if (ui->promo_moves[i].promo == promo) {
            commit_move(g, ui->promo_moves[i]);
            ui->promo_pending = 0;
            clear_selection(ui);
            ui->dirty = 1;
            return;
        }
    }
}

static void undo_for_human(Game *g, UI *ui)
{
    if (g->hcount == 0)
        return;
    if (g->cpu_enabled && g->hcount < 2)
        return;

    int n = 1;
    if (g->cpu_enabled && g->pos.turn == g->human_color)
        n = 2;

    for (int i = 0; i < n; i++) {
        if (!undo_one(g))
            break;
    }
    ui->promo_pending = 0;
    clear_selection(ui);
    ui->dirty = 1;
}

static void reset_game(Game *g, UI *ui)
{
    int mode;
    if (!g->cpu_enabled)
        mode = 2;
    else
        mode = (g->human_color == WHITE) ? 0 : 1;
    init_game(g, mode);
    init_ui(ui, g);
}

static void game_loop(Game *g, UI *ui)
{
    int running = 1;

    while (running) {
        if (COLS < 60 || LINES < 20) {
            render_too_small();
            int ch = term_getch();
            if (ch == 'q' || ch == 'Q') {
                running = 0;
                break;
            }
            if (ch == KEY_RESIZE) {
                term_update_size();
                ui->dirty = 1;
            }
            continue;
        }

        if (g->cpu_enabled && !g->game_over &&
            g->pos.turn != g->human_color) {
            g->thinking = 1;
            render_game(g, ui);

            term_sleep(280);

            Move m;
            int nodes = 0;
            clock_t start = clock();
            int found = choose_cpu_move(&g->pos, &m, &nodes);
            double elapsed = (double)(clock() - start) / CLOCKS_PER_SEC;
            if (found)
                commit_move(g, m);
            if (elapsed < 0.35)
                term_sleep((int)((0.35 - elapsed) * 1000.0));

            g->thinking = 0;
            ui->promo_pending = 0;
            clear_selection(ui);
            ui->dirty = 1;
            continue;
        }

        g->thinking = 0;

        if (ui->dirty) {
            render_game(g, ui);
            ui->dirty = 0;
        }

        int ch = term_getch();
        if (ch == KEY_RESIZE) {
            term_update_size();
            ui->dirty = 1;
            continue;
        }

        if (ui->promo_pending) {
            handle_promo_key(g, ui, ch);
            continue;
        }

        switch (ch) {
        case KEY_UP:
            if (ui->cursor_dr > 0) ui->cursor_dr--;
            ui->dirty = 1;
            break;
        case KEY_DOWN:
            if (ui->cursor_dr < 7) ui->cursor_dr++;
            ui->dirty = 1;
            break;
        case KEY_LEFT:
            if (ui->cursor_dc > 0) ui->cursor_dc--;
            ui->dirty = 1;
            break;
        case KEY_RIGHT:
            if (ui->cursor_dc < 7) ui->cursor_dc++;
            ui->dirty = 1;
            break;
        case '\n':
        case '\r':
        case KEY_ENTER:
            handle_enter(g, ui);
            break;
        case 27:
            if (ui->selected >= 0) {
                clear_selection(ui);
                ui->dirty = 1;
            }
            break;
        case 'u':
        case 'U':
            undo_for_human(g, ui);
            break;
        case 'n':
        case 'N':
            reset_game(g, ui);
            break;
        case 'm':
        case 'M':
            if (!g->game_over) {
                g->cpu_enabled = !g->cpu_enabled;
                ui->dirty = 1;
            }
            break;
        case 'p':
        case 'P':
            unicode_pieces = !unicode_pieces;
            ui->dirty = 1;
            break;
        case 'q':
        case 'Q':
            running = 0;
            break;
        default:
            break;
        }
    }
}

#ifdef _WIN32
static void setup_windows_console(void)
{
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode;
    if (GetConsoleMode(out, &mode))
        SetConsoleMode(out, mode | ENABLE_PROCESSED_OUTPUT |
                            ENABLE_VIRTUAL_TERMINAL_PROCESSING);
}
#endif

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--perft") == 0) {
        run_perft_tests();
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--bench") == 0) {
        srand((unsigned)time(NULL));
        run_bench();
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--moves") == 0) {
        run_moves();
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--smoke") == 0) {
#ifdef _WIN32
        setup_windows_console();
#endif
        term_init();
        render_menu();
        Game sg;
        UI su;
        init_game(&sg, 2);
        init_ui(&su, &sg);
        render_game(&sg, &su);
        fflush(stdout);
        term_sleep(100);
        term_shutdown();
        return 0;
    }

    srand((unsigned)time(NULL));

#ifdef _WIN32
    setup_windows_console();
#endif
    term_init();

    int mode = run_menu();
    if (mode < 0) {
        term_shutdown();
        return 0;
    }

    Game g;
    UI ui;
    init_game(&g, mode);
    init_ui(&ui, &g);

    game_loop(&g, &ui);

    term_shutdown();
    return 0;
}
