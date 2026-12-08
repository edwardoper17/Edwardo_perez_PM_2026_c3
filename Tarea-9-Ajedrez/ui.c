#define _XOPEN_SOURCE 700

#include <ctype.h>
#include <locale.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <wchar.h>

#include <ncursesw/curses.h>

#include "chess.h"

#define MAX_HIST 1024

enum {
    CP_LIGHT_W = 1, CP_LIGHT_B, CP_DARK_W, CP_DARK_B,
    CP_CUR_E, CP_CUR_P,
    CP_SEL_E, CP_SEL_P,
    CP_MOV_E, CP_MOV_P,
    CP_CAP_P,
    CP_TEXT, CP_TITLE, CP_DIM, CP_CHECK, CP_GOOD, CP_BAD
};

static Position pos;
static Move history[MAX_HIST];
static Undo undos[MAX_HIST];
static char hist_str[MAX_HIST][24];
static int hist_count = 0;

static int cursor_f = 4, cursor_r = 1;   /* board coords: rank 0 = rank 1 */
static int sel_f = 0, sel_r = 0, has_sel = 0;
static Move sel_moves[64];
static int sel_count = 0;

static int board_flip = 0;
static int use_unicode = 1;
static int ai_enabled = 0;
static int game_over = 0;
static int thinking = 0;

/* ------------------------------------------------------------------ */
/* Rendering helpers                                                   */
/* ------------------------------------------------------------------ */

static const wchar_t *piece_wchar(char c) {
    switch (c) {
    case 'K': return L"\u2654";
    case 'Q': return L"\u2655";
    case 'R': return L"\u2656";
    case 'B': return L"\u2657";
    case 'N': return L"\u2658";
    case 'P': return L"\u2659";
    case 'k': return L"\u265A";
    case 'q': return L"\u265B";
    case 'r': return L"\u265C";
    case 'b': return L"\u265D";
    case 'n': return L"\u265E";
    case 'p': return L"\u265F";
    }
    return L" ";
}

static void init_colors(void) {
    int defbg = COLOR_BLACK;
    int bg_light, bg_dark, fg_white, fg_black, cur, sel, mov, cap;

    start_color();
    if (use_default_colors() == OK) defbg = -1;

    if (COLORS >= 256) {
        bg_light = 137; bg_dark = 66;
        fg_white = 231; fg_black = 16;
        cur = 220; sel = 214; mov = 46; cap = 196;
    } else {
        bg_light = COLOR_YELLOW; bg_dark = COLOR_BLUE;
        fg_white = COLOR_WHITE; fg_black = COLOR_BLACK;
        cur = COLOR_CYAN; sel = COLOR_MAGENTA;
        mov = COLOR_GREEN; cap = COLOR_RED;
    }

    init_pair(CP_LIGHT_W, fg_white, bg_light);
    init_pair(CP_LIGHT_B, fg_black, bg_light);
    init_pair(CP_DARK_W, fg_white, bg_dark);
    init_pair(CP_DARK_B, fg_black, bg_dark);
    init_pair(CP_CUR_E, fg_black, cur);
    init_pair(CP_CUR_P, fg_black, cur);
    init_pair(CP_SEL_E, fg_black, sel);
    init_pair(CP_SEL_P, fg_black, sel);
    init_pair(CP_MOV_E, fg_black, mov);
    init_pair(CP_MOV_P, fg_black, mov);
    init_pair(CP_CAP_P, COLOR_WHITE, cap);
    init_pair(CP_TEXT, COLOR_WHITE, defbg);
    init_pair(CP_TITLE, COLOR_CYAN, defbg);
    init_pair(CP_DIM, COLOR_WHITE, defbg);
    init_pair(CP_CHECK, COLOR_RED, defbg);
    init_pair(CP_GOOD, COLOR_GREEN, defbg);
    init_pair(CP_BAD, COLOR_RED, defbg);
}

static int base_pair(int light, char pc) {
    if (pc == ' ') return light ? CP_LIGHT_B : CP_DARK_B;
    if (is_white_piece(pc)) return light ? CP_LIGHT_W : CP_DARK_W;
    return light ? CP_LIGHT_B : CP_DARK_B;
}

static void put_cell(int y, int x, int pair, int bold, char piece, int dot) {
    attrset(COLOR_PAIR(pair) | (bold ? A_BOLD : 0));

    /* Paint the whole 3-column cell first so the background is uniform,
       then draw the glyph (works whether it renders 1 or 2 columns wide). */
    mvaddstr(y, x, "   ");
    if (piece == ' ') {
        if (dot) mvaddwstr(y, x + 1, L"\u00B7");
    } else if (use_unicode) {
        mvaddwstr(y, x + 1, piece_wchar(piece));
    } else {
        mvaddch(y, x + 1, (chtype)toupper((unsigned char)piece));
    }

    attrset(A_NORMAL);
}

/* ------------------------------------------------------------------ */
/* Game state helpers                                                  */
/* ------------------------------------------------------------------ */

static void compute_sel_moves(void) {
    Move all[MAX_MOVES];
    int n = generate_legal(&pos, all);
    int i;
    sel_count = 0;
    for (i = 0; i < n; i++) {
        if (all[i].from == sel_r * 8 + sel_f)
            sel_moves[sel_count++] = all[i];
    }
}

static int is_legal_target(int f, int r) {
    int to = r * 8 + f, i;
    for (i = 0; i < sel_count; i++)
        if (sel_moves[i].to == to) return 1;
    return 0;
}

static void apply_move(Move m) {
    char note[24];
    Undo u;

    if (hist_count >= MAX_HIST) return;

    move_notation(&pos, m, note);
    make_move(&pos, m, &u);

    history[hist_count] = m;
    undos[hist_count] = u;
    snprintf(hist_str[hist_count], sizeof(hist_str[0]), "%s", note);
    hist_count++;

    has_sel = 0;
    sel_count = 0;
    game_over = game_status(&pos) >= 2;
}

static void undo_move(void) {
    int times = (ai_enabled && hist_count >= 2) ? 2 : 1;
    int k;
    for (k = 0; k < times && hist_count > 0; k++) {
        hist_count--;
        unmake_move(&pos, history[hist_count], &undos[hist_count]);
    }
    has_sel = 0;
    sel_count = 0;
    game_over = 0;
}

static void new_game(void) {
    position_start(&pos);
    hist_count = 0;
    has_sel = 0;
    sel_count = 0;
    game_over = 0;
    thinking = 0;
    cursor_f = 4;
    cursor_r = 1;
}

static char ask_promotion(void) {
    int maxy, maxx;
    getmaxyx(stdscr, maxy, maxx);
    (void)maxx;

    attrset(COLOR_PAIR(CP_TITLE) | A_BOLD);
    mvaddstr(maxy - 2, 3, "Promocion (Q/R/B/N): ");
    attrset(A_NORMAL);
    refresh();

    for (;;) {
        int ch = getch();
        if (ch == ERR) continue;
        ch = tolower(ch);
        if (ch == 'q' || ch == 'r' || ch == 'b' || ch == 'n')
            return (char)ch;
        if (ch == 27) return 'q';
    }
}

static void do_move_to(int to) {
    int is_promo = 0, i;
    char pr = 0;

    for (i = 0; i < sel_count; i++) {
        if (sel_moves[i].to == to && sel_moves[i].promo) {
            is_promo = 1;
            break;
        }
    }
    if (is_promo) pr = ask_promotion();

    for (i = 0; i < sel_count; i++) {
        if (sel_moves[i].to == to &&
            (!is_promo || sel_moves[i].promo == pr)) {
            apply_move(sel_moves[i]);
            return;
        }
    }
}

static void handle_select(void) {
    int s, i, found;
    char pc;

    if (game_over) return;

    if (!has_sel) {
        s = cursor_r * 8 + cursor_f;
        pc = pos.board[s];
        if (pc != ' ' && is_side(pc, pos.side)) {
            has_sel = 1;
            sel_f = cursor_f;
            sel_r = cursor_r;
            compute_sel_moves();
        }
        return;
    }

    s = cursor_r * 8 + cursor_f;
    found = 0;
    for (i = 0; i < sel_count; i++) {
        if (sel_moves[i].to == s) {
            found = 1;
            break;
        }
    }
    if (found) {
        do_move_to(s);
        return;
    }

    pc = pos.board[s];
    if (pc != ' ' && is_side(pc, pos.side)) {
        sel_f = cursor_f;
        sel_r = cursor_r;
        compute_sel_moves();
    } else {
        has_sel = 0;
        sel_count = 0;
    }
}

static void move_cursor(int df, int dr) {
    int nf = cursor_f + df, nr = cursor_r + dr;
    if (nf < 0) nf = 0;
    if (nf > 7) nf = 7;
    if (nr < 0) nr = 0;
    if (nr > 7) nr = 7;
    cursor_f = nf;
    cursor_r = nr;
}

/* ------------------------------------------------------------------ */
/* Drawing                                                             */
/* ------------------------------------------------------------------ */

static void draw_board(void) {
    const int top = 3, left = 3;
    int dr, dc;

    for (dr = 0; dr < 8; dr++) {
        int y = top + dr;
        int r = board_flip ? dr : 7 - dr;

        attrset(COLOR_PAIR(CP_DIM));
        mvaddch(y, left - 1, (chtype)('1' + r));
        attrset(A_NORMAL);

        for (dc = 0; dc < 8; dc++) {
            int f = board_flip ? 7 - dc : dc;
            int s = r * 8 + f;
            char pc = pos.board[s];
            int light = ((f + r) & 1);
            int pair, bold = 0, dot = 0;

            if (has_sel && f == sel_f && r == sel_r) {
                pair = (pc == ' ') ? CP_SEL_E : CP_SEL_P;
                bold = 1;
            } else if (f == cursor_f && r == cursor_r) {
                pair = (pc == ' ') ? CP_CUR_E : CP_CUR_P;
                bold = 1;
            } else if (has_sel && is_legal_target(f, r)) {
                if (pc != ' ') {
                    pair = CP_CAP_P;
                } else {
                    pair = CP_MOV_E;
                    dot = 1;
                }
                bold = 1;
            } else {
                pair = base_pair(light, pc);
            }

            put_cell(y, left + dc * 3, pair, bold, pc, dot);
        }
    }

    for (dc = 0; dc < 8; dc++) {
        int f = board_flip ? 7 - dc : dc;
        attrset(COLOR_PAIR(CP_DIM));
        mvaddch(top + 8, left + dc * 3 + 1, (chtype)('a' + f));
        attrset(A_NORMAL);
    }
}

static void status_text(char *buf, int n) {
    int st;
    if (thinking) {
        snprintf(buf, n, "IA pensando...");
        return;
    }
    st = game_status(&pos);
    switch (st) {
    case 2:
        snprintf(buf, n, "Jaque mate: ganan %s",
                 pos.side == 'w' ? "negras" : "blancas");
        break;
    case 3:
        snprintf(buf, n, "Tablas: rey ahogado");
        break;
    case 4:
        snprintf(buf, n, "Tablas");
        break;
    case 1:
        snprintf(buf, n, "Jaque");
        break;
    default:
        snprintf(buf, n, "En juego");
        break;
    }
}

static void draw_panel(int top, int px, int maxy) {
    int y = top, i, start;
    char buf[160];

    attrset(COLOR_PAIR(CP_TITLE) | A_BOLD);
    mvaddstr(y, px, "AJEDREZ  (TUI)");
    attrset(A_NORMAL);
    y += 2;

    mvaddstr(y, px, "Turno: ");
    attrset(COLOR_PAIR(CP_TEXT) | A_BOLD);
    addstr(pos.side == 'w' ? "Blancas" : "Negras");
    attrset(A_NORMAL);
    y++;

    status_text(buf, sizeof(buf));
    attrset(COLOR_PAIR(game_over ? CP_BAD : CP_CHECK) | A_BOLD);
    mvprintw(y, px, "Estado: %s", buf);
    attrset(A_NORMAL);
    y++;

    mvprintw(y, px, "Modo: %s", ai_enabled ? "vs IA (negras)" : "2 jugadores");
    y++;
    mvprintw(y, px, "Cursor: %c%d", 'a' + cursor_f, cursor_r + 1);
    y++;
    mvprintw(y, px, "Glifos: %s", use_unicode ? "Unicode" : "Letras");
    y += 2;

    if (y < maxy) {
        attrset(COLOR_PAIR(CP_TITLE) | A_BOLD);
        mvaddstr(y, px, "Movimientos:");
        attrset(A_NORMAL);
        y++;
    }

    start = (hist_count > 12) ? hist_count - 12 : 0;
    for (i = start; i < hist_count && y < maxy - 6; i++) {
        int num = i / 2 + 1;
        if (i % 2 == 0)
            mvprintw(y, px, "%d. %s", num, hist_str[i]);
        else
            mvprintw(y, px, "%d... %s", num, hist_str[i]);
        y++;
    }

    y = maxy - 6;
    attrset(COLOR_PAIR(CP_DIM));
    if (y >= 0) mvaddstr(y++, px, "Flechas/WASD  mover");
    if (y < maxy) mvaddstr(y++, px, "Enter        seleccionar");
    if (y < maxy) mvaddstr(y++, px, "u deshacer  n nueva");
    if (y < maxy) mvaddstr(y++, px, "c IA  g glifos  f girar");
    if (y < maxy) mvaddstr(y++, px, "q salir");
    attrset(A_NORMAL);
}

static void draw(void) {
    int maxy, maxx;

    erase();
    getmaxyx(stdscr, maxy, maxx);

    if (maxx < 58 || maxy < 18) {
        attrset(COLOR_PAIR(CP_BAD) | A_BOLD);
        mvaddstr(0, 0, "Ventana muy pequena (minimo 58x18). Agranda la terminal.");
        attrset(A_NORMAL);
        return;
    }

    attrset(COLOR_PAIR(CP_TITLE) | A_BOLD);
    mvaddstr(0, 3, "=== AJEDREZ ===");
    attrset(A_NORMAL);

    draw_board();
    draw_panel(3, 30, maxy);
}

/* ------------------------------------------------------------------ */
/* AI                                                                  */
/* ------------------------------------------------------------------ */

static void maybe_ai(void) {
    Move m;

    if (!ai_enabled || game_over) return;
    if (pos.side != 'b') return;

    thinking = 1;
    draw();
    refresh();
    napms(120);

    m = ai_best_move(&pos, 3);
    thinking = 0;
    apply_move(m);
}

/* ------------------------------------------------------------------ */
/* Main                                                                */
/* ------------------------------------------------------------------ */

static int dir_exists(const char *p) {
    struct stat st;
    return stat(p, &st) == 0 && (st.st_mode & S_IFDIR) != 0;
}

static void set_env(const char *name, const char *value) {
    size_t len = strlen(name) + 1 + strlen(value) + 1;
    char *s = (char *)malloc(len);
    if (!s) return;
    snprintf(s, len, "%s=%s", name, value);
    _putenv(s); /* intentionally not freed: the CRT may keep the pointer */
}

static void setup_terminal_env(void) {
    if (!getenv("TERM")) set_env("TERM", "xterm-256color");
    if (!getenv("TERMINFO") && !getenv("TERMINFO_DIRS")) {
        const char *paths[] = {
            "C:/msys64/mingw64/share/terminfo",
            "C:/msys64/usr/share/terminfo",
            "C:/msys64/mingw64/lib/terminfo",
            "C:/msys64/usr/lib/terminfo",
            NULL
        };
        int i;
        for (i = 0; paths[i]; i++) {
            if (dir_exists(paths[i])) {
                set_env("TERMINFO", paths[i]);
                break;
            }
        }
    }
}

int main(int argc, char **argv) {
    int running = 1;
    int smoke = 0;

    setlocale(LC_ALL, "");

    if (argc > 1 &&
        (strcmp(argv[1], "--selftest") == 0 || strcmp(argv[1], "-t") == 0))
        return chess_selftest();
    if (argc > 1 && strcmp(argv[1], "--smoke") == 0)
        smoke = 1;

    srand((unsigned)time(NULL));
    setup_terminal_env();
    position_start(&pos);

    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);
    if (has_colors()) init_colors();

    while (running) {
        int ch;

        draw();
        refresh();

        if (smoke) {
            napms(200);
            break;
        }

        ch = getch();
        if (ch == ERR) continue;

        switch (ch) {
        case 'q':
        case 'Q':
            running = 0;
            break;
        case KEY_UP:
        case 'k':
        case 'w':
            move_cursor(0, board_flip ? -1 : 1);
            break;
        case KEY_DOWN:
        case 'j':
        case 's':
            move_cursor(0, board_flip ? 1 : -1);
            break;
        case KEY_LEFT:
        case 'h':
        case 'a':
            move_cursor(board_flip ? 1 : -1, 0);
            break;
        case KEY_RIGHT:
        case 'l':
        case 'd':
            move_cursor(board_flip ? -1 : 1, 0);
            break;
        case '\n':
        case '\r':
        case KEY_ENTER:
        case ' ':
            handle_select();
            break;
        case 27:
            has_sel = 0;
            sel_count = 0;
            break;
        case 'u':
        case 'U':
            undo_move();
            break;
        case 'n':
        case 'N':
            new_game();
            break;
        case 'c':
        case 'C':
            ai_enabled = !ai_enabled;
            break;
        case 'g':
        case 'G':
            use_unicode = !use_unicode;
            break;
        case 'f':
        case 'F':
            board_flip = !board_flip;
            break;
        default:
            break;
        }

        if (running) maybe_ai();
    }

    endwin();
    return 0;
}
