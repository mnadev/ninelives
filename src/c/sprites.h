#pragma once

#include <pebble.h>
#include "game.h"
#include "layout.h"

// Cat sprites are 24 art pixels wide and at most 20 tall.
#define CAT_W (24 * PX)
#define CAT_H (20 * PX)

typedef enum {
  CAT_FACING_RIGHT = 0,
  CAT_FACING_LEFT = 1
} CatFacing;

typedef enum {
  CAT_POSE_WALK = 0,
  CAT_POSE_SIT,
  CAT_POSE_DISTRESSED,
  CAT_POSE_SLEEP,
  CAT_POSE_BOX,
  NUM_CAT_POSES
} CatPose;

// What the cats wear for the weather.
typedef enum {
  CAT_GEAR_NONE = 0,
  CAT_GEAR_HAT,
  CAT_GEAR_UMBRELLA,
  NUM_CAT_GEARS
} CatGear;

// One bitmap is kept per slot and only reloaded when its image changes.
typedef enum {
  SPRITE_SLOT_CAT_0 = 0,
  SPRITE_SLOT_GEAR_0 = MAX_CATS,
  SPRITE_SLOT_TOMBSTONE = 2 * MAX_CATS,
  SPRITE_SLOT_GHOST,
  SPRITE_SLOT_BUTTERFLY,
  SPRITE_SLOT_ZZZ,
  SPRITE_SLOT_ZZZ_FAR,
  NUM_SPRITE_SLOTS
} SpriteSlot;

uint8_t sprites_pose_frames(CatPose pose);
// The way a cat in `pose` faces on screen: poses only drawn facing right
// ignore `facing`.
CatFacing sprites_facing(CatPose pose, CatFacing facing);
// Width in screen pixels that cat slot `index` is drawn at.
int sprites_cat_width(int index);
GBitmap *sprites_cat(int index, CatBreed breed, CatPose pose, uint8_t frame, CatFacing facing);
// The top of the cat's head, in screen pixels from its image's top-left.
GPoint sprites_cat_head(int index, CatPose pose, uint8_t frame, CatFacing facing);
// Cat `index`'s hat or umbrella, in that cat's colour; `*anchor` is the
// point, in screen pixels from the image's top-left, that sits on the head.
// NULL for CAT_GEAR_NONE.
GBitmap *sprites_gear(int index, CatGear gear, CatFacing facing, GPoint *anchor);
// How far above its lane cat slot `index` can reach in any pose, `gear`
// included, in screen pixels.
int sprites_cat_reach(int index, CatGear gear);
// The Zzz over sleeping cat `index` on `frame`, drawn over its gear; `*origin`
// is where it goes from the cat image's top-left, in screen pixels.
GBitmap *sprites_zzz(int index, uint8_t frame, GPoint *origin);
GBitmap *sprites_tombstone(void);
GBitmap *sprites_ghost(uint8_t frame);
GBitmap *sprites_butterfly(uint8_t frame);
void sprites_deinit(void);
