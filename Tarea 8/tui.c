#include "tui.h"

#include <conio.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif

#define TUI_BG      "234"
#define TUI_BG_ALT  "236"
#define TUI_ACCENT  "39"
#define TUI_ACCENT2 "213"
#define TUI_TITLE   "231"
#define TUI_TEXT    "252"
#define TUI_MUTED   "245"
#define TUI_BORDER  "45"
#define TUI_SEL_BG  "33"

void tui_init(void) {
    HANDLE h;
    DWORD mode = 0;
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    h = GetStdHandle(STD_OUTPUT_HANDLE);
    if (GetConsoleMode(h, &mode))
        SetConsoleMode(h, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    printf("\x1b[?1049h");
    printf("\x1b[?25l");
    fflush(stdout);
}

void tui_shutdown(void) {
    printf("\x1b[0m\x1b[?25h\x1b[?1049l");
    fflush(stdout);
}

int tui_width(void) {
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    if (GetConsoleScreenBufferInfo(h, &csbi))
        return csbi.srWindow.Right - csbi.srWindow.Left + 1;
    return 80;
}

int tui_height(void) {
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    if (GetConsoleScreenBufferInfo(h, &csbi))
        return csbi.srWindow.Bottom - csbi.srWindow.Top + 1;
    return 25;
}

void tui_move(int col, int row) {
    if (col < 1) col = 1;
    if (row < 1) row = 1;
    printf("\x1b[%d;%dH", row, col);
}

void tui_set_color(const char *fg, const char *bg) {
    if (fg) printf("\x1b[38;5;%sm", fg);
    if (bg) printf("\x1b[48;5;%sm", bg);
}

void tui_reset_color(void) {
    printf("\x1b[0m");
}

void tui_hide_cursor(void) {
    printf("\x1b[?25l");
    fflush(stdout);
}

void tui_show_cursor(void) {
    printf("\x1b[?25h");
    fflush(stdout);
}

int tui_utf8_cols(const char *s) {
    int n = 0;
    for (; *s; s++)
        if (((unsigned char)*s & 0xC0) != 0x80) n++;
    return n;
}

void tui_fill_screen(const char *bg) {
    int w = tui_width();
    int h = tui_height();
    int r, i;
    tui_set_color("252", bg);
    for (r = 1; r <= h; r++) {
        tui_move(1, r);
        for (i = 0; i < w; i++) putchar(' ');
    }
    tui_reset_color();
}

void tui_draw_header(const char *title) {
    int w = tui_width();
    int i;
    tui_set_color(TUI_TITLE, TUI_ACCENT);
    tui_move(1, 1);
    for (i = 0; i < w; i++) putchar(' ');
    tui_move(2, 1);
    printf("  Prestamos Eduardo");
    if (w >= 44) {
        tui_set_color(TUI_TITLE, TUI_ACCENT);
        tui_move(w - 23, 1);
        printf("Sistema de prestamos ");
    }
    tui_set_color(TUI_TEXT, TUI_BG_ALT);
    tui_move(1, 2);
    for (i = 0; i < w; i++) putchar(' ');
    tui_move(2, 2);
    printf("  %s", title);
    tui_reset_color();
}

void tui_draw_box(int x, int y, int w, int h) {
    int i, r;
    tui_set_color(TUI_BORDER, TUI_BG);
    tui_move(x, y);
    printf("\u256d");
    for (i = 0; i < w - 2; i++) printf("\u2500");
    printf("\u256e");
    for (r = 1; r < h - 1; r++) {
        tui_move(x, y + r);
        printf("\u2502");
        tui_move(x + w - 1, y + r);
        printf("\u2502");
    }
    tui_move(x, y + h - 1);
    printf("\u2570");
    for (i = 0; i < w - 2; i++) printf("\u2500");
    printf("\u256f");
    tui_reset_color();
}

int tui_read_line(int col, int row, int maxlen, char *out) {
    int len = 0;
    out[0] = '\0';
    tui_show_cursor();
    tui_set_color("231", "236");
    tui_move(col, row);
    fflush(stdout);
    for (;;) {
        int c = _getch();
        if (c == 0 || c == 224) {
            _getch();
            continue;
        }
        if (c == 13) break;
        if (c == 27) {
            out[0] = '\0';
            tui_hide_cursor();
            tui_reset_color();
            return 0;
        }
        if (c == 8) {
            if (len > 0) {
                len--;
                out[len] = '\0';
                tui_move(col + len, row);
                putchar(' ');
                tui_move(col + len, row);
                fflush(stdout);
            }
        } else if (c >= 32 && c < 127 && len < maxlen - 1) {
            out[len++] = (char)c;
            out[len] = '\0';
            putchar(c);
            fflush(stdout);
        }
    }
    tui_hide_cursor();
    tui_reset_color();
    return 1;
}

static void menu_draw_row(int x, int y, int boxw, int selected, const char *item) {
    int i;
    if (selected) {
        tui_set_color(TUI_TITLE, TUI_SEL_BG);
        tui_move(x + 1, y);
        for (i = 0; i < boxw - 2; i++) putchar(' ');
        tui_set_color(TUI_ACCENT2, TUI_SEL_BG);
        tui_move(x + 2, y);
        printf("\u25b8");
        tui_set_color(TUI_TITLE, TUI_SEL_BG);
        tui_move(x + 4, y);
        printf("%s", item);
    } else {
        tui_set_color(TUI_TEXT, TUI_BG);
        tui_move(x + 1, y);
        for (i = 0; i < boxw - 2; i++) putchar(' ');
        tui_move(x + 2, y);
        printf("  %s", item);
    }
    tui_reset_color();
}

int tui_menu(const char *title, const char **items, int n) {
    int w = tui_width();
    int h = tui_height();
    int boxw = 60;
    int boxh;
    int x, y, sel = 0, i;

    if (boxw > w - 4) boxw = w - 4;
    if (boxw < 20) boxw = w - 2;
    boxh = n + 4;
    x = (w - boxw) / 2 + 1;
    y = (h - boxh) / 2 + 1;
    if (y < 4) y = 4;

    tui_fill_screen("234");
    tui_draw_header(title);
    tui_draw_box(x, y, boxw, boxh);
    tui_set_color(TUI_ACCENT2, TUI_BG);
    tui_move(x + 2, y + 1);
    printf("Seleccione una opcion");
    for (i = 0; i < n; i++) menu_draw_row(x, y + 2 + i, boxw, i == sel, items[i]);
    tui_set_color(TUI_MUTED, TUI_BG_ALT);
    tui_move(1, h);
    for (i = 0; i < w; i++) putchar(' ');
    tui_move(1, h);
    printf("  [Arriba/Abajo] mover   [Enter] seleccionar   [Esc] volver");
    tui_reset_color();
    fflush(stdout);

    for (;;) {
        int c = _getch();
        int old = sel;
        if (c == 0 || c == 224) {
            int c2 = _getch();
            if (c2 == 72) sel = (sel + n - 1) % n;
            else if (c2 == 80) sel = (sel + 1) % n;
        } else if (c == 13) {
            return sel;
        } else if (c == 27) {
            return -1;
        } else if (c >= '1' && c <= '9') {
            int idx = c - '1';
            if (idx < n) return idx;
        }
        if (sel != old) {
            menu_draw_row(x, y + 2 + old, boxw, 0, items[old]);
            menu_draw_row(x, y + 2 + sel, boxw, 1, items[sel]);
            fflush(stdout);
        }
    }
}

void tui_pause(void) {
    int w = tui_width();
    int h = tui_height();
    int i;
    tui_set_color(TUI_MUTED, TUI_BG_ALT);
    tui_move(1, h);
    for (i = 0; i < w; i++) putchar(' ');
    tui_move(1, h);
    printf("  -- Presione una tecla para continuar --");
    tui_reset_color();
    fflush(stdout);
    _getch();
}
