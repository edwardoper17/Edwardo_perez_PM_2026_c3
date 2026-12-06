#ifndef TUI_H
#define TUI_H

void tui_init(void);
void tui_shutdown(void);

int tui_width(void);
int tui_height(void);

void tui_move(int col, int row);
void tui_set_color(const char *fg, const char *bg);
void tui_reset_color(void);
void tui_fill_screen(const char *bg);
void tui_draw_header(const char *title);
void tui_draw_box(int x, int y, int w, int h);
void tui_hide_cursor(void);
void tui_show_cursor(void);
int tui_utf8_cols(const char *s);

int tui_read_line(int col, int row, int maxlen, char *out);
int tui_menu(const char *title, const char **items, int n);
void tui_pause(void);

#endif
