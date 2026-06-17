// ui.h - minimal scrolling menu engine. New modules just add a menu_item_t.
#pragma once

typedef void (*menu_cb_t)(void);

typedef struct {
    const char *name;
    menu_cb_t   run;   // called on click; returns here when the module exits
} menu_item_t;

// Draw + drive a menu until the user long-presses to leave (returns).
// Encoder scrolls, click runs the selected item.
void ui_menu(const char *title, const menu_item_t *items, int count);

// The firmware's top-level menu. Never returns.
void ui_main_menu(void);
