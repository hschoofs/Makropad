#pragma once
// Automatisch erzeugt von tools/make_finn_sprites.py - nicht von Hand bearbeiten.
#include <stdint.h>

constexpr int FINN_SIZE = 64;
constexpr int FINN_PALETTE_SIZE = 256;
extern const uint32_t FINN_PALETTE[FINN_PALETTE_SIZE];  // 0xRRGGBB, Index 0 = durchsichtig

constexpr int FINN_FRAME_COUNT = 175;
extern const uint8_t *const FINN_FRAMES[FINN_FRAME_COUNT];  // FINN_SIZE x FINN_SIZE Paletten-Indizes
constexpr int FINN_FRAME_BASE = 0;   // sitzt, Augen offen
constexpr int FINN_FRAME_BLINK = 1;  // sitzt, Augen zu

enum FinnAnim {
  FINN_HAPPY,
  FINN_ANNOYED,
  FINN_LOOK,
  FINN_ZOOM,
  FINN_MUTE,
  FINN_HOP,
  FINN_PETTED,
  FINN_DIZZY,
  FINN_YAWN,
  FINN_LIE_DOWN,
  FINN_SLEEP,
  FINN_SWAT,
  FINN_EAT,
  FINN_GROOM,
  FINN_STRETCH,
  FINN_SNEEZE,
  FINN_PLAY,
  FINN_TRICK,
  FINN_BORED,
  FINN_STARTLE,
  FINN_WALK,
  FINN_ANIM_COUNT
};

struct FinnAnimDef {
  uint8_t count;
  const uint16_t *frames;  // Indizes in FINN_FRAMES
};
extern const FinnAnimDef FINN_ANIMS[FINN_ANIM_COUNT];
