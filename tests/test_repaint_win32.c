/* What the software renderer puts back when Windows lost the window's picture: a frame that
 * equals the last one draws nothing new, so the loop alone would leave the window black. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cui/cui_app.h>

#include <stdio.h>

static int failures;

/** Report one check and retain failures for the exit status. */
static void expect(bool ok, const char *what) {
    printf("%s: %s\n", ok ? "ok" : "fail", what);
    if (!ok) failures++;
}

/** Run a few frames that all look the same; a wakeup keeps the loop going without input. */
static bool same_frames(cui_app *app) {
    for (int i = 0; i < 4; i++) {
        if (!cui_app_frame(app)) return false;
        cui_ctx *ui = cui_app_ui(app);
        cui_vec2 size = cui_viewport_size(ui);
        cui_draw_rect(ui, (cui_rect){ 0, 0, size.x, size.y }, (cui_corners){ 0 }, (cui_color){ 200, 40, 90, 255 });
        cui_request_wakeup(ui, 0.02f);
    }
    return true;
}

/** Paint the window black behind CUI's back, with no WM_PAINT to come. */
static void lose_picture(HWND hwnd) {
    RECT r;
    GetClientRect(hwnd, &r);
    HDC dc = GetDC(hwnd);
    FillRect(dc, &r, (HBRUSH)GetStockObject(BLACK_BRUSH));
    GdiFlush();
    ReleaseDC(hwnd, dc);
    ValidateRect(hwnd, NULL);
}

/** The color of a client pixel, CLR_INVALID where the window cannot be read. */
static COLORREF pixel(HWND hwnd, int x, int y) {
    HDC dc = GetDC(hwnd);
    COLORREF c = GetPixel(dc, x, y);
    ReleaseDC(hwnd, dc);
    return c;
}

static bool whole_picture(HWND hwnd) {
    return pixel(hwnd, 20, 20) == RGB(200, 40, 90) && pixel(hwnd, 300, 20) == RGB(200, 40, 90) &&
           pixel(hwnd, 20, 220) == RGB(200, 40, 90) && pixel(hwnd, 300, 220) == RGB(200, 40, 90);
}

int main(void) {
    cui_app *app = cui_app_create(&(cui_app_desc){
        .title = "Repaint test", .width = 400, .height = 300, .renderer = CUI_RENDERER_SOFTWARE,
    });
    expect(app != NULL, "open the software window");
    if (!app) return 1;
    HWND hwnd = cui_app_native_window(app);
    expect(same_frames(app), "draw the first frames");
    if (!whole_picture(hwnd)) {
        puts("skip: the window's pixels cannot be read here");
        cui_app_destroy(app);
        return 77;
    }

    lose_picture(hwnd);
    expect(same_frames(app), "unchanged frames go on");
    printf("without a message the window %s\n", pixel(hwnd, 20, 20) == RGB(0, 0, 0) ? "stays black, so what follows is put back" : "was repainted by the system");
    InvalidateRect(hwnd, &(RECT){ 0, 0, 100, 100 }, FALSE);
    expect(same_frames(app) && pixel(hwnd, 20, 20) == RGB(200, 40, 90), "WM_PAINT puts the exposed part back");

    /* Windows can ask for less than was lost when a window comes back from the taskbar */
    ShowWindow(hwnd, SW_MINIMIZE);
    expect(same_frames(app), "frames go on while minimized");
    ShowWindow(hwnd, SW_RESTORE);
    lose_picture(hwnd);
    expect(same_frames(app) && whole_picture(hwnd), "restoring puts the whole window back");

    ShowWindow(hwnd, SW_HIDE);
    expect(same_frames(app), "frames go on while hidden");
    ShowWindow(hwnd, SW_SHOW);
    lose_picture(hwnd);
    expect(same_frames(app) && whole_picture(hwnd), "showing puts the whole window back");

    cui_app_destroy(app);
    return failures != 0;
}
