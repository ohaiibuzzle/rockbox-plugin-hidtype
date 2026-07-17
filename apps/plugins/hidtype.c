#include "plugin.h"

#define MAX_ENTRIES 32
#define MAX_TITLE_LEN 32
#define MAX_STRING_LEN 64
#define HIDTYPE_FILE PLUGIN_APPS_DATA_DIR "/hidtype.txt"

#define HIDTYPE_SEP '\x1f'

#define HID_KEYBOARD_MINUS         0x2D
#define HID_KEYBOARD_EQUAL         0x2E
#define HID_KEYBOARD_LEFT_BRACKET  0x2F
#define HID_KEYBOARD_RIGHT_BRACKET 0x30
#define HID_KEYBOARD_BACKSLASH     0x31
#define HID_KEYBOARD_SEMICOLON     0x33
#define HID_KEYBOARD_QUOTE         0x34
#define HID_KEYBOARD_GRAVE         0x35
#define HID_KEYBOARD_SLASH         0x38

#define HID_KEY_DELAY (HZ / 50)

struct hidtype_entry
{
    char title[MAX_TITLE_LEN];
    char text[MAX_STRING_LEN];
    bool send_enter;
};

static struct hidtype_entry entries[MAX_ENTRIES];
static int num_entries;
static bool data_changed;
static struct gui_synclist type_list;

static bool ascii_to_hid(char c, uint8_t *code, bool *shift)
{
    *shift = false;

    if (c >= 'a' && c <= 'z')
    {
        *code = HID_KEYBOARD_A + (c - 'a');
        return true;
    }
    if (c >= 'A' && c <= 'Z')
    {
        *code = HID_KEYBOARD_A + (c - 'A');
        *shift = true;
        return true;
    }
    if (c >= '1' && c <= '9')
    {
        *code = HID_KEYBOARD_1 + (c - '1');
        return true;
    }

    switch (c)
    {
        case ' ':  *code = HID_KEYBOARD_SPACEBAR;      break;
        case '\t': *code = HID_KEYBOARD_TAB;           break;
        case '\n': *code = HID_KEYBOARD_RETURN;        break;
        case '0':  *code = HID_KEYBOARD_0;             break;
        case '-':  *code = HID_KEYBOARD_MINUS;         break;
        case '=':  *code = HID_KEYBOARD_EQUAL;         break;
        case '[':  *code = HID_KEYBOARD_LEFT_BRACKET;  break;
        case ']':  *code = HID_KEYBOARD_RIGHT_BRACKET; break;
        case '\\': *code = HID_KEYBOARD_BACKSLASH;     break;
        case ';':  *code = HID_KEYBOARD_SEMICOLON;     break;
        case '\'': *code = HID_KEYBOARD_QUOTE;         break;
        case '`':  *code = HID_KEYBOARD_GRAVE;         break;
        case ',':  *code = HID_KEYBOARD_COMMA;         break;
        case '.':  *code = HID_KEYBOARD_DOT;           break;
        case '/':  *code = HID_KEYBOARD_SLASH;         break;

        case '!': *code = HID_KEYBOARD_1;             *shift = true; break;
        case '@': *code = HID_KEYBOARD_2;             *shift = true; break;
        case '#': *code = HID_KEYBOARD_3;             *shift = true; break;
        case '$': *code = HID_KEYBOARD_4;             *shift = true; break;
        case '%': *code = HID_KEYBOARD_5;             *shift = true; break;
        case '^': *code = HID_KEYBOARD_6;             *shift = true; break;
        case '&': *code = HID_KEYBOARD_7;             *shift = true; break;
        case '*': *code = HID_KEYBOARD_8;             *shift = true; break;
        case '(': *code = HID_KEYBOARD_9;             *shift = true; break;
        case ')': *code = HID_KEYBOARD_0;             *shift = true; break;
        case '_': *code = HID_KEYBOARD_MINUS;         *shift = true; break;
        case '+': *code = HID_KEYBOARD_EQUAL;         *shift = true; break;
        case '{': *code = HID_KEYBOARD_LEFT_BRACKET;  *shift = true; break;
        case '}': *code = HID_KEYBOARD_RIGHT_BRACKET; *shift = true; break;
        case '|': *code = HID_KEYBOARD_BACKSLASH;     *shift = true; break;
        case ':': *code = HID_KEYBOARD_SEMICOLON;     *shift = true; break;
        case '"': *code = HID_KEYBOARD_QUOTE;         *shift = true; break;
        case '~': *code = HID_KEYBOARD_GRAVE;         *shift = true; break;
        case '<': *code = HID_KEYBOARD_COMMA;         *shift = true; break;
        case '>': *code = HID_KEYBOARD_DOT;           *shift = true; break;
        case '?': *code = HID_KEYBOARD_SLASH;         *shift = true; break;

        default: return false;
    }
    return true;
}

static const char *type_list_cb(int selected_item, void *data,
                                 char *buffer, size_t buffer_len)
{
    (void)data;

    if (selected_item < 0 || selected_item >= num_entries)
        return NULL;

    rb->snprintf(buffer, buffer_len, "%s%s", entries[selected_item].title,
                 entries[selected_item].send_enter ? " [Enter]" : "");
    return buffer;
}

static bool parse_entry_line(char *line, struct hidtype_entry *entry)
{
    char *title = line;
    char *text = rb->strchr(line, HIDTYPE_SEP);
    char *flag;

    if (!text)
        return false;
    *text++ = '\0';

    flag = rb->strchr(text, HIDTYPE_SEP);
    if (!flag)
        return false;
    *flag++ = '\0';

    rb->strlcpy(entry->title, title, MAX_TITLE_LEN);
    rb->strlcpy(entry->text, text, MAX_STRING_LEN);
    entry->send_enter = (*flag == '1');
    return true;
}

static void load_entries(void)
{
    char line[MAX_TITLE_LEN + MAX_STRING_LEN + 8];
    int fd = rb->open(HIDTYPE_FILE, O_RDONLY);

    num_entries = 0;
    if (fd < 0)
        return;

    while (num_entries < MAX_ENTRIES &&
           rb->read_line(fd, line, sizeof(line)) > 0)
    {
        if (parse_entry_line(line, &entries[num_entries]))
            num_entries++;
    }

    rb->close(fd);
}

static void save_entries(void)
{
    int i;
    int fd = rb->open(HIDTYPE_FILE, O_WRONLY | O_CREAT | O_TRUNC, 0666);

    if (fd < 0)
        return;

    for (i = 0; i < num_entries; i++)
        rb->fdprintf(fd, "%s%c%s%c%d\n", entries[i].title, HIDTYPE_SEP,
                     entries[i].text, HIDTYPE_SEP,
                     entries[i].send_enter ? 1 : 0);

    rb->close(fd);
}

static void add_string(void)
{
    if (num_entries >= MAX_ENTRIES)
    {
        rb->splash(HZ, "String list full");
        return;
    }

    entries[num_entries].title[0] = '\0';
    rb->splash(HZ, "Enter title");
    if (rb->kbd_input(entries[num_entries].title, MAX_TITLE_LEN, NULL) < 0
        || entries[num_entries].title[0] == '\0')
        return;

    entries[num_entries].text[0] = '\0';
    rb->splash(HZ, "Enter text to type");
    if (rb->kbd_input(entries[num_entries].text, MAX_STRING_LEN, NULL) < 0
        || entries[num_entries].text[0] == '\0')
        return;

    entries[num_entries].send_enter = false;
    num_entries++;
    rb->gui_synclist_set_nb_items(&type_list, num_entries);
    data_changed = true;
}

static void edit_title(int index)
{
    if (index < 0 || index >= num_entries)
        return;

    if (rb->kbd_input(entries[index].title, MAX_TITLE_LEN, NULL) == 0)
        data_changed = true;
}

static void edit_text(int index)
{
    if (index < 0 || index >= num_entries)
        return;

    if (rb->kbd_input(entries[index].text, MAX_STRING_LEN, NULL) == 0)
        data_changed = true;
}

static void toggle_send_enter(int index)
{
    if (index < 0 || index >= num_entries)
        return;

    entries[index].send_enter = !entries[index].send_enter;
    data_changed = true;
}

static void delete_string(int index)
{
    int i;

    if (index < 0 || index >= num_entries)
        return;

    for (i = index; i < num_entries - 1; i++)
        entries[i] = entries[i + 1];

    num_entries--;
    rb->gui_synclist_set_nb_items(&type_list, num_entries);
    data_changed = true;
}

static int context_item_cb(int action, const struct menu_item_ex *this_item,
                            struct gui_synclist *this_list)
{
    int i = (intptr_t)this_item;
    (void)this_list;

    if (action == ACTION_REQUEST_MENUITEM && num_entries == 0 && i != 0)
        return ACTION_EXIT_MENUITEM;

    return action;
}

MENUITEM_STRINGLIST(context_m, "Menu", context_item_cb,
                     "Add string", "Edit title", "Edit text",
                     "Delete string", "Toggle send Enter");

static void context_menu(int selected_item)
{
    int selection = 0, result;
    bool exit = false;

    do
    {
        result = rb->do_menu(&context_m, &selection, NULL, false);
        switch (result)
        {
            case 0:
                add_string();
                return;
            case 1:
                edit_title(selected_item);
                return;
            case 2:
                edit_text(selected_item);
                return;
            case 3:
                delete_string(selected_item);
                return;
            case 4:
                toggle_send_enter(selected_item);
                return;
            default:
                exit = true;
                break;
        }
        rb->yield();
    } while (!exit);
}

static void send_string(const char *str, bool send_enter)
{
    uint8_t code;
    bool shift;
    int id;

    if (!rb->usb_inserted())
    {
        rb->splash(HZ, "Not connected via USB");
        return;
    }

    for (; *str != '\0'; str++)
    {
        if (!ascii_to_hid(*str, &code, &shift))
            continue;

        id = shift ? (code | (HID_KEYBOARD_LEFT_SHIFT << 8)) : code;
        rb->usb_hid_send(HID_USAGE_PAGE_KEYBOARD_KEYPAD, id);
        rb->sleep(HID_KEY_DELAY);
    }

    if (send_enter)
    {
        rb->usb_hid_send(HID_USAGE_PAGE_KEYBOARD_KEYPAD, HID_KEYBOARD_RETURN);
        rb->sleep(HID_KEY_DELAY);
    }
}

static void type_selected(int index)
{
    if (index < 0 || index >= num_entries)
        return;

    send_string(entries[index].text, entries[index].send_enter);
}

enum plugin_status plugin_start(const void *parameter)
{
    int button;
    bool done = false;

    (void)parameter;

    load_entries();

    rb->gui_synclist_init(&type_list, type_list_cb, NULL, false, 1, NULL);
    rb->gui_synclist_set_title(&type_list, "HID Type", NOICON);
    rb->gui_synclist_set_nb_items(&type_list, num_entries);
    rb->gui_synclist_select_item(&type_list, 0);

    while (!done)
    {
        rb->gui_synclist_draw(&type_list);
        button = rb->get_action(CONTEXT_LIST, TIMEOUT_BLOCK);
        if (rb->gui_synclist_do_button(&type_list, &button))
            continue;

        switch (button)
        {
            case ACTION_STD_OK:
                type_selected(rb->gui_synclist_get_sel_pos(&type_list));
                break;
            case ACTION_STD_CONTEXT:
                context_menu(rb->gui_synclist_get_sel_pos(&type_list));
                break;
            case ACTION_STD_CANCEL:
                done = true;
                break;
        }
        rb->yield();
    }

    if (data_changed)
        save_entries();

    return PLUGIN_OK;
}
