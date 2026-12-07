#define _XOPEN_SOURCE 700

#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <ncursesw/curses.h>

#define WIN_SCORE   7
#define FRAME_MS    20
#define PADDLE_MIN  3

enum { ST_MENU, ST_PLAY, ST_PAUSE, ST_OVER };

#define ABS(x) ((x) < 0 ? -(x) : (x))

typedef struct {
    int rows, cols;
    int top, bottom, left, right;
    int fh, fw;
    int pcol, acol;
    int ph;
} Layout;

static Layout L;
static int    playerTop;
static double aiTop;
static double bx, by, bvx, bvy;
static int    scoreP, scoreA;
static int    state;
static int    serveDelay;
static int    serveDir;

static void layout(void)
{
    getmaxyx(stdscr, L.rows, L.cols);
    L.top    = 2;
    L.bottom = L.rows - 3;
    L.left   = 2;
    L.right  = L.cols - 3;
    L.fh = L.bottom - L.top + 1;
    L.fw = L.right - L.left + 1;
    L.pcol = L.left + 1;
    L.acol = L.right - 1;
    L.ph = L.fh / 5;
    if (L.ph < PADDLE_MIN) L.ph = PADDLE_MIN;
    if (L.ph > L.fh - 2)   L.ph = L.fh - 2;
    if (L.ph < 1)          L.ph = 1;
}

static void clamp_paddles(void)
{
    int maxTop = L.bottom - L.ph + 1;
    if (playerTop < L.top)   playerTop = L.top;
    if (playerTop > maxTop)  playerTop = maxTop;
    if (aiTop < L.top)       aiTop = L.top;
    if (aiTop > maxTop)      aiTop = maxTop;
}

static void reset_ball(int dir)
{
    bx = (L.left + L.right) / 2.0;
    by = (L.top + L.bottom) / 2.0;
    bvx = 0.0;
    bvy = 0.0;
    serveDelay = 30;
    serveDir = dir;
}

static void reset_game(void)
{
    scoreP = 0;
    scoreA = 0;
    playerTop = L.top + (L.fh - L.ph) / 2;
    aiTop = (double)playerTop;
    reset_ball((rand() & 1) ? 1 : -1);
    serveDelay = 45;
    state = ST_PLAY;
}

static void bounce(double *vx, double rel)
{
    double sp = ABS(*vx) * 1.07 + 0.02;
    if (sp > 2.2) sp = 2.2;
    *vx = sp;
    if (rel < -1) rel = -1;
    if (rel > 1) rel = 1;
    bvy = rel * sp * 0.85;
}

static void update(void)
{
    if (state != ST_PLAY) return;

    double target;
    if (bvx > 0) {
        target = by - L.ph / 2.0 + ((rand() % 3) - 1) * 0.4;
    } else {
        target = L.top + (L.fh - L.ph) / 2.0;
    }
    double diff = target - aiTop;
    double step = 0.55;
    if (diff > step)       aiTop += step;
    else if (diff < -step) aiTop -= step;
    else                   aiTop = target;

    clamp_paddles();

    if (serveDelay > 0) {
        serveDelay--;
        if (serveDelay == 0) {
            bvx = serveDir * 0.8;
            bvy = ((rand() % 3) - 1) * 0.22;
        }
        return;
    }

    bx += bvx;
    by += bvy;

    if (by <= L.top)    { by = L.top;    bvy = ABS(bvy); }
    if (by >= L.bottom) { by = L.bottom; bvy = -ABS(bvy); }

    int iy = (int)(by + 0.5);

    if (bvx < 0 && bx <= L.pcol + 1.5 && bx >= L.pcol - 0.5) {
        int pbot = playerTop + L.ph - 1;
        if (iy >= playerTop && iy <= pbot) {
            double rel = (by - (playerTop + L.ph / 2.0)) / (L.ph / 2.0);
            bx = L.pcol + 2.0;
            bounce(&bvx, rel);
            if (bvx < 0) bvx = -bvx;
        }
    }

    if (bvx > 0 && bx >= L.acol - 1.5 && bx <= L.acol + 0.5) {
        int atop = (int)(aiTop + 0.5);
        int abot = atop + L.ph - 1;
        if (iy >= atop && iy <= abot) {
            double rel = (by - (aiTop + L.ph / 2.0)) / (L.ph / 2.0);
            bx = L.acol - 2.0;
            bounce(&bvx, rel);
            if (bvx > 0) bvx = -bvx;
        }
    }

    if (bx < L.left) {
        scoreA++;
        if (scoreA >= WIN_SCORE) { state = ST_OVER; return; }
        reset_ball(-1);
    } else if (bx > L.right) {
        scoreP++;
        if (scoreP >= WIN_SCORE) { state = ST_OVER; return; }
        reset_ball(1);
    }
}

static void center_text(int row, const char *s)
{
    int x = (L.cols - (int)strlen(s)) / 2;
    if (x < 0) x = 0;
    if (row < 0) row = 0;
    if (row >= L.rows) row = L.rows - 1;
    attron(COLOR_PAIR(7) | A_BOLD);
    mvprintw(row, x, "%s", s);
    attroff(COLOR_PAIR(7) | A_BOLD);
}

static void draw_border(void)
{
    int r, c;
    attron(COLOR_PAIR(1) | A_BOLD);
    mvaddch(1, 1, ACS_ULCORNER);
    mvaddch(1, L.cols - 2, ACS_URCORNER);
    mvaddch(L.rows - 2, 1, ACS_LLCORNER);
    mvaddch(L.rows - 2, L.cols - 2, ACS_LRCORNER);
    for (c = 2; c <= L.cols - 3; c++) {
        mvaddch(1, c, ACS_HLINE);
        mvaddch(L.rows - 2, c, ACS_HLINE);
    }
    for (r = 2; r <= L.rows - 3; r++) {
        mvaddch(r, 1, ACS_VLINE);
        mvaddch(r, L.cols - 2, ACS_VLINE);
    }
    attroff(COLOR_PAIR(1) | A_BOLD);
}

static void render(void)
{
    char sbuf[96];
    int mid, r, pbot, atop, abot, bix, biy;
    const char *help = " W/S o flechas | ESPACIO | R | Q ";

    erase();
    draw_border();

    mid = (L.left + L.right) / 2;
    attron(COLOR_PAIR(6));
    for (r = L.top; r <= L.bottom; r += 2) mvaddch(r, mid, ACS_VLINE);
    attroff(COLOR_PAIR(6));

    snprintf(sbuf, sizeof sbuf, "JUGADOR %d : %d IA", scoreP, scoreA);
    attron(COLOR_PAIR(7) | A_BOLD);
    mvprintw(0, (L.cols - (int)strlen(sbuf)) / 2, "%s", sbuf);
    attroff(COLOR_PAIR(7) | A_BOLD);

    pbot = playerTop + L.ph;
    if (pbot > L.bottom + 1) pbot = L.bottom + 1;
    attron(COLOR_PAIR(2) | A_BOLD);
    for (r = playerTop; r < pbot; r++)
        if (r >= L.top && r <= L.bottom) mvaddch(r, L.pcol, ACS_VLINE);
    attroff(COLOR_PAIR(2) | A_BOLD);

    atop = (int)(aiTop + 0.5);
    abot = atop + L.ph;
    if (abot > L.bottom + 1) abot = L.bottom + 1;
    attron(COLOR_PAIR(3) | A_BOLD);
    for (r = atop; r < abot; r++)
        if (r >= L.top && r <= L.bottom) mvaddch(r, L.acol, ACS_VLINE);
    attroff(COLOR_PAIR(3) | A_BOLD);

    bix = (int)(bx + 0.5);
    biy = (int)(by + 0.5);
    if (bix >= L.left && bix <= L.right && biy >= L.top && biy <= L.bottom) {
        attron(COLOR_PAIR(4) | A_BOLD);
        mvaddch(biy, bix, 'O');
        attroff(COLOR_PAIR(4) | A_BOLD);
    }

    attron(COLOR_PAIR(6));
    mvprintw(L.rows - 1, (L.cols - (int)strlen(help)) / 2, "%s", help);
    attroff(COLOR_PAIR(6));

    if (state == ST_MENU) {
        center_text(L.rows / 2 - 2, "PING PONG");
        center_text(L.rows / 2, "Pulsa ESPACIO para jugar");
        center_text(L.rows / 2 + 2, "Mueve con W/S o las flechas");
    } else if (state == ST_PAUSE) {
        center_text(L.rows / 2, "PAUSA");
        center_text(L.rows / 2 + 2, "ESPACIO para continuar");
    } else if (state == ST_OVER) {
        center_text(L.rows / 2 - 1, scoreP > scoreA ? "GANASTE!" : "GANO LA IA");
        center_text(L.rows / 2 + 1, "R o ESPACIO para reiniciar");
    }

    refresh();
}

static void handle_input(void)
{
    int ch;
    while ((ch = getch()) != ERR) {
        if (ch == 'q' || ch == 'Q') { state = -1; return; }

        switch (state) {
        case ST_MENU:
            if (ch == ' ' || ch == '\n' || ch == KEY_ENTER) reset_game();
            break;
        case ST_OVER:
            if (ch == ' ' || ch == '\n' || ch == KEY_ENTER ||
                ch == 'r' || ch == 'R') reset_game();
            break;
        case ST_PLAY:
            if (ch == ' ' || ch == 'p' || ch == 'P')      state = ST_PAUSE;
            else if (ch == 'r' || ch == 'R')              reset_game();
            else if (ch == KEY_UP || ch == 'w' || ch == 'W')   playerTop -= 1;
            else if (ch == KEY_DOWN || ch == 's' || ch == 'S') playerTop += 1;
            break;
        case ST_PAUSE:
            if (ch == ' ' || ch == 'p' || ch == 'P') state = ST_PLAY;
            else if (ch == 'r' || ch == 'R')         reset_game();
            break;
        }
    }
}

int main(void)
{
    int bg = -1;

    setlocale(LC_ALL, "");
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    nodelay(stdscr, TRUE);
    curs_set(0);

    if (has_colors()) {
        start_color();
        if (use_default_colors() == ERR) bg = COLOR_BLACK;
        init_pair(1, COLOR_CYAN, bg);
        init_pair(2, COLOR_GREEN, bg);
        init_pair(3, COLOR_MAGENTA, bg);
        init_pair(4, COLOR_YELLOW, bg);
        init_pair(6, COLOR_BLUE, bg);
        init_pair(7, COLOR_WHITE, bg);
    }

    srand((unsigned)time(NULL));

    layout();
    playerTop = L.top + (L.fh - L.ph) / 2;
    aiTop = (double)playerTop;
    reset_ball(1);
    state = ST_MENU;

    while (state >= 0) {
        layout();

        if (L.rows < 12 || L.cols < 40) {
            int ch;
            erase();
            attron(A_BOLD);
            mvprintw(L.rows / 2, 2, "Agranda la ventana (min 40x12). Q para salir.");
            attroff(A_BOLD);
            refresh();
            ch = getch();
            if (ch == 'q' || ch == 'Q') break;
            napms(FRAME_MS);
            continue;
        }

        handle_input();
        if (state < 0) break;

        clamp_paddles();
        update();
        render();
        napms(FRAME_MS);
    }

    endwin();
    return 0;
}
