#include "pre_inc.h"
#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include "globals.h"
#include "bflib_sprite.h"
#include "bflib_mouse.h"
#include "bflib_video.h"
#include "config.h"
#include "config_magic.h"
#include "config_terrain.h"
#include "config_trapdoor.h"
#include "map_events.h"
#include "nexus_rituals.h"
#include "kfx/renderer/RendererManager.h"
#include "kfx/renderer/RendererBridge_UI.h"
#include "kfx/ui/sidebar_tab_icons.h"
#include "post_inc.h"

enum { IconSourceSize = 128, IconMaxSize = 120, IconSamples = 4, IconStyleCount = 4, NoIconBackground = 256 };

static const char *const room_codes[] = {
    "TREASURE", "LAIR", "GARDEN", "TRAINING", "RESEARCH", "BRIDGE", "GUARD_POST", "WORKSHOP",
    "PRISON", "TORTURE", "BARRACKS", "TEMPLE", "GRAVEYARD", "SCAVENGER", "ALCHEMY_LAB",
    "ARENA", "BEAST_DEN", "SPIRIT_CHAMBER", "TAVERN", "ENTRANCE", "DUNGEON_HEART", "CASINO",
};
enum { RoomIconCount = sizeof(room_codes) / sizeof(room_codes[0]) };
// Door then trap codes, in the order of tools/generate_craft_icons.py.
static const char *const craft_codes[] = {
    "WOOD", "BRACED", "STEEL", "MAGIC", "SECRET", "MIDAS",
    "BOULDER", "ALARM", "POISON_GAS", "LIGHTNING", "WORD_OF_POWER", "LAVA", "TNT", "SENTRY", "BALLISTA",
    "BOMBARD", "BLADE_LOTUS", "ALCHEMINE", "RAMPART", "AUGRUM_WALL", "WELL_OF_SOULS", "SENTINEL",
    "PORTCULLIS", "GLACIAL",
    "POTION_HASTE", "POTION_HELLFIRE", "POTION_FREEZE", "POTION_WORK_A_LOT", "POTION_WISDOM_JUICE",
    "POTION_TRANSMUTATION", "POTION_SPIRIT_WORKERS", "POTION_FROST_WEAVER", "POTION_THUNDERLING",
    "POTION_REANIMATION", "POTION_WORMHOLE",
};
// Spell codes, in the order of tools/generate_spell_icons.py.
static const char *const spell_codes[] = {
    "POWER_POSSESS", "POWER_IMP", "POWER_SIGHT", "POWER_SPEED", "POWER_OBEY", "POWER_CALL_TO_ARMS",
    "POWER_CONCEAL", "POWER_HOLD_AUDIENCE", "POWER_CAVE_IN", "POWER_HEAL_CREATURE", "POWER_LIGHTNING",
    "POWER_PROTECT", "POWER_CHICKEN", "POWER_DISEASE", "POWER_ARMAGEDDON", "POWER_DESTROY_WALLS",
    "POWER_TUNNELLER", "POWER_VISION", "POWER_SLOW", "POWER_FLIGHT", "POWER_TIME_BOMB", "POWER_REBOUND",
    "POWER_FREEZE",
    "POWER_ANNEX", "POWER_UNCLAIM", "POWER_VOLCANIC_BRIDGE", "POWER_WORKER_RALLY", "POWER_IMPASSE",
    "POWER_RECALL", "POWER_FORGE", "POWER_SHACKLE", "POWER_ENRAGE", "POWER_SHOCKWAVE", "POWER_MAGICAL_MEAT",
    "POWER_BLOOD_MONEY", "POWER_GILD", "POWER_CHILL", "POWER_CAUTERIZE",
};
// Creature instance names, in the order of tools/generate_action_icons.py.
static const char *const action_codes[] = {
    "SWING_WEAPON_SWORD", "SWING_WEAPON_FIST", "FIRE_ARROW", "FIREBALL", "FIRE_BOMB", "FREEZE", "ARMOUR",
    "LIGHTNING", "REBOUND", "HEAL", "POISON_CLOUD", "INVISIBILITY", "TELEPORT", "SPEED", "SLOW", "DRAIN",
    "FEAR", "MISSILE", "NAVIGATING_MISSILE", "FLAME_BREATH", "WIND", "LIGHT", "FLY", "SIGHT", "GRENADE",
    "HAILSTORM", "WORD_OF_POWER", "FART", "DIG", "FIRST_PERSON_DIG", "LIZARD", "CAST_SPELL_DISEASE",
    "CAST_SPELL_CHICKEN", "CAST_SPELL_TIME_BOMB", "BIRD", "SPIDERLING", "RANGED_HEAL", "RANGED_SPEED",
    "RANGED_ARMOUR", "RANGED_REBOUND", "CRIPPLE", "CLEANSE", "RANGED_CLEANSE", "CULTIST_CALL_GRIMALKIN",
    "CULTIST_CALL_SKELETONS", "CULTIST_RAISE_ZOMBIE", "CULTIST_ZOMBIE_HOST",
    "TORTURER_MELEE", "TORTURER_BRANDING_IRON", "TORTURER_SPIKE", "TORTURER_BARBED_REEL", "TORTURER_WHIP",
    "TORTURER_HERETICSFORK", "SCAVENGER_EYE_BASH", "SCAVENGER_EYE_DRAIN", "SCAVENGER_EYE_SLOW_BEAM",
    "SCAVENGER_EYE_SOLARFLARE", "SCAVENGER_EYE_NERVE_SPAWN", "SCAVENGER_EYE_POPEYE", "DK2_SALAMANDER_MELEE",
    "DK2_SALAMANDER_SPIT", "DK2_SALAMANDER_TAILWHIP", "DK2_SALAMANDER_FIREBALL",
};
// Thought-bubble emblems for GUI button sprites 50..69, in the order of tools/generate_state_icons.py.
enum { StateIconFirstSprite = 50, StateIconCount = 20 };
enum NotificationIcon {
    NotificationWarning,
    NotificationCombat,
    NotificationScroll,
    NotificationBreach,
    NotificationCreature,
    NotificationCoin,
    NotificationCompass,
    NotificationMagic,
    NotificationFlag,
    NotificationAlarm,
    NotificationFood,
    NotificationCrate,
    NotificationBlocked,
    NotificationTools,
    NotificationGenerousPayout,
    NotificationMana,
    NotificationIconCount,
};

enum {
    CraftIconCount = sizeof(craft_codes) / sizeof(craft_codes[0]),
    SpellIconCount = sizeof(spell_codes) / sizeof(spell_codes[0]),
    ActionIconCount = sizeof(action_codes) / sizeof(action_codes[0]),
    BaseIconCacheCount = RoomIconCount > CraftIconCount
        ? (RoomIconCount > SpellIconCount ? RoomIconCount : SpellIconCount)
        : (CraftIconCount > SpellIconCount ? CraftIconCount : SpellIconCount),
    IconCacheCount = BaseIconCacheCount > ActionIconCount ? BaseIconCacheCount : ActionIconCount,
};

struct IconAtlas {
    SDL_Surface *surface;
    TbBool checked;
};

struct IconCache {
    struct TbSpriteSheet *sprites[IconStyleCount][IconCacheCount];
    unsigned char palette[PALETTE_SIZE];
    int size;
    int background, active_background;
};

static struct IconAtlas tabs, rooms, crafts, spells, rituals, notifications, dialog_options, actions, states;
static struct IconCache tab_cache, room_grid_cache, room_detail_cache, craft_grid_cache, craft_detail_cache,
    spell_grid_cache, spell_detail_cache, ritual_grid_cache;
static struct IconCache banner_room_cache, room_cursor_cache, craft_cursor_cache, activity_cache;
static struct IconCache notification_cache, notification_room_cache, notification_craft_cache, notification_spell_cache, casino_payout_cache;
static struct IconCache dialog_options_cache;
static struct IconCache action_caches[CreatureActionIcon_Count], state_cache, resource_caches[SidebarResource_Count];

static void clear_icon_cache(struct IconCache *cache)
{
    for (int style = 0; style < IconStyleCount; style++)
        for (int icon = 0; icon < IconCacheCount; icon++)
            free_spritesheet(&cache->sprites[style][icon]);
    cache->size = 0;
}

void free_sidebar_tab_icons(void)
{
    clear_icon_cache(&tab_cache);
    clear_icon_cache(&room_grid_cache);
    clear_icon_cache(&room_detail_cache);
    clear_icon_cache(&craft_grid_cache);
    clear_icon_cache(&craft_detail_cache);
    clear_icon_cache(&spell_grid_cache);
    clear_icon_cache(&spell_detail_cache);
    clear_icon_cache(&ritual_grid_cache);
    clear_icon_cache(&banner_room_cache);
    clear_icon_cache(&room_cursor_cache);
    clear_icon_cache(&craft_cursor_cache);
    clear_icon_cache(&activity_cache);
    clear_icon_cache(&notification_cache);
    clear_icon_cache(&notification_room_cache);
    clear_icon_cache(&notification_craft_cache);
    clear_icon_cache(&notification_spell_cache);
    clear_icon_cache(&casino_payout_cache);
    clear_icon_cache(&dialog_options_cache);
    for (int use = 0; use < CreatureActionIcon_Count; use++)
        clear_icon_cache(&action_caches[use]);
    clear_icon_cache(&state_cache);
    for (int resource = 0; resource < SidebarResource_Count; resource++)
        clear_icon_cache(&resource_caches[resource]);
    SDL_DestroySurface(tabs.surface);
    SDL_DestroySurface(rooms.surface);
    SDL_DestroySurface(crafts.surface);
    SDL_DestroySurface(spells.surface);
    SDL_DestroySurface(rituals.surface);
    SDL_DestroySurface(notifications.surface);
    SDL_DestroySurface(dialog_options.surface);
    tabs = (struct IconAtlas){0};
    rooms = (struct IconAtlas){0};
    crafts = (struct IconAtlas){0};
    spells = (struct IconAtlas){0};
    rituals = (struct IconAtlas){0};
    notifications = (struct IconAtlas){0};
    dialog_options = (struct IconAtlas){0};
    SDL_DestroySurface(actions.surface);
    SDL_DestroySurface(states.surface);
    actions = (struct IconAtlas){0};
    states = (struct IconAtlas){0};
}

static SDL_Surface *load_icon_atlas(struct IconAtlas *atlas, const char *name, int count)
{
    if (!atlas->checked)
    {
        atlas->checked = true;
        const char *file = prepare_file_path(FGrp_FxData, name);
        SDL_Surface *image = IMG_Load(file);
        if (image != NULL)
        {
            if (image->h == IconSourceSize && (image->w == count * IconSourceSize
                || (atlas == &tabs && image->w == SidebarTab_Rituals * IconSourceSize)))
                atlas->surface = SDL_ConvertSurface(image, SDL_PIXELFORMAT_RGBA32);
            else
                WARNLOG("Invalid sidebar icon dimensions: %s", file);
            SDL_DestroySurface(image);
        }
    }
    return atlas->surface;
}

static int sample_icon(const SDL_Surface *atlas, int icon, int x, int y, int size, int opacity,
    const unsigned char *palette, int backdrop)
{
    // Integrate the coverage at the displayed size before converting to the game palette.
    enum { Denominator = IconSamples * IconSamples * 255 * 255 };
    int weight = 0;
    int sum[3] = {0};
    const int divisor = 2 * IconSamples * size;
    for (int sample_y = 0; sample_y < IconSamples; sample_y++)
    {
        const int source_y = ((2 * (y * IconSamples + sample_y) + 1) * IconSourceSize) / divisor;
        const unsigned char *row = (const unsigned char *)atlas->pixels + source_y * atlas->pitch
            + icon * IconSourceSize * 4;
        for (int sample_x = 0; sample_x < IconSamples; sample_x++)
        {
            const int source_x = ((2 * (x * IconSamples + sample_x) + 1) * IconSourceSize) / divisor;
            const unsigned char *pixel = row + source_x * 4;
            // Transparent icons keep their silhouette when dimmed; the colour is darkened below instead.
            const int alpha = pixel[3] * (backdrop == NoIconBackground ? 255 : opacity);
            weight += alpha;
            for (int channel = 0; channel < 3; channel++)
                sum[channel] += pixel[channel] * alpha;
        }
    }
    if (weight == 0 || (backdrop == NoIconBackground && weight < Denominator / 2))
        return backdrop;
    for (int channel = 0; channel < 3; channel++)
    {
        int rgb;
        if (backdrop == NoIconBackground)
        {
            // Dim towards warm brown: darkening towards black lands on violet in the game palette.
            static const int warm[3] = {70, 48, 30};
            rgb = (sum[channel] + weight / 2) / weight;
            rgb = (rgb * (opacity + 255) / 2 + warm[channel] * (255 - opacity) / 2) / 255;
        }
        else
        {
            const int ground = RendererPaletteChannel8(palette[backdrop * 3 + channel]);
            rgb = (sum[channel] + ground * (Denominator - weight) + Denominator / 2) / Denominator;
        }
        sum[channel] = (rgb * 63 + 127) / 255;
    }
    return LbPaletteFindColour(palette, sum[0], sum[1], sum[2]);
}

static TbBool add_icon(struct TbSpriteSheet *sheet, const SDL_Surface *atlas, int icon, int size,
    int opacity, const unsigned char *palette, int backdrop, TbBool cursor)
{
    unsigned char runs[IconMaxSize * (2 * IconMaxSize + 1)];
    int length = 0;
    const int inset = cursor ? size / 4 : 0;
    const int tip = size / 3;
    const TbPixel pointer_face = cursor ? LbPaletteFindColour(palette, 62, 55, 40) : 0;
    const TbPixel pointer_edge = cursor ? LbPaletteFindColour(palette, 24, 14, 8) : 0;
    for (int y = 0; y < size; y++)
    {
        int row[IconMaxSize];
        for (int x = 0; x < size; x++)
        {
            row[x] = x >= inset && y >= inset
                ? sample_icon(atlas, icon, x - inset, y - inset, size - inset, opacity, palette, backdrop)
                : backdrop;
            if (cursor && x >= 1 && y >= 1)
            {
                const int diagonal = x + y;
                const int width = abs(x - y);
                if (diagonal <= tip || (diagonal <= tip + 8 && width <= 3))
                    row[x] = x > 1 && y > 1 && (diagonal < tip - 2 || (diagonal < tip + 6 && width <= 1))
                        ? pointer_face : pointer_edge;
            }
        }
        for (int x = 0; x < size;)
        {
            const int start = x;
            const TbBool visible = row[x] != backdrop;
            do {
                x++;
            } while (x < size && (row[x] != backdrop) == visible);
            const int count = x - start;
            runs[length++] = (unsigned char)(visible ? count : -count);
            if (visible)
            {
                for (int src = start; src < x; ++src)
                    runs[length++] = (TbPixel)row[src];
            }
        }
        runs[length++] = 0;
    }
    return add_sprite(sheet, size, size, length, runs);
}

static const struct TbSprite *cached_icon(struct IconCache *cache, const SDL_Surface *atlas,
    int icon, int style, int size, int opacity, TbBool active, int background, int active_background, TbBool cursor)
{
    const unsigned char *palette = RendererGetActivePalette();
    if (palette == NULL || size <= 0 || atlas == NULL || icon < 0 || icon >= atlas->w / IconSourceSize)
        return NULL;
    size = min(size, IconMaxSize);
    if (size != cache->size || background != cache->background || active_background != cache->active_background
        || memcmp(palette, cache->palette, sizeof(cache->palette)) != 0)
    {
        if (cursor && cache->size != 0)
            LbMouseChangeSpriteAndHotspot(NULL, 0, 0);
        clear_icon_cache(cache);
        cache->size = size;
        cache->background = background;
        cache->active_background = active_background;
        memcpy(cache->palette, palette, sizeof(cache->palette));
    }
    // Each generated variant has a stable sprite address when other variants are added.
    struct TbSpriteSheet **sheet = &cache->sprites[style][icon];
    if (*sheet == NULL)
    {
        *sheet = create_spritesheet();
        if (*sheet != NULL && !add_icon(*sheet, atlas, icon, size, opacity, palette,
            active ? active_background : background, cursor))
            free_spritesheet(sheet);
    }
    return get_sprite(*sheet, 0);
}

const struct TbSprite *sidebar_tab_icon(enum SidebarTabIcon icon, enum SidebarTabState state,
    int size, TbPixel background, TbPixel active_background)
{
    static const int opacity[] = {224, 255, 123};
    if ((unsigned int)icon >= SidebarTab_Count || (unsigned int)state >= sizeof(opacity) / sizeof(opacity[0]))
        return NULL;
    return cached_icon(&tab_cache, load_icon_atlas(&tabs, "sidebar-tabs.png", SidebarTab_Count),
        icon, state, size, opacity[state], state == SidebarTab_Active, background, active_background, false);
}

const struct TbSprite *dialog_option_icon(enum DialogOptionIcon icon, int size)
{
    return cached_icon(&dialog_options_cache, load_icon_atlas(&dialog_options, "dialog-options.png", DialogOption_Count),
        icon, 0, size, 255, false, NoIconBackground, NoIconBackground, false);
}

const struct TbSprite *sidebar_ritual_icon(int ritual, int size, TbBool selected, TbBool dimmed,
    TbPixel background, TbPixel active_background)
{
    if (ritual <= Ritual_None || ritual >= Ritual_Count)
        return NULL;
    return cached_icon(&ritual_grid_cache, load_icon_atlas(&rituals, "sidebar-rituals.png", Ritual_Count - 1),
        ritual - 1, selected + 2 * dimmed, size, dimmed ? 118 : 255, selected, background, active_background, false);
}

static int icon_index(const char *code, const char *const *codes, int count)
{
    for (int index = 0; index < count; ++index)
    {
        if (strcmp(codes[index], code) == 0)
            return index;
    }
    return -1;
}

static const struct TbSprite *room_icon(struct IconCache *cache, const char *code, int size, TbBool selected,
    TbBool dimmed, int background, int active_background, TbBool cursor)
{
    return cached_icon(cache, load_icon_atlas(&rooms, "sidebar-rooms.png", RoomIconCount),
        icon_index(code, room_codes, RoomIconCount), selected + 2 * dimmed, size,
        dimmed ? 118 : 255, selected, background, active_background, cursor);
}

static const struct TbSprite *craft_icon(struct IconCache *cache, const char *code, int size, TbBool selected,
    TbBool dimmed, int background, int active_background, TbBool cursor)
{
    return cached_icon(cache, load_icon_atlas(&crafts, "sidebar-craft.png", CraftIconCount),
        icon_index(code, craft_codes, CraftIconCount), selected + 2 * dimmed, size,
        dimmed ? 118 : 255, selected, background, active_background, cursor);
}

static const struct TbSprite *spell_icon(struct IconCache *cache, const char *code, int size, TbBool selected,
    TbBool dimmed, TbPixel background, TbPixel active_background)
{
    return cached_icon(cache, load_icon_atlas(&spells, "sidebar-spells.png", SpellIconCount),
        icon_index(code, spell_codes, SpellIconCount), selected + 2 * dimmed, size,
        dimmed ? 118 : 255, selected, background, active_background, false);
}

const struct TbSprite *sidebar_room_icon(const char *room_code, int size, TbBool detail,
    TbBool selected, TbBool dimmed, TbPixel background, TbPixel active_background)
{
    return room_icon(detail ? &room_detail_cache : &room_grid_cache, room_code,
        size, selected, dimmed, background, active_background, false);
}

const struct TbSprite *sidebar_craft_icon(const char *code, int size, TbBool detail,
    TbBool selected, TbBool dimmed, TbPixel background, TbPixel active_background)
{
    return craft_icon(detail ? &craft_detail_cache : &craft_grid_cache, code,
        size, selected, dimmed, background, active_background, false);
}

const struct TbSprite *sidebar_spell_icon(const char *code, int size, TbBool detail,
    TbBool selected, TbBool dimmed, TbPixel background, TbPixel active_background)
{
    return spell_icon(detail ? &spell_detail_cache : &spell_grid_cache, code,
        size, selected, dimmed, background, active_background);
}

const struct TbSprite *creature_action_icon(const char *instance_code, enum CreatureActionIconUse use,
    int size, TbBool dimmed)
{
    if (instance_code == NULL || (unsigned int)use >= CreatureActionIcon_Count)
        return NULL;
    return cached_icon(&action_caches[use], load_icon_atlas(&actions, "sidebar-actions.png", ActionIconCount),
        icon_index(instance_code, action_codes, ActionIconCount), dimmed ? 2 : 0, size, dimmed ? 118 : 255,
        false, NoIconBackground, NoIconBackground, false);
}

const struct TbSprite *creature_state_icon(int button_sprite_idx)
{
    const int icon = button_sprite_idx - StateIconFirstSprite;
    if (icon < 0 || icon >= StateIconCount)
        return NULL;
    return cached_icon(&state_cache, load_icon_atlas(&states, "creature-states.png", StateIconCount),
        icon, 0, 56, 255, false, NoIconBackground, NoIconBackground, false);
}

const struct TbSprite *room_banner_icon(RoomKind room)
{
    return room_icon(&banner_room_cache, room_code_name(room), 56, false, false, NoIconBackground, NoIconBackground, false);
}

const struct TbSprite *room_cursor_icon(RoomKind room, int size)
{
    return room_icon(&room_cursor_cache, room_code_name(room), size, false, false, NoIconBackground, NoIconBackground, true);
}

const struct TbSprite *craft_cursor_icon(const char *code, int size)
{
    return craft_icon(&craft_cursor_cache, code, size, false, false, NoIconBackground, NoIconBackground, true);
}

const struct TbSprite *sidebar_activity_icon(enum SidebarActivityIcon activity, int size, TbBool selected,
    TbPixel background, TbPixel active_background)
{
    static const enum NotificationIcon symbols[] = {NotificationCompass, NotificationTools, NotificationCombat};
    if ((unsigned int)activity >= sizeof(symbols) / sizeof(symbols[0]))
        return NULL;
    return cached_icon(&activity_cache, load_icon_atlas(&notifications, "sidebar-notifications.png", NotificationIconCount),
        symbols[activity], selected, size, 255, selected, background, active_background, false);
}

const struct TbSprite *sidebar_resource_icon(enum SidebarResourceIcon resource, int size)
{
    // Gold shows the payday coin; mana has its own crystal.
    static const enum NotificationIcon symbols[] = {NotificationCoin, NotificationMana};
    if ((unsigned int)resource >= SidebarResource_Count)
        return NULL;
    return cached_icon(&resource_caches[resource], load_icon_atlas(&notifications, "sidebar-notifications.png", NotificationIconCount),
        symbols[resource], 0, size, 255, false, NoIconBackground, NoIconBackground, false);
}

TbBool sidebar_draw_resource_icon_rgb(enum SidebarResourceIcon resource, int x, int y, int size)
{
    // Palette sprites cannot show the mana blue (the game palette has no blues), so draw true-colour rows.
    static const enum NotificationIcon symbols[] = {NotificationCoin, NotificationMana};
    const SDL_Surface *atlas = load_icon_atlas(&notifications, "sidebar-notifications.png", NotificationIconCount);
    if ((unsigned int)resource >= SidebarResource_Count || atlas == NULL || size <= 0 || size > IconMaxSize)
        return false;
    const int icon = symbols[resource];
    for (int py = 0; py < size; py++)
    {
        int run_start = -1;
        uint32_t run_rgb = 0;
        for (int px = 0; px <= size; px++)
        {
            int alpha = 0;
            uint32_t rgb = 0;
            if (px < size)
            {
                // Average the source block covered by this display pixel.
                const int x0 = px * IconSourceSize / size, x1 = max(x0 + 1, (px + 1) * IconSourceSize / size);
                const int y0 = py * IconSourceSize / size, y1 = max(y0 + 1, (py + 1) * IconSourceSize / size);
                int sum[3] = {0}, weight = 0, count = 0;
                for (int sy = y0; sy < y1; sy++)
                {
                    const unsigned char *row = (const unsigned char *)atlas->pixels + sy * atlas->pitch + icon * IconSourceSize * 4;
                    for (int sx = x0; sx < x1; sx++)
                    {
                        const unsigned char *pixel = row + sx * 4;
                        for (int c = 0; c < 3; c++)
                            sum[c] += pixel[c] * pixel[3];
                        weight += pixel[3];
                        count++;
                    }
                }
                alpha = weight / count;
                if (alpha >= 128)
                    rgb = ((uint32_t)(sum[0] / weight) << 16) | ((uint32_t)(sum[1] / weight) << 8) | (uint32_t)(sum[2] / weight);
            }
            const TbBool same = run_start >= 0 && alpha >= 128 && rgb == run_rgb;
            if (run_start >= 0 && !same)
            {
                UIRenderer_SubmitSolidBoxRGB(x + run_start, y + py, px - run_start, 1, run_rgb);
                run_start = -1;
            }
            if (alpha >= 128 && run_start < 0)
            {
                run_start = px;
                run_rgb = rgb;
            }
        }
    }
    return true;
}

const struct TbSprite *casino_payout_icon(TbBool house_edge)
{
    return cached_icon(&casino_payout_cache, load_icon_atlas(&notifications, "sidebar-notifications.png", NotificationIconCount),
        house_edge ? NotificationCoin : NotificationGenerousPayout, 0, 56, 255, false, NoIconBackground, NoIconBackground, false);
}

const struct TbSprite *sidebar_notification_icon(const struct Event *event, int size, TbBool selected,
    TbPixel background, TbPixel active_background)
{
    if (event->kind >= EVENT_KIND_COUNT || event->kind == EvKind_Nothing || event->icon_idx >= 0)
        return NULL;

    const struct TbSprite *sprite = NULL;
    switch (event->kind)
    {
    case EvKind_NewRoomResrch:
        sprite = room_icon(&notification_room_cache, room_code_name(event->target), size, selected,
            false, background, active_background, false);
        break;
    case EvKind_NewSpellResrch:
        sprite = spell_icon(&notification_spell_cache, power_code_name(event->target), size, selected,
            false, background, active_background);
        break;
    case EvKind_NewTrap:
        sprite = craft_icon(&notification_craft_cache, trap_code_name(event->target), size, selected,
            false, background, active_background, false);
        break;
    case EvKind_NewDoor:
        sprite = craft_icon(&notification_craft_cache, door_code_name(event->target), size, selected,
            false, background, active_background, false);
        break;
    case EvKind_HeartAttacked:
        sprite = room_icon(&notification_room_cache, "DUNGEON_HEART", size, selected, false,
            background, active_background, false);
        break;
    default:
        break;
    }
    if (sprite != NULL)
        return sprite;

    static const enum NotificationIcon event_icons[EVENT_KIND_COUNT] = {
        [EvKind_EnemyFight] = NotificationCombat,
        [EvKind_FriendlyFight] = NotificationCombat,
        [EvKind_Objective] = NotificationScroll,
        [EvKind_Breach] = NotificationBreach,
        [EvKind_NewRoomResrch] = NotificationFlag,
        [EvKind_NewCreature] = NotificationCreature,
        [EvKind_NewSpellResrch] = NotificationMagic,
        [EvKind_NewTrap] = NotificationCrate,
        [EvKind_NewDoor] = NotificationCrate,
        [EvKind_CreatrScavenged] = NotificationCreature,
        [EvKind_TreasureRoomFull] = NotificationCoin,
        [EvKind_CreaturePayday] = NotificationCoin,
        [EvKind_AreaDiscovered] = NotificationCompass,
        [EvKind_SpellPickedUp] = NotificationMagic,
        [EvKind_RoomTakenOver] = NotificationFlag,
        [EvKind_CreatrIsAnnoyed] = NotificationCreature,
        [EvKind_NoMoreLivingSet] = NotificationBlocked,
        [EvKind_AlarmTriggered] = NotificationAlarm,
        [EvKind_RoomUnderAttack] = NotificationCombat,
        [EvKind_NeedTreasureRoom] = NotificationCoin,
        [EvKind_Information] = NotificationScroll,
        [EvKind_RoomLost] = NotificationBreach,
        [EvKind_CreatrHungry] = NotificationFood,
        [EvKind_TrapCrateFound] = NotificationCrate,
        [EvKind_DoorCrateFound] = NotificationCrate,
        [EvKind_DnSpecialFound] = NotificationCrate,
        [EvKind_QuickInformation] = NotificationScroll,
        [EvKind_WorkRoomUnreachable] = NotificationBlocked,
        [EvKind_StorageRoomUnreachable] = NotificationBlocked,
        [EvKind_PrisonerStarving] = NotificationFood,
        [EvKind_TorturedHurt] = NotificationCombat,
        [EvKind_EnemyDoor] = NotificationBlocked,
        [EvKind_SecretDoorDiscovered] = NotificationCompass,
        [EvKind_SecretDoorSpotted] = NotificationCompass,
    };
    return cached_icon(&notification_cache, load_icon_atlas(&notifications, "sidebar-notifications.png", NotificationIconCount),
        event_icons[event->kind], selected, size, 255, selected, background, active_background, false);
}
