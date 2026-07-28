#include "plugin.h"

#ifdef HAVE_USB_HID_MOUSE

#define MIN_INTERVAL_SEC     1
#define MAX_INTERVAL_SEC     1800
#define DEFAULT_INTERVAL_SEC 5
#define JIGGLE_RETURN_DELAY  (HZ / 10)

static const int jiggle_moves[4][2] =
{
    { HID_MOUSE_UP,    HID_MOUSE_DOWN  },
    { HID_MOUSE_DOWN,  HID_MOUSE_UP    },
    { HID_MOUSE_LEFT,  HID_MOUSE_RIGHT },
    { HID_MOUSE_RIGHT, HID_MOUSE_LEFT  },
};

static void jiggle_mouse(void)
{
    int dir;

    if (!rb->usb_inserted())
        return;

    dir = rb->rand() % 4;
    rb->usb_hid_send(HID_USAGE_PAGE_GENERIC_DESKTOP_CONTROLS, jiggle_moves[dir][0]);
    rb->sleep(JIGGLE_RETURN_DELAY);
    rb->usb_hid_send(HID_USAGE_PAGE_GENERIC_DESKTOP_CONTROLS, jiggle_moves[dir][1]);
}

static int prompt_interval(void)
{
    char buf[8];
    int interval;

    rb->snprintf(buf, sizeof(buf), "%d", DEFAULT_INTERVAL_SEC);
    rb->splash(HZ, "Enter interval (seconds)");
    if (rb->kbd_input(buf, sizeof(buf), NULL) < 0)
        return -1;

    interval = rb->atoi(buf);
    if (interval < MIN_INTERVAL_SEC)
        interval = MIN_INTERVAL_SEC;
    if (interval > MAX_INTERVAL_SEC)
        interval = MAX_INTERVAL_SEC;

    return interval;
}

static void draw_status(int interval_sec, int remaining_sec)
{
    rb->lcd_clear_display();
    rb->lcd_puts(0, 0, "Mouse Move running");
    rb->lcd_putsf(0, 1, "Interval: %ds", interval_sec);
    rb->lcd_putsf(0, 2, "Next move in: %ds", remaining_sec < 0 ? 0 : remaining_sec);
    rb->lcd_puts(0, 4, rb->usb_inserted() ? "USB: connected" : "USB: not connected");
    rb->lcd_puts(0, 6, "Press BACK to stop");
    rb->lcd_update();
}

enum plugin_status plugin_start(const void *parameter)
{
    int interval_sec;
    long elapsed_ticks = 0;
    bool done = false;
    int button;

    (void)parameter;

    rb->srand(*rb->current_tick);

    interval_sec = prompt_interval();
    if (interval_sec < 0)
        return PLUGIN_OK;

    while (!done)
    {
        draw_status(interval_sec, interval_sec - (int)(elapsed_ticks / HZ));

        button = rb->get_action(CONTEXT_STD, HZ);

        switch (button)
        {
            case ACTION_STD_CANCEL:
            case ACTION_STD_MENU:
                done = true;
                break;
            case ACTION_NONE:
                elapsed_ticks += HZ;
                break;
            default:
                break;
        }

        if (elapsed_ticks >= (long)interval_sec * HZ)
        {
            elapsed_ticks = 0;
            jiggle_mouse();
        }
    }

    return PLUGIN_OK;
}

#else /* !HAVE_USB_HID_MOUSE */

enum plugin_status plugin_start(const void *parameter)
{
    (void)parameter;
    rb->splash(HZ * 2, "USB HID mouse not supported on this target");
    return PLUGIN_OK;
}

#endif /* HAVE_USB_HID_MOUSE */
