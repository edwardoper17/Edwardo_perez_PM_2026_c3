#include <curses.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#endif

#define WIN_SCORE 7
#define FRAME_MS 16
#define MAX_ANGLE 1.0471975511965976
#define PADDLE_SPEED 1.0
#define BALL_START_SPEED 0.55
#define BALL_MAX_SPEED 1.15
#define DIFF_COUNT 3

enum {
    CP_FIELD = 1,
    CP_PLAYER,
    CP_AI,
    CP_BALL,
    CP_TEXT,
    CP_ACCENT,
    CP_TITLE,
    CP_SELECTED
};

typedef struct {
    const char *name;
    double ai_speed;
    double error;
} Difficulty;

typedef struct {
    int top;
    int bottom;
    int left;
    int right;
    int width;
    int height;
} Field;

typedef struct {
    double ball_x;
    double ball_y;
    double vx;
    double vy;
    double p1_y;
    double ai_y;
    double ai_error;
    int p1_score;
    int ai_score;
    int p1_h;
    int ai_h;
    int serve_timer;
    int serve_dir;
} Game;

static const Difficulty DIFFICULTIES[DIFF_COUNT] = {
    {"Facil", 0.42, 3.6},
    {"Normal", 0.70, 2.8},
    {"Dificil", 0.95, 1.8}
};

static const char *DIFF_DESC[DIFF_COUNT] = {
    "CPU lenta",
    "CPU equilibrada",
    "CPU rapida"
};

static const char *TITLE[5] = {
    " ____    ___  _   _    ____ ",
    "|  _ \\  / _ \\ | \\ | | / ___|",
    "| |_) || | | ||  \\| || |  _ ",
    "|  __/ | |_| || |\\  || |_| |",
    "|_|     \\___/ |_| \\_| \\____|"
};

static int colors_enabled;

#ifdef _WIN32
static void setup_windows_console(void)
{
    char exe[512];
    DWORD n = GetModuleFileNameA(NULL, exe, (DWORD)sizeof(exe));

    if (n > 0 && n < (DWORD)sizeof(exe)) {
        char *slash = strrchr(exe, '\\');
        if (slash) {
            char path[600];
            *slash = '\0';
            snprintf(path, sizeof(path), "%s\\terminfo", exe);
            if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES)
                _putenv_s("TERMINFO", path);
        }
    }

    if (getenv("TERMINFO") == NULL) {
        const char *fallback = "C:\\msys64\\mingw64\\share\\terminfo";
        if (GetFileAttributesA(fallback) != INVALID_FILE_ATTRIBUTES)
            _putenv_s("TERMINFO", fallback);
    }

    if (getenv("TERM") == NULL)
        _putenv_s("TERM", "ms-terminal");

    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode;
    if (GetConsoleMode(out, &mode))
        SetConsoleMode(out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);

    HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
    if (GetConsoleMode(in, &mode))
        SetConsoleMode(in, mode | ENABLE_VIRTUAL_TERMINAL_INPUT);
}
#endif

static void init_colors(void)
{
    if (!has_colors())
        return;

    colors_enabled = 1;
    start_color();
    init_pair(CP_FIELD, COLOR_GREEN, COLOR_BLACK);
    init_pair(CP_PLAYER, COLOR_CYAN, COLOR_BLACK);
    init_pair(CP_AI, COLOR_RED, COLOR_BLACK);
    init_pair(CP_BALL, COLOR_YELLOW, COLOR_BLACK);
    init_pair(CP_TEXT, COLOR_WHITE, COLOR_BLACK);
    init_pair(CP_ACCENT, COLOR_MAGENTA, COLOR_BLACK);
    init_pair(CP_TITLE, COLOR_CYAN, COLOR_BLACK);
    init_pair(CP_SELECTED, COLOR_BLACK, COLOR_CYAN);
}

static chtype selected_attr(void)
{
    if (colors_enabled)
        return COLOR_PAIR(CP_SELECTED) | A_BOLD;
    return A_REVERSE | A_BOLD;
}

static Field get_field(void)
{
    Field f;
    f.top = 3;
    f.bottom = LINES - 3;
    f.left = 2;
    f.right = COLS - 3;
    f.width = f.right - f.left + 1;
    f.height = f.bottom - f.top + 1;
    return f;
}

static int paddle_height(Field f)
{
    int h = f.height / 3;
    if (h < 3)
        h = 3;
    if (h > 8)
        h = 8;
    return h;
}

static void clamp_paddle(double *y, int h, Field f)
{
    int base = h / 2;
    int min_y = f.top + base;
    int max_y = f.bottom - h + 1 + base;

    if (max_y < min_y)
        max_y = min_y;
    if (*y < min_y)
        *y = min_y;
    if (*y > max_y)
        *y = max_y;
}

static double random_error(double amplitude)
{
    double r = (double)rand() / (double)RAND_MAX;
    return (r * 2.0 - 1.0) * amplitude;
}

static double difficulty_error(const Game *g, const Difficulty *d)
{
    return d->error * ((double)g->ai_h / 6.0);
}

static double bounce_angle(double off)
{
    double angle = off * MAX_ANGLE + random_error(0.12);

    if (angle > MAX_ANGLE)
        angle = MAX_ANGLE;
    if (angle < -MAX_ANGLE)
        angle = -MAX_ANGLE;
    if (fabs(angle) < 0.12)
        angle = (rand() % 2) ? 0.12 : -0.12;
    return angle;
}

static void serve_ball(Game *g, Field f, int dir)
{
    g->ball_x = (f.left + f.right) / 2.0;
    g->ball_y = (f.top + f.bottom) / 2.0;
    g->vx = 0.0;
    g->vy = 0.0;
    g->serve_timer = 45;
    g->serve_dir = dir < 0 ? -1 : 1;
}

static void init_game(Game *g, int diff_index)
{
    Field f = get_field();

    (void)diff_index;
    memset(g, 0, sizeof(*g));
    g->p1_h = paddle_height(f);
    g->ai_h = g->p1_h;
    g->p1_y = (f.top + f.bottom) / 2.0;
    g->ai_y = g->p1_y;
    g->serve_dir = (rand() % 2) ? 1 : -1;
    serve_ball(g, f, g->serve_dir);
    clamp_paddle(&g->p1_y, g->p1_h, f);
    clamp_paddle(&g->ai_y, g->ai_h, f);
}

static void launch_ball(Game *g)
{
    double angle = ((double)(rand() % 100) / 100.0 - 0.5) * 0.5;

    g->vx = cos(angle) * BALL_START_SPEED * g->serve_dir;
    g->vy = sin(angle) * BALL_START_SPEED;
}

static void update_ai(Game *g, Field f, const Difficulty *d)
{
    double center = (f.top + f.bottom) / 2.0;
    double target;

    if (g->vx < -0.05) {
        target = center + g->ai_error * 0.4;
    } else if (d->ai_speed >= 0.9 && g->vx > 0.05) {
        double steps = (f.right - g->ball_x) / g->vx;
        double py = g->ball_y + g->vy * steps;
        double span = f.bottom - f.top;

        if (steps < 0.0)
            steps = 0.0;
        if (span > 0.0) {
            double rel = fmod(py - f.top, span * 2.0);
            if (rel < 0.0)
                rel += span * 2.0;
            if (rel > span)
                rel = span * 2.0 - rel;
            py = f.top + rel;
        }
        target = py + g->ai_error;
    } else {
        target = g->ball_y + g->ai_error;
    }

    if (target > g->ai_y + d->ai_speed)
        g->ai_y += d->ai_speed;
    else if (target < g->ai_y - d->ai_speed)
        g->ai_y -= d->ai_speed;
    else
        g->ai_y = target;

    clamp_paddle(&g->ai_y, g->ai_h, f);
}

static int update_ball(Game *g, Field f, const Difficulty *d)
{
    double max_v;
    double sx;
    double sy;
    int n;
    int i;

    if (g->serve_timer > 0) {
        g->serve_timer--;
        if (g->serve_timer == 0) {
            launch_ball(g);
            g->ai_error = random_error(difficulty_error(g, d));
        }
        return 0;
    }

    max_v = fmax(fabs(g->vx), fabs(g->vy));
    n = (int)ceil(max_v / 0.2);
    if (n < 1)
        n = 1;
    sx = g->vx / n;
    sy = g->vy / n;

    for (i = 0; i < n; i++) {
        double nx = g->ball_x + sx;
        double ny = g->ball_y + sy;
        int top;

        if (ny < f.top) {
            ny = f.top + (f.top - ny);
            sy = -sy;
            g->vy = sy;
        } else if (ny > f.bottom) {
            ny = f.bottom - (ny - f.bottom);
            sy = -sy;
            g->vy = sy;
        }

        top = (int)lround(g->p1_y) - g->p1_h / 2;
        if (sx < 0.0 && g->ball_x >= f.left && nx <= f.left &&
            ny >= top && ny <= top + g->p1_h - 1) {
            double half = g->p1_h / 2.0;
            double off = (ny - g->p1_y) / half;
            double speed;
            double angle;

            if (off < -1.0)
                off = -1.0;
            if (off > 1.0)
                off = 1.0;
            speed = hypot(sx, sy) * 1.03;
            if (speed > BALL_MAX_SPEED)
                speed = BALL_MAX_SPEED;
            angle = bounce_angle(off);
            sx = speed * cos(angle);
            sy = speed * sin(angle);
            if (sx < 0.12)
                sx = 0.12;
            nx = f.left + 0.2;
            g->vx = sx;
            g->vy = sy;
            g->ai_error = random_error(difficulty_error(g, d));
        }

        top = (int)lround(g->ai_y) - g->ai_h / 2;
        if (sx > 0.0 && g->ball_x <= f.right && nx >= f.right &&
            ny >= top && ny <= top + g->ai_h - 1) {
            double half = g->ai_h / 2.0;
            double off = (ny - g->ai_y) / half;
            double speed;
            double angle;

            if (off < -1.0)
                off = -1.0;
            if (off > 1.0)
                off = 1.0;
            speed = hypot(sx, sy) * 1.03;
            if (speed > BALL_MAX_SPEED)
                speed = BALL_MAX_SPEED;
            angle = bounce_angle(off);
            sx = -speed * cos(angle);
            sy = speed * sin(angle);
            if (sx > -0.12)
                sx = -0.12;
            nx = f.right - 0.2;
            g->vx = sx;
            g->vy = sy;
            g->ai_error = random_error(difficulty_error(g, d));
        }

        if (nx < f.left - 2.0) {
            g->ai_score++;
            serve_ball(g, f, -1);
            return -1;
        }
        if (nx > f.right + 2.0) {
            g->p1_score++;
            serve_ball(g, f, 1);
            return 1;
        }

        g->ball_x = nx;
        g->ball_y = ny;
    }

    return 0;
}

static void draw_centered(int row, const char *text, chtype attr)
{
    int len = (int)strlen(text);
    int col = (COLS - len) / 2;

    if (row < 0 || row >= LINES)
        return;
    if (col < 0)
        col = 0;
    if (len > COLS)
        len = COLS;

    attron(attr);
    mvaddnstr(row, col, text, len);
    attroff(attr);
}

static void draw_overlay(const char *lines[], int count, chtype attr)
{
    int width = 0;
    int height;
    int y;
    int x;
    int i;
    WINDOW *w;

    for (i = 0; i < count; i++) {
        int len = (int)strlen(lines[i]);
        if (len > width)
            width = len;
    }
    width += 6;
    height = count + 4;

    if (width > COLS - 2)
        width = COLS - 2;
    if (height > LINES - 2)
        height = LINES - 2;
    y = (LINES - height) / 2;
    x = (COLS - width) / 2;
    if (y < 1)
        y = 1;
    if (x < 1)
        x = 1;

    w = newwin(height, width, y, x);
    if (!w)
        return;

    wbkgd(w, COLOR_PAIR(CP_TEXT));
    wattron(w, attr);
    box(w, 0, 0);
    wattroff(w, attr);

    for (i = 0; i < count && i < height - 4; i++) {
        int len = (int)strlen(lines[i]);
        int col = (width - len) / 2;
        if (col < 1)
            col = 1;
        mvwaddnstr(w, 2 + i, col, lines[i], width - col - 1);
    }

    wrefresh(w);
    delwin(w);
}

static void draw_game(const Game *g, Field f, int paused, int over)
{
    char score[80];
    const char *help;
    int cx;
    int y;
    int ptop;
    int at;

    erase();

    attron(A_BOLD | COLOR_PAIR(CP_FIELD));
    box(stdscr, 0, 0);
    attroff(A_BOLD | COLOR_PAIR(CP_FIELD));

    cx = (f.left + f.right) / 2;
    attron(COLOR_PAIR(CP_FIELD) | A_DIM);
    for (y = f.top; y <= f.bottom; y += 2)
        mvaddch(y, cx, ACS_VLINE);
    attroff(COLOR_PAIR(CP_FIELD) | A_DIM);

    snprintf(score, sizeof(score), "JUGADOR  %d  :  %d  CPU",
             g->p1_score, g->ai_score);
    if ((int)strlen(score) > COLS - 2)
        snprintf(score, sizeof(score), "%d : %d", g->p1_score, g->ai_score);
    draw_centered(1, score, COLOR_PAIR(CP_TEXT) | A_BOLD);

    help = "W/S o flechas: mover  |  P: pausa  |  Q: salir";
    if ((int)strlen(help) > COLS - 2)
        help = "P pausa | Q salir";
    draw_centered(LINES - 2, help, COLOR_PAIR(CP_TEXT) | A_DIM);

    ptop = (int)lround(g->p1_y) - g->p1_h / 2;
    if (ptop < f.top)
        ptop = f.top;
    if (ptop + g->p1_h - 1 > f.bottom)
        ptop = f.bottom - g->p1_h + 1;
    attron(A_REVERSE | COLOR_PAIR(CP_PLAYER));
    mvvline(ptop, f.left, ' ', g->p1_h);
    attroff(A_REVERSE | COLOR_PAIR(CP_PLAYER));

    ptop = (int)lround(g->ai_y) - g->ai_h / 2;
    if (ptop < f.top)
        ptop = f.top;
    if (ptop + g->ai_h - 1 > f.bottom)
        ptop = f.bottom - g->ai_h + 1;
    attron(A_REVERSE | COLOR_PAIR(CP_AI));
    mvvline(ptop, f.right, ' ', g->ai_h);
    attroff(A_REVERSE | COLOR_PAIR(CP_AI));

    at = (int)lround(g->ball_y);
    cx = (int)lround(g->ball_x);
    if (cx >= f.left && cx <= f.right && at >= f.top && at <= f.bottom) {
        attron(COLOR_PAIR(CP_BALL) | A_BOLD);
        mvaddch(at, cx, 'O');
        attroff(COLOR_PAIR(CP_BALL) | A_BOLD);
    }

    refresh();

    if (over) {
        char title[64];
        char result[64];
        const char *lines[6];

        if (g->p1_score > g->ai_score)
            snprintf(title, sizeof(title), "GANASTE!");
        else
            snprintf(title, sizeof(title), "GANA LA CPU");
        snprintf(result, sizeof(result), "Resultado: %d - %d",
                 g->p1_score, g->ai_score);
        lines[0] = title;
        lines[1] = result;
        lines[2] = "";
        lines[3] = "Enter: revancha";
        lines[4] = "M: menu";
        lines[5] = "Q: salir";
        draw_overlay(lines, 6, A_BOLD | COLOR_PAIR(CP_ACCENT));
    } else if (paused) {
        const char *lines[4];

        lines[0] = "PAUSA";
        lines[1] = "";
        lines[2] = "P: continuar";
        lines[3] = "Q: salir";
        draw_overlay(lines, 4, A_BOLD | COLOR_PAIR(CP_ACCENT));
    }
}

static void draw_menu(int selected)
{
    int y = (LINES - 19) / 2;
    int i;

    if (y < 2)
        y = 2;

    erase();

    attron(A_BOLD | COLOR_PAIR(CP_FIELD));
    box(stdscr, 0, 0);
    attroff(A_BOLD | COLOR_PAIR(CP_FIELD));

    if (COLS >= 34 && LINES >= 22) {
        int start = (COLS - 28) / 2;
        attron(COLOR_PAIR(CP_TITLE) | A_BOLD);
        for (i = 0; i < 5; i++)
            mvaddstr(y + i, start, TITLE[i]);
        attroff(COLOR_PAIR(CP_TITLE) | A_BOLD);
        y += 7;
    } else {
        draw_centered(2, "P O N G", COLOR_PAIR(CP_TITLE) | A_BOLD);
        y = 4;
    }

    draw_centered(y, "Ping Pong para terminal", COLOR_PAIR(CP_TEXT) | A_DIM);
    y += 2;
    draw_centered(y, "Selecciona dificultad", COLOR_PAIR(CP_TEXT) | A_BOLD);
    y += 2;

    for (i = 0; i < DIFF_COUNT; i++) {
        char line[80];

        snprintf(line, sizeof(line), "%d. %-8s %s", i + 1,
                 DIFFICULTIES[i].name, DIFF_DESC[i]);
        if (y < LINES - 3) {
            if (i == selected)
                draw_centered(y, line, selected_attr());
            else
                draw_centered(y, line, COLOR_PAIR(CP_TEXT));
        }
        y++;
    }

    y++;
    if (y <= LINES - 4)
        draw_centered(y++, "W/S o flechas: mover paleta",
                      COLOR_PAIR(CP_TEXT) | A_DIM);
    if (y <= LINES - 4)
        draw_centered(y++, "P: pausa   Q: salir",
                      COLOR_PAIR(CP_TEXT) | A_DIM);

    if (LINES >= 2)
        draw_centered(LINES - 2, "Enter: jugar",
                      COLOR_PAIR(CP_TEXT) | A_BOLD);

    refresh();
}

static int run_menu(int *difficulty)
{
    int selected = *difficulty;

    for (;;) {
        int ch;

        if (COLS < 40 || LINES < 14) {
            erase();
            draw_centered(LINES / 2, "Terminal demasiado pequena", A_BOLD);
            draw_centered(LINES / 2 + 1,
                          "Minimo 40x14. Pulsa Q para salir", A_NORMAL);
            refresh();
        } else {
            draw_menu(selected);
        }

        ch = getch();
        while (ch != ERR) {
            if (ch == 'q' || ch == 'Q')
                return 0;
            else if (ch == KEY_UP || ch == 'w' || ch == 'W')
                selected = (selected + DIFF_COUNT - 1) % DIFF_COUNT;
            else if (ch == KEY_DOWN || ch == 's' || ch == 'S')
                selected = (selected + 1) % DIFF_COUNT;
            else if (ch == '1')
                selected = 0;
            else if (ch == '2')
                selected = 1;
            else if (ch == '3')
                selected = 2;
            else if (ch == '\n' || ch == '\r' || ch == KEY_ENTER || ch == ' ') {
                *difficulty = selected;
                return 1;
            }
            ch = getch();
        }

        napms(30);
    }
}

static int run_game(int diff_index)
{
    Game g;
    const Difficulty *d = &DIFFICULTIES[diff_index];
    int paused = 0;
    int over = 0;

    init_game(&g, diff_index);
    flushinp();

    for (;;) {
        Field f;
        int ch;
        int h;

        if (COLS < 40 || LINES < 14) {
            erase();
            draw_centered(LINES / 2, "Terminal demasiado pequena", A_BOLD);
            draw_centered(LINES / 2 + 1,
                          "Minimo 40x14. Pulsa Q para salir", A_NORMAL);
            refresh();
            ch = getch();
            if (ch == 'q' || ch == 'Q')
                return 0;
            napms(100);
            continue;
        }

        f = get_field();
        h = paddle_height(f);
        if (h != g.p1_h) {
            g.p1_h = h;
            g.ai_h = h;
            clamp_paddle(&g.p1_y, g.p1_h, f);
            clamp_paddle(&g.ai_y, g.ai_h, f);
        }

        while ((ch = getch()) != ERR) {
            if (ch == 'q' || ch == 'Q')
                return 0;

            if (over) {
                if (ch == '\n' || ch == '\r' || ch == KEY_ENTER || ch == ' ') {
                    init_game(&g, diff_index);
                    over = 0;
                    paused = 0;
                    flushinp();
                    break;
                }
                if (ch == 'm' || ch == 'M')
                    return 1;
            } else {
                if (ch == 'p' || ch == 'P')
                    paused = !paused;
                if (!paused) {
                    if (ch == KEY_UP || ch == 'w' || ch == 'W')
                        g.p1_y -= PADDLE_SPEED;
                    else if (ch == KEY_DOWN || ch == 's' || ch == 'S')
                        g.p1_y += PADDLE_SPEED;
                }
            }
        }

        f = get_field();
        clamp_paddle(&g.p1_y, g.p1_h, f);

        if (!over && !paused) {
            update_ai(&g, f, d);
            update_ball(&g, f, d);
            if (g.p1_score >= WIN_SCORE || g.ai_score >= WIN_SCORE)
                over = 1;
        }

        draw_game(&g, f, paused, over);
        napms(FRAME_MS);
    }
}

int main(void)
{
    int diff = 1;

    srand((unsigned)time(NULL));

#ifdef _WIN32
    setup_windows_console();
#endif

    if (initscr() == NULL) {
        fprintf(stderr, "No se pudo iniciar ncurses\n");
        return 1;
    }

    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    nodelay(stdscr, TRUE);
    curs_set(0);
    init_colors();

    for (;;) {
        if (!run_menu(&diff))
            break;
        if (!run_game(diff))
            break;
    }

    endwin();
    return 0;
}
