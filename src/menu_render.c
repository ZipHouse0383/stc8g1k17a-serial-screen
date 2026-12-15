#include "menu.h"
#include "ssd1306.h"

#define SCROLL_ACTIVE          0x20
#define SCROLL_PENDING         0x40
#define SLIDE_ACTIVE           0x20
#define SLIDE_ENTER_PENDING    0x40
#define SLIDE_EXIT_PENDING     0x80
#define SLIDE_DIRECTION        0x10
#define MENU_ARROW_COLUMN      120

volatile bit render_flag = 0;
bit render_busy = 0;

static unsigned char interval = 10;
static unsigned char factor = 4;

static unsigned int initial_line;
static unsigned int start_line = 0;
static unsigned int target_line = 0;
static unsigned char page_span;
static unsigned char scroll_pages;
static unsigned char scroll_cfg;        // 位5=滚动中, 位6=待启动, 低3位=页数-1

static unsigned char xdata slide_buffer[256];
static unsigned int slide_current_col;
static unsigned char slide_cfg;         // 低3位=页号, 位4=方向, 位5=进行中, 位6=进入, 位7=退出

static char code blank_line[] = "                     ";

static void RenderLine(unsigned char line, const char *text, unsigned char reverse_pos)
{
    unsigned char length = 0;
    while (length < 21 && text[length]) length++;
    if (length) SSD1306_ShowString(line, 0, text, reverse_pos);
    if (length < 21) SSD1306_ShowString(line, length * 6, blank_line + length, 0xFF);
}

static void Menu_ShowArrow(bit visible)
{
    SSD1306_ShowString((start_line >> 13) & 7,
                       MENU_ARROW_COLUMN,
                       visible ? "<" : " ",
                       0xFF);
}

static void ExpDecay(unsigned int *current, unsigned int target)
{
    unsigned int step = (target - *current) / factor;
    if (step == 0) step = 1;
    *current += step;
}

static void Menu_SetScroll(unsigned char pages)
{
    scroll_pages = pages;
    scroll_cfg = SCROLL_ACTIVE;
    render_busy = 1;
    page_span = 0;
    Menu_ShowArrow(0);
    initial_line = start_line;
    target_line = start_line + ((unsigned int)pages * 8 << 10);
}

static void Menu_Scroll(void)
{
    unsigned int remaining = target_line - start_line;
    unsigned char completed;
    unsigned char advance;
    MenuItem *item;

    if (remaining <= 256) start_line = target_line;
    else ExpDecay(&start_line, target_line);
    SSD1306_StartLine(start_line >> 10);

    completed = (start_line - initial_line) >> 13;
    while (page_span < completed) {
        item = CurrentItem;
        advance = 8 - scroll_pages + page_span;
        while (advance--) item = item->Next;
        RenderLine(((initial_line >> 13) + page_span) & 7, item->Text, 0xFF);
        page_span++;
    }

    if (start_line == target_line) {
        scroll_cfg = 0;
        render_busy = 0;
        Menu_ShowArrow(1);
    }
}

static void Menu_SetSlide(unsigned char page, const char *old_text,
                          const char *new_text, bit direction)
{
    unsigned char i;
    unsigned char j;
    unsigned int offset;

    slide_cfg = SLIDE_ACTIVE | (direction ? SLIDE_DIRECTION : 0) | page;
    render_busy = 1;
    slide_current_col = 0;
    Menu_ShowArrow(0);

    for (i = 0; i < 128; i++) {
        slide_buffer[i] = 0;
        slide_buffer[128 + i] = 0;
    }
    offset = direction ? 128 : 0;
    for (i = 0; i < 21 && old_text[i]; i++) {
        for (j = 0; j < 6; j++)
            slide_buffer[offset + i * 6 + j] = OLED_F6x8[old_text[i] - ' '][j];
    }
    offset = direction ? 0 : 128;
    for (i = 0; i < 21 && new_text[i]; i++) {
        for (j = 0; j < 6; j++)
            slide_buffer[offset + i * 6 + j] = OLED_F6x8[new_text[i] - ' '][j];
    }
}

static void Menu_Slide(void)
{
    unsigned char column;
    bit exiting = (slide_cfg & SLIDE_DIRECTION) != 0;

    if (65535 - slide_current_col <= 128) slide_current_col = 65535;
    else ExpDecay(&slide_current_col, 65535);
    column = slide_current_col >> 9;
    SSD1306_ShowPageBuffer(slide_cfg & 7,
                           slide_buffer + (exiting ? (128 - column) : column));

    if (slide_current_col == 65535) {
        SSD1306_ShowPageBuffer(slide_cfg & 7, slide_buffer + (exiting ? 0 : 128));
        slide_cfg = 0;
        render_busy = 0;
        if (exiting) {
            modifying = 0;
            Menu_ShowArrow(1);
        }
    }
}

static void Menu_RenderModify(void)
{
    unsigned char i;
    unsigned char first_digit = 1;

    if (modify_buffer[2] != '.') {
        for (i = 1; i < 14; i++) {
            if (modify_buffer[i] != '0') break;
            modify_buffer[i] = ' ';
        }
        first_digit = i;
    }

    if (slide_cfg & SLIDE_ENTER_PENDING)
        Menu_SetSlide((start_line >> 13) & 7, CurrentItem->Text, modify_buffer, 0);
    else if (slide_cfg & SLIDE_EXIT_PENDING)
        Menu_SetSlide((start_line >> 13) & 7, modify_buffer, CurrentItem->Text, 1);
    else
        RenderLine((start_line >> 13) & 7, modify_buffer, modify_pos);

    if (modify_buffer[2] != '.') {
        for (i = 1; i < first_digit; i++) modify_buffer[i] = '0';
    }
}

void Menu_Render(void)
{
    if (!render_flag) return;
    render_flag = 0;

    if (slide_cfg & SLIDE_ACTIVE) Menu_Slide();
    else if (scroll_cfg & SCROLL_ACTIVE) Menu_Scroll();
    else if (modifying) Menu_RenderModify();
    else if (scroll_cfg & SCROLL_PENDING) Menu_SetScroll((scroll_cfg & 7) + 1);
}

void Menu_FullRender(void)
{
    unsigned char page;
    MenuItem *item = CurrentItem;

    Menu_RenderCancel();
    for (page = 0; page < 8; page++) {
        RenderLine(page, item->Text, 0xFF);
        item = item->Next;
    }
    Menu_ShowArrow(1);
}

void Menu_ScrollCMD(unsigned char pages)
{
    if (pages < 1) pages = 1;
    if (pages > 7) pages = 7;
    scroll_cfg = SCROLL_PENDING | (pages - 1);
    render_busy = 1;
}

void Menu_SlideCMD(unsigned char enter)
{
    slide_cfg = enter ? SLIDE_ENTER_PENDING : SLIDE_EXIT_PENDING;
    render_busy = 1;
}

void Menu_RenderCancel(void)
{
    scroll_cfg = 0;
    slide_cfg = 0;
    render_busy = 0;
    slide_current_col = 0;
    start_line = 0;
    initial_line = 0;
    target_line = 0;
    SSD1306_StartLine(0);
}

void Menu_SetAnimationFactor(unsigned char value)
{
    if (value < 2) value = 2;
    else if (value > 16) value = 16;
    factor = value;
}

void Menu_SetFrameInterval(unsigned char value)
{
    if (value < 1) value = 1;
    else if (value > 50) value = 50;
    interval = value;
}

void Menu_Tick(void)
{
    static unsigned char ticks = 0;
    if (++ticks >= interval) {
        ticks = 0;
        render_flag = 1;
    }
}
