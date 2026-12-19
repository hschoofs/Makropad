#pragma once
// Automatisch erzeugt von tools/make_cat_sprites.py - nicht von Hand bearbeiten.
#include <stdint.h>

struct CatPart {
  uint8_t w, h;
  const uint8_t *px;  // Paletten-Index pro Pixel, 0 = durchsichtig
};

constexpr int CAT_CANVAS_W = 56;
constexpr int CAT_CANVAS_H = 44;
constexpr int CAT_SCALE = 4;
constexpr int CAT_BODY_X = 14;
constexpr int CAT_BODY_Y = 21;
constexpr int CAT_HEAD_X = 16;
constexpr int CAT_HEAD_Y = 6;
constexpr int CAT_EYE_L_X = 4;
constexpr int CAT_EYE_R_X = 16;
constexpr int CAT_EYE_Y = 7;
constexpr int CAT_NOSE_X = 11;
constexpr int CAT_NOSE_Y = 11;
constexpr int CAT_MOUTH_X = 9;
constexpr int CAT_MOUTH_Y = 12;
constexpr int CAT_TAIL_X = 40;
constexpr int CAT_TAIL_Y = 25;
constexpr int CAT_SLEEP_X = 7;
constexpr int CAT_SLEEP_Y = 18;
constexpr int CAT_GROUND_Y = 37;

constexpr int CAT_PALETTE_SIZE = 20;
extern const uint32_t CAT_PALETTE[CAT_PALETTE_SIZE];  // 0xRRGGBB

enum CatPartId {
  CAT_BODY,
  CAT_HEAD,
  CAT_HEAD_FLAT,
  CAT_TAIL_A,
  CAT_TAIL_B,
  CAT_TAIL_C,
  CAT_SLEEP_A,
  CAT_SLEEP_B,
  CAT_EAR_PAW_L,
  CAT_EAR_PAW_R,
  CAT_MAGNIFIER,
  CAT_NOSE,
  CAT_HEART,
  CAT_STAR,
  CAT_ZZZ,
  CAT_ZZZ_BIG,
  CAT_HEART_L,
  CAT_HEART_S,
  CAT_Z_S,
  CAT_Z_M,
  CAT_Z_L,
  CAT_FEATHER,
  CAT_THREAD,
  CAT_YARN_A,
  CAT_YARN_B,
  CAT_EYE_OPEN_L,
  CAT_EYE_OPEN_R,
  CAT_EYE_LEFT_L,
  CAT_EYE_LEFT_R,
  CAT_EYE_RIGHT_L,
  CAT_EYE_RIGHT_R,
  CAT_EYE_UP_L,
  CAT_EYE_UP_R,
  CAT_EYE_DOWN_L,
  CAT_EYE_DOWN_R,
  CAT_EYE_CLOSED_L,
  CAT_EYE_CLOSED_R,
  CAT_EYE_HAPPY_L,
  CAT_EYE_HAPPY_R,
  CAT_EYE_SQUINT_L,
  CAT_EYE_SQUINT_R,
  CAT_EYE_SQUEEZE_L,
  CAT_EYE_SQUEEZE_R,
  CAT_EYE_DIZZY_L,
  CAT_EYE_DIZZY_R,
  CAT_MOUTH_NORMAL,
  CAT_MOUTH_OPEN,
  CAT_MOUTH_SMILE,
  CAT_BUTTERFLY_A,
  CAT_BUTTERFLY_B,
  CAT_BIRD_STAND,
  CAT_BIRD_PECK,
  CAT_BIRD_FLY,
  CAT_SOCK,
  CAT_PUFF,
  CAT_FISH,
  CAT_FISH_HALF,
  CAT_FISH_CRUMBS,
  CAT_BONE,
  CAT_BONE_HALF,
  CAT_BONE_CRUMBS,
  CAT_PART_COUNT
};

extern const CatPart CAT_PARTS[CAT_PART_COUNT];
