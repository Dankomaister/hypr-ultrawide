#include "virtual-pointer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static struct zwlr_virtual_pointer_manager_v1 *manager;

static void bind_global(void *data, struct wl_registry *registry, uint32_t name,
                        const char *interface, uint32_t version) {
    (void)data;
    (void)version;
    if (strcmp(interface, zwlr_virtual_pointer_manager_v1_interface.name) == 0)
        manager = wl_registry_bind(registry, name, &zwlr_virtual_pointer_manager_v1_interface, 1);
}

static void remove_global(void *data, struct wl_registry *registry, uint32_t name) {
    (void)data;
    (void)registry;
    (void)name;
}

int main(void) {
    const char *runtime = getenv("XDG_RUNTIME_DIR"), *socket = getenv("WAYLAND_DISPLAY");
    if (!runtime || strncmp(runtime, "/tmp/uw-", 8) || !socket ||
        strncmp(socket, "wayland-", 8) || strchr(socket, '/'))
        return EXIT_FAILURE;

    struct wl_display *display = wl_display_connect(NULL);
    if (!display)
        return EXIT_FAILURE;
    struct wl_registry *registry = wl_display_get_registry(display);
    const struct wl_registry_listener listener = {bind_global, remove_global};
    wl_registry_add_listener(registry, &listener, NULL);
    if (wl_display_roundtrip(display) < 0 || !manager) {
        fputs("The nested compositor does not advertise wlr-virtual-pointer\n", stderr);
        return EXIT_FAILURE;
    }
    struct zwlr_virtual_pointer_v1 *pointer =
        zwlr_virtual_pointer_manager_v1_create_virtual_pointer(manager, NULL);

    char line[128];
    while (fgets(line, sizeof(line), stdin)) {
        struct timespec now;
        clock_gettime(CLOCK_MONOTONIC, &now);
        uint32_t ms = (uint32_t)(now.tv_sec * 1000 + now.tv_nsec / 1000000);
        int x, y, width, height;
        if (sscanf(line, "abs %d %d %d %d", &x, &y, &width, &height) == 4)
            zwlr_virtual_pointer_v1_motion_absolute(pointer, ms, x, y, width, height);
        else if (sscanf(line, "rel %d %d", &x, &y) == 2)
            zwlr_virtual_pointer_v1_motion(pointer, ms, wl_fixed_from_int(x), wl_fixed_from_int(y));
        else if (sscanf(line, "button %d %d", &x, &y) == 2)
            zwlr_virtual_pointer_v1_button(pointer, ms, x, y);
        else
            return EXIT_FAILURE;

        zwlr_virtual_pointer_v1_frame(pointer);
        if (wl_display_roundtrip(display) < 0)
            return EXIT_FAILURE;
        puts("ok");
        fflush(stdout);
    }
    zwlr_virtual_pointer_v1_destroy(pointer);
    zwlr_virtual_pointer_manager_v1_destroy(manager);
    wl_registry_destroy(registry);
    wl_display_disconnect(display);
    return EXIT_SUCCESS;
}
