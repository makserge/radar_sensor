#ifndef RADAR_MODEL_H
#define RADAR_MODEL_H

// The second radar of this build: the HLK-LD2410 family (B, C), or the LD2412 with -D PRESENCE_RADAR_LD2412
// (platformio.ini, environments ld2410 and ld2412).
#ifdef PRESENCE_RADAR_LD2412
  #define LD24XX_NAME          "LD2412"
  #define LD24XX_SLUG          "ld2412"
  #define LD24XX_BAUD          115200
  #define LD24XX_HAS_DISTANCE  false   // its report has no detection distance: derived from the two targets
#else
  #define LD24XX_NAME          "LD2410"
  #define LD24XX_SLUG          "ld2410"
  #define LD24XX_BAUD          256000
  #define LD24XX_HAS_DISTANCE  true
#endif

#endif
