// Pointer script for the virtual KWin only: mv <x,y>... visits each point for 1.5 s, stays on the last.
#include "fi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <wayland-client.h>
static struct org_kde_kwin_fake_input *fi;
static void add(void *d, struct wl_registry *r, uint32_t n, const char *i, uint32_t v)
{ if (!strcmp(i, "org_kde_kwin_fake_input")) fi = wl_registry_bind(r, n, &org_kde_kwin_fake_input_interface, v < 4 ? v : 4); }
static void del(void *d, struct wl_registry *r, uint32_t n) {}
static const struct wl_registry_listener L = {add, del};
int main(int c, char **a)
{
    const char *sock = getenv("WAYLAND_DISPLAY");
    if (!sock || strcmp(sock, "wayland-rt05")) { fprintf(stderr, "refusing: not the virtual KWin\n"); return 2; }
    struct wl_display *d = wl_display_connect(sock);
    if (!d) return 3;
    wl_registry_add_listener(wl_display_get_registry(d), &L, 0);
    wl_display_roundtrip(d);
    if (!fi) { fprintf(stderr, "no fake input\n"); return 4; }
    org_kde_kwin_fake_input_authenticate(fi, "rt05", "test");
    for (int i = 1;; i = i + 1 < c ? i + 1 : i) {
        int x, y; sscanf(a[i], "%d,%d", &x, &y);
        static int last; if (last != i) { org_kde_kwin_fake_input_pointer_motion_absolute(fi, wl_fixed_from_int(x), wl_fixed_from_int(y)); last = i; }
        if (wl_display_roundtrip(d) < 0) return 0;
        usleep(1500000);
    }
}
