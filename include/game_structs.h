/*
 * game_structs.h - record layouts of L.E.D. Wars (LED.exe, 1997), recovered by
 * static analysis. Names are ours; the layouts are what the program and its
 * data files use.
 *
 * All records are packed to 2 bytes and little-endian. Unit, building, map cell,
 * overlay and unit extra records are stored in the .MAP and static\*.000 files
 * byte for byte, including the stale 32-bit pointers, so those pointers are kept
 * here as ptr32_t and must be replaced by real pointers after loading.
 *
 * Unknown areas are padding named unk_<offset>. "?" marks an uncertain meaning.
 */
#ifndef LEDWARS_GAME_STRUCTS_H
#define LEDWARS_GAME_STRUCTS_H

#include <stddef.h>
#include <stdint.h>

typedef uint32_t ptr32_t; /* a pointer in the original 32-bit image */

/* ------------------------------------------------------------------ limits */
enum {
    LED_MAX_PLAYERS       = 8,
    LED_RESOURCES         = 5,
    LED_TILE_SIZE         = 32,
    LED_UNIT_TYPES        = 25, /* in the shipped static\unit.000 */
    LED_BUILDING_TYPES    = 28, /* in the shipped static\building.000 */
    LED_ORDER_QUEUE_SIZE  = 128,
    LED_GROUPS_PER_PLAYER = 8,
    LED_AI_SECTORS        = 8   /* the AI divides the map into 8 x 8 sectors */
};

enum LedResource { RES_LED = 0, RES_POWER = 1, RES_SEEDS = 2, RES_OIL = 3, RES_FREE = 4 };

enum LedController {
    CONTROLLER_LOCAL = 0, CONTROLLER_COMPUTER = 1,
    CONTROLLER_REMOTE = 2, CONTROLLER_NONE = 3
};

enum LedUnitType {
    UNIT_LIGHT_TANK = 0, UNIT_HEAVY_TANK, UNIT_PARATROOPER, UNIT_ROCKET_LAUNCHER,
    UNIT_SEEDER, UNIT_HARVESTER, UNIT_JEEP, UNIT_TRANSPORT, UNIT_F34, UNIT_X23,
    UNIT_CHOPPER, UNIT_LED_MAN, UNIT_SABOTAGE, UNIT_AIR_TRANSPORT, UNIT_HOVER,
    UNIT_OIL_TRANSPORT, UNIT_INFANTRY, UNIT_DESTROYER, UNIT_CRUISER,
    UNIT_ROCKET_TROOPERS, UNIT_CONSTRUCTOR, UNIT_DISINTEGRATOR, UNIT_CANNON_TOWER,
    UNIT_SSSAM, UNIT_COUGAR
};

enum LedBuildingType {
    BLD_OIL_REFINERY = 0, BLD_QUANTUM_PLANT, BLD_STORAGE, BLD_RADAR, BLD_REFINERY,
    BLD_BARRACKS, BLD_VEHICLE_FACTORY, BLD_ADV_VEHICLE_FACTORY, BLD_RESEARCH_CENTRE,
    BLD_ADV_BARRACKS, BLD_SEED_FACTORY, BLD_SHIP_YARD, BLD_ROCKET_TOWER,
    BLD_OIL_PLATFORM, BLD_AIRPORT, BLD_OIL_DRILL, BLD_CANNON_TURRET,
    BLD_MORPH_CENTRE, BLD_REPAIR_CENTRE,
    BLD_CIVILIAN_FIRST = 19, BLD_LEDUS_LOGO = 23, BLD_CIVILIAN_LAST = 27
};

/* Unit.command */
enum LedUnitCommand {
    CMD_IDLE = 0, CMD_ATTACK_UNIT = 2, CMD_BUILD = 3, CMD_HARVEST = 4, CMD_SEED = 5,
    CMD_SEEDER_HOME = 6, CMD_HARVESTER_HOME = 7, CMD_WAIT_FOR_PASSENGERS = 8,
    CMD_UNLOAD = 9, CMD_BOARD_TRANSPORT = 10, CMD_ATTACK_BUILDING = 11,
    CMD_REPAIR = 12, CMD_SABOTAGE = 13, CMD_FOLLOW = 14, CMD_REFUEL = 16
};

/* Unit.flags at 0x210 */
enum LedUnitFlag {
    UF_AIR = 0x01, UF_SEA = 0x02, UF_SEEDER = 0x04, UF_HARVESTER = 0x08,
    UF_TRANSPORTER = 0x10, UF_SABOTEUR = 0x20, UF_AI_ATTACKER = 0x40,
    UF_STANCE_ACTIVE = 0x80 /* set by order 0xe3 ("Active" / "Sentry") */
};

/* Unit.anim_flags at 0x21c */
enum LedUnitAnimFlag { UAF_ANIMATING = 0x01, UAF_DEAD = 0x02, UAF_MIRRORED = 0x04 };

/* Building.flags at 0x0c8 */
enum LedBuildingFlag {
    BF_ANIM_LOOP = 0x01, BF_DESTROYED = 0x02, BF_NEAR_SEA = 0x04, BF_UNKNOWN_08 = 0x08,
    BF_LOW_POWER = 0x10, BF_POWERED = 0x20, BF_REPAIRS_UNITS = 0x40,
    BF_BECOMES_UNIT = 0x80
};

enum LedBuildingState {
    BS_CONSTRUCTION = 0, BS_PRODUCTION = 1, BS_PRODUCTION_READY = 2, BS_NORMAL = 3,
    BS_ATTACKING = 4
};

/* AreaCell.flags. Movement masks used by the program: land 0x31, sea 0x32,
 * air 0x40, landing aircraft 0x34, building site 0xb1 (0xb0 when near the sea). */
enum LedAreaFlag {
    AF_BLOCKS_GROUND = 0x01, AF_BLOCKS_SEA = 0x02, AF_BLOCKS_AIR = 0x04,
    AF_BUILDING_08 = 0x08, AF_BUILDING = 0x10, AF_UNIT = 0x20, AF_AIRCRAFT = 0x40,
    AF_HARVESTABLE = 0x80,
    AF_MAP_BORDER = 0x47 /* value written round the edge */
};

/* Order.type */
enum LedOrderType {
    ORDER_MOVE = 0xc8, ORDER_ATTACK_UNIT = 0xc9, ORDER_BUILD = 0xca,
    ORDER_PRODUCE_UNIT = 0xcb, ORDER_HARVEST = 0xcc, ORDER_SEED = 0xcd,
    ORDER_SEEDER_HOME = 0xce, ORDER_HARVESTER_HOME = 0xcf, ORDER_ENTER_TRANSPORT = 0xd1,
    ORDER_UNLOAD = 0xd2, ORDER_ATTACK_BUILDING = 0xd3, ORDER_BOX_SELECT = 0xd4,
    ORDER_DESELECT_ALL = 0xd5, ORDER_REPAIR = 0xd6, ORDER_CHAT_CHAR = 0xd7,
    ORDER_SABOTAGE = 0xd8, ORDER_GAME_SPEED = 0xd9, ORDER_SELL_BUILDING = 0xda,
    ORDER_CANCEL_PRODUCTION = 0xdb, ORDER_CANCEL_CONSTRUCTION = 0xdc,
    ORDER_TOGGLE_SELECT = 0xdd, ORDER_TOGGLE_ALLIANCE = 0xdf, ORDER_FOLLOW = 0xe0,
    ORDER_LOCK_GROUP = 0xe1, ORDER_ACTIVATE_GROUP = 0xe2, ORDER_STANCE = 0xe3,
    ORDER_PAUSE = 0xe4
};

#pragma pack(push, 2)

/* ------------------------------------------------------- unit extra, 0x4c */
typedef struct UnitExtra {
    int16_t seeds;           /* 0x00 seeds on board, new units 50, limit 200 */
    int16_t harvest;         /* 0x02 LED on board, limit 850 (0x352) */
    int16_t last_work_cell;  /* 0x04 cell to return to after unloading or refuelling */
    int16_t home_building;   /* 0x06 index of the home building, -1 none */
    int16_t home_type;       /* 0x08 building type to look for when it is gone */
    int16_t passenger_count; /* 0x0a */
    ptr32_t passengers;      /* 0x0c int16 unit indices */
    int16_t off_map;         /* 0x10 0 on the map, -1 in a transport, >0 ticks left */
    int16_t avenge_unit;     /* 0x12 ? unit to go after when idle, -1 none */
    int16_t chasing;         /* 0x14 1 while moving towards a target */
    int16_t voice_group;     /* 0x16 */
    ptr32_t smoke_effect;    /* 0x18 attached Effect, cleared when loaded */
    int16_t mode;            /* 0x1c ? shown as "Md" in the debug text */
    int16_t death_effect;    /* 0x1e */
    int16_t kills;           /* 0x20 */
    int16_t experience;      /* 0x22 derived from kills */
    int16_t ally_mask;       /* 0x24 bit per player */
    int16_t serial;          /* 0x26 unique number, protects group lists */
    int16_t fuel;            /* 0x28 aircraft */
    int16_t fuel_max;        /* 0x2a */
    int16_t unk_2c;          /* 0x2c */
    int16_t loyalty;         /* 0x2e 100 by default; propaganda lowers it */
    uint8_t unk_30[0x1c];    /* 0x30 */
} UnitExtra;

/* ------------------------------------------- unit and unit type, 0x266 */
typedef struct Unit {
    char    name[16];         /* 0x000 */
    int16_t sight;            /* 0x010 cells */
    int16_t target_building;  /* 0x012 index, -1 none */
    int16_t weight;           /* 0x014 space taken in a transport; >11 crushes LED */
    int16_t capacity;         /* 0x016 transport space */
    int16_t dest_cell;        /* 0x018 move waiting for a path, -1 none */
    int16_t final_cell;       /* 0x01a where the unit was sent */
    ptr32_t extra;            /* 0x01c UnitExtra */
    int16_t size;             /* 0x020 picture size in tiles */
    /* 0x022 image numbers [layer][animation][variant][direction], -1 none.
     * layer 0 body, 1 turret; animation 0 move, 1 fire, 2 work, 3 stand.
     * The shipped files fill variant 0 only. Directions 5-7 mirror 1-3. */
    int16_t images[2][4][4][5];
    uint8_t unk_162[0x70];    /* 0x162 */
    int16_t anim;             /* 0x1d2 current animation */
    int16_t dir_image[2];     /* 0x1d4 direction column per layer */
    int16_t step_ticks;       /* 0x1d8 ticks left in the current cell move or shot */
    int16_t icon;             /* 0x1da image of the build button */
    int16_t cost[LED_RESOURCES]; /* 0x1dc */
    int16_t strength;         /* 0x1e6 */
    int16_t max_strength;     /* 0x1e8 */
    int16_t fire_power;       /* 0x1ea */
    int16_t attack_range;     /* 0x1ec cells */
    int16_t attack_type;      /* 0x1ee weapon kind, see Projectile.weapon */
    int16_t armour;           /* 0x1f0 */
    ptr32_t attackable;       /* 0x1f2 int16 unit types this unit can hit */
    int16_t attackable_count; /* 0x1f6 */
    int16_t speed;            /* 0x1f8 pixels per tick */
    ptr32_t buildable;        /* 0x1fa int16 building types this unit can build */
    int16_t buildable_count;  /* 0x1fe */
    int16_t command;          /* 0x200 LedUnitCommand */
    int16_t arg[7];           /* 0x202 target index, or x, y and building type */
    uint8_t flags;            /* 0x210 LedUnitFlag */
    uint8_t unk_211;          /* 0x211 */
    int16_t player;           /* 0x212 */
    int16_t frame_count[2];   /* 0x214 per layer */
    int16_t frame[2];         /* 0x218 per layer */
    uint8_t anim_flags[2];    /* 0x21c per layer, LedUnitAnimFlag */
    uint8_t unk_21e[2];       /* 0x21e */
    int16_t image_variant;    /* 0x220 third index of images */
    int16_t x;                /* 0x222 pixels */
    int16_t y;                /* 0x224 pixels */
    int16_t dx;               /* 0x226 pixels per tick */
    int16_t dy;               /* 0x228 */
    int16_t shown_dir[2];     /* 0x22a direction now shown, per layer, 0-7 */
    int16_t wanted_dir[2];    /* 0x22e direction to turn to, per layer */
    int16_t index;            /* 0x232 own index in the unit array */
    int16_t wait_ticks;       /* 0x234 */
    int16_t selected_by;      /* 0x236 bit per player */
    int16_t next_x;           /* 0x238 position at the end of the move */
    int16_t next_y;           /* 0x23a */
    int16_t reload_time;      /* 0x23c "fire speed" */
    int16_t unk_23e;          /* 0x23e */
    int16_t reload_left;      /* 0x240 */
    int16_t path_retries;     /* 0x242 -1 = none yet */
    int16_t path_length;      /* 0x244 */
    int16_t unk_246;          /* 0x246 */
    int16_t target_unit;      /* 0x248 index, -1 none */
    int16_t path_pos;         /* 0x24a */
    ptr32_t path;             /* 0x24c uint16 cell numbers */
    int16_t in_drag_box;      /* 0x250 */
    int16_t path_goal;        /* 0x252 cell */
    int16_t unk_254[5];       /* 0x254 all -1 by default */
    int16_t altitude;         /* 0x25e 0 on the ground, 0x40 flying */
    int16_t skip_idle;        /* 0x260 ? cleared when the unit may look for work */
    int16_t footprint;        /* 0x262 cells per side, 1 by default */
    int16_t type;             /* 0x264 LedUnitType */
} Unit;

/* ----------------------------------- building and building type, 0x114 */
typedef struct Building {
    char    name[32];          /* 0x000 */
    int16_t size;              /* 0x020 cells per side */
    int16_t icon;              /* 0x022 image of the build button */
    int16_t groups[5][4];      /* 0x024 tile group by [state][damage stage] */
    uint8_t unk_04c[0x14];     /* 0x04c */
    int16_t state;             /* 0x060 LedBuildingState */
    int16_t anim_delay;        /* 0x062 */
    int16_t strength;          /* 0x064 */
    int16_t max_strength;      /* 0x066 */
    int16_t production_slot;   /* 0x068 index into producible, -1 none */
    int16_t production_left;   /* 0x06a ticks */
    int16_t cost[LED_RESOURCES]; /* 0x06c */
    ptr32_t producible;        /* 0x076 int16 unit types */
    int16_t producible_count;  /* 0x07a */
    ptr32_t producible_extra;  /* 0x07c ? second list of the same length */
    int16_t production_needs[LED_RESOURCES]; /* 0x080 added to the cost of a unit */
    int16_t attack;            /* 0x08a */
    int16_t attack_range;      /* 0x08c */
    int16_t attack_type;       /* 0x08e */
    int16_t defence;           /* 0x090 */
    int16_t player;            /* 0x092 */
    ptr32_t attackable;        /* 0x094 int16 unit types */
    int16_t attackable_count;  /* 0x098 */
    int16_t generates[LED_RESOURCES];        /* 0x09a */
    int16_t generation_needs[LED_RESOURCES]; /* 0x0a4 */
    int16_t resource_modifier[LED_RESOURCES]; /* 0x0ae */
    ptr32_t unlocks_units;     /* 0x0b8 int16 unit types */
    int16_t unlocks_units_count;     /* 0x0bc */
    ptr32_t unlocks_buildings; /* 0x0be int16 building types */
    int16_t unlocks_buildings_count; /* 0x0c2 */
    int16_t x;                 /* 0x0c4 pixels */
    int16_t y;                 /* 0x0c6 pixels */
    uint8_t flags;             /* 0x0c8 LedBuildingFlag */
    uint8_t unk_0c9;           /* 0x0c9 */
    int16_t damage_stage;      /* 0x0ca */
    int16_t frame;             /* 0x0cc */
    int16_t frame_count;       /* 0x0ce */
    int16_t frame_wait;        /* 0x0d0 */
    int16_t index;             /* 0x0d2 own index in the building array */
    int16_t generation_timer[LED_RESOURCES]; /* 0x0d4 */
    int16_t type;              /* 0x0de LedBuildingType */
    int16_t ground_resource;   /* 0x0e0 resource needed under it: -1 none, 3 oil */
    int16_t running_needs[LED_RESOURCES];    /* 0x0e2 taken every tick, mostly power */
    int16_t storage[LED_RESOURCES];          /* 0x0ec capacity added */
    int16_t build_time;        /* 0x0f6 ticks */
    int16_t build_left;        /* 0x0f8 0 = finished */
    int16_t exist_function;    /* 0x0fa 1 radar, 3 propaganda resistance +100 */
    int16_t death_effect;      /* 0x0fc */
    int16_t builder_unit;      /* 0x0fe */
    int16_t production_queue;  /* 0x100 */
    uint8_t unk_102[0x12];     /* 0x102 */
} Building;

/* --------------------------------------------------------- player, 0x8e */
typedef struct Player {
    int32_t controller;        /* 0x00 LedController */
    int32_t stored[LED_RESOURCES];   /* 0x04 limited by capacity */
    int32_t produced[LED_RESOURCES]; /* 0x18 made in this tick */
    int32_t capacity[LED_RESOURCES]; /* 0x2c */
    int32_t cash[LED_RESOURCES];     /* 0x40 starting stock, not limited */
    int32_t dplay_id;          /* 0x54 */
    char    name[12];          /* 0x58 */
    ptr32_t building_available; /* 0x64 int32 per building type, 1 = can be built */
    ptr32_t unit_available;    /* 0x68 int32 per unit type, 1 = can be made */
    ptr32_t building_forbidden; /* 0x6c int32 per type, 1 = barred by the mission */
    ptr32_t unit_forbidden;    /* 0x70 int32 per type, 1 = barred by the mission */
    int16_t units_killed;      /* 0x74 */
    int16_t buildings_destroyed; /* 0x76 */
    int16_t units_built;       /* 0x78 moves with a converted unit */
    int16_t buildings_built;   /* 0x7a */
    int16_t units_lost;        /* 0x7c */
    int16_t buildings_lost;    /* 0x7e */
    int16_t led_harvested;     /* 0x80 */
    int16_t oil_refined;       /* 0x82 */
    int16_t seeds_produced;    /* 0x84 */
    int16_t influence;         /* 0x86 per mille resistance to propaganda */
    int16_t alive;             /* 0x88 recomputed every tick */
    int16_t ally_mask;         /* 0x8a bit per player */
    int16_t plays;             /* 0x8c takes part in this mission */
} Player;

/* ------------------------------------------------------------------- map */
typedef struct MapCell {       /* 0x08, stored in .MAP */
    int32_t tile;              /* 0x00 tile image, -1 none */
    uint8_t resource[4];       /* 0x04 by LedResource: [0] LED density
                                  (0 none, 0xff just seeded, else grows), [3] oil */
} MapCell;

typedef struct AreaCell {      /* 0x1a, rebuilt when a map is loaded */
    uint8_t flags;             /* 0x00 LedAreaFlag */
    uint8_t player;            /* 0x01 owner of the unit or building */
    int16_t occupant;          /* 0x02 unit or building index */
    int16_t path_cost;         /* 0x04 path search work area up to 0x19 */
    int16_t path_steps;        /* 0x06 */
    int16_t path_estimate;     /* 0x08 */
    int16_t cell_index;        /* 0x0a own cell number */
    uint8_t search_id;         /* 0x0c */
    uint8_t search_state;      /* 0x0d open, closed and front bits */
    ptr32_t parent;            /* 0x0e AreaCell */
    ptr32_t prev;              /* 0x12 open list */
    ptr32_t next;              /* 0x16 open list */
} AreaCell;

typedef struct Overlay {       /* 0x10; 0x0c in files without the 0xabcdef00 mark */
    int16_t x;                 /* 0x00 */
    int16_t y;                 /* 0x02 */
    int16_t base_cell[2];      /* 0x04 the two cells that are blocked */
    int32_t image;             /* 0x08 recomputed from kind when loaded */
    int32_t kind;              /* 0x0c 0-3; absent in the old form, then index % 4 */
} Overlay;

typedef struct ScorchMark {    /* 0x08 */
    int16_t x;                 /* 0x00 pixels */
    int16_t y;                 /* 0x02 */
    int32_t image;             /* 0x04 */
} ScorchMark;

/* --------------------------------------------------------- orders, 0x14 */
typedef struct Order {
    int32_t  type;             /* 0x00 LedOrderType */
    int32_t  tick;             /* 0x04 */
    uint16_t arg1;             /* 0x08 */
    uint16_t arg2;             /* 0x0a 0xffff: arg1 is one unit, else all selected */
    uint16_t player;           /* 0x0c */
    uint16_t arg3;             /* 0x0e */
    int32_t  sequence;         /* 0x10 */
} Order;

/* ---------------------------------------------------- projectiles, 0x26 */
typedef struct Projectile {
    int16_t x0, y0;            /* 0x00 start, pixels */
    int16_t x1, y1;            /* 0x04 end, pixels */
    int16_t z0, z1;            /* 0x08 heights */
    int16_t speed;             /* 0x0c ? 0x10 for straight shots */
    int16_t weapon;            /* 0x0e copy of the attack type */
    int16_t damage;            /* 0x10 */
    uint8_t flags;             /* 0x12 1 free slot, 2 uses path3 */
    uint8_t unk_13;            /* 0x13 */
    ptr32_t path2;             /* 0x14 int16 x,y points; buffer is reused */
    ptr32_t path3;             /* 0x18 int16 x,y,z points; freed with the slot */
    int16_t path_length;       /* 0x1c */
    int16_t path_pos;          /* 0x1e */
    int16_t player;            /* 0x20 */
    int16_t shooter;           /* 0x22 unit index, -1 when it is gone */
    int16_t unk_24;            /* 0x24 -1 at start */
} Projectile;

/* ----------------------------------------------------- pictures, 0x28 */
typedef struct Image {
    int32_t width;             /* 0x00 */
    int32_t height;            /* 0x04 */
    int32_t data_size;         /* 0x08 */
    int32_t ref_count;         /* 0x0c */
    ptr32_t pixels;            /* 0x10 first int32 is 0 for the span format */
    int16_t file;              /* 0x14 picture file: 0, 1, or 2 for ground tiles */
    int16_t number;            /* 0x16 number inside that file */
    int32_t left, top;         /* 0x18 bounds of the visible pixels */
    int32_t right, bottom;     /* 0x20 */
} Image;

/* --------------------------------------------------------- effects, 0x54 */
typedef struct Effect {
    int32_t x, y, z;           /* 0x00 */
    int32_t animation;         /* 0x0c */
    int32_t unk_10;            /* 0x10 1 at start */
    int32_t unk_14;            /* 0x14 */
    int32_t frame_count;       /* 0x18 */
    int32_t unk_1c[5];         /* 0x1c */
    int32_t frame;             /* 0x30 */
    int32_t dead;              /* 0x34 */
    int32_t start_delay;       /* 0x38 ticks */
    int32_t mirrored;          /* 0x3c */
    int32_t unk_40;            /* 0x40 */
    ptr32_t on_step;           /* 0x44 function called at each step */
    int32_t unk_48;            /* 0x48 */
    int32_t frame_wait;        /* 0x4c ticks left on this frame */
    int32_t frame_delay;       /* 0x50 */
} Effect;

/* ------------------------------------------------- unit groups, F1 to F8 */
typedef struct GroupMember {   /* 0x08 */
    int32_t unit;              /* 0x00 index */
    int32_t serial;            /* 0x04 must equal UnitExtra.serial */
} GroupMember;

/* ----------------------------------------------- replay file record, 0x20 */
typedef struct ReplayRecord {
    int32_t frame;             /* 0x00 */
    int32_t mouse_x;           /* 0x04 */
    int32_t mouse_y;           /* 0x08 */
    int32_t buttons;           /* 0x0c */
    int32_t click;             /* 0x10 */
    int32_t last_char;         /* 0x14 */
    int32_t modifiers;         /* 0x18 bit 0 shift, bit 1 ctrl */
    int32_t last_key_up;       /* 0x1c */
} ReplayRecord;

#pragma pack(pop)

/* ------------------------------------------------------- layout checks */
#define LED_CHECK_SIZE(type, size) \
    typedef char led_size_check_##type[(sizeof(type) == (size)) ? 1 : -1]
#define LED_CHECK_AT(type, field, at) \
    typedef char led_at_check_##type##_##field[(offsetof(type, field) == (at)) ? 1 : -1]

LED_CHECK_SIZE(UnitExtra, 0x4c);
LED_CHECK_SIZE(Unit, 0x266);
LED_CHECK_SIZE(Building, 0x114);
LED_CHECK_SIZE(Player, 0x8e);
LED_CHECK_SIZE(MapCell, 0x08);
LED_CHECK_SIZE(AreaCell, 0x1a);
LED_CHECK_SIZE(Overlay, 0x10);
LED_CHECK_SIZE(ScorchMark, 0x08);
LED_CHECK_SIZE(Order, 0x14);
LED_CHECK_SIZE(Projectile, 0x26);
LED_CHECK_SIZE(Image, 0x28);
LED_CHECK_SIZE(Effect, 0x54);
LED_CHECK_SIZE(GroupMember, 0x08);
LED_CHECK_SIZE(ReplayRecord, 0x20);
LED_CHECK_AT(Unit, extra, 0x1c);
LED_CHECK_AT(Unit, anim, 0x1d2);
LED_CHECK_AT(Unit, cost, 0x1dc);
LED_CHECK_AT(Unit, command, 0x200);
LED_CHECK_AT(Unit, x, 0x222);
LED_CHECK_AT(Unit, target_unit, 0x248);
LED_CHECK_AT(Unit, type, 0x264);
LED_CHECK_AT(Building, producible, 0x76);
LED_CHECK_AT(Building, x, 0xc4);
LED_CHECK_AT(Building, type, 0xde);
LED_CHECK_AT(Building, build_left, 0xf8);
LED_CHECK_AT(Player, name, 0x58);
LED_CHECK_AT(Player, units_killed, 0x74);
LED_CHECK_AT(Player, plays, 0x8c);

#endif /* LEDWARS_GAME_STRUCTS_H */
