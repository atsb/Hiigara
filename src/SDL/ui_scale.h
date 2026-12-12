/*
 * Cataclysm modern-resolution UI sizing.
 * Original FEMan artwork uses a 640 x 480 coordinate space.  Keep its
 * on-screen size proportional to that reference, independently from the
 * native resolution of the 3D renderer.  No persistent scaling state:
 * changes to the display mode automatically update these conversions.
 */
#ifndef CATACLYSM_UI_SCALE_H
#define CATACLYSM_UI_SCALE_H

#include "Types.h"

/*
 * The 3D scene and source-image row strides must not use this multiplier.
 */

#define CAT_UI_REFERENCE_WIDTH  640.0f
#define CAT_UI_REFERENCE_HEIGHT 480.0f
#define CAT_UI_SCALE_MULTIPLIER 1.0f

/*
 * Only the window dimensions are needed here.  Do not include main.h:
 * main.h defines HKEY as the game's H keyboard key, which conflicts with
 * the Windows registry HKEY handle type in utility.c and other Win32 code.
 */
extern sdword MAIN_WindowWidth;
extern sdword MAIN_WindowHeight;

static __inline real32 catUIScale(void)
{
    const real32 sx = (real32)MAIN_WindowWidth / CAT_UI_REFERENCE_WIDTH;
    const real32 sy = (real32)MAIN_WindowHeight / CAT_UI_REFERENCE_HEIGHT;
    return (sx < sy ? sx : sy) * CAT_UI_SCALE_MULTIPLIER;
}

static __inline sdword catUIScaleLength(sdword length)
{
    real32 scaled = (real32)length * catUIScale();
    return (sdword)(scaled >= 0.0f ? scaled + 0.5f : scaled - 0.5f);
}

static __inline sdword catUIScaleX(sdword x)
{
    real32 scale = catUIScale();
    real32 px = ((real32)MAIN_WindowWidth - CAT_UI_REFERENCE_WIDTH * scale) * 0.5f +
                (real32)x * scale;
    return (sdword)(px >= 0.0f ? px + 0.5f : px - 0.5f);
}

static __inline sdword catUIScaleY(sdword y)
{
    real32 scale = catUIScale();
    real32 py = ((real32)MAIN_WindowHeight - CAT_UI_REFERENCE_HEIGHT * scale) * 0.5f +
                (real32)y * scale;
    return (sdword)(py >= 0.0f ? py + 0.5f : py - 0.5f);
}

#endif /* CATACLYSM_UI_SCALE_H */
