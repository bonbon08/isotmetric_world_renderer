// Fly over the generated world. Arguments: [seed] [x y] [zoom]
#include "iso.h"

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static void go_to_land(void)
{
    int x = 0, y = 0;
    iso_find_land(&x, &y);
    iso_camera((float)x, (float)y, iso_ground(x, y));
}

int main(int argc, char **argv)
{
    unsigned seed = argc > 1 ? (unsigned)strtoul(argv[1], NULL, 10) : (unsigned)time(NULL);
    if (!iso_open("Isometric world", 1280, 720))
        return 1;
    iso_world_natural(seed);
    if (argc > 3) {
        int x = atoi(argv[2]), y = atoi(argv[3]);
        iso_camera((float)x, (float)y, iso_ground(x, y));
    } else {
        go_to_land();
    }
    iso_zoom(argc > 4 ? (float)atof(argv[4]) : 2);

    bool fullscreen = false, help = argc < 5;
    while (iso_frame()) {
        float speed = (iso_down(ISO_SHIFT) ? 2400.0f : 800.0f) * iso_dt();
        int dx = (iso_down('d') || iso_down(ISO_RIGHT)) - (iso_down('a') || iso_down(ISO_LEFT));
        int dy = (iso_down('s') || iso_down(ISO_DOWN)) - (iso_down('w') || iso_down(ISO_UP));
        iso_camera_move((float)dx * speed, (float)dy * speed);
        if (iso_down(ISO_MOUSE_LEFT))
            iso_camera_move(-iso_mouse_dx(), -iso_mouse_dy());
        if (getenv("ISO_BENCH"))
            iso_camera_move(12, 6);

        iso_zoom_step(iso_wheel() + iso_pressed('+') - iso_pressed('-'));
        if (iso_pressed('r')) {
            iso_world_natural(++seed);
            go_to_land();
        }
        if (iso_pressed('h'))
            help = !help;
        if (iso_pressed(ISO_F11))
            iso_fullscreen(fullscreen = !fullscreen);
        if (iso_pressed(ISO_ESCAPE))
            iso_quit();
        if (help)
            iso_text(12, 12, 16, ISO_WHITE, "seed %u  %.0f fps\nWASD or mouse: move\nwheel: zoom\nR: new world\nH: hide this",
                     seed, (double)iso_fps());
    }
    iso_close();
    return 0;
}
