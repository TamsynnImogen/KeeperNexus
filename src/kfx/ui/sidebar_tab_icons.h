#ifndef KFX_UI_SIDEBAR_TAB_ICONS_H
#define KFX_UI_SIDEBAR_TAB_ICONS_H

#include "bflib_video.h"
#include "globals.h"

struct TbSprite;
struct Event;

enum SidebarTabIcon {
    SidebarTab_Info,
    SidebarTab_Rooms,
    SidebarTab_Spells,
    SidebarTab_Workshop,
    SidebarTab_Potions,
    SidebarTab_Creatures,
    SidebarTab_Rituals,
    SidebarTab_Count,
};

enum SidebarActivityIcon {
    SidebarActivity_Wandering,
    SidebarActivity_Working,
    SidebarActivity_Fighting,
};

enum SidebarTabState {
    SidebarTab_Normal,
    SidebarTab_Active,
    SidebarTab_Disabled,
};

enum DialogOptionIcon {
    DialogOption_Load,
    DialogOption_Save,
    DialogOption_Graphics,
    DialogOption_Sound,
    DialogOption_Assist,
    DialogOption_Quit,
    DialogOption_Count,
};

const struct TbSprite *dialog_option_icon(enum DialogOptionIcon icon, int size);

const struct TbSprite *sidebar_tab_icon(enum SidebarTabIcon icon, enum SidebarTabState state,
    int size, TbPixel background, TbPixel active_background);
const struct TbSprite *sidebar_room_icon(const char *room_code, int size, TbBool detail,
    TbBool selected, TbBool dimmed, TbPixel background, TbPixel active_background);
/** Trap or door emblem by its trapdoor.cfg name, or NULL to use the original sprite. */
const struct TbSprite *sidebar_craft_icon(const char *code, int size, TbBool detail,
    TbBool selected, TbBool dimmed, TbPixel background, TbPixel active_background);
/** Spell emblem by its magic.cfg name, or NULL to use the original sprite. */
const struct TbSprite *sidebar_spell_icon(const char *code, int size, TbBool detail,
    TbBool selected, TbBool dimmed, TbPixel background, TbPixel active_background);
const struct TbSprite *sidebar_ritual_icon(int ritual, int size, TbBool selected, TbBool dimmed,
    TbPixel background, TbPixel active_background);
enum CreatureActionIconUse {
    CreatureActionIcon_Panel,   // creature query panel skill buttons
    CreatureActionIcon_Hud,     // possession view cooldown icon
    CreatureActionIcon_Count,
};
/** Creature skill emblem by its creature.cfg instance name, transparent, or NULL to use the original sprite. */
const struct TbSprite *creature_action_icon(const char *instance_code, enum CreatureActionIconUse use,
    int size, TbBool dimmed);
/** Thought-bubble emblem for a GUI button sprite in 50..69, 56px transparent, or NULL for the original. */
const struct TbSprite *creature_state_icon(int button_sprite_idx);
const struct TbSprite *room_banner_icon(RoomKind room);
const struct TbSprite *room_cursor_icon(RoomKind room, int size);
const struct TbSprite *craft_cursor_icon(const char *code, int size);
const struct TbSprite *sidebar_activity_icon(enum SidebarActivityIcon activity, int size, TbBool selected,
    TbPixel background, TbPixel active_background);
const struct TbSprite *sidebar_notification_icon(const struct Event *event, int size, TbBool selected,
    TbPixel background, TbPixel active_background);
enum SidebarResourceIcon {
    SidebarResource_Gold,
    SidebarResource_Mana,
    SidebarResource_Count,
};
/** Transparent emblem for the sidebar gold and mana rows, or NULL when the atlas is missing. */
const struct TbSprite *sidebar_resource_icon(enum SidebarResourceIcon resource, int size);
/** Draw a resource emblem in true colour at (x, y); false when the atlas is missing. */
TbBool sidebar_draw_resource_icon_rgb(enum SidebarResourceIcon resource, int x, int y, int size);
const struct TbSprite *casino_payout_icon(TbBool house_edge);
void free_sidebar_tab_icons(void);

#endif
