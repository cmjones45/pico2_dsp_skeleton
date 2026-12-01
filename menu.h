
#ifndef MENU_H
#define MENU_H

#include <stdbool.h>

// Maximum number of effects that can be selected
#define MAX_SELECTED_EFFECTS 3

// Initialize menu
void menu_init();

// Move highlighted effect using rotary encoder
void menu_rotate(int direction);

// Select or deselect highlighted effect
// Returns true if an effect selection changed.
bool menu_select();

// True while editing the master wet/dry mix.
bool menu_is_master_mix_screen();

// Current master mix level, from 0 (dry) to 100 (wet).
int menu_get_master_mix_percent();

// Get currently highlighted effect
int menu_get_highlighted();

// Get number of selected effects (0 to 3)
int menu_get_selected_count();

// Get selected effect at a specific slot
// Returns -1 if slot is empty or invalid
int menu_get_selected_at(int slot);

// Check whether an effect is selected
bool menu_is_selected(int effect_index);

// Get an effect's position in the selected chain (0 if not selected)
int menu_get_selected_order(int effect_index);

// Check if OLED needs updating
bool menu_needs_update();

// Mark OLED update as completed
void menu_clear_update();

#endif // MENU_H
