#include <curses.h>
#include <stdio.h>
#include <windows.h>

int main(void)
{
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode;
    if (GetConsoleMode(out, &mode))
        SetConsoleMode(out, mode | ENABLE_PROCESSED_OUTPUT |
                            ENABLE_VIRTUAL_TERMINAL_PROCESSING);

    initscr();
    cbreak();
    noecho();
    curs_set(0);
    refresh();

    printf("\x1b[2J\x1b[H\x1b[38;2;255;255;0mHELLO AJEDREZ\x1b[0m\n");
    fflush(stdout);
    Sleep(8000);

    endwin();
    return 0;
}
