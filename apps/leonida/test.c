#include <assert.h>
#include <string.h>
#include "phone_desktop.h"
#include "app_gen.h"

static void settle(void) { assert(!desktop_wait_jobs(5000)); desktop_advance(0); }

int main(void) {
    desktop_start();
    desktop_caps(PH_CAP_EXT | PH_CAP_SHOWN);
    desktop_phone(1, 1, 1);
    const struct desktop_screen *s = desktop_screen();
    settle();
    assert(!strcmp(s->texts[TXT_ROW0], "Self Menu  >"));
    desktop_event(EV_LEO_ROW0); settle();
    assert(!strcmp(s->texts[TXT_ROW0], "God mode: Off"));
    desktop_event(EV_LEO_ROW0); settle();
    assert(!strcmp(s->texts[TXT_ROW0], "God mode: On"));
    desktop_event(EV_LEO_ROW1); desktop_advance(0);
    assert(s->page == 1);
    desktop_event(EV_LEO_PLUS); settle();
    assert(!strcmp(s->texts[TXT_PICKED], "Speed: 4"));
    desktop_stop();
    return 0;
}
