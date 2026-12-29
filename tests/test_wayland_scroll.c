/* What the Wayland backend makes of a touchpad and of a wheel. Only a compositor with an input
 * device sends these events, so the test calls the listener's functions itself. */
#include "../src/platform/cui_app_wayland.c"

static int failures;

static void expect(bool ok, const char *what) {
    printf("%s: %s\n", ok ? "ok" : "FAILED", what);
    if (!ok) failures++;
}

static struct { cui_vec2 delta; int scrolls, phases; cui_scroll_phase phase; } seen;

/** Note what the backend passed on since the last look. */
static bool on_input(cui_ctx *ui, const cui_input_event *event, void *user) {
    (void)ui; (void)user;
    if (event->kind == CUI_INPUT_SCROLL) { seen.delta = event->delta; seen.scrolls++; }
    if (event->kind == CUI_INPUT_SCROLL_PHASE) { seen.phase = event->phase; seen.phases++; }
    return false;
}

static const struct wl_pointer_listener *const pointer = &cui__wl_pointer_listener;

/** One frame of pointer events: the source, a movement down, and whether the fingers lift. */
static void scroll(cui__wl *w, int source, double down, bool stop) {
    memset(&seen, 0, sizeof seen);
    if (source >= 0) pointer->axis_source(w, NULL, (uint32_t)source);
    if (down != 0) pointer->axis(w, NULL, 0, WL_POINTER_AXIS_VERTICAL_SCROLL, wl_fixed_from_double(down));
    if (stop) pointer->axis_stop(w, NULL, 0, WL_POINTER_AXIS_VERTICAL_SCROLL);
    pointer->frame(w, NULL);
}

static bool saw(cui_scroll_phase phase, float dy) {
    return seen.phases == 1 && seen.phase == phase && seen.scrolls == (dy != 0) && fabsf(seen.delta.y - dy) < 1e-4f;
}

int main(void) {
    cui_app app;
    cui__wl w;
    memset(&app, 0, sizeof app);
    memset(&w, 0, sizeof w);
    app.ui = cui_create(NULL);
    if (!app.ui) return 1;
    w.app = &app;
    w.seat_version = 8;
    w.over = CUI__WL_OVER_CONTENT;
    cui_set_input_hook(app.ui, on_input, NULL);

    scroll(&w, WL_POINTER_AXIS_SOURCE_FINGER, 22, false);
    expect(saw(CUI_SCROLL_FINGERS, -0.5f), "fingers scroll by points");
    scroll(&w, WL_POINTER_AXIS_SOURCE_FINGER, 0, true);
    expect(saw(CUI_SCROLL_MOMENTUM, 0), "axis_stop says that they lifted");
    scroll(&w, WL_POINTER_AXIS_SOURCE_FINGER, 0, true);
    expect(seen.phases == 0, "a second stop says nothing new");
    scroll(&w, WL_POINTER_AXIS_SOURCE_FINGER, 44, true);
    expect(seen.phases == 2 && seen.phase == CUI_SCROLL_MOMENTUM && seen.scrolls == 1, "a flick can end in the frame it moves in");

    scroll(&w, WL_POINTER_AXIS_SOURCE_WHEEL, 10, false);
    expect(saw(CUI_SCROLL_WHEEL, -1), "a notch of a wheel is one line");
    scroll(&w, -1, 10, false);
    expect(saw(CUI_SCROLL_WHEEL, -1), "so it is without a source, also after one that had it");
#ifdef WL_POINTER_AXIS_VALUE120_SINCE_VERSION
    pointer->axis_value120(&w, NULL, WL_POINTER_AXIS_VERTICAL_SCROLL, 60);
    scroll(&w, WL_POINTER_AXIS_SOURCE_WHEEL, 5, false);
    expect(saw(CUI_SCROLL_WHEEL, -0.5f), "half a notch of a fine wheel is half a line");
#endif
    /* a trackpoint: points like a touchpad, but nothing has to say when it ends */
    scroll(&w, WL_POINTER_AXIS_SOURCE_CONTINUOUS, 22, false);
    expect(saw(CUI_SCROLL_WHEEL, -0.5f), "what is continuous without fingers has no end to wait for");

    scroll(&w, WL_POINTER_AXIS_SOURCE_FINGER, 22, false);
    pointer->axis(&w, NULL, 0, WL_POINTER_AXIS_VERTICAL_SCROLL, wl_fixed_from_double(5));
    memset(&seen, 0, sizeof seen);
    pointer->leave(&w, NULL, 0, NULL);
    expect(saw(CUI_SCROLL_CANCELLED, 0), "a pointer that leaves takes the gesture along: its stop goes elsewhere");
    pointer->frame(&w, NULL);
    expect(seen.scrolls == 0, "and what had not been passed on is dropped");

    cui_destroy(app.ui);
    return failures != 0;
}
