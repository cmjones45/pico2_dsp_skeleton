
#include "menu.h"
#include "audio_effects.h"

// Menu state
static int highlighted_effect = 0;
static bool master_mix_screen = false;
static int master_mix_percent = 100;

static int selected_effects[MAX_SELECTED_EFFECTS] = {-1, -1, -1};
static int selected_count = 0;

static bool menu_dirty = true;

// Initialize menu
void menu_init()
{
    highlighted_effect = 0;
    master_mix_screen = false;
    master_mix_percent = 100;
    selected_count = 0;

    for (int i = 0; i < MAX_SELECTED_EFFECTS; i++)
    {
        selected_effects[i] = -1;
    }

    menu_dirty = true;
}

// Scroll through available effects
void menu_rotate(int direction)
{
    if (direction == 0)
        return;

    if (master_mix_screen)
    {
        int updated_mix = master_mix_percent + direction;
        if (updated_mix < 0)
            updated_mix = 0;
        if (updated_mix > 100)
            updated_mix = 100;

        if (updated_mix != master_mix_percent)
        {
            master_mix_percent = updated_mix;
            menu_dirty = true;
        }
        return;
    }

    const int menu_item_count = TOTAL_EFFECTS + 1;
    if (menu_item_count <= 0)
        return;

    highlighted_effect =
        (highlighted_effect + direction % menu_item_count
         + menu_item_count) % menu_item_count;

    menu_dirty = true;
}

// Select or deselect an effect
bool menu_select()
{
    if (master_mix_screen)
    {
        master_mix_screen = false;
        menu_dirty = true;
        return false;
    }

    if (highlighted_effect == TOTAL_EFFECTS)
    {
        master_mix_screen = true;
        menu_dirty = true;
        return false;
    }

    // Check whether effect is already selected
    for (int i = 0; i < selected_count; i++)
    {
        if (selected_effects[i] == highlighted_effect)
        {
            // Remove effect and shift remaining slots
            for (int j = i; j < selected_count - 1; j++)
            {
                selected_effects[j] = selected_effects[j + 1];
            }

            selected_count--;
            selected_effects[selected_count] = -1;

            menu_dirty = true;
            return true;
        }
    }

    // Cannot select more than three
    if (selected_count >= MAX_SELECTED_EFFECTS)
        return false;

    // Add effect
    selected_effects[selected_count] = highlighted_effect;
    selected_count++;

    menu_dirty = true;
    return true;
}

bool menu_is_master_mix_screen()
{
    return master_mix_screen;
}

int menu_get_master_mix_percent()
{
    return master_mix_percent;
}

int menu_get_highlighted()
{
    return highlighted_effect;
}

int menu_get_selected_count()
{
    return selected_count;
}

int menu_get_selected_at(int slot)
{
    if (slot < 0 || slot >= selected_count)
        return -1;

    return selected_effects[slot];
}

bool menu_is_selected(int effect_index)
{
    for (int i = 0; i < selected_count; i++)
    {
        if (selected_effects[i] == effect_index)
            return true;
    }

    return false;
}

int menu_get_selected_order(int effect_index)
{
    for (int i = 0; i < selected_count; i++)
    {
        if (selected_effects[i] == effect_index)
            return i + 1;
    }

    return 0;
}

bool menu_needs_update()
{
    return menu_dirty;
}

void menu_clear_update()
{
    menu_dirty = false;
}
