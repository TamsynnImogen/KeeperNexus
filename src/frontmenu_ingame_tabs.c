/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file frontmenu_ingame_tabs.c
 *     Main in-game GUI, visible during gameplay.
 * @par Purpose:
 *     Functions to show and maintain tabbed menu appearing ingame.
 * @par Comment:
 *     None.
 * @author   KeeperFX Team
 * @date     05 Jan 2009 - 03 Jan 2011
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#include "pre_inc.h"
#include "kfx/ui/hd_ui.h"
#include "observer.h"
#include "kfx/renderer/RendererManager.h"
#include "kfx/renderer/RendererBridge_UI.h"
#include "frontmenu_ingame_tabs.h"
#include "nexus_sandbox.h"
#include "nexus_aspects.h"
#include "globals.h"
#include "bflib_basics.h"

#include "bflib_keybrd.h"
#include "bflib_guibtns.h"
#include "bflib_sound.h"
#include "config_sounds.h"
#include "bflib_sprite.h"
#include "bflib_sprfnt.h"
#include "bflib_vidraw.h"
#include "bflib_text.h"
#include "player_data.h"
#include "dungeon_data.h"
#include "thing_data.h"
#include "thing_stats.h"
#include "thing_traps.h"
#include "thing_doors.h"
#include "creature_control.h"
#include "creature_graphics.h"
#include "creature_states.h"
#include "creature_states_rsrch.h"
#include "creature_instances.h"
#include "config_strings.h"
#include "config_translation.h"
#include "config_creature.h"
#include "config_magic.h"
#include "config_trapdoor.h"
#include "config_terrain.h"
#include "config_spritecolors.h"
#include "engine_render.h"
#include "room_workshop.h"
#include "room_list.h"
#include "gui_frontbtns.h"
#include "gui_frontmenu.h"
#include "gui_parchment.h"
#include "gui_draw.h"
#include "custom_sprites.h"
#include "packets.h"
#include "magic_powers.h"
#include "player_computer.h"
#include "player_instances.h"
#include "player_utils.h"
#include "config_players.h"
#include "config_settings.h"
#include "frontmenu_ingame_evnt.h"
#include "frontmenu_ingame_opts.h"
#include "frontmenu_ingame_map.h"
#include "frontend.h"
#include "front_input.h"
#include "game_legacy.h"
#include "local_camera.h"
#include "local_hand.h"
#include "local_possession.h"
#include "net_game.h"
#include "net_spectator.h"
#include "keeperfx.hpp"
#include "vidfade.h"
#include "config_keeperfx.h"
#include "kjm_input.h"
#include "custom_sprites.h"
#include "sprites.h"
#include "kfx/ui/sidebar_tab_icons.h"
#include "nexus_rituals.h"
#include "api.h"
#include "gui_topmsg.h"
#include "post_inc.h"

struct Around const draw_square[] = {
{ 0, 0},
{ 1, 0},{ 1, 1},{ 0, 1},{-1, 1},{-1, 0},{-1,-1},{ 0,-1},
{ 1,-1},{ 2,-1},{ 2, 0},{ 2, 1},{ 2, 2},{ 1, 2},{ 0, 2},
{-1, 2},{-2, 2},{-2, 1},{-2, 0},{-2,-1},{-2,-2},{-1,-2},
{ 0,-2},{ 1,-2},{ 2,-2},{ 3,-2},{ 3,-1},{ 3, 0},{ 3, 1},
{ 3, 2},{ 3, 3},{ 2, 3},{ 1, 3},{ 0, 3},{-1, 3},{-2, 3}
};

const short pixels_needed[] = {
    1,
    1,
    AROUND_2x2_PIXEL,
    AROUND_3x3_PIXEL,
    AROUND_4x4_PIXEL,
    AROUND_5x5_PIXEL,
    AROUND_6x6_PIXEL,
};

int32_t activity_list[24];
char gui_room_type_highlighted;
char gui_door_type_highlighted;
char gui_trap_type_highlighted;
char gui_creature_type_highlighted;
unsigned long first_person_instance_top_half_selected;

static unsigned char info_page;

enum SidebarColour {
    SidebarBackground,
    SidebarInset,
    SidebarBorder,
    SidebarSelected,
    SidebarInUse,
    SidebarGold,
    SidebarText,
    SidebarMuted,
    SidebarResearch,
    SidebarManufacturing,
    SidebarAlchemy,
    SidebarRitual,
    SidebarManaPrice,
    SidebarManaLock,
    SidebarColourCount,
};

static TbPixel sidebar_colours[SidebarColourCount];

enum { SIDEBAR_FIRST_CHAR = 32, SIDEBAR_LAST_CHAR = 126, SIDEBAR_GLYPH_LIMIT = 32 };

struct SidebarGlyph {
    unsigned char width;
    uint32_t rows[SIDEBAR_GLYPH_LIMIT];
};

struct SidebarFont {
    int height;
    const struct SidebarGlyph *glyphs;
    struct TbSpriteSheet *sheet;
};

#include "kfx/ui/sidebar_font_data.h"

static struct TbSpriteSheet *create_sidebar_font(const struct SidebarFont *font)
{
    char name[24];
    snprintf(name, sizeof(name), "sidebar-%d", font->height);
    struct TbSpriteSheet *sheet = load_nexus_font(name);
    if (sheet != NULL)
        return sheet;
    sheet = create_spritesheet();
    if (sheet == NULL)
        return NULL;

    // The game font lookup reserves sprite 0 before the space character.
    const unsigned char blank[SIDEBAR_MAX_GLYPH_HEIGHT] = {0};
    if (!add_sprite(sheet, 1, font->height, font->height, blank))
    {
        free_spritesheet(&sheet);
        return NULL;
    }
    for (int codepoint = SIDEBAR_FIRST_CHAR; codepoint <= SIDEBAR_LAST_CHAR; codepoint++)
    {
        const struct SidebarGlyph *glyph = &font->glyphs[codepoint - SIDEBAR_FIRST_CHAR];
        unsigned char runs[SIDEBAR_MAX_GLYPH_HEIGHT * (2 * SIDEBAR_GLYPH_LIMIT + 1)];
        int length = 0;
        for (int y = 0; y < font->height; y++)
        {
            for (int x = 0; x < glyph->width;)
            {
                const int start = x;
                const TbBool ink = (glyph->rows[y] >> x) & 1;
                do {
                    x++;
                } while (x < glyph->width && ((glyph->rows[y] >> x) & 1) == ink);
                const int count = x - start;
                runs[length++] = ink ? count : (unsigned char)-count;
                if (ink)
                {
                    memset(&runs[length], 255, count);
                    length += count;
                }
            }
            runs[length++] = 0;
        }
        if (!add_sprite(sheet, glyph->width, font->height, length, runs))
        {
            free_spritesheet(&sheet);
            return NULL;
        }
    }
    return sheet;
}

void free_sidebar_resources(void)
{
    for (size_t i = 0; i < sizeof(sidebar_fonts) / sizeof(sidebar_fonts[0]); i++)
        free_font(&sidebar_fonts[i].sheet);
    free_stone_backgrounds();
    free_sidebar_tab_icons();
}

static const struct TbSpriteSheet *sidebar_font_for_label(const char *text, int width, int height)
{
    const struct TbSpriteSheet *best_font = NULL;
    for (size_t i = 0; i < sizeof(sidebar_fonts) / sizeof(sidebar_fonts[0]); i++)
    {
        struct SidebarFont *font = &sidebar_fonts[i];
        if (font->sheet == NULL)
            font->sheet = create_sidebar_font(font);
        if (font->sheet == NULL)
            continue;
        int text_width = 0;
        const char *ch = text;
        for (; *ch != '\0';)
        {
            size_t length;
            const uint32_t codepoint = read_utf_8_codepoint(ch, &length);
            const struct TbSprite *glyph = LbFontCharSprite(font->sheet, codepoint);
            if (length == 0 || glyph == NULL)
                break;
            text_width += glyph->SWidth;
            ch += length;
        }
        if (*ch == '\0' && (best_font == NULL || (font->height <= height && text_width <= width)))
            best_font = font->sheet;
    }
    return best_font;
}

static void update_sidebar_colours(void)
{
    static const unsigned char rgb[SidebarColourCount][3] = {
        {10,  9,  8}, // Background
        { 6,  6,  6}, // Inset
        {28, 22, 14}, // Border
        {24, 14, 10}, // Selected
        {24, 41, 28}, // In use
        {62, 49, 26}, // Gold
        {57, 49, 37}, // Text
        {38, 34, 28}, // Muted
        {34, 21, 45}, // Research
        {41, 30, 17}, // Manufacturing
        {19, 40, 27}, // Alchemy
        {47, 26, 51}, // Ritual
        {34, 52, 63}, // Mana price
        {50, 39, 62}, // Mana lock
    };
    static unsigned char last_palette[PALETTE_SIZE];
    static TbBool have_palette;
    const unsigned char *palette = RendererGetActivePalette();
    if (palette == NULL || (have_palette && memcmp(last_palette, palette, sizeof(last_palette)) == 0))
        return;
    memcpy(last_palette, palette, sizeof(last_palette));
    have_palette = true;
    for (int i = 0; i < SidebarColourCount; i++)
        sidebar_colours[i] = LbPaletteFindColour(palette, rgb[i][0], rgb[i][1], rgb[i][2]);
}

static void sidebar_frame(int x, int y, int width, int height, TbPixel edge, TbPixel fill)
{
    const unsigned int flags = RendererGetDrawFlags();
    RendererSetDrawFlags(0);
    LbDrawBox(x, y, width, height, edge);
    if (width > 2 && height > 2)
        LbDrawBox(x + 1, y + 1, width - 2, height - 2, fill);
    RendererSetDrawFlags(flags);
}

static void sidebar_label_coloured(const char *text, int x, int y, int width, int height, TbPixel colour, TbBool centered, uint32_t rgb)
{
    if (width <= 2 || height <= 0 || *text == '\0')
        return;
    const struct TbSpriteSheet *saved_font = lbFontPtr;
    const TbBool saved_byte_coding = dbc_enabled;
    const struct TbSpriteSheet *font = sidebar_font_for_label(text, width - 2, height);
    if (font != NULL)
    {
        LbTextSetFont(font);
        LbTextUseByteCoding(false);
    }
    const int text_height = LbTextLineHeight();
    const int text_width = LbTextStringWidthM(text, 16);
    int scale = min(height * 16 / max(1, text_height), (width - 2) * 16 / max(1, text_width));
    // Draw bitmap glyphs on their native pixel grid whenever the label fits.
    if (font != NULL && scale >= 16 && get_nexus_font_glyph(font, ' ') == NULL)
        scale = scale / 16 * 16;
    if (scale > 0 && text_height > 0 && text_width > 0)
    {
        if (centered)
            x += (width - LbTextStringWidthM(text, scale)) / 2;
        y += (height - text_height * scale / 16) / 2;
        const unsigned int flags = RendererGetDrawFlags();
        const TbPixel old_colour = RendererGetDrawColour();
        RendererSetDrawFlags(Lb_TEXT_ONE_COLOR);
        RendererSetDrawColour(colour);
        if (rgb == UINT32_MAX)
            LbTextDrawResized(x, y, scale, text);
        else
            RendererTextDrawResizedRGB(x, y, scale, text, rgb);
        RendererSetDrawColour(old_colour);
        RendererSetDrawFlags(flags);
    }
    if (font != NULL)
    {
        LbTextSetFont(saved_font);
        LbTextUseByteCoding(saved_byte_coding);
    }
}

static void sidebar_label(const char *text, int x, int y, int width, int height, TbPixel colour, TbBool centered)
{
    sidebar_label_coloured(text, x, y, width, height, colour, centered, UINT32_MAX);
}

static TbPixel sidebar_item_background(TbBool selected, TbBool in_use)
{
    if (in_use)
        return sidebar_colours[SidebarInUse];
    return sidebar_colours[selected ? SidebarSelected : SidebarInset];
}

static void sidebar_item_frame(const struct GuiButton *button, TbBool selected, TbBool in_use)
{
    const TbBool highlight = selected || ((button->flags & (LbBtnF_Enabled | LbBtnF_MouseOver)) ==
        (LbBtnF_Enabled | LbBtnF_MouseOver));
    sidebar_frame(button->scr_pos_x, button->scr_pos_y, button->width, button->height,
        sidebar_colours[highlight ? SidebarGold : SidebarBorder], sidebar_item_background(selected, in_use));
}

static void sidebar_button_frame(const struct GuiButton *button, TbBool selected)
{
    sidebar_item_frame(button, selected, false);
}

static void sidebar_draw_emblem(const struct GuiButton *button, int width, const struct TbSprite *sprite)
{
    UIRenderer_SubmitButtonSprite(button->scr_pos_x + (width - sprite->SWidth) / 2,
        button->scr_pos_y + (button->height - sprite->SHeight) / 2, 16, sprite);
}

static void sidebar_button_label(const struct GuiButton *button, const char *text, TbBool selected)
{
    sidebar_button_frame(button, selected);
    const int padding = max(1, button->height / 14);
    const enum SidebarColour colour = (button->flags & LbBtnF_Enabled) == 0 ? SidebarMuted
        : (button->flags & LbBtnF_MouseOver) != 0 ? SidebarGold : SidebarText;
    sidebar_label(text, button->scr_pos_x + padding, button->scr_pos_y + padding, button->width - 2 * padding,
        button->height - 2 * padding, sidebar_colours[colour], true);
}

static enum NexusFaction sandbox_summon_faction = NexusFaction_Keeper;
static const char *const sandbox_faction_names[NexusFaction_Count] = {
    [NexusFaction_Keeper] = "Keeper",
    [NexusFaction_Hero] = "Hero",
    [NexusFaction_SilentHill] = "Silent Hill",
};
static ThingModel sandbox_creature_model;
static int sandbox_creature_level = 1;

static void cycle_sandbox_creature(int step)
{
    const int count = game.conf.crtr_conf.model_count - 1;
    int model = sandbox_creature_model;
    for (int i = 0; i < count; ++i)
    {
        model = 1 + (model - 1 + step + count) % count;
        if (nexus_sandbox_creature_faction(model) == sandbox_summon_faction)
        {
            sandbox_creature_model = model;
            return;
        }
    }
    sandbox_creature_model = 0;
}

void maintain_sandbox_summon_control(struct GuiButton *button)
{
    if (!nexus_sandbox_active() || network_is_active())
    {
        button->flags &= ~(LbBtnF_Visible | LbBtnF_Enabled);
        return;
    }
    if (nexus_sandbox_creature_faction(sandbox_creature_model) != sandbox_summon_faction)
    {
        sandbox_creature_model = 0;
        cycle_sandbox_creature(1);
        if (sandbox_creature_model == 0 && sandbox_summon_faction != NexusFaction_Keeper)
        {
            sandbox_summon_faction = NexusFaction_Keeper;
            cycle_sandbox_creature(1);
        }
    }
    button->flags |= LbBtnF_Visible | LbBtnF_Enabled;
    const long control = button->content.lval;
    if ((control == SandboxLowerLevel && sandbox_creature_level <= 1)
        || (control == SandboxHigherLevel && sandbox_creature_level >= CREATURE_MAX_LEVEL)
        || (sandbox_creature_model == 0 && (control == SandboxPreviousCreature || control == SandboxNextCreature || control == SandboxSummon)))
        button->flags &= ~LbBtnF_Enabled;
}

void gui_sandbox_summon_control(struct GuiButton *button)
{
    char level[24];
    const char *label;
    switch (button->content.lval)
    {
    case SandboxFactionName:
        label = sandbox_faction_names[sandbox_summon_faction];
        break;
    case SandboxPreviousFaction:
    case SandboxPreviousCreature: label = "<"; break;
    case SandboxNextFaction:
    case SandboxNextCreature: label = ">"; break;
    case SandboxCreatureName:
    {
        if (sandbox_creature_model == 0)
        {
            label = "No creatures";
            break;
        }
        const struct CreatureModelConfig *stats = creature_stats_get(sandbox_creature_model);
        label = get_string(stats->namestr_idx);
        if (label[0] == '\0' || stats->namestr_idx == GUIStr_Empty)
            label = creature_code_name(sandbox_creature_model);
        const int id = get_creature_model_icon(sandbox_creature_model, CGI_QuerySymbol);
        const struct TbSprite *icon = id > 0 ? get_button_sprite(id) : NULL;
        if (icon != NULL && icon->SWidth > 0 && icon->SHeight > 0)
        {
            const int padding = max(1, button->height / 14);
            const int size = max(1, min(button->height - 2 * padding, button->width / 4));
            const int extent = max(icon->SWidth, icon->SHeight);
            const int width = max(1, size * icon->SWidth / extent);
            const int height = max(1, size * icon->SHeight / extent);
            sidebar_button_frame(button, false);
            LbSpriteDrawScaled(button->scr_pos_x + padding, button->scr_pos_y + (button->height - height) / 2,
                icon, width, height);
            sidebar_label(label, button->scr_pos_x + width + 2 * padding, button->scr_pos_y + padding,
                button->width - width - 3 * padding, button->height - 2 * padding, sidebar_colours[SidebarText], true);
            return;
        }
        break;
    }
    case SandboxLowerLevel: label = "-"; break;
    case SandboxHigherLevel: label = "+"; break;
    case SandboxLevel:
        snprintf(level, sizeof(level), "Level %d", sandbox_creature_level);
        label = level;
        break;
    case SandboxSummon: label = "Summon near Heart"; break;
    default: return;
    }
    sidebar_button_label(button, label, false);
}

void gui_sandbox_summon_click(struct GuiButton *button)
{
    if (!nexus_sandbox_active() || network_is_active())
        return;
    switch (button->content.lval)
    {
    case SandboxPreviousFaction:
    case SandboxNextFaction:
    {
        const int count = NexusFaction_Count - 1;
        const int step = button->content.lval == SandboxPreviousFaction ? -1 : 1;
        for (int i = 0; i < count; ++i)
        {
            sandbox_summon_faction = 1 + (sandbox_summon_faction - 1 + step + count) % count;
            sandbox_creature_model = 0;
            cycle_sandbox_creature(1);
            if (sandbox_creature_model != 0)
                break;
        }
        break;
    }
    case SandboxPreviousCreature:
        cycle_sandbox_creature(-1);
        break;
    case SandboxNextCreature:
        cycle_sandbox_creature(1);
        break;
    case SandboxLowerLevel:
        sandbox_creature_level = max(1, sandbox_creature_level - 1);
        break;
    case SandboxHigherLevel:
        sandbox_creature_level = min(CREATURE_MAX_LEVEL, sandbox_creature_level + 1);
        break;
    case SandboxSummon:
        if (nexus_sandbox_creature_faction(sandbox_creature_model) == sandbox_summon_faction)
            set_players_packet_action(get_my_player(), PckA_NexusSandboxSummon,
                sandbox_creature_model, sandbox_creature_level | (sandbox_summon_faction << NexusSandboxSummonLevelBits), 0, 0);
        break;
    default: break;
    }
}

void gui_sidebar_control(struct GuiButton *button)
{
    const char *label;
    char page_number[16];
    TbBool selected = button->button_state_left_pressed != 0;
    enum SidebarTabIcon icon = SidebarTab_Count;
    switch (button->id_num)
    {
    case BID_OPTIONS: label = "Options"; break;
    case BID_MAP_ZOOM_FS: label = "Map"; break;
    case BID_MAP_ZOOM_IN: label = "+"; break;
    case BID_MAP_ZOOM_OU: label = "-"; break;
    case BID_ASSIST:
        label = api_mcp_assist_enabled() ? "MCP" : "Assist";
        selected = api_mcp_assist_enabled() || (get_my_dungeon()->computer_enabled & 1) != 0;
        break;
    case BID_INFO_TAB: label = "Info"; icon = SidebarTab_Info; selected = info_tag != 0; break;
    case BID_ROOM_TAB: label = "Rooms"; icon = SidebarTab_Rooms; selected = room_tag != 0; break;
    case BID_SPELL_TAB: label = "Magic"; icon = SidebarTab_Spells; selected = spell_tag != 0; break;
    case BID_MNFCT_TAB: label = "Craft"; icon = SidebarTab_Workshop; selected = trap_tag != 0; break;
    case BID_ALCHEMY_TAB: label = "Potions"; icon = SidebarTab_Potions; selected = alchemy_tag != 0; break;
    case BID_RITUALS_TAB: label = "Rituals"; icon = SidebarTab_Rituals; selected = rituals_tag != 0; break;
    case BID_CREATR_TAB: label = "Units"; icon = SidebarTab_Creatures; selected = creature_tag != 0; break;
    case BID_PAGE_PREVIOUS: label = "<"; break;
    case BID_PAGE_NEXT: label = ">"; break;
    case BID_PAGE_NUMBER:
        snprintf(page_number, sizeof(page_number), "%ld", button->content.lval);
        label = page_number;
        selected = true;
        break;
    default: return;
    }
    if (icon != SidebarTab_Count)
    {
        const TbBool enabled = (button->flags & LbBtnF_Enabled) != 0;
        const enum SidebarTabState state = !enabled ? SidebarTab_Disabled : selected ? SidebarTab_Active : SidebarTab_Normal;
        const int size = min(button->width - 2, button->height - 2);
        const struct TbSprite *sprite = sidebar_tab_icon(icon, state, size, sidebar_colours[SidebarInset],
            sidebar_colours[SidebarSelected]);
        if (sprite != NULL)
        {
            sidebar_button_frame(button, state == SidebarTab_Active);
            sidebar_draw_emblem(button, button->width, sprite);
            return;
        }
    }
    sidebar_button_label(button, label, selected);
}

void gui_sidebar_sell_room(struct GuiButton *button)
{
    sidebar_button_label(button, "Sell room", get_local_user_state_prediction()->work_state == PSt_Sell);
}

static int sidebar_units_per_pixel(const struct GuiMenu *menu)
{
    return max(1, (menu->width * 16 + INGAME_SIDEBAR_WIDTH / 2) / INGAME_SIDEBAR_WIDTH);
}

static void sidebar_panel_label(const struct GuiMenu *menu, const char *text, int y, int height, TbPixel colour)
{
    const int scale = sidebar_units_per_pixel(menu);
    sidebar_label(text, menu->pos_x + 6 * scale / 16, menu->pos_y + y * scale / 16,
        menu->width - 12 * scale / 16, height * scale / 16, colour, true);
}

void gui_sidebar_empty_slot(struct GuiButton *button)
{
    sidebar_frame(button->scr_pos_x, button->scr_pos_y, button->width, button->height,
        sidebar_colours[SidebarBorder], sidebar_colours[SidebarInset]);
}

static void sidebar_item_icon(const struct GuiButton *button, int sprite_index, int width)
{
    const struct TbSprite *sprite = get_panel_sprite(sprite_index);
    if (sprite->SWidth == 0 || sprite->SHeight == 0)
        return;
    const int scale = min(width * 12 / sprite->SWidth, button->height * 12 / sprite->SHeight);
    if (scale > 0)
        draw_gui_panel_sprite_centered(button->scr_pos_x + width / 2, button->scr_pos_y + button->height / 2,
            scale, sprite_index, 0);
}

struct SidebarDetails {
    int x, y, width, line;
};

static void sidebar_detail_line(const struct SidebarDetails *details, int row, const char *text, enum SidebarColour colour)
{
    sidebar_label(text, details->x, details->y + row * details->line,
        details->width, details->line, sidebar_colours[colour], false);
}

static struct SidebarDetails sidebar_details_card_rows(struct GuiButton *button, int icon_width, const char *name,
    int rows, TbBool in_use)
{
    gui_sidebar_empty_slot(button);
    if (in_use && icon_width > 2)
        LbDrawBox(button->scr_pos_x + 1, button->scr_pos_y + 1, icon_width - 2, button->height - 2,
            sidebar_item_background(false, true));
    const int inset = max(1, button->height / 20);
    const struct SidebarDetails details = {
        button->scr_pos_x + icon_width, button->scr_pos_y + inset,
        button->width - icon_width - 2, max(1, (button->height - 2 * inset) / rows),
    };
    sidebar_detail_line(&details, 0, name, SidebarText);
    return details;
}

static struct SidebarDetails sidebar_details_card(struct GuiButton *button, int icon_width, const char *name)
{
    return sidebar_details_card_rows(button, icon_width, name, 4, false);
}

static struct SidebarDetails sidebar_item_details(struct GuiButton *button, int sprite, const char *name)
{
    const int icon_width = sprite > 0 ? button->width / 4 : max(2, button->width / 20);
    const struct SidebarDetails details = sidebar_details_card(button, icon_width, name);
    if (sprite > 0)
        sidebar_item_icon(button, sprite, icon_width);
    return details;
}

static void sidebar_empty_details(struct GuiButton *button, const char *prompt)
{
    gui_sidebar_empty_slot(button);
    sidebar_label(prompt, button->scr_pos_x, button->scr_pos_y + button->height / 3,
        button->width, button->height / 3, sidebar_colours[SidebarMuted], true);
}

static void sidebar_slot_question(const struct GuiButton *button)
{
    sidebar_label("?", button->scr_pos_x, button->scr_pos_y, button->width, button->height / 2,
        sidebar_colours[SidebarMuted], true);
}

void maintain_alchemy_potion(struct GuiButton *button)
{
    const struct ManufactureData *item = get_manufacture_data(button->content.lval);
    const struct Dungeon *dungeon = get_players_dungeon(get_displayed_player());
    const TbBool discovered = item->tngclass == TCls_Trap && alchemy_potion_discovered(dungeon, item->tngmodel);
    set_flag_value(button->flags, LbBtnF_Enabled, discovered);
    set_flag_value(button->btype_value, LbBFeF_NoTooltip, !discovered);
}

void gui_sidebar_alchemy_potion(struct GuiButton *button)
{
    const int index = button->content.lval;
    const TbBool discovered = (button->flags & LbBtnF_Enabled) != 0;
    const TbBool selected = discovered && index == game.manufactr_element;
    sidebar_button_frame(button, selected);
    if (index <= 0)
        return;
    if (!discovered)
    {
        sidebar_slot_question(button);
        return;
    }
    {
        const struct ManufactureData *item = get_manufacture_data(index);
        const struct Dungeon *dungeon = get_players_dungeon(get_displayed_player());
        const TbBool ready = is_trap_placeable(dungeon->owner, item->tngmodel);
        const struct TbSprite *emblem = sidebar_craft_icon(trap_code_name(item->tngmodel),
            min(button->width, button->height) * 4 / 5, false, selected, !ready,
            sidebar_colours[SidebarInset], sidebar_colours[SidebarSelected]);
        if (emblem != NULL)
            sidebar_draw_emblem(button, button->width, emblem);
        else
            sidebar_item_icon(button, button->sprite_idx + !ready, button->width);
    }
}

void gui_sidebar_alchemy_details(struct GuiButton *button)
{
    const struct Dungeon *dungeon = get_players_dungeon(get_displayed_player());
    const int capacity = alchemy_storage_capacity(dungeon);
    const int stock = alchemy_stock_count(dungeon);
    const struct ManufactureData *item = get_manufacture_data(game.manufactr_element);
    const struct TrapConfigStats *potion = item->tngclass == TCls_Trap ? get_trap_model_stats(item->tngmodel) : NULL;
    char storage[48];
    if (capacity > 0)
        snprintf(storage, sizeof(storage), "Stored: %d / %d", stock, capacity);
    else
        snprintf(storage, sizeof(storage), "Stored: %d", stock);
    char text[96];

    if (potion != NULL && alchemy_potion_discovered(dungeon, item->tngmodel))
    {
        const int amount = dungeon->mnfct_info.trap_amount_placeable[item->tngmodel];
        const int icon_width = button->width / 4;
        const char *name = get_string(potion->name_stridx);
        const struct TbSprite *emblem = sidebar_craft_icon(trap_code_name(item->tngmodel),
            min(icon_width - 2, button->height - 6), true, false, amount == 0,
            sidebar_colours[SidebarInset], sidebar_colours[SidebarSelected]);
        const struct SidebarDetails details = sidebar_details_card(button, icon_width, name);
        if (emblem != NULL)
            sidebar_draw_emblem(button, icon_width, emblem);
        else
            sidebar_item_icon(button, item->bigsym_sprite_idx + (amount == 0), icon_width);
        snprintf(text, sizeof(text), "Ready to use: %d", amount);
        sidebar_detail_line(&details, 1, text, amount > 0 ? SidebarGold : SidebarMuted);
        sidebar_detail_line(&details, 2, storage, SidebarText);
        return;
    }

    const struct SidebarDetails details = sidebar_item_details(button, 0, "Potions");
    if (capacity == 0 && stock == 0)
    {
        sidebar_detail_line(&details, 1, "Build an Alchemy Lab to brew potions", SidebarMuted);
        return;
    }
    sidebar_detail_line(&details, 1, storage, SidebarGold);
    if (stock > 0)
        sidebar_detail_line(&details, 2, "Select a potion, then target the map", SidebarText);
    else if (dungeon->alchemy_last_work_turn > 0 && get_gameturn() - dungeon->alchemy_last_work_turn < 20)
        sidebar_detail_line(&details, 2, "Brewing potions", SidebarText);
    else
        sidebar_detail_line(&details, 2, "Assign an alchemist to the lab", SidebarText);
}

static int selected_ritual = Ritual_Fortify;

void gui_ritual_select(struct GuiButton *button)
{
    selected_ritual = button->content.lval;
}

void gui_ritual_slot(struct GuiButton *button)
{
    const int ritual = button->content.lval;
    const struct Dungeon *dungeon = get_players_dungeon(get_displayed_player());
    const TbBool selected = selected_ritual == ritual;
    sidebar_button_frame(button, selected);
    if (!nexus_ritual_researched(dungeon, ritual))
    {
        sidebar_slot_question(button);
        return;
    }
    const TbBool dimmed = nexus_ritual_unavailable(dungeon, ritual) != NULL;
    const struct TbSprite *emblem = sidebar_ritual_icon(ritual, min(button->width, button->height) * 4 / 5,
        selected, dimmed, sidebar_colours[SidebarInset], sidebar_colours[SidebarSelected]);
    if (emblem != NULL)
        sidebar_draw_emblem(button, button->width, emblem);
    else
        sidebar_label(nexus_ritual_recipe(ritual)->name, button->scr_pos_x + 1, button->scr_pos_y,
            button->width - 2, button->height, sidebar_colours[SidebarText], true);
    if (dungeon->ritual_preparing == ritual || nexus_ritual_active(dungeon) == ritual)
        LbDrawBox(button->scr_pos_x + 2, button->scr_pos_y + button->height - 3, button->width - 4, 1,
            sidebar_colours[SidebarGold]);
}

static TbBool selected_ritual_needs_offerings(const struct Dungeon *dungeon)
{
    return nexus_ritual_active(dungeon) == selected_ritual
        && (selected_ritual == Ritual_Sacrifice || selected_ritual == Ritual_Vampire);
}

void gui_ritual_details(struct GuiButton *button)
{
    const struct Dungeon *dungeon = get_players_dungeon(get_displayed_player());
    const int ritual = selected_ritual;
    if (!nexus_ritual_researched(dungeon, ritual))
    {
        const struct SidebarDetails details = sidebar_item_details(button, 0, "Unknown ritual");
        if (!dungeon_has_room_of_role(dungeon, RoRoF_CrHappyPray))
            sidebar_detail_line(&details, 1, "Build a Temple to discover rituals", SidebarMuted);
        else
            sidebar_detail_line(&details, 1, "Idle worshippers discover rituals", SidebarText);
        return;
    }
    const struct RitualRecipe *recipe = nexus_ritual_recipe(ritual);
    const struct SidebarDetails details = sidebar_details_card_rows(button, max(2, button->width / 20),
        recipe->name, 5, false);
    char text[96];
    sidebar_detail_line(&details, 1, recipe->effect, SidebarText);
    if (game.conf.rules[dungeon->owner].magic.mana_enabled)
    {
        const char *offerings = ritual == Ritual_Sacrifice || ritual == Ritual_Vampire ? " + 3 offerings" : "";
        snprintf(text, sizeof(text), "%d mana%s", recipe->mana, offerings);
    }
    else
        snprintf(text, sizeof(text), "%d gold", recipe->mana / 10);
    sidebar_detail_line(&details, 2, text, SidebarGold);

    const char *unavailable = nexus_ritual_unavailable(dungeon, ritual);
    if (selected_ritual_needs_offerings(dungeon))
    {
        snprintf(text, sizeof(text), "Offerings %d / %d", dungeon->ritual_offerings, RitualOfferings);
        sidebar_detail_line(&details, 3, text, SidebarGold);
        sidebar_detail_line(&details, 4, dungeon->ritual_offerings == RitualOfferings
            ? "Waiting for space to summon" : "Drop creatures on the Temple altar", SidebarText);
    }
    else if (nexus_ritual_active(dungeon) == ritual)
    {
        const GameTurn remaining = dungeon->ritual_until - get_gameturn();
        snprintf(text, sizeof(text), "%u seconds remaining", (unsigned int)((remaining + RitualTurnsPerSecond - 1) / RitualTurnsPerSecond));
        sidebar_detail_line(&details, 3, "Active", SidebarGold);
        sidebar_detail_line(&details, 4, text, SidebarText);
    }
    else if (dungeon->ritual_preparing == ritual)
    {
        const int work = nexus_ritual_required_work(dungeon);
        const TbBool ready = dungeon->ritual_progress >= work;
        if (ready)
            snprintf(text, sizeof(text), "Ready");
        else
            snprintf(text, sizeof(text), "Preparing %d%%", 100 * dungeon->ritual_progress / max(1, work));
        sidebar_detail_line(&details, 3, text, SidebarGold);
        const char *status = ready ? nexus_ritual_activation_blocked(dungeon) : nexus_ritual_status(dungeon);
        if (status != NULL)
            sidebar_detail_line(&details, 4, status, SidebarMuted);
        else if (!ready)
        {
            const int y = details.y + 4 * details.line;
            const int height = max(3, details.line - 2);
            sidebar_frame(details.x, y, details.width, height, sidebar_colours[SidebarBorder], sidebar_colours[SidebarInset]);
            const int fill = (details.width - 2) * dungeon->ritual_progress / max(1, work);
            if (fill > 0)
                LbDrawBox(details.x + 1, y + 1, fill, height - 2, sidebar_colours[SidebarRitual]);
        }
    }
    else
    {
        if (unavailable != NULL)
            sidebar_detail_line(&details, 3, unavailable, SidebarMuted);
        else if (dungeon->ritual_preparing != Ritual_None)
            sidebar_detail_line(&details, 3, "Another ritual is preparing", SidebarMuted);
        else
            sidebar_detail_line(&details, 3, "Ready to prepare", SidebarText);
        const struct RitualRecipe *active = nexus_ritual_recipe(nexus_ritual_active(dungeon));
        if (active != NULL)
        {
            snprintf(text, sizeof(text), "Active  %s", active->name);
            sidebar_detail_line(&details, 4, text, SidebarGold);
        }
    }
}

void maintain_ritual_action(struct GuiButton *button)
{
    if (observer_is_active())
    {
        button->flags &= ~LbBtnF_Enabled;
        return;
    }
    const struct Dungeon *dungeon = get_my_dungeon();
    TbBool enabled = get_my_player()->victory_state != VicS_LostLevel
        && nexus_ritual_researched(dungeon, selected_ritual);
    if (button->id_num == BID_RITUAL_CANCEL)
        enabled = enabled && (dungeon->ritual_preparing == selected_ritual || selected_ritual_needs_offerings(dungeon));
    else if (dungeon->ritual_preparing == selected_ritual)
        enabled = enabled && nexus_ritual_activation_blocked(dungeon) == NULL;
    else
        enabled = enabled && dungeon->ritual_preparing == Ritual_None && nexus_ritual_active(dungeon) != selected_ritual
            && nexus_ritual_unavailable(dungeon, selected_ritual) == NULL;
    set_flag_value(button->flags, LbBtnF_Enabled, enabled);
}

void gui_ritual_action_label(struct GuiButton *button)
{
    const struct Dungeon *dungeon = get_players_dungeon(get_displayed_player());
    const char *label;
    if (button->id_num == BID_RITUAL_CANCEL)
        label = selected_ritual_needs_offerings(dungeon) ? "End rite" : "Cancel";
    else if (nexus_ritual_active(dungeon) == selected_ritual)
        label = selected_ritual_needs_offerings(dungeon) ? "Awaiting offerings" : "Active";
    else if (dungeon->ritual_preparing == selected_ritual)
    {
        if (dungeon->ritual_progress >= nexus_ritual_required_work(dungeon))
            label = "Activate";
        else
            label = "Preparing";
    }
    else
        label = "Prepare";
    sidebar_button_label(button, label, false);
}

void gui_ritual_action(struct GuiButton *button)
{
    const struct Dungeon *dungeon = get_my_dungeon();
    const int action = button->id_num == BID_RITUAL_CANCEL ? RitualAction_Cancel
        : dungeon->ritual_preparing == selected_ritual ? RitualAction_Activate : RitualAction_Prepare;
    set_players_packet_action(get_my_player(), PckA_NexusRitual, action, selected_ritual, 0, 0);
}

static void remap_digits_to_white_numbers(char *text)
{
    char tmp[TEXT_BUFFER_LENGTH];
    size_t dst = 0;
    for (const char *src = text; *src != '\0'; ++src)
    {
        if ((*src >= '0') && (*src <= '9'))
        {
            uint32_t codepoint = white_numbers_start + (uint32_t)(*src - '0');
            size_t len = encode_utf8_codepoint(codepoint, &tmp[dst], sizeof(tmp) - dst);
            if (len == 0) {
                break;
            }
            dst += len;
        }
        else
        {
            if (dst + 1 >= sizeof(tmp)) {
                break;
            }
            tmp[dst++] = *src;
        }
    }
    tmp[dst] = '\0';
    memcpy(text, tmp, dst + 1);
}
/******************************************************************************/
/******************************************************************************/
static PlayerNumber info_panel_pos_to_player_number(int idx)
{
    if(idx == 0)
        return my_player_number;

    unsigned char current_players_count = 0;

    idx += info_page * 3;
    for (size_t i = 0; i < PLAYERS_COUNT; i++)
    {
        if(i == my_player_number || player_is_roaming(i))
            continue;

        struct PlayerInfo* player = get_player(i);
        if (player_exists(player) || player_is_seat(player)) {
            current_players_count++;
        }

        if(idx == current_players_count)
          return i;
    }
    return -1;
}

short scale_pixel(long basic_zoom)
{
    short pixels_per_map_dot = 5;
    if (basic_zoom >= ONE_PIXEL)
    {
        pixels_per_map_dot = 1;
    }
    else if (basic_zoom >= TWO_PIXELS)
    {
        pixels_per_map_dot = 2;
    }
    else if (basic_zoom >= THREE_PIXELS)
    {
        pixels_per_map_dot = 3;
    }
    else if (basic_zoom >= FOUR_PIXELS)
    {
        pixels_per_map_dot = 4;
    } // 128 = 5

    short draw_pixels = scale_fixed_DK_value(pixels_per_map_dot) * 2 / 5;
    if (draw_pixels > 6)
    {
        draw_pixels = 6; // We just support 6 pixels for now
    }
    return draw_pixels;
}

short get_pixels_scaled_and_zoomed(long basic_zoom)
{
    short draw_pixels = scale_pixel(basic_zoom);
    return pixels_needed[draw_pixels];
}

static void set_minimap_zoom(uint32_t zoom)
{
    if ((zoom < MINIMAP_ZOOM_MIN) || (zoom > MINIMAP_ZOOM_MAX))
        return;
    settings.minimap_zoom = zoom;
    save_settings();
    set_packet_action(get_local_packet(), PckA_SetUserPref, UPref_MinimapZoom, zoom, 0, 0);
}

void gui_zoom_in(struct GuiButton *gbtn)
{
    set_minimap_zoom(get_local_minimap_zoom() >> 1);
}

void gui_zoom_out(struct GuiButton *gbtn)
{
    set_minimap_zoom(get_local_minimap_zoom() << 1);
}

void gui_go_to_map(struct GuiButton *gbtn)
{
    zoom_to_parchment_map();
}

void gui_open_assist_settings(struct GuiButton *button)
{
    turn_on_menu(GMnu_AUTOPILOT);
}

void gui_toggle_mcp_assist(struct GuiButton *button)
{
    do_sound_button_click(button);
    const bool enabled = !api_mcp_assist_enabled();
    if (!api_set_mcp_assist(enabled))
    {
        show_onscreen_msg(60, "%s", "MCP Assist could not start on the configured API port");
        return;
    }
    if (enabled && (get_my_dungeon()->computer_enabled & 1) != 0)
        set_players_packet_action(get_my_player(), PckA_ToggleComputer, 0, 0, 0, 0);
}

void gui_area_mcp_assist(struct GuiButton *button)
{
    update_sidebar_colours();
    const bool enabled = api_mcp_assist_enabled();
    sidebar_button_label(button, enabled ? "MCP Assist  On" : "MCP Assist  Off", enabled);
}

void maintain_mcp_assist(struct GuiButton *button)
{
    set_flag_value(button->flags, LbBtnF_Enabled, api_mcp_assist_available());
    if (button->tooltip_stridx == GUIStr_Empty)
    {
        const TextStringId tooltip = get_string_id_by_alias("NEXUS_MCP_ASSIST_TIP");
        if (tooltip >= 0)
            button->tooltip_stridx = tooltip;
    }
}

void gui_turn_on_autopilot(struct GuiButton *gbtn)
{
    if (api_mcp_assist_enabled())
    {
        api_set_mcp_assist(false);
        return;
    }
    struct PlayerInfo* player = get_my_player();
    if (player->victory_state != VicS_LostLevel)
    {
      set_players_packet_action(player, PckA_ToggleComputer, 0, 0, 0, 0);
    }
}

void menu_tab_maintain(struct GuiButton *gbtn)
{
    struct PlayerInfo* player = get_my_player();
    if ((gbtn->id_num == BID_ALCHEMY_TAB || gbtn->id_num == BID_RITUALS_TAB) && gbtn->tooltip_stridx == GUIStr_Empty)
    {
        const TextStringId tooltip = get_string_id_by_alias(
            gbtn->id_num == BID_ALCHEMY_TAB ? "POTION_PANEL_TIP" : "RITUAL_PANEL_TIP");
        if (tooltip >= 0)
            gbtn->tooltip_stridx = tooltip;
    }
    if (player->victory_state != VicS_LostLevel || observer_is_active()) {
        gbtn->flags |= LbBtnF_Enabled;
    } else {
        gbtn->flags &= ~LbBtnF_Enabled;
    }
}

/**
 * Returns tab designation ID if the button with given designation ID is within a tab.
 * @param btn_designt_id
 */
short button_designation_to_tab_designation(short btn_designt_id)
{
    if ((btn_designt_id >= BID_QRY_IMPRSN) && (btn_designt_id <= BID_QRY_BTN3))
        return BID_INFO_TAB;
    if ( ((btn_designt_id >= BID_ROOM_TD01) && (btn_designt_id <= BID_ROOM_TD16)) || ((btn_designt_id >= BID_ROOM_TD17) && (btn_designt_id <= BID_ROOM_TD32)) )
        return BID_ROOM_TAB;
    if ( ((btn_designt_id >= BID_POWER_TD01) && (btn_designt_id <= BID_POWER_TD16)) || ((btn_designt_id >= BID_POWER_TD17) && (btn_designt_id <= BID_POWER_TD32)) || (btn_designt_id >= BID_POWER_TD33 && btn_designt_id <= BID_POWER_TD48) )
        return BID_SPELL_TAB;
    if ( ((btn_designt_id >= BID_MNFCT_TD01) && (btn_designt_id <= BID_MNFCT_TD16)) || ((btn_designt_id >= BID_MNFCT_TD17) && (btn_designt_id <= BID_MNFCT_TD32)) )
        return BID_MNFCT_TAB;
    if ((btn_designt_id >= BID_CRTR_NXWNDR) && (btn_designt_id <= BID_CRTR_NXFIGT))
        return BID_CREATR_TAB;
    return BID_DEFAULT;
}

/**
 * Converts button group and item index into designation ID.
 * To be used for referencing interface items within scripts.
 *
 * @param btn_group Group definition, from IngameButtonGroupIDs.
 * @param btn_item Item definition within group, may be room index, manufacture index, power index or just button within group index.
 */
short get_button_designation(short btn_group, short btn_item)
{
    int i;
    int n;
    struct GuiButtonInit * ibtn;
    switch (btn_group)
    {
    case GID_MINIMAP_AREA:
        return BID_MAP_ZOOM_FS+btn_item-1;
    case GID_TABS_AREA:
        return BID_INFO_TAB+btn_item-1;
    case GID_INFO_PANE:
        return BID_QRY_IMPRSN+btn_item-1;
    case GID_ROOM_PANE:
        switch (btn_item)
        {
        case TERRAIN_ITEMS_MAX+1:
            return BID_ROOM_TD16;
        }
        for (i=0; i < 4*4; i++)
        {
            ibtn = &room_menu.buttons[i];
            if (ibtn->content.lval == btn_item)
                return ibtn->id_num;
        }
        for (i=0; i < 4*4; i++)
        {
            ibtn = &room_menu2.buttons[i];
            if (ibtn->content.lval == btn_item)
                return ibtn->id_num;
        }
        break;
    case GID_POWER_PANE:
        for (i=0; i < 4*4; i++)
        {
            ibtn = &spell_menu.buttons[i];
            if (ibtn->content.lval == btn_item)
                return ibtn->id_num;
        }
        for (i=0; i < 4*4; i++)
        {
            ibtn = &spell_menu2.buttons[i];
            if (ibtn->content.lval == btn_item)
                return ibtn->id_num;
        }
        for (i=0; i < 4*4; i++)
        {
            ibtn = &spell_menu3.buttons[i];
            if (ibtn->content.lval == btn_item)
                return ibtn->id_num;
        }
        break;
    case GID_TRAP_PANE:
        switch (btn_item)
        {
        case TRAPDOOR_TYPES_MAX+1:
            return BID_MNFCT_TD10;
        }
        n = get_manufacture_data_index_for_thing(TCls_Trap, btn_item);
        for (i=0; i < 4*4; i++)
        {
            ibtn = &trap_menu.buttons[i];
            if (ibtn->content.lval == n)
                return ibtn->id_num;
        }
        for (i=0; i < 4*4; i++)
        {
            ibtn = &trap_menu2.buttons[i];
            if (ibtn->content.lval == n)
                return ibtn->id_num;
        }
        break;
    case GID_DOOR_PANE:
        switch (btn_item)
        {
        case TRAPDOOR_TYPES_MAX+1:
            return BID_MNFCT_TD10;
        }
        n = get_manufacture_data_index_for_thing(TCls_Door, btn_item);
        for (i=0; i < 4*4; i++)
        {
            ibtn = &trap_menu.buttons[i];
            if (ibtn->content.lval == n)
                return ibtn->id_num;
        }
        for (i=0; i < 4*4; i++)
        {
            ibtn = &trap_menu2.buttons[i];
            if (ibtn->content.lval == n)
                return ibtn->id_num;
        }
        break;
    case GID_CREATR_PANE:
        return BID_CRTR_NXWNDR+btn_item-1;
    case GID_MESSAGE_AREA:
        return BID_MSG_EV01+btn_item-1;
    }
    return BID_DEFAULT;
}

void maintain_turn_on_autopilot(struct GuiButton *gbtn)
{
    if (!computer_assistant_allowed()) {
        gbtn->flags &= ~LbBtnF_Enabled;
        gbtn->tooltip_stridx = GUIStr_Empty;
        return;
    }
    gbtn->flags |= LbBtnF_Enabled;
    if (api_mcp_assist_enabled())
    {
        const TextStringId tooltip = get_string_id_by_alias("NEXUS_MCP_ASSIST_TIP");
        gbtn->tooltip_stridx = tooltip < 0 ? GUIStr_Empty : tooltip;
        return;
    }
    struct PlayerInfo* player = get_my_player();
    struct Computer2* comp = get_computer_player(player->id_number);
    unsigned long cplr_model = comp->model;
    if (cplr_model < comp_player_conf.computers_count) {
        struct ComputerType* cpt = get_computer_type_template(cplr_model);
        gbtn->tooltip_stridx = cpt->tooltip_stridx;
    } else {
        ERRORLOG("Illegal computer player model %d",(int)cplr_model);
    }
}

void gui_choose_room(struct GuiButton *gbtn)
{
    // prepare to enter room build mode
    activate_room_build_mode(gbtn->content.lval, gbtn->tooltip_stridx);
}

void gui_area_event_button(struct GuiButton *gbtn)
{
    EventIndex evidx = get_my_event_button_index(gbtn->content.lval);
    if (evidx == 0) {
        return;
    }
    struct Event* event = &game.event[evidx];
    
    int spr_idx = (event->icon_idx >= 0)
    ? event->icon_idx
    : event_button_info[event->kind].bttn_sprite;

    if ((event->kind == EvKind_Objective || event->kind == EvKind_Information ||
         event->kind == EvKind_QuickInformation) &&
        is_custom_icon(event->icon_idx) &&
        evidx == my_visible_event_idx) {
        spr_idx++;
    }

    if (get_gameturn() % (2 * gui_blink_rate) >= gui_blink_rate) {
        switch (event->kind) {
        case EvKind_Information:
        case EvKind_QuickInformation:
            if (!(my_event_button_state[evidx] & EvBtnS_Read)) {
                if (!is_custom_icon(event->icon_idx) || get_custom_icon_frame_count(event->icon_idx) >= 3) {
                    spr_idx += 2;
                }
            }
            break;
        case EvKind_FriendlyFight:
        case EvKind_EnemyFight:
        case EvKind_HeartAttacked:
            if (event->mappos_x != 0 || event->mappos_y != 0) {
                spr_idx += 2;
            }
            break;
        }
    }
    int32_t draw_y = gbtn->scr_pos_y;
    if (flag_is_set(event->flags, EvF_BtnFalling)) {
        draw_y = interpolate_synced(gbtn->scr_pos_y - gbtn->height, gbtn->scr_pos_y);
    }
    const TbBool selected = gbtn->button_state_left_pressed || gbtn->button_state_right_pressed || evidx == my_visible_event_idx;
    const struct TbSprite *emblem = sidebar_notification_icon(event, min(gbtn->width, gbtn->height) * 4 / 5,
        selected, sidebar_colours[SidebarInset], sidebar_colours[SidebarSelected]);
    if (emblem != NULL)
    {
        const TbBool attention = spr_idx >= event_button_info[event->kind].bttn_sprite + 2;
        sidebar_frame(gbtn->scr_pos_x, draw_y, gbtn->width, gbtn->height,
            sidebar_colours[selected || attention ? SidebarGold : SidebarBorder],
            sidebar_colours[selected ? SidebarSelected : SidebarInset]);
        UIRenderer_SubmitButtonSprite(gbtn->scr_pos_x + (gbtn->width - emblem->SWidth) / 2,
            draw_y + (gbtn->height - emblem->SHeight) / 2, 16, emblem);
        return;
    }
    if (!gbtn->button_state_left_pressed && !gbtn->button_state_right_pressed && evidx != my_visible_event_idx) {
        if (!is_custom_icon(event->icon_idx)) {
            spr_idx++;
        }
    }
    int ps_units_per_px = simple_gui_panel_sprite_height_units_per_px(gbtn, GPS_message_rpanel_msg_questn_act, 100);
    draw_gui_panel_sprite_left(gbtn->scr_pos_x, draw_y, ps_units_per_px, spr_idx);
}

#define BAR_FULL_WIDTH 32
void gui_area_progress_bar_short(struct GuiButton *gbtn, int units_per_px, int progress, int total)
{
    int bar_fill = BAR_FULL_WIDTH;
    if (progress < 0) {
        progress = 0;
    } else
    if (progress > total) {
        progress = total;
    }
    if (total > 0)
    {
        bar_fill = 2 * ((BAR_FULL_WIDTH/2) - ((BAR_FULL_WIDTH/2) * progress / total));
        if (bar_fill < 0) {
            bar_fill = 0;
        } else
        if (bar_fill > BAR_FULL_WIDTH) {
            bar_fill = BAR_FULL_WIDTH;
        }
    }
    int bar_fill_scaled = (bar_fill * units_per_px + units_per_px / 2) / 16;
    int bar_whole_scaled = (BAR_FULL_WIDTH * units_per_px + units_per_px / 2) / 16;
    LbDrawBox(gbtn->scr_pos_x + (22*units_per_px + 16/2)/16 + bar_whole_scaled - bar_fill_scaled,
              gbtn->scr_pos_y + (8*units_per_px + 16/2)/16,
              bar_fill_scaled, (8*units_per_px + units_per_px/2)/16, colours[0][0][0]);
}
#undef BAR_FULL_WIDTH

#define BAR_FULL_WIDTH 48
void gui_area_progress_bar_med2(struct GuiButton *gbtn, int units_per_px, int progress, int total)
{
    int bar_fill = BAR_FULL_WIDTH;
    if (progress < 0) {
        progress = 0;
    } else
    if (progress > total) {
        progress = total;
    }
    if (total > 0)
    {
        bar_fill = 2 * ((BAR_FULL_WIDTH/2) - ((BAR_FULL_WIDTH/2) * progress / total));
        if (bar_fill < 0) {
            bar_fill = 0;
        } else
        if (bar_fill > BAR_FULL_WIDTH) {
            bar_fill = BAR_FULL_WIDTH;
        }
    }
    int bar_fill_scaled = (bar_fill * units_per_px + units_per_px / 2) / 16;
    int bar_whole_scaled = (BAR_FULL_WIDTH * units_per_px + units_per_px / 2) / 16;
    LbDrawBox(gbtn->scr_pos_x + (4*units_per_px + 16/2)/16 + bar_whole_scaled - bar_fill_scaled,
              gbtn->scr_pos_y + (4*units_per_px + 16/2)/16,
              bar_fill_scaled, (16*units_per_px + units_per_px/2)/16, colours[0][0][0]);
}
#undef BAR_FULL_WIDTH

#define BAR_FULL_WIDTH 96
void gui_area_progress_bar_wide(struct GuiButton *gbtn, int units_per_px, int progress, int total)
{
    int bar_fill = BAR_FULL_WIDTH;
    if (progress < 0) {
        progress = 0;
    } else
    if (progress > total) {
        progress = total;
    }
    if (total > 0)
    {
        bar_fill = 2 * ((BAR_FULL_WIDTH/2) - ((BAR_FULL_WIDTH/2) * progress / total));
        if (bar_fill < 0) {
            bar_fill = 0;
        } else
        if (bar_fill > BAR_FULL_WIDTH) {
            bar_fill = BAR_FULL_WIDTH;
        }
    }
    int bar_fill_scaled = (bar_fill * units_per_px + units_per_px / 2) / 16;
    int bar_whole_scaled = (BAR_FULL_WIDTH * units_per_px + units_per_px / 2) / 16;
    LbDrawBox(gbtn->scr_pos_x + (28*units_per_px + 16/2)/16 + bar_whole_scaled - bar_fill_scaled,
              gbtn->scr_pos_y + (12*units_per_px + 16/2)/16,
              bar_fill_scaled, (8*units_per_px + units_per_px/2)/16, colours[0][0][0]);
}
#undef BAR_FULL_WIDTH

void gui_remove_area_for_rooms(struct GuiButton *gbtn)
{
    game.chosen_room_kind = 0;
    game.chosen_room_spridx = 0;
    game.chosen_room_tooltip = 0;
    struct Packet* pckt = get_local_packet();
    set_packet_action(pckt, PckA_SetPlyrState, PSt_Sell, 0, 0, 0);
}

long find_room_type_capacity_total_percentage(PlayerNumber plyr_idx, RoomKind rkind)
{
    int used_cap = 0;
    int total_cap = 0;
    struct Dungeon* dungeon = get_dungeon(plyr_idx);
    long i = dungeon->room_list_start[rkind];
    unsigned long k = 0;
    while (i != 0)
    {
        struct Room* room = room_get(i);
        if (room_is_invalid(room))
        {
            ERRORLOG("Jump to invalid room detected");
            break;
        }
        i = room->next_of_owner;
        // Per-room code
        used_cap += room->used_capacity;
        total_cap += room->total_capacity;
        // Per-room code ends
        k++;
        if (k > ROOMS_COUNT)
        {
            ERRORLOG("Infinite loop detected when sweeping rooms list");
            break;
        }
    }
    if (total_cap < 1)
        return -1;
    return (used_cap << 8) / total_cap;
}

void gui_area_big_room_button(struct GuiButton *gbtn)
{
    const int x = gbtn->scr_pos_x;
    const int y = gbtn->scr_pos_y;
    const int width = gbtn->width;
    const int height = gbtn->height;
    const RoomKind kind = game.chosen_room_kind;
    if (kind == RoK_NONE || kind >= game.conf.slab_conf.room_types_count)
    {
        sidebar_empty_details(gbtn, "Select a room");
        return;
    }

    const struct PlayerInfo *player = get_displayed_player();
    const struct Dungeon *dungeon = get_players_dungeon(player);
    const struct UserState *ustate = get_user_state_prediction(get_displayed_user());
    const struct RoomConfigStats *room = get_room_kind_stats(kind);
    const long tiles = get_room_slabs_count(player->id_number, kind);
    unsigned int rooms = 0;
    for (RoomIndex next = dungeon->room_list_start[kind]; next != 0 && rooms < ROOMS_COUNT; ++rooms)
    {
        const struct Room *built = room_get(next);
        if (room_is_invalid(built))
            break;
        next = built->next_of_owner;
    }

    const int icon_width = width / 4;
    const TbBool in_use = tiles > 0;
    const TbBool placing_area = ustate->work_state == PSt_BuildRoom && ustate->chosen_room_kind == kind && ustate->boxsize > 1;
    const struct TbSprite *emblem = sidebar_room_icon(room_code_name(kind), min(icon_width - 2, height - 6),
        true, false, false, sidebar_item_background(false, in_use), sidebar_item_background(true, in_use));
    const struct SidebarDetails details = sidebar_details_card_rows(gbtn, icon_width, get_string(room->name_stridx),
        placing_area ? 5 : 4, in_use);
    if (emblem != NULL)
        sidebar_draw_emblem(gbtn, icon_width, emblem);
    else
        sidebar_item_icon(gbtn, room->bigsym_sprite_idx, icon_width);

    char text[64];
    snprintf(text, sizeof(text), "%ld gold / tile", (long)room->cost);
    const TbBool can_afford = ustate->work_state == PSt_BuildRoom && ustate->chosen_room_kind == kind
        ? ustate->render_roomspace.total_roomspace_cost <= dungeon->total_money_owned
        : room->cost <= dungeon->total_money_owned;
    sidebar_detail_line(&details, 1, text, can_afford ? SidebarGold : SidebarMuted);
    snprintf(text, sizeof(text), "Tiles built: %ld", tiles);
    sidebar_detail_line(&details, 2, text, SidebarText);
    snprintf(text, sizeof(text), "Rooms: %u", rooms);
    sidebar_detail_line(&details, 3, text, SidebarText);
    if (placing_area)
    {
        snprintf(text, sizeof(text), "Area: %ld gold", (long)room->cost * ustate->boxsize);
        sidebar_detail_line(&details, 4, text, SidebarMuted);
    }
    if (kind != RoK_ENTRANCE && kind != RoK_DUNGHEART)
    {
        const long capacity = find_room_type_capacity_total_percentage(player->id_number, kind);
        if (capacity >= 0)
        {
            const int capacity_width = icon_width - 6;
            const int fill = capacity_width * min(capacity, 256) / 256;
            if (capacity_width > 0)
                LbDrawBox(x + 3, y + height - 4, capacity_width, 1, sidebar_colours[SidebarBorder]);
            if (fill > 0)
                LbDrawBox(x + 3, y + height - 4, fill, 1, sidebar_colours[SidebarGold]);
        }
    }
}

void maintain_sidebar_page_arrow(struct GuiButton *button)
{
    if (button->content.lval == MENU_INVALID_ID)
        button->flags &= ~LbBtnF_Enabled;
}

void gui_set_page(struct GuiButton *button)
{
    const MenuID page = button->content.lval;
    if (page == MENU_INVALID_ID)
        return;
    set_menu_mode(page);
    initialise_tab_tags(page);
}

/**
 * Sets a new chosen spell.
 * Fills packet with the previous spell disable action.
 */
void gui_choose_spell(struct GuiButton *gbtn)
{
    //NOTE by Petter: factored out original gui_choose_spell code to choose_spell
    choose_spell(gbtn->content.lval, gbtn->tooltip_stridx);
}

void go_to_next_spell_of_type(PowerKind pwkind)
{
    struct Coord3d pos;
    if (find_power_cast_place(my_player_number, pwkind, &pos)) {
        move_local_camera_to_position(pos.x.val, pos.y.val);
    }
}

void gui_go_to_next_spell(struct GuiButton *gbtn)
{
    go_to_next_spell_of_type(gbtn->content.lval);
    gui_choose_spell(gbtn);
}

static struct SidebarUsage {
    TbBool traps[TRAPDOOR_TYPES_MAX], doors[TRAPDOOR_TYPES_MAX], spells[MAGIC_ITEMS_MAX];
    TbBool enrage, shackle, cave_in;
} sidebar_usage;

static void update_sidebar_usage(PlayerNumber owner)
{
    if (trap_tag != 0)
    {
        memset(sidebar_usage.traps, 0, sizeof(sidebar_usage.traps));
        memset(sidebar_usage.doors, 0, sizeof(sidebar_usage.doors));
        for (ThingIndex i = get_thing_class_list_head(TCls_Door); i != 0;)
        {
            const struct Thing *door = thing_get(i);
            i = door->next_of_class;
            if (door->owner == owner && door->health > 0 && door->model < TRAPDOOR_TYPES_MAX)
                sidebar_usage.doors[door->model] = true;
        }
    }
    const GameTurn now = get_gameturn();
    sidebar_usage.shackle = false;
    if (trap_tag != 0 || spell_tag != 0)
    {
        for (ThingIndex i = get_thing_class_list_head(TCls_Trap); i != 0;)
        {
            const struct Thing *trap = thing_get(i);
            i = trap->next_of_class;
            if (trap->health < 0)
                continue;
            if (trap->owner == owner && trap->model < TRAPDOOR_TYPES_MAX)
                sidebar_usage.traps[trap->model] = true;
            if (trap->trap.nexus_shackled_by == owner + 1 && trap->trap.nexus_shackled_until > now)
                sidebar_usage.shackle = true;
        }
    }
    if (spell_tag == 0)
        return;

    memset(sidebar_usage.spells, 0, sizeof(sidebar_usage.spells));
    sidebar_usage.enrage = false;
    sidebar_usage.cave_in = false;
    for (ThingIndex i = get_thing_class_list_head(TCls_Creature); i != 0;)
    {
        const struct Thing *creature = thing_get(i);
        i = creature->next_of_class;
        const struct CreatureControl *control = creature_control_get_from_thing(creature);
        if (creature->health <= 0 || creature_control_invalid(control))
            continue;
        if (creature->owner == owner && control->nexus_enrage_until > now)
            sidebar_usage.enrage = true;
        for (int slot = 0; slot < CREATURE_MAX_SPELLS_CASTED_AT; ++slot)
        {
            const struct CastedSpellData *spell = &control->casted_spells[slot];
            if (spell->caster_owner == owner && spell->duration != 0 && spell->spkind > 0 && spell->spkind < MAGIC_ITEMS_MAX)
                sidebar_usage.spells[spell->spkind] = true;
        }
    }
    for (ThingIndex i = get_thing_class_list_head(TCls_CaveIn); i != 0;)
    {
        const struct Thing *cave_in = thing_get(i);
        i = cave_in->next_of_class;
        if (cave_in->owner == owner)
        {
            sidebar_usage.cave_in = true;
            break;
        }
    }
}

static TbBool sidebar_power_active(PowerKind power, const struct Dungeon *dungeon)
{
    const PlayerNumber owner = dungeon->owner;
    const GameTurn now = get_gameturn();
    if (power == dungeon->must_obey_idx && player_uses_power_obey(owner))
        return true;
    switch (power)
    {
    case PwrK_CALL2ARMS: return player_uses_power_call_to_arms(owner);
    case PwrK_SIGHT: return player_uses_power_sight(owner);
    case PwrK_HOLDAUDNC: return player_uses_power_hold_audience(owner);
    case PwrK_ARMAGEDDON: return game.armageddon_cast_turn != 0 && game.armageddon_caster_idx == owner;
    case PwrK_POSSESS: return get_local_user_state_prediction()->view_type == PVT_CreatureContrl;
    case PwrK_CAVEIN: return sidebar_usage.cave_in;
    case NexusWorkerRally: return dungeon->nexus_rally_until > now;
    case NexusImpasse: return dungeon->nexus_impasse_until > now;
    case NexusChill: return dungeon->nexus_chill_until > now;
    case NexusCauterize: return dungeon->nexus_heat_until > now;
    case NexusEnrage: return sidebar_usage.enrage;
    case NexusShackle: return sidebar_usage.shackle;
    default: break;
    }
    const SpellKind spell = get_power_model_stats(power)->spell_idx;
    return spell > 0 && spell < MAGIC_ITEMS_MAX && sidebar_usage.spells[spell];
}

void gui_area_spell_button(struct GuiButton *gbtn)
{
    const PowerKind power = gbtn->content.lval;
    const struct Dungeon *dungeon = get_my_dungeon();
    const TbBool active = sidebar_power_active(power, dungeon);
    const TbBool selected = power == game.chosen_spell_type;
    sidebar_item_frame(gbtn, selected, active);
    if (!dungeon->magic_resrchable[power] && dungeon->magic_level[power] == 0)
        return;
    if ((gbtn->flags & LbBtnF_Enabled) || dungeon->magic_level[power] > 0)
    {
        const TbBool dimmed = !(gbtn->flags & LbBtnF_Enabled)
            || power_spending_balance(dungeon, power) < compute_power_price(dungeon->owner, power, 0);
        const struct TbSprite *emblem = sidebar_spell_icon(power_code_name(power),
            min(gbtn->width, gbtn->height) - 2, false, selected, dimmed,
            sidebar_item_background(false, active), sidebar_item_background(true, active));
        if (emblem != NULL)
            sidebar_draw_emblem(gbtn, gbtn->width, emblem);
        else
            sidebar_item_icon(gbtn, gbtn->sprite_idx + dimmed, gbtn->width);
    }
    else
        sidebar_slot_question(gbtn);
}

void gui_choose_special_spell(struct GuiButton *gbtn)
{
    //NOTE by Petter: factored out original gui_choose_special_spell code to choose_special_spell
    //TODO: equivalent to gui_choose_spell now... try merge
    choose_spell((gbtn->content.lval) % POWER_TYPES_MAX, gbtn->tooltip_stridx);
}

void gui_area_big_spell_button(struct GuiButton *gbtn)
{
    const PowerKind power = gbtn->content.lval;
    const struct PowerConfigStats *stats = get_power_model_stats(power);
    if (power_model_stats_invalid(stats))
    {
        sidebar_empty_details(gbtn, "Select a spell");
        return;
    }

    const struct PlayerInfo *player = get_displayed_player();
    const struct Dungeon *dungeon = get_players_dungeon(player);
    const GoldAmount price = compute_power_price(player->id_number, power, 0);
    const TbBool available = is_power_available(player->id_number, power);
    const TbBool uses_mana = power_uses_mana(player->id_number, power);
    const TbBool affordable = power_spending_balance(dungeon, power) >= price;
    const char *name = get_string(stats->name_stridx);
    const int icon_width = gbtn->width / 4;
    const TbBool active = sidebar_power_active(power, dungeon);
    const struct TbSprite *emblem = sidebar_spell_icon(power_code_name(power), min(icon_width - 2, gbtn->height - 6),
        true, false, !available || !affordable, sidebar_item_background(false, active), sidebar_item_background(true, active));
    const struct SidebarDetails details = sidebar_details_card_rows(gbtn, icon_width, name, 4, active);
    if (emblem != NULL)
        sidebar_draw_emblem(gbtn, icon_width, emblem);
    else
        sidebar_item_icon(gbtn, stats->bigsym_sprite_idx + (!available || !affordable), icon_width);
    char text[48];
    if (uses_mana)
    {
        snprintf(text, sizeof(text), "%ld mana", (long)price);
        sidebar_label_coloured(text, details.x, details.y + details.line, details.width, details.line,
            sidebar_colours[SidebarManaPrice], false, affordable ? INGAME_MANA_PRICE_RGB : 0x589ED2u);
    }
    else if (price > 0)
    {
        snprintf(text, sizeof(text), "%ld gold", (long)price);
        sidebar_detail_line(&details, 1, text, affordable ? SidebarGold : SidebarMuted);
    }
    else
        sidebar_detail_line(&details, 1, "Free", SidebarText);

    const int32_t mana_lock = power_worker_mana_lock(dungeon, power);
    if (mana_lock > 0)
    {
        snprintf(text, sizeof(text), "Reserves %ld capacity", (long)mana_lock);
        sidebar_label_coloured(text, details.x, details.y + 2 * details.line, details.width, details.line,
            sidebar_colours[SidebarManaLock], false, 0xD2A5FAu);
    }

    if (!available)
        sidebar_detail_line(&details, 3, "Unavailable", SidebarMuted);
    else if (!affordable)
        sidebar_detail_line(&details, 3, uses_mana ? "Not enough mana" : "Not enough gold", SidebarMuted);

    if ((stats->config_flags & PwCF_HasProgress) != 0)
    {
        const long age = find_spell_age_percentage(player->id_number, power);
        if (age >= 0)
        {
            const int width = gbtn->width / 4 - 6;
            const int fill = width * (256 - min(age, 256)) / 256;
            if (width > 0)
                LbDrawBox(gbtn->scr_pos_x + 3, gbtn->scr_pos_y + gbtn->height - 4, width, 1, sidebar_colours[SidebarBorder]);
            if (fill > 0)
                LbDrawBox(gbtn->scr_pos_x + 3, gbtn->scr_pos_y + gbtn->height - 4, fill, 1, sidebar_colours[SidebarResearch]);
        }
    }
}

/**
 * Choose a trap or a door.
 * @param manufctr_idx An index into manufacture data array, beware as this is different from models.
 * @param tooltip_id The tooltip string to display.
 */
void choose_workshop_item(int manufctr_idx, TextStringId tooltip_id)
{
    struct PlayerInfo* player = get_my_player();
    struct ManufactureData* manufctr = get_manufacture_data(manufctr_idx);
    if (   ((manufctr->tngclass == TCls_Trap) && is_trap_placeable(my_player_number, manufctr->tngmodel))
        || ((manufctr->tngclass == TCls_Door) && is_door_placeable(my_player_number, manufctr->tngmodel))  )
    {
        set_players_packet_action(player, PckA_SetPlyrState, manufctr->work_state,
            manufctr->tngmodel, 0, 0);
    }
    else
    {
        set_players_packet_action(player, PckA_SetPlyrState, PSt_CtrlDungeon, 0, 0, 0);
    }
    game.manufactr_element = manufctr_idx;
    game.manufactr_spridx = manufctr->bigsym_sprite_idx;
    game.manufactr_tooltip = tooltip_id;
}

void gui_choose_workshop_item(struct GuiButton *gbtn)
{
    choose_workshop_item(gbtn->content.lval, gbtn->tooltip_stridx);
}

void go_to_next_trap_of_type(ThingModel tngmodel, PlayerNumber plyr_idx)
{
    struct Thing *thing;
    if (tngmodel >= TRAPDOOR_TYPES_MAX) {
        ERRORLOG("Bad trap kind");
        return;
    }
    unsigned long k = 0;
    static ThingModel seltrap[TRAPDOOR_TYPES_MAX];
    int i = seltrap[tngmodel];
    SYNCDBG(9,"Starting, prev index %d",i);
    {
        if (i != 0) {
            thing = thing_get(i);
        } else {
            thing = INVALID_THING;
        }
        if (!thing_exists(thing) || (thing->class_id != TCls_Trap)) {
            i = get_thing_class_list_head(TCls_Trap);
        } else {
            i = thing->next_of_class;
        }
    }
    seltrap[tngmodel] = 0;
    while (i != 0)
    {
        thing = thing_get(i);
        if (thing_is_invalid(thing))
        {
          ERRORLOG("Jump to invalid thing detected");
          break;
        }
        i = thing->next_of_class;
        // Per-thing code
        if ((thing->owner == plyr_idx) && (thing->model == tngmodel)) {
            seltrap[tngmodel] = thing->index;
            break;
        }
        if (i == 0) {
            i = get_thing_class_list_head(TCls_Trap);
        }
        // Per-thing code ends
        k++;
        if (k > THINGS_COUNT)
        {
          ERRORLOG("Infinite loop detected when sweeping things list");
          break;
        }
    }
    i = seltrap[tngmodel];
    if (i > 0) {
        thing = thing_get(i);
        move_local_camera_to_position(thing->mappos.x.val, thing->mappos.y.val);
    }
}

void go_to_next_door_of_type(ThingModel tngmodel, PlayerNumber plyr_idx)
{
    struct Thing *thing;
    if (tngmodel >= TRAPDOOR_TYPES_MAX) {
        ERRORLOG("Bad door kind");
        return;
    }
    unsigned long k = 0;
    static ThingModel seldoor[TRAPDOOR_TYPES_MAX];
    int i = seldoor[tngmodel];
    {
        if (i != 0) {
            thing = thing_get(i);
        } else {
            thing = INVALID_THING;
        }
        if (!thing_exists(thing) || (thing->class_id != TCls_Door)) {
            i = get_thing_class_list_head(TCls_Door);
        } else {
            i = thing->next_of_class;
        }
    }
    seldoor[tngmodel] = 0;
    while (i != 0)
    {
        thing = thing_get(i);
        if (thing_is_invalid(thing))
        {
          ERRORLOG("Jump to invalid thing detected");
          break;
        }
        i = thing->next_of_class;
        // Per-thing code
        if ((thing->owner == plyr_idx) && (thing->model == tngmodel)) {
            seldoor[tngmodel] = thing->index;
            break;
        }
        if (i == 0) {
            i = get_thing_class_list_head(TCls_Door);
        }
        // Per-thing code ends
        k++;
        if (k > THINGS_COUNT)
        {
          ERRORLOG("Infinite loop detected when sweeping things list");
          break;
        }
    }
    i = seldoor[tngmodel];
    if (i > 0) {
        thing = thing_get(i);
        move_local_camera_to_position(thing->mappos.x.val, thing->mappos.y.val);
    }
}

void gui_go_to_next_trap(struct GuiButton *gbtn)
{
    int manufctr_idx = gbtn->content.lval;
    struct PlayerInfo* player = get_my_player();
    struct ManufactureData* manufctr = get_manufacture_data(manufctr_idx);
    go_to_next_trap_of_type(manufctr->tngmodel, player->id_number);
    game.manufactr_element = manufctr_idx;
    game.manufactr_spridx = manufctr->bigsym_sprite_idx;
    game.manufactr_tooltip = manufctr->tooltip_stridx;
}

void gui_over_trap_button(struct GuiButton *gbtn)
{
    int manufctr_idx = gbtn->content.lval;
    struct ManufactureData* manufctr = get_manufacture_data(manufctr_idx);
    gui_trap_type_highlighted = manufctr->tngmodel;
}

static const char *sidebar_craft_code(const struct ManufactureData *item)
{
    return item->tngclass == TCls_Trap ? trap_code_name(item->tngmodel) : door_code_name(item->tngmodel);
}

static unsigned int sidebar_craft_stock(const struct Dungeon *dungeon, const struct ManufactureData *item)
{
    if (item->tngclass == TCls_Trap)
        return dungeon->mnfct_info.trap_amount_placeable[item->tngmodel];
    return dungeon->mnfct_info.door_amount_placeable[item->tngmodel];
}

static TbBool sidebar_craft_deployed(const struct ManufactureData *item)
{
    if (item->tngmodel <= 0 || item->tngmodel >= TRAPDOOR_TYPES_MAX)
        return false;
    if (item->tngclass == TCls_Trap)
        return sidebar_usage.traps[item->tngmodel];
    return item->tngclass == TCls_Door && sidebar_usage.doors[item->tngmodel];
}

void gui_area_trap_button(struct GuiButton *gbtn)
{
    const int index = gbtn->content.lval;
    const struct ManufactureData *item = get_manufacture_data(index);
    const TbBool deployed = sidebar_craft_deployed(item);
    const TbBool known = (gbtn->flags & LbBtnF_Enabled) != 0;
    const TbBool selected = known && index == game.manufactr_element;
    sidebar_item_frame(gbtn, selected, deployed);
    if (!known)
    {
        sidebar_slot_question(gbtn);
        return;
    }
    const TbBool empty = sidebar_craft_stock(get_my_dungeon(), item) == 0;
    const struct TbSprite *emblem = sidebar_craft_icon(sidebar_craft_code(item),
        min(gbtn->width, gbtn->height) - 2, false, selected, empty,
        sidebar_item_background(false, deployed), sidebar_item_background(true, deployed));
    if (emblem != NULL)
        sidebar_draw_emblem(gbtn, gbtn->width, emblem);
    else
        sidebar_item_icon(gbtn, gbtn->sprite_idx + empty, gbtn->width);
}

void gui_go_to_next_door(struct GuiButton *gbtn)
{
    int manufctr_idx = gbtn->content.lval;
    struct PlayerInfo* player = get_my_player();
    struct ManufactureData* manufctr = get_manufacture_data(manufctr_idx);
    go_to_next_door_of_type(manufctr->tngmodel, player->id_number);
    game.manufactr_element = manufctr_idx;
    game.manufactr_spridx = manufctr->bigsym_sprite_idx;
    game.manufactr_tooltip = manufctr->tooltip_stridx;
}

void gui_over_creature_button(struct GuiButton* gbtn)
{
    SYNCDBG(8, "Starting");
    long i = gbtn->btype_value & LbBFeF_IntValueMask;
    ThingModel crmodel;
    if (i > 0) {
        crmodel = breed_activities[(top_of_breed_list + i) % game.conf.crtr_conf.model_count];
    }
    else {
        crmodel = get_players_special_digger_model(my_player_number);
    }
    gui_creature_type_highlighted = crmodel;
}

void gui_over_door_button(struct GuiButton *gbtn)
{
    int manufctr_idx = gbtn->content.lval;
    struct ManufactureData* manufctr = get_manufacture_data(manufctr_idx);

    gui_door_type_highlighted = manufctr->tngmodel;
}

void gui_remove_area_for_traps(struct GuiButton *gbtn)
{
    struct PlayerInfo* player = get_my_player();
    game.manufactr_element = 0;
    game.manufactr_spridx = 0;
    game.manufactr_tooltip = 0;
    set_players_packet_action(player, PckA_SetPlyrState, PSt_Sell, 0, 0, 0);
}

void gui_sidebar_sell_craft(struct GuiButton *button)
{
    sidebar_button_label(button, "Sell traps and doors",
        get_local_user_state_prediction()->work_state == PSt_Sell);
}

void gui_area_big_trap_button(struct GuiButton *gbtn)
{
    const struct ManufactureData *item = get_manufacture_data(game.manufactr_element);
    const struct TrapConfigStats *trap = item->tngclass == TCls_Trap ? get_trap_model_stats(item->tngmodel) : NULL;
    const struct DoorConfigStats *door = item->tngclass == TCls_Door ? get_door_model_stats(item->tngmodel) : NULL;
    if ((trap == NULL && door == NULL) || (trap != NULL && trap->potion))
    {
        sidebar_empty_details(gbtn, "Select a trap or door");
        return;
    }
    const struct PlayerInfo *player = get_displayed_player();
    struct Dungeon *dungeon = get_players_dungeon(player);
    const unsigned int amount = sidebar_craft_stock(dungeon, item);
    const char *name = get_string(trap != NULL ? trap->name_stridx : door->name_stridx);
    const int icon_width = gbtn->width / 4;
    const TbBool deployed = sidebar_craft_deployed(item);
    const struct TbSprite *emblem = sidebar_craft_icon(sidebar_craft_code(item), min(icon_width - 2, gbtn->height - 6),
        true, false, amount == 0, sidebar_item_background(false, deployed), sidebar_item_background(true, deployed));
    const struct SidebarDetails details = sidebar_details_card_rows(gbtn, icon_width, name, 4, deployed);
    if (emblem != NULL)
        sidebar_draw_emblem(gbtn, icon_width, emblem);
    else
        sidebar_item_icon(gbtn, item->bigsym_sprite_idx + (amount == 0), icon_width);
    char text[48];
    snprintf(text, sizeof(text), "Ready to place: %u", amount);
    sidebar_detail_line(&details, 1, text, amount > 0 ? SidebarGold : SidebarMuted);

    const TbBool buildable = trap != NULL ? is_trap_buildable(player->id_number, item->tngmodel)
        : is_door_buildable(player->id_number, item->tngmodel);
    const int level = trap != NULL ? trap->manufct_level : door->manufct_level;
    const char *status = "Cannot manufacture";
    if (buildable)
    {
        if (!dungeon_has_room_of_role(dungeon, RoRoF_CratesManufctr))
            status = "No workshop";
        else if (calculate_manufacture_level(dungeon) < level)
            status = "Expand the Workshop";
        else
            status = "Can manufacture";
    }
    sidebar_detail_line(&details, 2, status, SidebarText);
}

void maintain_big_spell(struct GuiButton *gbtn)
{
    long spl_idx = game.chosen_spell_type;
    if ((spl_idx < 0) || (spl_idx >= game.conf.magic_conf.power_types_count)) {
        return;
    }
    gbtn->content.lval = spl_idx;
    gbtn->sprite_idx = game.chosen_spell_spridx;
    gbtn->tooltip_stridx = game.chosen_spell_tooltip;
    struct Dungeon* dungeon = get_players_num_dungeon(my_player_number);
    if (dungeon->magic_level[spl_idx] > 0) {
        gbtn->btype_value &= LbBFeF_IntValueMask;
        gbtn->flags |= LbBtnF_Enabled;
    } else {
        gbtn->btype_value |= LbBFeF_NoTooltip;
        gbtn->flags &= ~LbBtnF_Enabled;
    }
}

void maintain_room(struct GuiButton *gbtn)
{
    RoomKind rkind = gbtn->content.lval;
    struct Dungeon* dungeon = get_dungeon(my_player_number);
    if ((rkind < 1) || (rkind >= game.conf.slab_conf.room_types_count)) {
        return;
    }
    if (dungeon_invalid(dungeon)) {
        ERRORDBG(8,"Cannot do; player %d has no dungeon",(int)my_player_number);
        return;
    }
    if (dungeon->room_buildable[rkind] & 1) {
        gbtn->btype_value &= LbBFeF_IntValueMask;
        gbtn->flags |= LbBtnF_Enabled;
    } else {
        gbtn->btype_value |= LbBFeF_NoTooltip;
        gbtn->flags &= ~LbBtnF_Enabled;
    }
}

void maintain_big_room(struct GuiButton *gbtn)
{
    long rkind = game.chosen_room_kind;
    struct Dungeon* dungeon = get_dungeon(my_player_number);
    if ((rkind < 1) || (rkind >= game.conf.slab_conf.room_types_count)) {
        return;
    }
    if (dungeon_invalid(dungeon)) {
        ERRORDBG(8,"Cannot do; player %d has no dungeon",(int)my_player_number);
        return;
    }
    gbtn->content.lval = rkind;
    gbtn->sprite_idx = game.chosen_room_spridx;
    gbtn->tooltip_stridx = game.chosen_room_tooltip;
    if (dungeon->room_buildable[rkind] & 1) {
        gbtn->btype_value &= LbBFeF_IntValueMask;
        gbtn->flags |= LbBtnF_Enabled;
    } else {
        gbtn->btype_value |= LbBFeF_NoTooltip;
        gbtn->flags &= ~LbBtnF_Enabled;
    }
}

void maintain_spell(struct GuiButton *gbtn)
{
    struct PlayerInfo* player = get_my_player();
    int32_t i = gbtn->content.lval;
    if (!is_power_available(player->id_number, i)
     || (i == PwrK_ARMAGEDDON && game.armageddon_cast_turn != 0)
     || (i == PwrK_HOLDAUDNC && player_uses_power_hold_audience(my_player_number))) {
        gbtn->btype_value |= LbBFeF_NoTooltip;
        gbtn->flags &= ~LbBtnF_Enabled;
    } else {
        gbtn->btype_value &= LbBFeF_IntValueMask;
        gbtn->flags |= LbBtnF_Enabled;
    }
}

void maintain_trap(struct GuiButton *gbtn)
{
    const ThingModel model = get_manufacture_data(gbtn->content.lval)->tngmodel;
    const TbBool known = is_trap_placeable(my_player_number, model) || is_trap_built(my_player_number, model);
    set_flag_value(gbtn->btype_value, LbBFeF_NoTooltip, !known);
    set_flag_value(gbtn->flags, LbBtnF_Enabled, known);
}

void maintain_door(struct GuiButton *gbtn)
{
    const ThingModel model = get_manufacture_data(gbtn->content.lval)->tngmodel;
    const TbBool known = is_door_placeable(my_player_number, model) || is_door_built(my_player_number, model);
    set_flag_value(gbtn->btype_value, LbBFeF_NoTooltip, !known);
    set_flag_value(gbtn->flags, LbBtnF_Enabled, known);
}

void maintain_big_trap(struct GuiButton *gbtn)
{
    const struct ManufactureData *item = get_manufacture_data(game.manufactr_element);
    const TbBool is_craft = item->tngclass == TCls_Door
        || (item->tngclass == TCls_Trap && !get_trap_model_stats(item->tngmodel)->potion);
    gbtn->tooltip_stridx = is_craft ? game.manufactr_tooltip : GUIStr_Empty;
    if (is_craft)
        gbtn->btype_value &= ~LbBFeF_NoTooltip;
    else
        gbtn->btype_value |= LbBFeF_NoTooltip;
}

void draw_centred_string64k(const char *text, short x, short y, short base_w, short dst_w)
{
    unsigned long flg_mem = RendererGetDrawFlags();
    RendererClearDrawFlags(Lb_TEXT_ONE_COLOR);
    LbTextSetJustifyWindow((x - (dst_w / 2)), y, dst_w);
    LbTextSetClipWindow( (x - (dst_w / 2)), y, dst_w, 16*dst_w/base_w);
    RendererAddDrawFlags(Lb_TEXT_HALIGN_CENTER);
    int tx_units_per_px = (22 * units_per_pixel_ui) / LbTextLineHeight();
    int text_x = 0;
    int text_y = -6*dst_w/base_w;
    
    LbTextDrawResized(text_x, text_y, tx_units_per_px, text);
    LbTextSetJustifyWindow(0, 0, RendererScreenWidth());
    LbTextSetClipWindow(0, 0, RendererScreenWidth(), RendererScreenHeight());
    LbTextSetWindow(0, 0, MyScreenWidth, MyScreenHeight);
    RendererSetDrawFlags(flg_mem);
}

void draw_name_box(long x, long y, int width, struct Thing *thing)
{
    int ps_units_per_px;
    {
        const struct TbSprite* spr = get_panel_sprite(GPS_rpanel_bar_long_full);
        ps_units_per_px = (width*95/100) * 16 / spr->SWidth;
    }
    draw_gui_panel_sprite_left(x, y, ps_units_per_px, GPS_rpanel_bar_long_full);
    if (thing_is_creature(thing) && (thing->ccontrol_idx > 0))
    {
        // Draw health bar
        struct Thing* ctrltng = thing_get(get_user_state(get_displayed_user())->controlled_thing_idx);
        struct CreatureControl* cctrl = creature_control_get_from_thing(ctrltng);
        HitPoints maxhealth = cctrl->max_health;
        HitPoints curhealth = ctrltng->health;
        if (curhealth <= 0) {
            curhealth = 0;
        } else
        if (curhealth > maxhealth) {
            curhealth = maxhealth;
        }
        if (maxhealth > 0)
        {
            long i = 63 * curhealth / maxhealth;
            long bar_fill = 126 - 2 * i;
            if (bar_fill < 0) {
                bar_fill = 0;
            } else
            if (bar_fill > 126) {
                bar_fill = 126;
            }
            LbDrawBox(x + ((128-bar_fill)*width + 70)/140, y + (4*width + 70)/140, (bar_fill*width + 70)/140, (14*width + 70)/140, colours[0][0][0]);
        }
        // Draw creature name
        const char* text = creature_own_name(thing);
        draw_centred_string64k(text, x + 63*width/140, y + 2*width/140, 120, 120*width/140);
    }
}

void gui_creature_query_background1(struct GuiMenu *gmnu)
{
    SYNCDBG(19,"Starting");
    int units_per_px = (gmnu->width * 16 + 140 / 2) / 140;
    struct Thing* ctrltng = thing_get(get_user_state(get_displayed_user())->controlled_thing_idx);
    draw_name_box(gmnu->pos_x + 4*units_per_px/16, gmnu->pos_y + 262*units_per_px/16, gmnu->width, ctrltng);
    int portrt_x = gmnu->pos_x + (4 * units_per_px + 8) / 16;
    int portrt_y = gmnu->pos_y + (188 * units_per_px + 8) / 16;
    if (thing_is_creature(ctrltng) && (ctrltng->ccontrol_idx > 0))
    {
        long spr_idx = get_creature_model_icon(ctrltng->model, CGI_QuerySymbol);
        if (spr_idx > 0)
        {
            const struct TbSprite* spr = get_button_sprite_for_player(spr_idx, ctrltng->owner);
            int bs_units_per_px = (gmnu->width * 35 / 100) * 16 / spr->SWidth;
            LbSpriteDrawResized(portrt_x + 12 * units_per_px / 16, portrt_y + 12 * units_per_px / 16, bs_units_per_px, spr);
        }
    }
    {
        const struct TbSprite* spr = get_panel_sprite(GPS_rpanel_frame_double_hex_med);
        int ps_units_per_px = (gmnu->width * 52 / 100) * 16 / spr->SWidth;
        draw_gui_panel_sprite_left(portrt_x, portrt_y, ps_units_per_px, GPS_rpanel_frame_double_hex_med);
    }
}

void gui_creature_query_background2(struct GuiMenu *gmnu)
{
    SYNCDBG(19,"Starting");
    int units_per_px = (gmnu->width * 16 + 140 / 2) / 140;
    struct Thing* ctrltng = thing_get(get_user_state(get_displayed_user())->controlled_thing_idx);
    int nambox_x = gmnu->pos_x + 4 * units_per_px / 16;
    int nambox_y = gmnu->pos_y + 200 * units_per_px / 16;
    draw_name_box(nambox_x, nambox_y, gmnu->width, ctrltng);
    if (thing_is_creature(ctrltng) && (ctrltng->ccontrol_idx > 0))
    {
        long spr_idx = get_creature_model_icon(ctrltng->model, CGI_HandSymbol);
        if (spr_idx > 0)
        {
            const struct TbSprite* spr = get_panel_sprite(spr_idx);
            int ps_units_per_px = (gmnu->width * 22 / 100) * 16 / spr->SWidth;
            draw_gui_panel_sprite_left_player(nambox_x, nambox_y - 22*units_per_px/16, ps_units_per_px, spr_idx,ctrltng->owner);
        }
    }
}

unsigned short get_creature_pick_flags(TbBool pick_up)
{
    unsigned short pick_flags = pick_up ? TPF_PickableCheck : 0;
    if (lbKeyOn[KC_LCONTROL] || lbKeyOn[KC_RCONTROL])
    {
        pick_flags |= TPF_OrderedPick;
    }
    if (lbKeyOn[KC_LSHIFT] || lbKeyOn[KC_RSHIFT])
    {
        pick_flags |= TPF_OrderedPick | TPF_ReverseOrder;
    }
    return pick_flags;
}

void pick_up_creature_doing_activity(struct GuiButton *gbtn)
{
    SYNCDBG(8,"Starting");
    long i = gbtn->btype_value & LbBFeF_IntValueMask;
    ThingModel crmodel;
    if (i > 0)
        crmodel = breed_activities[(top_of_breed_list+i)%game.conf.crtr_conf.model_count];
    else
        crmodel = get_players_special_digger_model(my_player_number);
    // Get index from pointer
    long job_idx = (gbtn->content.lptr - &activity_list[0]);
    unsigned char pick_flags = get_creature_pick_flags(1);
    pick_up_creature_of_model_and_gui_job(crmodel, (job_idx & 0x03), my_player_number, pick_flags);
}

void gui_go_to_next_creature_activity(struct GuiButton *gbtn)
{
    ThingModel crmodel;
    int i = gbtn->btype_value & LbBFeF_IntValueMask;
    if (i > 0) {
        crmodel = breed_activities[(top_of_breed_list+i)%game.conf.crtr_conf.model_count];
    } else {
        crmodel = get_players_special_digger_model(my_player_number);
    }
    // Get index from pointer
    int job_idx = (gbtn->content.lptr - &activity_list[0]);
    unsigned short pick_flags = get_creature_pick_flags(0);
    go_to_next_creature_of_model_and_gui_job(crmodel, (job_idx & 0x3), pick_flags);
}

RoomIndex find_my_next_room_of_type(RoomKind rkind)
{
    return find_next_room_of_type(my_player_number, rkind);
}

RoomIndex find_next_room_of_type(PlayerNumber plyr_idx, RoomKind rkind)
{
    static RoomIndex next_room[TERRAIN_ITEMS_MAX];
    if (next_room[rkind] > 0)
    {
        struct Room* room = room_get(next_room[rkind]);
        if (room_exists(room) && (room->owner == plyr_idx) && (room->kind == rkind))
          next_room[rkind] = room->next_of_owner;
        else
          next_room[rkind] = 0;
    }
    if (next_room[rkind] <= 0)
    {
        struct Dungeon* dungeon = get_dungeon(plyr_idx);
        next_room[rkind] = dungeon->room_list_start[rkind];
    }
    return next_room[rkind];
}

void go_to_my_next_room_of_type(RoomKind rkind)
{
    //_DK_go_to_my_next_room_of_type(rkind); return;
    RoomIndex room_idx = find_my_next_room_of_type(rkind);
    if (room_idx > 0) {
        struct Room* room = room_get(room_idx);
        move_local_camera_to_position(subtile_coord_center(room->central_stl_x), subtile_coord_center(room->central_stl_y));
    }
}

void gui_go_to_next_room(struct GuiButton *gbtn)
{
    RoomKind rkind = gbtn->content.lval;
    go_to_my_next_room_of_type(rkind);
    game.chosen_room_kind = rkind;
    struct RoomConfigStats* roomst = get_room_kind_stats(rkind);
    game.chosen_room_spridx = roomst->bigsym_sprite_idx;
    game.chosen_room_tooltip = gbtn->tooltip_stridx;
}

void gui_over_room_button(struct GuiButton *gbtn)
{
    //todo support more then 17 rooms
    if (gbtn->content.lval >= 17)
        gui_room_type_highlighted = 0;
    else
        gui_room_type_highlighted = gbtn->content.lval;
}

void gui_area_room_button(struct GuiButton *gbtn)
{
    const RoomKind kind = gbtn->content.lval;
    const TbBool selected = kind != RoK_NONE && kind == game.chosen_room_kind;
    const struct Dungeon *dungeon = get_my_dungeon();
    const TbBool valid = kind != RoK_NONE && kind < game.conf.slab_conf.room_types_count;
    const TbBool in_use = valid && get_room_slabs_count(dungeon->owner, kind) > 0;
    sidebar_item_frame(gbtn, selected, in_use);
    if (!valid)
        return;
    if (gbtn->flags & LbBtnF_Enabled)
    {
        const TbBool dimmed = dungeon->total_money_owned < get_room_kind_stats(kind)->cost;
        const struct TbSprite *emblem = sidebar_room_icon(room_code_name(kind),
            min(gbtn->width, gbtn->height) - 2, false, selected, dimmed,
            sidebar_item_background(false, in_use), sidebar_item_background(true, in_use));
        if (emblem != NULL)
            sidebar_draw_emblem(gbtn, gbtn->width, emblem);
        else
            sidebar_item_icon(gbtn, gbtn->sprite_idx + dimmed, gbtn->width);
    }
    else if (is_room_obtainable(my_player_number, kind))
    {
        sidebar_slot_question(gbtn);
    }
}

void pick_up_next_creature(struct GuiButton *gbtn)
{
    int kind;

    int i = gbtn->btype_value & LbBFeF_IntValueMask;
    if (i > 0) {
        kind = breed_activities[(i + top_of_breed_list) % game.conf.crtr_conf.model_count];
    }
    else {
        kind = get_players_special_digger_model(my_player_number);
    }

    unsigned short pick_flags = get_creature_pick_flags(1);
    pick_up_creature_of_model_and_gui_job(kind, CrGUIJob_Any, my_player_number, pick_flags);
}

void gui_go_to_next_creature(struct GuiButton *gbtn)
{
    SYNCDBG(8,"Starting");
    long i = gbtn->btype_value & LbBFeF_IntValueMask;
    ThingModel crmodel;
    if (i > 0) {
        crmodel = breed_activities[(top_of_breed_list+i)%game.conf.crtr_conf.model_count];
    } else {
        crmodel = get_players_special_digger_model(my_player_number);
    }
    unsigned char pick_flags = get_creature_pick_flags(0);
    go_to_next_creature_of_model_and_gui_job(crmodel, CrGUIJob_Any, pick_flags);
}

void gui_sidebar_creature_activity(struct GuiButton *button)
{
    const enum SidebarActivityIcon activity = button->id_num == BID_CRTR_NXWNDR ? SidebarActivity_Wandering
        : button->id_num == BID_CRTR_NXWRKR ? SidebarActivity_Working : SidebarActivity_Fighting;
    const TbBool selected = button->button_state_left_pressed || button->button_state_right_pressed;
    const struct TbSprite *emblem = sidebar_activity_icon(activity, min(button->width, button->height) * 4 / 5,
        selected, sidebar_colours[SidebarInset], sidebar_colours[SidebarSelected]);
    if (emblem != NULL)
    {
        sidebar_button_frame(button, selected);
        sidebar_draw_emblem(button, button->width, emblem);
    }
    else
        gui_area_new_normal_button(button);
}

void gui_area_anger_button(struct GuiButton *gbtn)
{
    long crmodel;
    SYNCDBG(10,"Starting");
    long i = gbtn->btype_value & LbBFeF_IntValueMask;
    // Get index from pointer
    long job_idx = (gbtn->content.lptr - &activity_list[0]);
    if ( (i > 0) && (top_of_breed_list+i < game.conf.crtr_conf.model_count) )
        crmodel = breed_activities[top_of_breed_list+i];
    else
        crmodel = get_players_special_digger_model(my_player_number);
    // Get scale factor
    int units_per_px = (gbtn->width * 16 + 32 / 2) / 32;
    int ps_units_per_px = simple_gui_panel_sprite_width_units_per_px(gbtn, GPS_rpanel_tab_crtr_annoy_lv00, 113);
    // Now draw the button
    long cr_total = 0;
    if ((crmodel > 0) && (crmodel < game.conf.crtr_conf.model_count) && (gbtn->flags & LbBtnF_Enabled))
    {
        struct Dungeon* dungeon = get_players_num_dungeon(my_player_number);
        int spridx = gbtn->sprite_idx;
        if (gbtn->content.lptr != NULL)
        {
          cr_total = *gbtn->content.lptr;
          if (cr_total > 0)
          {
            i = dungeon->guijob_angry_creatrs_count[crmodel][(job_idx & 0x03)];
            if (i > cr_total)
            {
              WARNDBG(7,"Creature %ld stats inconsistency; total=%ld, doing activity%ld=%ld",crmodel,cr_total,(job_idx & 0x03),i);
              i = cr_total;
            }
            if (i < 0)
            {
              i = 0;
            }
            spridx += 14 * i / cr_total;
          }
        }
        if ((gbtn->button_state_left_pressed) || (gbtn->button_state_right_pressed))
        {
          draw_gui_panel_sprite_rmleft(gbtn->scr_pos_x, gbtn->scr_pos_y-2*units_per_px/16, ps_units_per_px, spridx, 12);
        } else
        {
          draw_gui_panel_sprite_left(gbtn->scr_pos_x, gbtn->scr_pos_y-2*units_per_px/16, ps_units_per_px, spridx);
        }
        if (gbtn->content.lptr != NULL)
        {
          snprintf(gui_textbuf, sizeof(gui_textbuf), "%ld", cr_total);
          // Convert digits to private-use white-number codepoints for rendering.
          if ((cr_total > 0) && (dungeon->guijob_all_creatrs_count[crmodel][(job_idx & 0x03)] ))
          {
              remap_digits_to_white_numbers(gui_textbuf);
          }
          LbTextUseByteCoding(false);
          draw_button_string(gbtn, 32, gui_textbuf);
          LbTextUseByteCoding(true);
        }
    }
    SYNCDBG(12,"Finished");
}

long anger_get_creature_highest_anger_type_and_byte_percentage(struct Thing *creatng, int32_t *out_angr_typ, int32_t *out_angr_prct)
{
    struct CreatureControl* cctrl = creature_control_get_from_thing(creatng);
    struct CreatureModelConfig* crconf = creature_stats_get_from_thing(creatng);
    long angr_lmt = crconf->annoy_level;
    int angr_typ = 0;
    long angr_lvl = 0;
    for (int i = 1; i < 5; i++)
    {
        if (angr_lvl < cctrl->annoyance_level[i])
        {
            angr_lvl = cctrl->annoyance_level[i];
            angr_typ = i;
        }
    }
    if (angr_lmt <= 0)
    {
        *out_angr_prct = 0;
        *out_angr_typ = 0;
        return 0;
    }
    if (angr_lvl < 0) {
        angr_lvl = 0;
    } else
    if (angr_lvl > 2 * angr_lmt) {
        angr_lvl = 2 * angr_lmt;
    }
    // Return value scaled 0..256
    *out_angr_prct = (angr_lvl << 8) / (2 * angr_lmt);
    *out_angr_typ = angr_typ;
    return 1;
}

void gui_area_smiley_anger_button(struct GuiButton *gbtn)
{
    // Get scale factor
    int units_per_px = (gbtn->width * 16 + 56 / 2) / 56;
    int ps_units_per_px = simple_gui_panel_sprite_width_units_per_px(gbtn, gbtn->sprite_idx, 100);
    draw_gui_panel_sprite_left(gbtn->scr_pos_x, gbtn->scr_pos_y, ps_units_per_px, gbtn->sprite_idx);
    struct Thing* ctrltng = thing_get(get_user_state(get_displayed_user())->controlled_thing_idx);
    TRACE_THING(ctrltng);
    if (thing_is_creature(ctrltng))
    {
        int32_t angr_typ;
        int32_t angr_prct;
        anger_get_creature_highest_anger_type_and_byte_percentage(ctrltng, &angr_typ, &angr_prct);
        int angr_pos = 5 * angr_prct / 256;
        if (angr_pos < 0) {
            angr_pos = 0;
        } else
        if (angr_pos > 4) {
            angr_pos = 4;
        }
        int spr_idx = angr_pos + GPS_symbols_creatr_mood_vhappy_std;
        int shift_x = (48 * angr_prct - 16) / 256;
        if (shift_x < 0) {
            shift_x = 0;
        } else
        if ( shift_x > 36 ) {
            shift_x = 36;
        }
        draw_gui_panel_sprite_left_player(gbtn->scr_pos_x + (shift_x - 12) * units_per_px / 16, gbtn->scr_pos_y - 22 * units_per_px / 16, ps_units_per_px, spr_idx,ctrltng->owner);
    }
}

void gui_area_experience_button(struct GuiButton *gbtn)
{
    int units_per_px = (gbtn->width * 16 + 56 / 2) / 56;
    int ps_units_per_px = simple_gui_panel_sprite_width_units_per_px(gbtn, gbtn->sprite_idx, 100);
    struct Thing* ctrltng = thing_get(get_user_state(get_displayed_user())->controlled_thing_idx);
    TRACE_THING(ctrltng);
    if (thing_is_creature(ctrltng))
    {
        draw_gui_panel_sprite_left(gbtn->scr_pos_x, gbtn->scr_pos_y, ps_units_per_px, gbtn->sprite_idx);
        struct CreatureModelConfig* crconf = creature_stats_get_from_thing(ctrltng);
        struct CreatureControl* cctrl = creature_control_get_from_thing(ctrltng);
        long points_progress = cctrl->exp_points;
        long points_required = (crconf->to_level[cctrl->exp_level] << 8);
        gui_area_progress_bar_med2(gbtn, units_per_px, points_progress, points_required);
        char text[16];
        snprintf(text, sizeof(text), "%d", (int)(cctrl->exp_level + 1));
        LbTextUseByteCoding(false);
        draw_button_string(gbtn, 56, text);
        LbTextUseByteCoding(true);
    } else
    if (thing_is_dead_creature(ctrltng))
    {
        draw_gui_panel_sprite_left(gbtn->scr_pos_x, gbtn->scr_pos_y, ps_units_per_px, gbtn->sprite_idx);
        //TODO maybe show some info about dead creature too?
    }
}

void gui_area_instance_button(struct GuiButton *gbtn)
{
    int units_per_px = (gbtn->width * 16 + 60 / 2) / 60;
    int ps_units_per_px = simple_gui_panel_sprite_height_units_per_px(gbtn, GPS_rpanel_bar_with_pic_full_blue_down, 100);
    struct Thing* ctrltng = thing_get(get_user_state(get_displayed_user())->controlled_thing_idx);
    TRACE_THING(ctrltng);
    if (!thing_is_creature(ctrltng))
    {
        draw_gui_panel_sprite_left(gbtn->scr_pos_x, gbtn->scr_pos_y, ps_units_per_px, GPS_rpanel_bar_with_pic_full_blue_down);
        gui_area_progress_bar_short(gbtn, units_per_px, 0, 32);
        return;
    }
    int curbtn_avail_pos = gbtn->content.lval;
    int curbtn_inst_id = creature_instance_get_available_id_for_pos(ctrltng, curbtn_avail_pos);
    if (!creature_instance_is_available(ctrltng, curbtn_inst_id))
    {
        draw_gui_panel_sprite_left(gbtn->scr_pos_x, gbtn->scr_pos_y, ps_units_per_px, GPS_rpanel_bar_with_pic_full_blue_down);
        gui_area_progress_bar_short(gbtn, units_per_px, 0, 32);
        return;
    }
    const struct CreatureControl* cctrl = get_local_creature_control(ctrltng);
    const GameTurn turn = get_local_creature_turn(ctrltng);
    const TbBool has_reset = creature_instance_has_reset_at(ctrltng, cctrl, curbtn_inst_id, turn);
    int spr_idx;
    if (cctrl->active_instance_id == curbtn_inst_id) {
      spr_idx = GPS_rpanel_bar_with_pic_full_blue_up;
    } else {
      spr_idx = GPS_rpanel_bar_with_pic_full_blue_down;
    }
    draw_gui_panel_sprite_left(gbtn->scr_pos_x, gbtn->scr_pos_y, ps_units_per_px, spr_idx);
    struct InstanceInfo* inst_inf = creature_instance_info_get(curbtn_inst_id);
    if (cctrl->instance_id == curbtn_inst_id)
    {
        gui_area_progress_bar_short(gbtn, units_per_px, 0, 32);
    } else
    if (!has_reset)
    {
        int32_t turns_progress;
        int32_t turns_required;
        if ((ctrltng->alloc_flags & TAlF_IsControlled) != 0) {
            turns_required = inst_inf->fp_reset_time;
        } else {
            turns_required = inst_inf->reset_time;
        }
        turns_progress = (GameTurnDelta)(turn - cctrl->instance_use_turn[curbtn_inst_id]) + cctrl->inst_action_turns - cctrl->inst_total_turns;
        gui_area_progress_bar_short(gbtn, units_per_px, turns_progress, turns_required);
    } else
    {
        gui_area_progress_bar_short(gbtn, units_per_px, 32, 32);
    }

    // Calculating text size.
    int tx_units_per_px = ( (MyScreenHeight < 400) && (dbc_initialized && dbc_enabled) ) ? scale_ui_value(32) : (gbtn->height * 11 / 12) * 16 / LbTextLineHeight();
    char text[16];
    snprintf(text, sizeof(text), "%d", (curbtn_avail_pos + 1) % 10);
    LbTextDrawResized(gbtn->scr_pos_x + 52*units_per_px/16, gbtn->scr_pos_y + 9*units_per_px/16, tx_units_per_px, text);
    spr_idx = gbtn->sprite_idx;
    // Show disabled icon if instance is on cooldown or creature is frozen.
    TbBool disabled;
    if (!has_reset || thing_is_picked_up(ctrltng))
    {
        // a co-user's hand holding the creature counts too
        disabled = true;
    }
    else if (creature_under_spell_effect(ctrltng, CSAfF_Freeze))
    {
        disabled = inst_inf->fp_allow_self_cast_while_frozen == false;
    }
    else if (creature_under_spell_effect(ctrltng, CSAfF_Chicken))
    {
        disabled = inst_inf->fp_allow_self_cast_when_chicken == false;
    }
    else
    {
        disabled = false;
    }
    if (MyScreenHeight < 400)
    {
        const struct TbSprite* spr = get_panel_sprite(GPS_plyrsym_symbol_player_red_std_b);
        ps_units_per_px = (22 * units_per_pixel) / spr->SHeight;
    }
    // Draw the Keeper Nexus emblem in the footprint of the original skill symbol.
    const struct TbSprite *symbol = get_panel_sprite(spr_idx);
    const int symbol_size = min(symbol->SWidth, symbol->SHeight) * ps_units_per_px * 4 / (16 * 5);
    const struct TbSprite *emblem = creature_action_icon(creature_instance_code_name(curbtn_inst_id),
        CreatureActionIcon_Panel, symbol_size, disabled);
    if (emblem != NULL)
    {
        UIRenderer_SubmitButtonSprite(gbtn->scr_pos_x - 4*units_per_px/16 + (symbol->SWidth * ps_units_per_px / 16 - emblem->SWidth) / 2,
            gbtn->scr_pos_y - 8*units_per_px/16 + (symbol->SHeight * ps_units_per_px / 16 - emblem->SHeight) / 2, 16, emblem);
        return;
    }
    if (disabled)
    {
        spr_idx++;
    }
    draw_gui_panel_sprite_left(gbtn->scr_pos_x - 4*units_per_px/16, gbtn->scr_pos_y - 8*units_per_px/16, ps_units_per_px, spr_idx);
}

/** Callback function of maintaining creature skill button. */
void maintain_instance(struct GuiButton *gbtn)
{
    struct Thing* ctrltng = thing_get(get_user_state(get_displayed_user())->controlled_thing_idx);
    TRACE_THING(ctrltng);
    if (!thing_is_creature(ctrltng))
    {
        gbtn->btype_value |= LbBFeF_NoTooltip;
        gbtn->flags &= ~LbBtnF_Enabled;
        gbtn->sprite_idx = 0;
        gbtn->tooltip_stridx = 0;
        return;
    }
    int curbtn_avail_pos = gbtn->content.lval;
    int curbtn_inst_id = creature_instance_get_available_id_for_pos(ctrltng, curbtn_avail_pos);
    struct InstanceInfo* inst_inf = creature_instance_info_get(curbtn_inst_id);
    gbtn->sprite_idx = inst_inf->symbol_spridx;
    gbtn->tooltip_stridx = inst_inf->tooltip_stridx;
    if (creature_instance_is_available(ctrltng, curbtn_inst_id))
    {
        gbtn->btype_value &= LbBFeF_IntValueMask;
        gbtn->flags |= LbBtnF_Enabled;
        return;
    }
    gbtn->btype_value |= LbBFeF_NoTooltip;
    gbtn->flags &= ~LbBtnF_Enabled;
}

void gui_activity_background(struct GuiMenu *gmnu)
{
    SYNCDBG(9,"Starting");
    unsigned short flg_mem = RendererGetDrawFlags();
    RendererClearDrawFlags(Lb_TEXT_ONE_COLOR);
    if (no_of_breeds_owned <= 6) {
        top_of_breed_list = 0;
    }
    struct Dungeon* dungeon = get_my_dungeon();
    int visible_count = no_of_breeds_owned;
    if (no_of_breeds_owned <= 1)
      visible_count = 1;
    if (visible_count >= 6)
        visible_count = 6;
    for (int i = 0; i < visible_count; i++)
    {
        ThingModel crmodel;
        if ( (i > 0) && (top_of_breed_list+i < game.conf.crtr_conf.model_count) )
            crmodel = breed_activities[top_of_breed_list+i];
        else
            crmodel = get_players_special_digger_model(my_player_number);
        // Clear activity list
        activity_list[4*i+0] = 0;
        activity_list[4*i+1] = 0;
        activity_list[4*i+2] = 0;
        for (int n = 0; n < STATE_TYPES_COUNT; n++)
        {
            int gui_state_idx = state_type_to_gui_state[n];
            switch (gui_state_idx)
            {
            case CrGUIJob_Wandering:
                activity_list[4*i+0] += dungeon->crmodel_state_type_count[crmodel][n];
                break;
            case CrGUIJob_Working:
                activity_list[4*i+1] += dungeon->crmodel_state_type_count[crmodel][n];
                break;
            case CrGUIJob_Fighting:
                activity_list[4*i+2] += dungeon->crmodel_state_type_count[crmodel][n];
                break;
            default:
                ERRORLOG("Outranged GUI state value %d",(int)gui_state_idx);
                break;
            }
        }
        apply_local_hand_to_activity_counts(crmodel, &activity_list[4*i]);
    }
    RendererAddDrawFlags(Lb_SPRITE_TRANSPAR4);
    const int scale = sidebar_units_per_pixel(gmnu);
    LbDrawBox(gmnu->pos_x + 2 * scale / 16, gmnu->pos_y + 218 * scale / 16,
        134 * scale / 16, 24 * scale / 16, colours[0][0][0]);

    RendererSetDrawFlags(flg_mem);
}

void maintain_activity_up(struct GuiButton *gbtn)
{
    if (no_of_breeds_owned <= 6)
    {
        gbtn->flags &= ~LbBtnF_Visible;
        gbtn->flags &= ~LbBtnF_Enabled;
    } else
    {
        gbtn->flags |= LbBtnF_Visible;
        gbtn->flags ^= (gbtn->flags ^ LbBtnF_Enabled * (top_of_breed_list > 0)) & LbBtnF_Enabled;
    }
    if (wheel_scrolled_up && ((is_game_key_pressed(Gkey_SpeedMod, false, true)) || mouse_is_over_side_panel_bottom()))
    {
        if (top_of_breed_list > 0)
        {
            top_of_breed_list--;
        }
    }
}

void maintain_activity_down(struct GuiButton *gbtn)
{
    if (no_of_breeds_owned <= 6)
    {
        gbtn->flags &= ~LbBtnF_Visible;
        gbtn->flags &= ~LbBtnF_Enabled;
    }
    else
    {
        gbtn->flags |= LbBtnF_Visible;
        gbtn->flags ^= (gbtn->flags ^ LbBtnF_Enabled * (no_of_breeds_owned - 6 > top_of_breed_list)) & LbBtnF_Enabled;
    }
    if (wheel_scrolled_down && (is_game_key_pressed(Gkey_SpeedMod, false, true) || mouse_is_over_side_panel_bottom()))
    {
        if (top_of_breed_list + 6 < no_of_breeds_owned)
        {
            top_of_breed_list++;
        }
    }
}

void maintain_activity_pic(struct GuiButton *gbtn)
{
    ThingModel crmodel;
    int i = gbtn->btype_value & LbBFeF_IntValueMask;
    if (i > 0) {
        crmodel = breed_activities[(top_of_breed_list+i)%game.conf.crtr_conf.model_count];
    } else {
        crmodel = get_players_special_digger_model(my_player_number);
    }
    struct Dungeon* dungeon = get_my_dungeon();
    /*if (crmodel == get_players_special_digger_model(my_player_number))
      amount = dungeon->num_active_diggers;
    else*/
    int amount = dungeon->owned_creatures_of_model[crmodel];
    gbtn->flags ^= (gbtn->flags ^ LbBtnF_Enabled * (amount > 0)) & LbBtnF_Enabled;
    gbtn->flags ^= (gbtn->flags ^ LbBtnF_Visible * (no_of_breeds_owned > i)) & LbBtnF_Visible;
    gbtn->sprite_idx = get_creature_model_icon(crmodel, CGI_HandSymbol);
}

void maintain_activity_row(struct GuiButton *gbtn)
{
    ThingModel crmodel;
    int i = gbtn->btype_value & LbBFeF_IntValueMask;
    if (i > 0) {
        crmodel = breed_activities[(top_of_breed_list+i)%game.conf.crtr_conf.model_count];
    } else {
        crmodel = get_players_special_digger_model(my_player_number);
    }
    struct Dungeon* dungeon = get_my_dungeon();
    /*if (crmodel == get_players_special_digger_model(my_player_number))
      amount = dungeon->num_active_diggers;
    else*/
    int amount = dungeon->owned_creatures_of_model[crmodel];
    gbtn->flags ^= (gbtn->flags ^ LbBtnF_Enabled * (amount > 0)) & LbBtnF_Enabled;
    gbtn->flags ^= (gbtn->flags ^ LbBtnF_Visible * (no_of_breeds_owned > i)) & LbBtnF_Visible;
}

void gui_scroll_activity_up(struct GuiButton *gbtn)
{
    if (top_of_breed_list > 0)
      top_of_breed_list--;
}

void gui_scroll_activity_down(struct GuiButton *gbtn)
{
    if (top_of_breed_list + 6 < no_of_breeds_owned)
        top_of_breed_list++;
}

void gui_area_ally(struct GuiButton *gbtn)
{
    PlayerNumber plyr_idx = info_panel_pos_to_player_number(gbtn->content.lval);
    if(plyr_idx == -1)
        return;

    int spr_idx = GPS_plyrsym_symbol_player_any_dis;
    if ((gbtn->flags & LbBtnF_Enabled) == 0) {
        return;
    }
    int ps_units_per_px = simple_gui_panel_sprite_height_units_per_px(gbtn, GPS_plyrsym_symbol_player_any_dis, 100);
    if ((get_gameturn() % (2 * gui_blink_rate)) >= gui_blink_rate)
    {
        struct PlayerInfo* player = get_my_player();
        if (player_allied_with(player, plyr_idx)) {
            spr_idx = get_player_colored_icon_idx(GPS_plyrsym_symbol_player_red_std_b,plyr_idx);
        }
    } else
    {
        struct PlayerInfo* player = get_player(plyr_idx);
        if (player_allied_with(player, my_player_number)) {
            spr_idx = get_player_colored_icon_idx(GPS_plyrsym_symbol_player_red_std_b,plyr_idx);
        }
    }
    if ( gbtn->button_state_left_pressed || gbtn->button_state_right_pressed )
    {
        draw_gui_panel_sprite_rmleft(gbtn->scr_pos_x, gbtn->scr_pos_y, ps_units_per_px, spr_idx, 44);
    } else
    {
        draw_gui_panel_sprite_left_player(gbtn->scr_pos_x, gbtn->scr_pos_y, ps_units_per_px, spr_idx, plyr_idx);
    }
}

void gui_area_stat_button(struct GuiButton *gbtn)
{
    int ps_units_per_px = simple_gui_panel_sprite_height_units_per_px(gbtn, GPS_rpanel_frame_rect_wide_up, 100);
    draw_gui_panel_sprite_left(gbtn->scr_pos_x, gbtn->scr_pos_y, ps_units_per_px, GPS_rpanel_frame_rect_wide_up);
    struct Thing* thing = thing_get(get_user_state(get_displayed_user())->controlled_thing_idx);
    if (!thing_exists(thing))
        return;
    if (thing->class_id == TCls_Creature)
    {
        const char* text = creature_statistic_text(thing, gbtn->content.lval);
        int x = gbtn->scr_pos_x - 6*ps_units_per_px/16;
        int y = gbtn->scr_pos_y - 12*ps_units_per_px/16;
        if (MyScreenHeight < 400)
        {
            y += (gbtn->height / 2);
        }
        draw_gui_panel_sprite_left(x, y, ps_units_per_px, gbtn->sprite_idx);
        draw_button_string(gbtn, 60, text);
    }
}

static void show_pending_production_notice(void)
{
    if (my_visible_event_idx != 0 || new_objective || !local_state.show_gui
        || get_user_view_type(get_displayed_user()) != PVT_DungeonTop
        || flag_is_set(get_local_user_state()->additional_flags, UsrAF_GameMenuOpen))
        return;

    for (int i = EVENT_BUTTONS_COUNT; i >= 0; --i)
    {
        const EventIndex pending = get_my_event_button_index(i);
        if (pending != 0 && (my_event_button_state[pending] & EvBtnS_Announce) != 0)
        {
            activate_event_box(pending);
            return;
        }
    }
}

void maintain_event_button(struct GuiButton *gbtn)
{
    if (gbtn->content.lval == 0)
        show_pending_production_notice();
    EventIndex evidx = get_my_event_button_index(gbtn->content.lval);
    struct Event* event = &game.event[evidx];
    struct UserState* ustate = get_local_user_state();
    if ((my_visible_event_idx != 0) && (evidx == my_visible_event_idx))
    {
        turn_on_event_info_panel_if_necessary(my_visible_event_idx);
        //TODO: that should be not here, Keys should be processed at one place
        if (((ustate->init_flags & UsrIF_NewMPMessage) == 0) &&
                is_game_key_pressed(Gkey_ToggleMessage, true, false))
        {
            gui_kill_event(gbtn);
        }
    }
    else
    {
        if (my_visible_event_idx == 0)
        {
            if (((ustate->init_flags & UsrIF_NewMPMessage) == 0) &&
                is_game_key_pressed(Gkey_ToggleMessage, true, false))
            {
                for (int i = EVENT_BUTTONS_COUNT; i >= 0; i--)
                {
                    EventIndex k = get_my_event_button_index(i);
                    if (k != 0)
                    {
                        activate_event_box(k);
                        break;
                    }
                }
            }
        }
    }

    if (evidx == 0)
    {
      gbtn->btype_value |= LbBFeF_NoMouseOver;
      gbtn->flags &= ~LbBtnF_Enabled;
      gbtn->button_state_left_pressed = 0;
      gbtn->button_state_right_pressed = 0;
      gbtn->tooltip_stridx = GUIStr_Empty;
      return;
    }
    if ((event->kind == EvKind_Objective) && (new_objective))
    {
        activate_event_box(evidx);
    }
    if ((event->kind == EvKind_FriendlyFight || event->kind == EvKind_EnemyFight) && (event->mappos_x != 0 || event->mappos_y != 0) && get_gameturn() % (2 * gui_blink_rate) >= gui_blink_rate)
    {
        if(is_game_key_pressed(Gkey_SpeedMod, false, true) && is_game_key_pressed(Gkey_ZoomToFight, true, true))
        {
            if (evidx == my_visible_event_idx)
            {
            gui_close_objective(gbtn);
            }
            else
            {
            activate_event_box(evidx);
            }
        }
    }
    gbtn->tooltip_stridx = event_tooltip_string_id(event);
    gbtn->flags |= LbBtnF_Enabled;
    gbtn->btype_value &= LbBFeF_IntValueMask;
}

void gui_toggle_ally(struct GuiButton *gbtn)
{
    PlayerNumber plyr_idx = info_panel_pos_to_player_number(gbtn->content.lval);
    if(plyr_idx == -1)
        return;
    if ((gbtn->flags & LbBtnF_Enabled) != 0) {
        struct Packet* pckt = get_local_packet();
        set_packet_action(pckt, PckA_PlyrToggleAlly, plyr_idx, 0, 0, 0);
    }
}

static unsigned char count_current_players_count()
{
    unsigned char current_players_count = 0;
    for (size_t i = 0; i < PLAYERS_COUNT; i++)
    {
        struct PlayerInfo* player = get_player(i);
        if ((player_exists(player) || player_is_seat(player)) && player_is_keeper(i)) {
            current_players_count++;
        }
    }
    return current_players_count;
}

void maintain_player_page2(struct GuiButton *gbtn)
{
    unsigned char current_players_count = count_current_players_count();
    if(current_players_count > 4)
    {
        set_flag(gbtn->flags, (LbBtnF_Visible | LbBtnF_Enabled));
    }
    else
    {
        clear_flag(gbtn->flags, (LbBtnF_Visible | LbBtnF_Enabled));
    }
}

void maintain_query_button(struct GuiButton *gbtn)
{
    unsigned char current_players_count = count_current_players_count();
    if(current_players_count > 4)
    {
        gbtn->pos_x = scale_ui_value(74);
        gbtn->scr_pos_x = scale_ui_value(74);
    }
    else
    {
        gbtn->pos_x = scale_ui_value(44);
        gbtn->scr_pos_x = scale_ui_value(44);
    }

}

void maintain_ally(struct GuiButton *gbtn)
{
    PlayerNumber plyr_idx = info_panel_pos_to_player_number(gbtn->content.lval);
    if (plyr_idx == -1)
    {
        gbtn->btype_value |= LbBFeF_NoTooltip;
        gbtn->flags &= ~LbBtnF_Enabled;
        return;
    }

    struct PlayerInfo* player = get_player(plyr_idx);
    if (!is_my_player_number(plyr_idx) && ((player->allocflags & PlaF_Allocated) != 0))
    {
        gbtn->btype_value &= LbBFeF_IntValueMask;
        gbtn->flags |= LbBtnF_Enabled;
    } else
    {
        gbtn->btype_value |= LbBFeF_NoTooltip;
        gbtn->flags &= ~LbBtnF_Enabled;
    }
}

void maintain_prison_bar(struct GuiButton *gbtn)
{
    if (player_has_room_of_role(my_player_number, RoRoF_Prison))
    {
        gbtn->sprite_idx = GPS_rpanel_tendency_prisne_act;
        gbtn->flags |= LbBtnF_Enabled;
    } else
    {
        gbtn->sprite_idx = GPS_rpanel_tendency_prisnu_dis;
        gbtn->flags &= ~LbBtnF_Enabled;
        /*if (gbtn->button_state_left_pressed) - this does nothing, but was in original function
        {
            menu_id_to_number(7);
        }*/
    }
}

void maintain_player_info_button(struct GuiButton *gbtn)
{
    if (info_panel_pos_to_player_number(gbtn->content.lval) == -1) {
        gbtn->btype_value |= LbBFeF_NoMouseOver;
        gbtn->flags &= ~LbBtnF_Enabled;
        gbtn->tooltip_stridx = GUIStr_Empty;
    } else {
        gbtn->btype_value &= LbBFeF_IntValueMask;
        gbtn->flags |= LbBtnF_Enabled;
    }
}

static int get_active_computer_assist_slot(void)
{
    struct PlayerInfo* player = get_my_player();
    if (!player_exists(player))
        return -1;

    // return slot corresponding to the player's synced preference, or if that
    // doesn't match the active kind, then go with the first slot that does.
    // (matters only if the mod maps multiple slots to the same kind)
    struct Computer2* comp = get_computer_player(player->id_number);
    if (computer_player_invalid(comp) || dungeon_invalid(comp->dungeon))
        return -1;
    const struct UserState* ustate = get_local_user_state();
    uint32_t preferred_kind = user_state_invalid(ustate) ? 0 : ustate->prefs[UPref_StartingComputerAssistantKind];
    int first_match = -1;
    for (int i = 0; i < COMPUTER_ASSIST_TYPES_COUNT; i++)
    {
        if (comp_player_conf.computer_assist_types[i] != comp->model)
            continue;
        if (i + 1 == preferred_kind)
            return i;
        if (first_match < 0)
            first_match = i;
    }
    return first_match;
}

void maintain_compsetting_button(struct GuiButton* gbtn)
{
    struct ComputerType* cpt = get_computer_type_template(comp_player_conf.computer_assist_types[gbtn->btype_value]);
    gbtn->tooltip_stridx = cpt->tooltip_stridx;
    gbtn->sprite_idx = cpt->sprite_idx;
    gbtn->button_state_left_pressed = !api_mcp_assist_enabled()
        && gbtn->btype_value == get_active_computer_assist_slot();
}

void pick_up_next_wanderer(struct GuiButton *gbtn)
{
    unsigned short pick_flags = get_creature_pick_flags(1);
    pick_up_creature_of_model_and_gui_job(CREATURE_ANY, CrGUIJob_Wandering, my_player_number, pick_flags);
}

void gui_go_to_next_wanderer(struct GuiButton *gbtn)
{
    unsigned short pick_flags = get_creature_pick_flags(0);
    go_to_next_creature_of_model_and_gui_job(CREATURE_ANY, CrGUIJob_Wandering, pick_flags);
}

void pick_up_next_worker(struct GuiButton *gbtn)
{
    unsigned short pick_flags = get_creature_pick_flags(1);
    pick_up_creature_of_model_and_gui_job(CREATURE_ANY, CrGUIJob_Working, my_player_number, pick_flags);
}

void gui_go_to_next_worker(struct GuiButton *gbtn)
{
    unsigned short pick_flags = get_creature_pick_flags(0);
    go_to_next_creature_of_model_and_gui_job(CREATURE_ANY, CrGUIJob_Working, pick_flags);
}

void pick_up_next_fighter(struct GuiButton *gbtn)
{
    unsigned short pick_flags = get_creature_pick_flags(1);
    pick_up_creature_of_model_and_gui_job(CREATURE_ANY, CrGUIJob_Fighting, my_player_number, pick_flags);
}

void gui_go_to_next_fighter(struct GuiButton *gbtn)
{
    unsigned short pick_flags = get_creature_pick_flags(0);
    go_to_next_creature_of_model_and_gui_job(CREATURE_ANY, CrGUIJob_Fighting, pick_flags);
}

void gui_area_payday_button(struct GuiButton *gbtn)
{
    int units_per_px = (gbtn->width * 16 + 132 / 2) / 132;
    int ps_units_per_px = simple_gui_panel_sprite_width_units_per_px(gbtn, gbtn->sprite_idx, 100);
    draw_gui_panel_sprite_left(gbtn->scr_pos_x, gbtn->scr_pos_y, ps_units_per_px, gbtn->sprite_idx);
    gui_area_progress_bar_wide(gbtn, units_per_px, game.pay_day_progress[my_player_number], game.conf.rules[my_player_number].gameplay.pay_day_gap);
    struct Dungeon* dungeon = get_players_num_dungeon(my_player_number);
    char text[16];
    snprintf(text, sizeof(text), "%d", (int)dungeon->creatures_total_pay);
    LbTextUseByteCoding(false);
    draw_centred_string64k(text, gbtn->scr_pos_x + (gbtn->width >> 1), gbtn->scr_pos_y + scale_value_by_vertical_resolution(8), 130, gbtn->width);
    LbTextUseByteCoding(true);
}

static void get_research_progress(const struct Dungeon *dungeon, int *progress, int *required)
{
    const struct ResearchVal *research = get_players_current_research_val(dungeon->owner);
    *required = research != NULL ? research->req_amount : 0;
    *progress = research != NULL ? dungeon->research_progress >> 8 : 0;
}

static void get_manufacturing_progress(const struct Dungeon *dungeon, int *progress, int *required)
{
    const TbBool has_item = dungeon->manufacture_class != TCls_Empty;
    *required = has_item ? manufacture_points_required(dungeon->manufacture_class, dungeon->manufacture_kind) : 0;
    *progress = has_item ? dungeon->manufacture_progress >> 8 : 0;
}

void gui_area_player_creature_info(struct GuiButton *gbtn)
{
    PlayerNumber plyr_idx = info_panel_pos_to_player_number(gbtn->content.lval);
    if(plyr_idx == -1)
        return;

    int ps_units_per_px = simple_gui_panel_sprite_height_units_per_px(gbtn, GPS_rpanel_frame_rect_wide_up, 100);
    struct PlayerInfo* player = get_player(plyr_idx);
    draw_gui_panel_sprite_left_player(gbtn->scr_pos_x, gbtn->scr_pos_y, ps_units_per_px, GPS_rpanel_frame_rect_wide_up, plyr_idx);
    struct Dungeon* dungeon = get_players_dungeon(player);
    if (!dungeon_invalid(dungeon)) {
        int32_t spr_idx = get_player_colored_icon_idx(GPS_plyrsym_symbol_player_red_dead, plyr_idx);
        if (player_has_heart(plyr_idx) && (player->victory_state != VicS_LostLevel)) {
            spr_idx = get_player_colored_icon_idx(GPS_plyrsym_symbol_player_red_std_a, plyr_idx);
        }
        const TbBool has_recruits = !game.pool.is_empty
            || (!game.pit_pool.is_empty && dungeon_has_room_of_role(dungeon, RoRoF_CrPitSpawn));
        if (((dungeon->num_active_creatrs < dungeon->max_creatures_attracted) && has_recruits)
            || ((get_gameturn() % (2 * gui_blink_rate)) >= gui_blink_rate))
        {
            draw_gui_panel_sprite_left_player(gbtn->scr_pos_x, gbtn->scr_pos_y, ps_units_per_px, spr_idx, plyr_idx);
        } else
        {
            draw_gui_panel_sprite_rmleft_player(gbtn->scr_pos_x, gbtn->scr_pos_y, ps_units_per_px, spr_idx, 44, plyr_idx);
        }
        char text[32];
        if (game.conf.rules[plyr_idx].gameplay.display_portal_limit == true)
        {
            snprintf(text, sizeof(text), " %u/%d", dungeon->num_active_creatrs, dungeon->max_creatures_attracted);
        } else {
            snprintf(text, sizeof(text), "%u", dungeon->num_active_creatrs);
        }
        draw_button_string(gbtn, 60, text);
    }
}

void gui_area_player_room_info(struct GuiButton *gbtn)
{
    PlayerNumber plyr_idx = info_panel_pos_to_player_number(gbtn->content.lval);
    if(plyr_idx == -1)
        return;

    int ps_units_per_px = simple_gui_panel_sprite_height_units_per_px(gbtn, GPS_rpanel_frame_rect_wide_up, 100);
    struct PlayerInfo* player = get_player(plyr_idx);
    draw_gui_panel_sprite_left_player(gbtn->scr_pos_x, gbtn->scr_pos_y, ps_units_per_px, GPS_rpanel_frame_rect_wide_up, plyr_idx);
    struct Dungeon* dungeon = get_players_dungeon(player);

    if (!dungeon_invalid(dungeon)) {
        draw_gui_panel_sprite_left_player(gbtn->scr_pos_x, gbtn->scr_pos_y, ps_units_per_px, GPS_plyrsym_symbol_room_red_std_a, plyr_idx);
        long i = dungeon->total_rooms;
        char text[16];
        snprintf(text, sizeof(text), "%ld", i);
        draw_button_string(gbtn, 60, text);
    }
}

void spell_lost_first_person(struct GuiButton *gbtn)
{
    SYNCDBG(19,"Starting");
    struct PlayerInfo* player = get_my_player();
    set_players_packet_action(player, PckA_GoSpectator, 0, 0, 0, 0);
}

void gui_set_tend_to(struct GuiButton *gbtn)
{
    struct PlayerInfo* player = get_my_player();
    set_players_packet_action(player, PckA_ToggleTendency, gbtn->btype_value & LbBFeF_IntValueMask, 0, 0, 0);
}

void gui_set_query(struct GuiButton *gbtn)
{
    struct PlayerInfo* player = get_my_player();
    set_players_packet_action(player, PckA_SetPlyrState, PSt_CreatrQuery, 0, 0, 0);
}

void gui_switch_players_visible(struct GuiButton *gbtn)
{
    if(info_page == 0)
    {
        info_page = 1;
        return;
    }
    else if (info_page == 1)
    {
        unsigned char current_players_count = count_current_players_count();
        if(current_players_count > 7)
        {
            info_page = 2;
            return;
        }
    }
    info_page = 0;
    return;
}

static void sidebar_disk(int x, int y, int radius, TbPixel colour)
{
    for (int dy = -radius; dy <= radius; dy++)
    {
        const int half_width = LbSqrL(radius * radius - dy * dy);
        LbDrawBox(x - half_width, y + dy, 2 * half_width + 1, 1, colour);
    }
}

static void sidebar_activity_row(const struct GuiMenu *menu, const char *label, int y,
    int progress, int required, TbPixel colour, const char *status)
{
    const int scale = sidebar_units_per_pixel(menu);
    const int row_x = menu->pos_x + 8 * scale / 16;
    const int row_y = menu->pos_y + y * scale / 16;
    const int row_height = max(1, 12 * scale / 16);
    const int bar_x = row_x + 61 * scale / 16;
    const int bar_width = menu->pos_x + menu->width - 8 * scale / 16 - bar_x;
    sidebar_label(label, row_x, row_y, bar_x - row_x - 2, row_height, sidebar_colours[SidebarText], false);
    sidebar_frame(bar_x, row_y, bar_width, row_height, sidebar_colours[SidebarBorder], sidebar_colours[SidebarInset]);
    if (status != NULL)
    {
        sidebar_label(status, bar_x + 1, row_y, bar_width - 2, row_height, sidebar_colours[SidebarMuted], true);
    }
    else if (required > 0 && progress > 0 && bar_width > 2 && row_height > 2)
    {
        const int fill = (int64_t)(bar_width - 2) * min(progress, required) / required;
        if (fill > 0)
            LbDrawBox(bar_x + 1, row_y + 1, fill, row_height - 2, colour);
    }
}

static int mana_segment_width(int32_t amount, int32_t maximum, int width)
{
    if (amount <= 0)
        return 0;
    // Keep small upkeep reservations visible even on a narrow sidebar.
    return max(1, (int64_t)amount * width / maximum);
}

static void sidebar_mana_segments(int x, int y, int width, int height, const struct DungeonMana *mana)
{
    const int workers = min(width, mana_segment_width(mana->worker_reserved, mana->maximum, width));
    const int other = min(width - workers, mana_segment_width(mana->other_reserved, mana->maximum, width));
    const int available = min(width - workers - other, mana_segment_width(mana->available, mana->maximum, width));
    if (available > 0)
        UIRenderer_SubmitSolidBoxRGB(x, y, available, height, 0x285984u);
    if (other > 0)
        UIRenderer_SubmitSolidBoxRGB(x + width - workers - other, y, other, height, 0xAA632Eu);
    if (workers > 0)
        UIRenderer_SubmitSolidBoxRGB(x + width - workers, y, workers, height, 0x765098u);
}

void draw_whole_status_panel(void)
{
    const int menu_number = menu_id_to_number(GMnu_MAIN);
    if (menu_number == MENU_INVALID_ID)
        return;
    const struct GuiMenu *menu = get_active_menu(menu_number);
    const struct Dungeon *dungeon = get_my_dungeon();
    const int scale = sidebar_units_per_pixel(menu);
    const int inset = 6 * scale / 16;
    const int x = menu->pos_x;
    const int y = menu->pos_y;
    const int map_radius = PANEL_MAP_RADIUS * scale / 16;
    const int map_x = x + scale_value_for_resolution_with_upp(local_state.minimap_pos_x, scale);
    const int map_y = y + scale_value_for_resolution_with_upp(local_state.minimap_pos_y, scale);
    const unsigned int flags = RendererGetDrawFlags();

    update_sidebar_colours();
    update_sidebar_usage(dungeon->owner);
    RendererSetDrawFlags(0);
    if (viewport_mode == VpMode_FullLetterbox)
        LbDrawBox(0, 0, x + menu->width, MyScreenHeight, sidebar_colours[SidebarBackground]);
    sidebar_frame(x, y, menu->width, menu->height, sidebar_colours[SidebarBorder], sidebar_colours[SidebarBackground]);
    draw_sidebar_background(x + 1, y + 1, menu->width - 2, menu->height - 2);
    sidebar_disk(map_x + map_radius, map_y + map_radius, map_radius + max(1, 2 * scale / 16), sidebar_colours[SidebarBorder]);
    sidebar_disk(map_x + map_radius, map_y + map_radius, map_radius, sidebar_colours[SidebarInset]);

    LbTextSetFont(winfont);
    LbTextSetWindow(0, 0, RendererScreenWidth(), RendererScreenHeight());
    sidebar_frame(x + inset, y + 129 * scale / 16, menu->width - 2 * inset, 16 * scale / 16,
        sidebar_colours[SidebarBorder], sidebar_colours[SidebarInset]);
    const struct TbSprite *gold_icon = sidebar_resource_icon(SidebarResource_Gold, 14 * scale / 16);
    if (gold_icon != NULL)
        UIRenderer_SubmitButtonSprite(x + 17 * scale / 16 - gold_icon->SWidth / 2,
            y + 137 * scale / 16 - gold_icon->SHeight / 2, 16, gold_icon);
    else
        sidebar_disk(x + 17 * scale / 16, y + 137 * scale / 16, max(1, 4 * scale / 16), sidebar_colours[SidebarGold]);
    char gold[32];
    snprintf(gold, sizeof(gold), "%ld", (long)dungeon->total_money_owned);
    sidebar_panel_label(menu, gold, 130, 14, sidebar_colours[SidebarGold]);
    const int mana_width = menu->width - 2 * inset;
    const int mana_height = 11 * scale / 16;
    const int mana_y = y + 146 * scale / 16;
    sidebar_frame(x + inset, mana_y, mana_width, mana_height, sidebar_colours[SidebarBorder], sidebar_colours[SidebarInset]);
    char mana_label[64];
    // The mana crystal replaces the word "Mana"; without the atlas the label keeps it.
    const int mana_icon_size = 12 * scale / 16;
    const struct TbSprite *mana_icon = sidebar_resource_icon(SidebarResource_Mana, mana_icon_size);
    const char *mana_prefix = mana_icon != NULL ? "" : "Mana  ";
    if (game.conf.rules[dungeon->owner].magic.mana_enabled)
    {
        const struct DungeonMana mana = get_dungeon_mana(dungeon);
        if (mana.maximum > 0 && mana_width > 2 && mana_height > 2)
            sidebar_mana_segments(x + inset + 1, mana_y + 1, mana_width - 2, mana_height - 2, &mana);
        snprintf(mana_label, sizeof(mana_label), "%s%d / %d", mana_prefix, mana.available, mana.maximum);
    }
    else
    {
        snprintf(mana_label, sizeof(mana_label), "%s", mana_icon != NULL ? "Disabled" : "Mana disabled");
    }
    sidebar_panel_label(menu, mana_label, 147, 9, sidebar_colours[SidebarText]);
    if (mana_icon != NULL)
        sidebar_draw_resource_icon_rgb(SidebarResource_Mana, x + 17 * scale / 16 - mana_icon_size / 2,
            mana_y + mana_height / 2 - mana_icon_size / 2, mana_icon_size);

    if (!info_tag)
    {
        LbDrawBox(x + inset, y + 414 * scale / 16, menu->width - 2 * inset, 1, sidebar_colours[SidebarBorder]);
        sidebar_panel_label(menu, "Dungeon Activity", 416, 12, sidebar_colours[SidebarGold]);
        int progress;
        int required;
        get_research_progress(dungeon, &progress, &required);
        const char *research_status = !dungeon_has_room_of_role(dungeon, RoRoF_Research) ? "No library"
            : required <= 0 ? "Complete" : NULL;
        sidebar_activity_row(menu, "Research", 429, progress, required, sidebar_colours[SidebarResearch], research_status);
        get_manufacturing_progress(dungeon, &progress, &required);
        const char *manufacturing_status = dungeon_has_room_of_role(dungeon, RoRoF_CratesManufctr) ? NULL : "No workshop";
        sidebar_activity_row(menu, "Manufacturing", 442, progress, required,
            sidebar_colours[SidebarManufacturing], manufacturing_status);

        const int capacity = alchemy_storage_capacity(dungeon);
        const ThingModel recipe = alchemy_current_recipe(dungeon);
        const int stock = capacity > 0 ? alchemy_stock_count(dungeon) : 0;
        const char *alchemy_status = NULL;
        if (capacity <= 0)
            alchemy_status = "No lab";
        else if (stock >= capacity)
            alchemy_status = "Storage full";
        else if (recipe == 0)
            alchemy_status = "No recipe";
        else if (dungeon->alchemy_last_work_turn == 0
            || get_gameturn() - dungeon->alchemy_last_work_turn >= 20)
            alchemy_status = "Idle";
        sidebar_activity_row(menu, "Alchemy", 455, dungeon->alchemy_progress,
            alchemy_recipe_work(recipe), sidebar_colours[SidebarAlchemy], alchemy_status);
        const TbBool researching = nexus_ritual_workers_researching(dungeon);
        const struct RitualRecipe *research = nexus_ritual_recipe(nexus_ritual_research_target(dungeon));
        sidebar_activity_row(menu, researching ? "Ritual Research" : "Rituals", 468,
            researching ? dungeon->ritual_research_progress : dungeon->ritual_progress,
            researching ? research->research : nexus_ritual_required_work(dungeon),
            sidebar_colours[SidebarRitual], nexus_ritual_status(dungeon));
    }

    const int32_t basic_zoom = get_local_minimap_zoom();
    const long zoom = 16 / scale < 3 ? basic_zoom / scale_value_for_resolution_with_upp(2, scale) : basic_zoom;
    panel_map_draw_slabs(local_state.minimap_pos_x, local_state.minimap_pos_y, scale, zoom);
    panel_map_draw_overlay_things(scale, zoom, basic_zoom);
    panel_map_submit_to_renderer();
    RendererSetDrawFlags(flags);
}

void gui_set_button_flashing(long btn_idx, long gameturns)
{
    game.flash_button_index = btn_idx;
    game.flash_button_time = gameturns;
}

void update_room_tab_to_config(void)
{
    SYNCDBG(8, "Starting");
    int i;
    struct GuiButtonInit* ibtn;
    // The sell button follows the 4x4 room grid.
    for (i=0; i < 16; i++)
    {
        ibtn = &room_menu.buttons[i];
        ibtn->sprite_idx = 24;
        ibtn->tooltip_stridx = GUIStr_Empty;
        ibtn->content.lval = RoK_NONE;
        ibtn->click_event = NULL;
        ibtn->rclick_event = NULL;
        ibtn->ptover_event = NULL;
        ibtn->draw_call = gui_sidebar_empty_slot;
        ibtn = &room_menu2.buttons[i];
        ibtn->sprite_idx = 24;
        ibtn->tooltip_stridx = GUIStr_Empty;
        ibtn->content.lval = RoK_NONE;
        ibtn->click_event = NULL;
        ibtn->rclick_event = NULL;
        ibtn->ptover_event = NULL;
        ibtn->draw_call = gui_sidebar_empty_slot;
    }
    for (i=0; i < game.conf.slab_conf.room_types_count; i++)
    {
        struct RoomConfigStats* roomst = get_room_kind_stats(i);
        if (roomst->panel_tab_idx < 1)
            continue;
        if (roomst->panel_tab_idx <= 16)
        {
            ibtn = &room_menu.buttons[roomst->panel_tab_idx - 1];
        } else
        if (roomst->panel_tab_idx <= 32)
        {
            ibtn = &room_menu2.buttons[roomst->panel_tab_idx - 17];
        }
        else
        {
            ERRORLOG("Invalid panel_tab_idx value %d on %s", roomst->panel_tab_idx, room_code_name(i));
            continue;
        }
        ibtn->sprite_idx = roomst->medsym_sprite_idx;
        ibtn->tooltip_stridx = roomst->tooltip_stridx;
        ibtn->content.lval = i;
        ibtn->click_event = gui_choose_room;
        ibtn->rclick_event = gui_go_to_next_room;
        ibtn->ptover_event = gui_over_room_button;
        ibtn->draw_call = gui_area_room_button;
    }
    // Update active menu
    if (get_user_view_type(get_my_user()) == PVT_DungeonTop)
    {
        if (menu_is_active(GMnu_ROOM))
        {
            turn_off_menu(GMnu_ROOM);
            turn_on_menu(GMnu_ROOM);
        }
        else if (menu_is_active(GMnu_ROOM2))
        {
            turn_off_menu(GMnu_ROOM2);
            turn_on_menu(GMnu_ROOM2);
        }
    }
}

void update_trap_tab_to_config(void)
{
    SYNCDBG(8, "Starting");
    int i;
    struct GuiButtonInit* ibtn;
    for (i = 0; i < 16; i++)
    {
        ibtn = &trap_menu.buttons[i];
        ibtn->sprite_idx = 24;
        ibtn->tooltip_stridx = GUIStr_Empty;
        ibtn->content.lval = 0;
        ibtn->click_event = NULL;
        ibtn->rclick_event = NULL;
        ibtn->ptover_event = NULL;
        ibtn->draw_call = gui_sidebar_empty_slot;
        ibtn->maintain_call = NULL;

        ibtn = &trap_menu2.buttons[i];
        ibtn->sprite_idx = 24;
        ibtn->tooltip_stridx = GUIStr_Empty;
        ibtn->content.lval = 0;
        ibtn->click_event = NULL;
        ibtn->rclick_event = NULL;
        ibtn->ptover_event = NULL;
        ibtn->draw_call = gui_sidebar_empty_slot;
        ibtn->maintain_call = NULL;
    }

    for (i = 0; i < 16; i++)
    {
        struct GuiButtonInit *page1 = &alchemy_menu.buttons[i];
        struct GuiButtonInit *page2 = &alchemy_menu2.buttons[i];
        page1->content.lval = 0;
        page1->click_event = NULL;
        page1->tooltip_stridx = GUIStr_Empty;
        page2->content.lval = 0;
        page2->click_event = NULL;
        page2->tooltip_stridx = GUIStr_Empty;
    }
    for (i=0; i < game.conf.trapdoor_conf.manufacture_types_count; i++)
    {
        struct ManufactureData* manufctr = get_manufacture_data(i);
        if (manufctr->panel_tab_idx < 1)
            continue;
        if (manufctr->tngclass == TCls_Trap && get_trap_model_stats(manufctr->tngmodel)->potion)
        {
            const int slot = manufctr->panel_tab_idx - 33;
            if (slot < 0 || slot >= 32)
            {
                ERRORLOG("Alchemy potion %s has invalid panel index %d", trap_code_name(manufctr->tngmodel), manufctr->panel_tab_idx);
                continue;
            }
            ibtn = (slot < 16) ? &alchemy_menu.buttons[slot] : &alchemy_menu2.buttons[slot - 16];
            ibtn->content.lval = i;
            ibtn->click_event = gui_choose_workshop_item;
            ibtn->tooltip_stridx = manufctr->tooltip_stridx;
            ibtn->sprite_idx = manufctr->medsym_sprite_idx;
            continue;
        }
        if (manufctr->panel_tab_idx <= 16)
        {
            ibtn = &trap_menu.buttons[manufctr->panel_tab_idx - 1];
        } else
        if (manufctr->panel_tab_idx <= 32)
        {
            ibtn = &trap_menu2.buttons[manufctr->panel_tab_idx - 17];
        }
        else
        {
            ERRORLOG("Invalid panel_tab_idx value %d", manufctr->panel_tab_idx);
            continue;
        }
        ibtn->sprite_idx = manufctr->medsym_sprite_idx;
        ibtn->tooltip_stridx = manufctr->tooltip_stridx;
        ibtn->content.lval = i;
        switch (manufctr->tngclass)
        {
            case TCls_Trap:
                ibtn->click_event = gui_choose_workshop_item;
                ibtn->rclick_event = gui_go_to_next_trap;
                ibtn->ptover_event = gui_over_trap_button;
                ibtn->draw_call = gui_area_trap_button;
                ibtn->maintain_call = maintain_trap;
                break;
            case TCls_Door:
                ibtn->click_event = gui_choose_workshop_item;
                ibtn->rclick_event = gui_go_to_next_door;
                ibtn->ptover_event = gui_over_door_button;
                ibtn->draw_call = gui_area_trap_button;
                ibtn->maintain_call = maintain_door;
                break;
            default:
                break;
        }
    }
    // Update active menu
    if (get_user_view_type(get_my_user()) == PVT_DungeonTop)
    {
        if (menu_is_active(GMnu_ALCHEMY))
        {
            turn_off_menu(GMnu_ALCHEMY);
            turn_on_menu(GMnu_ALCHEMY);
        }
        else if (menu_is_active(GMnu_ALCHEMY2))
        {
            turn_off_menu(GMnu_ALCHEMY2);
            turn_on_menu(GMnu_ALCHEMY2);
        }
        else if ( menu_is_active(GMnu_TRAP) )
        {
            turn_off_menu(GMnu_TRAP);
            turn_on_menu(GMnu_TRAP);
        }
        else if ( menu_is_active(GMnu_TRAP2) )
        {
            turn_off_menu(GMnu_TRAP2);
            turn_on_menu(GMnu_TRAP2);
        }
    }
}

void update_powers_tab_to_config(void)
{
    SYNCDBG(8, "Starting");
    struct GuiButtonInit* ibtn;
    struct GuiMenu *const pages[] = {&spell_menu, &spell_menu2, &spell_menu3};
    const int page_count = sizeof(pages) / sizeof(pages[0]);
    for (int page = 0; page < page_count; ++page)
    for (int slot = 0; slot < 16; ++slot)
    {
        ibtn = &pages[page]->buttons[slot];
        ibtn->sprite_idx = 24;
        ibtn->tooltip_stridx = GUIStr_Empty;
        ibtn->content.lval = PwrK_None;
        ibtn->click_event = NULL;
        ibtn->rclick_event = NULL;
        ibtn->ptover_event = NULL;
        ibtn->draw_call = gui_sidebar_empty_slot;
        ibtn->maintain_call = NULL;
    }
    for (PowerKind pwkind = PwrK_None; pwkind < game.conf.magic_conf.power_types_count; pwkind++)
    {
        struct PowerConfigStats* powerst = get_power_model_stats(pwkind);
        const int slot = powerst->panel_tab_idx - 1;
        if (slot < 0)
            continue;
        if (slot >= page_count * 16)
        {
            ERRORLOG("Invalid panel_tab_idx value %d on %s", powerst->panel_tab_idx, power_code_name(pwkind));
            continue;
        }
        ibtn = &pages[slot / 16]->buttons[slot % 16];
        ibtn->sprite_idx = powerst->medsym_sprite_idx;
        ibtn->tooltip_stridx = powerst->tooltip_stridx;
        ibtn->content.lval = pwkind;
        if (is_special_power(pwkind)) {
            ibtn->click_event = gui_choose_special_spell;
            ibtn->rclick_event = NULL;
            ibtn->ptover_event = NULL;
        } else {
            ibtn->click_event = gui_choose_spell;
            ibtn->rclick_event = gui_go_to_next_spell;
            ibtn->ptover_event = NULL;
        }
        ibtn->draw_call = gui_area_spell_button;
        ibtn->maintain_call = maintain_spell;
    }
}

static void query_next_creature_of_owner(TbBool same_model)
{
    ThingIndex queried_creature = get_local_user_state_prediction()->influenced_thing_idx;
    struct Thing *creatng = thing_get(queried_creature);
    ThingModel crmodel = 0;
    if (same_model) {
        crmodel = creatng->model;
    }
    ThingIndex next_creature = get_index_of_next_creature_of_owner_and_model(creatng, creatng->owner, crmodel, get_my_user());
    if (next_creature != queried_creature) {
        set_packet_action(get_local_packet(), PckA_PlyrQueryCreature, next_creature, 0x02, 0, 0);
        play_non_3d_sample(snd_tab_click);
    }
}

void gui_query_next_creature_of_owner_and_model(struct GuiButton *gbtn)
{
    query_next_creature_of_owner(true);
}

void gui_query_next_creature_of_owner(struct GuiButton *gbtn)
{
    query_next_creature_of_owner(false);
}

void go_to_adjacent_menu_tab(int direction)
{
    // direction: 1 for next, -1 for previous
    MenuID current_menu = GMnu_QUERY;
    if (menu_is_active(GMnu_QUERY)) {
        current_menu = GMnu_QUERY;
    } else if (menu_is_active(GMnu_ROOM) || menu_is_active(GMnu_ROOM2)) {
        current_menu = GMnu_ROOM;
    } else if (menu_is_active(GMnu_SPELL) || menu_is_active(GMnu_SPELL2) || menu_is_active(GMnu_SPELL3)) {
        current_menu = GMnu_SPELL;
    } else if (menu_is_active(GMnu_TRAP) || menu_is_active(GMnu_TRAP2)) {
        current_menu = GMnu_TRAP;
    } else if (menu_is_active(GMnu_ALCHEMY) || menu_is_active(GMnu_ALCHEMY2)) {
        current_menu = GMnu_ALCHEMY;
    } else if (menu_is_active(GMnu_RITUALS)) {
        current_menu = GMnu_RITUALS;
    } else if (menu_is_active(GMnu_CREATURE)) {
        current_menu = GMnu_CREATURE;
    }
    // Array of menus in order
    MenuID menus[] = {GMnu_QUERY, GMnu_ROOM, GMnu_SPELL, GMnu_TRAP, GMnu_ALCHEMY, GMnu_RITUALS, GMnu_CREATURE};
    int num_menus = sizeof(menus) / sizeof(menus[0]);
    int current_index = -1;
    for (int i = 0; i < num_menus; i++) {
        if (menus[i] == current_menu) {
            current_index = i;
            break;
        }
    }
    if (current_index == -1) {
        // Default to query
        current_index = 0;
    }
    int next_index = (current_index + direction + num_menus) % num_menus;
    MenuID next_menu = menus[next_index];
    
    int tab_bid;
    switch (next_menu) {
        case GMnu_QUERY:
            tab_bid = BID_INFO_TAB;
            break;
        case GMnu_ROOM:
        case GMnu_ROOM2:
            tab_bid = BID_ROOM_TAB;
            break;
        case GMnu_SPELL:
        case GMnu_SPELL2:
        case GMnu_SPELL3:
            tab_bid = BID_SPELL_TAB;
            break;
        case GMnu_TRAP:
        case GMnu_TRAP2:
            tab_bid = BID_MNFCT_TAB;
            break;
        case GMnu_ALCHEMY:
            tab_bid = BID_ALCHEMY_TAB;
            break;
        case GMnu_RITUALS:
            tab_bid = BID_RITUALS_TAB;
            break;
        case GMnu_CREATURE:
            tab_bid = BID_CREATR_TAB;
            break;
        default:
            tab_bid = BID_INFO_TAB;
            break;
    }
    fake_button_click(tab_bid);
}
/******************************************************************************/
