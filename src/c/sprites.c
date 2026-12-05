#include "sprites.h"

// Each breed's images in a fixed order: walk right, walk left, sit right,
// sit left, distressed, sleep, then the cardboard box.
#define CAT_ROW(BREED) {                                \
  RESOURCE_ID_IMAGE_CAT_##BREED##_WALK_0,               \
  RESOURCE_ID_IMAGE_CAT_##BREED##_WALK_1,               \
  RESOURCE_ID_IMAGE_CAT_##BREED##_WALK_2,               \
  RESOURCE_ID_IMAGE_CAT_##BREED##_WALK_3,               \
  RESOURCE_ID_IMAGE_CAT_##BREED##_WALK_LEFT_0,          \
  RESOURCE_ID_IMAGE_CAT_##BREED##_WALK_LEFT_1,          \
  RESOURCE_ID_IMAGE_CAT_##BREED##_WALK_LEFT_2,          \
  RESOURCE_ID_IMAGE_CAT_##BREED##_WALK_LEFT_3,          \
  RESOURCE_ID_IMAGE_CAT_##BREED##_IDLE_0,               \
  RESOURCE_ID_IMAGE_CAT_##BREED##_IDLE_1,               \
  RESOURCE_ID_IMAGE_CAT_##BREED##_IDLE_LEFT_0,          \
  RESOURCE_ID_IMAGE_CAT_##BREED##_IDLE_LEFT_1,          \
  RESOURCE_ID_IMAGE_CAT_##BREED##_DISTRESSED_0,         \
  RESOURCE_ID_IMAGE_CAT_##BREED##_DISTRESSED_1,         \
  RESOURCE_ID_IMAGE_CAT_##BREED##_SLEEP_0,              \
  RESOURCE_ID_IMAGE_CAT_##BREED##_SLEEP_1,              \
  RESOURCE_ID_IMAGE_CAT_##BREED##_CHARGING_0,           \
  RESOURCE_ID_IMAGE_CAT_##BREED##_CHARGING_1,           \
}

// Back-row cats on emery use the smaller 2x art; same order as CAT_ROW.
#define CAT_FAR_ROW(BREED) {                            \
  RESOURCE_ID_IMAGE_CAT_##BREED##_WALK_0_FAR,           \
  RESOURCE_ID_IMAGE_CAT_##BREED##_WALK_1_FAR,           \
  RESOURCE_ID_IMAGE_CAT_##BREED##_WALK_2_FAR,           \
  RESOURCE_ID_IMAGE_CAT_##BREED##_WALK_3_FAR,           \
  RESOURCE_ID_IMAGE_CAT_##BREED##_WALK_LEFT_0_FAR,      \
  RESOURCE_ID_IMAGE_CAT_##BREED##_WALK_LEFT_1_FAR,      \
  RESOURCE_ID_IMAGE_CAT_##BREED##_WALK_LEFT_2_FAR,      \
  RESOURCE_ID_IMAGE_CAT_##BREED##_WALK_LEFT_3_FAR,      \
  RESOURCE_ID_IMAGE_CAT_##BREED##_IDLE_0_FAR,           \
  RESOURCE_ID_IMAGE_CAT_##BREED##_IDLE_1_FAR,           \
  RESOURCE_ID_IMAGE_CAT_##BREED##_IDLE_LEFT_0_FAR,      \
  RESOURCE_ID_IMAGE_CAT_##BREED##_IDLE_LEFT_1_FAR,      \
  RESOURCE_ID_IMAGE_CAT_##BREED##_DISTRESSED_0_FAR,     \
  RESOURCE_ID_IMAGE_CAT_##BREED##_DISTRESSED_1_FAR,     \
  RESOURCE_ID_IMAGE_CAT_##BREED##_SLEEP_0_FAR,          \
  RESOURCE_ID_IMAGE_CAT_##BREED##_SLEEP_1_FAR,          \
  RESOURCE_ID_IMAGE_CAT_##BREED##_CHARGING_0_FAR,       \
  RESOURCE_ID_IMAGE_CAT_##BREED##_CHARGING_1_FAR,       \
}

#define CAT_IMAGES_PER_BREED 18

// Where each image's head is, from tools/generate_sprites.py.
#include "sprite_anchors.h"

static const uint32_t CAT_RESOURCES[NUM_CAT_BREEDS][CAT_IMAGES_PER_BREED] = {
  [CAT_BREED_ORANGE] = CAT_ROW(ORANGE),
  [CAT_BREED_TUXEDO] = CAT_ROW(TUXEDO),
  [CAT_BREED_SIAMESE] = CAT_ROW(SIAMESE),
  [CAT_BREED_VOID] = CAT_ROW(VOID),
};

#ifdef PBL_PLATFORM_EMERY
static const uint32_t CAT_FAR_RESOURCES[NUM_CAT_BREEDS][CAT_IMAGES_PER_BREED] = {
  [CAT_BREED_ORANGE] = CAT_FAR_ROW(ORANGE),
  [CAT_BREED_TUXEDO] = CAT_FAR_ROW(TUXEDO),
  [CAT_BREED_SIAMESE] = CAT_FAR_ROW(SIAMESE),
  [CAT_BREED_VOID] = CAT_FAR_ROW(VOID),
};
#endif

// Each piece of gear facing right, then left; the umbrella is the same both
// ways.
static const uint32_t GEAR_RESOURCES[NUM_CAT_GEARS][2] = {
  [CAT_GEAR_HAT] = { RESOURCE_ID_IMAGE_GEAR_HAT, RESOURCE_ID_IMAGE_GEAR_HAT_LEFT },
  [CAT_GEAR_UMBRELLA] = { RESOURCE_ID_IMAGE_GEAR_UMBRELLA, RESOURCE_ID_IMAGE_GEAR_UMBRELLA },
};

#ifdef PBL_PLATFORM_EMERY
static const uint32_t GEAR_FAR_RESOURCES[NUM_CAT_GEARS][2] = {
  [CAT_GEAR_HAT] = { RESOURCE_ID_IMAGE_GEAR_HAT_FAR, RESOURCE_ID_IMAGE_GEAR_HAT_LEFT_FAR },
  [CAT_GEAR_UMBRELLA] = { RESOURCE_ID_IMAGE_GEAR_UMBRELLA_FAR,
                          RESOURCE_ID_IMAGE_GEAR_UMBRELLA_FAR },
};
#endif

#ifdef PBL_COLOR
// The gear art's red and its shade, then the colours each cat wears instead.
#define C(name) { .argb = GColor##name##ARGB8 }
static const GColor GEAR_COLOURS[MAX_CATS][2] = {
  { C(Red), C(DarkCandyAppleRed) },
  { C(Yellow), C(Limerick) },
  { C(VividCerulean), C(CobaltBlue) },
};
#undef C
#endif

typedef struct {
  uint8_t frames;
  // Index of frame 0 in a breed's row, facing right and facing left.
  uint8_t first[2];
} PoseInfo;

static const PoseInfo POSES[NUM_CAT_POSES] = {
  [CAT_POSE_WALK] = { 4, { 0, 4 } },
  [CAT_POSE_SIT] = { 2, { 8, 10 } },
  [CAT_POSE_DISTRESSED] = { 2, { 12, 12 } },
  [CAT_POSE_SLEEP] = { 2, { 14, 14 } },
  [CAT_POSE_BOX] = { 2, { 16, 16 } },
};

typedef struct {
  uint32_t resource_id;
  GBitmap *bitmap;
} Slot;

static Slot s_slots[NUM_SPRITE_SLOTS];

static GBitmap *prv_load(SpriteSlot slot, uint32_t resource_id) {
  Slot *entry = &s_slots[slot];
  if (entry->bitmap && entry->resource_id == resource_id) {
    return entry->bitmap;
  }
  if (entry->bitmap) {
    gbitmap_destroy(entry->bitmap);
  }
  entry->bitmap = gbitmap_create_with_resource(resource_id);
  entry->resource_id = resource_id;
  return entry->bitmap;
}

// Back-row cats on emery use the smaller 2x art so they read as further away.
static bool prv_far(int index) {
#ifdef PBL_PLATFORM_EMERY
  return index == 1 || index == 2;
#else
  (void)index;
  return false;
#endif
}

// How many screen pixels make one art pixel for cat slot `index`.
static int prv_scale(int index) {
  return prv_far(index) ? 2 : PX;
}

// Where `pose`'s `frame`, facing `facing`, sits in a breed's row.
static uint8_t prv_image(CatPose pose, uint8_t frame, CatFacing facing) {
  const PoseInfo *info = &POSES[pose];
  return info->first[facing == CAT_FACING_LEFT] + frame % info->frames;
}

uint8_t sprites_pose_frames(CatPose pose) {
  return pose < NUM_CAT_POSES ? POSES[pose].frames : 1;
}

CatFacing sprites_facing(CatPose pose, CatFacing facing) {
  if ((unsigned)pose < NUM_CAT_POSES && POSES[pose].first[0] == POSES[pose].first[1]) {
    return CAT_FACING_RIGHT;
  }
  return facing;
}

int sprites_cat_width(int index) {
  return 24 * prv_scale(index);
}

GBitmap *sprites_cat(int index, CatBreed breed, CatPose pose, uint8_t frame, CatFacing facing) {
  if (index < 0 || index >= MAX_CATS || (unsigned)breed >= NUM_CAT_BREEDS
      || (unsigned)pose >= NUM_CAT_POSES) {
    return NULL;
  }
  const uint8_t image = prv_image(pose, frame, facing);
#ifdef PBL_PLATFORM_EMERY
  if (prv_far(index)) {
    return prv_load(SPRITE_SLOT_CAT_0 + index, CAT_FAR_RESOURCES[breed][image]);
  }
#endif
  return prv_load(SPRITE_SLOT_CAT_0 + index, CAT_RESOURCES[breed][image]);
}

GPoint sprites_cat_head(int index, CatPose pose, uint8_t frame, CatFacing facing) {
  if ((unsigned)pose >= NUM_CAT_POSES) {
    return GPointZero;
  }
  const ArtPoint head = CAT_HEAD_ANCHORS[prv_image(pose, frame, facing)];
  const int scale = prv_scale(index);
  return GPoint(head.x * scale, head.y * scale);
}

// Gives cat `index`'s gear its colours in place of the art's red and shade.
// The firmware pads a palette to its format's full size, and once swapped
// there's no red left, so painting a cached bitmap again changes nothing.
static void prv_paint(GBitmap *bitmap, int index) {
#ifdef PBL_COLOR
  int size;
  switch (gbitmap_get_format(bitmap)) {
    case GBitmapFormat1BitPalette:
      size = 2;
      break;
    case GBitmapFormat2BitPalette:
      size = 4;
      break;
    case GBitmapFormat4BitPalette:
      size = 16;
      break;
    default:
      return;
  }
  GColor *palette = gbitmap_get_palette(bitmap);
  for (int i = 0; i < size; i++) {
    for (int shade = 0; shade < 2; shade++) {
      if (gcolor_equal(palette[i], GEAR_COLOURS[0][shade])) {
        palette[i] = GEAR_COLOURS[index][shade];
        break;
      }
    }
  }
#else
  (void)bitmap;
  (void)index;
#endif
}

GBitmap *sprites_gear(int index, CatGear gear, CatFacing facing, GPoint *anchor) {
  if (index < 0 || index >= MAX_CATS || gear == CAT_GEAR_NONE
      || (unsigned)gear >= NUM_CAT_GEARS) {
    return NULL;
  }
  const uint32_t *ids = GEAR_RESOURCES[gear];
#ifdef PBL_PLATFORM_EMERY
  if (prv_far(index)) {
    ids = GEAR_FAR_RESOURCES[gear];
  }
#endif
  const bool left = facing == CAT_FACING_LEFT;
  GBitmap *bitmap = prv_load(SPRITE_SLOT_GEAR_0 + index, ids[left]);
  if (!bitmap) {
    return NULL;
  }
  prv_paint(bitmap, index);
  const int scale = prv_scale(index);
  ArtPoint point = gear == CAT_GEAR_HAT ? HAT_ANCHOR : UMBRELLA_ANCHOR;
  // A left-facing image is the right-facing one mirrored, anchor and all.
  if (left && ids[1] != ids[0]) {
    point.x = gbitmap_get_bounds(bitmap).size.w / scale - 1 - point.x;
  }
  *anchor = GPoint(point.x * scale, point.y * scale);
  return bitmap;
}

int sprites_cat_reach(int index, CatGear gear) {
  int rise = 0;
  if (gear == CAT_GEAR_HAT) {
    rise = HAT_RISE;
  } else if (gear == CAT_GEAR_UMBRELLA) {
    rise = UMBRELLA_RISE;
  }
  // The rises count from the top of the tallest image, CAT_H.
  return (CAT_H / PX + rise) * prv_scale(index);
}

GBitmap *sprites_zzz(int index, uint8_t frame, GPoint *origin) {
  if (index < 0 || index >= MAX_CATS) {
    return NULL;
  }
#ifdef PBL_PLATFORM_EMERY
  GBitmap *bitmap = prv_far(index) ? prv_load(SPRITE_SLOT_ZZZ_FAR, RESOURCE_ID_IMAGE_ZZZ_FAR)
                                   : prv_load(SPRITE_SLOT_ZZZ, RESOURCE_ID_IMAGE_ZZZ);
#else
  GBitmap *bitmap = prv_load(SPRITE_SLOT_ZZZ, RESOURCE_ID_IMAGE_ZZZ);
#endif
  if (!bitmap) {
    return NULL;
  }
  const ArtPoint at = ZZZ_ORIGINS[frame % 2];
  const int scale = prv_scale(index);
  *origin = GPoint(at.x * scale, at.y * scale);
  return bitmap;
}

GBitmap *sprites_tombstone(void) {
  return prv_load(SPRITE_SLOT_TOMBSTONE, RESOURCE_ID_IMAGE_TOMBSTONE);
}

GBitmap *sprites_ghost(uint8_t frame) {
  return prv_load(SPRITE_SLOT_GHOST,
                  frame % 2 ? RESOURCE_ID_IMAGE_GHOST_1 : RESOURCE_ID_IMAGE_GHOST_0);
}

GBitmap *sprites_butterfly(uint8_t frame) {
  return prv_load(SPRITE_SLOT_BUTTERFLY,
                  frame % 2 ? RESOURCE_ID_IMAGE_BUTTERFLY_1 : RESOURCE_ID_IMAGE_BUTTERFLY_0);
}

void sprites_deinit(void) {
  for (int i = 0; i < NUM_SPRITE_SLOTS; i++) {
    if (s_slots[i].bitmap) {
      gbitmap_destroy(s_slots[i].bitmap);
    }
    s_slots[i] = (Slot){ 0 };
  }
}
